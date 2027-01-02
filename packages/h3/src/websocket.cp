import { eqIgnoreCase, trim } from "cap:ascii";
import { sha1 } from "cap:crypto";
import { Base64Encoder } from "cap:encoding";
import { H3Event, setResponseHeader, setResponseStatus } from "./event.cp";
import { H3Err, appendJsonQuoted } from "./error.cp";
import { sendJson } from "./response.cp";
import { formatJsonRpcResult, formatJsonRpcError } from "./app.cp";
const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

pub const WS_GUID: []const u8 = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";

pub fn isWebSocketUpgrade(event: *const H3Event): bool {
    const upg = event.req.headers.get("upgrade") orelse return false;
    if (!eqIgnoreCase(trim(upg), "websocket")) return false;
    const conn = event.req.headers.get("connection") orelse return false;
    let found_upgrade = false;
    let it = std.mem.splitScalar(u8, conn, ',');
    while (part := it.next()) {
        if (eqIgnoreCase(trim(part), "upgrade")) {
            found_upgrade = true;
            break;
        }
    }
    if (!found_upgrade) return false;
    return event.req.headers.get("sec-websocket-key") != null;
}

/// Compute RFC 6455 `Sec-WebSocket-Accept` response header value for a client `Sec-WebSocket-Key`.
pub fn computeWebSocketAccept(allocator: std.mem.Allocator, client_key: []const u8): ![]u8 {
    const trimmed = trim(client_key);
    let combined = OwnedBytes.init(allocator);
    try combined.appendSlice(trimmed);
    try combined.appendSlice(WS_GUID);
    let digest: [20]u8 = undefined;
    std.crypto.hash.Sha1.hash(combined.items, &digest, .{});
    let b64_buf: [64]u8 = undefined;
    const enc = std.base64.standard.Encoder.encode(&b64_buf, &digest);
    let out = try OwnedBytes.fromSlice(allocator, enc);
    return try out.toOwnedSlice();
}

/// Prepare an HTTP 101 Switching Protocols WebSocket upgrade response on `event`.
pub fn applyWebSocketUpgradeHeaders(event: *H3Event, allocator: std.mem.Allocator, subprotocol: ([]const u8)?): !bool {
    if (!isWebSocketUpgrade(event)) return false;
    const key = event.req.headers.get("sec-websocket-key") orelse return false;
    const accept = try computeWebSocketAccept(allocator, key);
    defer { unsafe { allocator.free(accept); } }
    try setResponseStatus(event, allocator, 101, "Switching Protocols");
    try setResponseHeader(event, allocator, "upgrade", "websocket");
    try setResponseHeader(event, allocator, "connection", "Upgrade");
    try setResponseHeader(event, allocator, "sec-websocket-accept", accept);
    if (sp := subprotocol) {
        if (sp.len > 0) try setResponseHeader(event, allocator, "sec-websocket-protocol", sp);
    }
    event.handled = true;
    return true;
}

pub struct WebSocketPeer {
    pub id: []u8 = "",
    pub url: []u8 = "",
    pub topics: ManagedVec<[]u8>,
    pub closed: bool = false,

    pub static fn init(allocator: std.mem.Allocator, id: []const u8, url: []const u8): !WebSocketPeer {
        return WebSocketPeer{
            id: try unsafe { allocator.dupe(u8, id) },
            url: try unsafe { allocator.dupe(u8, url) },
            topics: ManagedVec<[]u8>.init(allocator),
            closed: false,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.id.len > 0) unsafe { allocator.free(_.id); }
        if (_.url.len > 0) unsafe { allocator.free(_.url); }
        for (t of _.topics.items) unsafe { allocator.free(t); }
        _.topics.deinit();
    }

    pub fn subscribe(*_, allocator: std.mem.Allocator, topic: []const u8): !void {
        for (t of _.topics.items) {
            if (std.mem.eql(u8, t, topic)) return;
        }
        try _.topics.push(try unsafe { allocator.dupe(u8, topic) });
    }

    pub fn unsubscribe(*_, allocator: std.mem.Allocator, topic: []const u8): bool {
        for (i of 0.._.topics.items.len) {
            const idx = @as(usize, @intCast(i));
            if (std.mem.eql(u8, _.topics.items[idx], topic)) {
                unsafe { allocator.free(_.topics.items[idx]); }
                * = _.topics.orderedRemove(idx);
                return true;
            }
        }
        return false;
    }

