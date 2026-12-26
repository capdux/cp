// @agent/gateway/agui — AG-UI (Agent-User Interaction) Streaming Protocol & State Sync
// Pure-CP, Zero-FFI, Zero-`unsafe`, Strict-RAII (`~init()` / `deinit()`).
// Implements the standard AG-UI SSE event stream codec (16 event types), strict RFC 8259
// JSON escaping/unescaping, RFC 6902 JSON Patch (`add` / `remove` / `replace`) delta ops,
// and an allocator-injectable `AgUiStateStore` for CapChat / CapCode WUI / CapPage sync.

const std = @import("std");
import { OwnedBytes, OwnedStr, ManagedVec, ManagedStringMap } from "cap:col";

pub const AGUI_PROTOCOL_VERSION: []const u8 = "0.1.0";

pub err AgUiError {
    OutOfMemory,
    InvalidSseFrame,
    UnknownEventType,
    MalformedJson,
    MissingRequiredField,
    InvalidJsonPointer,
    PathNotFound,
    PathAlreadyExists,
    InvalidPatchOp,
}

// ============================================================================
// 1. Standard AG-UI Event Vocabulary & RFC 6902 Patch Op Types
// ============================================================================

pub enum AgUiEventType: u8 {
    RunStarted = 0,
    RunFinished = 1,
    RunError = 2,
    StepStarted = 3,
    StepFinished = 4,
    TextMessageStart = 5,
    TextMessageContent = 6,
    TextMessageEnd = 7,
    ToolCallStart = 8,
    ToolCallArgs = 9,
    ToolCallEnd = 10,
    ToolCallResult = 11,
    StateSnapshot = 12,
    StateDelta = 13,
    HitlApprovalRequest = 14,
    Custom = 15,

    pub fn asWireName(): []const u8 {
        return switch (_) {
            .RunStarted => "RUN_STARTED",
            .RunFinished => "RUN_FINISHED",
            .RunError => "RUN_ERROR",
            .StepStarted => "STEP_STARTED",
            .StepFinished => "STEP_FINISHED",
            .TextMessageStart => "TEXT_MESSAGE_START",
            .TextMessageContent => "TEXT_MESSAGE_CONTENT",
            .TextMessageEnd => "TEXT_MESSAGE_END",
            .ToolCallStart => "TOOL_CALL_START",
            .ToolCallArgs => "TOOL_CALL_ARGS",
            .ToolCallEnd => "TOOL_CALL_END",
            .ToolCallResult => "TOOL_CALL_RESULT",
            .StateSnapshot => "STATE_SNAPSHOT",
            .StateDelta => "STATE_DELTA",
            .HitlApprovalRequest => "HITL_APPROVAL_REQUEST",
            .Custom => "CUSTOM",
        };
    }

    pub static fn fromWireName(wire: []const u8): AgUiEventType? {
        if (std.mem.eql(u8, wire, "RUN_STARTED")) return .RunStarted;
        if (std.mem.eql(u8, wire, "RUN_FINISHED")) return .RunFinished;
        if (std.mem.eql(u8, wire, "RUN_ERROR")) return .RunError;
        if (std.mem.eql(u8, wire, "STEP_STARTED")) return .StepStarted;
        if (std.mem.eql(u8, wire, "STEP_FINISHED")) return .StepFinished;
        if (std.mem.eql(u8, wire, "TEXT_MESSAGE_START")) return .TextMessageStart;
        if (std.mem.eql(u8, wire, "TEXT_MESSAGE_CONTENT")) return .TextMessageContent;
        if (std.mem.eql(u8, wire, "TEXT_MESSAGE_END")) return .TextMessageEnd;
        if (std.mem.eql(u8, wire, "TOOL_CALL_START")) return .ToolCallStart;
        if (std.mem.eql(u8, wire, "TOOL_CALL_ARGS")) return .ToolCallArgs;
        if (std.mem.eql(u8, wire, "TOOL_CALL_END")) return .ToolCallEnd;
        if (std.mem.eql(u8, wire, "TOOL_CALL_RESULT")) return .ToolCallResult;
        if (std.mem.eql(u8, wire, "STATE_SNAPSHOT")) return .StateSnapshot;
        if (std.mem.eql(u8, wire, "STATE_DELTA")) return .StateDelta;
        if (std.mem.eql(u8, wire, "HITL_APPROVAL_REQUEST")) return .HitlApprovalRequest;
        if (std.mem.eql(u8, wire, "CUSTOM")) return .Custom;
        return null;
    }
}

pub enum JsonPatchOpKind: u8 {
    Add = 0,
    Remove = 1,
    Replace = 2,

    pub fn asWireName(): []const u8 {
        return switch (_) {
            .Add => "add",
            .Remove => "remove",
            .Replace => "replace",
        };
    }

    pub static fn fromWireName(wire: []const u8): JsonPatchOpKind? {
        if (std.mem.eql(u8, wire, "add")) return .Add;
        if (std.mem.eql(u8, wire, "remove")) return .Remove;
        if (std.mem.eql(u8, wire, "replace")) return .Replace;
        return null;
    }
}

/// RFC 6902 JSON Patch operation (`add`, `remove`, `replace`).
pub struct JsonPatchOp {
    pub op: JsonPatchOpKind = .Add,
    pub path: OwnedStr,
    pub value_json: OwnedStr,

