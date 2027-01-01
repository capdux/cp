// Live & Unit E2E Test Suite for `cap:web` Strict-RAII Large-Body HTTP/1.1 Support
// Verifies:
//   1. `parseHttp1RequestHead` (Content-Length, chunked, Expect: 100-continue, headers > 2 KiB, 413/431 guards)
//   2. `decodeChunkedBody` & `decodeChunkedBodyInto` (multi-chunk, extensions, trailers, 413 guard, 0B leak)
//   3. Live loopback TCP 128 KiB POST (+ >2.5 KiB headers + Keep-Alive follow-up) via `WebServer` -> `App`
//   4. Live loopback TCP 24 KiB `Transfer-Encoding: chunked` POST & 32 KiB `Expect: 100-continue` POST
//   5. Live loopback TCP `413 Payload Too Large` enforcement (Content-Length & chunked) + `LargeHttpServer` 0B leak

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import { OwnedBytes } from "cap:col";
import {
    App,
    AppMethod,
    Context,
    Response,
    ServerConfig,
    WebServer,
    DEFAULT_MAX_HEADER_BYTES,
    DEFAULT_MAX_BODY_BYTES,
    Http1HeadStatus,
    ChunkedDecodeStatus,
    parseHttp1RequestHead,
    decodeChunkedBodyInto,
    decodeChunkedBody,
    LargeHttpServerConfig,
    LargeHttpServer,
} from "cap:web";

@c struct TestSockAddrIn {
    sin_family: u16,
    sin_port: u16,
    sin_addr: u32,
    sin_zero: [8]u8,
}

extern fn socket(domain: i32, sock_type: i32, protocol: i32): i32;
extern fn connect(fd: i32, addr: *const TestSockAddrIn, addrlen: u32): i32;
extern fn socketpair(domain: i32, sock_type: i32, protocol: i32, sv: *[2]i32): i32;
extern fn read(fd: i32, buf: *u8, count: usize): isize;
extern fn write(fd: i32, buf: [*]const u8, count: usize): isize;
extern fn shutdown(fd: i32, how: i32): i32;
extern fn close(fd: i32): i32;
extern fn __errno_location(): *i32;

const AF_UNIX: i32 = 1;
const AF_INET: i32 = 2;
const SOCK_STREAM: i32 = 1;

fn htons16(v: u16): u16 {
    return ((v & 0x00FF) << 8) | ((v >> 8) & 0x00FF);
}

fn fnv1a64(data: []const u8): u64 {
    let h: u64 = 0xcbf29ce484222325;
    let i: usize = 0;
    while (i < data.len) : (i += 1) {
        h ^= data[i] as u64;
        h *%= 0x100000001b3;
    }
    return h;
}

fn containsSlice(hay: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    if (needle.len > hay.len) return false;
    let i: usize = 0;
    while (i + needle.len <= hay.len) : (i += 1) {
        if (std.mem.eql(u8, hay[i .. i + needle.len], needle)) return true;
    }
    return false;
}

fn clientConnectLoopback(port: u16): i32 {
    const cfd = socket(AF_INET, SOCK_STREAM, 0);
    if (cfd < 0) return -1;
    let addr = TestSockAddrIn{
        sin_family: AF_INET as u16,
        sin_port: htons16(port),
        sin_addr: 0x0100007F,
        sin_zero: [0; 8],
    };
    if (connect(cfd, *addr, 16) < 0) {
        * = close(cfd);
        return -1;
    }
    return cfd;
}

fn clientWriteAll(fd: i32, data: []const u8): bool {
    let sent: usize = 0;
    while (sent < data.len) {
        const n = write(fd, data.ptr + sent, data.len - sent);
        if (n < 0) {
            const err = __errno_location().*;
            if (err == 4) continue; // EINTR
            return false;
        }
        if (n == 0) return false;
        sent += n as usize;
    }
    return true;
}

fn clientReadUntilEof(fd: i32, out: *OwnedBytes) {
    out.clear();
    let tmp: [4096]u8 = undefined;
    while (true) {
        const n = read(fd, &tmp[0], tmp.len);
        if (n < 0) {
            const err = __errno_location().*;
            if (err == 4) continue;
            break;
        }
        if (n == 0) break;
        out.appendSlice(tmp[0 .. (n as usize)]) catch break;
    }
}

