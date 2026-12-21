// GraphQL over WebSocket Protocol (graphql-transport-ws) constants, close codes,
// message types, strict message validation, and JSON serialization/parsing.
import { trim } from "cap:ascii";
const std = @import("std");

pub const GRAPHQL_TRANSPORT_WS_PROTOCOL = "graphql-transport-ws";
pub const DEPRECATED_GRAPHQL_WS_PROTOCOL = "graphql-ws";

pub const GqlWsError = error{
    InvalidJson,
    InvalidMessage,
    MissingType,
    UnknownMessageType,
    MissingId,
    MissingPayload,
    InvalidSubscribePayload,
    ClientDisposed,
    NotConnected,
    Unauthorized,
    SubscriberAlreadyExists,
    TooManyInitialisationRequests,
    SubprotocolNotAcceptable,
};

pub const CloseCode = struct {
    pub const NormalClosure: u16 = 1000;
    pub const InternalServerError: u16 = 4500;
    pub const InternalClientError: u16 = 4005;
    pub const BadRequest: u16 = 4400;
    pub const BadResponse: u16 = 4004;
    pub const Unauthorized: u16 = 4401;
    pub const Forbidden: u16 = 4403;
    pub const SubprotocolNotAcceptable: u16 = 4406;
    pub const ConnectionInitialisationTimeout: u16 = 4408;
    pub const ConnectionAcknowledgementTimeout: u16 = 4504;
    pub const SubscriberAlreadyExists: u16 = 4409;
    pub const TooManyInitialisationRequests: u16 = 4429;

    pub static fn reason(code: u16): []const u8 {
        return switch (code) {
            1000 => "Normal Closure",
            4004 => "Bad Response",
            4005 => "Internal Client Error",
            4400 => "Bad Request",
            4401 => "Unauthorized",
            4403 => "Forbidden",
            4406 => "Subprotocol not acceptable",
            4408 => "Connection initialisation timeout",
            4409 => "Subscriber already exists",
            4429 => "Too many initialisation requests",
            4500 => "Internal Server Error",
            4504 => "Connection acknowledgement timeout",
            else => "Unknown Close Code",
        };
    }

    pub static fn isNonRetryable(code: u16): bool {
        return code == 1000 or
            code == 4400 or
            code == 4401 or
            code == 4403 or
            code == 4406 or
            code == 4409 or
            code == 4429;
    }
};

pub enum MessageType {
    ConnectionInit,
    ConnectionAck,
    Ping,
    Pong,
    Subscribe,
    Next,
    ErrorMsg,
    Complete,

    pub fn asStr(): []const u8 {
        return switch (_) {
            MessageType.ConnectionInit => "connection_init",
            MessageType.ConnectionAck => "connection_ack",
            MessageType.Ping => "ping",
            MessageType.Pong => "pong",
            MessageType.Subscribe => "subscribe",
            MessageType.Next => "next",
            MessageType.ErrorMsg => "error",
            MessageType.Complete => "complete",
        };
    }

    pub static fn fromStr(s: []const u8): MessageType? {
        if (std.mem.eql(u8, s, "connection_init")) return MessageType.ConnectionInit;
        if (std.mem.eql(u8, s, "connection_ack")) return MessageType.ConnectionAck;
        if (std.mem.eql(u8, s, "ping")) return MessageType.Ping;
        if (std.mem.eql(u8, s, "pong")) return MessageType.Pong;
        if (std.mem.eql(u8, s, "subscribe")) return MessageType.Subscribe;
        if (std.mem.eql(u8, s, "next")) return MessageType.Next;
        if (std.mem.eql(u8, s, "error")) return MessageType.ErrorMsg;
        if (std.mem.eql(u8, s, "complete")) return MessageType.Complete;
        return null;
    }
}

pub struct SubscribePayload {
    query: []const u8,
    operation_name: ([]const u8)? = null,
    variables_json: ([]const u8)? = null,
    extensions_json: ([]const u8)? = null,
}

/// Protocol wire message for graphql-transport-ws (named GqlWsMessage to avoid reserved names).
pub struct GqlWsMessage {
    msg_type: MessageType,
    id: ([]const u8)? = null,
    payload_json: ([]const u8)? = null,
    owned_allocator: std.mem.Allocator? = null,

