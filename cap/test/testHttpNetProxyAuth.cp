// Origin: Inspired by _ref/Moltskin-Browser proxy-bridge.mjs + RFC 9110 CONNECT / RFC 1928 / RFC 1929
// cap/test/testHttpNetProxyAuth.cp
// Comprehensive unit + live loopback integration test for authenticated HTTP CONNECT & SOCKS5
// upstream proxy support in `cap:net` and `cap:http`, with `DebugAllocator` 0-leak verification.

const std = @import("std");
import { OwnedBytes } from "cap:col";
import {
    ProxyScheme,
    ProxyUrl,
    ProxyAuthError,
    ConnectResponse,
    Socks5ClientCodec,
    ProxyDialOptions,
    ProxyTunnelConn,
    Socks5AddrType,
    Socks5ReplyCode,
    buildProxyBasicAuthHeader,
    buildHttpConnectRequest,
    parseHttpConnectResponse,
    shouldBypassProxy,
} from "cap:net";
import {
    HTTPClient,
    Method,
    HttpProxyClientOptions,
    HttpProxyRequestOptions,
    HttpProxyResponse,
    HttpProxyClient,
} from "cap:http";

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

// Module-level atomic listen fds for `spawn.cpu` loopback workers
let g_http_connect_lfd: std.atomic.Value(i32) = std.atomic.Value(i32).init(-1);
let g_socks5_lfd: std.atomic.Value(i32) = std.atomic.Value(i32).init(-1);
let g_http_fwd_lfd: std.atomic.Value(i32) = std.atomic.Value(i32).init(-1);
let g_http_direct_lfd: std.atomic.Value(i32) = std.atomic.Value(i32).init(-1);
let g_socks5_http_lfd: std.atomic.Value(i32) = std.atomic.Value(i32).init(-1);

fn assertCond(ok: bool, msg: []const u8) {
    if (!ok) {
        std.debug.print("ASSERT FAILED: {s}\n", .{msg});
        @panic("testHttpNetProxyAuth assertion failed");
    }
}

