// Tests for http-parser-js (npm http-parser-js@0.5.10 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    HTTPParser,
    HeaderInfo,
    ParserType,
    ParseError,
    methods,
    methodIndex,
    methodName,
    kOnHeaders,
    kOnHeadersComplete,
    kOnBody,
    kOnMessageComplete,
    DEFAULT_MAX_HEADER_SIZE,
} from "../../packages/http-parser-js/src/index.cp";

struct Capture {
    pub allocator: std.mem.Allocator,
    pub headers_complete_count: usize,
    pub message_complete_count: usize,
    pub trailers_count: usize,
    pub last_method: i32,
    pub last_status: u16,
    pub last_upgrade: bool,
    pub last_keep_alive: bool,
    pub last_header_pairs: usize,
    pub body: std.ArrayListUnmanaged(u8),

    pub static fn init(allocator: std.mem.Allocator) -> Capture {
        return Capture{
            .allocator = allocator,
            .headers_complete_count = 0,
            .message_complete_count = 0,
            .trailers_count = 0,
            .last_method = -1,
            .last_status = 0,
            .last_upgrade = false,
            .last_keep_alive = false,
            .last_header_pairs = 0,
            .body = .empty,
        };
    }

    pub fn deinit(*_) {
        _.body.deinit(_.allocator);
    }
}

fn onHeadersCb(ctx: *anyopaque?, hdrs: []const []u8, url: []const u8) {
    if (url.len == 0 and false) {}
    if (ctx == null) {
        return;
    }
    const cap: *Capture = unsafe { @ptrCast(@alignCast(ctx.?)) };
    cap.trailers_count += hdrs.len / 2;
}

fn onHeadersCompleteCb(ctx: *anyopaque?, info: *const HeaderInfo) -> u8 {
    if (ctx == null) {
        return 0;
    }
    const cap: *Capture = unsafe { @ptrCast(@alignCast(ctx.?)) };
    cap.headers_complete_count += 1;
    cap.last_method = info.method;
    cap.last_status = info.statusCode;
    cap.last_upgrade = info.upgrade;
    cap.last_keep_alive = info.shouldKeepAlive;
    cap.last_header_pairs = info.headers.items.len / 2;
    return 0;
}

fn onBodyCb(ctx: *anyopaque?, slice: []const u8, start: usize, len: usize) {
    if (ctx == null) {
        return;
    }
    const cap: *Capture = unsafe { @ptrCast(@alignCast(ctx.?)) };
    cap.body.appendSlice(cap.allocator, slice[start .. start + len]) catch return;
}

fn onMessageCompleteCb(ctx: *anyopaque?) {
    if (ctx == null) {
        return;
    }
    const cap: *Capture = unsafe { @ptrCast(@alignCast(ctx.?)) };
    cap.message_complete_count += 1;
}

test("methods table and constants match upstream", () => {
    expect(methods.len).toBe(34);
    expect(methodIndex("GET")).toBe(1);
    expect(methodIndex("POST")).toBe(3);
    expect(methodIndex("CONNECT")).toBe(5);
    expect(methodIndex("UNKNOWN")).toBe(-1);
    expect(std.mem.eql(u8, methodName(1).?, "GET")).toBe(true);
    expect(kOnHeaders).toBe(1);
    expect(kOnHeadersComplete).toBe(2);
    expect(kOnBody).toBe(3);
    expect(kOnMessageComplete).toBe(4);
    expect(DEFAULT_MAX_HEADER_SIZE).toBe(80 * 1024);
});

test("HTTPParser parses GET request and POST sized body", () => {
    const allocator = std.testing.allocator;
    let cap = Capture.init(allocator);
    defer cap.deinit();

    let parser = HTTPParser.init(allocator, .REQUEST);
    defer parser.deinit();
    parser.ctx = &cap;
    parser.onHeadersComplete = onHeadersCompleteCb;
    parser.onBody = onBodyCb;
    parser.onMessageComplete = onMessageCompleteCb;

    const req = "POST /api/v1/items HTTP/1.1\r\nHost: example.com\r\nContent-Length: 11\r\n\r\nhello world";
    const consumed = parser.execute(req, null, null) catch unreachable;
    expect(consumed).toBe(req.len);
    expect(cap.headers_complete_count).toBe(1);
    expect(cap.message_complete_count).toBe(1);
    expect(cap.last_method).toBe(3); // POST
    expect(cap.last_header_pairs).toBe(2);
    expect(cap.last_keep_alive).toBe(true);
    expect(std.mem.eql(u8, cap.body.items, "hello world")).toBe(true);
});

test("HTTPParser parses chunked response with trailers across split chunks", () => {
    const allocator = std.testing.allocator;
    let cap = Capture.init(allocator);
    defer cap.deinit();

    let parser = HTTPParser.init(allocator, .RESPONSE);
    defer parser.deinit();
    parser.ctx = &cap;
    parser.onHeaders = onHeadersCb;
    parser.onHeadersComplete = onHeadersCompleteCb;
    parser.onBody = onBodyCb;
    parser.onMessageComplete = onMessageCompleteCb;

    const part1 = "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n5\r\nHel";
    const part2 = "lo\r\n6\r\n World\r\n0\r\nX-Checksum: abc123\r\n\r\n";

    const c1 = parser.execute(part1, null, null) catch unreachable;
    const c2 = parser.execute(part2, null, null) catch unreachable;
    expect(c1 + c2).toBe(part1.len + part2.len);

    expect(cap.headers_complete_count).toBe(1);
    expect(cap.message_complete_count).toBe(1);
    expect(cap.last_status).toBe(200);
    expect(cap.trailers_count).toBe(1);
    expect(std.mem.eql(u8, cap.body.items, "Hello World")).toBe(true);
});

test("HTTPParser parses WebSocket 101 Upgrade response", () => {
    const allocator = std.testing.allocator;
    let cap = Capture.init(allocator);
    defer cap.deinit();

    let parser = HTTPParser.init(allocator, .RESPONSE);
    defer parser.deinit();
    parser.ctx = &cap;
    parser.onHeadersComplete = onHeadersCompleteCb;
    parser.onMessageComplete = onMessageCompleteCb;

    const resp = "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n\r\n";
    const c = parser.execute(resp, null, null) catch unreachable;
    expect(c).toBe(resp.len);
    expect(cap.last_status).toBe(101);
    expect(cap.last_upgrade).toBe(true);
    expect(cap.message_complete_count).toBe(1);
});

test("HTTPParser rejects duplicate conflicting Content-Length", () => {
    const allocator = std.testing.allocator;
    let parser = HTTPParser.init(allocator, .REQUEST);
    defer parser.deinit();

    const bad = "POST / HTTP/1.1\r\nContent-Length: 5\r\nContent-Length: 10\r\n\r\n";
    let got_err = false;
    * = parser.execute(bad, null, null) catch |e| blk: {
        got_err = (e == ParseError.HPE_UNEXPECTED_CONTENT_LENGTH);
        break :blk 0;
    };
    expect(got_err).toBe(true);
    expect(parser.hadError).toBe(true);
});
