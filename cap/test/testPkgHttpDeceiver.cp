// Tests for http-deceiver (npm/http-deceiver@1.2.7)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Deceiver,
    DeceiverOptions,
    HeaderPair,
    RequestInfo,
    ResponseInfo,
    methodToCode,
    codeToMethod,
    isUpgradeRequest,
    toHeaderList,
} from "http-deceiver";

test("http-deceiver: methodToCode and codeToMethod roundtrip", () => {
    const get_code = methodToCode("GET").?;
    expect(std.mem.eql(u8, codeToMethod(get_code).?, "GET")).toBe(true);
    const post_code = methodToCode("POST").?;
    expect(std.mem.eql(u8, codeToMethod(post_code).?, "POST")).toBe(true);
    expect(methodToCode("INVALID_METHOD") == null).toBe(true);
});

test("http-deceiver: isUpgradeRequest detects CONNECT, Upgrade, Connection: keep-alive, Upgrade", () => {
    const empty: [0]HeaderPair = [];
    expect(isUpgradeRequest("CONNECT", &empty)).toBe(true);
    expect(isUpgradeRequest("GET", &empty)).toBe(false);

    const h1: [1]HeaderPair = [HeaderPair { name: "Upgrade", value: "websocket" }];
    expect(isUpgradeRequest("GET", &h1)).toBe(true);

    const h2: [1]HeaderPair = [HeaderPair { name: "Connection", value: "keep-alive, Upgrade" }];
    expect(isUpgradeRequest("GET", &h2)).toBe(true);

    const h3: [1]HeaderPair = [HeaderPair { name: "Connection", value: "downgrade" }];
    expect(isUpgradeRequest("GET", &h3)).toBe(false);
});

test("http-deceiver: emitRequest + emitBody + emitMessageComplete wire & events", () => {
    const alloc = std.testing.allocator;
    let d = Deceiver.create(alloc, DeceiverOptions { chunked: true });
    defer d.deinit();

    const hdrs: [2]HeaderPair = [
        HeaderPair { name: "Host", value: "example.com" },
        HeaderPair { name: "Transfer-Encoding", value: "chunked" },
    ];
    try d.emitRequest(RequestInfo { method: "POST", path: "/submit", headers: &hdrs });
    const n = try d.execute("hello world", 0, 5);
    expect(n).toBe(5);
    try d.emitBody(" world");
    try d.finish();

    expect(std.mem.eql(u8, d.bodyBytes(), "hello world")).toBe(true);
    const expected_wire = "POST /submit HTTP/1.1\r\nHost: example.com\r\nTransfer-Encoding: chunked\r\n\r\n5\r\nhello\r\n6\r\n world\r\n0\r\n\r\n";
    expect(std.mem.eql(u8, d.wireBytes(), expected_wire)).toBe(true);
    expect(d.events().len).toBe(5);
    expect(d.events()[0].kind == .headers_complete).toBe(true);
    expect(d.events()[4].kind == .message_complete).toBe(true);
});

test("http-deceiver: emitResponse + toHeaderList", () => {
    const alloc = std.testing.allocator;
    let d = Deceiver.create(alloc, DeceiverOptions { is_client: true });
    defer d.deinit();

    const hdrs: [1]HeaderPair = [HeaderPair { name: "Content-Length", value: "2" }];
    const flat = try toHeaderList(alloc, &hdrs);
    defer alloc.free(flat);
    expect(flat.len).toBe(2);
    expect(std.mem.eql(u8, flat[0], "Content-Length")).toBe(true);
    expect(std.mem.eql(u8, flat[1], "2")).toBe(true);

    try d.emitResponse(ResponseInfo { status: 200, reason: "OK", headers: &hdrs });
    try d.emitBody("ok");
    try d.emitMessageComplete();

    const expected = "HTTP/1.1 200 OK\r\nContent-Length: 2\r\n\r\nok";
    expect(std.mem.eql(u8, d.wireBytes(), expected)).toBe(true);
});
