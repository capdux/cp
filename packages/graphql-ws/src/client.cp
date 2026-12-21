// GraphQL over WebSocket Client state machine, subscription multiplexer, retry backoff, and events.
const std = @import("std");
import {
    CloseCode,
    GqlWsError,
    GqlWsMessage,
    MessageType,
    SubscribePayload,
    stringifySubscribePayload,
    stringifyMessage,
    parseMessage,
} from "./common.cp";

pub enum ClientState {
    Idle,
    Connecting,
    WaitingForAck,
    Connected,
    Closed,
    Disposed,
}

pub enum ClientEventKind {
    Connecting,
    Opened,
    Connected,
    Ping,
    Pong,
    MessageReceived,
    Closed,
    ErrorEvent,
}

pub const SinkNextFn = *const fn (id: []const u8, payload_json: []const u8, ctx: usize) void;
pub const SinkErrorFn = *const fn (id: []const u8, payload_json: []const u8, ctx: usize) void;
pub const SinkCompleteFn = *const fn (id: []const u8, ctx: usize) void;
pub const WireSendFn = *const fn (raw_json: []const u8, ctx: usize) anyerror!void;

pub struct SubscriptionSink {
    on_next: SinkNextFn? = null,
    on_error: SinkErrorFn? = null,
    on_complete: SinkCompleteFn? = null,
    ctx: usize = 0,
}

pub struct ActiveSubscription {
    id: []u8,
    payload_json: []u8,
    sink: SubscriptionSink,
    active: bool = true,
}

pub struct ClientOptions {
    url: []const u8 = "ws://localhost:4000/graphql",
    connection_params_json: ([]const u8)? = null,
    lazy: bool = true,
    lazy_close_timeout_ms: u64 = 0,
    keep_alive_ms: u64 = 0,
    connection_ack_wait_timeout_ms: u64 = 0,
    retry_attempts: u32 = 5,
    should_retry_non_fatal: bool = true,
}

/// Default exponential backoff retry wait in milliseconds (matching graphql-ws 1s..30s curve).
pub fn defaultRetryWaitMs(retries: u32): u64 {
    let shift: u5 = if (retries > 5) 5 else @intCast(retries);
    const ms: u64 = @as(u64, 1000) << shift;
    return @min(ms, 30000);
}

pub struct Client {
    allocator: std.mem.Allocator,
    options: ClientOptions,
    state: ClientState = ClientState.Idle,
    next_op_id: u64 = 1,
    retries_done: u32 = 0,
    subscriptions: std.ArrayListUnmanaged(ActiveSubscription) = .empty,
    event_log: std.ArrayListUnmanaged(ClientEventKind) = .empty,
    wire_send: WireSendFn? = null,
    wire_ctx: usize = 0,
    last_ack_payload: ([]u8)? = null,
    last_close_code: u16 = 0,

    pub static fn init(allocator: std.mem.Allocator, opts: ClientOptions): Client {
        return Client{
            .allocator = allocator,
            .options = opts,
            .state = ClientState.Idle,
            .subscriptions = .empty,
            .event_log = .empty,
        };
    }

    pub fn deinit(*_) {
        for (sub of _.subscriptions.items) {
            unsafe { _.allocator.free(sub.id); }
            unsafe { _.allocator.free(sub.payload_json); }
        }
        _.subscriptions.deinit(_.allocator);
        _.event_log.deinit(_.allocator);
        if (ack := _.last_ack_payload) unsafe { _.allocator.free(ack); }
    }

    pub fn attachWire(*_, send_fn: WireSendFn, ctx: usize) {
        _.wire_send = send_fn;
        _.wire_ctx = ctx;
    }

    fn emitEvent(*_, ev: ClientEventKind) {
        _.event_log.append(_.allocator, ev) catch {};
    }

    fn sendWire(*_, msg: *const GqlWsMessage): !void {
        const sf = _.wire_send orelse return GqlWsError.NotConnected;
        const json = try stringifyMessage(_.allocator, msg);
        defer { unsafe { _.allocator.free(json); } }
        try sf(json, _.wire_ctx);
    }

    /// Initiate WebSocket handshake and send `connection_init`.
    pub fn connect(*_): !void {
        if (_.state == ClientState.Disposed) return GqlWsError.ClientDisposed;
        _.state = ClientState.Connecting;
        _.emitEvent(ClientEventKind.Connecting);
        _.emitEvent(ClientEventKind.Opened);
        _.state = ClientState.WaitingForAck;

        const init_msg = GqlWsMessage.init(MessageType.ConnectionInit, null, _.options.connection_params_json);
        try _.sendWire(&init_msg);
    }

    /// Send a client-initiated Ping message.
    pub fn sendPing(*_, payload_json: ([]const u8)?): !void {
        if (_.state != ClientState.Connected) return GqlWsError.NotConnected;
        const msg = GqlWsMessage.init(MessageType.Ping, null, payload_json);
        try _.sendWire(&msg);
        _.emitEvent(ClientEventKind.Ping);
    }

