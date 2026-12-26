// Origin: _ref/orca/src/main/acp/acp-dialects/acp-dialect.ts & src/main/acp/protocol/ (stablyai/orca MIT, absorbed 2026-12-27)
// @agent/acp/protocol — Pure-CP, Zero-FFI, Strict-RAII Agent Client Protocol (ACP)
// JSON-RPC 2.0 NDJSON wire codec, dialect/method/update vocabularies, and context/quota structs.

const std = @import("std");
import { OwnedBytes, OwnedStr } from "cap:col";

pub const ACP_JSONRPC_VERSION: []const u8 = "2.0";

pub err AcpError {
    OutOfMemory,
    InvalidJsonRpc,
    UnknownMethod,
    MissingField,
    SessionInOtherFolder,
    RateLimited,
    ProviderFailure,
    InvalidState,
}

// ============================================================================
// 1. ACP Dialect, Method, Stop Reason & Update Vocabularies
// ============================================================================

fn eqIgnoreCaseAscii(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        const ca = if (a[i] >= 'A' && a[i] <= 'Z') a[i] + 32 else a[i];
        const cb = if (b[i] >= 'A' && b[i] <= 'Z') b[i] + 32 else b[i];
        if (ca != cb) return false;
    }
    return true;
}

pub enum AcpDialectKind: u8 {
    Generic = 0,
    CapCode = 1,
    ClaudeCode = 2,
    Antigravity = 3,
    OpenCode = 4,
    Codex = 5,

    pub fn asName(): []const u8 {
        return switch (_) {
            .Generic => "generic",
            .CapCode => "capcode",
            .ClaudeCode => "claude-code",
            .Antigravity => "antigravity",
            .OpenCode => "opencode",
            .Codex => "codex",
        };
    }

    pub static fn fromName(raw_name: []const u8): AcpDialectKind? {
        if (eqIgnoreCaseAscii(raw_name, "generic")) return .Generic;
        if (eqIgnoreCaseAscii(raw_name, "capcode") || eqIgnoreCaseAscii(raw_name, "cap-code") || eqIgnoreCaseAscii(raw_name, "cap_code")) return .CapCode;
        if (eqIgnoreCaseAscii(raw_name, "claude-code") || eqIgnoreCaseAscii(raw_name, "claude_code") || eqIgnoreCaseAscii(raw_name, "claudecode") || eqIgnoreCaseAscii(raw_name, "claude")) return .ClaudeCode;
        if (eqIgnoreCaseAscii(raw_name, "antigravity") || eqIgnoreCaseAscii(raw_name, "agy")) return .Antigravity;
        if (eqIgnoreCaseAscii(raw_name, "opencode") || eqIgnoreCaseAscii(raw_name, "open-code") || eqIgnoreCaseAscii(raw_name, "open_code")) return .OpenCode;
        if (eqIgnoreCaseAscii(raw_name, "codex")) return .Codex;
        return null;
    }
}

pub enum AcpMethod: u8 {
    Initialize = 0,
    SessionNew = 1,
    SessionLoad = 2,
    SessionPrompt = 3,
    SessionCancel = 4,
    SessionUpdate = 5,
    SessionRequestPermission = 6,
    ElicitationComplete = 7,
    Unknown = 8,

    pub fn asWireName(): []const u8 {
        return switch (_) {
            .Initialize => "initialize",
            .SessionNew => "session/new",
            .SessionLoad => "session/load",
            .SessionPrompt => "session/prompt",
            .SessionCancel => "session/cancel",
            .SessionUpdate => "session/update",
            .SessionRequestPermission => "session/request_permission",
            .ElicitationComplete => "elicitation/complete",
            .Unknown => "unknown",
        };
    }

    pub static fn fromWireName(wire: []const u8): AcpMethod {
        if (std.mem.eql(u8, wire, "initialize")) return .Initialize;
        if (std.mem.eql(u8, wire, "session/new")) return .SessionNew;
        if (std.mem.eql(u8, wire, "session/load")) return .SessionLoad;
        if (std.mem.eql(u8, wire, "session/prompt")) return .SessionPrompt;
        if (std.mem.eql(u8, wire, "session/cancel")) return .SessionCancel;
        if (std.mem.eql(u8, wire, "session/update")) return .SessionUpdate;
        if (std.mem.eql(u8, wire, "session/request_permission")) return .SessionRequestPermission;
        if (std.mem.eql(u8, wire, "elicitation/complete")) return .ElicitationComplete;
        return .Unknown;
    }

