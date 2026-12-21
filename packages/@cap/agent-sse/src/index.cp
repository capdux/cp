// @cap/agent-sse — Pure-CP OpenCode-style Client/Server real-time SSE wire protocol
// & multi-tenant event bus with Last-Event-ID replay ring buffer.
// Zero external C/FFI deps, deterministic `~init()` / `deinit()` RAII.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

pub const DEFAULT_MAX_EVENT_BYTES: usize = 1024 * 1024; // 1 MiB DoS guard
pub const DEFAULT_RING_CAPACITY: usize = 256; // 256 events per tenant

pub err SseError {
    OutOfMemory,
    EventTooLarge,
    InvalidEventId,
    InvalidCapacity,
    InvalidTenantId,
}

// ============================================================================
// 1. WHATWG Server-Sent Events (SSE) Wire Codec
// ============================================================================

/// Read-only view of a Server-Sent Event frame.
pub struct SseEvent {
    id: []const u8 = "",
    event: []const u8 = "",
    data: []const u8 = "",
    retry_ms: u64 = 0,
}

fn dupeBytes(alloc: std.mem.Allocator, src: []const u8): []u8! {
    return unsafe { alloc.dupe(u8, src) } catch return SseError.OutOfMemory;
}

fn freeBytes(alloc: std.mem.Allocator, buf: []const u8) {
    unsafe {
        alloc.free(buf);
    }
}

/// Heap-owned Server-Sent Event returned by `SseStreamDecoder.nextEvent`.
/// Caller must call `deinit(alloc)` to release memory.
pub struct OwnedSseEvent {
    id: []u8,
    event: []u8,
    data: []u8,
    retry_ms: u64 = 0,

    pub fn asView(): SseEvent {
        return SseEvent {
            id: _.id,
            event: _.event,
            data: _.data,
            retry_ms: _.retry_ms,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        freeBytes(alloc, _.id);
        freeBytes(alloc, _.event);
        freeBytes(alloc, _.data);
    }
}

fn appendSanitizedHeaderValue(out: *OwnedBytes, val: []const u8): void! {
    let i: usize = 0;
    while (i < val.len) {
        const c = val[i];
        if (c != '\r' && c != '\n' && c != 0) {
            out.appendByte(c) catch return SseError.OutOfMemory;
        }
        i += 1;
    }
}

/// Encodes a WHATWG SSE event frame:
/// - `id: <id>\n` (if non-empty)
/// - `event: <type>\n` (if non-empty)
/// - `retry: <ms>\n` (if > 0)
/// - multi-line safe `data: <line>\n` per line
/// - terminated by trailing `\n`
pub fn encodeSseFrame(alloc: std.mem.Allocator, ev: SseEvent): []u8! {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();

    if (ev.id.len > 0) {
        out.appendSlice("id: ") catch return SseError.OutOfMemory;
        appendSanitizedHeaderValue(*out, ev.id)?;
        out.appendByte('\n') catch return SseError.OutOfMemory;
    }

    if (ev.event.len > 0) {
        out.appendSlice("event: ") catch return SseError.OutOfMemory;
        appendSanitizedHeaderValue(*out, ev.event)?;
        out.appendByte('\n') catch return SseError.OutOfMemory;
    }

    if (ev.retry_ms > 0) {
        let tmp: [32]u8 = undefined;
        const rendered = std.fmt.bufPrint(tmp[0..], "{d}", .{ev.retry_ms}) catch return SseError.OutOfMemory;
        out.appendSlice("retry: ") catch return SseError.OutOfMemory;
        out.appendSlice(rendered) catch return SseError.OutOfMemory;
        out.appendByte('\n') catch return SseError.OutOfMemory;
    }

    // Multi-line safe data framing: split on \r\n, \n, or \r.
    let pos: usize = 0;
    let line_start: usize = 0;
    while (pos < ev.data.len) {
        const b = ev.data[pos];
        if (b == '\r' || b == '\n') {
            out.appendSlice("data: ") catch return SseError.OutOfMemory;
            out.appendSlice(ev.data[line_start..pos]) catch return SseError.OutOfMemory;
            out.appendByte('\n') catch return SseError.OutOfMemory;
            if (b == '\r' && pos + 1 < ev.data.len && ev.data[pos + 1] == '\n') {
                pos += 2;
            } else {
                pos += 1;
            }
            line_start = pos;
        } else {
            pos += 1;
        }
    }

    out.appendSlice("data: ") catch return SseError.OutOfMemory;
    out.appendSlice(ev.data[line_start..ev.data.len]) catch return SseError.OutOfMemory;
    out.appendByte('\n') catch return SseError.OutOfMemory;

    // Blank line terminates the SSE event frame.
    out.appendByte('\n') catch return SseError.OutOfMemory;

    return out.toOwnedSlice() catch return SseError.OutOfMemory;
}

/// Returns the canonical zero-allocation SSE heartbeat / keepalive comment frame.
pub fn encodeHeartbeatFrame(): []const u8 {
    return ": keepalive\n\n";
}

fn parseStrictU64(raw: []const u8): u64? {
    if (raw.len == 0) {
        return null;
    }
    let i: usize = 0;
    while (i < raw.len) {
        if (raw[i] < '0' || raw[i] > '9') {
            return null;
        }
        i += 1;
    }
    return std.fmt.parseInt(u64, raw, 10) catch null;
}

/// Incremental, chunk-safe WHATWG Server-Sent Events stream decoder.
/// Handles `\n`, `\r\n`, `\r`, arbitrary chunk splits (including byte-by-byte),
/// comment lines (`:...`), multi-line `data:` joining with `\n`, `id:` / `event:` / `retry:` fields,
/// and a configurable `max_event_bytes` DoS guard.
pub struct SseStreamDecoder {
    alloc: std.mem.Allocator,
    max_event_bytes: usize = DEFAULT_MAX_EVENT_BYTES,
    line_buf: OwnedBytes,
    data_buf: OwnedBytes,
    event_type_buf: OwnedBytes,
    last_event_id_buf: OwnedBytes,
    events: ManagedVec<OwnedSseEvent>,
    has_data: bool = false,
    retry_ms: u64 = 0,
    pending_cr: bool = false,
    current_event_bytes: usize = 0,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): SseStreamDecoder {
        return SseStreamDecoder {
            alloc: alloc,
            max_event_bytes: DEFAULT_MAX_EVENT_BYTES,
            line_buf: OwnedBytes.init(alloc),
            data_buf: OwnedBytes.init(alloc),
            event_type_buf: OwnedBytes.init(alloc),
            last_event_id_buf: OwnedBytes.init(alloc),
            events: ManagedVec<OwnedSseEvent>.init(alloc),
            has_data: false,
            retry_ms: 0,
            pending_cr: false,
            current_event_bytes: 0,
            active: true,
        };
    }