    pub static fn init(
        alloc: std.mem.Allocator,
        op: JsonPatchOpKind,
        path: []const u8,
        value_json: []const u8,
    ): JsonPatchOp! {
        let p = OwnedStr.fromSlice(alloc, path) catch return AgUiError.OutOfMemory;
        errdefer p.deinit();
        let v = OwnedStr.fromSlice(alloc, value_json) catch return AgUiError.OutOfMemory;
        return JsonPatchOp {
            op: op,
            path: move p,
            value_json: move v,
        };
    }

    pub fn pathSlice(): []const u8 {
        return _.path.asSlice();
    }

    pub fn valueJsonSlice(): []const u8 {
        return _.value_json.asSlice();
    }

    pub fn clone(alloc: std.mem.Allocator): JsonPatchOp! {
        return JsonPatchOp.init(alloc, _.op, _.path.asSlice(), _.value_json.asSlice());
    }

    ~init() {
        _.path.deinit();
        _.value_json.deinit();
    }

    pub fn deinit(*_) {
        _.~init();
    }
}

/// Standard AG-UI streaming event envelope with RAII-owned fields.
pub struct AgUiEvent {
    pub alloc: std.mem.Allocator,
    pub event_type: AgUiEventType = .Custom,
    pub thread_id: OwnedStr,
    pub run_id: OwnedStr,
    pub message_id: OwnedStr,
    pub tool_call_id: OwnedStr,
    pub tool_name: OwnedStr,
    pub delta: OwnedStr,
    pub snapshot_json: OwnedStr,
    pub patch_ops: ManagedVec<JsonPatchOp>,
    pub timestamp_ms: i64 = 0,
    pub error_message: OwnedStr,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator, event_type: AgUiEventType): AgUiEvent {
        return AgUiEvent {
            alloc: alloc,
            event_type: event_type,
            thread_id: OwnedStr.init(alloc),
            run_id: OwnedStr.init(alloc),
            message_id: OwnedStr.init(alloc),
            tool_call_id: OwnedStr.init(alloc),
            tool_name: OwnedStr.init(alloc),
            delta: OwnedStr.init(alloc),
            snapshot_json: OwnedStr.init(alloc),
            patch_ops: ManagedVec<JsonPatchOp>.init(alloc),
            timestamp_ms: 0,
            error_message: OwnedStr.init(alloc),
            active: true,
        };
    }

    pub fn setThreadId(*_, val: []const u8): void! {
        replaceOwned(*_.thread_id, val)?;
    }

    pub fn setRunId(*_, val: []const u8): void! {
        replaceOwned(*_.run_id, val)?;
    }

    pub fn setMessageId(*_, val: []const u8): void! {
        replaceOwned(*_.message_id, val)?;
    }

    pub fn setToolCallId(*_, val: []const u8): void! {
        replaceOwned(*_.tool_call_id, val)?;
    }

    pub fn setToolName(*_, val: []const u8): void! {
        replaceOwned(*_.tool_name, val)?;
    }

    pub fn setDelta(*_, val: []const u8): void! {
        replaceOwned(*_.delta, val)?;
    }

    pub fn setSnapshotJson(*_, val: []const u8): void! {
        replaceOwned(*_.snapshot_json, val)?;
    }

    pub fn setErrorMessage(*_, val: []const u8): void! {
        replaceOwned(*_.error_message, val)?;
    }

    pub fn setTimestampMs(*_, ts_ms: i64) {
        _.timestamp_ms = ts_ms;
    }

    pub fn addPatchOp(*_, op: JsonPatchOpKind, path: []const u8, value_json: []const u8): void! {
        let p = OwnedStr.fromSlice(_.alloc, path) catch return AgUiError.OutOfMemory;
        errdefer p.deinit();
        let v = OwnedStr.fromSlice(_.alloc, value_json) catch return AgUiError.OutOfMemory;
        errdefer v.deinit();
        _.patch_ops.push(JsonPatchOp {
            op: op,
            path: move p,
            value_json: move v,
        }) catch return AgUiError.OutOfMemory;
    }

    pub fn threadId(): []const u8 { return _.thread_id.asSlice(); }
    pub fn runId(): []const u8 { return _.run_id.asSlice(); }
    pub fn messageId(): []const u8 { return _.message_id.asSlice(); }
    pub fn toolCallId(): []const u8 { return _.tool_call_id.asSlice(); }
    pub fn toolName(): []const u8 { return _.tool_name.asSlice(); }
    pub fn deltaText(): []const u8 { return _.delta.asSlice(); }
    pub fn snapshotJson(): []const u8 { return _.snapshot_json.asSlice(); }
    pub fn errorMessage(): []const u8 { return _.error_message.asSlice(); }
    pub fn patchCount(): usize { return _.patch_ops.items.len; }

    ~init() {
        if (_.active) {
            let i: usize = 0;
            while (i < _.patch_ops.items.len) : (i += 1) {
                _.patch_ops.items[i].deinit();
            }
            _.patch_ops.deinit();
            _.thread_id.deinit();
            _.run_id.deinit();
            _.message_id.deinit();
            _.tool_call_id.deinit();
            _.tool_name.deinit();
            _.delta.deinit();
            _.snapshot_json.deinit();
            _.error_message.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }
}

// ============================================================================
// 2. Internal Strict JSON Escaping, Scanning & Unescaping Helpers
// ============================================================================

fn replaceOwned(dst: *OwnedStr, src: []const u8): void! {
    dst.clearRetainingCapacity();
    if (src.len > 0) {
        dst.appendSlice(src) catch return AgUiError.OutOfMemory;
    }
}