fn clientReadOneHttpResponse(fd: i32, out: *OwnedBytes) {
    out.clear();
    let tmp: [4096]u8 = undefined;
    while (true) {
        const n = read(fd, &tmp[0], tmp.len);
        if (n < 0) {
            const err = __errno_location().*;
            if (err == 4) continue;
            break;
        }
        if (n == 0) break;
        out.appendSlice(tmp[0 .. (n as usize)]) catch break;
        const s = out.asSlice();
        if (containsSlice(s, "\r\n\r\n")) {
            // Check if we already have Content-Length bytes after headers
            let i: usize = 0;
            while (i + 3 < s.len) : (i += 1) {
                if (s[i] == '\r' && s[i + 1] == '\n' && s[i + 2] == '\r' && s[i + 3] == '\n') {
                    const body_start = i + 4;
                    if (body_start < s.len) return;
                    break;
                }
            }
        }
    }
}

fn fillDeterministicPattern(out: *OwnedBytes, size: usize) {
    out.clear();
    let blk: [256]u8 = undefined;
    let bi: usize = 0;
    while (bi < 256) : (bi += 1) {
        blk[bi] = (33 + ((bi * 37 + 11) % 90)) as u8;
    }
    let rem = size;
    while (rem > 0) {
        const take = if (rem < blk.len) rem else blk.len;
        out.appendSlice(blk[0..take]) catch unreachable;
        rem -= take;
    }
}

fn hPing(req_ctx: *Context): Response {
    * = req_ctx;
    return Response.text(200, "pong-ok");
}

fn hUploadDigest(req_ctx: *Context): Response {
    const body = req_ctx.body;
    const digest = fnv1a64(body);
    if (buf := req_ctx.arenaAlloc(128)) {
        const s = std.fmt.bufPrint(buf, "len={d},fnv={x}", .{ body.len, digest }) catch return Response.text(500, "fmt_err");
        return Response.text(200, s);
    }
    return Response.text(500, "arena_oom");
}

// ============================================================================
// Test 1: parseHttp1RequestHead (Content-Length, chunked, >2 KiB headers, 413/431)
// ============================================================================
fn testParseHttp1RequestHead(): !void {
    let gpa = std.heap.DebugAllocator(.{}){};
    const alloc = gpa.allocator();

    // 1a. Standard 128 KiB Content-Length POST
    const cl_req = "POST /upload?kind=bim HTTP/1.1\r\nHost: localhost\r\nContent-Length: 131072\r\nConnection: keep-alive\r\n\r\n";
    const h1 = parseHttp1RequestHead(cl_req, DEFAULT_MAX_HEADER_BYTES, DEFAULT_MAX_BODY_BYTES);
    expect(h1.status == Http1HeadStatus.Ok);
    expect(h1.method == AppMethod.POST);
    expect_eq(usize(131072), h1.content_length);
    expect(h1.has_content_length);
    expect(!h1.is_chunked);
    expect(h1.keep_alive);
    expect_eq(cl_req.len, h1.header_end);

    // 1b. Chunked + Expect: 100-continue
    const ch_req = "POST /upload HTTP/1.1\r\nHost: localhost\r\nTransfer-Encoding: chunked\r\nExpect: 100-continue\r\nConnection: close\r\n\r\n";
    const h2 = parseHttp1RequestHead(ch_req, DEFAULT_MAX_HEADER_BYTES, DEFAULT_MAX_BODY_BYTES);
    expect(h2.status == Http1HeadStatus.Ok);
    expect(h2.is_chunked);
    expect(h2.expect_continue);
    expect(!h2.keep_alive);

    // 1c. Headers > 2 KiB (old SERVER_READ_BUF_LEN = 2048) within 32 KiB limit
    {
        let big_hdr = OwnedBytes.init(alloc);
        defer big_hdr.deinit();
        big_hdr.appendSlice("POST /upload HTTP/1.1\r\nHost: localhost\r\nContent-Length: 4096\r\n") catch unreachable;
        let hi: usize = 0;
        while (hi < 48) : (hi += 1) {
            big_hdr.appendSlice("X-Custom-Metadata-Header: abcdefghijklmnopqrstuvwxyz0123456789\r\n") catch unreachable;
        }
        big_hdr.appendSlice("\r\n") catch unreachable;
        expect(big_hdr.len > 3000);

        const h3 = parseHttp1RequestHead(big_hdr.asSlice(), DEFAULT_MAX_HEADER_BYTES, DEFAULT_MAX_BODY_BYTES);
        expect(h3.status == Http1HeadStatus.Ok);
        expect_eq(usize(4096), h3.content_length);
        expect_eq(big_hdr.len, h3.header_end);

        // Same headers rejected with HeadersTooLarge (431) when max_header_bytes = 2048
        const h3_over = parseHttp1RequestHead(big_hdr.asSlice(), 2048, DEFAULT_MAX_BODY_BYTES);
        expect(h3_over.status == Http1HeadStatus.HeadersTooLarge);
        expect_eq(u16(431), h3_over.httpStatusCode());
    }

    // 1d. 413 Payload Too Large guard when Content-Length > max_body_bytes
    const over_req = "POST /upload HTTP/1.1\r\nHost: localhost\r\nContent-Length: 20000\r\n\r\n";
    const h4 = parseHttp1RequestHead(over_req, DEFAULT_MAX_HEADER_BYTES, 16384);
    expect(h4.status == Http1HeadStatus.PayloadTooLarge);
    expect_eq(u16(413), h4.httpStatusCode());

    // 1e. NeedMore, BadRequest, MethodNotAllowed
    const h5 = parseHttp1RequestHead("POST /upload HTTP/1.1\r\nHost: localhost\r\n", DEFAULT_MAX_HEADER_BYTES, DEFAULT_MAX_BODY_BYTES);
    expect(h5.status == Http1HeadStatus.NeedMore);

    const h6 = parseHttp1RequestHead("BADLINE\r\n\r\n", DEFAULT_MAX_HEADER_BYTES, DEFAULT_MAX_BODY_BYTES);
    expect(h6.status == Http1HeadStatus.BadRequest);

    const h7 = parseHttp1RequestHead("FOOBAR /x HTTP/1.1\r\n\r\n", DEFAULT_MAX_HEADER_BYTES, DEFAULT_MAX_BODY_BYTES);
    expect(h7.status == Http1HeadStatus.MethodNotAllowed);

    const leak = gpa.deinit();
    expect(leak == .ok);
}

