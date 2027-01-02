// cap/test/testTlsDynAlpn.cp — Unit & loopback TLS verification for cap:crypto/tlsDyn ALPN & read() error classification.
import std from "std";
import {
    TlsDynError,
    TlsDynOptions,
    TlsDynSession,
    TlsDynClient,
    tlsDynIsAvailable,
} from "cap:crypto/tlsDyn";

fn assertTrue(cond: bool, msg: []const u8) {
    if (!cond) {
        std.debug.print("FAIL: {s}\n", .{msg});
        std.process.exit(1);
    }
}

fn isInvalidAlpn(err: TlsDynError): bool {
    return switch (err) {
        TlsDynError.InvalidAlpn => true,
        else => false,
    };
}

fn isReadFailed(err: TlsDynError): bool {
    return switch (err) {
        TlsDynError.ReadFailed => true,
        else => false,
    };
}

fn isWriteFailed(err: TlsDynError): bool {
    return switch (err) {
        TlsDynError.WriteFailed => true,
        else => false,
    };
}

fn isWantRead(err: TlsDynError): bool {
    return switch (err) {
        TlsDynError.WantRead => true,
        else => false,
    };
}

fn parsePortFromEnv(): u16 {
    const raw_opt = std.c.getenv("TLSDYN_TEST_PORT");
    if (raw := raw_opt) {
        const s = std.mem.span(raw);
        if (s.len == 0) return 0;
        return std.fmt.parseInt(u16, s, 10) catch 0;
    }
    return 0;
}

fn connectLoopback(port: u16): i32 {
    const fd = std.c.socket(std.c.AF.INET, std.c.SOCK.STREAM, 0);
    if (fd < 0) return -1;

    const SockAddrIn = std.c.sockaddr.in;
    let addr = std.mem.zeroes(SockAddrIn);
    addr.family = std.c.AF.INET;
    addr.port = std.mem.nativeToBig(u16, port);
    addr.addr = std.mem.nativeToBig(u32, 0x7f000001);
    const rc = unsafe { std.c.connect(fd, @ptrCast(&addr), @sizeOf(SockAddrIn)) };
    if (rc != 0) {
        * = std.c.close(fd);
        return -1;
    }
    return fd;
}

fn setNonBlocking(fd: i32, enable: bool): bool {
    const F_GETFL: c_int = 3;
    const F_SETFL: c_int = 4;
    const O_NONBLOCK: c_int = 2048; // Linux x86_64/aarch64 O_NONBLOCK (04000)
    const flags = std.c.fcntl(fd, F_GETFL, @as(c_int, 0));
    if (flags < 0) return false;
    const next_flags = if (enable) (flags | O_NONBLOCK) else (flags & ~O_NONBLOCK);
    return std.c.fcntl(fd, F_SETFL, next_flags) == 0;
}

fn testOfflineOptionsAndAlpnValidation() {
    // 1. Default options
    const def_opts = TlsDynOptions{};
    assertTrue(def_opts.verify_peer, "default verify_peer must be true");
    assertTrue(def_opts.verify_hostname, "default verify_hostname must be true");
    assertTrue(def_opts.alpn_protos.len == 0, "default alpn_protos must be empty");

    // 2. Wire-format ALPN options
    const h2_alpn = "\x02h2\x08http/1.1";
    const opts = TlsDynOptions{
        verify_peer: true,
        verify_hostname: true,
        alpn_protos: h2_alpn,
    };
    assertTrue(std.mem.eql(u8, opts.alpn_protos, h2_alpn), "alpn_protos field preserved");

    // 3. Runtime libssl availability
    assertTrue(tlsDynIsAvailable(), "tlsDynIsAvailable() must be true");
    assertTrue(TlsDynClient.isAvailable(), "TlsDynClient.isAvailable() must be true");

    // 4. Malformed ALPN wire-format rejected with InvalidAlpn
    let got_zero_len_err = false;
    * = TlsDynSession.connect(0, "example.com", TlsDynOptions{ alpn_protos: "\x00" }) catch |e| {
        got_zero_len_err = isInvalidAlpn(e);
    };
    assertTrue(got_zero_len_err, "zero-length ALPN entry must return InvalidAlpn");

    let got_trunc_err = false;
    * = TlsDynSession.connect(0, "example.com", TlsDynOptions{ alpn_protos: "\x05h2" }) catch |e| {
        got_trunc_err = isInvalidAlpn(e);
    };
    assertTrue(got_trunc_err, "truncated ALPN entry must return InvalidAlpn");

    let got_second_trunc_err = false;
    * = TlsDynSession.connect(0, "example.com", TlsDynOptions{ alpn_protos: "\x02h2\x08http" }) catch |e| {
        got_second_trunc_err = isInvalidAlpn(e);
    };
    assertTrue(got_second_trunc_err, "truncated second ALPN entry must return InvalidAlpn");

    // 5. Valid ALPN wire-format with invalid fd proceeds past ALPN validation
    let got_connect_err = false;
    * = TlsDynSession.connect(-1, "example.com", TlsDynOptions{ alpn_protos: h2_alpn }) catch |e| {
        got_connect_err = switch (e) {
            TlsDynError.SessionInitFailed, TlsDynError.HandshakeFailed => true,
            else => false,
        };
    };
    assertTrue(got_connect_err, "valid ALPN on invalid fd must fail at session/handshake");

    // 6. Unconnected / closed session error classification & selectedAlpn safety
    let empty_sess = TlsDynSession{};
    let alpn_buf: [32]u8 = undefined;
    assertTrue(empty_sess.selectedAlpn(&alpn_buf).len == 0, "unconnected selectedAlpn must be empty");
    assertTrue(empty_sess.selectedAlpn(alpn_buf[0..0]).len == 0, "empty out slice selectedAlpn must be empty");

    let rbuf: [16]u8 = undefined;
    const zero_read = empty_sess.read(rbuf[0..0]) catch 99;
    assertTrue(zero_read == 0, "read on empty slice must return 0");

    let got_read_fail = false;
    * = empty_sess.read(&rbuf) catch |e| {
        got_read_fail = isReadFailed(e);
    };
    assertTrue(got_read_fail, "read on closed/null session must return ReadFailed");

    let got_write_fail = false;
    * = empty_sess.write("abc") catch |e| {
        got_write_fail = isWriteFailed(e);
    };
    assertTrue(got_write_fail, "write on closed/null session must return WriteFailed");
}

