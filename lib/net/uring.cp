// Origin: Absorbed & generalized from /data/dev/capgate/src/uring.cp | 2026-12-20
// Pure-CP Linux 6.x io_uring High-Speed Async Engine with Automatic epoll Fallback,
// SO_REUSEPORT Multi-Worker TCP Listener Helper & Zero-Alloc FixedSlotArena.
// Shared across CapGate, CapTun, Capdux, and CapGit via `cap:net`.

const std = @import("std");
const linux = std.os.linux;
const IoUring = linux.IoUring;

// ============================================================================
// 1. io_uring User-Data Operation Tag Constants & Codec
// ============================================================================

pub const URING_OP_ACCEPT: u64 = 1 << 60;
pub const URING_OP_CLIENT_RECV: u64 = 2 << 60;
pub const URING_OP_UPSTREAM_RECV: u64 = 3 << 60;
pub const URING_OP_CLIENT_SEND: u64 = 4 << 60;
pub const URING_OP_TIMEOUT: u64 = 5 << 60;
pub const URING_OP_UPSTREAM_SEND: u64 = 6 << 60;
pub const URING_OP_CONNECT: u64 = 7 << 60;
pub const URING_OP_CLOSE: u64 = 8 << 60;
pub const URING_OP_MASK: u64 = 0xF << 60;
pub const URING_IDX_MASK: u64 = (1 << 60) - 1;

pub const MSG_NOSIGNAL_FLAG: u32 = 0x4000;

pub struct UringUserData {
    pub op: u64 = 0,
    pub slot_idx: usize = 0,
}

pub fn encodeUringUserData(op: u64, slot_idx: usize): u64 {
    return (op & URING_OP_MASK) | ((slot_idx as u64) & URING_IDX_MASK);
}

pub fn decodeUringUserData(user_data: u64): UringUserData {
    return UringUserData{
        op: user_data & URING_OP_MASK,
        slot_idx: (user_data & URING_IDX_MASK) as usize,
    };
}

// ============================================================================
// 2. Runtime Kernel Capability Probe (Zero Side Effects)
// ============================================================================

// 0 = unprobed, 1 = io_uring available, 2 = unavailable (fallback to epoll)
let g_io_uring_probe_state = std.atomic.Value(u8).init(0);

/// Zero-side-effect runtime probe checking whether the kernel permits `io_uring_setup(2)`.
/// Automatically falls back to `epoll` when disabled (e.g. `kernel.io_uring_disabled=2`) or in restricted containers.
pub fn probeIoUringAvailable(): bool {
    const cur = g_io_uring_probe_state.load(.acquire);
    if (cur == 1) return true;
    if (cur == 2) return false;

    let ring = IoUring.init(64, 0) catch {
        g_io_uring_probe_state.store(2, .release);
        return false;
    };
    ring.deinit();
    g_io_uring_probe_state.store(1, .release);
    return true;
}

/// Returns `"io_uring"` when supported by the host kernel, otherwise `"epoll"`.
pub fn ioUringEngineName(): []const u8 {
    return if (probeIoUringAvailable()) "io_uring" else "epoll";
}

// ============================================================================
// 3. Linux 6.x io_uring Worker (Single-Issuer + Defer-Taskrun + IOSQE_IO_LINK)
// ============================================================================

pub err UringError {
    InitFailed,
    QueueFull,
    SubmitFailed,
    EpollCreateFailed,
    EpollCtlFailed,
    EpollWaitFailed,
    SocketFailed,
    BindFailed,
    ListenFailed,
    OutOfMemory,
}

pub struct UringWorker {
    pub ring: IoUring,
    pub pending_sqes: u32 = 0,
    pub linux6_fast_mode: bool = false,

