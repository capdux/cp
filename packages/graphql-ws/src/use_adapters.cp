// Runtime-specific WebSocket server adapters (ws, bun, deno, uWebSockets, crossws, fastify),
// Sec-WebSocket-Protocol CSV parser, keep-alive/init-timeout watchdogs, and GraphQL error formatting.
import { trim } from "cap:ascii";
const std = @import("std");
import {
    GRAPHQL_TRANSPORT_WS_PROTOCOL,
    DEPRECATED_GRAPHQL_WS_PROTOCOL,
    CloseCode,
    GqlWsMessage,
    MessageType,
    stringifyMessage,
} from "./common.cp";
import { Server, ServerConnection, handleProtocols } from "./server.cp";
import { RuntimeAdapterKind, AdapterHandshake, negotiateAdapterHandshake } from "./adapters.cp";

/// Parse a comma-separated `Sec-WebSocket-Protocol` HTTP header and select `graphql-transport-ws` if present.
pub fn selectSubprotocolFromHeader(header_value: []const u8): ([]const u8)? {
    let it = std.mem.splitScalar(u8, header_value, ',');
    while (part := it.next()) {
        const p = trim(part);
        if (std.mem.eql(u8, p, GRAPHQL_TRANSPORT_WS_PROTOCOL)) {
            return GRAPHQL_TRANSPORT_WS_PROTOCOL;
        }
    }
    return null;
}

/// Check if a `Sec-WebSocket-Protocol` header contains the deprecated `graphql-ws` protocol without the new one.
pub fn headerIsDeprecatedProtocolOnly(header_value: []const u8): bool {
    let saw_old = false;
    let it = std.mem.splitScalar(u8, header_value, ',');
    while (part := it.next()) {
        const p = trim(part);
        if (std.mem.eql(u8, p, GRAPHQL_TRANSPORT_WS_PROTOCOL)) return false;
        if (std.mem.eql(u8, p, DEPRECATED_GRAPHQL_WS_PROTOCOL)) saw_old = true;
    }
    return saw_old;
}

/// Format a GraphQL error payload array (`[{"message":"..."}]`) for `MessageType.ErrorMsg`.
pub fn formatGraphQLErrorArray(allocator: std.mem.Allocator, message: []const u8): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    try out.appendSlice(allocator, "[{\"message\":\"");
    for (ch of message) {
        switch (ch) {
            '"' => try out.appendSlice(allocator, "\\\""),
            '\\' => try out.appendSlice(allocator, "\\\\"),
            '\n' => try out.appendSlice(allocator, "\\n"),
            '\r' => try out.appendSlice(allocator, "\\r"),
            else => try out.append(allocator, ch),
        }
    }
    try out.appendSlice(allocator, "\"}]");
    return out.toOwnedSlice(allocator);
}

/// Check whether a raw JSON payload looks like a non-empty GraphQL errors array (`[{"message":...}]`).
pub fn areGraphQLErrors(payload_json: []const u8): bool {
    const t = trim(payload_json);
    if (t.len < 2 or t[0] != '[' or t[t.len - 1] != ']') return false;
    return std.mem.indexOf(u8, t, "\"message\"") != null;
}

/// Tracks connection initialisation timeout (4408) and periodic server keep-alive pings.
pub struct ConnectionTimers {
    init_timeout_ms: u64 = 3000,
    keep_alive_ms: u64 = 12000,
    opened_at_ms: u64 = 0,
    last_ping_sent_ms: u64 = 0,
    ping_outstanding: bool = false,

    pub static fn init(init_timeout_ms: u64, keep_alive_ms: u64, now_ms: u64): ConnectionTimers {
        return ConnectionTimers{
            .init_timeout_ms = init_timeout_ms,
            .keep_alive_ms = keep_alive_ms,
            .opened_at_ms = now_ms,
            .last_ping_sent_ms = now_ms,
            .ping_outstanding = false,
        };
    }