    pub fn isKnown(): bool {
        return _ != .Unknown;
    }
}

pub enum AcpStopReason: u8 {
    EndTurn = 0,
    MaxTokens = 1,
    Cancelled = 2,
    RateLimit = 3,
    ProviderError = 4,
    AuthRequired = 5,
    ApprovalPending = 6,

    pub fn asWireName(): []const u8 {
        return switch (_) {
            .EndTurn => "end_turn",
            .MaxTokens => "max_tokens",
            .Cancelled => "cancelled",
            .RateLimit => "rate_limit",
            .ProviderError => "provider_error",
            .AuthRequired => "auth_required",
            .ApprovalPending => "approval_pending",
        };
    }

    pub static fn fromWireName(wire: []const u8): AcpStopReason? {
        if (std.mem.eql(u8, wire, "end_turn")) return .EndTurn;
        if (std.mem.eql(u8, wire, "max_tokens")) return .MaxTokens;
        if (std.mem.eql(u8, wire, "cancelled")) return .Cancelled;
        if (std.mem.eql(u8, wire, "rate_limit")) return .RateLimit;
        if (std.mem.eql(u8, wire, "provider_error")) return .ProviderError;
        if (std.mem.eql(u8, wire, "auth_required")) return .AuthRequired;
        if (std.mem.eql(u8, wire, "approval_pending")) return .ApprovalPending;
        return null;
    }
}

pub enum AcpUpdateKind: u8 {
    TextDelta = 0,
    ThoughtDelta = 1,
    ToolCallStart = 2,
    ToolCallUpdate = 3,
    ToolCallEnd = 4,
    PermissionRequest = 5,
    GoalUpdate = 6,
    ChildSessionUpdate = 7,
    BackgroundShellUpdate = 8,
    ContextUsage = 9,
    UsageLimit = 10,
    Compaction = 11,
    TurnComplete = 12,
    Error = 13,

    pub fn asWireName(): []const u8 {
        return switch (_) {
            .TextDelta => "text_delta",
            .ThoughtDelta => "thought_delta",
            .ToolCallStart => "tool_call_start",
            .ToolCallUpdate => "tool_call_update",
            .ToolCallEnd => "tool_call_end",
            .PermissionRequest => "permission_request",
            .GoalUpdate => "goal_update",
            .ChildSessionUpdate => "child_session_update",
            .BackgroundShellUpdate => "background_shell_update",
            .ContextUsage => "context_usage",
            .UsageLimit => "usage_limit",
            .Compaction => "compaction",
            .TurnComplete => "turn_complete",
            .Error => "error",
        };
    }

    pub static fn fromWireName(wire: []const u8): AcpUpdateKind? {
        if (std.mem.eql(u8, wire, "text_delta") || std.mem.eql(u8, wire, "agent_message_chunk")) return .TextDelta;
        if (std.mem.eql(u8, wire, "thought_delta") || std.mem.eql(u8, wire, "agent_thought_chunk")) return .ThoughtDelta;
        if (std.mem.eql(u8, wire, "tool_call_start") || std.mem.eql(u8, wire, "tool_call")) return .ToolCallStart;
        if (std.mem.eql(u8, wire, "tool_call_update")) return .ToolCallUpdate;
        if (std.mem.eql(u8, wire, "tool_call_end")) return .ToolCallEnd;
        if (std.mem.eql(u8, wire, "permission_request")) return .PermissionRequest;
        if (std.mem.eql(u8, wire, "goal_update") || std.mem.eql(u8, wire, "plan")) return .GoalUpdate;
        if (std.mem.eql(u8, wire, "child_session_update")) return .ChildSessionUpdate;
        if (std.mem.eql(u8, wire, "background_shell_update")) return .BackgroundShellUpdate;
        if (std.mem.eql(u8, wire, "context_usage")) return .ContextUsage;
        if (std.mem.eql(u8, wire, "usage_limit")) return .UsageLimit;
        if (std.mem.eql(u8, wire, "compaction")) return .Compaction;
        if (std.mem.eql(u8, wire, "turn_complete")) return .TurnComplete;
        if (std.mem.eql(u8, wire, "error")) return .Error;
        return null;
    }
}