    pub static fn initWithLimit(alloc: std.mem.Allocator, max_event_bytes: usize): SseStreamDecoder! {
        if (max_event_bytes == 0) {
            return SseError.InvalidCapacity;
        }
        return SseStreamDecoder {
            alloc: alloc,
            max_event_bytes: max_event_bytes,
            line_buf: OwnedBytes.init(alloc),
            data_buf: OwnedBytes.init(alloc),
            event_type_buf: OwnedBytes.init(alloc),
            last_event_id_buf: OwnedBytes.init(alloc),
            events: ManagedVec<OwnedSseEvent>.init(alloc),
            has_data: false,
            retry_ms: 0,
            pending_cr: false,
            current_event_bytes: 0,
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            let i: usize = 0;
            while (i < _.events.items.len) {
                _.events.items[i].deinit(_.alloc);
                i += 1;
            }
            _.events.deinit();
            _.line_buf.deinit();
            _.data_buf.deinit();
            _.event_type_buf.deinit();
            _.last_event_id_buf.deinit();
            _.has_data = false;
            _.retry_ms = 0;
            _.pending_cr = false;
            _.current_event_bytes = 0;
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn pendingCount(): usize {
        return _.events.items.len;
    }

    pub fn lastEventId(): []const u8 {
        return _.last_event_id_buf.items;
    }

    pub fn retryMs(): u64 {
        return _.retry_ms;
    }

    pub fn nextEvent(*_): OwnedSseEvent? {
        if (_.events.items.len == 0) {
            return null;
        }
        return _.events.orderedRemove(0);
    }

    pub fn reset(*_) {
        let i: usize = 0;
        while (i < _.events.items.len) {
            _.events.items[i].deinit(_.alloc);
            i += 1;
        }
        _.events.clearRetainingCapacity();
        _.line_buf.clearRetainingCapacity();
        _.data_buf.clearRetainingCapacity();
        _.event_type_buf.clearRetainingCapacity();
        _.last_event_id_buf.clearRetainingCapacity();
        _.has_data = false;
        _.retry_ms = 0;
        _.pending_cr = false;
        _.current_event_bytes = 0;
    }

    fn clearPartialEvent(*_) {
        _.line_buf.clearRetainingCapacity();
        _.data_buf.clearRetainingCapacity();
        _.event_type_buf.clearRetainingCapacity();
        _.has_data = false;
        _.current_event_bytes = 0;
    }

    fn dispatchCurrentEvent(*_): bool! {
        if (!_.has_data) {
            _.event_type_buf.clearRetainingCapacity();
            _.current_event_bytes = 0;
            return false;
        }

        const id_copy = dupeBytes(_.alloc, _.last_event_id_buf.items)?;
        errdefer freeBytes(_.alloc, id_copy);

        const ev_name: []const u8 = if (_.event_type_buf.items.len > 0) _.event_type_buf.items else "message";
        const event_copy = dupeBytes(_.alloc, ev_name)?;
        errdefer freeBytes(_.alloc, event_copy);

        const data_copy = dupeBytes(_.alloc, _.data_buf.items)?;
        errdefer freeBytes(_.alloc, data_copy);

        const ev = OwnedSseEvent {
            id: id_copy,
            event: event_copy,
            data: data_copy,
            retry_ms: _.retry_ms,
        };
        _.events.push(ev) catch return SseError.OutOfMemory;

        _.data_buf.clearRetainingCapacity();
        _.event_type_buf.clearRetainingCapacity();
        _.has_data = false;
        _.current_event_bytes = 0;
        return true;
    }

    fn processLine(*_): bool! {
        const line = _.line_buf.items;
        if (line.len == 0) {
            return _.dispatchCurrentEvent();
        }

        // Comment line: ignore and release its byte count from current_event_bytes
        // so long-lived streams with periodic keepalives never trip the DoS guard.
        if (line[0] == ':') {
            if (_.current_event_bytes >= line.len) {
                _.current_event_bytes -= line.len;
            } else {
                _.current_event_bytes = 0;
            }
            return false;
        }

        let colon_pos: usize = line.len;
        let idx: usize = 0;
        while (idx < line.len) {
            if (line[idx] == ':') {
                colon_pos = idx;
                break;
            }
            idx += 1;
        }

        const field = line[0..colon_pos];
        let value: []const u8 = "";
        if (colon_pos < line.len) {
            value = line[colon_pos + 1..line.len];
            if (value.len > 0 && value[0] == ' ') {
                value = value[1..value.len];
            }
        }

        if (std.mem.eql(u8, field, "data")) {
            if (_.has_data) {
                _.data_buf.appendByte('\n') catch return SseError.OutOfMemory;
            }
            _.data_buf.appendSlice(value) catch return SseError.OutOfMemory;
            _.has_data = true;
        } else if (std.mem.eql(u8, field, "event")) {
            _.event_type_buf.clearRetainingCapacity();
            _.event_type_buf.appendSlice(value) catch return SseError.OutOfMemory;
        } else if (std.mem.eql(u8, field, "id")) {
            // WHATWG SSE spec: ignore id field if value contains NUL (U+0000).
            if (std.mem.indexOfScalar(u8, value, 0) == null) {
                _.last_event_id_buf.clearRetainingCapacity();
                _.last_event_id_buf.appendSlice(value) catch return SseError.OutOfMemory;
            }
        } else if (std.mem.eql(u8, field, "retry")) {
            const parsed = parseStrictU64(value);
            if (parsed != null) {
                _.retry_ms = parsed.?;
            }
        }
        // Unknown fields are ignored per WHATWG SSE specification.
        return false;
    }

    /// Feeds an arbitrary chunk of bytes into the decoder.
    /// Returns the number of newly completed events decoded from this chunk.
    pub fn feed(*_, chunk: []const u8): usize! {
        let dispatched: usize = 0;
        let i: usize = 0;
        while (i < chunk.len) {
            const b = chunk[i];
            i += 1;

            if (_.pending_cr) {
                _.pending_cr = false;
                if (b == '\n') {
                    continue;
                }
            }

            if (b == '\r') {
                const did_dispatch = _.processLine()?;
                _.line_buf.clearRetainingCapacity();
                _.pending_cr = true;
                if (did_dispatch) {
                    dispatched += 1;
                }
            } else if (b == '\n') {
                const did_dispatch = _.processLine()?;
                _.line_buf.clearRetainingCapacity();
                if (did_dispatch) {
                    dispatched += 1;
                }
            } else {
                if (_.current_event_bytes + 1 > _.max_event_bytes) {
                    _.clearPartialEvent();
                    return SseError.EventTooLarge;
                }
                _.line_buf.appendByte(b) catch return SseError.OutOfMemory;
                _.current_event_bytes += 1;
            }
        }
        return dispatched;
    }
}

// ============================================================================
// 2. Typed Agent Event Builders & RFC 8259 JSON Escaping
// ============================================================================

pub enum AgentEventKind {
    SessionUpdated,
    MessagePartDelta,
    ToolCall,
    ToolResult,
    PermissionAsked,
    HarnessPhaseChanged,
    ErrorOccurred,
}

pub fn agentEventKindToString(kind: AgentEventKind): []const u8 {
    return switch (kind) {
        AgentEventKind.SessionUpdated => "session.updated",
        AgentEventKind.MessagePartDelta => "message.part.delta",
        AgentEventKind.ToolCall => "tool.call",
        AgentEventKind.ToolResult => "tool.result",
        AgentEventKind.PermissionAsked => "permission.asked",
        AgentEventKind.HarnessPhaseChanged => "harness.phase.changed",
        AgentEventKind.ErrorOccurred => "error.occurred",
    };
}

pub fn agentEventKindFromString(name: []const u8): AgentEventKind? {
    if (std.mem.eql(u8, name, "session.updated")) {
        return AgentEventKind.SessionUpdated;
    }
    if (std.mem.eql(u8, name, "message.part.delta")) {
        return AgentEventKind.MessagePartDelta;
    }
    if (std.mem.eql(u8, name, "tool.call")) {
        return AgentEventKind.ToolCall;
    }
    if (std.mem.eql(u8, name, "tool.result")) {
        return AgentEventKind.ToolResult;
    }
    if (std.mem.eql(u8, name, "permission.asked")) {
        return AgentEventKind.PermissionAsked;
    }
    if (std.mem.eql(u8, name, "harness.phase.changed")) {
        return AgentEventKind.HarnessPhaseChanged;
    }
    if (std.mem.eql(u8, name, "error.occurred")) {
        return AgentEventKind.ErrorOccurred;
    }
    return null;
}

/// Appends `s` escaped according to RFC 8259 Section 7 (without surrounding quotes).
pub fn appendJsonEscapedString(out: *OwnedBytes, s: []const u8): void! {
    const hex_digits = "0123456789abcdef";
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        if (c == '"') {
            out.appendSlice("\\\"") catch return SseError.OutOfMemory;
        } else if (c == '\\') {
            out.appendSlice("\\\\") catch return SseError.OutOfMemory;
        } else if (c == 0x08) {
            out.appendSlice("\\b") catch return SseError.OutOfMemory;
        } else if (c == 0x0C) {
            out.appendSlice("\\f") catch return SseError.OutOfMemory;
        } else if (c == '\n') {
            out.appendSlice("\\n") catch return SseError.OutOfMemory;
        } else if (c == '\r') {
            out.appendSlice("\\r") catch return SseError.OutOfMemory;
        } else if (c == '\t') {
            out.appendSlice("\\t") catch return SseError.OutOfMemory;
        } else if (c < 0x20) {
            let esc: [6]u8 = undefined;
            esc[0] = '\\';
            esc[1] = 'u';
            esc[2] = '0';
            esc[3] = '0';
            esc[4] = hex_digits[(c >> 4) & 0x0F];
            esc[5] = hex_digits[c & 0x0F];
            out.appendSlice(esc[0..6]) catch return SseError.OutOfMemory;
        } else {
            out.appendByte(c) catch return SseError.OutOfMemory;
        }
        i += 1;
    }
}

/// Returns an allocated RFC 8259 escaped string (without surrounding quotes).
pub fn escapeJsonString(alloc: std.mem.Allocator, s: []const u8): []u8! {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    appendJsonEscapedString(*out, s)?;
    return out.toOwnedSlice() catch return SseError.OutOfMemory;
}

fn appendJsonQuoted(out: *OwnedBytes, s: []const u8): void! {
    out.appendByte('"') catch return SseError.OutOfMemory;
    appendJsonEscapedString(out, s)?;
    out.appendByte('"') catch return SseError.OutOfMemory;
}

fn appendJsonI64(out: *OwnedBytes, val: i64): void! {
    let tmp: [32]u8 = undefined;
    const rendered = std.fmt.bufPrint(tmp[0..], "{d}", .{val}) catch return SseError.OutOfMemory;
    out.appendSlice(rendered) catch return SseError.OutOfMemory;
}

fn appendJsonU64(out: *OwnedBytes, val: u64): void! {
    let tmp: [32]u8 = undefined;
    const rendered = std.fmt.bufPrint(tmp[0..], "{d}", .{val}) catch return SseError.OutOfMemory;
    out.appendSlice(rendered) catch return SseError.OutOfMemory;
}

fn appendJsonBool(out: *OwnedBytes, val: bool): void! {
    if (val) {
        out.appendSlice("true") catch return SseError.OutOfMemory;
    } else {
        out.appendSlice("false") catch return SseError.OutOfMemory;
    }
}

pub fn buildSessionUpdatedJson(
    alloc: std.mem.Allocator,
    session_id: []const u8,
    status: []const u8,
    title: []const u8,
    updated_at_ms: i64,
): []u8! {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();

    out.appendSlice("{\"type\":\"session.updated\",\"sessionId\":") catch return SseError.OutOfMemory;
    appendJsonQuoted(*out, session_id)?;
    out.appendSlice(",\"status\":") catch return SseError.OutOfMemory;
    appendJsonQuoted(*out, status)?;
    out.appendSlice(",\"title\":") catch return SseError.OutOfMemory;
    appendJsonQuoted(*out, title)?;
    out.appendSlice(",\"updatedAtMs\":") catch return SseError.OutOfMemory;
    appendJsonI64(*out, updated_at_ms)?;
    out.appendByte('}') catch return SseError.OutOfMemory;

    return out.toOwnedSlice() catch return SseError.OutOfMemory;
}

pub fn buildMessagePartDeltaJson(
    alloc: std.mem.Allocator,
    session_id: []const u8,
    message_id: []const u8,
    part_index: u32,
    delta: []const u8,
    finished: bool,
): []u8! {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();

    out.appendSlice("{\"type\":\"message.part.delta\",\"sessionId\":") catch return SseError.OutOfMemory;
    appendJsonQuoted(*out, session_id)?;
    out.appendSlice(",\"messageId\":") catch return SseError.OutOfMemory;
    appendJsonQuoted(*out, message_id)?;
    out.appendSlice(",\"partIndex\":") catch return SseError.OutOfMemory;
    appendJsonU64(*out, part_index as u64)?;
    out.appendSlice(",\"delta\":") catch return SseError.OutOfMemory;
    appendJsonQuoted(*out, delta)?;
    out.appendSlice(",\"finished\":") catch return SseError.OutOfMemory;
    appendJsonBool(*out, finished)?;
    out.appendByte('}') catch return SseError.OutOfMemory;

    return out.toOwnedSlice() catch return SseError.OutOfMemory;
}

pub fn buildToolCallJson(
    alloc: std.mem.Allocator,
    session_id: []const u8,
    call_id: []const u8,
    tool_name: []const u8,
    args_json: []const u8,
): []u8! {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();

    const effective_args: []const u8 = if (args_json.len > 0) args_json else "{}";

    out.appendSlice("{\"type\":\"tool.call\",\"sessionId\":") catch return SseError.OutOfMemory;
    appendJsonQuoted(*out, session_id)?;
    out.appendSlice(",\"callId\":") catch return SseError.OutOfMemory;
    appendJsonQuoted(*out, call_id)?;
    out.appendSlice(",\"toolName\":") catch return SseError.OutOfMemory;
    appendJsonQuoted(*out, tool_name)?;
    out.appendSlice(",\"args\":") catch return SseError.OutOfMemory;
    out.appendSlice(effective_args) catch return SseError.OutOfMemory;
    out.appendByte('}') catch return SseError.OutOfMemory;

    return out.toOwnedSlice() catch return SseError.OutOfMemory;
}

pub fn buildToolResultJson(
    alloc: std.mem.Allocator,
    session_id: []const u8,
    call_id: []const u8,
    tool_name: []const u8,
    ok: bool,
    output: []const u8,
    duration_ms: u64,
): []u8! {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();

    out.appendSlice("{\"type\":\"tool.result\",\"sessionId\":") catch return SseError.OutOfMemory;
    appendJsonQuoted(*out, session_id)?;
    out.appendSlice(",\"callId\":") catch return SseError.OutOfMemory;
    appendJsonQuoted(*out, call_id)?;
    out.appendSlice(",\"toolName\":") catch return SseError.OutOfMemory;
    appendJsonQuoted(*out, tool_name)?;
    out.appendSlice(",\"ok\":") catch return SseError.OutOfMemory;
    appendJsonBool(*out, ok)?;
    out.appendSlice(",\"output\":") catch return SseError.OutOfMemory;
    appendJsonQuoted(*out, output)?;
    out.appendSlice(",\"durationMs\":") catch return SseError.OutOfMemory;
    appendJsonU64(*out, duration_ms)?;
    out.appendByte('}') catch return SseError.OutOfMemory;

    return out.toOwnedSlice() catch return SseError.OutOfMemory;
}

pub fn buildPermissionAskedJson(
    alloc: std.mem.Allocator,
    session_id: []const u8,
    request_id: []const u8,
    tool_name: []const u8,
    resource: []const u8,
    reason: []const u8,
): []u8! {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();

    out.appendSlice("{\"type\":\"permission.asked\",\"sessionId\":") catch return SseError.OutOfMemory;
    appendJsonQuoted(*out, session_id)?;
    out.appendSlice(",\"requestId\":") catch return SseError.OutOfMemory;
    appendJsonQuoted(*out, request_id)?;
    out.appendSlice(",\"toolName\":") catch return SseError.OutOfMemory;
    appendJsonQuoted(*out, tool_name)?;
    out.appendSlice(",\"resource\":") catch return SseError.OutOfMemory;
    appendJsonQuoted(*out, resource)?;
    out.appendSlice(",\"reason\":") catch return SseError.OutOfMemory;
    appendJsonQuoted(*out, reason)?;
    out.appendByte('}') catch return SseError.OutOfMemory;

    return out.toOwnedSlice() catch return SseError.OutOfMemory;
}

pub fn buildHarnessPhaseChangedJson(
    alloc: std.mem.Allocator,
    session_id: []const u8,
    from_phase: []const u8,
    to_phase: []const u8,
    detail: []const u8,
): []u8! {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();

    out.appendSlice("{\"type\":\"harness.phase.changed\",\"sessionId\":") catch return SseError.OutOfMemory;
    appendJsonQuoted(*out, session_id)?;
    out.appendSlice(",\"fromPhase\":") catch return SseError.OutOfMemory;
    appendJsonQuoted(*out, from_phase)?;
    out.appendSlice(",\"toPhase\":") catch return SseError.OutOfMemory;
    appendJsonQuoted(*out, to_phase)?;
    out.appendSlice(",\"detail\":") catch return SseError.OutOfMemory;
    appendJsonQuoted(*out, detail)?;
    out.appendByte('}') catch return SseError.OutOfMemory;

    return out.toOwnedSlice() catch return SseError.OutOfMemory;
}

pub fn buildErrorOccurredJson(
    alloc: std.mem.Allocator,
    session_id: []const u8,
    code: []const u8,
    message: []const u8,
    recoverable: bool,
): []u8! {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();

    out.appendSlice("{\"type\":\"error.occurred\",\"sessionId\":") catch return SseError.OutOfMemory;
    appendJsonQuoted(*out, session_id)?;
    out.appendSlice(",\"code\":") catch return SseError.OutOfMemory;
    appendJsonQuoted(*out, code)?;
    out.appendSlice(",\"message\":") catch return SseError.OutOfMemory;
    appendJsonQuoted(*out, message)?;
    out.appendSlice(",\"recoverable\":") catch return SseError.OutOfMemory;
    appendJsonBool(*out, recoverable)?;
    out.appendByte('}') catch return SseError.OutOfMemory;

    return out.toOwnedSlice() catch return SseError.OutOfMemory;
}

// ============================================================================
// 3. Tenant-Scoped Pub/Sub Event Bus with Last-Event-ID Replay Ring Buffer
// ============================================================================

/// Parses an HTTP `Last-Event-ID` header value into a monotonic `u64` sequence number.
/// Empty string returns `0` (replay all buffered events).
pub fn parseLastEventId(raw: []const u8): u64! {
    if (raw.len == 0) {
        return 0;
    }
    const parsed = parseStrictU64(raw);
    if (parsed == null) {
        return SseError.InvalidEventId;
    }
    return parsed.?;
}

/// Owned event record returned inside `ReplayBatch` from `TenantEventBus.replaySince`.
pub struct ReplayedEvent {
    event_id: u64,
    tenant_id: []u8,
    session_id: []u8,
    event_type: []u8,
    data_json: []u8,
    sse_frame: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        freeBytes(alloc, _.tenant_id);
        freeBytes(alloc, _.session_id);
        freeBytes(alloc, _.event_type);
        freeBytes(alloc, _.data_json);
        freeBytes(alloc, _.sse_frame);
    }
}

