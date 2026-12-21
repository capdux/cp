// Server-Sent Events (SSE / `text/event-stream`) event codec and
// RFC 6455 WebSocket HTTP/1.1 Upgrade handshake header helpers.

import { eqIgnoreCase } from "cap:ascii";
import {
    Headers,
    CONNECTION,
    UPGRADE,
    LAST_EVENT_ID,
    SEC_WEBSOCKET_KEY,
    SEC_WEBSOCKET_ACCEPT,
    SEC_WEBSOCKET_VERSION,
    SEC_WEBSOCKET_PROTOCOL,
    SEC_WEBSOCKET_EXTENSIONS,
    CONTENT_TYPE,
    CACHE_CONTROL,
} from "./headers.cp";
import { MIME_SSE } from "./mime.cp";
import { trimOws, parseU64, appendU64 } from "./parse_utils.cp";

const std = @import("std");

import { OwnedBytes } from "cap:col";

// ============================================================================
// Server-Sent Events (WHATWG HTML Standard Section 9.2)
// ============================================================================

/// A single Server-Sent Event (`id`, `event`, `data`, `retry`).
pub struct SseEvent {
    pub id_str: ([]u8)?,
    pub event_str: ([]u8)?,
    pub data_str: []u8,
    pub retry_ms: u64?,
    pub allocator: std.mem.Allocator,