    /// Returns true if the client failed to send `connection_init` within `init_timeout_ms`.
    pub fn isInitTimedOut(conn: *const ServerConnection, now_ms: u64): bool {
        if (conn.connection_init_received or _.init_timeout_ms == 0) return false;
        return now_ms >= _.opened_at_ms and (now_ms - _.opened_at_ms) >= _.init_timeout_ms;
    }

    /// Returns true if a keep-alive `ping` should be sent at `now_ms`.
    pub fn shouldSendKeepAlive(conn: *const ServerConnection, now_ms: u64): bool {
        if (!conn.acknowledged or conn.closed or _.keep_alive_ms == 0) return false;
        if (_.ping_outstanding) return false;
        return now_ms >= _.last_ping_sent_ms and (now_ms - _.last_ping_sent_ms) >= _.keep_alive_ms;
    }

    pub fn markPingSent(*_, now_ms: u64) {
        _.last_ping_sent_ms = now_ms;
        _.ping_outstanding = true;
    }

    pub fn markPongReceived(*_, now_ms: u64) {
        _.last_ping_sent_ms = now_ms;
        _.ping_outstanding = false;
    }
}

/// Configuration shared across runtime server adapters (`use/ws`, `use/bun`, `use/deno`, `use/uWebSockets`, `use/crossws`).
pub struct AdapterServerConfig {
    runtime: RuntimeAdapterKind = RuntimeAdapterKind.Ws,
    keep_alive_ms: u64 = 12000,
    init_timeout_ms: u64 = 3000,
    max_payload_bytes: usize = 1024 * 1024,
}

/// Managed WebSocket session wrapping a ServerConnection + timers + runtime adapter metadata.
pub struct ManagedWsSession {
    allocator: std.mem.Allocator,
    config: AdapterServerConfig,
    handshake: AdapterHandshake,
    conn: ServerConnection,
    timers: ConnectionTimers,
    bytes_received: u64 = 0,
    frames_received: u64 = 0,

    pub static fn open(
        allocator: std.mem.Allocator,
        server: *const Server,
        config: AdapterServerConfig,
        offered_protocols: []const []const u8,
        now_ms: u64,
    ): ManagedWsSession {
        const hs = negotiateAdapterHandshake(config.runtime, offered_protocols);
        let conn = server.openConnection();
        if (!hs.accepted) {
            conn.closeWith(CloseCode.SubprotocolNotAcceptable, CloseCode.reason(CloseCode.SubprotocolNotAcceptable));
        }
        return ManagedWsSession{
            .allocator = allocator,
            .config = config,
            .handshake = hs,
            .conn = conn,
            .timers = ConnectionTimers.init(config.init_timeout_ms, config.keep_alive_ms, now_ms),
            .bytes_received = 0,
            .frames_received = 0,
        };
    }

    pub fn deinit(*_) {
        _.conn.deinit();
    }

    pub fn onFrame(*_, raw_json: []const u8): !void {
        if (_.conn.closed) return;
        if (raw_json.len > _.config.max_payload_bytes) {
            _.conn.closeWith(CloseCode.BadRequest, "Payload too large");
            return;
        }
        _.bytes_received += raw_json.len;
        _.frames_received += 1;
        try _.conn.handleMessage(raw_json);
    }

    /// Periodic tick handler: enforces connection_init timeout and emits keep-alive ping frame JSON if due.
    pub fn tick(*_, now_ms: u64): !([]u8)? {
        if (_.conn.closed) return null;
        if (_.timers.isInitTimedOut(&_.conn, now_ms)) {
            _.conn.closeWith(
                CloseCode.ConnectionInitialisationTimeout,
                CloseCode.reason(CloseCode.ConnectionInitialisationTimeout),
            );
            return null;
        }
        if (_.timers.shouldSendKeepAlive(&_.conn, now_ms)) {
            _.timers.markPingSent(now_ms);
            const ping = GqlWsMessage.init(MessageType.Ping, null, null);
            return try stringifyMessage(_.allocator, &ping);
        }
        return null;
    }

