const std = @import("std");
import {
    yeastEncode,
    yeastDecode,
    YeastGenerator,
    Room,
    BroadcastOptions,
    Packet,
    SocketHandle,
    Adapter,
    SessionToPersist,
    SessionAwareAdapter,
    MessageType,
    ClusterAdapterOptions,
    ClusterMessage,
    ClusterResponse,
    ClusterTransport,
    ClusterAdapterWithHeartbeat,
} from "../../packages/socket.io-adapter/src/index.cp";

struct TestBus {
    published_count: usize,
    response_count: usize,
    node_b: *ClusterAdapterWithHeartbeat,
    node_a: *ClusterAdapterWithHeartbeat,
    now_ms: u64,
}

fn busPublish(msg: ClusterMessage, ctx_ptr: *anyopaque): ![]const u8 {
    let bus: *TestBus = unsafe { @ptrCast(@alignCast(ctx_ptr)) };
    bus.published_count += 1;
    if (std.mem.eql(u8, msg.uid, "srv-a")) {
        try bus.node_b.onMessage(msg, "off-1", bus.now_ms);
    } else {
        try bus.node_a.onMessage(msg, "off-1", bus.now_ms);
    }
    return "off-1";
}

fn busPublishResponse(target_uid: []const u8, resp: ClusterResponse, ctx_ptr: *anyopaque): !void {
    let bus: *TestBus = unsafe { @ptrCast(@alignCast(ctx_ptr)) };
    bus.response_count += 1;
    if (std.mem.eql(u8, target_uid, "srv-a")) {
        try bus.node_a.cluster.onResponse(resp);
    } else {
        try bus.node_b.cluster.onResponse(resp);
    }
}

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Yeast encode/decode and monotonic collision-free generator
    const enc = try yeastEncode(alloc, 1700000000000);
    defer alloc.free(enc);
    try std.testing.expectEqual(@as(u64, 1700000000000), yeastDecode(enc).?);

    let yg = YeastGenerator.init();
    const y1 = try yg.nextAtAlloc(alloc, 1000);
    defer alloc.free(y1);
    const y2 = try yg.nextAtAlloc(alloc, 1000);
    defer alloc.free(y2);
    const y3 = try yg.nextAtAlloc(alloc, 1001);
    defer alloc.free(y3);
    try std.testing.expect(!std.mem.eql(u8, y1, y2));
    try std.testing.expect(!std.mem.eql(u8, y2, y3));

    // 2. In-memory Adapter: rooms, broadcast with except, addSockets/delSockets, disconnectSockets
    let adapter = Adapter.init(alloc, "/chat");
    defer adapter.deinit();

    let s1 = SocketHandle.init("s1", "alice");
    defer s1.deinit(alloc);
    let s2 = SocketHandle.init("s2", "bob");
    defer s2.deinit(alloc);
    let s3 = SocketHandle.init("s3", "carol");
    defer s3.deinit(alloc);

    try adapter.registerSocket(&s1);
    try adapter.registerSocket(&s2);
    try adapter.registerSocket(&s3);

    const lobby: []const Room = ["lobby"];
    const vip: []const Room = ["lobby", "vip"];
    try adapter.addAll("s1", vip);
    try adapter.addAll("s2", lobby);
    try adapter.addAll("s3", lobby);
    try std.testing.expectEqual(@as(usize, 3), adapter.roomSize("lobby"));
    try std.testing.expectEqual(@as(usize, 1), adapter.roomSize("vip"));

    const except_s2: []const Room = ["s2"];
    const delivered = try adapter.broadcast(
        Packet.eventPacket("/chat", "msg", "hello"),
        BroadcastOptions.toRoomsExcept(lobby, except_s2),
    );
    try std.testing.expectEqual(@as(usize, 2), delivered);
    try std.testing.expectEqual(@as(usize, 1), s1.delivered.items.len);
    try std.testing.expectEqual(@as(usize, 0), s2.delivered.items.len);
    try std.testing.expectEqual(@as(usize, 1), s3.delivered.items.len);

    // delSockets & disconnectSockets
    const left = try adapter.delSockets(BroadcastOptions.toRooms(vip), vip);
    try std.testing.expectEqual(@as(usize, 3), left);
    try std.testing.expectEqual(@as(usize, 0), adapter.roomSize("lobby"));

    const disc = try adapter.disconnectSockets(BroadcastOptions.all(), true);
    try std.testing.expectEqual(@as(usize, 3), disc);
    try std.testing.expect(!s1.connected && s1.closed_underlying);

    // 3. SessionAwareAdapter: connection state recovery & missed packets replay
    let sa = SessionAwareAdapter.init(alloc, "/", 120000);
    defer sa.deinit();

    const s_rooms: []const []const u8 = ["room1"];
    try sa.persistSession(SessionToPersist {
        sid: "sid-99",
        pid: "pid-secret",
        rooms: s_rooms,
        data: "user=alice",
    }, 1000);

    const off0 = try sa.broadcastAt(Packet.eventPacket("/", "chat", "m0"), BroadcastOptions.toRooms(s_rooms), 1001);
    let * = try sa.broadcastAt(Packet.eventPacket("/", "chat", "m1"), BroadcastOptions.toRooms(s_rooms), 1002);
    let * = try sa.broadcastAt(Packet.eventPacket("/", "chat", "m2"), BroadcastOptions.toRooms(s_rooms), 1003);

    let restored_opt = try sa.restoreSession("pid-secret", off0, 5000);
    try std.testing.expect(restored_opt != null);
    let restored = restored_opt.?;
    defer restored.deinit(alloc);
    try std.testing.expectEqualStrings("sid-99", restored.sid);
    try std.testing.expectEqual(@as(usize, 2), restored.missed_packets.len);
    try std.testing.expectEqualStrings("m1", restored.missed_packets[0].payload);
    try std.testing.expectEqualStrings("m2", restored.missed_packets[1].payload);

    // 4. ClusterAdapterWithHeartbeat: two-node discovery, cross-node broadcast, fetchSockets, stale cleanup
    let node_a = ClusterAdapterWithHeartbeat.init(alloc, "/", "srv-a", ClusterAdapterOptions.defaults());
    defer node_a.deinit();
    let node_b = ClusterAdapterWithHeartbeat.init(alloc, "/", "srv-b", ClusterAdapterOptions.defaults());
    defer node_b.deinit();

    let bus = TestBus {
        published_count: 0,
        response_count: 0,
        node_a: &node_a,
        node_b: &node_b,
        now_ms: 1000,
    };
    const transport = ClusterTransport {
        publish_fn: busPublish,
        publish_response_fn: busPublishResponse,
        ctx: &bus,
    };
    node_a.cluster.setTransport(transport);
    node_b.cluster.setTransport(transport);

    let sock_b = SocketHandle.init("b-sock-1", "bob-remote");
    defer sock_b.deinit(alloc);
    try node_b.cluster.base.registerSocket(&sock_b);

    try node_a.start(1000);
    try std.testing.expectEqual(@as(usize, 2), node_a.serverCount());
    try std.testing.expectEqual(@as(usize, 2), node_b.serverCount());

    // Broadcast from node_a reaches sock_b on node_b
    let * = try node_a.cluster.broadcast(Packet.eventPacket("/", "ping", "cluster-hi"), BroadcastOptions.all());
    try std.testing.expectEqual(@as(usize, 1), sock_b.delivered.items.len);
    try std.testing.expectEqualStrings("cluster-hi", sock_b.delivered.items[0].payload);

    // Cross-node fetchSockets
    const req_id = try node_a.cluster.startFetchSockets(BroadcastOptions.all(), 1);
    const req = node_a.cluster.requests.get(req_id).?;
    try std.testing.expect(req.completed);
    try std.testing.expectEqual(@as(usize, 1), req.remote_sockets.items.len);
    try std.testing.expectEqualStrings("b-sock-1", req.remote_sockets.items[0].id);

    // Stale node eviction after heartbeat timeout
    const evicted = try node_a.cleanupStaleNodes(20000);
    try std.testing.expectEqual(@as(usize, 1), evicted);
    try std.testing.expectEqual(@as(usize, 1), node_a.serverCount());
}