    pub static fn init(msg_type: MessageType, id: ([]const u8)?, payload_json: ([]const u8)?): GqlWsMessage {
        return GqlWsMessage{
            .msg_type = msg_type,
            .id = id,
            .payload_json = payload_json,
            .owned_allocator = null,
        };
    }

    pub static fn initOwned(
        allocator: std.mem.Allocator,
        msg_type: MessageType,
        id: ([]const u8)?,
        payload_json: ([]const u8)?,
    ): !GqlWsMessage {
        const dup_id: ([]const u8)? = if (i := id) try unsafe { allocator.dupe(u8, i) } else null;
        errdefer if (di := dup_id) unsafe { allocator.free(di); }
        const dup_payload: ([]const u8)? = if (p := payload_json) try unsafe { allocator.dupe(u8, p) } else null;
        return GqlWsMessage{
            .msg_type = msg_type,
            .id = dup_id,
            .payload_json = dup_payload,
            .owned_allocator = allocator,
        };
    }

    pub fn deinit(*_) {
        if (alloc := _.owned_allocator) {
            if (i := _.id) unsafe { alloc.free(i); }
            if (p := _.payload_json) unsafe { alloc.free(p); }
            _.owned_allocator = null;
        }
    }
}

/// Validate a GqlWsMessage according to the GraphQL over WebSocket RFC rules.
pub fn validateMessage(msg: *const GqlWsMessage): !void {
    switch (msg.msg_type) {
        MessageType.ConnectionInit, MessageType.ConnectionAck, MessageType.Ping, MessageType.Pong => {
            if (msg.id != null) return GqlWsError.InvalidMessage;
        },
        MessageType.Subscribe => {
            const id = msg.id orelse return GqlWsError.MissingId;
            if (id.len == 0) return GqlWsError.MissingId;
            const payload = msg.payload_json orelse return GqlWsError.MissingPayload;
            if (std.mem.indexOf(u8, payload, "\"query\"") == null) {
                return GqlWsError.InvalidSubscribePayload;
            }
        },
        MessageType.Next, MessageType.ErrorMsg => {
            const id = msg.id orelse return GqlWsError.MissingId;
            if (id.len == 0) return GqlWsError.MissingId;
            if (msg.payload_json == null) return GqlWsError.MissingPayload;
        },
        MessageType.Complete => {
            const id = msg.id orelse return GqlWsError.MissingId;
            if (id.len == 0) return GqlWsError.MissingId;
        },
    }
}

fn appendJsonEscapedString(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), s: []const u8): !void {
    try out.append(allocator, '"');
    for (ch of s) {
        switch (ch) {
            '"' => try out.appendSlice(allocator, "\\\""),
            '\\' => try out.appendSlice(allocator, "\\\\"),
            '\n' => try out.appendSlice(allocator, "\\n"),
            '\r' => try out.appendSlice(allocator, "\\r"),
            '\t' => try out.appendSlice(allocator, "\\t"),
            else => try out.append(allocator, ch),
        }
    }
    try out.append(allocator, '"');
}

/// Serialize a SubscribePayload into a JSON object string.
pub fn stringifySubscribePayload(allocator: std.mem.Allocator, payload: SubscribePayload): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    try out.appendSlice(allocator, "{\"query\":");
    try appendJsonEscapedString(allocator, &out, payload.query);
    if (op := payload.operation_name) {
        try out.appendSlice(allocator, ",\"operationName\":");
        try appendJsonEscapedString(allocator, &out, op);
    }
    if (vars := payload.variables_json) {
        try out.appendSlice(allocator, ",\"variables\":");
        try out.appendSlice(allocator, vars);
    }
    if (ext := payload.extensions_json) {
        try out.appendSlice(allocator, ",\"extensions\":");
        try out.appendSlice(allocator, ext);
    }
    try out.append(allocator, '}');
    return out.toOwnedSlice(allocator);
}

/// Serialize a GqlWsMessage into wire JSON after validation.
pub fn stringifyMessage(allocator: std.mem.Allocator, msg: *const GqlWsMessage): ![]u8 {
    try validateMessage(msg);
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    try out.appendSlice(allocator, "{\"type\":\"");
    try out.appendSlice(allocator, msg.msg_type.asStr());
    try out.append(allocator, '"');
    if (id := msg.id) {
        try out.appendSlice(allocator, ",\"id\":");
        try appendJsonEscapedString(allocator, &out, id);
    }
    if (payload := msg.payload_json) {
        try out.appendSlice(allocator, ",\"payload\":");
        try out.appendSlice(allocator, payload);
    }
    try out.append(allocator, '}');
    return out.toOwnedSlice(allocator);
}