/// RAII batch of replayed events returned by `TenantEventBus.replaySince`.
pub struct ReplayBatch {
    alloc: std.mem.Allocator,
    events: ManagedVec<ReplayedEvent>,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): ReplayBatch {
        return ReplayBatch {
            alloc: alloc,
            events: ManagedVec<ReplayedEvent>.init(alloc),
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            let i: usize = 0;
            while (i < _.events.items.len) {
                _.events.items[i].deinit(_.alloc);
                i += 1;
            }
            _.events.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn len(): usize {
        return _.events.items.len;
    }

    pub fn items(): []const ReplayedEvent {
        return _.events.items;
    }
}

struct StoredEventRecord {
    event_id: u64,
    session_id: []u8,
    event_type: []u8,
    data_json: []u8,
    sse_frame: []u8,

    fn deinit(*_, alloc: std.mem.Allocator) {
        freeBytes(alloc, _.session_id);
        freeBytes(alloc, _.event_type);
        freeBytes(alloc, _.data_json);
        freeBytes(alloc, _.sse_frame);
    }
}

struct TenantBucket {
    tenant_id: []u8,
    next_event_id: u64,
    ring: ManagedVec<StoredEventRecord?>,
    capacity: usize,
    head: usize,
    count: usize,

    static fn init(alloc: std.mem.Allocator, tenant_id: []const u8, capacity: usize): TenantBucket! {
        const tid_copy = dupeBytes(alloc, tenant_id)?;
        errdefer freeBytes(alloc, tid_copy);

        let ring = ManagedVec<StoredEventRecord?>.init(alloc);
        errdefer ring.deinit();
        ring.reserve(capacity) catch return SseError.OutOfMemory;
        let i: usize = 0;
        while (i < capacity) {
            ring.appendAssumeCapacity(null);
            i += 1;
        }

        return TenantBucket {
            tenant_id: tid_copy,
            next_event_id: 1,
            ring: ring,
            capacity: capacity,
            head: 0,
            count: 0,
        };
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.ring.items.len) {
            if (_.ring.items[i] != null) {
                let rec = _.ring.items[i].?;
                rec.deinit(alloc);
                _.ring.items[i] = null;
            }
            i += 1;
        }
        _.ring.deinit();
        freeBytes(alloc, _.tenant_id);
    }

    fn push(
        *_,
        alloc: std.mem.Allocator,
        session_id: []const u8,
        event_type: []const u8,
        data_json: []const u8,
        retry_ms: u64,
    ): u64! {
        const event_id = _.next_event_id;

        let id_buf: [32]u8 = undefined;
        const id_str = std.fmt.bufPrint(id_buf[0..], "{d}", .{event_id}) catch return SseError.OutOfMemory;

        const session_copy = dupeBytes(alloc, session_id)?;
        errdefer freeBytes(alloc, session_copy);

        const type_copy = dupeBytes(alloc, event_type)?;
        errdefer freeBytes(alloc, type_copy);

        const data_copy = dupeBytes(alloc, data_json)?;
        errdefer freeBytes(alloc, data_copy);

        const sse_frame = encodeSseFrame(alloc, SseEvent {
            id: id_str,
            event: event_type,
            data: data_json,
            retry_ms: retry_ms,
        })?;
        errdefer freeBytes(alloc, sse_frame);

        // Evict existing record in ring slot on wraparound.
        if (_.ring.items[_.head] != null) {
            let old = _.ring.items[_.head].?;
            old.deinit(alloc);
            _.ring.items[_.head] = null;
        }

        _.ring.items[_.head] = StoredEventRecord {
            event_id: event_id,
            session_id: session_copy,
            event_type: type_copy,
            data_json: data_copy,
            sse_frame: sse_frame,
        };

        _.head = (_.head + 1) % _.capacity;
        if (_.count < _.capacity) {
            _.count += 1;
        }
        _.next_event_id += 1;

        return event_id;
    }

    fn latestEventId(): u64 {
        if (_.next_event_id <= 1) {
            return 0;
        }
        return _.next_event_id - 1;
    }
}