fn appendRaw(out: *OwnedBytes, src: []const u8): void! {
    if (src.len > 0) {
        out.appendSlice(src) catch return AgUiError.OutOfMemory;
    }
}

fn appendByte(out: *OwnedBytes, b: u8): void! {
    out.appendByte(b) catch return AgUiError.OutOfMemory;
}

fn appendI64(out: *OwnedBytes, val: i64): void! {
    let buf: [32]u8 = undefined;
    const text = std.fmt.bufPrint(&buf, "{d}", .{val}) catch return AgUiError.OutOfMemory;
    appendRaw(out, text)?;
}

fn hexDigitLower(v: u8): u8 {
    if (v < 10) return '0' + v;
    return 'a' + (v - 10);
}

fn parseHexNibble(ch: u8): u8? {
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
    return null;
}

fn parseHex4(src: []const u8): u16? {
    if (src.len < 4) return null;
    const n0 = parseHexNibble(src[0]) orelse return null;
    const n1 = parseHexNibble(src[1]) orelse return null;
    const n2 = parseHexNibble(src[2]) orelse return null;
    const n3 = parseHexNibble(src[3]) orelse return null;
    return ((n0 as u16) << 12) | ((n1 as u16) << 8) | ((n2 as u16) << 4) | (n3 as u16);
}

fn appendUtf8Codepoint(out: *OwnedBytes, cp: u21): void! {
    let tmp: [4]u8 = undefined;
    const n = std.unicode.utf8Encode(cp, &tmp) catch return AgUiError.MalformedJson;
    appendRaw(out, tmp[0..n])?;
}

fn appendJsonQuotedString(out: *OwnedBytes, s: []const u8): void! {
    appendByte(out, '"')?;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        switch (c) {
            '"' => appendRaw(out, "\\\"")?,
            '\\' => appendRaw(out, "\\\\")?,
            0x08 => appendRaw(out, "\\b")?,
            0x0C => appendRaw(out, "\\f")?,
            '\n' => appendRaw(out, "\\n")?,
            '\r' => appendRaw(out, "\\r")?,
            '\t' => appendRaw(out, "\\t")?,
            else => {
                if (c < 0x20) {
                    let esc: [6]u8 = ['\\', 'u', '0', '0', hexDigitLower(c >> 4), hexDigitLower(c & 0x0f)];
                    appendRaw(out, esc[0..])?;
                } else {
                    appendByte(out, c)?;
                }
            },
        }
    }
    appendByte(out, '"')?;
}

fn appendJsonStringField(out: *OwnedBytes, key: []const u8, val: []const u8): void! {
    appendByte(out, ',')?;
    appendJsonQuotedString(out, key)?;
    appendByte(out, ':')?;
    appendJsonQuotedString(out, val)?;
}

fn skipWs(src: []const u8, pos: *usize) {
    while (pos.* < src.len) {
        const c = src[pos.*];
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            pos.* += 1;
        } else {
            break;
        }
    }
}

fn parseJsonStringInto(src: []const u8, pos: *usize, dst: *OwnedStr): void! {
    skipWs(src, pos);
    if (pos.* >= src.len || src[pos.*] != '"') {
        return AgUiError.MalformedJson;
    }
    pos.* += 1;
    dst.clearRetainingCapacity();

    while (pos.* < src.len) {
        const c = src[pos.*];
        if (c == '"') {
            pos.* += 1;
            return;
        }
        if (c == '\\') {
            pos.* += 1;
            if (pos.* >= src.len) return AgUiError.MalformedJson;
            const esc = src[pos.*];
            pos.* += 1;
            switch (esc) {
                '"' => appendByte(dst, '"')?,
                '\\' => appendByte(dst, '\\')?,
                '/' => appendByte(dst, '/')?,
                'b' => appendByte(dst, 0x08)?,
                'f' => appendByte(dst, 0x0C)?,
                'n' => appendByte(dst, '\n')?,
                'r' => appendByte(dst, '\r')?,
                't' => appendByte(dst, '\t')?,
                'u' => {
                    if (pos.* + 4 > src.len) return AgUiError.MalformedJson;
                    const hi = parseHex4(src[pos.* .. pos.* + 4]) orelse return AgUiError.MalformedJson;
                    pos.* += 4;
                    if (hi >= 0xD800 && hi <= 0xDBFF) {
                        if (pos.* + 6 <= src.len && src[pos.*] == '\\' && src[pos.* + 1] == 'u') {
                            const lo = parseHex4(src[pos.* + 2 .. pos.* + 6]) orelse return AgUiError.MalformedJson;
                            if (lo >= 0xDC00 && lo <= 0xDFFF) {
                                pos.* += 6;
                                const combined: u21 = 0x10000 + ((((hi - 0xD800) as u21) << 10) | ((lo - 0xDC00) as u21));
                                appendUtf8Codepoint(dst, combined)?;
                            } else {
                                return AgUiError.MalformedJson;
                            }
                        } else {
                            return AgUiError.MalformedJson;
                        }
                    } else if (hi >= 0xDC00 && hi <= 0xDFFF) {
                        return AgUiError.MalformedJson;
                    } else {
                        appendUtf8Codepoint(dst, hi as u21)?;
                    }
                },
                else => return AgUiError.MalformedJson,
            }
        } else {
            if (c < 0x20) return AgUiError.MalformedJson;
            appendByte(dst, c)?;
            pos.* += 1;
        }
    }
    return AgUiError.MalformedJson;
}