// ============================================================================
// 2. Context Usage & Quota/Usage Limit Metrics
// ============================================================================

pub struct AcpContextUsage {
    pub input_tokens: u64 = 0,
    pub output_tokens: u64 = 0,
    pub cache_read_tokens: u64 = 0,
    pub context_window: u64 = 0,

    pub fn totalTokens(): u64 {
        const s1 = _.input_tokens +| _.output_tokens;
        return s1 +| _.cache_read_tokens;
    }

    pub fn usagePct(): f64 {
        if (_.context_window == 0) return 0.0;
        const used: f64 = _.totalTokens() as f64;
        const win: f64 = _.context_window as f64;
        return (used * 100.0) / win;
    }
}

pub struct AcpUsageLimit {
    pub is_limited: bool = false,
    pub resets_at_ms: i64 = 0,
    pub retry_after_ms: i64 = 0,
    pub provider_failure: bool = false,
}

// ============================================================================
// 3. JSON Escaping & Safe RFC 8259 Scanner Helpers
// ============================================================================

const HEX_DIGITS: []const u8 = "0123456789abcdef";

pub fn appendJsonEscaped(out: *OwnedBytes, src: []const u8): void! {
    out.appendByte('"') catch return AcpError.OutOfMemory;
    let i: usize = 0;
    while (i < src.len) : (i += 1) {
        const c = src[i];
        if (c == '"') {
            out.appendSlice("\\\"") catch return AcpError.OutOfMemory;
        } else if (c == '\\') {
            out.appendSlice("\\\\") catch return AcpError.OutOfMemory;
        } else if (c == '\n') {
            out.appendSlice("\\n") catch return AcpError.OutOfMemory;
        } else if (c == '\r') {
            out.appendSlice("\\r") catch return AcpError.OutOfMemory;
        } else if (c == '\t') {
            out.appendSlice("\\t") catch return AcpError.OutOfMemory;
        } else if (c == 0x08) {
            out.appendSlice("\\b") catch return AcpError.OutOfMemory;
        } else if (c == 0x0c) {
            out.appendSlice("\\f") catch return AcpError.OutOfMemory;
        } else if (c < 0x20) {
            const hi = (c >> 4) & 0x0f;
            const lo = c & 0x0f;
            let esc: [6]u8 = [ '\\', 'u', '0', '0', HEX_DIGITS[hi], HEX_DIGITS[lo] ];
            out.appendSlice(esc[0..6]) catch return AcpError.OutOfMemory;
        } else {
            out.appendByte(c) catch return AcpError.OutOfMemory;
        }
    }
    out.appendByte('"') catch return AcpError.OutOfMemory;
}