/// Multi-tenant Pub/Sub Event Bus with isolated per-tenant sequence counters
/// and fixed-capacity `Last-Event-ID` replay ring buffers (zero cross-tenant leakage).
pub struct TenantEventBus {
    alloc: std.mem.Allocator,
    ring_capacity: usize = DEFAULT_RING_CAPACITY,
    default_retry_ms: u64 = 0,
    tenants: ManagedVec<TenantBucket>,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): TenantEventBus {
        return TenantEventBus {
            alloc: alloc,
            ring_capacity: DEFAULT_RING_CAPACITY,
            default_retry_ms: 0,
            tenants: ManagedVec<TenantBucket>.init(alloc),
            active: true,
        };
    }

    pub static fn initWithConfig(
        alloc: std.mem.Allocator,
        ring_capacity: usize,
        default_retry_ms: u64,
    ): TenantEventBus! {
        if (ring_capacity == 0) {
            return SseError.InvalidCapacity;
        }
        return TenantEventBus {
            alloc: alloc,
            ring_capacity: ring_capacity,
            default_retry_ms: default_retry_ms,
            tenants: ManagedVec<TenantBucket>.init(alloc),
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            let i: usize = 0;
            while (i < _.tenants.items.len) {
                _.tenants.items[i].deinit(_.alloc);
                i += 1;
            }
            _.tenants.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    fn findTenantIndex(tenant_id: []const u8): usize? {
        let i: usize = 0;
        while (i < _.tenants.items.len) {
            if (std.mem.eql(u8, _.tenants.items[i].tenant_id, tenant_id)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    pub fn tenantCount(): usize {
        return _.tenants.items.len;
    }

    pub fn tenantBufferedCount(tenant_id: []const u8): usize {
        const idx_opt = _.findTenantIndex(tenant_id);
        if (idx_opt == null) {
            return 0;
        }
        return _.tenants.items[idx_opt.?].count;
    }

    pub fn tenantLatestEventId(tenant_id: []const u8): u64 {
        const idx_opt = _.findTenantIndex(tenant_id);
        if (idx_opt == null) {
            return 0;
        }
        return _.tenants.items[idx_opt.?].latestEventId();
    }

    /// Publishes an event into `tenant_id`'s isolated replay ring buffer.
    /// Returns the strictly monotonic per-tenant `event_id` (starting at 1).
    pub fn publish(
        *_,
        tenant_id: []const u8,
        session_id: []const u8,
        event_type: []const u8,
        data_json: []const u8,
    ): u64! {
        if (tenant_id.len == 0) {
            return SseError.InvalidTenantId;
        }

        const idx_opt = _.findTenantIndex(tenant_id);
        if (idx_opt != null) {
            return _.tenants.items[idx_opt.?].push(_.alloc, session_id, event_type, data_json, _.default_retry_ms);
        }

        let bucket = TenantBucket.init(_.alloc, tenant_id, _.ring_capacity)?;
        errdefer bucket.deinit(_.alloc);

        const event_id = bucket.push(_.alloc, session_id, event_type, data_json, _.default_retry_ms)?;
        _.tenants.push(bucket) catch return SseError.OutOfMemory;
        return event_id;
    }

    /// Convenience helper to publish a typed `AgentEventKind` payload.
    pub fn publishAgentEvent(
        *_,
        tenant_id: []const u8,
        session_id: []const u8,
        kind: AgentEventKind,
        data_json: []const u8,
    ): u64! {
        return _.publish(tenant_id, session_id, agentEventKindToString(kind), data_json);
    }

    /// Returns all buffered events for `tenant_id` with `event_id > last_event_id`.
    /// If `session_id_filter` is non-empty, only events matching that session are included.
    /// Guarantees strict tenant isolation: unknown or evicted tenants return an empty batch.
    pub fn replaySince(
        alloc: std.mem.Allocator,
        tenant_id: []const u8,
        session_id_filter: []const u8,
        last_event_id: u64,
    ): ReplayBatch! {
        let batch = ReplayBatch.init(alloc);
        errdefer batch.deinit();

        const idx_opt = _.findTenantIndex(tenant_id);
        if (idx_opt == null) {
            return batch;
        }

        const bucket = _.tenants.items[idx_opt.?];
        if (bucket.count == 0) {
            return batch;
        }

        const start: usize = if (bucket.count < bucket.capacity) 0 else bucket.head;
        let k: usize = 0;
        while (k < bucket.count) {
            const slot_idx = (start + k) % bucket.capacity;
            if (bucket.ring.items[slot_idx] != null) {
                const rec = bucket.ring.items[slot_idx].?;
                const session_ok = (session_id_filter.len == 0) || std.mem.eql(u8, rec.session_id, session_id_filter);
                if (rec.event_id > last_event_id && session_ok) {
                    const tid_copy = dupeBytes(alloc, bucket.tenant_id)?;
                    errdefer freeBytes(alloc, tid_copy);

                    const sid_copy = dupeBytes(alloc, rec.session_id)?;
                    errdefer freeBytes(alloc, sid_copy);

                    const type_copy = dupeBytes(alloc, rec.event_type)?;
                    errdefer freeBytes(alloc, type_copy);

                    const data_copy = dupeBytes(alloc, rec.data_json)?;
                    errdefer freeBytes(alloc, data_copy);

                    const frame_copy = dupeBytes(alloc, rec.sse_frame)?;
                    errdefer freeBytes(alloc, frame_copy);

                    batch.events.push(ReplayedEvent {
                        event_id: rec.event_id,
                        tenant_id: tid_copy,
                        session_id: sid_copy,
                        event_type: type_copy,
                        data_json: data_copy,
                        sse_frame: frame_copy,
                    }) catch return SseError.OutOfMemory;
                }
            }
            k += 1;
        }

        return batch;
    }

    /// Replays events using a raw HTTP `Last-Event-ID` header value.
    pub fn replaySinceHeader(
        alloc: std.mem.Allocator,
        tenant_id: []const u8,
        session_id_filter: []const u8,
        last_event_id_header: []const u8,
    ): ReplayBatch! {
        const last_id = parseLastEventId(last_event_id_header)?;
        return _.replaySince(alloc, tenant_id, session_id_filter, last_id);
    }

    /// Evicts a tenant and immediately releases all buffered events & SSE frames for that tenant.
    pub fn evictTenant(*_, tenant_id: []const u8): bool {
        const idx_opt = _.findTenantIndex(tenant_id);
        if (idx_opt == null) {
            return false;
        }
        const idx = idx_opt.?;
        _.tenants.items[idx].deinit(_.alloc);
        let _removed = _.tenants.orderedRemove(idx);
        return true;
    }
}
