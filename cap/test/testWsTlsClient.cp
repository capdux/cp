// cap/test/testWsTlsClient.cp
// Real live loopback RFC 6455 `ws://` & `wss://` integration test for `cap:ws` (`WsClient`).
// Verifies:
//   1. Live `ws://127.0.0.1:<port>/echo?v=1`: subprotocol negotiation, custom headers, text echo,
//      binary echo, Ping/Pong, multi-frame fragmentation with interleaved Ping auto-Pong,
//      >64KB 64-bit extended payload length framing, and graceful Close.
//   2. Live `wss://127.0.0.1:<port>/echo` with `insecure: true`: text + binary echo over TLS.
//   3. Live `wss://127.0.0.1:<port>/echo` with `ca_file` + `verify_hostname: true` (SAN IP:127.0.0.1).
//   4. Live `wss://127.0.0.1:<port>/echo` with in-memory `ca_pem` + `verify_hostname: true`.
//   5. Live `wss://127.0.0.1:<port>/echo` with default strict options (`insecure: false, ca_file: ""`):
//      verifies untrusted self-signed cert is REJECTED with `WsClientError.TlsHandshakeFailed`.
//   6. Invalid URL rejection (`WsClientError.InvalidUrl`).
//   7. `std.heap.DebugAllocator` 0-leak verification across all client operations.

const std = @import("std");
import { OwnedBytes } from "cap:col";
import { TlsCertStore, TlsConn } from "cap:crypto";
import {
    Opcode,
    Mask,
    FrameHeader,
    FrameBuilder,
    ClosePayload,
    WebSocketHandshake,
    WsClientError,
    WsRecvKind,
    WsClientOptions,
    WsClient,
} from "cap:ws";

@c {
    fn system(command: [*:0]const u8): c_int;
    fn getpid(): c_int;
    fn unlink(pathname: [*:0]const u8): c_int;
}

@c struct LoopbackAddrIn {
    sin_family: u16,
    sin_port: u16,
    sin_addr: u32,
    sin_zero: [8]u8,
}

const AF_INET_C: c_int = 2;
const SOCK_STREAM_C: c_int = 1;
const SOL_SOCKET_C: c_int = 1;
const SO_REUSEADDR_C: c_int = 2;

fn assertCond(ok: bool, msg: []const u8) {
    if (!ok) {
        std.debug.print("ASSERT FAILED: {s}\n", .{msg});
        @panic("testWsTlsClient assertion failed");
    }
}

fn bindLoopbackListener(): (struct { fd: i32, port: u16 })! {
    const fd = std.c.socket(AF_INET_C, SOCK_STREAM_C, 0);
    if (fd < 0) return error.SocketFailed;

    let one: c_int = 1;
    const one_bytes = std.mem.asBytes(&one);
    * = std.c.setsockopt(fd, SOL_SOCKET_C, SO_REUSEADDR_C, one_bytes.ptr, @intCast(one_bytes.len));

    // 127.0.0.1 in network byte order (0x0100007F on little-endian)
    const loopback_ip_be: u32 = std.mem.nativeToBig(u32, 0x7F000001);
    let addr = LoopbackAddrIn{
        sin_family: 2,
        sin_port: 0,
        sin_addr: loopback_ip_be,
        sin_zero: [0; 8],
    };

    const bind_rc = std.c.bind(fd, unsafe { @ptrCast(&addr) }, @sizeOf(LoopbackAddrIn));
    if (bind_rc != 0) {
        * = std.c.close(fd);
        return error.BindFailed;
    }

    if (std.c.listen(fd, 16) != 0) {
        * = std.c.close(fd);
        return error.ListenFailed;
    }

    let bound_addr = LoopbackAddrIn{
        sin_family: 0,
        sin_port: 0,
        sin_addr: 0,
        sin_zero: [0; 8],
    };
    let addr_len: std.c.socklen_t = @sizeOf(LoopbackAddrIn);
    if (std.c.getsockname(fd, unsafe { @ptrCast(&bound_addr) }, &addr_len) != 0) {
        * = std.c.close(fd);
        return error.GetsocknameFailed;
    }

    const port = std.mem.bigToNative(u16, bound_addr.sin_port);
    return .{ .fd = fd, .port = port };
}