    /// Initializes a per-worker `io_uring` instance.
    /// Prefers Linux 6.x `IORING_SETUP_SINGLE_ISSUER | IORING_SETUP_DEFER_TASKRUN` for lowest kernel overhead,
    /// transparently falling back to `flags = 0` on Linux 5.x kernels.
    pub static fn init(entries: u16): UringError!UringWorker {
        const flags6: u32 = linux.IORING_SETUP_SINGLE_ISSUER | linux.IORING_SETUP_DEFER_TASKRUN;
        const r6 = IoUring.init(entries, flags6) catch {
            const r0 = IoUring.init(entries, 0) catch return UringError.InitFailed;
            return UringWorker{
                ring: r0,
                pending_sqes: 0,
                linux6_fast_mode: false,
            };
        };
        return UringWorker{
            ring: r6,
            pending_sqes: 0,
            linux6_fast_mode: true,
        };
    }

    pub fn deinit(*_) {
        _.ring.deinit();
    }

    pub fn queueAccept(*_, lfd: c_int, flags: u32): bool {
        * = _.ring.accept(URING_OP_ACCEPT, lfd, null, null, flags) catch return false;
        _.pending_sqes += 1;
        return true;
    }

    pub fn queueRecv(*_, op: u64, slot_idx: usize, fd: c_int, buf: []u8): bool {
        const ud = encodeUringUserData(op, slot_idx);
        * = _.ring.recv(ud, fd, .{ .buffer = buf }, 0) catch return false;
        _.pending_sqes += 1;
        return true;
    }

    pub fn queueSend(*_, op: u64, slot_idx: usize, fd: c_int, data: []const u8): bool {
        const ud = encodeUringUserData(op, slot_idx);
        * = _.ring.send(ud, fd, data, MSG_NOSIGNAL_FLAG) catch return false;
        _.pending_sqes += 1;
        return true;
    }

    pub fn queueClientRecv(*_, slot_idx: usize, fd: c_int, buf: []u8): bool {
        return _.queueRecv(URING_OP_CLIENT_RECV, slot_idx, fd, buf);
    }

    pub fn queueUpstreamRecv(*_, slot_idx: usize, fd: c_int, buf: []u8): bool {
        return _.queueRecv(URING_OP_UPSTREAM_RECV, slot_idx, fd, buf);
    }

    pub fn queueClientSend(*_, slot_idx: usize, fd: c_int, data: []const u8): bool {
        return _.queueSend(URING_OP_CLIENT_SEND, slot_idx, fd, data);
    }

    pub fn queueUpstreamSend(*_, slot_idx: usize, fd: c_int, data: []const u8): bool {
        return _.queueSend(URING_OP_UPSTREAM_SEND, slot_idx, fd, data);
    }

    /// Queues a linked upstream `send` + `recv` pair in ONE kernel batch (`IOSQE_IO_LINK`),
    /// eliminating an extra `io_uring_enter(2)` round-trip on proxy/tunnel hot paths.
    pub fn queueUpstreamSendAndRecv(
        *_,
        slot_idx: usize,
        fd: c_int,
        req_data: []const u8,
        resp_buf: []u8,
    ): bool {
        const ud_send = encodeUringUserData(URING_OP_UPSTREAM_SEND, slot_idx);
        const ud_recv = encodeUringUserData(URING_OP_UPSTREAM_RECV, slot_idx);
        let sqe_s = _.ring.send(ud_send, fd, req_data, MSG_NOSIGNAL_FLAG) catch return false;
        sqe_s.flags |= linux.IOSQE_IO_LINK;
        * = _.ring.recv(ud_recv, fd, .{ .buffer = resp_buf }, 0) catch return false;
        _.pending_sqes += 2;
        return true;
    }

    pub fn queueTimeout(*_, ts: *const linux.kernel_timespec): bool {
        * = _.ring.timeout(URING_OP_TIMEOUT, ts, 0, 0) catch return false;
        _.pending_sqes += 1;
        return true;
    }

    pub fn queueClose(*_, slot_idx: usize, fd: c_int): bool {
        const ud = encodeUringUserData(URING_OP_CLOSE, slot_idx);
        * = _.ring.close(ud, fd) catch return false;
        _.pending_sqes += 1;
        return true;
    }