fn testLoopbackTlsAlpnAndReadStates(port: u16) {
    const fd = connectLoopback(port);
    assertTrue(fd >= 0, "loopback TCP connect failed");
    defer {
        * = std.c.close(fd);
    }

    const opts = TlsDynOptions{
        verify_peer: false,
        verify_hostname: false,
        alpn_protos: "\x02h2\x08http/1.1",
    };
    let sess = TlsDynSession.connect(fd, "localhost", opts) catch {
        assertTrue(false, "loopback TLS handshake failed");
        return;
    };
    defer sess.close();

    // 1. Verify negotiated ALPN == "h2"
    let alpn_buf: [32]u8 = undefined;
    const proto = sess.selectedAlpn(&alpn_buf);
    assertTrue(std.mem.eql(u8, proto, "h2"), "negotiated ALPN must be 'h2'");

    // 2. Verify truncation safety & empty out slice
    const short_proto = sess.selectedAlpn(alpn_buf[0..1]);
    assertTrue(std.mem.eql(u8, short_proto, "h"), "short out buffer must safely truncate ALPN");
    assertTrue(sess.selectedAlpn(alpn_buf[0..0]).len == 0, "empty out slice must return empty");

    // 3. Non-blocking read before server sends data -> WantRead
    assertTrue(setNonBlocking(fd, true), "failed to set O_NONBLOCK");
    let rbuf: [64]u8 = undefined;
    let got_want_read = false;
    * = sess.read(&rbuf) catch |e| {
        got_want_read = isWantRead(e);
    };
    assertTrue(got_want_read, "non-blocking read with no pending data must return WantRead");

    // 4. Switch back to blocking, trigger server reply + clean TLS close_notify
    assertTrue(setNonBlocking(fd, false), "failed to restore blocking mode");
    sess.writeAll("PING") catch {
        assertTrue(false, "writeAll PING failed");
        return;
    };

    const n = sess.read(&rbuf) catch {
        assertTrue(false, "read PONG-H2 failed");
        return;
    };
    assertTrue(n == 7, "expected 7 bytes 'PONG-H2'");
    assertTrue(std.mem.eql(u8, rbuf[0..n], "PONG-H2"), "payload must equal 'PONG-H2'");

    // 5. Clean TLS EOF (SSL_ERROR_ZERO_RETURN) -> returns 0 without error
    const eof_n = sess.read(&rbuf) catch {
        assertTrue(false, "clean TLS close_notify EOF must return 0, not error");
        return;
    };
    assertTrue(eof_n == 0, "clean TLS EOF must return 0");

    // 6. After close(), read() must return ReadFailed
    sess.close();
    let got_closed_err = false;
    * = sess.read(&rbuf) catch |e| {
        got_closed_err = isReadFailed(e);
    };
    assertTrue(got_closed_err, "read after close() must return ReadFailed");
}

pub fn main()! {
    testOfflineOptionsAndAlpnValidation();
    const port = parsePortFromEnv();
    if (port > 0) {
        testLoopbackTlsAlpnAndReadStates(port);
        std.debug.print("PASS: testTlsDynAlpn (offline + loopback TLS ALPN/WantRead/EOF)\n", .{});
    } else {
        std.debug.print("PASS: testTlsDynAlpn (offline suite)\n", .{});
    }
}
