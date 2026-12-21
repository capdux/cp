// GraphQL over WebSocket Server protocol engine, subprotocol negotiation, and subscription lifecycle.
import { trim } from "cap:ascii";
const std = @import("std");
import {
    GRAPHQL_TRANSPORT_WS_PROTOCOL,
    DEPRECATED_GRAPHQL_WS_PROTOCOL,
    CloseCode,
    GqlWsError,
    GqlWsMessage,
    MessageType,
    stringifyMessage,
    parseMessage,
} from "./common.cp";

/// Negotiate WebSocket subprotocols (selects `graphql-transport-ws` if offered).
pub fn handleProtocols(offered_protocols: []const []const u8): ([]const u8)? {
    for (proto of offered_protocols) {
        if (std.mem.eql(u8, trim(proto), GRAPHQL_TRANSPORT_WS_PROTOCOL)) {
            return GRAPHQL_TRANSPORT_WS_PROTOCOL;
        }
    }
    return null;
}

/// Check if the client offered only the deprecated `graphql-ws` protocol.
pub fn isDeprecatedProtocolOnly(offered_protocols: []const []const u8): bool {
    let saw_deprecated = false;
    for (proto of offered_protocols) {
        const p = trim(proto);
        if (std.mem.eql(u8, p, GRAPHQL_TRANSPORT_WS_PROTOCOL)) return false;
        if (std.mem.eql(u8, p, DEPRECATED_GRAPHQL_WS_PROTOCOL)) saw_deprecated = true;
    }
    return saw_deprecated;
}

pub const ServerSendFn = *const fn (raw_json: []const u8, ctx: usize) anyerror!void;
pub const ServerCloseFn = *const fn (code: u16, reason: []const u8, ctx: usize) void;
pub const OnConnectFn = *const fn (connection_params_json: []const u8, ctx: usize) bool;
pub const OnSubscribeFn = *const fn (
    allocator: std.mem.Allocator,
    op_id: []const u8,
    payload_json: []const u8,
    server_ctx: *ServerConnection,
    ctx: usize,
) anyerror!void;
pub const OnCompleteFn = *const fn (op_id: []const u8, ctx: usize) void;

pub struct ServerOptions {
    connection_init_wait_timeout_ms: u64 = 3000,
    on_connect: OnConnectFn? = null,
    on_subscribe: OnSubscribeFn? = null,
    on_complete: OnCompleteFn? = null,
    hook_ctx: usize = 0,
    ack_payload_json: ([]const u8)? = null,
}

pub struct ServerConnection {
    allocator: std.mem.Allocator,
    options: ServerOptions,
    connection_init_received: bool = false,
    acknowledged: bool = false,
    closed: bool = false,
    close_code: u16 = 0,
    active_ops: std.ArrayListUnmanaged([]u8) = .empty,
    send_fn: ServerSendFn? = null,
    close_fn: ServerCloseFn? = null,
    transport_ctx: usize = 0,

    pub static fn init(allocator: std.mem.Allocator, opts: ServerOptions): ServerConnection {
        return ServerConnection{
            .allocator = allocator,
            .options = opts,
            .active_ops = .empty,
        };
    }

    pub fn deinit(*_) {
        for (op of _.active_ops.items) unsafe { _.allocator.free(op); }
        _.active_ops.deinit(_.allocator);
    }

    pub fn attachTransport(*_, send_fn: ServerSendFn, close_fn: ServerCloseFn?, ctx: usize) {
        _.send_fn = send_fn;
        _.close_fn = close_fn;
        _.transport_ctx = ctx;
    }

    fn sendMsg(*_, msg: *const GqlWsMessage): !void {
        if (_.closed) return;
        const sf = _.send_fn orelse return GqlWsError.NotConnected;
        const json = try stringifyMessage(_.allocator, msg);
        defer { unsafe { _.allocator.free(json); } }
        try sf(json, _.transport_ctx);
    }

    pub fn closeWith(*_, code: u16, reason: []const u8) {
        if (_.closed) return;
        _.closed = true;
        _.close_code = code;
        if (cf := _.close_fn) {
            cf(code, reason, _.transport_ctx);
        }
    }

    pub fn hasOperation(id: []const u8): bool {
        for (op of _.active_ops.items) {
            if (std.mem.eql(u8, op, id)) return true;
        }
        return false;
    }