// ============================================================================
// Test 2: decodeChunkedBody & decodeChunkedBodyInto (0B leak)
// ============================================================================
fn testDecodeChunkedBody(): !void {
    let gpa = std.heap.DebugAllocator(.{}){};
    const alloc = gpa.allocator();

    {
        // 2a. Multi-chunk with hex case, chunk extension, and trailer header
        const wire = "5;ext=1\r\nHello\r\n7\r\n, World\r\n1\r\n!\r\n0\r\nX-Checksum: ok\r\n\r\n";
        let out = OwnedBytes.init(alloc);
        defer out.deinit();
        const res = decodeChunkedBodyInto(wire, 1024, *out);
        expect(res.status == ChunkedDecodeStatus.Complete);
        expect_eq(wire.len, res.consumed_bytes);
        expect(std.mem.eql(u8, out.asSlice(), "Hello, World!"));

        // Convenience wrapper decodeChunkedBody (direct optional unwrap — single RAII owner, 0B leak)
        let saw_decoded = false;
        if (decoded_val := decodeChunkedBody(alloc, wire, 1024)) {
            saw_decoded = true;
            expect(std.mem.eql(u8, decoded_val.asSlice(), "Hello, World!"));
        }
        expect(saw_decoded);

        // 2b. 413 guard when decoded size exceeds max_body_bytes
        const res_over = decodeChunkedBodyInto(wire, 8, *out);
        expect(res_over.status == ChunkedDecodeStatus.PayloadTooLarge);
        expect(decodeChunkedBody(alloc, wire, 8) == null);

        // 2c. Incomplete chunked stream -> NeedMore
        const res_need = decodeChunkedBodyInto("5\r\nHel", 1024, *out);
        expect(res_need.status == ChunkedDecodeStatus.NeedMore);

        // 2d. Malformed chunk size & missing CRLF -> Invalid
        const res_bad1 = decodeChunkedBodyInto("ZZZ\r\nabc\r\n0\r\n\r\n", 1024, *out);
        expect(res_bad1.status == ChunkedDecodeStatus.Invalid);
        const res_bad2 = decodeChunkedBodyInto("3\r\nabcXX0\r\n\r\n", 1024, *out);
        expect(res_bad2.status == ChunkedDecodeStatus.Invalid);
    }

    const leak = gpa.deinit();
    expect(leak == .ok);
}