    /// Create an `SseEvent` carrying `data`.
    pub static fn init(allocator: std.mem.Allocator, data_in: []const u8): !SseEvent {
        const d = try unsafe { allocator.dupe(u8, data_in) };
        return SseEvent {
            id_str: null,
            event_str: null,
            data_str: d,
            retry_ms: null,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        if (_.id_str != null) unsafe { _.allocator.free(_.id_str.?); }
        if (_.event_str != null) unsafe { _.allocator.free(_.event_str.?); }
        unsafe { _.allocator.free(_.data_str); }
    }

    pub fn setId(*_, id_in: []const u8): !void {
        const dup = try unsafe { _.allocator.dupe(u8, id_in) };
        if (_.id_str != null) unsafe { _.allocator.free(_.id_str.?); }
        _.id_str = dup;
    }

    pub fn setEvent(*_, ev_in: []const u8): !void {
        const dup = try unsafe { _.allocator.dupe(u8, ev_in) };
        if (_.event_str != null) unsafe { _.allocator.free(_.event_str.?); }
        _.event_str = dup;
    }

    pub fn setRetry(*_, ms: u64) {
        _.retry_ms = ms;
    }

    pub fn id(): ([]const u8)? {
        if (_.id_str != null) return _.id_str.?;
        return null;
    }

    pub fn event(): ([]const u8)? {
        if (_.event_str != null) return _.event_str.?;
        return null;
    }

    pub fn data(): []const u8 {
        return _.data_str;
    }

    /// Encode this `SseEvent` into wire-format `text/event-stream` lines terminated by `\n\n`.
    pub fn encode(allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(allocator);

        if (_.id_str != null) {
            try out.appendSlice(allocator, "id: ");
            try out.appendSlice(allocator, _.id_str.?);
            try out.append(allocator, '\n');
        }
        if (_.event_str != null) {
            try out.appendSlice(allocator, "event: ");
            try out.appendSlice(allocator, _.event_str.?);
            try out.append(allocator, '\n');
        }
        if (_.retry_ms != null) {
            try out.appendSlice(allocator, "retry: ");
            try appendU64(allocator, &out, _.retry_ms.?);
            try out.append(allocator, '\n');
        }

        // Split multi-line data into separate `data: ` lines per WHATWG spec
        let start: usize = 0;
        while (start <= _.data_str.len) {
            let end = start;
            while (end < _.data_str.len && _.data_str[end] != '\n') end += 1;
            let line = _.data_str[start..end];
            if (line.len > 0 && line[line.len - 1] == '\r') {
                line = line[0 .. line.len - 1];
            }
            try out.appendSlice(allocator, "data: ");
            try out.appendSlice(allocator, line);
            try out.append(allocator, '\n');
            if (end >= _.data_str.len) break;
            start = end + 1;
        }
        try out.append(allocator, '\n');
        return out.toOwnedSlice(allocator);
    }

    /// Parse a single SSE event block (terminated by blank line or end of slice).
    pub static fn parse(allocator: std.mem.Allocator, raw: []const u8): !(SseEvent?) {
        let data_buf = OwnedBytes.init(allocator);
        let id_opt: ([]u8)? = null;
        errdefer if (id_opt != null) unsafe { allocator.free(id_opt.?); }
        let ev_opt: ([]u8)? = null;
        errdefer if (ev_opt != null) unsafe { allocator.free(ev_opt.?); }
        let retry_opt: u64? = null;
        let has_data = false;

        let pos: usize = 0;
        while (pos < raw.len) {
            let end = pos;
            while (end < raw.len && raw[end] != '\n') end += 1;
            let line = raw[pos..end];
            if (line.len > 0 && line[line.len - 1] == '\r') {
                line = line[0 .. line.len - 1];
            }
            if (line.len == 0) {
                if (has_data || id_opt != null || ev_opt != null || retry_opt != null) break;
                if (end >= raw.len) break;
                pos = end + 1;
                continue;
            }
            // Ignore comment lines starting with ':'
            if (line[0] == ':') {
                if (end >= raw.len) break;
                pos = end + 1;
                continue;
            }
            let colon: usize? = null;
            let k: usize = 0;
            while (k < line.len) {
                if (line[k] == ':') {
                    colon = k;
                    break;
                }
                k += 1;
            }
            const field = if (colon != null) line[0..colon.?] else line;
            let val = if (colon != null) line[colon.? + 1 .. line.len] else "";
            if (val.len > 0 && val[0] == ' ') val = val[1..val.len];

            if (std.mem.eql(u8, field, "data")) {
                if (has_data) try data_buf.appendByte('\n');
                try data_buf.appendSlice(val);
                has_data = true;
            } else if (std.mem.eql(u8, field, "id")) {
                if (id_opt != null) unsafe { allocator.free(id_opt.?); }
                id_opt = try unsafe { allocator.dupe(u8, val) };
            } else if (std.mem.eql(u8, field, "event")) {
                if (ev_opt != null) unsafe { allocator.free(ev_opt.?); }
                ev_opt = try unsafe { allocator.dupe(u8, val) };
            } else if (std.mem.eql(u8, field, "retry")) {
                const parsed_r = parseU64(val);
                if (parsed_r != null) retry_opt = parsed_r;
            }

            if (end >= raw.len) break;
            pos = end + 1;
        }

        if (!has_data && id_opt == null && ev_opt == null && retry_opt == null) {
            data_buf.deinit();
            return null;
        }
        const data_owned = try data_buf.toOwnedSlice();
        return SseEvent {
            id_str: id_opt,
            event_str: ev_opt,
            data_str: data_owned,
            retry_ms: retry_opt,
            allocator: allocator,
        };
    }
}

/// Apply standard SSE response headers (`Content-Type: text/event-stream`, `Cache-Control: no-cache`).
pub fn applySseHeaders(headers: *Headers): !void {
    * = try headers.insert(CONTENT_TYPE, MIME_SSE);
    * = try headers.insert(CACHE_CONTROL, "no-cache");
}

/// Extract the `Last-Event-ID` header value from a reconnecting SSE client request.
pub fn getLastEventId(headers: *const Headers): ([]const u8)? {
    return headers.getStr(LAST_EVENT_ID);
}

// ============================================================================
// RFC 6455 WebSocket HTTP/1.1 Upgrade Handshake Helpers
// ============================================================================

/// Parsed WebSocket client handshake request metadata.
pub struct WebSocketHandshakeRequest {
    pub key: []u8,
    pub version: []u8,
    pub protocol: ([]u8)?,
    pub extensions: ([]u8)?,
    pub allocator: std.mem.Allocator,