    /// Submits queued SQEs without waiting for completions.
    pub fn submit(*_): usize {
        if (_.pending_sqes == 0) return 0;
        const n = _.ring.submit() catch return 0;
        _.pending_sqes = 0;
        return n as usize;
    }

    /// Submits all queued SQEs and harvests up to `cqes.len` CQEs in ONE `io_uring_enter(2)` syscall.
    pub fn submitAndWait(*_, cqes: []linux.io_uring_cqe): usize {
        * = _.ring.submit_and_wait(1) catch return 0;
        _.pending_sqes = 0;
        const n = _.ring.copy_cqes(cqes, 0) catch return 0;
        return n as usize;
    }
}

// ============================================================================
// 4. Linux epoll Automatic Fallback Worker (Homogeneous API)
// ============================================================================

pub const EPOLL_READ: u32 = linux.EPOLL.IN;
pub const EPOLL_WRITE: u32 = linux.EPOLL.OUT;
pub const EPOLL_EDGE: u32 = linux.EPOLL.ET;
pub const EPOLL_EXCLUSIVE: u32 = linux.EPOLL.EXCLUSIVE;
pub const EPOLL_RDHUP: u32 = linux.EPOLL.RDHUP;
pub const EPOLL_ERR: u32 = linux.EPOLL.ERR;
pub const EPOLL_HUP: u32 = linux.EPOLL.HUP;

pub struct EpollWorker {
    pub epfd: i32,

    pub static fn init(): UringError!EpollWorker {
        const rc = linux.epoll_create1(linux.EPOLL.CLOEXEC);
        const signed: isize = @bitCast(rc);
        if (signed < 0) return UringError.EpollCreateFailed;
        return EpollWorker{ epfd: signed as i32 };
    }

    pub fn deinit(*_) {
        if (_.epfd >= 0) {
            * = linux.close(_.epfd);
            _.epfd = -1;
        }
    }

    pub fn addFd(*_, fd: i32, events: u32, user_data: u64): UringError!void {
        let ev: linux.epoll_event = .{
            .events = events,
            .data = .{ .u64 = user_data },
        };
        const rc = linux.epoll_ctl(_.epfd, linux.EPOLL.CTL_ADD, fd, &ev);
        const signed: isize = @bitCast(rc);
        if (signed < 0) return UringError.EpollCtlFailed;
    }

    pub fn modFd(*_, fd: i32, events: u32, user_data: u64): UringError!void {
        let ev: linux.epoll_event = .{
            .events = events,
            .data = .{ .u64 = user_data },
        };
        const rc = linux.epoll_ctl(_.epfd, linux.EPOLL.CTL_MOD, fd, &ev);
        const signed: isize = @bitCast(rc);
        if (signed < 0) return UringError.EpollCtlFailed;
    }

    pub fn delFd(*_, fd: i32) {
        * = linux.epoll_ctl(_.epfd, linux.EPOLL.CTL_DEL, fd, null);
    }

    pub fn wait(*_, out_events: []linux.epoll_event, timeout_ms: i32): usize {
        if (out_events.len == 0) return 0;
        const rc = linux.epoll_wait(_.epfd, out_events.ptr, out_events.len as u32, timeout_ms);
        const signed: isize = @bitCast(rc);
        if (signed <= 0) return 0;
        return signed as usize;
    }
}

// ============================================================================
// 5. SO_REUSEPORT Multi-Worker Non-Blocking TCP Listener Helper
// ============================================================================

pub struct ReusePortListener {
    pub fd: i32,
    pub bound_port: u16,

    pub fn close(*_) {
        if (_.fd >= 0) {
            * = linux.close(_.fd);
            _.fd = -1;
        }
    }
}

