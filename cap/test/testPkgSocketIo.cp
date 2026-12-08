// cap/test/testPkgSocketIo.cp — Comprehensive tests for socket.io v4 server package
import {
    version,
    isSocketReservedEvent,
    isNamespaceReservedEvent,
    DisconnectReason,
    Handshake,
    StrictEventEmitter,
    BroadcastOperator,
    Socket,
    Client,
    Namespace,
    ParentNamespace,
    Server,
    UwsAdapterPatch,
    computeUwsTopic,
    resolveClientAsset,
    RoomIndex,
    SessionRecoveryStore,
    ClusterMessage,
    parseWirePacket,
    formatWirePacket,
    formatEventArrayJson,
    AnyHookRegistry,
    TokenBucketLimiter,
    formatSnapshotJson,
} from "socket.io";
import { PacketType } from "socket.io-parser";
import { ServerRequest, ServerResponse } from "engine.io";

const std = @import("std");

fn assertTrue(cond: bool) {
    if (!cond) {
        std.debug.print("ASSERTION FAILED in testPkgSocketIo\n", .{});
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

    assertTrue(std.mem.eql(u8, version, "4.8.4"));
    assertTrue(isSocketReservedEvent("connect"));
    assertTrue(!isSocketReservedEvent("chat_message"));
    assertTrue(isNamespaceReservedEvent("connection"));

    // 1. Server, namespaces, dynamic ParentNamespace, auth middleware, rooms & broadcast
    {
        let io = try Server.init(alloc, .{
            path: "/socket.io/",
            serveClient: true,
            connectionStateRecovery: .{
                enabled: true,
                maxDisconnectionDuration: 60000,
                skipMiddlewares: true,
            },
        });
        defer io.deinit();
        * = io.listen(3000);
        assertTrue(std.mem.eql(u8, io.path(), "/socket.io"));
        assertTrue(io.namespaceCount() == 1);

        // Serve static client asset
        let asset_req = try ServerRequest.init(alloc, "GET", "/socket.io/socket.io.min.js", "127.0.0.1");
        defer asset_req.deinit();
        let asset_res = ServerResponse.init(alloc);
        defer asset_res.deinit();
        assertTrue(try io.handleHttpRequest(&asset_req, &asset_res, 1000));
        assertTrue(asset_res.statusCode == 200);
        assertTrue(std.mem.eql(u8, asset_res.getHeader("Content-Type").?, "application/javascript"));

        // Register auth middleware on /admin
        const admin_nsp = try io.of("/admin");
        try admin_nsp.useRequireAuth("admin_guard", "token", "super-secret");

        const c1 = try io.onConnection("eio-1", "10.0.0.1", 1000);
        const c2 = try io.onConnection("eio-2", "10.0.0.2", 1000);

        // Unauthorized attempt to /admin fails
        let bad_hs = try Handshake.init(alloc, "10.0.0.1", "/socket.io/", 1000);
        try bad_hs.setAuth("token", "wrong");
        const rejected = try io.connectClientToNamespace(c1, "/admin", move bad_hs, 1000);
        assertTrue(rejected == null);
        assertTrue(c1.encoded_frames.items.len == 1);

        // Authorized connection to /admin succeeds
        let ok_hs = try Handshake.init(alloc, "10.0.0.1", "/socket.io/", 1000);
        try ok_hs.setAuth("token", "super-secret");
        const s_admin = (try io.connectClientToNamespace(c1, "/admin", move ok_hs, 1000)).?;
        assertTrue(s_admin.connected);
        assertTrue(s_admin.pid != null);

        // Connect both clients to default "/" namespace
        let hs1 = try Handshake.init(alloc, "10.0.0.1", "/socket.io/", 1000);
        let hs2 = try Handshake.init(alloc, "10.0.0.2", "/socket.io/", 1000);
        const s1 = (try io.connectClientToNamespace(c1, "/", move hs1, 1000)).?;
        const s2 = (try io.connectClientToNamespace(c2, "/", move hs2, 1000)).?;
        try s1.join("room-a");
        try s2.join("room-a");
        try s2.join("vip");

        // Broadcast to room-a except vip -> only s1 receives
        let op = try io.to("room-a");
        defer op.deinit();
        * = try op.except("vip");
        let act = try op.buildEmitAction("news", "{\"hi\":1}");
        defer act.deinit(alloc);
        const delivered = try io.sockets().applyBroadcast(&act);
        assertTrue(delivered == 1);

        // Emit with ack & timeout check
        * = s1.timeout(500);
        const aid = try s1.emitWithAck("ping_app", "{}", 1000);
        assertTrue(try s1.onAck(aid, "{\"ok\":true}"));

        // Connection State Recovery: disconnect s1 with transport_close, then reconnect with pid
        const saved_pid = try alloc.dupe(u8, s1.pid.?);
        const saved_sid = try alloc.dupe(u8, s1.id);
        assertTrue(try io.sockets().removeSocket(s1.id, .transport_close, 2000));
        let rec_hs = try Handshake.init(alloc, "10.0.0.1", "/socket.io/", 5000);
        try rec_hs.setAuth("pid", saved_pid);
        const s1_rec = (try io.connectClientToNamespace(c1, "/", move rec_hs, 5000)).?;
        assertTrue(s1_rec.recovered);
        assertTrue(std.mem.eql(u8, s1_rec.id, saved_sid));
        assertTrue(s1_rec.inRoom("room-a"));

        // Dynamic ParentNamespace
        const dyn_nsp = try io.ofDynamic("/tenant-");
        const t1 = try io.of("/tenant-acme");
        assertTrue(std.mem.eql(u8, t1.name, "/tenant-acme"));
        assertTrue(dyn_nsp.childCount() == 1);

        // fetchSockets
        let remote = try io.fetchSockets();
        defer {
            for (*rs of remote.items) rs.deinit();
            remote.deinit(alloc);
        }
        assertTrue(remote.items.len == 2);

        try io.close();
        assertTrue(io.closed);
    }

    // 2. Wire packet router, RoomIndex, SessionRecoveryStore, uWS topics, hooks & limiter
    {
        const wire = try formatWirePacket(alloc, .EVENT, "/chat", 7, "[\"msg\",\"hi\"]", 0);
        assertTrue(std.mem.eql(u8, wire, "2/chat,7[\"msg\",\"hi\"]"));
        let parsed = try parseWirePacket(alloc, wire);
        defer parsed.deinit(alloc);
        assertTrue(parsed.packet_type == .EVENT);
        assertTrue(std.mem.eql(u8, parsed.nsp, "/chat"));
        assertTrue(parsed.ack_id.? == 7);
        assertTrue(std.mem.eql(u8, parsed.data, "[\"msg\",\"hi\"]"));

        let ridx = RoomIndex.init(alloc);
        defer ridx.deinit();
        try ridx.add("s1", "lobby");
        try ridx.add("s2", "lobby");
        assertTrue(ridx.roomSize("lobby") == 2);
        assertTrue(ridx.delAll("s1") == 1);
        assertTrue(ridx.roomSize("lobby") == 1);

        let store = SessionRecoveryStore.init(alloc, 30000);
        defer store.deinit();
        const r_rooms: [1][]const u8 = ["lobby"];
        const empty_ex: [0][]const u8 = [];
        const off1 = try store.persistPacket("msg", "p1", r_rooms[0..], empty_ex[0..], 1000);
        * = try store.persistPacket("msg", "p2", r_rooms[0..], empty_ex[0..], 2000);
        let missed = (try store.collectMissedPackets(alloc, off1, r_rooms[0..])).?;
        defer {
            for (m of missed.items) alloc.free(m);
            missed.deinit(alloc);
        }
        assertTrue(missed.items.len == 1);
        assertTrue(std.mem.eql(u8, missed.items[0], "p2"));

        let uws = UwsAdapterPatch.init(alloc);
        defer uws.deinit();
        uws.patchAdapter();
        try uws.subscribe("/", "s1", "room1");
        assertTrue((try uws.publish("/", "room1")) == 1);

        let hooks = AnyHookRegistry.init(alloc);
        defer hooks.deinit();
        try hooks.onAny(1);
        try hooks.onAnyOutgoing(2);
        assertTrue((try hooks.notify(false, "chat")) == 1);

        let lim = TokenBucketLimiter.init(2, 1, 1000);
        assertTrue(lim.allow(1000));
        assertTrue(lim.allow(1000));
        assertTrue(!lim.allow(1000));
        assertTrue(lim.allow(2000));

        const snap = try formatSnapshotJson(alloc, .{ name: "/", socket_count: 2, room_count: 1, event_offset: 5 });
        assertTrue(std.mem.indexOf(u8, snap, "\"sockets\":2") != null);
    }

    std.debug.print("PASS testPkgSocketIo\n", .{});
}