// ============================================================================
// Test 3 & 4: Live Loopback TCP 128 KiB POST, >2.5 KiB Headers, Keep-Alive,
//             24 KiB Chunked POST, and 32 KiB Expect: 100-continue POST
// ============================================================================
fn testLiveLargeBodyAndChunked(): !void {
    const alloc = std.heap.page_allocator;

    let app = App.init();
    * = app
        .get("/ping", hPing)
        .post("/upload", hUploadDigest);

    const port: u16 = 18941;
    let srv = WebServer.init(ServerConfig{
        port: port,
        workers: 2,
        backlog: 128,
        shutdown_grace_ms: 50,
    });
    expect(srv.start(*app));
    defer srv.stop();

    // 3a. 128 KiB POST (64x old 2048B limit) with >2.5 KiB custom headers + Keep-Alive
    {
        const payload_len: usize = 128 * 1024;
        let payload = OwnedBytes.init(alloc);
        defer payload.deinit();
        fillDeterministicPattern(*payload, payload_len);
        const expected_fnv = fnv1a64(payload.asSlice());

        let expected_buf: [96]u8 = undefined;
        const expected_body = std.fmt.bufPrint(&expected_buf, "len={d},fnv={x}", .{ payload_len, expected_fnv }) catch unreachable;

        let req_wire = OwnedBytes.init(alloc);
        defer req_wire.deinit();
        req_wire.appendFmt("POST /upload HTTP/1.1\r\nHost: localhost\r\nContent-Length: {d}\r\nConnection: keep-alive\r\n", .{ payload_len }) catch unreachable;
        let hi: usize = 0;
        while (hi < 40) : (hi += 1) {
            req_wire.appendSlice("X-Large-Header-Padding: 0123456789abcdef0123456789abcdef0123456789abcdef\r\n") catch unreachable;
        }
        req_wire.appendSlice("\r\n") catch unreachable;
        req_wire.appendSlice(payload.asSlice()) catch unreachable;

        const cfd = clientConnectLoopback(port);
        expect(cfd >= 0);
        defer { * = close(cfd); }

        expect(clientWriteAll(cfd, req_wire.asSlice()));

        let resp_buf = OwnedBytes.init(alloc);
        defer resp_buf.deinit();
        clientReadOneHttpResponse(cfd, *resp_buf);
        expect(containsSlice(resp_buf.asSlice(), "200 OK"));
        expect(containsSlice(resp_buf.asSlice(), expected_body));

        // Follow-up GET /ping on the SAME Keep-Alive connection (verifies clean return to fast path)
        const ping_req = "GET /ping HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\n\r\n";
        expect(clientWriteAll(cfd, ping_req));
        clientReadUntilEof(cfd, *resp_buf);
        expect(containsSlice(resp_buf.asSlice(), "200 OK"));
        expect(containsSlice(resp_buf.asSlice(), "pong-ok"));
    }

    // 4a. 24 KiB Transfer-Encoding: chunked POST over real loopback TCP
    {
        const chunk_total: usize = 24 * 1024;
        let payload = OwnedBytes.init(alloc);
        defer payload.deinit();
        fillDeterministicPattern(*payload, chunk_total);
        const expected_fnv = fnv1a64(payload.asSlice());

        let expected_buf: [96]u8 = undefined;
        const expected_body = std.fmt.bufPrint(&expected_buf, "len={d},fnv={x}", .{ chunk_total, expected_fnv }) catch unreachable;

        let wire = OwnedBytes.init(alloc);
        defer wire.deinit();
        wire.appendSlice("POST /upload HTTP/1.1\r\nHost: localhost\r\nTransfer-Encoding: chunked\r\nConnection: close\r\n\r\n") catch unreachable;

        // Split into 4 chunks: 4096 + 8192 + 6144 + 6144 = 24576
        const sizes: [4]usize = [4096, 8192, 6144, 6144];
        let off: usize = 0;
        let si: usize = 0;
        while (si < 4) : (si += 1) {
            const sz = sizes[si];
            wire.appendFmt("{x}\r\n", .{ sz }) catch unreachable;
            wire.appendSlice(payload.asSlice()[off .. off + sz]) catch unreachable;
            wire.appendSlice("\r\n") catch unreachable;
            off += sz;
        }
        wire.appendSlice("0\r\n\r\n") catch unreachable;

        const cfd = clientConnectLoopback(port);
        expect(cfd >= 0);
        defer { * = close(cfd); }

        expect(clientWriteAll(cfd, wire.asSlice()));
        let resp_buf = OwnedBytes.init(alloc);
        defer resp_buf.deinit();
        clientReadUntilEof(cfd, *resp_buf);
        expect(containsSlice(resp_buf.asSlice(), "200 OK"));
        expect(containsSlice(resp_buf.asSlice(), expected_body));
    }

    // 4b. 32 KiB POST with Expect: 100-continue
    {
        const body_len: usize = 32 * 1024;
        let payload = OwnedBytes.init(alloc);
        defer payload.deinit();
        fillDeterministicPattern(*payload, body_len);
        const expected_fnv = fnv1a64(payload.asSlice());

        let expected_buf: [96]u8 = undefined;
        const expected_body = std.fmt.bufPrint(&expected_buf, "len={d},fnv={x}", .{ body_len, expected_fnv }) catch unreachable;

        let hdr_wire = OwnedBytes.init(alloc);
        defer hdr_wire.deinit();
        hdr_wire.appendFmt("POST /upload HTTP/1.1\r\nHost: localhost\r\nExpect: 100-continue\r\nContent-Length: {d}\r\nConnection: close\r\n\r\n", .{ body_len }) catch unreachable;

        const cfd = clientConnectLoopback(port);
        expect(cfd >= 0);
        defer { * = close(cfd); }

        expect(clientWriteAll(cfd, hdr_wire.asSlice()));
        let cont_buf: [256]u8 = undefined;
        const cn = read(cfd, &cont_buf[0], cont_buf.len);
        expect(cn > 0);
        expect(containsSlice(cont_buf[0 .. (cn as usize)], "100 Continue"));

        expect(clientWriteAll(cfd, payload.asSlice()));
        let resp_buf = OwnedBytes.init(alloc);
        defer resp_buf.deinit();
        clientReadUntilEof(cfd, *resp_buf);
        expect(containsSlice(resp_buf.asSlice(), "200 OK"));
        expect(containsSlice(resp_buf.asSlice(), expected_body));
    }
}