/// Creates a non-blocking IPv4 TCP listener with `SO_REUSEADDR | SO_REUSEPORT | TCP_NODELAY`.
/// Passing `port = 0` asks the kernel for an ephemeral port (returned in `bound_port`).
/// `ipv4_be` is in network byte order (e.g. `0x00000000` for `0.0.0.0`, `0x0100007F` for `127.0.0.1`).
pub fn createReusePortTcpListener(
    ipv4_be: u32,
    port: u16,
    backlog: u31,
): UringError!ReusePortListener {
    const sock_type: u32 = linux.SOCK.STREAM | linux.SOCK.NONBLOCK | linux.SOCK.CLOEXEC;
    const rc = linux.socket(linux.AF.INET, sock_type, 0);
    const signed: isize = @bitCast(rc);
    if (signed < 0) return UringError.SocketFailed;
    const fd: i32 = signed as i32;

    const one: i32 = 1;
    const one_bytes = std.mem.asBytes(&one);
    * = linux.setsockopt(fd, linux.SOL.SOCKET, linux.SO.REUSEADDR, one_bytes.ptr, 4);
    * = linux.setsockopt(fd, linux.SOL.SOCKET, linux.SO.REUSEPORT, one_bytes.ptr, 4);
    * = linux.setsockopt(fd, linux.IPPROTO.TCP, 1, one_bytes.ptr, 4); // TCP_NODELAY = 1

    const port_be: u16 = std.mem.nativeToBig(u16, port);
    let addr: linux.sockaddr.in = .{
        .family = linux.AF.INET,
        .port = port_be,
        .addr = ipv4_be,
        .zero = [u8(0); 8],
    };
    const bind_rc = unsafe { linux.bind(fd, @ptrCast(&addr), @sizeOf(linux.sockaddr.in)) };
    const bind_signed: isize = @bitCast(bind_rc);
    if (bind_signed < 0) {
        * = linux.close(fd);
        return UringError.BindFailed;
    }

    const listen_rc = linux.listen(fd, backlog);
    const listen_signed: isize = @bitCast(listen_rc);
    if (listen_signed < 0) {
        * = linux.close(fd);
        return UringError.ListenFailed;
    }

    let bound_addr: linux.sockaddr.in = .{
        .family = linux.AF.INET,
        .port = 0,
        .addr = 0,
        .zero = [u8(0); 8],
    };
    let addr_len: linux.socklen_t = @sizeOf(linux.sockaddr.in);
    * = unsafe { linux.getsockname(fd, @ptrCast(&bound_addr), &addr_len) };
    const actual_port = std.mem.bigToNative(u16, bound_addr.port);

    return ReusePortListener{
        fd: fd,
        bound_port: actual_port,
    };
}

/// Non-blocking `AF_UNIX` (UDS) stream listener for cross-worker shared accept
/// (pair with `EPOLL_READ | EPOLL_EXCLUSIVE` across worker threads to avoid thundering herd).
pub struct UdsListener {
    pub fd: i32,

    pub fn close(*_) {
        if (_.fd >= 0) {
            * = linux.close(_.fd);
            _.fd = -1;
        }
    }
}

/// Creates a non-blocking `AF_UNIX` stream listener at `path` (unlinking any stale socket file first).
/// Path length must be 1..107 bytes (POSIX `sockaddr_un.sun_path` limit).
pub fn createUdsListener(path: []const u8, backlog: u31): UringError!UdsListener {
    if (path.len == 0 || path.len >= 108) return UringError.BindFailed;

    // Remove any stale socket file at `path` (ignore ENOENT).
    let path_z: [108]u8 = [u8(0); 108];
    @memcpy(path_z[0..path.len], path);
    * = unsafe { linux.unlink(@ptrCast(&path_z[0])) };

    const sock_type: u32 = linux.SOCK.STREAM | linux.SOCK.NONBLOCK | linux.SOCK.CLOEXEC;
    const rc = linux.socket(linux.AF.UNIX, sock_type, 0);
    const signed: isize = @bitCast(rc);
    if (signed < 0) return UringError.SocketFailed;
    const fd: i32 = signed as i32;

    let addr: linux.sockaddr.un = .{
        .family = linux.AF.UNIX,
        .path = path_z,
    };
    const bind_rc = unsafe { linux.bind(fd, @ptrCast(&addr), @sizeOf(linux.sockaddr.un)) };
    const bind_signed: isize = @bitCast(bind_rc);
    if (bind_signed < 0) {
        * = linux.close(fd);
        return UringError.BindFailed;
    }

    const listen_rc = linux.listen(fd, backlog);
    const listen_signed: isize = @bitCast(listen_rc);
    if (listen_signed < 0) {
        * = linux.close(fd);
        return UringError.ListenFailed;
    }

    return UdsListener{ fd: fd };
}

