// End-to-end zero-leak test suite for `cap:net` Linux 6.x io_uring / epoll async engine,
// SO_REUSEPORT multi-worker TCP listener, and FixedSlotArena.

const std = @import("std");
const linux = std.os.linux;
import { test, expect, expect_eq } from "cap:test";
import {
    URING_OP_ACCEPT,
    URING_OP_CLIENT_RECV,
    URING_OP_UPSTREAM_SEND,
    encodeUringUserData,
    decodeUringUserData,
    probeIoUringAvailable,
    ioUringEngineName,
    UringWorker,
    EPOLL_READ,
    EPOLL_EDGE,
    EPOLL_EXCLUSIVE,
    EpollWorker,
    createReusePortTcpListener,
    createUdsListener,
    connectUdsClient,
    FixedSlotArena,
} from "cap:net";

fn testUserDataCodecAndSlotArena(): !void {
    let gpa = std.heap.DebugAllocator(.{}){};
    defer {
        const leak = gpa.deinit();
        expect(leak == .ok);
    }
    const alloc = gpa.allocator();

    const ud = encodeUringUserData(URING_OP_CLIENT_RECV, 12345);
    const dec1 = decodeUringUserData(ud);
    expect_eq(URING_OP_CLIENT_RECV, dec1.op);
    expect_eq(usize(12345), dec1.slot_idx);

    const ud2 = encodeUringUserData(URING_OP_UPSTREAM_SEND, 0);
    const dec2 = decodeUringUserData(ud2);
    expect_eq(URING_OP_UPSTREAM_SEND, dec2.op);
    expect_eq(usize(0), dec2.slot_idx);

    let arena = FixedSlotArena.init(alloc, 4)?;
    defer arena.deinit();
    expect_eq(usize(4), arena.capacity());
    expect_eq(usize(0), arena.activeCount());

    const s0 = arena.allocSlot().?;
    const s1 = arena.allocSlot().?;
    const s2 = arena.allocSlot().?;
    const s3 = arena.allocSlot().?;
    expect(arena.allocSlot() == null);
    expect_eq(usize(4), arena.activeCount());
    expect(arena.isActive(s1));

    expect(arena.releaseSlot(s1));
    expect(!arena.releaseSlot(s1)); // double release returns false
    expect_eq(usize(3), arena.activeCount());

    const reused = arena.allocSlot().?;
    expect_eq(s1, reused);
    expect_eq(usize(4), arena.activeCount());
    * = s0;
    * = s2;
    * = s3;
}

fn testReusePortListenerAndEpollLoopback(): !void {
    // 127.0.0.1 in network byte order = 0x0100007F
    const loopback_be: u32 = 0x0100007F;
    let l1 = createReusePortTcpListener(loopback_be, 0, 128)?;
    defer l1.close();
    expect(l1.bound_port > 0);

    // Second SO_REUSEPORT listener on the EXACT same port must succeed (multi-worker zero-lock accept!)
    let l2 = createReusePortTcpListener(loopback_be, l1.bound_port, 128)?;
    defer l2.close();
    expect_eq(l1.bound_port, l2.bound_port);

    // Register l1 with EpollWorker and connect a loopback client to verify epoll wake-up
    let ep = EpollWorker.init()?;
    defer ep.deinit();
    ep.addFd(l1.fd, EPOLL_READ | EPOLL_EDGE, encodeUringUserData(URING_OP_ACCEPT, 7))?;

    // Connect a client socket to loopback:bound_port
    const c_rc = linux.socket(linux.AF.INET, linux.SOCK.STREAM | linux.SOCK.CLOEXEC, 0);
    const c_signed: isize = @bitCast(c_rc);
    expect(c_signed >= 0);
    const cfd: i32 = c_signed as i32;
    defer {
        * = linux.close(cfd);
    }

    let addr: linux.sockaddr.in = .{
        .family = linux.AF.INET,
        .port = std.mem.nativeToBig(u16, l1.bound_port),
        .addr = loopback_be,
        .zero = [u8(0); 8],
    };
    const conn_rc = unsafe { linux.connect(cfd, @ptrCast(&addr), @sizeOf(linux.sockaddr.in)) };
    const conn_signed: isize = @bitCast(conn_rc);
    expect_eq(isize(0), conn_signed);

    // Register l2 too so whichever SO_REUSEPORT bucket receives the connection wakes epoll
    ep.addFd(l2.fd, EPOLL_READ | EPOLL_EDGE, encodeUringUserData(URING_OP_ACCEPT, 8))?;
    let events: [4]linux.epoll_event = undefined;
    const n = ep.wait(events[0..], 500);
    expect(n >= 1);
    const decoded = decodeUringUserData(events[0].data.u64);
    expect_eq(URING_OP_ACCEPT, decoded.op);
    expect(decoded.slot_idx == 7 || decoded.slot_idx == 8);
}

fn testIoUringProbeAndRuntime(): !void {
    const avail = probeIoUringAvailable();
    const name = ioUringEngineName();
    if (avail) {
        expect(std.mem.eql(u8, name, "io_uring"));
        let worker = UringWorker.init(64)?;
        defer worker.deinit();
        let ts: linux.kernel_timespec = .{ .sec = 0, .nsec = 1000000 }; // 1ms
        expect(worker.queueTimeout(&ts));
        let cqes: [8]linux.io_uring_cqe = undefined;
        const n = worker.submitAndWait(cqes[0..]);
        expect(n >= 1);
    } else {
        expect(std.mem.eql(u8, name, "epoll"));
    }
}

fn testUdsListenerAndEpollExclusive(): !void {
    const sock_path = "/tmp/cp_net_uring_test.sock";
    let uds = createUdsListener(sock_path, 64)?;
    defer {
        uds.close();
        let pz: [108]u8 = [u8(0); 108];
        @memcpy(pz[0..sock_path.len], sock_path);
        * = unsafe { linux.unlink(@ptrCast(&pz[0])) };
    }

    let ep = EpollWorker.init()?;
    defer ep.deinit();
    ep.addFd(uds.fd, EPOLL_READ | EPOLL_EXCLUSIVE, encodeUringUserData(URING_OP_ACCEPT, 99))?;

    const cfd = connectUdsClient(sock_path, false)?;
    defer {
        * = linux.close(cfd);
    }

    let events: [4]linux.epoll_event = undefined;
    const n = ep.wait(events[0..], 500);
    expect(n >= 1);
    const dec_ev = decodeUringUserData(events[0].data.u64);
    expect_eq(URING_OP_ACCEPT, dec_ev.op);
    expect_eq(usize(99), dec_ev.slot_idx);
}

pub fn main() {
    test("1. cap:net uring — user_data codec & zero-leak FixedSlotArena", testUserDataCodecAndSlotArena);
    test("2. cap:net uring — SO_REUSEPORT dual-worker bind & EpollWorker wake-up", testReusePortListenerAndEpollLoopback);
    test("3. cap:net uring — kernel io_uring probe & UringWorker timeout batch", testIoUringProbeAndRuntime);
    test("4. cap:net uring — AF_UNIX UdsListener + EPOLLEXCLUSIVE wake-up", testUdsListenerAndEpollExclusive);
}