// ============================================================================
// Test 5: Live Loopback TCP 413 Payload Too Large + LargeHttpServer 0B leak
// ============================================================================
fn testLive413AndLargeHttpServer(): !void {
    const page_alloc = std.heap.page_allocator;

    let app = App.init();
    * = app.post("/upload", hUploadDigest);

    const port: u16 = 18942;
    let srv = WebServer.init(ServerConfig{
        port: port,
        workers: 1,
        backlog: 64,
        shutdown_grace_ms: 50,
        max_body_bytes: 16384, // 16 KiB cap
    });
    expect(srv.start(*app));
    defer srv.stop();

    // 5a. Content-Length 32 KiB > 16 KiB cap -> 413 Payload Too Large
    {
        let payload = OwnedBytes.init(page_alloc);
        defer payload.deinit();
        fillDeterministicPattern(*payload, 32768);

        let wire = OwnedBytes.init(page_alloc);
        defer wire.deinit();
        wire.appendSlice("POST /upload HTTP/1.1\r\nHost: localhost\r\nContent-Length: 32768\r\nConnection: close\r\n\r\n") catch unreachable;
        wire.appendSlice(payload.asSlice()) catch unreachable;

        const cfd = clientConnectLoopback(port);
        expect(cfd >= 0);
        defer { * = close(cfd); }

        * = clientWriteAll(cfd, wire.asSlice());
        let resp_buf = OwnedBytes.init(page_alloc);
        defer resp_buf.deinit();
        clientReadUntilEof(cfd, *resp_buf);
        expect(containsSlice(resp_buf.asSlice(), "413 Payload Too Large"));
        expect(containsSlice(resp_buf.asSlice(), "payload_too_large"));
    }

    // 5b. Chunked 24 KiB > 16 KiB cap -> 413 Payload Too Large
    {
        let payload = OwnedBytes.init(page_alloc);
        defer payload.deinit();
        fillDeterministicPattern(*payload, 24576);

        let wire = OwnedBytes.init(page_alloc);
        defer wire.deinit();
        wire.appendSlice("POST /upload HTTP/1.1\r\nHost: localhost\r\nTransfer-Encoding: chunked\r\nConnection: close\r\n\r\n") catch unreachable;
        wire.appendSlice("3000\r\n") catch unreachable;
        wire.appendSlice(payload.asSlice()[0..12288]) catch unreachable;
        wire.appendSlice("\r\n3000\r\n") catch unreachable;
        wire.appendSlice(payload.asSlice()[12288..24576]) catch unreachable;
        wire.appendSlice("\r\n0\r\n\r\n") catch unreachable;

        const cfd = clientConnectLoopback(port);
        expect(cfd >= 0);
        defer { * = close(cfd); }

        * = clientWriteAll(cfd, wire.asSlice());
        let resp_buf = OwnedBytes.init(page_alloc);
        defer resp_buf.deinit();
        clientReadUntilEof(cfd, *resp_buf);
        expect(containsSlice(resp_buf.asSlice(), "413 Payload Too Large"));
    }

    // 5c. Subsequent 8 KiB POST (within 16 KiB cap) succeeds -> server stays healthy!
    {
        const ok_len: usize = 8192;
        let payload = OwnedBytes.init(page_alloc);
        defer payload.deinit();
        fillDeterministicPattern(*payload, ok_len);
        const expected_fnv = fnv1a64(payload.asSlice());
        let expected_buf: [96]u8 = undefined;
        const expected_body = std.fmt.bufPrint(&expected_buf, "len={d},fnv={x}", .{ ok_len, expected_fnv }) catch unreachable;

        let wire = OwnedBytes.init(page_alloc);
        defer wire.deinit();
        wire.appendFmt("POST /upload HTTP/1.1\r\nHost: localhost\r\nContent-Length: {d}\r\nConnection: close\r\n\r\n", .{ ok_len }) catch unreachable;
        wire.appendSlice(payload.asSlice()) catch unreachable;

        const cfd = clientConnectLoopback(port);
        expect(cfd >= 0);
        defer { * = close(cfd); }

        expect(clientWriteAll(cfd, wire.asSlice()));
        let resp_buf = OwnedBytes.init(page_alloc);
        defer resp_buf.deinit();
        clientReadUntilEof(cfd, *resp_buf);
        expect(containsSlice(resp_buf.asSlice(), "200 OK"));
        expect(containsSlice(resp_buf.asSlice(), expected_body));
    }

    // 5d. Direct LargeHttpServer.handleConnection over socketpair with DebugAllocator (0B leak!)
    {
        let gpa = std.heap.DebugAllocator(.{}){};
        const dbg_alloc = gpa.allocator();
        {
            let sv: [2]i32 = [-1, -1];
            expect(socketpair(AF_UNIX, SOCK_STREAM, 0, *sv) == 0);
            defer {
                * = close(sv[0]);
                * = close(sv[1]);
            }

            const ok_len: usize = 12288;
            let payload = OwnedBytes.init(dbg_alloc);
            defer payload.deinit();
            fillDeterministicPattern(*payload, ok_len);
            const expected_fnv = fnv1a64(payload.asSlice());
            let expected_buf: [96]u8 = undefined;
            const expected_body = std.fmt.bufPrint(&expected_buf, "len={d},fnv={x}", .{ ok_len, expected_fnv }) catch unreachable;

            let wire = OwnedBytes.init(dbg_alloc);
            defer wire.deinit();
            wire.appendFmt("POST /upload HTTP/1.1\r\nHost: localhost\r\nContent-Length: {d}\r\nConnection: close\r\n\r\n", .{ ok_len }) catch unreachable;
            wire.appendSlice(payload.asSlice()) catch unreachable;

            expect(clientWriteAll(sv[0], wire.asSlice()));
            * = shutdown(sv[0], 1);

            let arena_mem: [4096]u8 = [0; 4096];
            const lsrv = LargeHttpServer.init(LargeHttpServerConfig{ max_body_bytes: 32768 });
            expect(lsrv.handleConnection(sv[1], *app, dbg_alloc, arena_mem[0..]));
            * = shutdown(sv[1], 1);

            let resp_buf = OwnedBytes.init(dbg_alloc);
            defer resp_buf.deinit();
            clientReadUntilEof(sv[0], *resp_buf);
            expect(containsSlice(resp_buf.asSlice(), "200 OK"));
            expect(containsSlice(resp_buf.asSlice(), expected_body));
        }
        const leak = gpa.deinit();
        expect(leak == .ok);
    }
}

pub fn main() {
    test("1. parseHttp1RequestHead: Content-Length, chunked, >2KiB headers, 413/431 guards", testParseHttp1RequestHead);
    test("2. decodeChunkedBody & decodeChunkedBodyInto: multi-chunk, trailers, 413 guard (0B leak)", testDecodeChunkedBody);
    test("3. WebServer live TCP: 128KiB POST + >2.5KiB headers + Keep-Alive + 24KiB chunked + 100-continue", testLiveLargeBodyAndChunked);
    test("4. WebServer live TCP 413 Payload Too Large + LargeHttpServer.handleConnection (0B leak)", testLive413AndLargeHttpServer);
}