fn bindLoopbackListener(): (struct { fd: i32, port: u16 })! {
    const fd = std.c.socket(AF_INET_C, SOCK_STREAM_C, 0);
    if (fd < 0) return error.SocketFailed;

    let one: c_int = 1;
    const one_bytes = std.mem.asBytes(&one);
    * = std.c.setsockopt(fd, SOL_SOCKET_C, SO_REUSEADDR_C, one_bytes.ptr, @intCast(one_bytes.len));

    const loopback_ip_be: u32 = std.mem.nativeToBig(u32, 0x7F000001);
    let addr = LoopbackAddrIn{
        sin_family: 2,
        sin_port: 0,
        sin_addr: loopback_ip_be,
        sin_zero: [0; 8],
    };

    if (std.c.bind(fd, unsafe { @ptrCast(&addr) }, @sizeOf(LoopbackAddrIn)) != 0) {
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

fn sendAllRaw(fd: i32, data: []const u8): bool {
    let sent: usize = 0;
    while (sent < data.len) {
        const n = std.c.send(fd, data.ptr + sent, data.len - sent, 0);
        if (n <= 0) return false;
        const w: usize = @intCast(n);
        sent += w;
    }
    return true;
}

fn recvExactRaw(fd: i32, out: []u8): bool {
    let got: usize = 0;
    while (got < out.len) {
        const n = std.c.recv(fd, out.ptr + got, out.len - got, 0);
        if (n <= 0) return false;
        const r: usize = @intCast(n);
        got += r;
    }
    return true;
}

fn readHttpHeadersRaw(fd: i32, buf: []u8): usize {
    let total: usize = 0;
    while (total < buf.len) {
        const n = std.c.recv(fd, buf.ptr + total, buf.len - total, 0);
        if (n <= 0) break;
        const r: usize = @intCast(n);
        total += r;
        if (std.mem.indexOf(u8, buf[0..total], "\r\n\r\n") != null) break;
    }
    return total;
}

fn expectDialError(
    alloc: std.mem.Allocator,
    target_host: []const u8,
    target_port: u16,
    opts: ProxyDialOptions,
    expected: ProxyAuthError,
): bool {
    let conn = ProxyTunnelConn.dial(alloc, target_host, target_port, opts) catch e => {
        if (e != expected) {
            std.debug.print("Expected dial error {any}, got {any}\n", .{ expected, e });
            return false;
        }
        return true;
    };
    conn.close();
    return false;
}

fn expectParseUrlError(alloc: std.mem.Allocator, raw: []const u8, expected: ProxyAuthError): bool {
    const parsed = ProxyUrl.parse(alloc, raw) catch e => {
        if (e != expected) {
            std.debug.print("Expected parse error {any}, got {any} for '{s}'\n", .{ expected, e, raw });
            return false;
        }
        return true;
    };
    * = parsed;
    return false;
}

// =========================================================================
// Loopback Server 1: HTTP CONNECT Proxy with Basic Auth (2 connections)
// =========================================================================
fn runHttpConnectProxyServer() {
    const lfd = g_http_connect_lfd.load(.acquire);
    let handled: usize = 0;
    while (handled < 3) : (handled += 1) {
        const cfd = std.c.accept(lfd, null, null);
        if (cfd < 0) break;

        let req_buf: [4096]u8 = undefined;
        const n = readHttpHeadersRaw(cfd, &req_buf);
        const req = req_buf[0..n];

        const has_connect = std.mem.startsWith(u8, req, "CONNECT target.example:443 HTTP/1.1\r\n");
        const has_valid_auth = std.mem.indexOf(u8, req, "Proxy-Authorization: Basic dXNlcjpwYXNz\r\n") != null;

        if (!has_connect) {
            * = sendAllRaw(cfd, "HTTP/1.1 400 Bad Request\r\n\r\n");
        } else if (!has_valid_auth) {
            * = sendAllRaw(cfd, "HTTP/1.1 407 Proxy Authentication Required\r\nProxy-Authenticate: Basic realm=\"cp-proxy\"\r\n\r\n");
        } else {
            // Send 200 with pipelined trailing bytes ("EARLY:") right after \r\n\r\n
            if (sendAllRaw(cfd, "HTTP/1.1 200 Connection Established\r\n\r\nEARLY:")) {
                let echo_buf: [256]u8 = undefined;
                const r = std.c.recv(cfd, &echo_buf, echo_buf.len, 0);
                if (r > 0) {
                    const rlen: usize = @intCast(r);
                    * = sendAllRaw(cfd, echo_buf[0..rlen]);
                }
            }
        }
        * = std.c.close(cfd);
    }
}

// =========================================================================
// Loopback Server 2: SOCKS5 RFC 1928/1929 Proxy with User/Pass Auth (2 conns)
// =========================================================================
fn handleOneSocks5Session(cfd: i32, serve_http_origin: bool) {
    // 1. Greeting: [VER=5, NMETHODS, METHODS...]
    let greet_head: [2]u8 = [0; 2];
    if (!recvExactRaw(cfd, &greet_head)) return;
    if (greet_head[0] != 0x05 || greet_head[1] == 0) return;

    let methods: [255]u8 = [0; 255];
    const mlen: usize = @intCast(greet_head[1]);
    if (!recvExactRaw(cfd, methods[0..mlen])) return;

    let offers_userpass = false;
    let i: usize = 0;
    while (i < mlen) : (i += 1) {
        if (methods[i] == 0x02) offers_userpass = true;
    }
    if (!offers_userpass) {
        const no_method: [2]u8 = [0x05, 0xFF];
        * = sendAllRaw(cfd, &no_method);
        return;
    }

    // Select method 0x02 (RFC 1929 username/password)
    const sel_userpass: [2]u8 = [0x05, 0x02];
    if (!sendAllRaw(cfd, &sel_userpass)) return;

    // 2. RFC 1929 Auth: [0x01, ULEN, USER, PLEN, PASS]
    let auth_head: [2]u8 = [0; 2];
    if (!recvExactRaw(cfd, &auth_head)) return;
    if (auth_head[0] != 0x01) return;
    const ulen: usize = @intCast(auth_head[1]);
    let user_buf: [255]u8 = [0; 255];
    if (ulen > 0 && !recvExactRaw(cfd, user_buf[0..ulen])) return;

    let plen_buf: [1]u8 = [0; 1];
    if (!recvExactRaw(cfd, &plen_buf)) return;
    const plen: usize = @intCast(plen_buf[0]);
    let pass_buf: [255]u8 = [0; 255];
    if (plen > 0 && !recvExactRaw(cfd, pass_buf[0..plen])) return;

    const user_ok = std.mem.eql(u8, user_buf[0..ulen], "alice");
    const pass_ok = std.mem.eql(u8, pass_buf[0..plen], "s3cr3t");
    if (!user_ok || !pass_ok) {
        const auth_fail: [2]u8 = [0x01, 0x01];
        * = sendAllRaw(cfd, &auth_fail);
        return;
    }
    const auth_ok: [2]u8 = [0x01, 0x00];
    if (!sendAllRaw(cfd, &auth_ok)) return;

    // 3. RFC 1928 CONNECT request: [0x05, 0x01, 0x00, ATYP, DST.ADDR, DST.PORT]
    let req_head: [4]u8 = [0; 4];
    if (!recvExactRaw(cfd, &req_head)) return;
    if (req_head[0] != 0x05 || req_head[1] != 0x01) return;

    const atyp = req_head[3];
    if (atyp == 0x01) {
        let addr_port: [6]u8 = [0; 6];
        if (!recvExactRaw(cfd, &addr_port)) return;
    } else if (atyp == 0x04) {
        let addr_port: [18]u8 = [0; 18];
        if (!recvExactRaw(cfd, &addr_port)) return;
    } else if (atyp == 0x03) {
        let dlen_buf: [1]u8 = [0; 1];
        if (!recvExactRaw(cfd, &dlen_buf)) return;
        const dlen: usize = @intCast(dlen_buf[0]);
        let domain_port: [260]u8 = [0; 260];
        if (!recvExactRaw(cfd, domain_port[0 .. dlen + 2])) return;
    } else {
        return;
    }

    // Reply: succeeded, bound 127.0.0.1:8080
    const connect_ok: [10]u8 = [0x05, 0x00, 0x00, 0x01, 127, 0, 0, 1, 0x1F, 0x90];
    if (!sendAllRaw(cfd, &connect_ok)) return;

    if (serve_http_origin) {
        // Act as tunneled HTTP origin server
        let http_buf: [4096]u8 = undefined;
        const n = readHttpHeadersRaw(cfd, &http_buf);
        const req = http_buf[0..n];
        const origin_form = std.mem.startsWith(u8, req, "GET /via-socks HTTP/1.1\r\n");
        const no_proxy_auth = std.mem.indexOf(u8, req, "Proxy-Authorization:") == null;
        if (origin_form && no_proxy_auth) {
            * = sendAllRaw(cfd, "HTTP/1.1 200 OK\r\nContent-Type: text/plain\r\n\r\nSOCKS5_HTTP_OK");
        } else {
            * = sendAllRaw(cfd, "HTTP/1.1 400 Bad Request\r\n\r\nBAD_TUNNELED_HTTP");
        }
    } else {
        // Tunnel byte echo
        let echo_buf: [256]u8 = undefined;
        const r = std.c.recv(cfd, &echo_buf, echo_buf.len, 0);
        if (r > 0) {
            const rlen: usize = @intCast(r);
            * = sendAllRaw(cfd, echo_buf[0..rlen]);
        }
    }
}

fn runSocks5ProxyServer() {
    const lfd = g_socks5_lfd.load(.acquire);
    let handled: usize = 0;
    while (handled < 2) : (handled += 1) {
        const cfd = std.c.accept(lfd, null, null);
        if (cfd < 0) break;
        handleOneSocks5Session(cfd, false);
        * = std.c.close(cfd);
    }
}

// =========================================================================
// Loopback Server 3: HTTP Forward Proxy + Direct Origin + SOCKS5-HTTP Server
// =========================================================================
fn runHttpForwardProxyServer() {
    const lfd = g_http_fwd_lfd.load(.acquire);
    const cfd = std.c.accept(lfd, null, null);
    if (cfd < 0) return;

    let req_buf: [4096]u8 = undefined;
    const n = readHttpHeadersRaw(cfd, &req_buf);
    const req = req_buf[0..n];

    const has_abs_form = std.mem.startsWith(u8, req, "GET http://origin.test:8080/hello?x=1 HTTP/1.1\r\n");
    const has_proxy_auth = std.mem.indexOf(u8, req, "Proxy-Authorization: Basic dXNlcjpwYXNz\r\n") != null;
    const no_origin_auth_leak = std.mem.indexOf(u8, req, "\r\nAuthorization:") == null;

    if (has_abs_form && has_proxy_auth && no_origin_auth_leak) {
        * = sendAllRaw(cfd, "HTTP/1.1 200 OK\r\nX-Proxy-Seen: yes\r\n\r\nFWD_PROXY_OK");
    } else {
        * = sendAllRaw(cfd, "HTTP/1.1 407 Proxy Authentication Required\r\n\r\nAUTH_FAILED");
    }
    * = std.c.close(cfd);
}

fn runDirectOriginServer() {
    const lfd = g_http_direct_lfd.load(.acquire);
    const cfd = std.c.accept(lfd, null, null);
    if (cfd < 0) return;

    let req_buf: [4096]u8 = undefined;
    const n = readHttpHeadersRaw(cfd, &req_buf);
    const req = req_buf[0..n];

    const has_origin_form = std.mem.startsWith(u8, req, "GET /direct HTTP/1.1\r\n");
    const no_proxy_auth = std.mem.indexOf(u8, req, "Proxy-Authorization:") == null;

    if (has_origin_form && no_proxy_auth) {
        * = sendAllRaw(cfd, "HTTP/1.1 200 OK\r\n\r\nDIRECT_BYPASS_OK");
    } else {
        * = sendAllRaw(cfd, "HTTP/1.1 400 Bad Request\r\n\r\nUNEXPECTED_PROXY_HDR");
    }
    * = std.c.close(cfd);
}

fn runSocks5HttpServer() {
    const lfd = g_socks5_http_lfd.load(.acquire);
    const cfd = std.c.accept(lfd, null, null);
    if (cfd < 0) return;
    handleOneSocks5Session(cfd, true);
    * = std.c.close(cfd);
}

// =========================================================================
// Main Test Suite
// =========================================================================
fn runAllTests(alloc: std.mem.Allocator)! {
    // -------------------------------------------------------------------------
    // Test 1: ProxyUrl.parse, percent-decoding, IPv6, redactedString, rejections, NO_PROXY & codecs
    // -------------------------------------------------------------------------
    {
        const p1 = try ProxyUrl.parse(alloc, "http://user:pass@proxy.example.com:8080");
        assertCond(p1.scheme == .Http, "p1 scheme == Http");
        assertCond(std.mem.eql(u8, p1.hostStr(), "proxy.example.com"), "p1 host");
        assertCond(p1.port == 8080, "p1 port == 8080");
        assertCond(p1.has_auth, "p1 has_auth");
        assertCond(std.mem.eql(u8, p1.usernameStr(), "user"), "p1 user");
        assertCond(std.mem.eql(u8, p1.passwordStr(), "pass"), "p1 pass");

        const p2 = try ProxyUrl.parse(alloc, "socks5h://alice:p%40ss%3A123@[::1]:1080");
        assertCond(p2.scheme == .Socks5h, "p2 scheme == Socks5h");
        assertCond(std.mem.eql(u8, p2.hostStr(), "::1"), "p2 IPv6 host unbracketed");
        assertCond(p2.port == 1080, "p2 port == 1080");
        assertCond(std.mem.eql(u8, p2.usernameStr(), "alice"), "p2 username");
        assertCond(std.mem.eql(u8, p2.passwordStr(), "p@ss:123"), "p2 percent-decoded password");

        const redacted = try p2.redactedString(alloc);
        assertCond(std.mem.eql(u8, redacted.asSlice(), "socks5h://alice:***@([::1]:1080)") ||
            std.mem.eql(u8, redacted.asSlice(), "socks5h://alice:***@[::1]:1080"), "redacted format");
        assertCond(std.mem.indexOf(u8, redacted.asSlice(), "p@ss:123") == null, "redacted hides password");

        // Default ports: 80 / 443 / 1080
        const d_http = try ProxyUrl.parse(alloc, "http://p.local");
        assertCond(d_http.port == 80 && !d_http.has_auth, "default http port 80");
        const d_https = try ProxyUrl.parse(alloc, "https://p.local");
        assertCond(d_https.port == 443, "default https port 443");
        const d_socks = try ProxyUrl.parse(alloc, "socks5://p.local");
        assertCond(d_socks.port == 1080, "default socks5 port 1080");

        // Rejections: CRLF, empty host, unsupported scheme, invalid percent escape
        assertCond(expectParseUrlError(alloc, "", ProxyAuthError.InvalidProxyUrl), "reject empty url");
        assertCond(expectParseUrlError(alloc, "http://", ProxyAuthError.InvalidProxyUrl), "reject empty host");
        assertCond(expectParseUrlError(alloc, "http://host:8080\r\nX: 1", ProxyAuthError.InvalidProxyUrl), "reject CRLF");
        assertCond(expectParseUrlError(alloc, "ftp://proxy:21", ProxyAuthError.UnsupportedScheme), "reject ftp scheme");
        assertCond(expectParseUrlError(alloc, "http://u:p%ZZ@host:80", ProxyAuthError.InvalidProxyUrl), "reject bad %XX");

        // NO_PROXY bypass checks
        assertCond(shouldBypassProxy("localhost, 127.0.0.1, .internal.corp, 10.0.0.0/8", "127.0.0.1", 80), "bypass 127.0.0.1");
        assertCond(shouldBypassProxy("localhost, .internal.corp, 10.0.0.0/8", "svc.internal.corp", 443), "bypass suffix");
        assertCond(shouldBypassProxy("10.0.0.0/8", "10.20.30.40", 8080), "bypass CIDR");
        assertCond(!shouldBypassProxy("localhost, .internal.corp", "api.external.com", 443), "no bypass external");

        // Basic Auth header & HTTP CONNECT codec
        const auth_hdr = try buildProxyBasicAuthHeader(alloc, "user", "pass");
        assertCond(std.mem.eql(u8, auth_hdr.asSlice(), "Proxy-Authorization: Basic dXNlcjpwYXNz"), "basic auth base64");

        const conn_req = try buildHttpConnectRequest(alloc, "target.example", 443, p1);
        assertCond(std.mem.indexOf(u8, conn_req.asSlice(), "CONNECT target.example:443 HTTP/1.1\r\n") != null, "CONNECT line");
        assertCond(std.mem.indexOf(u8, conn_req.asSlice(), "Proxy-Authorization: Basic dXNlcjpwYXNz\r\n") != null, "CONNECT auth");

        const raw_200 = "HTTP/1.1 200 Connection Established\r\nProxy-Agent: test\r\n\r\nPIPED";
        const parsed_200 = try parseHttpConnectResponse(raw_200);
        assertCond(parsed_200.status_code == 200 && parsed_200.is_success && !parsed_200.auth_required, "parse 200");
        assertCond(std.mem.eql(u8, parsed_200.trailingBytes(raw_200), "PIPED"), "parse 200 trailing bytes");

        const parsed_407 = try parseHttpConnectResponse("HTTP/1.1 407 Proxy Authentication Required\r\n\r\n");
        assertCond(parsed_407.status_code == 407 && parsed_407.auth_required && !parsed_407.is_success, "parse 407");

        // SOCKS5 pure codec checks (IPv4, Domain, IPv6 replies + reply codes 0x00..0x08)
        const g_auth = try Socks5ClientCodec.encodeGreeting(alloc, true);
        assertCond(g_auth.len == 4 && g_auth.asSlice()[3] == 0x02, "socks5 greeting with auth");
        const g_no = try Socks5ClientCodec.encodeGreeting(alloc, false);
        assertCond(g_no.len == 3 && g_no.asSlice()[2] == 0x00, "socks5 greeting no auth");

        const sel_wire: [2]u8 = [0x05, 0x02];
        const m_sel = try Socks5ClientCodec.parseMethodSelection(&sel_wire);
        assertCond(m_sel == 0x02, "socks5 method 0x02");

        const req_v4 = try Socks5ClientCodec.encodeConnectRequest(alloc, "127.0.0.1", 443, false);
        assertCond(req_v4.len == 10 && req_v4.asSlice()[3] == 0x01, "socks5 ipv4 request");
        const req_v6 = try Socks5ClientCodec.encodeConnectRequest(alloc, "[::1]", 443, false);
        assertCond(req_v6.len == 22 && req_v6.asSlice()[3] == 0x04, "socks5 ipv6 request");
        const req_dom = try Socks5ClientCodec.encodeConnectRequest(alloc, "api.example.com", 443, true);
        assertCond(req_dom.asSlice()[3] == 0x03 && req_dom.asSlice()[4] == 15, "socks5 domain request");

        const rep_dom_wire: [13]u8 = [0x05, 0x00, 0x00, 0x03, 6, 'a', '.', 't', 'e', 's', 't', 0x01, 0xBB];
        const rep_dom = try Socks5ClientCodec.parseConnectReply(&rep_dom_wire);
        assertCond(rep_dom.succeeded() && rep_dom.addr_type == .Domain && rep_dom.port == 443, "socks5 domain reply");
        assertCond(std.mem.eql(u8, rep_dom.domain(), "a.test"), "socks5 domain reply name");

        const rep_refused_wire: [10]u8 = [0x05, 0x05, 0x00, 0x01, 0, 0, 0, 0, 0, 0];
        const rep_refused = try Socks5ClientCodec.parseConnectReply(&rep_refused_wire);
        assertCond(!rep_refused.succeeded() && rep_refused.reply == Socks5ReplyCode.ConnectionRefused, "socks5 reply 0x05");

        // Verify backwards-compatible HTTPClient additive fields
        let legacy_client = HTTPClient.init(Method.GET, "http://example.com/");
        assertCond(legacy_client.proxy_url.len == 0 && legacy_client.no_proxy.len == 0, "HTTPClient additive proxy fields");

        // Verify HttpProxyClient.buildProxiedHttpRequest forward vs bypass vs SOCKS5
        const cli = HttpProxyClient.init(HttpProxyClientOptions{
            proxy_url: "http://user:pass@127.0.0.1:8888",
            no_proxy: "bypass.local",
        });
        const fwd_req = try cli.buildProxiedHttpRequest(alloc, "http://api.test:8080/v1/ok", HttpProxyRequestOptions{});
        assertCond(std.mem.startsWith(u8, fwd_req.asSlice(), "GET http://api.test:8080/v1/ok HTTP/1.1\r\n"), "forward abs-form");
        assertCond(std.mem.indexOf(u8, fwd_req.asSlice(), "Proxy-Authorization: Basic dXNlcjpwYXNz\r\n") != null, "forward proxy auth");
        assertCond(std.mem.indexOf(u8, fwd_req.asSlice(), "\r\nAuthorization:") == null, "no origin Authorization leak");

        const byp_req = try cli.buildProxiedHttpRequest(alloc, "http://bypass.local/v1/ok", HttpProxyRequestOptions{});
        assertCond(std.mem.startsWith(u8, byp_req.asSlice(), "GET /v1/ok HTTP/1.1\r\n"), "bypass origin-form");
        assertCond(std.mem.indexOf(u8, byp_req.asSlice(), "Proxy-Authorization:") == null, "bypass no proxy auth");

        assertCond(std.mem.eql(u8, cli.resolveEffectiveProxy("api.test", 443, ""), "http://user:pass@127.0.0.1:8888"), "resolveEffectiveProxy client default");
        assertCond(std.mem.eql(u8, cli.resolveEffectiveProxy("api.test", 443, "socks5://127.0.0.1:1080"), "socks5://127.0.0.1:1080"), "resolveEffectiveProxy per-request override");
        assertCond(cli.resolveEffectiveProxy("bypass.local", 443, "").len == 0, "resolveEffectiveProxy no_proxy bypass");

        std.debug.print("[PASS] Test 1: ProxyUrl, NO_PROXY, HTTP CONNECT & SOCKS5 pure codecs\n", .{});
    }

    // -------------------------------------------------------------------------
    // Test 2: Live HTTP CONNECT Proxy with Basic Auth (407 rejection + 200 tunnel + pipelined bytes)
    // -------------------------------------------------------------------------
    {
        const listener = try bindLoopbackListener();
        defer {
            * = std.c.close(listener.fd);
        }
        g_http_connect_lfd.store(listener.fd, .release);

        let srv_task = spawn.cpu(fn() {
            runHttpConnectProxyServer();
        });

        let bad_url_buf: [128]u8 = undefined;
        const bad_url = std.fmt.bufPrint(&bad_url_buf, "http://user:wrong@127.0.0.1:{d}", .{listener.port}) catch unreachable;
        assertCond(
            expectDialError(alloc, "target.example", 443, ProxyDialOptions{ proxy_url: bad_url }, ProxyAuthError.AuthRequired),
            "HTTP CONNECT wrong password -> AuthRequired (407)",
        );

        let good_url_buf: [128]u8 = undefined;
        const good_url = std.fmt.bufPrint(&good_url_buf, "http://user:pass@127.0.0.1:{d}", .{listener.port}) catch unreachable;
        let conn = try ProxyTunnelConn.dial(alloc, "target.example", 443, ProxyDialOptions{ proxy_url: good_url });
        assertCond(conn.via_proxy, "HTTP CONNECT via_proxy == true");

        // First recv must yield preserved pipelined trailing bytes ("EARLY:")
        let early_buf: [64]u8 = undefined;
        const early_n = try conn.recv(&early_buf);
        assertCond(std.mem.eql(u8, early_buf[0..early_n], "EARLY:"), "HTTP CONNECT preserved pipelined trailing bytes");

        // Send and receive echoed tunneled bytes
        try conn.sendAll("TUNNEL_PING_42");
        let echo_buf: [64]u8 = undefined;
        const echo_n = try conn.recv(&echo_buf);
        assertCond(std.mem.eql(u8, echo_buf[0..echo_n], "TUNNEL_PING_42"), "HTTP CONNECT tunneled echo match");
        conn.close();

        // Also exercise HttpProxyClient.openTunnel end-to-end over live HTTP CONNECT
        const tunnel_cli = HttpProxyClient.init(HttpProxyClientOptions{ proxy_url: good_url });
        let tconn = try tunnel_cli.openTunnel(alloc, "target.example", 443, "");
        let t_early: [64]u8 = undefined;
        const t_early_n = try tconn.recv(&t_early);
        assertCond(std.mem.eql(u8, t_early[0..t_early_n], "EARLY:"), "openTunnel preserved pipelined trailing bytes");
        try tconn.sendAll("OPEN_TUNNEL_OK");
        let t_echo: [64]u8 = undefined;
        const t_echo_n = try tconn.recv(&t_echo);
        assertCond(std.mem.eql(u8, t_echo[0..t_echo_n], "OPEN_TUNNEL_OK"), "openTunnel tunneled echo match");
        tconn.close();

        srv_task.join();
        std.debug.print("[PASS] Test 2: Live HTTP CONNECT proxy (407 AuthRequired + 200 pipelined & tunneled echo)\n", .{});
    }

    // -------------------------------------------------------------------------
    // Test 3: Live SOCKS5 RFC 1928/1929 Proxy with User/Pass Auth
    // -------------------------------------------------------------------------
    {
        const listener = try bindLoopbackListener();
        defer {
            * = std.c.close(listener.fd);
        }
        g_socks5_lfd.store(listener.fd, .release);

        let srv_task = spawn.cpu(fn() {
            runSocks5ProxyServer();
        });

        let bad_url_buf: [128]u8 = undefined;
        const bad_url = std.fmt.bufPrint(&bad_url_buf, "socks5h://alice:wrong@127.0.0.1:{d}", .{listener.port}) catch unreachable;
        assertCond(
            expectDialError(alloc, "service.internal", 443, ProxyDialOptions{ proxy_url: bad_url }, ProxyAuthError.AuthRejected),
            "SOCKS5 wrong password -> AuthRejected",
        );

        let good_url_buf: [128]u8 = undefined;
        const good_url = std.fmt.bufPrint(&good_url_buf, "socks5h://alice:s3cr3t@127.0.0.1:{d}", .{listener.port}) catch unreachable;
        let conn = try ProxyTunnelConn.dial(alloc, "service.internal", 443, ProxyDialOptions{ proxy_url: good_url });
        assertCond(conn.via_proxy && conn.scheme == .Socks5h, "SOCKS5 tunnel established");

        try conn.sendAll("SOCKS5_TUNNEL_OK");
        let echo_buf: [64]u8 = undefined;
        const echo_n = try conn.recv(&echo_buf);
        assertCond(std.mem.eql(u8, echo_buf[0..echo_n], "SOCKS5_TUNNEL_OK"), "SOCKS5 tunneled echo match");

        conn.close();
        srv_task.join();
        std.debug.print("[PASS] Test 3: Live SOCKS5 RFC 1928/1929 proxy (AuthRejected + CONNECT + tunneled echo)\n", .{});
    }

    // -------------------------------------------------------------------------
    // Test 4: Live HttpProxyClient.requestOverProxy
    //   (a) Per-client http://user:pass@127.0.0.1:<port> forward proxy
    //   (b) NO_PROXY direct bypass
    //   (c) Per-request socks5://alice:s3cr3t@127.0.0.1:<port> override
    // -------------------------------------------------------------------------
    {
        const fwd_listener = try bindLoopbackListener();
        defer {
            * = std.c.close(fwd_listener.fd);
        }
        const direct_listener = try bindLoopbackListener();
        defer {
            * = std.c.close(direct_listener.fd);
        }
        const socks_listener = try bindLoopbackListener();
        defer {
            * = std.c.close(socks_listener.fd);
        }

        g_http_fwd_lfd.store(fwd_listener.fd, .release);
        g_http_direct_lfd.store(direct_listener.fd, .release);
        g_socks5_http_lfd.store(socks_listener.fd, .release);

        let t_fwd = spawn.cpu(fn() {
            runHttpForwardProxyServer();
        });
        let t_dir = spawn.cpu(fn() {
            runDirectOriginServer();
        });
        let t_socks = spawn.cpu(fn() {
            runSocks5HttpServer();
        });

        let fwd_proxy_buf: [128]u8 = undefined;
        const fwd_proxy_url = std.fmt.bufPrint(&fwd_proxy_buf, "http://user:pass@127.0.0.1:{d}", .{fwd_listener.port}) catch unreachable;

        const client = HttpProxyClient.init(HttpProxyClientOptions{
            proxy_url: fwd_proxy_url,
            no_proxy: "127.0.0.1, localhost",
            timeout_ms: 5_000,
        });

        // (a) Per-client HTTP forward proxy (absolute-form + Proxy-Authorization: Basic)
        {
            const resp = try client.requestOverProxy(alloc, "http://origin.test:8080/hello?x=1", HttpProxyRequestOptions{});
            assertCond(resp.status_code == 200, "forward proxy status == 200");
            assertCond(std.mem.eql(u8, resp.bodySlice(), "FWD_PROXY_OK"), "forward proxy body == FWD_PROXY_OK");
        }

        // (b) NO_PROXY bypass -> direct origin server (origin-form, zero Proxy-Authorization)
        {
            let direct_url_buf: [128]u8 = undefined;
            const direct_url = std.fmt.bufPrint(&direct_url_buf, "http://127.0.0.1:{d}/direct", .{direct_listener.port}) catch unreachable;
            const resp = try client.requestOverProxy(alloc, direct_url, HttpProxyRequestOptions{});
            assertCond(resp.status_code == 200, "direct bypass status == 200");
            assertCond(std.mem.eql(u8, resp.bodySlice(), "DIRECT_BYPASS_OK"), "direct bypass body == DIRECT_BYPASS_OK");
        }

        // (c) Per-request SOCKS5 override on the same client!
        {
            let socks_override_buf: [128]u8 = undefined;
            const socks_override_url = std.fmt.bufPrint(&socks_override_buf, "socks5://alice:s3cr3t@127.0.0.1:{d}", .{socks_listener.port}) catch unreachable;
            const resp = try client.requestOverProxy(
                alloc,
                "http://origin.test:8080/via-socks",
                HttpProxyRequestOptions{ proxy_url: socks_override_url },
            );
            assertCond(resp.status_code == 200, "socks5 override status == 200");
            assertCond(std.mem.eql(u8, resp.bodySlice(), "SOCKS5_HTTP_OK"), "socks5 override body == SOCKS5_HTTP_OK");
        }

        t_fwd.join();
        t_dir.join();
        t_socks.join();
        std.debug.print("[PASS] Test 4: Live HttpProxyClient.requestOverProxy (HTTP forward auth + NO_PROXY direct + SOCKS5 per-request override)\n", .{});
    }
}

pub fn main()! {
    let gpa = std.heap.DebugAllocator(.{}){};
    try runAllTests(gpa.allocator());
    const leak_status = gpa.deinit();
    assertCond(leak_status == .ok, "DebugAllocator detected 0 memory leaks");
    std.debug.print("ALL testHttpNetProxyAuth TESTS PASSED (0 leaks)\n", .{});
}
