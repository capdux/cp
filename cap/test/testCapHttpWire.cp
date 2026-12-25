// cap/test/testCapHttpWire.cp
// Unit tests for @cap/http-wire (RFC 9112 parser/serializer + POSIX loopback TCP listener).

const std = @import("std");
import { test, expect_eq } from "cap:test";
import {
    HttpWireError,
    ParsedHttp1Request,
    Http1Response,
    httpStatusText,
    parseHttp1Request,
    serializeHttp1Request,
    serializeHttp1Response,
    LoopbackTcpListener,
    connectLoopback,
} from "@cap/http-wire";

test("1. @cap/http-wire — RFC 9112 zero-copy request parsing & malformed rejection", () => {
    const raw =
        "POST /v1/chat?stream=true&model=cp HTTP/1.1\r\n" ++
        "Host: 127.0.0.1:4096\r\n" ++
        "Origin: http://localhost:3000\r\n" ++
        "X-Tenant-Id: acme-corp\r\n" ++
        "Authorization: Bearer tok_123\r\n" ++
        "Content-Type: application/json\r\n" ++
        "Content-Length: 17\r\n" ++
        "Last-Event-ID: 42\r\n" ++
        "\r\n" ++
        "{\"hello\":\"world\"}";

    const req = try parseHttp1Request(raw);
    expect_eq(std.mem.eql(u8, req.method, "POST"), true);
    expect_eq(std.mem.eql(u8, req.path, "/v1/chat"), true);
    expect_eq(std.mem.eql(u8, req.query, "stream=true&model=cp"), true);
    expect_eq(std.mem.eql(u8, req.version, "HTTP/1.1"), true);
    expect_eq(std.mem.eql(u8, req.host, "127.0.0.1:4096"), true);
    expect_eq(std.mem.eql(u8, req.origin, "http://localhost:3000"), true);
    expect_eq(std.mem.eql(u8, req.tenant_id, "acme-corp"), true);
    expect_eq(std.mem.eql(u8, req.authorization, "Bearer tok_123"), true);
    expect_eq(std.mem.eql(u8, req.content_type, "application/json"), true);
    expect_eq(req.content_length, 17);
    expect_eq(req.last_event_id, 42);
    expect_eq(std.mem.eql(u8, req.body, "{\"hello\":\"world\"}"), true);

    // Malformed request without CRLFCRLF
    let got_malformed = false;
    * = parseHttp1Request("GET / HTTP/1.1\r\nHost: x") catch |e| {
        if (e == HttpWireError.MalformedRequest) {
            got_malformed = true;
        }
        ParsedHttp1Request {}
    };
    expect_eq(got_malformed, true);
});

test("2. @cap/http-wire — RFC 9112 request & response serialization", () => {
    const alloc = std.testing.allocator;

    let req_wire = try serializeHttp1Request(
        alloc,
        "POST",
        "/api/ping?v=1",
        "127.0.0.1:8080",
        "application/json",
        "{\"ok\":true}",
    );
    defer req_wire.deinit();

    const parsed = try parseHttp1Request(req_wire.asSlice());
    expect_eq(std.mem.eql(u8, parsed.method, "POST"), true);
    expect_eq(std.mem.eql(u8, parsed.path, "/api/ping"), true);
    expect_eq(std.mem.eql(u8, parsed.query, "v=1"), true);
    expect_eq(std.mem.eql(u8, parsed.body, "{\"ok\":true}"), true);

    let resp = Http1Response.init(alloc, 201, "application/json");
    defer resp.deinit();
    resp.cors_origin = "http://localhost:3000";
    try resp.addHeader("X-Request-Id", "req-001");
    try resp.appendBody("{\"created\":true}");

    let wire = try serializeHttp1Response(alloc, &resp);
    defer wire.deinit();

    const s = wire.asSlice();
    expect_eq(std.mem.startsWith(u8, s, "HTTP/1.1 201 Created\r\n"), true);
    expect_eq(std.mem.indexOf(u8, s, "Content-Type: application/json\r\n") != null, true);
    expect_eq(std.mem.indexOf(u8, s, "Content-Length: 16\r\n") != null, true);
    expect_eq(std.mem.indexOf(u8, s, "Access-Control-Allow-Origin: http://localhost:3000\r\n") != null, true);
    expect_eq(std.mem.indexOf(u8, s, "X-Request-Id: req-001\r\n") != null, true);
    expect_eq(std.mem.endsWith(u8, s, "\r\n\r\n{\"created\":true}"), true);
    expect_eq(std.mem.eql(u8, httpStatusText(404), "Not Found"), true);
});

test("3. @cap/http-wire — bindLoopback(0) ephemeral port & loopback HTTP/1.1 round-trip", () => {
    const alloc = std.testing.allocator;

    let listener = try LoopbackTcpListener.bindLoopback(0);
    defer listener.deinit();
    expect_eq(listener.port > 0, true);

    // Connect client to ephemeral loopback port (kernel completes handshake via listen backlog)
    let client = try connectLoopback(listener.port);
    defer client.deinit();

    let server_conn = try listener.acceptOne();
    defer server_conn.deinit();

    // Client sends HTTP/1.1 request
    let raw_req = try serializeHttp1Request(
        alloc,
        "POST",
        "/echo?src=loopback",
        "127.0.0.1",
        "text/plain",
        "ping-wire",
    );
    defer raw_req.deinit();
    try client.writeAll(raw_req.asSlice());

    // Server reads & parses request, writes HTTP/1.1 response, and closes server-side conn
    let buf: [4096]u8 = [0; 4096];
    const n = try server_conn.readInto(buf[0..]);
    expect_eq(n > 0, true);
    const parsed = try parseHttp1Request(buf[0..n]);
    expect_eq(std.mem.eql(u8, parsed.method, "POST"), true);
    expect_eq(std.mem.eql(u8, parsed.path, "/echo"), true);
    expect_eq(std.mem.eql(u8, parsed.query, "src=loopback"), true);
    expect_eq(std.mem.eql(u8, parsed.body, "ping-wire"), true);

    let resp = Http1Response.init(alloc, 200, "text/plain");
    defer resp.deinit();
    try resp.appendBody("pong:");
    try resp.appendBody(parsed.body);

    let wire_resp = try serializeHttp1Response(alloc, &resp);
    defer wire_resp.deinit();
    try server_conn.writeAll(wire_resp.asSlice());
    server_conn.closeConn();

    // Client reads full response until EOF
    let received = try client.readAll(alloc, 4096);
    defer received.deinit();

    expect_eq(std.mem.startsWith(u8, received.asSlice(), "HTTP/1.1 200 OK\r\n"), true);
    expect_eq(std.mem.endsWith(u8, received.asSlice(), "\r\n\r\npong:ping-wire"), true);
});