    pub fn isSubscribed(topic: []const u8): bool {
        for (t of _.topics.items) {
            if (std.mem.eql(u8, t, topic)) return true;
        }
        return false;
    }

    pub fn close(*_) {
        _.closed = true;
    }
}

pub type JsonRpcMethodFn = fn (allocator: std.mem.Allocator, params_json: []const u8) anyerror![]u8;

pub struct JsonRpcMethodEntry {
    pub name: []u8 = "",
    pub handler: JsonRpcMethodFn,
}

pub struct JsonRpcDispatcher {
    pub methods: ManagedVec<JsonRpcMethodEntry>? = null,

    pub static fn init(): JsonRpcDispatcher {
        return JsonRpcDispatcher{ methods: null };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.methods != null) {
            const methods = &_.methods.?;
            for (m of methods.items) unsafe { allocator.free(m.name); }
            methods.deinit();
            _.methods = null;
        }
    }

    pub fn register(*_, allocator: std.mem.Allocator, name: []const u8, handler: JsonRpcMethodFn): !void {
        if (_.methods == null) _.methods = ManagedVec<JsonRpcMethodEntry>.init(allocator);
        const methods = &_.methods.?;
        try methods.push(JsonRpcMethodEntry{
            name: try unsafe { allocator.dupe(u8, name) },
            handler: handler,
        });
    }

    pub fn dispatch(allocator: std.mem.Allocator, raw_json: []const u8): ![]u8 {
        const id = extractJsonToken(raw_json, "\"id\":") orelse "null";
        const method_raw = extractJsonStringField(raw_json, "\"method\":") orelse {
            return try formatJsonRpcError(allocator, id, -32600, "Invalid Request");
        };
        const params = extractJsonToken(raw_json, "\"params\":") orelse "null";

        if (_.methods != null) {
            const methods = &_.methods.?;
            for (entry of methods.items) {
                if (std.mem.eql(u8, entry.name, method_raw)) {
                    const res = entry.handler(allocator, params) catch {
                        return try formatJsonRpcError(allocator, id, -32603, "Internal error");
                    };
                    defer { unsafe { allocator.free(res); } }
                    return try formatJsonRpcResult(allocator, id, res);
                }
            }
        }
        return try formatJsonRpcError(allocator, id, -32601, "Method not found");
    }

    pub fn handleEvent(allocator: std.mem.Allocator, event: *H3Event): !void {
        const resp_json = try _.dispatch(allocator, event.req.body);
        defer { unsafe { allocator.free(resp_json); } }
        try sendJson(event, allocator, resp_json, 200);
    }
}

fn extractJsonStringField(json: []const u8, key: []const u8): ([]const u8)? {
    const idx = std.mem.indexOf(u8, json, key) orelse return null;
    let i = idx + key.len;
    while (i < json.len && (json[i] == ' ' || json[i] == '\t')) i += 1;
    if (i >= json.len || json[i] != '"') return null;
    i += 1;
    const start = i;
    while (i < json.len) {
        if (json[i] == '\\') { i += 2; continue; }
        if (json[i] == '"') return json[start..i];
        i += 1;
    }
    return null;
}

fn extractJsonToken(json: []const u8, key: []const u8): ([]const u8)? {
    const idx = std.mem.indexOf(u8, json, key) orelse return null;
    let start = idx + key.len;
    while (start < json.len && (json[start] == ' ' || json[start] == '\t')) start += 1;
    if (start >= json.len) return null;
    if (json[start] == '"') {
        let i = start + 1;
        while (i < json.len) {
            if (json[i] == '\\') { i += 2; continue; }
            if (json[i] == '"') return json[start .. i + 1];
            i += 1;
        }
        return null;
    }
    if (json[start] == '{' || json[start] == '[') {
        const open_c = json[start];
        const close_c: u8 = if (open_c == '{') '}' else ']';
        let depth: usize = 0;
        let i = start;
        while (i < json.len) {
            if (json[i] == open_c) depth += 1
            else if (json[i] == close_c) {
                depth -= 1;
                if (depth == 0) return json[start .. i + 1];
            }
            i += 1;
        }
        return null;
    }
    let end = start;
    while (end < json.len && json[end] != ',' && json[end] != '}' && json[end] != ' ' && json[end] != '\n') end += 1;
    return json[start..end];
}
