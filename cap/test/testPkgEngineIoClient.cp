// cap/test/testPkgEngineIoClient.cp — Comprehensive tests for engine.io-client package
import {
    protocol,
    hasCORS,
    parseUri,
    encodeQueryString,
    decodeQueryString,
    QueryParam,
    CookieJar,
    parseSetCookie,
    randomString,
    TransportKind,
    TransportReadyState,
    TransportOptions,
    Transport,
    Polling,
    Fetch,
    XHR,
    WebSocketTransport,
    WebTransportClient,
    Socket,
    SocketOptions,
    SocketReadyState,
    parseHandshakeJson,
    createSocket,
} from "engine.io-client";
import { Packet, PacketType } from "engine.io-parser";

const std = @import("std");

fn assertTrue(cond: bool) {
    if (!cond) {
        std.debug.print("ASSERTION FAILED in testPkgEngineIoClient\n", .{});
        std.process.exit(1);
    }
}

pub fn main(): !void {
    let arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    assertTrue(protocol == 4);
    assertTrue(hasCORS);

    // 1. URI parsing & query string codec
    {
        let u = try parseUri(alloc, "https://user:pass@example.com:8443/socket.io/?EIO=4&transport=polling#frag");
        defer u.deinit(alloc);
        assertTrue(std.mem.eql(u8, u.protocol, "https"));
        assertTrue(std.mem.eql(u8, u.user, "user"));
        assertTrue(std.mem.eql(u8, u.password, "pass"));
        assertTrue(std.mem.eql(u8, u.host, "example.com"));
        assertTrue(std.mem.eql(u8, u.port, "8443"));
        assertTrue(u.isSecure());
        assertTrue(u.effectivePort() == 8443);
        assertTrue(std.mem.eql(u8, u.anchor, "frag"));
        assertTrue(std.mem.eql(u8, u.getQueryValue("EIO").?, "4"));
        assertTrue(std.mem.eql(u8, u.getQueryValue("transport").?, "polling"));

        let uri6 = try parseUri(alloc, "http://[::1]:3000/engine.io/");
        defer uri6.deinit(alloc);
        assertTrue(uri6.ipv6);
        assertTrue(std.mem.eql(u8, uri6.host, "::1"));
        assertTrue(uri6.effectivePort() == 3000);

        let qs_list = try decodeQueryString(alloc, "a=1&b=hello%20world");
        defer {
            for (*q of qs_list.items) q.deinit(alloc);
            qs_list.deinit(alloc);
        }
        assertTrue(qs_list.items.len == 2);
        assertTrue(std.mem.eql(u8, qs_list.items[1].value, "hello world"));
        const reenc = try encodeQueryString(alloc, qs_list.items);
        defer alloc.free(reenc);
        assertTrue(std.mem.eql(u8, reenc, "a=1&b=hello%20world"));
    }

    // 2. CookieJar & Set-Cookie parsing
    {
        let jar = CookieJar.init(alloc);
        defer jar.deinit();
        const hdrs: [2][]const u8 = [
            "io=abc123; Path=/; HttpOnly; Max-Age=60",
            "theme=dark; Secure",
        ];
        try jar.parseCookies(hdrs[0..], 1000);
        assertTrue(jar.count() == 2);
        const c1 = try jar.buildCookieHeader(2000);
        defer alloc.free(c1);
        assertTrue(std.mem.eql(u8, c1, "io=abc123; theme=dark"));
        const c2 = try jar.buildCookieHeader(70000);
        defer alloc.free(c2);
        assertTrue(std.mem.eql(u8, c2, "theme=dark"));
        assertTrue(jar.count() == 1);
    }

    // 3. Polling transport open, poll response, write, pause, close
    {
        let poll = Polling.init(alloc, .{
            hostname: "chat.example.com",
            port: 443,
            secure: true,
            path: "/engine.io/",
            timestampRequests: true,
        });
        defer poll.deinit();
        try poll.open();
        assertTrue(poll.polling);
        assertTrue(poll.pending_requests.items.len == 1);
        const u = try poll.uri();
        defer alloc.free(u);
        assertTrue(std.mem.startsWith(u8, u, "https://chat.example.com/engine.io/?"));
        assertTrue(std.mem.indexOf(u8, u, "EIO=4") != null);
        assertTrue(std.mem.indexOf(u8, u, "transport=polling") != null);

        try poll.onPollResponse(200, "0{\"sid\":\"s1\",\"upgrades\":[\"websocket\"],\"pingInterval\":25000,\"pingTimeout\":20000}");
        assertTrue(poll.base.readyState == .open);
        assertTrue(poll.base.writable);

        const pkts: [1]Packet = [.{ packetType: .message, data: .{ .text = "hi" }, owned: false }];
        try poll.write(pkts[0..]);
        assertTrue(poll.base.sent_wire.items.len == 1);
        assertTrue(std.mem.eql(u8, poll.base.sent_wire.items[0], "4hi"));
        try poll.onWriteComplete(200);
        assertTrue(poll.base.writable);
        * = poll.pause();
        assertTrue(poll.base.readyState == .paused);
        try poll.close();
    }

    // 4. WebSocket & WebTransport & Fetch/XHR wrappers
    {
        let ws = WebSocketTransport.init(alloc, .{ hostname: "ws.local", port: 8080, secure: false });
        defer ws.deinit();
        try ws.open();
        try ws.onSocketOpen();
        assertTrue(ws.connected);
        const wu = try ws.uri();
        defer alloc.free(wu);
        assertTrue(std.mem.startsWith(u8, wu, "ws://ws.local:8080/engine.io/?"));
        const pkts: [1]Packet = [.{ packetType: .ping, data: .{ .text = "probe" }, owned: false }];
        try ws.write(pkts[0..]);
        assertTrue(std.mem.eql(u8, ws.base.sent_wire.items[0], "2probe"));
        try ws.onSocketClose(1000, "normal");
        assertTrue(!ws.connected);

        let wt = WebTransportClient.init(alloc, .{ hostname: "wt.local", port: 443, secure: true });
        defer wt.deinit();
        try wt.open();
        try wt.onSessionReady();
        assertTrue(wt.stream_open);
        try wt.close();

        let f = Fetch.init(alloc, .{});
        defer f.deinit();
        assertTrue(f.polling.use_fetch);

        let nx = XHR.initNode(alloc, .{});
        defer nx.deinit();
        assertTrue(nx.is_node);
    }

    // 5. Full Socket lifecycle: open -> handshake -> message -> ping/pong -> upgrade -> timeout/close
    {
        let sock = try createSocket(alloc, "https://realtime.example.com:443/engine.io/?token=xyz", .{
            upgrade: true,
        });
        defer sock.deinit();
        try sock.open();
        assertTrue(sock.readyState == .opening);
        assertTrue(sock.transport.kind() == .polling);

        const hs_json = "{\"sid\":\"sess-42\",\"upgrades\":[\"websocket\"],\"pingInterval\":10000,\"pingTimeout\":5000,\"maxPayload\":65536}";
        try sock.onPacket(.{ packetType: .open, data: .{ .text = hs_json }, owned: false }, 1000);
        assertTrue(sock.readyState == .open);
        assertTrue(std.mem.eql(u8, sock.id.?, "sess-42"));
        assertTrue(sock.pingInterval == 10000);
        assertTrue(sock.pingTimeout == 5000);
        assertTrue(sock.maxPayload == 65536);
        assertTrue(sock.probing_transport == .websocket);

        const upgraded = try sock.completeProbeUpgrade(.websocket, "probe");
        assertTrue(upgraded);
        assertTrue(sock.upgraded);
        assertTrue(sock.transport.kind() == .websocket);
        assertTrue(sock.priorWebsocketSuccess);

        try sock.send("hello world");
        try sock.onPacket(.{ packetType: .message, data: .{ .text = "echo:hello" }, owned: false }, 2000);
        try sock.onPacket(.{ packetType: .ping, data: .none, owned: false }, 5000);
        assertTrue(sock.ping_deadline_ms == 5000 + 15000);

        assertTrue(!(try sock.checkPingTimeout(19000)));
        assertTrue(try sock.checkPingTimeout(20000));
        assertTrue(sock.readyState == .closed);

        const rs = try randomString(alloc, 12345);
        defer alloc.free(rs);
        assertTrue(rs.len == 8);
    }

    std.debug.print("PASS testPkgEngineIoClient\n", .{});
}
