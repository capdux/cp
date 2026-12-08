// cap/test/testPkgEngineIo.cp — Comprehensive tests for engine.io server package
import {
    protocol,
    PROTOCOL_V3,
    ServerErrorCode,
    CookieOptions,
    serializeCookie,
    Base64Id,
    ServerRequest,
    ServerResponse,
    encodePacketV3,
    decodePacketV3,
    encodePayloadV3,
    decodePayloadV3,
    encodePayloadAsBinaryV3,
    decodePayloadAsBinaryV3,
    ServerPolling,
    ServerWebSocket,
    Server,
    uServer,
    listen,
    attach,
    negotiateEncoding,
    computeWebSocketAccept,
    WebSocketResponse,
    MiddlewareChain,
    parseSessionId,
    ResponseWrapper,
    UwsAppRouter,
    ServerStats,
} from "engine.io";
import { Packet, PacketType, freePackets } from "engine.io-parser";

const std = @import("std");

fn assertTrue(cond: bool) {
    if (!cond) {
        std.debug.print("ASSERTION FAILED in testPkgEngineIo\n", .{});
        std.process.exit(1);
    }
}

pub fn main(): !void {
    try runTests();
}

fn runTests(): !void {
    let mem_arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer mem_arena.deinit();
    const alloc = mem_arena.allocator();

    assertTrue(protocol == 4);
    assertTrue(PROTOCOL_V3 == 3);

    // 1. Base64Id + Cookie serializer
    {
        let gen = Base64Id.init(42);
        const id1 = try gen.generateId(alloc);
        const id2 = try gen.generateId(alloc);
        assertTrue(id1.len == 20);
        assertTrue(id2.len == 20);
        assertTrue(!std.mem.eql(u8, id1, id2));

        const cookie = try serializeCookie(alloc, "io", id1, .{
            httpOnly: true,
            secure: true,
            path: "/",
            sameSite: .lax,
            maxAge: 3600,
        });
        assertTrue(std.mem.indexOf(u8, cookie, "io=") != null);
        assertTrue(std.mem.indexOf(u8, cookie, "HttpOnly") != null);
        assertTrue(std.mem.indexOf(u8, cookie, "Secure") != null);
        assertTrue(std.mem.indexOf(u8, cookie, "Max-Age=3600") != null);
    }

    // 2. Engine.IO v3 legacy parser (text + binary payloads)
    {
        const pkts: [2]Packet = [
            .{ packetType: .ping, data: .{ .text = "probe" }, owned: false },
            .{ packetType: .message, data: .{ .text = "hello v3" }, owned: false },
        ];
        let enc = try encodePayloadV3(alloc, pkts[0..], false);
        defer enc.deinit(alloc);
        switch (enc) {
            .text => |t| {
                const decoded = try decodePayloadV3(alloc, t);
                defer freePackets(alloc, decoded);
                assertTrue(decoded.len == 2);
                assertTrue(decoded[0].packetType == .ping);
                assertTrue(decoded[1].packetType == .message);
            },
            .binary => assertTrue(false),
        }

        const bin_pkts: [2]Packet = [
            .{ packetType: .message, data: .{ .text = "abc" }, owned: false },
            .{ packetType: .message, data: .{ .binary = "XYZ" }, owned: false },
        ];
        const bin_wire = try encodePayloadAsBinaryV3(alloc, bin_pkts[0..]);
        const bin_dec = try decodePayloadAsBinaryV3(alloc, bin_wire);
        defer freePackets(alloc, bin_dec);
        assertTrue(bin_dec.len == 2);
        assertTrue(bin_dec[1].packetType == .message);
    }

    // 3. Server handshake, polling message round-trip, CORS, and WebSocket upgrade
    {
        let srv = listen(alloc, 3000, .{
            allowUpgrades: true,
            allowEIO3: true,
            cookie: .{ name: "io", path: "/", httpOnly: true },
            cors: .{ enabled: true, origin: "*", credentials: true },
        });
        defer srv.deinit();

        // Handshake GET /engine.io/?EIO=4&transport=polling
        let req1 = try ServerRequest.init(alloc, "GET", "/engine.io/?EIO=4&transport=polling", "127.0.0.1");
        defer req1.deinit();
        let res1 = ServerResponse.init(alloc);
        defer res1.deinit();

        try srv.handleRequest(&req1, &res1, 1000);
        assertTrue(res1.statusCode == 200);
        assertTrue(srv.clientsCount() == 1);
        assertTrue(res1.getHeader("Set-Cookie") != null);
        assertTrue(res1.getHeader("Access-Control-Allow-Origin") != null);

        const sid = parseSessionId(res1.body.items).?;
        assertTrue(sid.len == 20);

        // POST message to existing session
        let post_url: std.ArrayList(u8) = .empty;
        try post_url.appendSlice(alloc, "/engine.io/?EIO=4&transport=polling&sid=");
        try post_url.appendSlice(alloc, sid);
        let req2 = try ServerRequest.init(alloc, "POST", post_url.items, "127.0.0.1");
        defer req2.deinit();
        try req2.setBody("4hello from client");
        let res2 = ServerResponse.init(alloc);
        defer res2.deinit();
        try srv.handleRequest(&req2, &res2, 2000);
        assertTrue(res2.statusCode == 200);
        assertTrue(std.mem.eql(u8, res2.body.items, "ok"));

        // Upgrade polling -> websocket
        let up_url: std.ArrayList(u8) = .empty;
        try up_url.appendSlice(alloc, "/engine.io/?EIO=4&transport=websocket&sid=");
        try up_url.appendSlice(alloc, sid);
        let req3 = try ServerRequest.init(alloc, "GET", up_url.items, "127.0.0.1");
        defer req3.deinit();
        const upgraded_sock = try srv.handleUpgrade(&req3, 3000);
        assertTrue(upgraded_sock != null);
        assertTrue(upgraded_sock.?.upgraded);
        assertTrue(std.mem.eql(u8, upgraded_sock.?.transport.name(), "websocket"));

        // Invalid transport returns error JSON
        let bad_req = try ServerRequest.init(alloc, "GET", "/engine.io/?EIO=4&transport=carrier_pigeon", "127.0.0.1");
        defer bad_req.deinit();
        let bad_res = ServerResponse.init(alloc);
        defer bad_res.deinit();
        try srv.handleRequest(&bad_req, &bad_res, 4000);
        assertTrue(bad_res.statusCode == 400);
        assertTrue(std.mem.indexOf(u8, bad_res.body.items, "Transport unknown") != null);

        try srv.close();
        assertTrue(srv.clientsCount() == 0);
    }

    // 4. RFC 6455 Sec-WebSocket-Accept + MiddlewareChain + Compression negotiation + uWS router
    {
        // RFC 6455 Section 1.3 canonical test vector
        const accept = try computeWebSocketAccept(alloc, "dGhlIHNhbXBsZSBub25jZQ==");
        assertTrue(std.mem.eql(u8, accept, "s3pPLMBiTxaQ9kYGzzhZRbK+xOo="));

        let ws_res = WebSocketResponse.init(alloc);
        defer ws_res.deinit();
        const wire = try ws_res.writeUpgradeHandshake("dGhlIHNhbXBsZSBub25jZQ==", null);
        assertTrue(std.mem.indexOf(u8, wire, "101 Switching Protocols") != null);
        assertTrue(std.mem.indexOf(u8, wire, "s3pPLMBiTxaQ9kYGzzhZRbK+xOo=") != null);

        const enc = negotiateEncoding("deflate, gzip;q=1.0", .{}, 2048);
        assertTrue(enc == .gzip);
        const enc_small = negotiateEncoding("gzip", .{}, 100);
        assertTrue(enc_small == .identity);

        let mw = MiddlewareChain.init(alloc);
        defer mw.deinit();
        try mw.addRequireHeader("auth", "authorization", "Bearer ");
        try mw.addResponseHeader("hdr", "X-Powered-By", "engine.io-cp");
        let req = try ServerRequest.init(alloc, "GET", "/engine.io/?EIO=4&transport=polling", "127.0.0.1");
        defer req.deinit();
        let res = ServerResponse.init(alloc);
        defer res.deinit();
        assertTrue((try mw.run(&req, &res)) == .reject_forbidden);
        try req.setHeader("Authorization", "Bearer secret123");
        assertTrue((try mw.run(&req, &res)) == .allow);
        assertTrue(std.mem.eql(u8, res.getHeader("X-Powered-By").?, "engine.io-cp"));

        let uws = try UwsAppRouter.init(alloc, .{ path: "/engine.io/" });
        defer uws.deinit();
        let wrap = ResponseWrapper.init(alloc);
        defer wrap.deinit();
        try uws.dispatchHttp(&req, &wrap, 5000);
        assertTrue(wrap.statusCode == 200);
        assertTrue(uws.clientsCount() == 1);

        let stats = ServerStats{};
        stats.recordConnect();
        stats.recordUpgrade();
        stats.recordTraffic(128, 256);
        assertTrue(stats.active_connections == 1 and stats.total_upgrades == 1);
    }

    std.debug.print("PASS testPkgEngineIo\n", .{});
}