/// Scans a single JSON value (string, number, object, array, true/false/null) and returns
/// its exact raw slice `[start..end]`, advancing `pos` past the value.
fn scanRawJsonValue(src: []const u8, pos: *usize, depth: usize): ([]const u8)! {
    if (depth > 64) return AgUiError.MalformedJson;
    skipWs(src, pos);
    if (pos.* >= src.len) return AgUiError.MalformedJson;

    const start = pos.*;
    const c = src[pos.*];
    if (c == '"') {
        pos.* += 1;
        while (pos.* < src.len) {
            const ch = src[pos.*];
            if (ch == '"') {
                pos.* += 1;
                return src[start..pos.*];
            }
            if (ch == '\\') {
                pos.* += 1;
                if (pos.* >= src.len) return AgUiError.MalformedJson;
                if (src[pos.*] == 'u') {
                    if (pos.* + 5 > src.len) return AgUiError.MalformedJson;
                    * = parseHex4(src[pos.* + 1 .. pos.* + 5]) orelse return AgUiError.MalformedJson;
                    pos.* += 5;
                } else {
                    pos.* += 1;
                }
            } else if (ch < 0x20) {
                return AgUiError.MalformedJson;
            } else {
                pos.* += 1;
            }
        }
        return AgUiError.MalformedJson;
    }

    if (c == '{') {
        pos.* += 1;
        skipWs(src, pos);
        if (pos.* < src.len && src[pos.*] == '}') {
            pos.* += 1;
            return src[start..pos.*];
        }
        while (pos.* < src.len) {
            * = scanRawJsonValue(src, pos, depth + 1)?;
            skipWs(src, pos);
            if (pos.* >= src.len || src[pos.*] != ':') return AgUiError.MalformedJson;
            pos.* += 1;
            * = scanRawJsonValue(src, pos, depth + 1)?;
            skipWs(src, pos);
            if (pos.* >= src.len) return AgUiError.MalformedJson;
            if (src[pos.*] == '}') {
                pos.* += 1;
                return src[start..pos.*];
            }
            if (src[pos.*] != ',') return AgUiError.MalformedJson;
            pos.* += 1;
        }
        return AgUiError.MalformedJson;
    }

    if (c == '[') {
        pos.* += 1;
        skipWs(src, pos);
        if (pos.* < src.len && src[pos.*] == ']') {
            pos.* += 1;
            return src[start..pos.*];
        }
        while (pos.* < src.len) {
            * = scanRawJsonValue(src, pos, depth + 1)?;
            skipWs(src, pos);
            if (pos.* >= src.len) return AgUiError.MalformedJson;
            if (src[pos.*] == ']') {
                pos.* += 1;
                return src[start..pos.*];
            }
            if (src[pos.*] != ',') return AgUiError.MalformedJson;
            pos.* += 1;
        }
        return AgUiError.MalformedJson;
    }

    if (c == 't') {
        if (pos.* + 4 <= src.len && std.mem.eql(u8, src[pos.* .. pos.* + 4], "true")) {
            pos.* += 4;
            return src[start..pos.*];
        }
        return AgUiError.MalformedJson;
    }
    if (c == 'f') {
        if (pos.* + 5 <= src.len && std.mem.eql(u8, src[pos.* .. pos.* + 5], "false")) {
            pos.* += 5;
            return src[start..pos.*];
        }
        return AgUiError.MalformedJson;
    }
    if (c == 'n') {
        if (pos.* + 4 <= src.len && std.mem.eql(u8, src[pos.* .. pos.* + 4], "null")) {
            pos.* += 4;
            return src[start..pos.*];
        }
        return AgUiError.MalformedJson;
    }

    // Number: optional '-', digits, optional fractional/exponent parts
    if (c == '-' || (c >= '0' && c <= '9')) {
        if (c == '-') pos.* += 1;
        if (pos.* >= src.len || src[pos.*] < '0' || src[pos.*] > '9') {
            return AgUiError.MalformedJson;
        }
        while (pos.* < src.len && src[pos.*] >= '0' && src[pos.*] <= '9') : (pos.* += 1) {}
        if (pos.* < src.len && src[pos.*] == '.') {
            pos.* += 1;
            if (pos.* >= src.len || src[pos.*] < '0' || src[pos.*] > '9') {
                return AgUiError.MalformedJson;
            }
            while (pos.* < src.len && src[pos.*] >= '0' && src[pos.*] <= '9') : (pos.* += 1) {}
        }
        if (pos.* < src.len && (src[pos.*] == 'e' || src[pos.*] == 'E')) {
            pos.* += 1;
            if (pos.* < src.len && (src[pos.*] == '+' || src[pos.*] == '-')) pos.* += 1;
            if (pos.* >= src.len || src[pos.*] < '0' || src[pos.*] > '9') {
                return AgUiError.MalformedJson;
            }
            while (pos.* < src.len && src[pos.*] >= '0' && src[pos.*] <= '9') : (pos.* += 1) {}
        }
        return src[start..pos.*];
    }

    return AgUiError.MalformedJson;
}