    pub fn isAccepted(): bool {
        return _.handshake.accepted;
    }
}

/// Convenience constructors mirroring graphql-ws/use/* modules.
pub fn useWsConfig(keep_alive_ms: u64): AdapterServerConfig {
    return AdapterServerConfig{ .runtime = RuntimeAdapterKind.Ws, .keep_alive_ms = keep_alive_ms };
}

pub fn useBunConfig(keep_alive_ms: u64): AdapterServerConfig {
    return AdapterServerConfig{ .runtime = RuntimeAdapterKind.Bun, .keep_alive_ms = keep_alive_ms };
}

pub fn useDenoConfig(keep_alive_ms: u64): AdapterServerConfig {
    return AdapterServerConfig{ .runtime = RuntimeAdapterKind.Deno, .keep_alive_ms = keep_alive_ms };
}

pub fn useUWebSocketsConfig(keep_alive_ms: u64): AdapterServerConfig {
    return AdapterServerConfig{ .runtime = RuntimeAdapterKind.UWebSockets, .keep_alive_ms = keep_alive_ms };
}

pub fn useCrossWsConfig(keep_alive_ms: u64): AdapterServerConfig {
    return AdapterServerConfig{ .runtime = RuntimeAdapterKind.CrossWs, .keep_alive_ms = keep_alive_ms };
}

pub fn useFastifyConfig(keep_alive_ms: u64): AdapterServerConfig {
    return AdapterServerConfig{ .runtime = RuntimeAdapterKind.FastifyWebsocket, .keep_alive_ms = keep_alive_ms };
}

pub fn supportedSubprotocol(): []const u8 {
    return handleProtocols(&[GRAPHQL_TRANSPORT_WS_PROTOCOL]) orelse GRAPHQL_TRANSPORT_WS_PROTOCOL;
}

/// Snapshot of runtime WebSocket session metrics.
pub struct SessionStats {
    accepted: bool = false,
    acknowledged: bool = false,
    closed: bool = false,
    close_code: u16 = 0,
    active_operations: usize = 0,
    bytes_received: u64 = 0,
    frames_received: u64 = 0,
}

/// Extract a SessionStats snapshot from a ManagedWsSession.
pub fn sessionStats(sess: *const ManagedWsSession): SessionStats {
    return SessionStats{
        .accepted = sess.handshake.accepted,
        .acknowledged = sess.conn.acknowledged,
        .closed = sess.conn.closed,
        .close_code = sess.conn.close_code,
        .active_operations = sess.conn.activeOperationCount(),
        .bytes_received = sess.bytes_received,
        .frames_received = sess.frames_received,
    };
}

/// Validate whether a WebSocket close code is a legal RFC 6455 or graphql-ws close code.
pub fn isValidCloseCode(code: u16): bool {
    if (code == 1000 or code == 1001 or code == 1002 or code == 1003) return true;
    if (code >= 1007 and code <= 1011) return true;
    if (code >= 3000 and code <= 4999) return true;
    return false;
}

/// Build the `Sec-WebSocket-Protocol` response header value for an accepted upgrade.
pub fn formatUpgradeProtocolHeader(allocator: std.mem.Allocator, offered_header: []const u8): !([]u8)? {
    if (proto := selectSubprotocolFromHeader(offered_header)) {
        return try std.fmt.allocPrint(allocator, "Sec-WebSocket-Protocol: {s}\r\n", .{proto});
    }
    return null;
}

/// Describe the runtime adapter name as a human-readable string.
pub fn adapterName(kind: RuntimeAdapterKind): []const u8 {
    return switch (kind) {
        RuntimeAdapterKind.Ws => "ws",
        RuntimeAdapterKind.Bun => "bun",
        RuntimeAdapterKind.Deno => "deno",
        RuntimeAdapterKind.UWebSockets => "uWebSockets.js",
        RuntimeAdapterKind.CrossWs => "crossws",
        RuntimeAdapterKind.FastifyWebsocket => "@fastify/websocket",
    };
}