fn sendAllPlain(fd: i32, data: []const u8): bool {
    let sent: usize = 0;
    while (sent < data.len) {
        const n = std.c.send(fd, data.ptr + sent, data.len - sent, 0);
        if (n <= 0) return false;
        const w: usize = @intCast(n);
        sent += w;
    }
    return true;
}

fn recvChunkConn(fd: i32, tls_opt: (*TlsConn)?, buf: []u8): usize {
    if (tls := tls_opt) {
        return tls.read(buf) catch 0;
    }
    const n = std.c.recv(fd, buf.ptr, buf.len, 0);
    if (n <= 0) return 0;
    return @intCast(n);
}

fn sendAllConn(fd: i32, tls_opt: (*TlsConn)?, data: []const u8): bool {
    if (tls := tls_opt) {
        tls.writeAll(data) catch return false;
        return true;
    }
    return sendAllPlain(fd, data);
}

fn handleWsEchoSession(fd: i32, tls_opt: (*TlsConn)?, alloc: std.mem.Allocator) {
    let rx = OwnedBytes.init(alloc);
    let tmp: [4096]u8 = undefined;

    // 1. Read HTTP/1.1 Upgrade request
    let hdr_end_opt: usize? = null;
    while (hdr_end_opt == null) {
        const n = recvChunkConn(fd, tls_opt, &tmp);
        if (n == 0) return;
        rx.appendSlice(tmp[0..n]) catch return;
        hdr_end_opt = std.mem.indexOf(u8, rx.asSlice(), "\r\n\r\n");
        if (rx.len > 32768) return;
    }

    const hdr_end = hdr_end_opt.?;
    const req = WebSocketHandshake.validateClientUpgradeRequest(rx.asSlice()[0 .. hdr_end + 4]) catch return;

    // Select first offered subprotocol if present
    let sel_proto: ([]const u8)? = null;
    if (req.protocol.len > 0) {
        if (comma := std.mem.indexOfScalar(u8, req.protocol, ',')) {
            sel_proto = std.mem.trim(u8, req.protocol[0..comma], " \t");
        } else {
            sel_proto = std.mem.trim(u8, req.protocol, " \t");
        }
    }

    let resp_buf: [512]u8 = undefined;
    const resp = WebSocketHandshake.buildServerUpgradeResponse(&resp_buf, req.key, sel_proto) catch return;
    if (!sendAllConn(fd, tls_opt, resp)) return;

    // Advance rx past HTTP upgrade headers
    let rx_pos: usize = hdr_end + 4;

    // 2. RFC 6455 frame echo loop
    while (true) {
        // Ensure at least 2 bytes
        while (rx.len - rx_pos < 2) {
            const n = recvChunkConn(fd, tls_opt, &tmp);
            if (n == 0) return;
            rx.appendSlice(tmp[0..n]) catch return;
        }

        let hdr = FrameHeader{};
        let decoded_ok = false;
        while (!decoded_ok) {
            const avail = rx.asSlice()[rx_pos..];
            const h = FrameHeader.decode(avail) catch e => {
                if (e == error.IncompleteHeader) {
                    const n = recvChunkConn(fd, tls_opt, &tmp);
                    if (n == 0) return;
                    rx.appendSlice(tmp[0..n]) catch return;
                    continue;
                }
                return;
            };
            hdr = h;
            decoded_ok = true;
        }

        const total_frame = hdr.header_len + hdr.payload_len;
        while (rx.len - rx_pos < total_frame) {
            const n = recvChunkConn(fd, tls_opt, &tmp);
            if (n == 0) return;
            rx.appendSlice(tmp[0..n]) catch return;
        }

        let payload = OwnedBytes.init(alloc);
        if (hdr.payload_len > 0) {
            payload.appendSlice(rx.asSlice()[rx_pos + hdr.header_len .. rx_pos + total_frame]) catch return;
            if (hdr.masked) {
                Mask.apply(payload.asMutSlice(), hdr.mask_key);
            }
        }
        rx_pos += total_frame;
        if (rx_pos >= rx.len) {
            rx.clearRetainingCapacity();
            rx_pos = 0;
        }

        const pslice = payload.asSlice();

        if (hdr.opcode == .Ping) {
            let out_f: [256]u8 = undefined;
            const flen = FrameBuilder.buildPongReply(&out_f, pslice, null) catch return;
            if (!sendAllConn(fd, tls_opt, out_f[0..flen])) return;
            continue;
        }

        if (hdr.opcode == .Pong) {
            continue;
        }

        if (hdr.opcode == .Close) {
            let close_code: u16 = 1000;
            if (parsed := ClosePayload.parse(pslice) catch null) {
                close_code = parsed.code;
            }
            let out_f: [256]u8 = undefined;
            const flen = FrameBuilder.buildCloseCode(&out_f, close_code, "echo-bye", null) catch return;
            * = sendAllConn(fd, tls_opt, out_f[0..flen]);
            return;
        }

        if (hdr.opcode == .Text && std.mem.eql(u8, pslice, "FRAG_TEST")) {
            // Send Fragment 1 ("Frag"), interleaved Ping ("hi"), Fragment 2 ("ment!")
            let f1: [64]u8 = undefined;
            const n1 = FrameBuilder.buildFragment(&f1, false, .Text, "Frag", null) catch return;
            if (!sendAllConn(fd, tls_opt, f1[0..n1])) return;

            let fp: [64]u8 = undefined;
            const np = FrameBuilder.buildPing(&fp, "hi", null) catch return;
            if (!sendAllConn(fd, tls_opt, fp[0..np])) return;

            let f2: [64]u8 = undefined;
            const n2 = FrameBuilder.buildContinue(&f2, true, "ment!", null) catch return;
            if (!sendAllConn(fd, tls_opt, f2[0..n2])) return;
            continue;
        }

        if (hdr.opcode == .Text && std.mem.eql(u8, pslice, "LARGE_TEST")) {
            // Send 70,000 bytes (requires 64-bit extended payload length header!)
            const big_len: usize = 70_000;
            let big_body = OwnedBytes.init(alloc);
            big_body.reserve(big_len) catch return;
            let k: usize = 0;
            while (k < big_len) : (k += 1) {
                const ch: u8 = @intCast('A' + (k % 26));
                big_body.appendByte(ch) catch return;
            }
            let frame_out = OwnedBytes.init(alloc);
            const h_out = FrameHeader{
                .fin = true,
                .opcode = .Text,
                .masked = false,
                .payload_len = big_len,
            };
            let hbuf: [14]u8 = undefined;
            const hlen = h_out.encode(&hbuf) catch return;
            frame_out.appendSlice(hbuf[0..hlen]) catch return;
            frame_out.appendSlice(big_body.asSlice()) catch return;
            if (!sendAllConn(fd, tls_opt, frame_out.asSlice())) return;
            continue;
        }

        // Default echo for Text / Binary
        let out_frame = OwnedBytes.init(alloc);
        const h_echo = FrameHeader{
            .fin = true,
            .opcode = hdr.opcode,
            .masked = false,
            .payload_len = pslice.len,
        };
        let hbuf: [14]u8 = undefined;
        const hlen = h_echo.encode(&hbuf) catch return;
        out_frame.appendSlice(hbuf[0..hlen]) catch return;
        out_frame.appendSlice(pslice) catch return;
        if (!sendAllConn(fd, tls_opt, out_frame.asSlice())) return;
    }
}