    /// Validate and extract RFC 6455 WebSocket upgrade headers from request `Headers`.
    /// Requires `Connection: Upgrade`, `Upgrade: websocket`, `Sec-WebSocket-Version: 13`,
    /// and a non-empty `Sec-WebSocket-Key`.
    pub static fn fromHeaders(allocator: std.mem.Allocator, headers: *const Headers): WebSocketHandshakeRequest? {
        const upg = headers.getStr(UPGRADE) orelse return null;
        if (!eqIgnoreCase(trimOws(upg), "websocket")) return null;

        const conn = headers.getStr(CONNECTION) orelse return null;
        if (!containsTokenIgnoreCase(conn, "upgrade")) return null;

        const ver = headers.getStr(SEC_WEBSOCKET_VERSION) orelse return null;
        if (!std.mem.eql(u8, trimOws(ver), "13")) return null;

        const key_raw = headers.getStr(SEC_WEBSOCKET_KEY) orelse return null;
        const key_trimmed = trimOws(key_raw);
        if (key_trimmed.len == 0) return null;

        const k_dup = unsafe { allocator.dupe(u8, key_trimmed) } catch return null;
        const v_dup = unsafe { allocator.dupe(u8, trimOws(ver)) } catch {
            unsafe { allocator.free(k_dup); }
            return null;
        };

        let proto_dup: ([]u8)? = null;
        const proto_raw = headers.getStr(SEC_WEBSOCKET_PROTOCOL);
        if (proto_raw != null) {
            proto_dup = unsafe { allocator.dupe(u8, trimOws(proto_raw.?)) } catch {
                unsafe { allocator.free(k_dup); }
                unsafe { allocator.free(v_dup); }
                return null;
            };
        }

        let ext_dup: ([]u8)? = null;
        const ext_raw = headers.getStr(SEC_WEBSOCKET_EXTENSIONS);
        if (ext_raw != null) {
            ext_dup = unsafe { allocator.dupe(u8, trimOws(ext_raw.?)) } catch {
                unsafe { allocator.free(k_dup); }
                unsafe { allocator.free(v_dup); }
                if (proto_dup != null) unsafe { allocator.free(proto_dup.?); }
                return null;
            };
        }

        return WebSocketHandshakeRequest {
            key: k_dup,
            version: v_dup,
            protocol: proto_dup,
            extensions: ext_dup,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.key); }
        unsafe { _.allocator.free(_.version); }
        if (_.protocol != null) unsafe { _.allocator.free(_.protocol.?); }
        if (_.extensions != null) unsafe { _.allocator.free(_.extensions.?); }
    }
}

/// Apply RFC 6455 `101 Switching Protocols` WebSocket accept headers onto response `Headers`.
pub fn applyWebSocketAcceptHeaders(
    headers: *Headers,
    accept_token: []const u8,
    selected_protocol: ([]const u8)?,
): !void {
    * = try headers.insert(UPGRADE, "websocket");
    * = try headers.insert(CONNECTION, "Upgrade");
    * = try headers.insert(SEC_WEBSOCKET_ACCEPT, accept_token);
    if (selected_protocol != null) {
        * = try headers.insert(SEC_WEBSOCKET_PROTOCOL, selected_protocol.?);
    }
}

/// Check whether a comma-separated header value contains `target` (case-insensitive).
pub fn containsTokenIgnoreCase(header_val: []const u8, target: []const u8): bool {
    let start: usize = 0;
    while (start <= header_val.len) {
        let end = start;
        while (end < header_val.len && header_val[end] != ',') end += 1;
        const part = trimOws(header_val[start..end]);
        if (eqIgnoreCase(part, target)) return true;
        if (end >= header_val.len) break;
        start = end + 1;
    }
    return false;
}
