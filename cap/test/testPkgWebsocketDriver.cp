// Tests for websocket-driver (npm/websocket-driver@0.8.3)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    DriverState,
    DriverEventKind,
    DriverOptions,
    ClientDriver,
    ServerDriver,
    ProxyDriver,
    Draft75Driver,
    Draft76Driver,
    generateAccept,
} from "websocket-driver";

test("websocket-driver: RFC 6455 Sec-WebSocket-Accept vector", () => {
    const alloc = std.testing.allocator;
    const accept = try generateAccept(alloc, "dGhlIHNhbXBsZSBub25jZQ==");
    defer alloc.free(accept);
    expect(std.mem.eql(u8, accept, "s3pPLMBiTxaQ9kYGzzhZRbK+xOo=")).toBe(true);
});

test("websocket-driver: full client-server RFC 6455 handshake, text/binary/ping/close", () => {
    const alloc = std.testing.allocator;
    const protos: [2][]const u8 = ["chat", "superchat"];
    let client = try ClientDriver.init(alloc, "ws://example.com:8080/chat", DriverOptions { protocols: &protos }, 42);
    defer client.deinit();
    let server = ServerDriver.init(alloc, DriverOptions { protocols: &protos });
    defer server.deinit();

    // 1. Client initiates handshake
    expect(try client.start()).toBe(true);
    const req_wire = try client.takeOutput(alloc);
    defer alloc.free(req_wire);

    // 2. Server parses upgrade request and sends 101 response
    try server.parse(req_wire);
    expect(server.handshake_ready).toBe(true);
    expect(try server.start()).toBe(true);
    expect(server.hybi.state == DriverState.open).toBe(true);
    expect(server.hybi.protocol != null).toBe(true);
    expect(std.mem.eql(u8, server.hybi.protocol.?, "chat")).toBe(true);

    const resp_wire = try server.takeOutput(alloc);
    defer alloc.free(resp_wire);

    // 3. Client parses 101 response
    try client.parse(resp_wire);
    expect(client.handshake_done).toBe(true);
    expect(client.hybi.state == DriverState.open).toBe(true);

    // 4. Client -> Server masked text frame
    expect(try client.text("hello websocket!")).toBe(true);
    const c2s_wire = try client.takeOutput(alloc);
    defer alloc.free(c2s_wire);
    try server.parse(c2s_wire);
    expect(server.hybi.events.items.len == 2).toBe(true);
    expect(server.hybi.events.items[1].kind == DriverEventKind.message).toBe(true);
    expect(std.mem.eql(u8, server.hybi.events.items[1].data, "hello websocket!")).toBe(true);

    // 5. Server -> Client unmasked binary + ping -> automatic pong
    const bin_msg: [4]u8 = [0xDE, 0xAD, 0xBE, 0xEF];
    expect(try server.binary(&bin_msg)).toBe(true);
    expect(try server.ping("hb")).toBe(true);
    const s2c_wire = try server.takeOutput(alloc);
    defer alloc.free(s2c_wire);
    try client.parse(s2c_wire);
    expect(client.hybi.events.items.len == 3).toBe(true);
    expect(client.hybi.events.items[1].is_binary).toBe(true);
    expect(client.hybi.events.items[1].data.len == 4).toBe(true);
    expect(client.hybi.events.items[2].kind == DriverEventKind.ping).toBe(true);

    // Client should have auto-enqueued a masked pong
    const pong_wire = try client.takeOutput(alloc);
    defer alloc.free(pong_wire);
    try server.parse(pong_wire);
    expect(server.hybi.events.items[2].kind == DriverEventKind.pong).toBe(true);
    expect(std.mem.eql(u8, server.hybi.events.items[2].data, "hb")).toBe(true);

    // 6. Clean close handshake
    expect(try client.close("bye", 1000)).toBe(true);
    const close_wire = try client.takeOutput(alloc);
    defer alloc.free(close_wire);
    try server.parse(close_wire);
    expect(server.hybi.state == DriverState.closed).toBe(true);
});

test("websocket-driver: ProxyDriver CONNECT and Draft75/76 framing", () => {
    const alloc = std.testing.allocator;
    let proxy = try ProxyDriver.init(alloc, "wss://target.example:443/ws");
    defer proxy.deinit();
    try proxy.start();
    const req = try proxy.takeOutput(alloc);
    defer alloc.free(req);
    expect(std.mem.startsWith(u8, req, "CONNECT target.example:443 HTTP/1.1\r\n")).toBe(true);
    try proxy.parse("HTTP/1.1 200 Connection Established\r\n\r\n");
    expect(proxy.connected).toBe(true);

    let d75 = Draft75Driver.init(alloc, "ws://example.com/", "http://example.com");
    defer d75.deinit();
    expect(try d75.start()).toBe(true);
    const frame_in: [7]u8 = [0x00, 'h', 'i', 'x', 'i', 'e', 0xFF];
    try d75.parse(&frame_in);
    expect(d75.events.items.len == 2).toBe(true);
    expect(std.mem.eql(u8, d75.events.items[1].data, "hixie")).toBe(true);

    let d76 = Draft76Driver.init(alloc, "ws://example.com/", "http://example.com", "18x 6]8vM;54 *(5:  {   U1]8  z [  8", "1_ tx7X d  <  nw  334J702) 7]o}` 0");
    defer d76.deinit();
    const head8: [8]u8 = [0x54, 0x6D, 0x5E, 0x68, 0x39, 0x25, 0x45, 0x20];
    try d76.parse(&head8);
    expect(d76.handshake_done).toBe(true);
});