struct ServerCtx {
    listen_fd: i32 = -1,
    use_tls: bool = false,
    expected_conns: usize = 1,
    cert_path_buf: [256]u8 = [0; 256],
    cert_path_len: usize = 0,
    key_path_buf: [256]u8 = [0; 256],
    key_path_len: usize = 0,
}

fn serverWorker(ctx: *ServerCtx) {
    let store = TlsCertStore.init();
    defer store.deinit();

    if (ctx.use_tls) {
        const cert_p = ctx.cert_path_buf[0..ctx.cert_path_len];
        const key_p = ctx.key_path_buf[0..ctx.key_path_len];
        store.upsertCertFiles("default", cert_p, key_p) catch {
            std.debug.print("SERVER ERROR: failed to load cert/key PEM\n", .{});
            return;
        };
    }

    let handled: usize = 0;
    while (handled < ctx.expected_conns) : (handled += 1) {
        const cfd = std.c.accept(ctx.listen_fd, null, null);
        if (cfd < 0) break;

        if (ctx.use_tls) {
            let tls_conn = TlsConn.acceptFd(&store, @intCast(cfd)) catch {
                * = std.c.close(cfd);
                continue;
            };
            handleWsEchoSession(cfd, &tls_conn, std.heap.page_allocator);
            tls_conn.close();
        } else {
            handleWsEchoSession(cfd, null, std.heap.page_allocator);
            * = std.c.close(cfd);
        }
    }
}

