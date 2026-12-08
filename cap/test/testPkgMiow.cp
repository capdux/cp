// cap/test/testPkgMiow.cp — Comprehensive tests for miow@0.6.1 package
const std = @import("std");
import { expect } from "cap:test";
import { bytesEq } from "cap:bin";
import {
    WIN_TRUE,
    WIN_FALSE,
    INFINITE,
    SOCKET_ERROR,
    ERROR_SUCCESS,
    ERROR_ACCESS_DENIED,
    ERROR_FILE_NOT_FOUND,
    ERROR_IO_INCOMPLETE,
    WAIT_TIMEOUT,
    WSA_IO_PENDING,
    WSAID_CONNECTEX,
    WSAID_ACCEPTEX,
    WSAID_GETACCEPTEXSOCKADDRS,
    PIPE_ACCESS_INBOUND,
    PIPE_ACCESS_OUTBOUND,
    PIPE_ACCESS_DUPLEX,
    FILE_FLAG_FIRST_PIPE_INSTANCE,
    FILE_FLAG_OVERLAPPED,
    PIPE_TYPE_MESSAGE,
    PIPE_REJECT_REMOTE_CLIENTS,
    DurationSpec,
    dur2ms,
    cvtBool,
    cvtSocket,
    MiowError,
    MiowErrorKind,
    Overlapped,
    OverlappedState,
    WsaBuf,
    Handle,
    CompletionPort,
    CompletionStatus,
    Ipv4Addr,
    Ipv6Addr,
    SocketAddrV4,
    SocketAddrV6,
    SocketAddr,
    socketAddrToRepr,
    bytesToSocketAddr,
    SocketAddrBuf,
    AcceptAddrsBuf,
    WsaExtension,
    MiowTcpStream,
    MiowTcpListener,
    MiowUdpSocket,
    anonymous,
    PipeMode,
    PipeState,
    NamedPipe,
    NamedPipeBuilder,
    SecurityAttributes,
} from "miow";

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Duration conversion (dur2ms) & error conversion (cvtBool, cvtSocket)
    {
        expect(dur2ms(null) == INFINITE);
        expect(dur2ms(DurationSpec.fromMillis(1)) == 1);
        expect(dur2ms(DurationSpec.fromSecs(2)) == 2000);
        expect(dur2ms(DurationSpec.new(1, 250_000_000)) == 1250);
        expect(dur2ms(DurationSpec.fromSecs(0xFFFF_FFFF_FFFF_FFFF)) == INFINITE - 1);

        expect(cvtBool(WIN_TRUE, 0).isOk());
        const e_to = cvtBool(WIN_FALSE, WAIT_TIMEOUT);
        expect(e_to.isTimeout());
        expect(e_to.rawOsError().? == WAIT_TIMEOUT);

        const s_imm = cvtSocket(0, 12, 0);
        expect(s_imm.isOk());
        expect(s_imm.bytes.? == 12);

        const s_pend = cvtSocket(SOCKET_ERROR, 0, WSA_IO_PENDING);
        expect(s_pend.isPending());
    }

    // 2. Overlapped state, 64-bit offset packing, auto-reset event & WsaBuf
    {
        let ov = Overlapped.zero();
        expect(ov.isIdle());
        expect(ov.offset() == 0);
        expect(ov.event() == 0);
        ov.setOffset(0x0000_0005_1234_5678);
        expect(ov.offset() == 0x0000_0005_1234_5678);
        expect(ov.rawStruct().offset == 0x1234_5678);
        expect(ov.rawStruct().offset_high == 5);

        let ov_ev = Overlapped.initializeWithAutoresetEvent();
        expect(ov_ev.event() != 0);
        expect(ov_ev.auto_reset_event);
        ov_ev.markPending();
        expect(ov_ev.isPending());
        ov_ev.markCompleted(42, 0);
        expect(ov_ev.isCompleted());
        expect(ov_ev.bytes_transferred == 42);
        expect(ov_ev.consumeEventSignal());
        expect(!ov_ev.consumeEventSignal());

        const wb = WsaBuf.fromSlice("hello");
        expect(wb.len == 5);
        expect(!wb.isEmpty());
    }

    // 3. Handle sync & overlapped read/write
    {
        let h = Handle.newBuffered(alloc);
        defer h.deinit();
        expect(h.isValid());
        expect(h.feedReadable("abcdef").isOk());

        let buf: [4]u8 = [0; 4];
        let ov = Overlapped.zero();
        const r1 = h.readOverlapped(buf[0..4], &ov);
        expect(r1.isOk());
        expect(r1.bytes.? == 4);
        expect(bytesEq(buf[0..4], "abcd"));

        const r2 = h.read(buf[0..4]);
        expect(r2.isOk());
        expect(r2.bytes == 2);
        expect(bytesEq(buf[0..2], "ef"));

        // Empty read returns pending
        const r3 = h.readOverlapped(buf[0..4], &ov);
        expect(r3.isPending());
        const qr = h.getOverlappedResult(&ov, WIN_FALSE);
        expect(!qr.isOk());
        expect(qr.err.os_code == ERROR_IO_INCOMPLETE);

        const w1 = h.writeOverlapped("xyz", &ov);
        expect(w1.isOk());
        expect(w1.bytes.? == 3);
        expect(bytesEq(h.writtenBytes(), "xyz"));
    }

    // 4. CompletionPort: timeout, post, get, getMany (exact upstream IOCP tests)
    {
        let cp = CompletionPort.new(alloc, 1);
        defer cp.deinit();
        expect(cp.concurrency() == 1);

        // Empty port times out with WAIT_TIMEOUT
        const empty_res = cp.get(DurationSpec.fromMillis(1));
        expect(!empty_res.isOk());
        expect(empty_res.err.rawOsError().? == WAIT_TIMEOUT);

        // Single post & get
        expect(cp.post(CompletionStatus.new(1, 2, 0xDEAD)).isOk());
        const got = cp.get(null);
        expect(got.isOk());
        expect(got.status.bytesTransferred() == 1);
        expect(got.status.token() == 2);
        expect(got.status.overlapped() == 0xDEAD);

        // Batch getMany leaves tail slots untouched
        expect(cp.post(CompletionStatus.new(1, 2, 0x100)).isOk());
        expect(cp.post(CompletionStatus.new(4, 5, 0x200)).isOk());
        let list: [4]CompletionStatus = [
            CompletionStatus.zero(),
            CompletionStatus.zero(),
            CompletionStatus.zero(),
            CompletionStatus.zero(),
        ];
        const many = cp.getMany(list[0..4], null);
        expect(many.isOk());
        expect(many.count == 2);
        expect(list[0].bytesTransferred() == 1);
        expect(list[0].token() == 2);
        expect(list[0].overlapped() == 0x100);
        expect(list[1].bytesTransferred() == 4);
        expect(list[1].token() == 5);
        expect(list[1].overlapped() == 0x200);
        expect(list[2].isZero());
    }

    // 5. WinSock SOCKADDR_IN / SOCKADDR_IN6 wire-format encoding (exact upstream byte vectors)
    {
        const v4 = SocketAddr.fromV4(SocketAddrV4.new(Ipv4Addr.new(3, 4, 5, 6), 0xABCD));
        const r4 = socketAddrToRepr(v4);
        expect(r4.len == 16);
        const expected_v4: [16]u8 = [2, 0, 0xAB, 0xCD, 3, 4, 5, 6, 0, 0, 0, 0, 0, 0, 0, 0];
        expect(bytesEq(r4.asSlice(), expected_v4[0..16]));
        const dec4 = bytesToSocketAddr(r4.asSlice(), r4.len).?;
        expect(dec4.eql(v4));

        const v6 = SocketAddr.fromV6(SocketAddrV6.new(
            Ipv6Addr.new(0x0102, 0x0304, 0x0506, 0x0708, 0x090A, 0x0B0C, 0x0D0E, 0x0F10),
            0xABCD,
            0x12345678,
            0x87654321,
        ));
        const r6 = socketAddrToRepr(v6);
        expect(r6.len == 28);
        const expected_v6: [28]u8 = [
            23, 0,
            0xAB, 0xCD,
            0x78, 0x56, 0x34, 0x12,
            0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08,
            0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F, 0x10,
            0x21, 0x43, 0x65, 0x87,
        ];
        expect(bytesEq(r6.asSlice(), expected_v6[0..28]));
        const dec6 = bytesToSocketAddr(r6.asSlice(), r6.len).?;
        expect(dec6.eql(v6));

        // SocketAddrBuf & AcceptAddrsBuf
        let sab = SocketAddrBuf.new();
        sab.writeAddr(v4);
        expect(sab.toSocketAddr().?.eql(v4));

        let aab = AcceptAddrsBuf.new();
        expect(aab.localAddrStride() == 144);
        aab.setAddrs(v4, v6);
        const parsed = aab.parse();
        expect(parsed.local().?.eql(v4));
        expect(parsed.remote().?.eql(v6));

        // WsaExtension GUIDs & pointer cache
        let ext = WsaExtension.connectEx();
        expect(ext.guid.eql(WSAID_CONNECTEX));
        expect(ext.resolve(1) != 0);
        expect(WSAID_ACCEPTEX.data1 == 0xb5367df1);
        expect(WSAID_GETACCEPTEXSOCKADDRS.data1 == 0xb5367df2);
    }

    // 6. Overlapped TCP Stream, TCP Listener Accept, and UDP Socket with IOCP
    {
        let cp = CompletionPort.new(alloc, 1);
        defer cp.deinit();

        const server_addr = SocketAddr.fromV4(SocketAddrV4.new(Ipv4Addr.localhost(), 8080));
        const client_addr = SocketAddr.fromV4(SocketAddrV4.new(Ipv4Addr.localhost(), 54321));

        let listener = MiowTcpListener.bind(alloc, server_addr);
        defer listener.deinit();
        expect(cp.addSocket(10, listener.asRawSocket()).isOk());
        expect(listener.enqueueIncoming(client_addr).isOk());

        let accepted = MiowTcpStream.new(alloc);
        defer accepted.deinit();
        let addrs = AcceptAddrsBuf.new();
        let ov_acc = Overlapped.zero();
        const acc_res = listener.acceptOverlapped(&accepted, &addrs, &ov_acc, &cp);
        expect(acc_res.isOk());
        expect(acc_res.completed_immediately);
        expect(listener.acceptComplete(&accepted).isOk());

        const st_acc = cp.get(null);
        expect(st_acc.isOk());
        expect(st_acc.status.token() == 10);
        expect(st_acc.status.overlapped() == ov_acc.raw());
        const parsed_acc = addrs.parse();
        expect(parsed_acc.local().?.eql(server_addr));
        expect(parsed_acc.remote().?.eql(client_addr));

        // TCP read & write overlapped
        expect(cp.addSocket(11, accepted.asRawSocket()).isOk());
        const d_in: [3]u8 = [1, 2, 3];
        expect(accepted.injectIncoming(d_in[0..3]).isOk());
        let rx: [10]u8 = [0; 10];
        let ov_rd = Overlapped.zero();
        const rd_res = accepted.readOverlapped(rx[0..10], &ov_rd, &cp);
        expect(rd_res.isOk());
        expect(rd_res.bytes.? == 3);
        const st_rd = cp.get(null);
        expect(st_rd.isOk());
        expect(st_rd.status.bytesTransferred() == 3);
        expect(st_rd.status.token() == 11);
        expect(rx[0] == 1 and rx[1] == 2 and rx[2] == 3);

        let ov_wr = Overlapped.zero();
        const d_out: [3]u8 = [4, 5, 6];
        const wr_res = accepted.writeOverlapped(d_out[0..3], &ov_wr, &cp);
        expect(wr_res.isOk());
        expect(wr_res.bytes.? == 3);
        const st_wr = cp.get(null);
        expect(st_wr.isOk());
        expect(st_wr.status.bytesTransferred() == 3);

        // UDP recv_from / send_to overlapped
        let udp = MiowUdpSocket.bind(alloc, server_addr);
        defer udp.deinit();
        expect(cp.addSocket(12, udp.asRawSocket()).isOk());
        const d_udp: [3]u8 = [7, 8, 9];
        expect(udp.enqueueDatagram(client_addr, d_udp[0..3]).isOk());
        let udp_buf: [10]u8 = [0; 10];
        let src_addr = SocketAddrBuf.new();
        let ov_udp = Overlapped.zero();
        const u_rd = udp.recvFromOverlapped(udp_buf[0..10], &src_addr, &ov_udp, &cp);
        expect(u_rd.isOk());
        expect(u_rd.bytes.? == 3);
        expect(src_addr.toSocketAddr().?.eql(client_addr));
        expect(cp.get(null).status.token() == 12);

        const d_udp_out: [2]u8 = [9, 8];
        const u_wr = udp.sendToOverlapped(d_udp_out[0..2], client_addr, &ov_udp, &cp);
        expect(u_wr.isOk());
        expect(udp.sentCount() == 1);
        expect(cp.get(null).status.bytesTransferred() == 2);
    }

    // 7. Anonymous Pipe & NamedPipe / NamedPipeBuilder state machine
    {
        let anon = try anonymous(alloc, 256);
        defer anon.deinit();
        const d_anon: [3]u8 = [1, 2, 3];
        const aw = anon.writer.write(d_anon[0..3]);
        expect(aw.isOk());
        expect(aw.bytes == 3);
        let ab: [10]u8 = [0; 10];
        const ar = anon.reader.read(ab[0..10]);
        expect(ar.isOk());
        expect(ar.bytes == 3);
        expect(ab[0] == 1 and ab[1] == 2 and ab[2] == 3);

        // NamedPipe first-instance enforcement & builder flags
        const pname = "\\\\.\\pipe\\miow_test_pipe_1";
        let created1 = NamedPipe.new(alloc, pname);
        expect(created1.isOk());
        let p1 = created1.pipe.?;
        defer p1.deinit();

        // Second creation with default first(true) fails with ERROR_ACCESS_DENIED
        let dup_fail = NamedPipe.new(alloc, pname);
        expect(!dup_fail.isOk());
        expect(dup_fail.err.os_code == ERROR_ACCESS_DENIED);

        // Creation with first(false) succeeds
        let b2 = NamedPipeBuilder.new(alloc, pname);
        defer b2.deinit();
        * = b2.first(false).acceptRemote(false).pipeMode(PipeMode.Message).maxInstances(4).outBufferSize(4096).inBufferSize(4096);
        expect((b2.dw_open_mode & FILE_FLAG_FIRST_PIPE_INSTANCE) == 0);
        expect((b2.dw_open_mode & FILE_FLAG_OVERLAPPED) != 0);
        expect((b2.dw_open_mode & PIPE_ACCESS_DUPLEX) == PIPE_ACCESS_DUPLEX);
        expect((b2.dw_pipe_mode & PIPE_REJECT_REMOTE_CLIENTS) != 0);
        expect((b2.dw_pipe_mode & PIPE_TYPE_MESSAGE) != 0);

        let created2 = b2.withSecurityAttributes(SecurityAttributes.defaultAttrs());
        expect(created2.isOk());
        let p2 = created2.pipe.?;
        defer p2.deinit();

        // Wait, connect_overlapped, read_overlapped, write_overlapped, disconnect
        expect(NamedPipe.wait(pname, null).isOk());
        expect(NamedPipe.wait("\\\\.\\pipe\\nonexistent", DurationSpec.fromMillis(1)).os_code == ERROR_FILE_NOT_FOUND);

        let cp = CompletionPort.new(alloc, 1);
        defer cp.deinit();
        expect(cp.addHandle(20, p1.asRawHandle()).isOk());
        p1.acceptClientArrival();
        let ov_pc = Overlapped.zero();
        const pc_res = p1.connectOverlapped(&ov_pc, &cp);
        expect(pc_res.isOk());
        expect(pc_res.connected_immediately);
        expect(p1.state == PipeState.Connected);
        expect(cp.get(null).status.token() == 20);

        expect(p1.feedFromClient("ping").isOk());
        let pb: [8]u8 = [0; 8];
        let ov_pr = Overlapped.zero();
        const pr_res = p1.readOverlapped(pb[0..8], &ov_pr, &cp);
        expect(pr_res.isOk());
        expect(pr_res.bytes.? == 4);
        expect(bytesEq(pb[0..4], "ping"));
        expect(cp.get(null).status.bytesTransferred() == 4);

        let ov_pw = Overlapped.zero();
        const pw_res = p1.writeOverlapped("pong", &ov_pw, &cp);
        expect(pw_res.isOk());
        expect(bytesEq(p1.drainToClient(), "pong"));
        expect(cp.get(null).status.bytesTransferred() == 4);
        expect(p1.flush().isOk());
        expect(p1.disconnect().isOk());
        expect(p1.state == PipeState.Disconnected);
    }
}