/// Scan a balanced JSON value (object, array, string, or primitive) starting at `start`.
fn scanJsonValueEnd(s: []const u8, start: usize): usize? {
    let i = start;
    while (i < s.len and (s[i] == ' ' or s[i] == '\t' or s[i] == '\r' or s[i] == '\n')) i += 1;
    if (i >= s.len) return null;

    if (s[i] == '"') {
        i += 1;
        while (i < s.len) {
            if (s[i] == '\\') {
                i += 2;
                continue;
            }
            if (s[i] == '"') return i + 1;
            i += 1;
        }
        return null;
    }

    if (s[i] == '{' or s[i] == '[') {
        let depth: usize = 0;
        let in_str = false;
        while (i < s.len) {
            const ch = s[i];
            if (in_str) {
                if (ch == '\\') {
                    i += 2;
                    continue;
                }
                if (ch == '"') in_str = false;
            } else {
                if (ch == '"') {
                    in_str = true;
                } else if (ch == '{' or ch == '[') {
                    depth += 1;
                } else if (ch == '}' or ch == ']') {
                    depth -= 1;
                    if (depth == 0) return i + 1;
                }
            }
            i += 1;
        }
        return null;
    }

    while (i < s.len and s[i] != ',' and s[i] != '}' and s[i] != ']' and s[i] != ' ' and s[i] != '\n' and s[i] != '\r') {
        i += 1;
    }
    return i;
}

/// Extract a top-level raw JSON field slice by key name from a JSON object string.
fn extractTopLevelField(json: []const u8, key: []const u8): ([]const u8)? {
    const t = trim(json);
    if (t.len < 2 or t[0] != '{' or t[t.len - 1] != '}') return null;
    let i: usize = 1;
    while (i < t.len - 1) {
        while (i < t.len - 1 and (t[i] == ' ' or t[i] == '\t' or t[i] == '\r' or t[i] == '\n' or t[i] == ',')) {
            i += 1;
        }
        if (i >= t.len - 1 or t[i] != '"') break;
        const k_end = scanJsonValueEnd(t, i) orelse return null;
        const k_name = t[i + 1 .. k_end - 1];
        i = k_end;
        while (i < t.len - 1 and (t[i] == ' ' or t[i] == '\t' or t[i] == '\r' or t[i] == '\n')) i += 1;
        if (i >= t.len - 1 or t[i] != ':') return null;
        i += 1;
        while (i < t.len - 1 and (t[i] == ' ' or t[i] == '\t' or t[i] == '\r' or t[i] == '\n')) i += 1;
        const v_start = i;
        const v_end = scanJsonValueEnd(t, v_start) orelse return null;
        if (std.mem.eql(u8, k_name, key)) {
            return trim(t[v_start..v_end]);
        }
        i = v_end;
    }
    return null;
}

fn unquoteSimple(raw: []const u8): ([]const u8)? {
    if (raw.len < 2 or raw[0] != '"' or raw[raw.len - 1] != '"') return null;
    return raw[1 .. raw.len - 1];
}

/// Parse and strictly validate a JSON wire message into an owned GqlWsMessage.
pub fn parseMessage(allocator: std.mem.Allocator, raw_json: []const u8): !GqlWsMessage {
    const raw_type = extractTopLevelField(raw_json, "type") orelse return GqlWsError.MissingType;
    const type_str = unquoteSimple(raw_type) orelse return GqlWsError.InvalidMessage;
    const msg_type = MessageType.fromStr(type_str) orelse return GqlWsError.UnknownMessageType;

    let id_slice: ([]const u8)? = null;
    if (raw_id := extractTopLevelField(raw_json, "id")) {
        id_slice = unquoteSimple(raw_id) orelse return GqlWsError.InvalidMessage;
    }

    const payload_slice = extractTopLevelField(raw_json, "payload");

    let msg = try GqlWsMessage.initOwned(allocator, msg_type, id_slice, payload_slice);
    errdefer msg.deinit();
    try validateMessage(&msg);
    return msg;
}