    /// Register and send a GraphQL `subscribe` operation. Returns the allocated operation ID.
    pub fn subscribe(*_, payload: SubscribePayload, sink: SubscriptionSink): ![]u8 {
        if (_.state == ClientState.Disposed) return GqlWsError.ClientDisposed;

        const id = try std.fmt.allocPrint(_.allocator, "{d}", .{_.next_op_id});
        errdefer { unsafe { _.allocator.free(id); } }
        _.next_op_id += 1;

        const payload_json = try stringifySubscribePayload(_.allocator, payload);
        errdefer { unsafe { _.allocator.free(payload_json); } }

        try _.subscriptions.append(_.allocator, ActiveSubscription{
            .id = try unsafe { _.allocator.dupe(u8, id) },
            .payload_json = payload_json,
            .sink = sink,
            .active = true,
        });

        if (_.state == ClientState.Connected) {
            const sub_msg = GqlWsMessage.init(MessageType.Subscribe, id, payload_json);
            try _.sendWire(&sub_msg);
        } else if (_.state == ClientState.Idle) {
            try _.connect();
        }

        return id;
    }

    /// Cancel an active subscription by sending `complete` to the server.
    pub fn unsubscribe(*_, id: []const u8): !void {
        for (i of 0.._.subscriptions.items.len) {
            if (std.mem.eql(u8, _.subscriptions.items[i].id, id) and _.subscriptions.items[i].active) {
                _.subscriptions.items[i].active = false;
                if (_.state == ClientState.Connected) {
                    const comp = GqlWsMessage.init(MessageType.Complete, id, null);
                    try _.sendWire(&comp);
                }
                return;
            }
        }
    }

    pub fn activeSubscriptionCount(): usize {
        let count: usize = 0;
        for (sub of _.subscriptions.items) {
            if (sub.active) count += 1;
        }
        return count;
    }

    /// Process a raw JSON message received from the server.
    pub fn handleIncoming(*_, raw_json: []const u8): !void {
        let msg = try parseMessage(_.allocator, raw_json);
        defer msg.deinit();
        _.emitEvent(ClientEventKind.MessageReceived);

        switch (msg.msg_type) {
            MessageType.ConnectionAck => {
                _.state = ClientState.Connected;
                _.retries_done = 0;
                if (old := _.last_ack_payload) unsafe { _.allocator.free(old); }
                _.last_ack_payload = if (p := msg.payload_json) try unsafe { _.allocator.dupe(u8, p) } else null;
                _.emitEvent(ClientEventKind.Connected);
                // Flush any queued subscriptions registered before ack
                for (sub of _.subscriptions.items) {
                    if (sub.active) {
                        const sub_msg = GqlWsMessage.init(MessageType.Subscribe, sub.id, sub.payload_json);
                        try _.sendWire(&sub_msg);
                    }
                }
            },
            MessageType.Ping => {
                _.emitEvent(ClientEventKind.Ping);
                const pong = GqlWsMessage.init(MessageType.Pong, null, msg.payload_json);
                try _.sendWire(&pong);
                _.emitEvent(ClientEventKind.Pong);
            },
            MessageType.Pong => {
                _.emitEvent(ClientEventKind.Pong);
            },
            MessageType.Next => {
                const id = msg.id orelse return;
                const payload = msg.payload_json orelse "{}";
                for (sub of _.subscriptions.items) {
                    if (sub.active and std.mem.eql(u8, sub.id, id)) {
                        if (cb := sub.sink.on_next) {
                            cb(id, payload, sub.sink.ctx);
                        }
                        break;
                    }
                }
            },
            MessageType.ErrorMsg => {
                const id = msg.id orelse return;
                const payload = msg.payload_json orelse "[]";
                for (*sub of _.subscriptions.items) {
                    if (sub.active and std.mem.eql(u8, sub.id, id)) {
                        sub.active = false;
                        if (cb := sub.sink.on_error) {
                            cb(id, payload, sub.sink.ctx);
                        }
                        break;
                    }
                }
            },
            MessageType.Complete => {
                const id = msg.id orelse return;
                for (*sub of _.subscriptions.items) {
                    if (sub.active and std.mem.eql(u8, sub.id, id)) {
                        sub.active = false;
                        if (cb := sub.sink.on_complete) {
                            cb(id, sub.sink.ctx);
                        }
                        break;
                    }
                }
            },
            MessageType.ConnectionInit, MessageType.Subscribe => {
                _.emitEvent(ClientEventKind.ErrorEvent);
            },
        }
    }

    /// Handle WebSocket close event; returns true if client should retry according to options.
    pub fn handleClose(*_, close_code: u16): bool {
        _.last_close_code = close_code;
        _.state = ClientState.Closed;
        _.emitEvent(ClientEventKind.Closed);

        if (!_.options.should_retry_non_fatal or CloseCode.isNonRetryable(close_code)) {
            return false;
        }
        if (_.retries_done >= _.options.retry_attempts) {
            return false;
        }
        _.retries_done += 1;
        return true;
    }

    /// Dispose the client and complete all remaining active subscriptions.
    pub fn dispose(*_) {
        for (*sub of _.subscriptions.items) {
            if (sub.active) {
                sub.active = false;
                if (cb := sub.sink.on_complete) {
                    cb(sub.id, sub.sink.ctx);
                }
            }
        }
        _.state = ClientState.Disposed;
    }
}

pub fn createClient(allocator: std.mem.Allocator, opts: ClientOptions): Client {
    return Client.init(allocator, opts);
}