fn isJsonWs(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

fn skipWs(src: []const u8, pos: *usize) {
    while (pos.* < src.len && isJsonWs(src[pos.*])) {
        pos.* += 1;
    }
}

fn trimJsonWs(src: []const u8): []const u8 {
    let start: usize = 0;
    while (start < src.len && isJsonWs(src[start])) : (start += 1) {}
    let end: usize = src.len;
    while (end > start && isJsonWs(src[end - 1])) : (end -= 1) {}
    return src[start..end];
}

fn parseHexDigit(c: u8): u16? {
    if (c >= '0' && c <= '9') return (c - '0') as u16;
    if (c >= 'a' && c <= 'f') return (c - 'a' + 10) as u16;
    if (c >= 'A' && c <= 'F') return (c - 'A' + 10) as u16;
    return null;
}

fn parseHex4(src: []const u8, start: usize): u16! {
    if (start + 4 > src.len) return AcpError.InvalidJsonRpc;
    const d0 = parseHexDigit(src[start]) ?? return AcpError.InvalidJsonRpc;
    const d1 = parseHexDigit(src[start + 1]) ?? return AcpError.InvalidJsonRpc;
    const d2 = parseHexDigit(src[start + 2]) ?? return AcpError.InvalidJsonRpc;
    const d3 = parseHexDigit(src[start + 3]) ?? return AcpError.InvalidJsonRpc;
    return (d0 << 12) | (d1 << 8) | (d2 << 4) | d3;
}

fn appendCodepointUtf8(out: *OwnedBytes, cp: u21): void! {
    let buf: [4]u8 = [0; 4];
    const n = std.unicode.utf8Encode(cp, buf[0..4]) catch return AcpError.InvalidJsonRpc;
    out.appendSlice(buf[0..n]) catch return AcpError.OutOfMemory;
}

fn parseJsonStringInto(src: []const u8, pos: *usize, out: *OwnedBytes): void! {
    skipWs(src, pos);
    if (pos.* >= src.len || src[pos.*] != '"') return AcpError.InvalidJsonRpc;
    pos.* += 1;
    out.clearRetainingCapacity();

    while (pos.* < src.len) {
        const c = src[pos.*];
        pos.* += 1;
        if (c == '"') return;
        if (c < 0x20) return AcpError.InvalidJsonRpc;
        if (c == '\\') {
            if (pos.* >= src.len) return AcpError.InvalidJsonRpc;
            const esc = src[pos.*];
            pos.* += 1;
            if (esc == '"') {
                out.appendByte('"') catch return AcpError.OutOfMemory;
            } else if (esc == '\\') {
                out.appendByte('\\') catch return AcpError.OutOfMemory;
            } else if (esc == '/') {
                out.appendByte('/') catch return AcpError.OutOfMemory;
            } else if (esc == 'b') {
                out.appendByte(0x08) catch return AcpError.OutOfMemory;
            } else if (esc == 'f') {
                out.appendByte(0x0c) catch return AcpError.OutOfMemory;
            } else if (esc == 'n') {
                out.appendByte('\n') catch return AcpError.OutOfMemory;
            } else if (esc == 'r') {
                out.appendByte('\r') catch return AcpError.OutOfMemory;
            } else if (esc == 't') {
                out.appendByte('\t') catch return AcpError.OutOfMemory;
            } else if (esc == 'u') {
                const u1 = parseHex4(src, pos.*)?;
                pos.* += 4;
                if (u1 >= 0xd800 && u1 <= 0xdbff) {
                    if (pos.* + 6 <= src.len && src[pos.*] == '\\' && src[pos.* + 1] == 'u') {
                        const u2 = parseHex4(src, pos.* + 2)?;
                        if (u2 >= 0xdc00 && u2 <= 0xdfff) {
                            pos.* += 6;
                            const hi: u32 = (u1 - 0xd800) as u32;
                            const lo: u32 = (u2 - 0xdc00) as u32;
                            const combined: u21 = (0x10000 + (hi << 10) + lo) as u21;
                            appendCodepointUtf8(out, combined)?;
                        } else {
                            return AcpError.InvalidJsonRpc;
                        }
                    } else {
                        return AcpError.InvalidJsonRpc;
                    }
                } else if (u1 >= 0xdc00 && u1 <= 0xdfff) {
                    return AcpError.InvalidJsonRpc;
                } else {
                    appendCodepointUtf8(out, u1 as u21)?;
                }
            } else {
                return AcpError.InvalidJsonRpc;
            }
        } else {
            out.appendByte(c) catch return AcpError.OutOfMemory;
        }
    }
    return AcpError.InvalidJsonRpc;
}

const MAX_JSON_DEPTH: usize = 64;

fn scanRawJsonString(src: []const u8, pos: *usize): void! {
    if (pos.* >= src.len || src[pos.*] != '"') return AcpError.InvalidJsonRpc;
    pos.* += 1;
    while (pos.* < src.len) {
        const c = src[pos.*];
        pos.* += 1;
        if (c == '"') return;
        if (c < 0x20) return AcpError.InvalidJsonRpc;
        if (c == '\\') {
            if (pos.* >= src.len) return AcpError.InvalidJsonRpc;
            const esc = src[pos.*];
            pos.* += 1;
            if (esc == 'u') {
                * = parseHex4(src, pos.*)?;
                pos.* += 4;
            } else if (esc != '"' && esc != '\\' && esc != '/' && esc != 'b' && esc != 'f' && esc != 'n' && esc != 'r' && esc != 't') {
                return AcpError.InvalidJsonRpc;
            }
        }
    }
    return AcpError.InvalidJsonRpc;
}

fn scanRawJsonValue(src: []const u8, pos: *usize, depth: usize): ([]const u8)! {
    if (depth > MAX_JSON_DEPTH) return AcpError.InvalidJsonRpc;
    skipWs(src, pos);
    if (pos.* >= src.len) return AcpError.InvalidJsonRpc;
    const start = pos.*;
    const c = src[pos.*];

    if (c == '"') {
        scanRawJsonString(src, pos)?;
        return src[start..pos.*];
    }
    if (c == '{') {
        pos.* += 1;
        skipWs(src, pos);
        if (pos.* < src.len && src[pos.*] == '}') {
            pos.* += 1;
            return src[start..pos.*];
        }
        while (true) {
            skipWs(src, pos);
            scanRawJsonString(src, pos)?;
            skipWs(src, pos);
            if (pos.* >= src.len || src[pos.*] != ':') return AcpError.InvalidJsonRpc;
            pos.* += 1;
            * = scanRawJsonValue(src, pos, depth + 1)?;
            skipWs(src, pos);
            if (pos.* >= src.len) return AcpError.InvalidJsonRpc;
            if (src[pos.*] == '}') {
                pos.* += 1;
                return src[start..pos.*];
            }
            if (src[pos.*] != ',') return AcpError.InvalidJsonRpc;
            pos.* += 1;
        }
    }
    if (c == '[') {
        pos.* += 1;
        skipWs(src, pos);
        if (pos.* < src.len && src[pos.*] == ']') {
            pos.* += 1;
            return src[start..pos.*];
        }
        while (true) {
            * = scanRawJsonValue(src, pos, depth + 1)?;
            skipWs(src, pos);
            if (pos.* >= src.len) return AcpError.InvalidJsonRpc;
            if (src[pos.*] == ']') {
                pos.* += 1;
                return src[start..pos.*];
            }
            if (src[pos.*] != ',') return AcpError.InvalidJsonRpc;
            pos.* += 1;
        }
    }
    if (c == 't') {
        if (pos.* + 4 <= src.len && std.mem.eql(u8, src[pos.* .. pos.* + 4], "true")) {
            pos.* += 4;
            return src[start..pos.*];
        }
        return AcpError.InvalidJsonRpc;
    }
    if (c == 'f') {
        if (pos.* + 5 <= src.len && std.mem.eql(u8, src[pos.* .. pos.* + 5], "false")) {
            pos.* += 5;
            return src[start..pos.*];
        }
        return AcpError.InvalidJsonRpc;
    }
    if (c == 'n') {
        if (pos.* + 4 <= src.len && std.mem.eql(u8, src[pos.* .. pos.* + 4], "null")) {
            pos.* += 4;
            return src[start..pos.*];
        }
        return AcpError.InvalidJsonRpc;
    }
    if (c == '-' || (c >= '0' && c <= '9')) {
        if (src[pos.*] == '-') {
            pos.* += 1;
            if (pos.* >= src.len) return AcpError.InvalidJsonRpc;
        }
        if (src[pos.*] == '0') {
            pos.* += 1;
        } else if (src[pos.*] >= '1' && src[pos.*] <= '9') {
            while (pos.* < src.len && src[pos.*] >= '0' && src[pos.*] <= '9') {
                pos.* += 1;
            }
        } else {
            return AcpError.InvalidJsonRpc;
        }
        if (pos.* < src.len && src[pos.*] == '.') {
            pos.* += 1;
            if (pos.* >= src.len || src[pos.*] < '0' || src[pos.*] > '9') return AcpError.InvalidJsonRpc;
            while (pos.* < src.len && src[pos.*] >= '0' && src[pos.*] <= '9') {
                pos.* += 1;
            }
        }
        if (pos.* < src.len && (src[pos.*] == 'e' || src[pos.*] == 'E')) {
            pos.* += 1;
            if (pos.* < src.len && (src[pos.*] == '+' || src[pos.*] == '-')) {
                pos.* += 1;
            }
            if (pos.* >= src.len || src[pos.*] < '0' || src[pos.*] > '9') return AcpError.InvalidJsonRpc;
            while (pos.* < src.len && src[pos.*] >= '0' && src[pos.*] <= '9') {
                pos.* += 1;
            }
        }
        return src[start..pos.*];
    }
    return AcpError.InvalidJsonRpc;
}

fn extractStringFieldFromObject(alloc: std.mem.Allocator, obj_json: []const u8, k1: []const u8, k2: []const u8, out: *OwnedStr): bool! {
    const trimmed = trimJsonWs(obj_json);
    if (trimmed.len < 2 || trimmed[0] != '{') return false;
    let pos: usize = 1;
    skipWs(trimmed, *pos);
    if (pos < trimmed.len && trimmed[pos] == '}') return false;

    let key_buf = OwnedStr.init(alloc);
    defer key_buf.deinit();

    while (pos < trimmed.len) {
        parseJsonStringInto(trimmed, *pos, *key_buf)?;
        skipWs(trimmed, *pos);
        if (pos >= trimmed.len || trimmed[pos] != ':') return AcpError.InvalidJsonRpc;
        pos += 1;
        skipWs(trimmed, *pos);

        const kslice = key_buf.asSlice();
        if ((std.mem.eql(u8, kslice, k1) || std.mem.eql(u8, kslice, k2)) && pos < trimmed.len && trimmed[pos] == '"') {
            parseJsonStringInto(trimmed, *pos, out)?;
            return true;
        } else {
            * = scanRawJsonValue(trimmed, *pos, 0)?;
        }

        skipWs(trimmed, *pos);
        if (pos >= trimmed.len) return AcpError.InvalidJsonRpc;
        if (trimmed[pos] == '}') return false;
        if (trimmed[pos] != ',') return AcpError.InvalidJsonRpc;
        pos += 1;
    }
    return false;
}

fn extractIntFieldFromObject(alloc: std.mem.Allocator, obj_json: []const u8, target_key: []const u8): i32?! {
    const trimmed = trimJsonWs(obj_json);
    if (trimmed.len < 2 || trimmed[0] != '{') return null;
    let pos: usize = 1;
    skipWs(trimmed, *pos);
    if (pos < trimmed.len && trimmed[pos] == '}') return null;

    let key_buf = OwnedStr.init(alloc);
    defer key_buf.deinit();

    while (pos < trimmed.len) {
        parseJsonStringInto(trimmed, *pos, *key_buf)?;
        skipWs(trimmed, *pos);
        if (pos >= trimmed.len || trimmed[pos] != ':') return AcpError.InvalidJsonRpc;
        pos += 1;
        const raw_val = scanRawJsonValue(trimmed, *pos, 0)?;
        if (std.mem.eql(u8, key_buf.asSlice(), target_key)) {
            const parsed = std.fmt.parseInt(i32, raw_val, 10) catch return AcpError.InvalidJsonRpc;
            return parsed;
        }
        skipWs(trimmed, *pos);
        if (pos >= trimmed.len) return AcpError.InvalidJsonRpc;
        if (trimmed[pos] == '}') return null;
        if (trimmed[pos] != ',') return AcpError.InvalidJsonRpc;
        pos += 1;
    }
    return null;
}

// ============================================================================
// 4. AcpRpcFrame RAII Struct & JSON-RPC 2.0 NDJSON Codec
// ============================================================================

pub struct AcpRpcFrame {
    pub id: i64 = 0,
    pub is_notification: bool = false,
    pub is_error: bool = false,
    pub error_code: i32 = 0,
    pub method: AcpMethod = .Unknown,
    pub session_id: OwnedStr,
    pub payload_json: OwnedStr,

    pub static fn init(alloc: std.mem.Allocator): AcpRpcFrame {
        return AcpRpcFrame{
            id: 0,
            is_notification: false,
            is_error: false,
            error_code: 0,
            method: .Unknown,
            session_id: OwnedStr.init(alloc),
            payload_json: OwnedStr.init(alloc),
        };
    }

    pub fn sessionIdSlice(): []const u8 {
        return _.session_id.asSlice();
    }

    pub fn payloadJsonSlice(): []const u8 {
        return _.payload_json.asSlice();
    }

    ~init() {
        _.session_id.deinit();
        _.payload_json.deinit();
    }

    pub fn deinit(*_) {
        _.~init();
    }
}

/// Encodes a JSON-RPC 2.0 NDJSON request line for an ACP method.
pub fn encodeAcpRequest(
    alloc: std.mem.Allocator,
    id: i64,
    method: AcpMethod,
    params_json: []const u8,
): OwnedBytes! {
    if (method == .Unknown) return AcpError.UnknownMethod;
    const trimmed_params = trimJsonWs(params_json);
    const effective_params = if (trimmed_params.len == 0) "{}" else trimmed_params;
    let check_pos: usize = 0;
    * = scanRawJsonValue(effective_params, *check_pos, 0)?;
    skipWs(effective_params, *check_pos);
    if (check_pos != effective_params.len) return AcpError.InvalidJsonRpc;

    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();

    out.appendSlice("{\"jsonrpc\":\"2.0\",\"id\":") catch return AcpError.OutOfMemory;
    out.appendFmt("{d}", .{id}) catch return AcpError.OutOfMemory;
    out.appendSlice(",\"method\":") catch return AcpError.OutOfMemory;
    appendJsonEscaped(*out, method.asWireName())?;
    out.appendSlice(",\"params\":") catch return AcpError.OutOfMemory;
    out.appendSlice(effective_params) catch return AcpError.OutOfMemory;
    out.appendSlice("}\n") catch return AcpError.OutOfMemory;
    return out;
}

/// Encodes a JSON-RPC 2.0 NDJSON notification line (no `id`) for an ACP method.
pub fn encodeAcpNotification(
    alloc: std.mem.Allocator,
    method: AcpMethod,
    params_json: []const u8,
): OwnedBytes! {
    if (method == .Unknown) return AcpError.UnknownMethod;
    const trimmed_params = trimJsonWs(params_json);
    const effective_params = if (trimmed_params.len == 0) "{}" else trimmed_params;
    let check_pos: usize = 0;
    * = scanRawJsonValue(effective_params, *check_pos, 0)?;
    skipWs(effective_params, *check_pos);
    if (check_pos != effective_params.len) return AcpError.InvalidJsonRpc;

    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();

    out.appendSlice("{\"jsonrpc\":\"2.0\",\"method\":") catch return AcpError.OutOfMemory;
    appendJsonEscaped(*out, method.asWireName())?;
    out.appendSlice(",\"params\":") catch return AcpError.OutOfMemory;
    out.appendSlice(effective_params) catch return AcpError.OutOfMemory;
    out.appendSlice("}\n") catch return AcpError.OutOfMemory;
    return out;
}

/// Encodes a standard ACP `session/request_permission` JSON-RPC 2.0 response line.
/// When `approved` is true, emits `{"outcome":{"outcome":"selected","optionId":"..."}}`;
/// when `approved` is false, emits `{"outcome":{"outcome":"cancelled"}}`.
pub fn encodeAcpPermissionReply(
    alloc: std.mem.Allocator,
    id: i64,
    option_id: []const u8,
    approved: bool,
): OwnedBytes! {
    if (approved && option_id.len == 0) return AcpError.MissingField;

    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();

    out.appendSlice("{\"jsonrpc\":\"2.0\",\"id\":") catch return AcpError.OutOfMemory;
    out.appendFmt("{d}", .{id}) catch return AcpError.OutOfMemory;
    if (approved) {
        out.appendSlice(",\"result\":{\"outcome\":{\"outcome\":\"selected\",\"optionId\":") catch return AcpError.OutOfMemory;
        appendJsonEscaped(*out, option_id)?;
        out.appendSlice("}}}\n") catch return AcpError.OutOfMemory;
    } else {
        out.appendSlice(",\"result\":{\"outcome\":{\"outcome\":\"cancelled\"}}}\n") catch return AcpError.OutOfMemory;
    }
    return out;
}

/// Parses a single JSON-RPC 2.0 NDJSON line into an owned `AcpRpcFrame`.
pub fn parseAcpRpcFrame(alloc: std.mem.Allocator, line: []const u8): AcpRpcFrame! {
    const trimmed = trimJsonWs(line);
    if (trimmed.len < 2 || trimmed[0] != '{' || trimmed[trimmed.len - 1] != '}') {
        return AcpError.InvalidJsonRpc;
    }

    let frame = AcpRpcFrame.init(alloc);
    errdefer frame.deinit();

    let key_buf = OwnedStr.init(alloc);
    defer key_buf.deinit();
    let str_buf = OwnedStr.init(alloc);
    defer str_buf.deinit();

    let has_jsonrpc = false;
    let has_id = false;
    let has_method = false;
    let has_result = false;
    let has_error = false;
    let has_params = false;

    let pos: usize = 1;
    skipWs(trimmed, *pos);
    if (pos < trimmed.len && trimmed[pos] == '}') {
        return AcpError.MissingField;
    }

    while (pos < trimmed.len) {
        parseJsonStringInto(trimmed, *pos, *key_buf)?;
        skipWs(trimmed, *pos);
        if (pos >= trimmed.len || trimmed[pos] != ':') return AcpError.InvalidJsonRpc;
        pos += 1;
        skipWs(trimmed, *pos);

        const kslice = key_buf.asSlice();
        if (std.mem.eql(u8, kslice, "jsonrpc")) {
            parseJsonStringInto(trimmed, *pos, *str_buf)?;
            if (!std.mem.eql(u8, str_buf.asSlice(), ACP_JSONRPC_VERSION)) {
                return AcpError.InvalidJsonRpc;
            }
            has_jsonrpc = true;
        } else if (std.mem.eql(u8, kslice, "id")) {
            const raw_id = scanRawJsonValue(trimmed, *pos, 0)?;
            if (!std.mem.eql(u8, raw_id, "null")) {
                frame.id = std.fmt.parseInt(i64, raw_id, 10) catch return AcpError.InvalidJsonRpc;
                has_id = true;
            }
        } else if (std.mem.eql(u8, kslice, "method")) {
            parseJsonStringInto(trimmed, *pos, *str_buf)?;
            frame.method = AcpMethod.fromWireName(str_buf.asSlice());
            has_method = true;
        } else if (std.mem.eql(u8, kslice, "params")) {
            const raw_params = scanRawJsonValue(trimmed, *pos, 0)?;
            frame.payload_json.clearRetainingCapacity();
            frame.payload_json.appendSlice(raw_params) catch return AcpError.OutOfMemory;
            has_params = true;
            * = extractStringFieldFromObject(alloc, raw_params, "sessionId", "session_id", *frame.session_id)?;
        } else if (std.mem.eql(u8, kslice, "result")) {
            const raw_res = scanRawJsonValue(trimmed, *pos, 0)?;
            frame.payload_json.clearRetainingCapacity();
            frame.payload_json.appendSlice(raw_res) catch return AcpError.OutOfMemory;
            has_result = true;
            * = extractStringFieldFromObject(alloc, raw_res, "sessionId", "session_id", *frame.session_id)?;
        } else if (std.mem.eql(u8, kslice, "error")) {
            const raw_err = scanRawJsonValue(trimmed, *pos, 0)?;
            frame.is_error = true;
            has_error = true;
            frame.payload_json.clearRetainingCapacity();
            frame.payload_json.appendSlice(raw_err) catch return AcpError.OutOfMemory;
            const maybe_code = extractIntFieldFromObject(alloc, raw_err, "code")?;
            if (code := maybe_code) {
                frame.error_code = code;
            } else {
                return AcpError.MissingField;
            }
        } else if (std.mem.eql(u8, kslice, "sessionId") || std.mem.eql(u8, kslice, "session_id")) {
            parseJsonStringInto(trimmed, *pos, *frame.session_id)?;
        } else {
            * = scanRawJsonValue(trimmed, *pos, 0)?;
        }

        skipWs(trimmed, *pos);
        if (pos >= trimmed.len) return AcpError.InvalidJsonRpc;
        if (trimmed[pos] == '}') {
            pos += 1;
            break;
        }
        if (trimmed[pos] != ',') return AcpError.InvalidJsonRpc;
        pos += 1;
    }

    skipWs(trimmed, *pos);
    if (pos != trimmed.len) return AcpError.InvalidJsonRpc;
    if (!has_jsonrpc) return AcpError.InvalidJsonRpc;
    if (!has_method && !has_result && !has_error) return AcpError.MissingField;
    if (has_method && (has_result || has_error)) return AcpError.InvalidJsonRpc;
    if (has_result && has_error) return AcpError.InvalidJsonRpc;

    if (has_method) {
        frame.is_notification = !has_id;
        if (!has_params && frame.payload_json.isEmpty()) {
            frame.payload_json.appendSlice("{}") catch return AcpError.OutOfMemory;
        }
    } else {
        if (!has_id) return AcpError.InvalidJsonRpc;
        frame.is_notification = false;
    }

    return frame;
}