fn readSmallFile(path: []const u8, out: *OwnedBytes): bool {
    let path_z: [256]u8 = [0; 256];
    if (path.len == 0 || path.len >= 255) return false;
    @memcpy(path_z[0..path.len], path);
    path_z[path.len] = 0;
    const fd = std.c.open(unsafe { @ptrCast(&path_z[0]) }, .{});
    if (fd < 0) return false;
    defer {
        * = std.c.close(fd);
    }
    let buf: [4096]u8 = undefined;
    while (true) {
        const n = std.c.read(fd, &buf, buf.len);
        if (n < 0) return false;
        if (n == 0) break;
        const got: usize = @intCast(n);
        out.appendSlice(buf[0..got]) catch return false;
    }
    return true;
}

fn copyStrToBuf(dst: []u8, src: []const u8): usize {
    const n = if (src.len < dst.len) src.len else dst.len;
    @memcpy(dst[0..n], src[0..n]);
    return n;
}

fn runAllTests(alloc: std.mem.Allocator)! {
    // Generate ephemeral self-signed X.509 cert with SAN IP:127.0.0.1 & DNS:localhost
    const pid = unsafe { getpid() };
    let cert_path_arr: [128]u8 = [0; 128];
    let key_path_arr: [128]u8 = [0; 128];
    const cert_path = std.fmt.bufPrint(cert_path_arr[0..127], "/tmp/cap_ws_tls_{d}_cert.pem", .{pid}) catch unreachable;
    const key_path = std.fmt.bufPrint(key_path_arr[0..127], "/tmp/cap_ws_tls_{d}_key.pem", .{pid}) catch unreachable;
    cert_path_arr[cert_path.len] = 0;
    key_path_arr[key_path.len] = 0;

    let cmd_arr: [512]u8 = [0; 512];
    const cmd = std.fmt.bufPrint(
        cmd_arr[0..511],
        "openssl req -x509 -newkey rsa:2048 -nodes -keyout {s} -out {s} -days 1 -subj '/CN=127.0.0.1' -addext 'subjectAltName=IP:127.0.0.1,DNS:localhost' >/dev/null 2>&1",
        .{ key_path, cert_path },
    ) catch unreachable;
    cmd_arr[cmd.len] = 0;

    const gen_rc = unsafe { system(@ptrCast(&cmd_arr[0])) };
    assertCond(gen_rc == 0, "openssl self-signed cert generation succeeded");
    defer {
        * = unsafe { unlink(@ptrCast(&cert_path_arr[0])) };
        * = unsafe { unlink(@ptrCast(&key_path_arr[0])) };
    }

    let cert_pem = OwnedBytes.init(alloc);
    assertCond(readSmallFile(cert_path, &cert_pem), "read generated cert PEM");
    assertCond(cert_pem.len > 100, "cert PEM non-empty");

    // =========================================================================
    // Test 1: Live plain `ws://127.0.0.1:<port>/echo?v=1`
    // =========================================================================
    {
        const listener = try bindLoopbackListener();
        defer {
            * = std.c.close(listener.fd);
        }

        let srv_ctx = ServerCtx{
            listen_fd: listener.fd,
            use_tls: false,
            expected_conns: 1,
        };
        const srv_thread = try std.Thread.spawn(.{}, serverWorker, .{&srv_ctx});

        let url_buf: [128]u8 = undefined;
        const url = std.fmt.bufPrint(&url_buf, "ws://127.0.0.1:{d}/echo?v=1", .{listener.port}) catch unreachable;

        let client = try WsClient.connect(alloc, url, WsClientOptions{
            origin: "http://127.0.0.1",
            protocols: "chat, superchat",
            cookie: "sid=abc123",
            extra_headers: "X-CapSurf-Test: 1\r\n",
        });

        assertCond(!client.isClosed(), "ws client open after connect");
        assertCond(std.mem.eql(u8, client.selectedProtocol(), "chat"), "subprotocol negotiated == chat");

        // 1a. Text echo
        try client.sendText("Hello");
        {
            const msg = try client.recv();
            assertCond(msg.kind == .Text, "ws recv kind == Text");
            assertCond(std.mem.eql(u8, msg.asSlice(), "Hello"), "ws text echo == Hello");
        }

        // 1b. Binary echo
        const bin_data: [6]u8 = [0xDE, 0xAD, 0xBE, 0xEF, 0x00, 0xFF];
        try client.sendBinary(&bin_data);
        {
            const msg = try client.recv();
            assertCond(msg.kind == .Binary, "ws recv kind == Binary");
            assertCond(std.mem.eql(u8, msg.asSlice(), &bin_data), "ws binary echo exact match");
        }

        // 1c. Ping -> Pong
        try client.sendPing("ping-42");
        {
            const msg = try client.recv();
            assertCond(msg.kind == .Pong, "ws recv kind == Pong");
            assertCond(std.mem.eql(u8, msg.asSlice(), "ping-42"), "ws pong echo == ping-42");
        }

        // 1d. Fragmented message reassembly + interleaved Ping auto-Pong
        try client.sendText("FRAG_TEST");
        {
            const msg = try client.recv();
            assertCond(msg.kind == .Text, "ws fragmented recv kind == Text");
            assertCond(std.mem.eql(u8, msg.asSlice(), "Fragment!"), "ws fragmented payload == Fragment!");
        }

        // 1e. >64KB 64-bit extended payload length frame
        try client.sendText("LARGE_TEST");
        {
            const msg = try client.recv();
            assertCond(msg.kind == .Text, "ws large recv kind == Text");
            assertCond(msg.asSlice().len == 70_000, "ws large payload len == 70000");
            assertCond(msg.asSlice()[0] == 'A' && msg.asSlice()[69_999] == @as(u8, @intCast('A' + (69_999 % 26))), "ws large payload bytes match");
        }

        client.close(1000, "bye");
        assertCond(client.isClosed(), "ws client closed after close()");
        srv_thread.join();
        std.debug.print("[PASS] Test 1: live ws:// echo + binary + ping/pong + frag + 70KB + close\n", .{});
    }

    // =========================================================================
    // Tests 2-5: Live TLS `wss://127.0.0.1:<port>/echo`
    //   2. insecure: true
    //   3. ca_file + insecure: false + verify_hostname: true (IP SAN 127.0.0.1)
    //   4. ca_pem  + insecure: false + verify_hostname: true (in-memory PEM CA)
    //   5. default strict options -> MUST reject untrusted self-signed cert
    // =========================================================================
    {
        const listener = try bindLoopbackListener();
        defer {
            * = std.c.close(listener.fd);
        }

        let srv_ctx = ServerCtx{
            listen_fd: listener.fd,
            use_tls: true,
            expected_conns: 4,
        };
        srv_ctx.cert_path_len = copyStrToBuf(srv_ctx.cert_path_buf[0..], cert_path);
        srv_ctx.key_path_len = copyStrToBuf(srv_ctx.key_path_buf[0..], key_path);

        const srv_thread = try std.Thread.spawn(.{}, serverWorker, .{&srv_ctx});

        let wss_url_buf: [128]u8 = undefined;
        const wss_url = std.fmt.bufPrint(&wss_url_buf, "wss://127.0.0.1:{d}/echo", .{listener.port}) catch unreachable;

        // Test 2: wss:// with insecure: true
        {
            let client = try WsClient.connect(alloc, wss_url, WsClientOptions{
                insecure: true,
            });
            try client.sendText("Hello");
            const msg = try client.recv();
            assertCond(msg.kind == .Text && std.mem.eql(u8, msg.asSlice(), "Hello"), "wss insecure echo == Hello");
            client.close(1000, "done");
            assertCond(client.isClosed(), "wss insecure closed");
            std.debug.print("[PASS] Test 2: live wss:// (insecure: true) echo + close\n", .{});
        }

        // Test 3: wss:// with custom ca_file + strict verification + IP SAN hostname check
        {
            let client = try WsClient.connect(alloc, wss_url, WsClientOptions{
                ca_file: cert_path,
                insecure: false,
                verify_hostname: true,
            });
            try client.sendText("Hello Custom CA File");
            const msg = try client.recv();
            assertCond(msg.kind == .Text && std.mem.eql(u8, msg.asSlice(), "Hello Custom CA File"), "wss ca_file echo");
            client.close(1000, "ca-file-ok");
            std.debug.print("[PASS] Test 3: live wss:// (ca_file + verify_hostname: true) echo + close\n", .{});
        }

        // Test 4: wss:// with in-memory custom ca_pem + strict verification + IP SAN hostname check
        {
            let client = try WsClient.connect(alloc, wss_url, WsClientOptions{
                ca_pem: cert_pem.asSlice(),
                insecure: false,
                verify_hostname: true,
            });
            try client.sendText("Hello Custom CA PEM");
            const msg = try client.recv();
            assertCond(msg.kind == .Text && std.mem.eql(u8, msg.asSlice(), "Hello Custom CA PEM"), "wss ca_pem echo");
            client.close(1000, "ca-pem-ok");
            std.debug.print("[PASS] Test 4: live wss:// (ca_pem + verify_hostname: true) echo + close\n", .{});
        }

        // Test 5: wss:// with default strict options -> MUST reject untrusted self-signed cert
        {
            const rejected_tls = expectConnectError(alloc, wss_url, WsClientOptions{}, WsClientError.TlsHandshakeFailed);
            assertCond(rejected_tls, "strict wss:// rejected untrusted cert with TlsHandshakeFailed");
            std.debug.print("[PASS] Test 5: live wss:// default strict options rejected untrusted self-signed cert\n", .{});
        }

        srv_thread.join();
    }

    // =========================================================================
    // Test 6: Invalid URL rejection
    // =========================================================================
    {
        const bad_scheme = expectConnectError(alloc, "http://127.0.0.1:80/", WsClientOptions{}, WsClientError.InvalidUrl);
        assertCond(bad_scheme, "http:// rejected with InvalidUrl");

        const bad_frag = expectConnectError(alloc, "ws://127.0.0.1:80/#frag", WsClientOptions{}, WsClientError.InvalidUrl);
        assertCond(bad_frag, "ws://#frag rejected with InvalidUrl");
        std.debug.print("[PASS] Test 6: invalid URL rejection\n", .{});
    }
}

fn expectConnectError(
    alloc: std.mem.Allocator,
    url: []const u8,
    opts: WsClientOptions,
    expected: WsClientError,
): bool {
    let client = WsClient.connect(alloc, url, opts) catch e => {
        if (e != expected) {
            std.debug.print("Expected error {any}, got {any}\n", .{ expected, e });
            return false;
        }
        return true;
    };
    client.close(1000, "unexpected");
    return false;
}

pub fn main()! {
    let gpa = std.heap.DebugAllocator(.{}){};
    try runAllTests(gpa.allocator());
    const leak_status = gpa.deinit();
    assertCond(leak_status == .ok, "DebugAllocator detected 0 memory leaks");
    std.debug.print("ALL testWsTlsClient TESTS PASSED (0 leaks)\n", .{});
}