/// Connects a blocking/non-blocking `AF_UNIX` stream client socket to `path`.
pub fn connectUdsClient(path: []const u8, non_blocking: bool): UringError!i32 {
    if (path.len == 0 || path.len >= 108) return UringError.SocketFailed;
    let path_z: [108]u8 = [u8(0); 108];
    @memcpy(path_z[0..path.len], path);

    let sock_type: u32 = linux.SOCK.STREAM | linux.SOCK.CLOEXEC;
    if (non_blocking) {
        sock_type |= linux.SOCK.NONBLOCK;
    }
    const rc = linux.socket(linux.AF.UNIX, sock_type, 0);
    const signed: isize = @bitCast(rc);
    if (signed < 0) return UringError.SocketFailed;
    const fd: i32 = signed as i32;

    let addr: linux.sockaddr.un = .{
        .family = linux.AF.UNIX,
        .path = path_z,
    };
    const conn_rc = unsafe { linux.connect(fd, @ptrCast(&addr), @sizeOf(linux.sockaddr.un)) };
    const conn_signed: isize = @bitCast(conn_rc);
    // Allow EINPROGRESS (-115) when non_blocking is true
    if (conn_signed < 0 && !(non_blocking && conn_signed == -115)) {
        * = linux.close(fd);
        return UringError.SocketFailed;
    }
    return fd;
}

// ============================================================================
// 6. Zero-Alloc O(1) Connection Slot Arena (for io_uring / epoll user_data)
// ============================================================================

const SLOT_NONE: u32 = 0xFFFFFFFF;

pub struct FixedSlotArena {
    alloc: std.mem.Allocator,
    next_free: []u32,
    in_use: []bool,
    free_head: u32,
    active_count: usize,

    pub static fn init(alloc: std.mem.Allocator, cap: usize): UringError!FixedSlotArena {
        if (cap == 0 || cap >= (SLOT_NONE as usize)) {
            return UringError.OutOfMemory;
        }
        let next_free = unsafe { alloc.alloc(u32, cap) catch return UringError.OutOfMemory };
        errdefer unsafe { alloc.free(next_free); }
        let in_use = unsafe { alloc.alloc(bool, cap) catch return UringError.OutOfMemory };

        let i: usize = 0;
        while (i < cap) : (i += 1) {
            next_free[i] = if (i + 1 < cap) ((i + 1) as u32) else SLOT_NONE;
            in_use[i] = false;
        }
        return FixedSlotArena{
            alloc: alloc,
            next_free: next_free,
            in_use: in_use,
            free_head: 0,
            active_count: 0,
        };
    }

    pub fn deinit(*_) {
        unsafe {
            _.alloc.free(_.next_free);
            _.alloc.free(_.in_use);
        }
        _.free_head = SLOT_NONE;
        _.active_count = 0;
    }

    pub fn capacity(): usize {
        return _.in_use.len;
    }

    pub fn activeCount(): usize {
        return _.active_count;
    }

    pub fn allocSlot(*_): usize? {
        if (_.free_head == SLOT_NONE) return null;
        const idx: usize = _.free_head as usize;
        _.free_head = _.next_free[idx];
        _.next_free[idx] = SLOT_NONE;
        _.in_use[idx] = true;
        _.active_count += 1;
        return idx;
    }

    pub fn releaseSlot(*_, idx: usize): bool {
        if (idx >= _.in_use.len || !_.in_use[idx]) return false;
        _.in_use[idx] = false;
        _.next_free[idx] = _.free_head;
        _.free_head = idx as u32;
        _.active_count -= 1;
        return true;
    }

    pub fn isActive(idx: usize): bool {
        if (idx >= _.in_use.len) return false;
        return _.in_use[idx];
    }
}