fn validateJsonValueSlice(raw: []const u8): ([]const u8)! {
    const trimmed = std.mem.trim(u8, raw, " \t\r\n");
    if (trimmed.len == 0) return AgUiError.MalformedJson;
    let pos: usize = 0;
    const scanned = scanRawJsonValue(trimmed, *pos, 0)?;
    skipWs(trimmed, *pos);
    if (pos != trimmed.len) return AgUiError.MalformedJson;
    return scanned;
}

fn parsePatchOpsArray(alloc: std.mem.Allocator, src: []const u8, pos: *usize, event: *AgUiEvent): void! {
    skipWs(src, pos);
    if (pos.* >= src.len || src[pos.*] != '[') return AgUiError.MalformedJson;
    pos.* += 1;
    skipWs(src, pos);
    if (pos.* < src.len && src[pos.*] == ']') {
        pos.* += 1;
        return;
    }

    let key_buf = OwnedStr.init(alloc);
    defer key_buf.deinit();
    let op_str = OwnedStr.init(alloc);
    defer op_str.deinit();
    let path_str = OwnedStr.init(alloc);
    defer path_str.deinit();

    while (pos.* < src.len) {
        skipWs(src, pos);
        if (pos.* >= src.len || src[pos.*] != '{') return AgUiError.MalformedJson;
        pos.* += 1;

        op_str.clearRetainingCapacity();
        path_str.clearRetainingCapacity();
        let val_slice: []const u8 = "";
        let has_op = false;
        let has_path = false;
        let has_val = false;

        skipWs(src, pos);
        if (pos.* < src.len && src[pos.*] == '}') {
            pos.* += 1;
            return AgUiError.InvalidPatchOp;
        }

        while (pos.* < src.len) {
            parseJsonStringInto(src, pos, *key_buf)?;
            skipWs(src, pos);
            if (pos.* >= src.len || src[pos.*] != ':') return AgUiError.MalformedJson;
            pos.* += 1;
            skipWs(src, pos);

            const k = key_buf.asSlice();
            if (std.mem.eql(u8, k, "op")) {
                parseJsonStringInto(src, pos, *op_str)?;
                has_op = true;
            } else if (std.mem.eql(u8, k, "path")) {
                parseJsonStringInto(src, pos, *path_str)?;
                has_path = true;
            } else if (std.mem.eql(u8, k, "value")) {
                val_slice = scanRawJsonValue(src, pos, 0)?;
                has_val = true;
            } else {
                * = scanRawJsonValue(src, pos, 0)?;
            }

            skipWs(src, pos);
            if (pos.* >= src.len) return AgUiError.MalformedJson;
            if (src[pos.*] == '}') {
                pos.* += 1;
                break;
            }
            if (src[pos.*] != ',') return AgUiError.MalformedJson;
            pos.* += 1;
        }

        if (!has_op || !has_path) return AgUiError.InvalidPatchOp;
        const op_kind = JsonPatchOpKind.fromWireName(op_str.asSlice()) orelse return AgUiError.InvalidPatchOp;
        if (op_kind != .Remove && !has_val) return AgUiError.InvalidPatchOp;

        event.addPatchOp(op_kind, path_str.asSlice(), if (has_val) val_slice else "")?;

        skipWs(src, pos);
        if (pos.* >= src.len) return AgUiError.MalformedJson;
        if (src[pos.*] == ']') {
            pos.* += 1;
            return;
        }
        if (src[pos.*] != ',') return AgUiError.MalformedJson;
        pos.* += 1;
    }
    return AgUiError.MalformedJson;
}

// ============================================================================
// 3. AG-UI SSE Frame Encoder & Decoder
// ============================================================================

/// Encodes an `AgUiEvent` into a standard SSE wire frame:
///   `event: <WIRE_NAME>\ndata: <JSON>\n\n`
/// with strict RFC 8259 JSON string escaping.
pub fn encodeAgUiSseFrame(alloc: std.mem.Allocator, event: AgUiEvent): OwnedBytes! {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();

    const wire_name = event.event_type.asWireName();
    appendRaw(*out, "event: ")?;
    appendRaw(*out, wire_name)?;
    appendRaw(*out, "\ndata: {\"type\":")?;
    appendJsonQuotedString(*out, wire_name)?;

    if (event.thread_id.length() > 0) {
        appendJsonStringField(*out, "thread_id", event.thread_id.asSlice())?;
    }
    if (event.run_id.length() > 0) {
        appendJsonStringField(*out, "run_id", event.run_id.asSlice())?;
    }
    if (event.message_id.length() > 0) {
        appendJsonStringField(*out, "message_id", event.message_id.asSlice())?;
    }
    if (event.tool_call_id.length() > 0) {
        appendJsonStringField(*out, "tool_call_id", event.tool_call_id.asSlice())?;
    }
    if (event.tool_name.length() > 0) {
        appendJsonStringField(*out, "tool_name", event.tool_name.asSlice())?;
    }
    if (event.delta.length() > 0) {
        appendJsonStringField(*out, "delta", event.delta.asSlice())?;
    }
    if (event.snapshot_json.length() > 0) {
        const valid_snap = validateJsonValueSlice(event.snapshot_json.asSlice())?;
        appendRaw(*out, ",\"snapshot\":")?;
        appendRaw(*out, valid_snap)?;
    }
    if (event.patch_ops.items.len > 0) {
        // Use AG-UI standard `"delta":[...]` when delta string is absent, or `"patch":[...]` otherwise.
        if (event.delta.length() == 0 && event.event_type == .StateDelta) {
            appendRaw(*out, ",\"delta\":[")?;
        } else {
            appendRaw(*out, ",\"patch\":[")?;
        }
        let i: usize = 0;
        while (i < event.patch_ops.items.len) : (i += 1) {
            if (i > 0) appendByte(*out, ',')?;
            const op_item = event.patch_ops.items[i];
            appendRaw(*out, "{\"op\":")?;
            appendJsonQuotedString(*out, op_item.op.asWireName())?;
            appendRaw(*out, ",\"path\":")?;
            appendJsonQuotedString(*out, op_item.path.asSlice())?;
            if (op_item.op != .Remove) {
                const valid_val = validateJsonValueSlice(op_item.value_json.asSlice())?;
                appendRaw(*out, ",\"value\":")?;
                appendRaw(*out, valid_val)?;
            }
            appendByte(*out, '}')?;
        }
        appendByte(*out, ']')?;
    }
    if (event.error_message.length() > 0) {
        appendJsonStringField(*out, "error_message", event.error_message.asSlice())?;
    }

    appendRaw(*out, ",\"timestamp_ms\":")?;
    appendI64(*out, event.timestamp_ms)?;
    appendRaw(*out, "}\n\n")?;
    return out;
}