    fn removeOperation(*_, id: []const u8) {
        let i: usize = 0;
        while (i < _.active_ops.items.len) {
            if (std.mem.eql(u8, _.active_ops.items[i], id)) {
                const removed = _.active_ops.orderedRemove(i);
                unsafe { _.allocator.free(removed); }
                return;
            }
            i += 1;
        }
    }

    pub fn activeOperationCount(): usize {
        return _.active_ops.items.len;
    }

    /// Emit a `next` execution result to the client for operation `id`.
    pub fn emitNext(*_, id: []const u8, result_json: []const u8): !void {
        if (!_.hasOperation(id)) return;
        const msg = GqlWsMessage.init(MessageType.Next, id, result_json);
        try _.sendMsg(&msg);
    }

    /// Emit an `error` message to the client and remove the operation.
    pub fn emitError(*_, id: []const u8, errors_json: []const u8): !void {
        if (!_.hasOperation(id)) return;
        const msg = GqlWsMessage.init(MessageType.ErrorMsg, id, errors_json);
        try _.sendMsg(&msg);
        _.removeOperation(id);
    }

    /// Emit a `complete` message to the client and remove the operation.
    pub fn emitComplete(*_, id: []const u8): !void {
        if (!_.hasOperation(id)) return;
        const msg = GqlWsMessage.init(MessageType.Complete, id, null);
        try _.sendMsg(&msg);
        _.removeOperation(id);
    }

    /// Handle an incoming JSON frame from the client according to graphql-transport-ws RFC.
    pub fn handleMessage(*_, raw_json: []const u8): !void {
        if (_.closed) return;
        let msg = parseMessage(_.allocator, raw_json) catch {
            _.closeWith(CloseCode.BadRequest, "Invalid message received");
            return;
        };
        defer msg.deinit();

        switch (msg.msg_type) {
            MessageType.ConnectionInit => {
                if (_.connection_init_received) {
                    _.closeWith(CloseCode.TooManyInitialisationRequests, CloseCode.reason(CloseCode.TooManyInitialisationRequests));
                    return;
                }
                _.connection_init_received = true;
                if (cb := _.options.on_connect) {
                    if (!cb(msg.payload_json orelse "", _.options.hook_ctx)) {
                        _.closeWith(CloseCode.Forbidden, CloseCode.reason(CloseCode.Forbidden));
                        return;
                    }
                }
                _.acknowledged = true;
                const ack = GqlWsMessage.init(MessageType.ConnectionAck, null, _.options.ack_payload_json);
                try _.sendMsg(&ack);
            },
            MessageType.Ping => {
                const pong = GqlWsMessage.init(MessageType.Pong, null, msg.payload_json);
                try _.sendMsg(&pong);
            },
            MessageType.Pong => {
                // Client pong acknowledged
            },
            MessageType.Subscribe => {
                if (!_.acknowledged) {
                    _.closeWith(CloseCode.Unauthorized, CloseCode.reason(CloseCode.Unauthorized));
                    return;
                }
                const id = msg.id orelse {
                    _.closeWith(CloseCode.BadRequest, "Missing operation id");
                    return;
                };
                if (_.hasOperation(id)) {
                    _.closeWith(CloseCode.SubscriberAlreadyExists, CloseCode.reason(CloseCode.SubscriberAlreadyExists));
                    return;
                }
                try _.active_ops.append(_.allocator, try unsafe { _.allocator.dupe(u8, id) });
                if (on_sub := _.options.on_subscribe) {
                    const payload = msg.payload_json orelse "{}";
                    try on_sub(_.allocator, id, payload, _, _.options.hook_ctx);
                }
            },
            MessageType.Complete => {
                if (id := msg.id) {
                    if (_.hasOperation(id)) {
                        _.removeOperation(id);
                        if (on_comp := _.options.on_complete) {
                            on_comp(id, _.options.hook_ctx);
                        }
                    }
                }
            },
            MessageType.ConnectionAck, MessageType.Next, MessageType.ErrorMsg => {
                _.closeWith(CloseCode.BadRequest, "Unexpected client message type");
            },
        }
    }
}

pub struct Server {
    allocator: std.mem.Allocator,
    options: ServerOptions,

    pub static fn init(allocator: std.mem.Allocator, opts: ServerOptions): Server {
        return Server{
            .allocator = allocator,
            .options = opts,
        };
    }

    /// Create a new ServerConnection for an accepted WebSocket.
    pub fn openConnection(): ServerConnection {
        return ServerConnection.init(_.allocator, _.options);
    }
}

pub fn makeServer(allocator: std.mem.Allocator, opts: ServerOptions): Server {
    return Server.init(allocator, opts);
}
