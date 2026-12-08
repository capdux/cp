import {
    GRAPHQL_TRANSPORT_WS_PROTOCOL,
    DEPRECATED_GRAPHQL_WS_PROTOCOL,
    CloseCode,
    MessageType,
    GqlWsMessage,
    SubscribePayload,
    SubscriptionSink,
    ClientOptions,
    ClientState,
    ServerOptions,
    ServerConnection,
    LoopbackBridge,
    ManagedWsSession,
    RuntimeAdapterKind,
    createClient,
    makeServer,
    parseMessage,
    stringifyMessage,
    handleProtocols,
    isDeprecatedProtocolOnly,
    selectSubprotocolFromHeader,
    formatGraphQLErrorArray,
    areGraphQLErrors,
    defaultRetryWaitMs,
    useBunConfig,
} from "../../packages/graphql-ws/src/index.cp";
const std = @import("std");

let g_next_count: usize = 0;
let g_completed_count: usize = 0;
let g_last_payload_len: usize = 0;

fn onNext(id: []const u8, payload_json: []const u8, ctx: usize) {
    * = id;
    * = ctx;
    g_next_count += 1;
    g_last_payload_len = payload_json.len;
}

fn onComplete(id: []const u8, ctx: usize) {
    * = id;
    * = ctx;
    g_completed_count += 1;
}

fn onServerConnect(params_json: []const u8, ctx: usize): bool {
    * = ctx;
    return std.mem.indexOf(u8, params_json, "valid-token") != null;
}

fn onServerSubscribe(
    alloc: std.mem.Allocator,
    op_id: []const u8,
    payload_json: []const u8,
    conn: *ServerConnection,
    ctx: usize,
): anyerror!void {
    * = alloc;
    * = ctx;
    if (std.mem.indexOf(u8, payload_json, "greetings") != null) {
        try conn.emitNext(op_id, "{\"data\":{\"greetings\":\"hi\"}}");
        try conn.emitNext(op_id, "{\"data\":{\"greetings\":\"bonjour\"}}");
        try conn.emitComplete(op_id);
    }
}

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Subprotocol negotiation & message codec
    const offered: [2][]const u8 = [DEPRECATED_GRAPHQL_WS_PROTOCOL, GRAPHQL_TRANSPORT_WS_PROTOCOL];
    try std.testing.expectEqualStrings(GRAPHQL_TRANSPORT_WS_PROTOCOL, handleProtocols(&offered).?);
    const old_only: [1][]const u8 = [DEPRECATED_GRAPHQL_WS_PROTOCOL];
    try std.testing.expect(handleProtocols(&old_only) == null);
    try std.testing.expect(isDeprecatedProtocolOnly(&old_only));
    try std.testing.expectEqualStrings(
        GRAPHQL_TRANSPORT_WS_PROTOCOL,
        selectSubprotocolFromHeader("graphql-ws, graphql-transport-ws").?,
    );

    const m = GqlWsMessage.init(MessageType.Next, "op-1", "{\"data\":{\"ok\":true}}");
    const wire = try stringifyMessage(alloc, &m);
    defer alloc.free(wire);
    let parsed = try parseMessage(alloc, wire);
    defer parsed.deinit();
    try std.testing.expectEqual(MessageType.Next, parsed.msg_type);
    try std.testing.expectEqualStrings("op-1", parsed.id.?);
    try std.testing.expectEqualStrings("{\"data\":{\"ok\":true}}", parsed.payload_json.?);

    const err_json = try formatGraphQLErrorArray(alloc, "Syntax error");
    defer alloc.free(err_json);
    try std.testing.expect(areGraphQLErrors(err_json));
    try std.testing.expectEqual(@as(u64, 1000), defaultRetryWaitMs(0));
    try std.testing.expectEqual(@as(u64, 4000), defaultRetryWaitMs(2));

    // 2. Full client <-> server LoopbackBridge end-to-end subscription flow
    let server = makeServer(alloc, ServerOptions{
        .on_connect = &onServerConnect,
        .on_subscribe = &onServerSubscribe,
        .ack_payload_json = "{\"server\":\"cp-graphql-ws\"}",
    });
    let server_conn = server.openConnection();
    defer server_conn.deinit();

    let client = createClient(alloc, ClientOptions{
        .connection_params_json = "{\"token\":\"valid-token\"}",
    });
    defer client.deinit();

    let bridge = LoopbackBridge.init(alloc, &client, &server_conn);
    defer bridge.deinit();
    bridge.bind();

    try client.connect();
    try std.testing.expectEqual(ClientState.Connected, client.state);
    try std.testing.expectEqualStrings("{\"server\":\"cp-graphql-ws\"}", client.last_ack_payload.?);

    // Ping/Pong
    try client.sendPing("{\"ts\":123}");

    // Subscribe and receive 2 Next frames + Complete
    const op_id = try client.subscribe(
        SubscribePayload{ .query = "subscription { greetings }" },
        SubscriptionSink{
            .on_next = &onNext,
            .on_complete = &onComplete,
            .ctx = 0,
        },
    );
    defer alloc.free(op_id);
    try std.testing.expectEqual(@as(usize, 2), g_next_count);
    try std.testing.expectEqual(@as(usize, 1), g_completed_count);
    try std.testing.expect(g_last_payload_len > 10);
    try std.testing.expectEqual(@as(usize, 0), client.activeSubscriptionCount());
    try std.testing.expectEqual(@as(usize, 0), server_conn.activeOperationCount());

    // 3. ManagedWsSession timeout & keep-alive check (Bun adapter)
    let sess = ManagedWsSession.open(alloc, &server, useBunConfig(5000), &offered, 1000);
    defer sess.deinit();
    try std.testing.expect(sess.isAccepted());
    const ping_opt = try sess.tick(5000); // > 3000ms without connection_init -> 4408 timeout
    try std.testing.expect(ping_opt == null);
    try std.testing.expect(sess.conn.closed);
    try std.testing.expectEqual(CloseCode.ConnectionInitialisationTimeout, sess.conn.close_code);
}