/// Decodes a standard AG-UI SSE wire frame (`event: ...\ndata: {...}\n\n`) back into
/// an owned `AgUiEvent` with strict JSON unescaping and RFC 6902 patch array parsing.
pub fn decodeAgUiSseFrame(alloc: std.mem.Allocator, frame: []const u8): AgUiEvent! {
    let header_event_type: AgUiEventType? = null;
    let data_buf = OwnedBytes.init(alloc);
    defer data_buf.deinit();
    let has_data = false;

    let cursor: usize = 0;
    while (cursor < frame.len) {
        let line_end = cursor;
        while (line_end < frame.len && frame[line_end] != '\n') : (line_end += 1) {}
        let line = frame[cursor..line_end];
        if (line.len > 0 && line[line.len - 1] == '\r') {
            line = line[0 .. line.len - 1];
        }
        cursor = if (line_end < frame.len) (line_end + 1) else line_end;

        if (line.len == 0) continue;
        if (line[0] == ':') continue;

        if (std.mem.startsWith(u8, line, "event:")) {
            const val = std.mem.trim(u8, line[6..], " \t");
            if (ev_ty := AgUiEventType.fromWireName(val)) {
                header_event_type = ev_ty;
            } else {
                return AgUiError.UnknownEventType;
            }
        } else if (std.mem.startsWith(u8, line, "data:")) {
            let val = line[5..];
            if (val.len > 0 && val[0] == ' ') {
                val = val[1..];
            }
            if (has_data) {
                appendByte(*data_buf, '\n')?;
            }
            appendRaw(*data_buf, val)?;
            has_data = true;
        }
    }

    if (!has_data) return AgUiError.InvalidSseFrame;

    const json_src = std.mem.trim(u8, data_buf.asSlice(), " \t\r\n");
    if (json_src.len < 2 || json_src[0] != '{') return AgUiError.MalformedJson;

    let pos: usize = 1;
    skipWs(json_src, *pos);

    let ev = AgUiEvent.init(alloc, header_event_type orelse .Custom);
    errdefer ev.deinit();

    let key_buf = OwnedStr.init(alloc);
    defer key_buf.deinit();
    let tmp_str = OwnedStr.init(alloc);
    defer tmp_str.deinit();

    let json_event_type: AgUiEventType? = null;

    if (pos < json_src.len && json_src[pos] == '}') {
        pos += 1;
    } else {
        while (pos < json_src.len) {
            parseJsonStringInto(json_src, *pos, *key_buf)?;
            skipWs(json_src, *pos);
            if (pos >= json_src.len || json_src[pos] != ':') return AgUiError.MalformedJson;
            pos += 1;
            skipWs(json_src, *pos);
            if (pos >= json_src.len) return AgUiError.MalformedJson;

            const key = key_buf.asSlice();
            if (std.mem.eql(u8, key, "type")) {
                parseJsonStringInto(json_src, *pos, *tmp_str)?;
                if (parsed_ty := AgUiEventType.fromWireName(tmp_str.asSlice())) {
                    json_event_type = parsed_ty;
                } else {
                    return AgUiError.UnknownEventType;
                }
            } else if (std.mem.eql(u8, key, "thread_id") || std.mem.eql(u8, key, "threadId")) {
                parseJsonStringInto(json_src, *pos, *ev.thread_id)?;
            } else if (std.mem.eql(u8, key, "run_id") || std.mem.eql(u8, key, "runId")) {
                parseJsonStringInto(json_src, *pos, *ev.run_id)?;
            } else if (std.mem.eql(u8, key, "message_id") || std.mem.eql(u8, key, "messageId")) {
                parseJsonStringInto(json_src, *pos, *ev.message_id)?;
            } else if (std.mem.eql(u8, key, "tool_call_id") || std.mem.eql(u8, key, "toolCallId")) {
                parseJsonStringInto(json_src, *pos, *ev.tool_call_id)?;
            } else if (std.mem.eql(u8, key, "tool_name") || std.mem.eql(u8, key, "toolName")) {
                parseJsonStringInto(json_src, *pos, *ev.tool_name)?;
            } else if (std.mem.eql(u8, key, "delta")) {
                if (json_src[pos] == '[') {
                    parsePatchOpsArray(alloc, json_src, *pos, *ev)?;
                } else if (json_src[pos] == '"') {
                    parseJsonStringInto(json_src, *pos, *ev.delta)?;
                } else {
                    return AgUiError.MalformedJson;
                }
            } else if (std.mem.eql(u8, key, "patch") || std.mem.eql(u8, key, "patch_ops")) {
                parsePatchOpsArray(alloc, json_src, *pos, *ev)?;
            } else if (std.mem.eql(u8, key, "snapshot") || std.mem.eql(u8, key, "snapshot_json")) {
                const raw_snap = scanRawJsonValue(json_src, *pos, 0)?;
                ev.setSnapshotJson(raw_snap)?;
            } else if (std.mem.eql(u8, key, "error_message") || std.mem.eql(u8, key, "errorMessage")) {
                parseJsonStringInto(json_src, *pos, *ev.error_message)?;
            } else if (std.mem.eql(u8, key, "timestamp_ms") || std.mem.eql(u8, key, "timestamp")) {
                const raw_num = scanRawJsonValue(json_src, *pos, 0)?;
                ev.timestamp_ms = std.fmt.parseInt(i64, raw_num, 10) catch return AgUiError.MalformedJson;
            } else {
                * = scanRawJsonValue(json_src, *pos, 0)?;
            }

            skipWs(json_src, *pos);
            if (pos >= json_src.len) return AgUiError.MalformedJson;
            if (json_src[pos] == '}') {
                pos += 1;
                break;
            }
            if (json_src[pos] != ',') return AgUiError.MalformedJson;
            pos += 1;
        }
    }

    skipWs(json_src, *pos);
    if (pos != json_src.len) return AgUiError.MalformedJson;

    if (hdr := header_event_type) {
        if (jty := json_event_type) {
            if (hdr != jty) return AgUiError.InvalidSseFrame;
        }
        ev.event_type = hdr;
    } else if (jty := json_event_type) {
        ev.event_type = jty;
    } else {
        return AgUiError.MissingRequiredField;
    }

    return ev;
}

// ============================================================================
// 4. AgUiStateStore (JSON-Pointer KV Store + RFC 6902 Delta / Snapshot Sync)
// ============================================================================

fn validateJsonPointer(path: []const u8): void! {
    if (path.len < 2 || path[0] != '/') {
        return AgUiError.InvalidJsonPointer;
    }
    let i: usize = 1;
    while (i < path.len) : (i += 1) {
        if (path[i] == '~') {
            if (i + 1 >= path.len) return AgUiError.InvalidJsonPointer;
            const nxt = path[i + 1];
            if (nxt != '0' && nxt != '1') return AgUiError.InvalidJsonPointer;
            i += 1;
        }
    }
}

struct StoredStateEntry {
    path: OwnedStr,
    value_json: OwnedStr,
    present: bool = true,

    fn deinit(*_) {
        _.path.deinit();
        _.value_json.deinit();
        _.present = false;
    }
}

/// Shared JSON-Pointer state store for AG-UI frontends (CapChat / CapCode WUI / CapPage).
/// Supports applying/emitting RFC 6902 `StateDelta` patches and serializing deterministic
/// `StateSnapshot` JSON payloads with zero manual heap management.
pub struct AgUiStateStore {
    alloc: std.mem.Allocator,
    entries: ManagedVec<StoredStateEntry>,
    index: ManagedStringMap<usize>,
    live_count: usize = 0,
    rev: u64 = 0,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): AgUiStateStore {
        return AgUiStateStore {
            alloc: alloc,
            entries: ManagedVec<StoredStateEntry>.init(alloc),
            index: ManagedStringMap<usize>.init(alloc),
            live_count: 0,
            rev: 0,
            active: true,
        };
    }

    pub fn count(): usize {
        return _.live_count;
    }

    pub fn version(): u64 {
        return _.rev;
    }

    pub fn contains(path: []const u8): bool {
        return _.index.contains(path);
    }

    pub fn get(path: []const u8): ([]const u8)? {
        if (idx := _.index.get(path)) {
            if (idx < _.entries.items.len && _.entries.items[idx].present) {
                return _.entries.items[idx].value_json.asSlice();
            }
        }
        return null;
    }

    /// Sets a JSON-Pointer path to `value_json`, returning the RFC 6902 `JsonPatchOp`
    /// (`Add` if newly inserted, `Replace` if updated) for immediate `StateDelta` emission.
    pub fn set(*_, alloc: std.mem.Allocator, path: []const u8, value_json: []const u8): JsonPatchOp! {
        validateJsonPointer(path)?;
        const valid_val = validateJsonValueSlice(value_json)?;

        if (idx := _.index.get(path)) {
            replaceOwned(*_.entries.items[idx].value_json, valid_val)?;
            _.rev += 1;
            return JsonPatchOp.init(alloc, .Replace, path, valid_val);
        }

        let p = OwnedStr.fromSlice(_.alloc, path) catch return AgUiError.OutOfMemory;
        errdefer p.deinit();
        let v = OwnedStr.fromSlice(_.alloc, valid_val) catch return AgUiError.OutOfMemory;
        errdefer v.deinit();

        const new_idx = _.entries.items.len;
        _.entries.push(StoredStateEntry {
            path: move p,
            value_json: move v,
            present: true,
        }) catch return AgUiError.OutOfMemory;

        _.index.put(path, new_idx) catch {
            _.entries.items[new_idx].deinit();
            * = _.entries.pop();
            return AgUiError.OutOfMemory;
        };

        _.live_count += 1;
        _.rev += 1;
        return JsonPatchOp.init(alloc, .Add, path, valid_val);
    }

    /// Removes a JSON-Pointer path and returns the corresponding RFC 6902 `Remove` op.
    pub fn removePath(*_, alloc: std.mem.Allocator, path: []const u8): JsonPatchOp! {
        validateJsonPointer(path)?;
        if (idx := _.index.fetchRemove(path)) {
            _.entries.items[idx].deinit();
            _.live_count -= 1;
            _.rev += 1;
            return JsonPatchOp.init(alloc, .Remove, path, "");
        }
        return AgUiError.PathNotFound;
    }

    /// Applies a single RFC 6902 `JsonPatchOp` (`add`, `replace`, `remove`) to the store.
    pub fn applyPatch(*_, op_item: JsonPatchOp): void! {
        const path = op_item.path.asSlice();
        validateJsonPointer(path)?;

        switch (op_item.op) {
            .Add => {
                const valid_val = validateJsonValueSlice(op_item.value_json.asSlice())?;
                if (idx := _.index.get(path)) {
                    replaceOwned(*_.entries.items[idx].value_json, valid_val)?;
                } else {
                    let p = OwnedStr.fromSlice(_.alloc, path) catch return AgUiError.OutOfMemory;
                    errdefer p.deinit();
                    let v = OwnedStr.fromSlice(_.alloc, valid_val) catch return AgUiError.OutOfMemory;
                    errdefer v.deinit();
                    const new_idx = _.entries.items.len;
                    _.entries.push(StoredStateEntry {
                        path: move p,
                        value_json: move v,
                        present: true,
                    }) catch return AgUiError.OutOfMemory;
                    _.index.put(path, new_idx) catch {
                        _.entries.items[new_idx].deinit();
                        * = _.entries.pop();
                        return AgUiError.OutOfMemory;
                    };
                    _.live_count += 1;
                }
                _.rev += 1;
            },
            .Replace => {
                const valid_val = validateJsonValueSlice(op_item.value_json.asSlice())?;
                if (idx := _.index.get(path)) {
                    replaceOwned(*_.entries.items[idx].value_json, valid_val)?;
                    _.rev += 1;
                } else {
                    return AgUiError.PathNotFound;
                }
            },
            .Remove => {
                if (idx := _.index.fetchRemove(path)) {
                    _.entries.items[idx].deinit();
                    _.live_count -= 1;
                    _.rev += 1;
                } else {
                    return AgUiError.PathNotFound;
                }
            },
        }
    }

    /// Applies all RFC 6902 patch ops from a `StateDelta` event, returning the count applied.
    pub fn applyDeltaEvent(*_, event: AgUiEvent): usize! {
        if (event.event_type != .StateDelta) {
            return AgUiError.InvalidPatchOp;
        }
        let applied: usize = 0;
        let i: usize = 0;
        while (i < event.patch_ops.items.len) : (i += 1) {
            _.applyPatch(event.patch_ops.items[i])?;
            applied += 1;
        }
        return applied;
    }

    /// Serializes the full store state into a deterministic, path-sorted JSON object string.
    pub fn toSnapshotJson(alloc: std.mem.Allocator): OwnedBytes! {
        let order = ManagedVec<usize>.init(alloc);
        defer order.deinit();

        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (_.entries.items[i].present) {
                order.push(i) catch return AgUiError.OutOfMemory;
            }
        }

        // Insertion sort by JSON-Pointer path for deterministic snapshot output.
        let s: usize = 1;
        while (s < order.items.len) : (s += 1) {
            const cur = order.items[s];
            const cur_path = _.entries.items[cur].path.asSlice();
            let j = s;
            while (j > 0 && std.mem.order(u8, cur_path, _.entries.items[order.items[j - 1]].path.asSlice()) == .lt) {
                order.items[j] = order.items[j - 1];
                j -= 1;
            }
            order.items[j] = cur;
        }

        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();
        appendByte(*out, '{')?;
        let k: usize = 0;
        while (k < order.items.len) : (k += 1) {
            if (k > 0) appendByte(*out, ',')?;
            const entry = _.entries.items[order.items[k]];
            appendJsonQuotedString(*out, entry.path.asSlice())?;
            appendByte(*out, ':')?;
            appendRaw(*out, entry.value_json.asSlice())?;
        }
        appendByte(*out, '}')?;
        return out;
    }

    /// Builds a ready-to-stream `AgUiEventType.StateSnapshot` event from current store state.
    pub fn buildSnapshotEvent(
        alloc: std.mem.Allocator,
        thread_id: []const u8,
        run_id: []const u8,
        timestamp_ms: i64,
    ): AgUiEvent! {
        let snap = _.toSnapshotJson(alloc)?;
        defer snap.deinit();
        let ev = AgUiEvent.init(alloc, .StateSnapshot);
        errdefer ev.deinit();
        ev.setThreadId(thread_id)?;
        ev.setRunId(run_id)?;
        ev.setSnapshotJson(snap.asSlice())?;
        ev.setTimestampMs(timestamp_ms);
        return ev;
    }

    ~init() {
        if (_.active) {
            _.index.deinit();
            let i: usize = 0;
            while (i < _.entries.items.len) : (i += 1) {
                _.entries.items[i].deinit();
            }
            _.entries.deinit();
            _.live_count = 0;
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }
}
