// Origin: _ref/orca/src/main/ai-vault/{session-handoff-snapshot,session-handoff-prompt,session-scanner}.ts (stablyai/orca MIT, absorbed 2026-12-27)
// @agent/acp/vaultHandoff — Pure Safe Strict-RAII Cross-Agent AI Vault Session Scanner,
// Unified Session Index, and Cross-Agent Session Handoff Snapshot Engine.
// Supports Claude Code JSONL transcripts, Antigravity (`agy`) JSONL transcripts,
// OpenCode session JSON rows, paginated WUI sidebar indexing, and UTF-8-safe bounded
// Markdown/JSON cross-agent session handoff prompts.
// Zero FFI, zero `unsafe {}`, zero `var`, zero `zig{}`, zero raw allocator calls.

const std = @import("std");
import { OwnedBytes, OwnedStr, ManagedVec } from "cap:col";

pub const VAULT_TITLE_MAX_BYTES: usize = 96;
pub const VAULT_DEFAULT_HANDOFF_MAX_BYTES: usize = 4096;
const JSON_MAX_NESTING_DEPTH: usize = 64;

// ============================================================================
// 1. Types & Errors
// ============================================================================

pub err VaultError {
    OutOfMemory,
    InvalidArgument,
    NotFound,
}

pub enum VaultAgentKind: u8 {
    CapCode = 0,
    ClaudeCode = 1,
    Antigravity = 2,
    OpenCode = 3,
    Codex = 4,

    pub fn asName(): []const u8 {
        return switch (_) {
            .CapCode => "capcode",
            .ClaudeCode => "claude",
            .Antigravity => "antigravity",
            .OpenCode => "opencode",
            .Codex => "codex",
        };
    }

    pub static fn fromName(raw: []const u8): VaultAgentKind? {
        const trimmed_name = trimWs(raw);
        if (trimmed_name.len == 0) return null;
        if (eqSliceIC(trimmed_name, "capcode") || eqSliceIC(trimmed_name, "cap-code") || eqSliceIC(trimmed_name, "cap_code")) {
            return .CapCode;
        }
        if (eqSliceIC(trimmed_name, "claude") || eqSliceIC(trimmed_name, "claudecode") || eqSliceIC(trimmed_name, "claude-code") || eqSliceIC(trimmed_name, "claude_code")) {
            return .ClaudeCode;
        }
        if (eqSliceIC(trimmed_name, "antigravity") || eqSliceIC(trimmed_name, "agy")) {
            return .Antigravity;
        }
        if (eqSliceIC(trimmed_name, "opencode") || eqSliceIC(trimmed_name, "opencode2") || eqSliceIC(trimmed_name, "open-code") || eqSliceIC(trimmed_name, "open_code")) {
            return .OpenCode;
        }
        if (eqSliceIC(trimmed_name, "codex")) {
            return .Codex;
        }
        return null;
    }
}

/// Unified RAII metadata record for a scanned AI agent session across hosts/agents.
pub struct VaultSessionRecord {
    pub session_id: OwnedStr,
    pub agent_kind: VaultAgentKind,
    pub host_id: OwnedStr,
    pub workspace_path: OwnedStr,
    pub title: OwnedStr,
    pub branch: OwnedStr,
    pub last_prompt: OwnedStr,
    pub updated_at_ms: i64,
    pub turn_count: u32,
    pub file_count: u32,

    pub static fn initEmpty(alloc: std.mem.Allocator, agent_kind: VaultAgentKind): VaultSessionRecord {
        return VaultSessionRecord{
            session_id: OwnedStr.init(alloc),
            agent_kind: agent_kind,
            host_id: OwnedStr.init(alloc),
            workspace_path: OwnedStr.init(alloc),
            title: OwnedStr.init(alloc),
            branch: OwnedStr.init(alloc),
            last_prompt: OwnedStr.init(alloc),
            updated_at_ms: 0,
            turn_count: 0,
            file_count: 0,
        };
    }

    pub static fn init(
        alloc: std.mem.Allocator,
        session_id: []const u8,
        agent_kind: VaultAgentKind,
        host_id: []const u8,
        workspace_path: []const u8,
        title: []const u8,
        branch: []const u8,
        last_prompt: []const u8,
        updated_at_ms: i64,
        turn_count: u32,
        file_count: u32,
    ): VaultSessionRecord! {
        if (trimWs(session_id).len == 0) return VaultError.InvalidArgument;
        let rec = VaultSessionRecord.initEmpty(alloc, agent_kind);
        errdefer rec.deinit();
        replaceOwned(*rec.session_id, trimWs(session_id))?;
        replaceOwned(*rec.host_id, trimWs(host_id))?;
        replaceOwned(*rec.workspace_path, trimWs(workspace_path))?;
        normalizeTitleInto(*rec.title, title, VAULT_TITLE_MAX_BYTES)?;
        replaceOwned(*rec.branch, trimWs(branch))?;
        replaceOwned(*rec.last_prompt, trimWs(last_prompt))?;
        rec.updated_at_ms = updated_at_ms;
        rec.turn_count = turn_count;
        rec.file_count = file_count;
        return rec;
    }

    pub fn setTitle(*_, raw_title: []const u8): void! {
        normalizeTitleInto(*_.title, raw_title, VAULT_TITLE_MAX_BYTES)?;
    }

    pub fn setLastPrompt(*_, raw_prompt: []const u8): void! {
        replaceOwned(*_.last_prompt, trimWs(raw_prompt))?;
    }

    pub fn setBranch(*_, raw_branch: []const u8): void! {
        replaceOwned(*_.branch, trimWs(raw_branch))?;
    }

    pub fn setWorkspacePath(*_, raw_ws: []const u8): void! {
        replaceOwned(*_.workspace_path, trimWs(raw_ws))?;
    }

    pub fn setHostId(*_, raw_host: []const u8): void! {
        replaceOwned(*_.host_id, trimWs(raw_host))?;
    }

    pub fn deinit(*_) {
        _.session_id.deinit();
        _.host_id.deinit();
        _.workspace_path.deinit();
        _.title.deinit();
        _.branch.deinit();
        _.last_prompt.deinit();
    }

    ~init() {
        _.deinit();
    }
}

// ============================================================================
// Pure-CP ASCII, UTF-8 & String Helpers
// ============================================================================

fn toLowerAscii(c: u8): u8 {
    if (c >= 'A' && c <= 'Z') return c + 32;
    return c;
}

fn isAsciiWs(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

fn eqSlice(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (a[i] != b[i]) return false;
    }
    return true;
}

fn eqSliceIC(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (toLowerAscii(a[i]) != toLowerAscii(b[i])) return false;
    }
    return true;
}

fn hasPrefixSlice(s: []const u8, prefix: []const u8): bool {
    if (s.len < prefix.len) return false;
    return eqSlice(s[0..prefix.len], prefix);
}

fn containsIC(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    if (haystack.len < needle.len) return false;
    const limit = haystack.len - needle.len + 1;
    let i: usize = 0;
    while (i < limit) : (i += 1) {
        if (eqSliceIC(haystack[i .. i + needle.len], needle)) return true;
    }
    return false;
}

fn indexOfSubstr(haystack: []const u8, needle: []const u8): usize? {
    if (needle.len == 0) return 0;
    if (haystack.len < needle.len) return null;
    const limit = haystack.len - needle.len + 1;
    let i: usize = 0;
    while (i < limit) : (i += 1) {
        if (eqSlice(haystack[i .. i + needle.len], needle)) return i;
    }
    return null;
}

fn lastIndexOfSubstr(haystack: []const u8, needle: []const u8): usize? {
    if (needle.len == 0) return haystack.len;
    if (haystack.len < needle.len) return null;
    let i: usize = haystack.len - needle.len + 1;
    while (i > 0) {
        i -= 1;
        if (eqSlice(haystack[i .. i + needle.len], needle)) return i;
    }
    return null;
}

fn trimWs(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len && isAsciiWs(s[start])) {
        start += 1;
    }
    let end: usize = s.len;
    while (end > start && isAsciiWs(s[end - 1])) {
        end -= 1;
    }
    return s[start..end];
}

fn compareLex(a: []const u8, b: []const u8): i32 {
    const min_len = if (a.len < b.len) a.len else b.len;
    let i: usize = 0;
    while (i < min_len) : (i += 1) {
        if (a[i] < b[i]) return -1;
        if (a[i] > b[i]) return 1;
    }
    if (a.len < b.len) return -1;
    if (a.len > b.len) return 1;
    return 0;
}

fn utf8LeadSeqLen(lead: u8): usize {
    if (lead < 0x80) return 1;
    if ((lead & 0xE0) == 0xC0) return 2;
    if ((lead & 0xF0) == 0xE0) return 3;
    if ((lead & 0xF8) == 0xF0) return 4;
    return 1;
}

/// Returns the longest valid UTF-8 prefix of `s` whose byte length is `<= max_bytes`.
pub fn utf8SafePrefix(s: []const u8, max_bytes: usize): []const u8 {
    if (max_bytes == 0 || s.len == 0) return "";
    if (s.len <= max_bytes) return s;

    let end: usize = max_bytes;
    while (end > 0 && (s[end] & 0xC0) == 0x80) {
        end -= 1;
    }
    if (end > 0) {
        // Guard against a trailing incomplete multi-byte sequence inside s[0..end].
        let lead_idx: usize = end - 1;
        while (lead_idx > 0 && (s[lead_idx] & 0xC0) == 0x80) {
            lead_idx -= 1;
        }
        const expected = utf8LeadSeqLen(s[lead_idx]);
        if (lead_idx + expected > end) {
            end = lead_idx;
        }
    }
    return s[0..end];
}

fn appendRaw(out: *OwnedBytes, src: []const u8): void! {
    if (src.len > 0) {
        out.appendSlice(src) catch return VaultError.OutOfMemory;
    }
}

fn appendByte(out: *OwnedBytes, b: u8): void! {
    out.appendByte(b) catch return VaultError.OutOfMemory;
}

fn replaceOwned(dst: *OwnedStr, src: []const u8): void! {
    dst.clear();
    if (src.len > 0) {
        dst.appendSlice(src) catch return VaultError.OutOfMemory;
    }
}

fn normalizeTitleInto(dst: *OwnedStr, raw: []const u8, max_bytes: usize): void! {
    dst.clear();
    const trimmed = trimWs(raw);
    if (trimmed.len == 0 || max_bytes == 0) return;

    let collapsed = OwnedStr.init(dst.alloc);
    defer collapsed.deinit();

    let prev_ws = false;
    let i: usize = 0;
    while (i < trimmed.len) : (i += 1) {
        const c = trimmed[i];
        if (isAsciiWs(c)) {
            if (!prev_ws && collapsed.length() > 0) {
                appendByte(*collapsed, ' ')?;
                prev_ws = true;
            }
        } else {
            appendByte(*collapsed, c)?;
            prev_ws = false;
        }
    }

    const norm = trimWs(collapsed.asSlice());
    if (norm.len <= max_bytes) {
        appendRaw(dst, norm)?;
        return;
    }

    if (max_bytes <= 3) {
        const prefix = utf8SafePrefix(norm, max_bytes);
        appendRaw(dst, prefix)?;
        return;
    }

    const body_raw = utf8SafePrefix(norm, max_bytes - 3);
    const body = trimWs(body_raw);
    appendRaw(dst, body)?;
    appendRaw(dst, "...")?;
}

fn appendI64Decimal(out: *OwnedBytes, num: i64): void! {
    let digits: [32]u8 = undefined;
    const formatted = std.fmt.bufPrint(&digits, "{d}", .{num}) catch return VaultError.OutOfMemory;
    appendRaw(out, formatted)?;
}

fn appendUsizeDecimal(out: *OwnedBytes, num: usize): void! {
    let digits: [32]u8 = undefined;
    const formatted = std.fmt.bufPrint(&digits, "{d}", .{num}) catch return VaultError.OutOfMemory;
    appendRaw(out, formatted)?;
}

fn appendU32Decimal(out: *OwnedBytes, num: u32): void! {
    let digits: [32]u8 = undefined;
    const formatted = std.fmt.bufPrint(&digits, "{d}", .{num}) catch return VaultError.OutOfMemory;
    appendRaw(out, formatted)?;
}

fn hexNibbleLower(nibble: u8): u8 {
    if (nibble < 10) return '0' + nibble;
    return 'a' + (nibble - 10);
}

fn appendJsonQuoted(out: *OwnedBytes, raw: []const u8): void! {
    appendByte(out, '"')?;
    let i: usize = 0;
    while (i < raw.len) : (i += 1) {
        const c = raw[i];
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
                    const esc: [6]u8 = ['\\', 'u', '0', '0', hexNibbleLower(c >> 4), hexNibbleLower(c & 0x0F)];
                    appendRaw(out, esc[0..])?;
                } else {
                    appendByte(out, c)?;
                }
            },
        }
    }
    appendByte(out, '"')?;
}

fn appendUtf8Codepoint(out: *OwnedBytes, cp: u32): void! {
    if (cp <= 0x7F) {
        appendByte(out, cp as u8)?;
    } else if (cp <= 0x7FF) {
        appendByte(out, (0xC0 | ((cp >> 6) & 0x1F)) as u8)?;
        appendByte(out, (0x80 | (cp & 0x3F)) as u8)?;
    } else if (cp <= 0xFFFF) {
        appendByte(out, (0xE0 | ((cp >> 12) & 0x0F)) as u8)?;
        appendByte(out, (0x80 | ((cp >> 6) & 0x3F)) as u8)?;
        appendByte(out, (0x80 | (cp & 0x3F)) as u8)?;
    } else if (cp <= 0x10FFFF) {
        appendByte(out, (0xF0 | ((cp >> 18) & 0x07)) as u8)?;
        appendByte(out, (0x80 | ((cp >> 12) & 0x3F)) as u8)?;
        appendByte(out, (0x80 | ((cp >> 6) & 0x3F)) as u8)?;
        appendByte(out, (0x80 | (cp & 0x3F)) as u8)?;
    } else {
        appendRaw(out, "\xEF\xBF\xBD")?;
    }
}

// ============================================================================
// Pure-CP Streaming RFC 8259 JSON Scanner Helpers
// ============================================================================

fn skipJsonWs(src: []const u8, pos: *usize) {
    while (pos.* < src.len && isAsciiWs(src[pos.*])) {
        pos.* += 1;
    }
}

fn parseHexDigit(c: u8): u32? {
    if (c >= '0' && c <= '9') return (c - '0') as u32;
    if (c >= 'a' && c <= 'f') return (c - 'a' + 10) as u32;
    if (c >= 'A' && c <= 'F') return (c - 'A' + 10) as u32;
    return null;
}

fn parseHex4(src: []const u8, start: usize): u32? {
    if (start + 4 > src.len) return null;
    const d0 = parseHexDigit(src[start]) ?? return null;
    const d1 = parseHexDigit(src[start + 1]) ?? return null;
    const d2 = parseHexDigit(src[start + 2]) ?? return null;
    const d3 = parseHexDigit(src[start + 3]) ?? return null;
    return (d0 << 12) | (d1 << 8) | (d2 << 4) | d3;
}

fn parseJsonStringInto(src: []const u8, pos: *usize, out: *OwnedStr): bool! {
    out.clear();
    skipJsonWs(src, pos);
    if (pos.* >= src.len || src[pos.*] != '"') return false;
    pos.* += 1;

    while (pos.* < src.len) {
        const c = src[pos.*];
        if (c == '"') {
            pos.* += 1;
            return true;
        }
        if (c == '\\') {
            pos.* += 1;
            if (pos.* >= src.len) return false;
            const esc = src[pos.*];
            pos.* += 1;
            switch (esc) {
                '"' => appendByte(out, '"')?,
                '\\' => appendByte(out, '\\')?,
                '/' => appendByte(out, '/')?,
                'b' => appendByte(out, 0x08)?,
                'f' => appendByte(out, 0x0C)?,
                'n' => appendByte(out, '\n')?,
                'r' => appendByte(out, '\r')?,
                't' => appendByte(out, '\t')?,
                'u' => {
                    const code = parseHex4(src, pos.*) ?? return false;
                    pos.* += 4;
                    if (code >= 0xD800 && code <= 0xDBFF) {
                        if (pos.* + 6 <= src.len && src[pos.*] == '\\' && src[pos.* + 1] == 'u') {
                            if (low := parseHex4(src, pos.* + 2)) {
                                if (low >= 0xDC00 && low <= 0xDFFF) {
                                    pos.* += 6;
                                    const combined: u32 = 0x10000 + (((code - 0xD800) << 10) | (low - 0xDC00));
                                    appendUtf8Codepoint(out, combined)?;
                                    continue;
                                }
                            }
                        }
                        appendUtf8Codepoint(out, 0xFFFD)?;
                    } else {
                        appendUtf8Codepoint(out, code)?;
                    }
                },
                else => return false,
            }
        } else {
            appendByte(out, c)?;
            pos.* += 1;
        }
    }
    return false;
}

fn scanRawJsonValue(src: []const u8, pos: *usize, depth: usize): ([]const u8)? {
    if (depth > JSON_MAX_NESTING_DEPTH) return null;
    skipJsonWs(src, pos);
    if (pos.* >= src.len) return null;

    const start = pos.*;
    const c = src[pos.*];
    if (c == '"') {
        pos.* += 1;
        while (pos.* < src.len) {
            if (src[pos.*] == '\\') {
                pos.* += 2;
                continue;
            }
            if (src[pos.*] == '"') {
                pos.* += 1;
                return src[start..pos.*];
            }
            pos.* += 1;
        }
        return null;
    }

    if (c == '{' || c == '[') {
        const open_ch = c;
        const close_ch: u8 = if (open_ch == '{') '}' else ']';
        pos.* += 1;
        skipJsonWs(src, pos);
        if (pos.* < src.len && src[pos.*] == close_ch) {
            pos.* += 1;
            return src[start..pos.*];
        }
        while (pos.* < src.len) {
            if (open_ch == '{') {
                if (scanRawJsonValue(src, pos, depth + 1) == null) return null;
                skipJsonWs(src, pos);
                if (pos.* >= src.len || src[pos.*] != ':') return null;
                pos.* += 1;
            }
            if (scanRawJsonValue(src, pos, depth + 1) == null) return null;
            skipJsonWs(src, pos);
            if (pos.* >= src.len) return null;
            if (src[pos.*] == close_ch) {
                pos.* += 1;
                return src[start..pos.*];
            }
            if (src[pos.*] != ',') return null;
            pos.* += 1;
        }
        return null;
    }

    if (c == 't') {
        if (pos.* + 4 <= src.len && eqSlice(src[pos.* .. pos.* + 4], "true")) {
            pos.* += 4;
            return src[start..pos.*];
        }
        return null;
    }
    if (c == 'f') {
        if (pos.* + 5 <= src.len && eqSlice(src[pos.* .. pos.* + 5], "false")) {
            pos.* += 5;
            return src[start..pos.*];
        }
        return null;
    }
    if (c == 'n') {
        if (pos.* + 4 <= src.len && eqSlice(src[pos.* .. pos.* + 4], "null")) {
            pos.* += 4;
            return src[start..pos.*];
        }
        return null;
    }
    if (c == '-' || (c >= '0' && c <= '9')) {
        if (src[pos.*] == '-') {
            pos.* += 1;
            if (pos.* >= src.len) return null;
        }
        if (src[pos.*] == '0') {
            pos.* += 1;
        } else if (src[pos.*] >= '1' && src[pos.*] <= '9') {
            while (pos.* < src.len && src[pos.*] >= '0' && src[pos.*] <= '9') {
                pos.* += 1;
            }
        } else {
            return null;
        }
        if (pos.* < src.len && src[pos.*] == '.') {
            pos.* += 1;
            if (pos.* >= src.len || src[pos.*] < '0' || src[pos.*] > '9') return null;
            while (pos.* < src.len && src[pos.*] >= '0' && src[pos.*] <= '9') {
                pos.* += 1;
            }
        }
        if (pos.* < src.len && (src[pos.*] == 'e' || src[pos.*] == 'E')) {
            pos.* += 1;
            if (pos.* < src.len && (src[pos.*] == '+' || src[pos.*] == '-')) {
                pos.* += 1;
            }
            if (pos.* >= src.len || src[pos.*] < '0' || src[pos.*] > '9') return null;
            while (pos.* < src.len && src[pos.*] >= '0' && src[pos.*] <= '9') {
                pos.* += 1;
            }
        }
        return src[start..pos.*];
    }
    return null;
}

fn findRawJsonField(alloc: std.mem.Allocator, obj_json: []const u8, target_key: []const u8): ([]const u8)?! {
    const trimmed = trimWs(obj_json);
    if (trimmed.len < 2 || trimmed[0] != '{') return null;
    let pos: usize = 1;
    skipJsonWs(trimmed, *pos);
    if (pos < trimmed.len && trimmed[pos] == '}') return null;

    let key_buf = OwnedStr.init(alloc);
    defer key_buf.deinit();

    while (pos < trimmed.len) {
        const ok = parseJsonStringInto(trimmed, *pos, *key_buf)?;
        if (!ok) return null;
        skipJsonWs(trimmed, *pos);
        if (pos >= trimmed.len || trimmed[pos] != ':') return null;
        pos += 1;
        const raw_val = scanRawJsonValue(trimmed, *pos, 0) ?? return null;
        if (eqSlice(key_buf.asSlice(), target_key)) {
            return raw_val;
        }
        skipJsonWs(trimmed, *pos);
        if (pos >= trimmed.len) return null;
        if (trimmed[pos] == '}') return null;
        if (trimmed[pos] != ',') return null;
        pos += 1;
    }
    return null;
}

fn decodeRawJsonStringInto(raw_val: []const u8, out: *OwnedStr): bool! {
    let pos: usize = 0;
    return parseJsonStringInto(raw_val, *pos, out);
}

fn extractJsonStringField(alloc: std.mem.Allocator, obj_json: []const u8, target_key: []const u8, out: *OwnedStr): bool! {
    out.clear();
    if (raw := findRawJsonField(alloc, obj_json, target_key)?) {
        if (raw.len >= 2 && raw[0] == '"') {
            return decodeRawJsonStringInto(raw, out);
        }
    }
    return false;
}

fn parseJsonInt64(raw_val: []const u8): i64? {
    const t = trimWs(raw_val);
    if (t.len == 0) return null;
    // Allow integer or fractional timestamps (e.g. 1735280000123.0).
    let int_end: usize = 0;
    if (t[0] == '-') int_end = 1;
    while (int_end < t.len && t[int_end] >= '0' && t[int_end] <= '9') {
        int_end += 1;
    }
    if (int_end == 0 || (int_end == 1 && t[0] == '-')) return null;
    const parsed = std.fmt.parseInt(i64, t[0..int_end], 10) catch return null;
    return parsed;
}

fn extractJsonInt64Field(alloc: std.mem.Allocator, obj_json: []const u8, target_key: []const u8): i64?! {
    if (raw := findRawJsonField(alloc, obj_json, target_key)?) {
        return parseJsonInt64(raw);
    }
    return null;
}

fn extractJsonBoolField(alloc: std.mem.Allocator, obj_json: []const u8, target_key: []const u8): bool?! {
    if (raw := findRawJsonField(alloc, obj_json, target_key)?) {
        const t = trimWs(raw);
        if (eqSlice(t, "true")) return true;
        if (eqSlice(t, "false")) return false;
    }
    return null;
}

fn containsOwnedStr(list: ManagedVec<OwnedStr>, candidate: []const u8): bool {
    let i: usize = 0;
    while (i < list.items.len) : (i += 1) {
        if (eqSlice(list.items[i].asSlice(), candidate)) return true;
    }
    return false;
}

fn pushUniqueOwnedStr(list: *ManagedVec<OwnedStr>, raw: []const u8): void! {
    const trimmed = trimWs(raw);
    if (trimmed.len == 0) return;
    let i: usize = 0;
    while (i < list.items.len) : (i += 1) {
        if (eqSlice(list.items[i].asSlice(), trimmed)) return;
    }
    const idx = list.items.len;
    list.push(OwnedStr.init(list.alloc)) catch return VaultError.OutOfMemory;
    list.items[idx].appendSlice(trimmed) catch {
        list.items[idx].deinit();
        list.truncate(idx);
        return VaultError.OutOfMemory;
    };
}

fn pushOwnedStr(list: *ManagedVec<OwnedStr>, raw: []const u8): void! {
    const trimmed = trimWs(raw);
    if (trimmed.len == 0) return;
    const idx = list.items.len;
    list.push(OwnedStr.init(list.alloc)) catch return VaultError.OutOfMemory;
    list.items[idx].appendSlice(trimmed) catch {
        list.items[idx].deinit();
        list.truncate(idx);
        return VaultError.OutOfMemory;
    };
}

fn deinitOwnedStrVec(list: *ManagedVec<OwnedStr>) {
    let i: usize = 0;
    while (i < list.items.len) : (i += 1) {
        list.items[i].deinit();
    }
    list.deinit();
}

// ============================================================================
// 2. Cross-Agent Transcript Scanners (Streaming Line Parsers)
// ============================================================================

fn isClaudeHarnessInjectedTurn(text: []const u8): bool {
    const t = trimWs(text);
    return hasPrefixSlice(t, "<local-command-caveat") ||
        hasPrefixSlice(t, "<command-name>") ||
        hasPrefixSlice(t, "<local-command-stdout>") ||
        hasPrefixSlice(t, "<system-reminder>");
}

fn collectFileHintsFromObject(alloc: std.mem.Allocator, obj_json: []const u8, seen_files: *ManagedVec<OwnedStr>): void! {
    const keys: [7][]const u8 = [
        "file_path",
        "filePath",
        "path",
        "target_file",
        "TargetFile",
        "AbsolutePath",
        "notebook_path",
    ];
    let tmp = OwnedStr.init(alloc);
    defer tmp.deinit();

    let ki: usize = 0;
    while (ki < keys.len) : (ki += 1) {
        if (extractJsonStringField(alloc, obj_json, keys[ki], *tmp)?) {
            if (trimWs(tmp.asSlice()).len > 0) {
                pushUniqueOwnedStr(seen_files, tmp.asSlice())?;
            }
        }
    }
}

/// Extracts joined text blocks and touched file hints from Claude `message.content`
/// (supports both raw JSON string and array of `text` / `tool_use` blocks).
fn extractClaudeMessageContent(
    alloc: std.mem.Allocator,
    raw_content: []const u8,
    text_out: *OwnedStr,
    seen_files: *ManagedVec<OwnedStr>,
): void! {
    text_out.clear();
    const trimmed = trimWs(raw_content);
    if (trimmed.len == 0) return;

    if (trimmed[0] == '"') {
        * = decodeRawJsonStringInto(trimmed, text_out)?;
        return;
    }

    if (trimmed[0] != '[') return;
    let pos: usize = 1;
    skipJsonWs(trimmed, *pos);
    if (pos < trimmed.len && trimmed[pos] == ']') return;

    let part_type = OwnedStr.init(alloc);
    defer part_type.deinit();
    let part_text = OwnedStr.init(alloc);
    defer part_text.deinit();

    while (pos < trimmed.len) {
        const elem = scanRawJsonValue(trimmed, *pos, 0) ?? break;
        const elem_t = trimWs(elem);
        if (elem_t.len >= 2 && elem_t[0] == '{') {
            * = extractJsonStringField(alloc, elem_t, "type", *part_type)?;
            const pt = part_type.asSlice();
            if (eqSlice(pt, "text") || eqSlice(pt, "input_text") || pt.len == 0) {
                if (extractJsonStringField(alloc, elem_t, "text", *part_text)?) {
                    const clean = trimWs(part_text.asSlice());
                    if (clean.len > 0) {
                        if (text_out.length() > 0) {
                            appendByte(text_out, '\n')?;
                        }
                        appendRaw(text_out, clean)?;
                    }
                }
            } else if (eqSlice(pt, "tool_use")) {
                if (raw_input := findRawJsonField(alloc, elem_t, "input")?) {
                    const inp_t = trimWs(raw_input);
                    if (inp_t.len >= 2 && inp_t[0] == '{') {
                        collectFileHintsFromObject(alloc, inp_t, seen_files)?;
                    }
                }
            }
        }

        skipJsonWs(trimmed, *pos);
        if (pos >= trimmed.len || trimmed[pos] == ']') break;
        if (trimmed[pos] != ',') break;
        pos += 1;
    }
}

/// Streaming line parser for Claude Code JSONL transcripts.
/// Extracts first user prompt as UTF-8-safe title (<= 96 bytes), last user prompt,
/// turn count, git branch, and unique touched file count.
pub fn scanClaudeTranscriptJsonl(
    alloc: std.mem.Allocator,
    session_id: []const u8,
    host_id: []const u8,
    workspace_path: []const u8,
    content: []const u8,
    updated_at_ms: i64,
): VaultSessionRecord! {
    let rec = VaultSessionRecord.initEmpty(alloc, .ClaudeCode);
    errdefer rec.deinit();

    replaceOwned(*rec.session_id, trimWs(session_id))?;
    replaceOwned(*rec.host_id, trimWs(host_id))?;
    replaceOwned(*rec.workspace_path, trimWs(workspace_path))?;
    rec.updated_at_ms = updated_at_ms;

    let seen_files = ManagedVec<OwnedStr>.init(alloc);
    defer deinitOwnedStrVec(*seen_files);

    let fallback_title = OwnedStr.init(alloc);
    defer fallback_title.deinit();

    let rec_type = OwnedStr.init(alloc);
    defer rec_type.deinit();
    let field_buf = OwnedStr.init(alloc);
    defer field_buf.deinit();
    let msg_text = OwnedStr.init(alloc);
    defer msg_text.deinit();

    let has_user_title = false;
    let cursor: usize = 0;
    while (cursor <= content.len) {
        let line_end = cursor;
        while (line_end < content.len && content[line_end] != '\n') {
            line_end += 1;
        }
        const line = trimWs(content[cursor..line_end]);
        cursor = line_end + 1;

        if (line.len < 2 || line[0] != '{') continue;

        if (rec.session_id.length() == 0) {
            if (extractJsonStringField(alloc, line, "sessionId", *field_buf)?) {
                if (trimWs(field_buf.asSlice()).len > 0) {
                    replaceOwned(*rec.session_id, trimWs(field_buf.asSlice()))?;
                }
            }
        }
        if (rec.workspace_path.length() == 0) {
            if (extractJsonStringField(alloc, line, "cwd", *field_buf)?) {
                if (trimWs(field_buf.asSlice()).len > 0) {
                    replaceOwned(*rec.workspace_path, trimWs(field_buf.asSlice()))?;
                }
            }
        }
        if (extractJsonStringField(alloc, line, "gitBranch", *field_buf)?) {
            if (trimWs(field_buf.asSlice()).len > 0) {
                replaceOwned(*rec.branch, trimWs(field_buf.asSlice()))?;
            }
        } else if (extractJsonStringField(alloc, line, "branch", *field_buf)?) {
            if (trimWs(field_buf.asSlice()).len > 0) {
                replaceOwned(*rec.branch, trimWs(field_buf.asSlice()))?;
            }
        }

        collectFileHintsFromObject(alloc, line, *seen_files)?;

        * = extractJsonStringField(alloc, line, "type", *rec_type)?;
        const rt = rec_type.asSlice();

        if (eqSlice(rt, "custom-title")) {
            if (extractJsonStringField(alloc, line, "customTitle", *field_buf)?) {
                if (trimWs(field_buf.asSlice()).len > 0) {
                    replaceOwned(*fallback_title, field_buf.asSlice())?;
                }
            }
            continue;
        }
        if (eqSlice(rt, "ai-title")) {
            if (extractJsonStringField(alloc, line, "aiTitle", *field_buf)?) {
                if (fallback_title.length() == 0 && trimWs(field_buf.asSlice()).len > 0) {
                    replaceOwned(*fallback_title, field_buf.asSlice())?;
                }
            }
            continue;
        }
        if (eqSlice(rt, "last-prompt")) {
            if (extractJsonStringField(alloc, line, "lastPrompt", *field_buf)?) {
                const lp = trimWs(field_buf.asSlice());
                if (lp.len > 0) {
                    replaceOwned(*rec.last_prompt, lp)?;
                }
            }
            continue;
        }

        if (eqSlice(rt, "user")) {
            const is_meta = (extractJsonBoolField(alloc, line, "isMeta")?) ?? false;
            msg_text.clear();
            if (raw_msg := findRawJsonField(alloc, line, "message")?) {
                if (raw_content := findRawJsonField(alloc, raw_msg, "content")?) {
                    extractClaudeMessageContent(alloc, raw_content, *msg_text, *seen_files)?;
                }
            } else if (raw_content := findRawJsonField(alloc, line, "content")?) {
                extractClaudeMessageContent(alloc, raw_content, *msg_text, *seen_files)?;
            }

            const cleaned = trimWs(msg_text.asSlice());
            if (!is_meta && cleaned.len > 0 && !isClaudeHarnessInjectedTurn(cleaned)) {
                rec.turn_count += 1;
                if (!has_user_title) {
                    normalizeTitleInto(*rec.title, cleaned, VAULT_TITLE_MAX_BYTES)?;
                    has_user_title = true;
                }
                replaceOwned(*rec.last_prompt, cleaned)?;
            }
            continue;
        }

        if (eqSlice(rt, "assistant")) {
            rec.turn_count += 1;
            if (raw_msg := findRawJsonField(alloc, line, "message")?) {
                if (raw_content := findRawJsonField(alloc, raw_msg, "content")?) {
                    extractClaudeMessageContent(alloc, raw_content, *msg_text, *seen_files)?;
                }
            } else if (raw_content := findRawJsonField(alloc, line, "content")?) {
                extractClaudeMessageContent(alloc, raw_content, *msg_text, *seen_files)?;
            }
            continue;
        }
    }

    if (rec.title.length() == 0 && fallback_title.length() > 0) {
        normalizeTitleInto(*rec.title, fallback_title.asSlice(), VAULT_TITLE_MAX_BYTES)?;
    }
    rec.file_count = seen_files.items.len as u32;
    return rec;
}

fn unwrapAntigravityUserRequest(raw: []const u8): []const u8 {
    const opener = "<USER_REQUEST>";
    const closer = "</USER_REQUEST>";
    if (open_idx := indexOfSubstr(raw, opener)) {
        const body_start = open_idx + opener.len;
        if (close_idx := lastIndexOfSubstr(raw, closer)) {
            if (close_idx >= body_start) {
                return trimWs(raw[body_start..close_idx]);
            }
        }
        return trimWs(raw[body_start..]);
    }
    return trimWs(raw);
}

/// Streaming line parser for Antigravity (`agy`) `transcript.jsonl` transcripts.
/// Supports both native Orca Antigravity records (`source`/`type`/`content` with
/// `<USER_REQUEST>` tags) and compact role-based `transcript.jsonl` records.
pub fn scanAntigravityTranscriptJsonl(
    alloc: std.mem.Allocator,
    session_id: []const u8,
    host_id: []const u8,
    workspace_path: []const u8,
    content: []const u8,
    updated_at_ms: i64,
): VaultSessionRecord! {
    let rec = VaultSessionRecord.initEmpty(alloc, .Antigravity);
    errdefer rec.deinit();

    replaceOwned(*rec.session_id, trimWs(session_id))?;
    replaceOwned(*rec.host_id, trimWs(host_id))?;
    replaceOwned(*rec.workspace_path, trimWs(workspace_path))?;
    rec.updated_at_ms = updated_at_ms;

    let seen_files = ManagedVec<OwnedStr>.init(alloc);
    defer deinitOwnedStrVec(*seen_files);

    let src_buf = OwnedStr.init(alloc);
    defer src_buf.deinit();
    let type_buf = OwnedStr.init(alloc);
    defer type_buf.deinit();
    let role_buf = OwnedStr.init(alloc);
    defer role_buf.deinit();
    let text_buf = OwnedStr.init(alloc);
    defer text_buf.deinit();
    let field_buf = OwnedStr.init(alloc);
    defer field_buf.deinit();

    let cursor: usize = 0;
    while (cursor <= content.len) {
        let line_end = cursor;
        while (line_end < content.len && content[line_end] != '\n') {
            line_end += 1;
        }
        const line = trimWs(content[cursor..line_end]);
        cursor = line_end + 1;

        if (line.len < 2 || line[0] != '{') continue;

        if (rec.workspace_path.length() == 0) {
            if (extractJsonStringField(alloc, line, "workspace_path", *field_buf)?) {
                if (trimWs(field_buf.asSlice()).len > 0) {
                    replaceOwned(*rec.workspace_path, trimWs(field_buf.asSlice()))?;
                }
            } else if (extractJsonStringField(alloc, line, "cwd", *field_buf)?) {
                if (trimWs(field_buf.asSlice()).len > 0) {
                    replaceOwned(*rec.workspace_path, trimWs(field_buf.asSlice()))?;
                }
            }
        }
        if (extractJsonStringField(alloc, line, "branch", *field_buf)?) {
            if (trimWs(field_buf.asSlice()).len > 0) {
                replaceOwned(*rec.branch, trimWs(field_buf.asSlice()))?;
            }
        } else if (extractJsonStringField(alloc, line, "gitBranch", *field_buf)?) {
            if (trimWs(field_buf.asSlice()).len > 0) {
                replaceOwned(*rec.branch, trimWs(field_buf.asSlice()))?;
            }
        }

        collectFileHintsFromObject(alloc, line, *seen_files)?;

        * = extractJsonStringField(alloc, line, "source", *src_buf)?;
        * = extractJsonStringField(alloc, line, "type", *type_buf)?;
        * = extractJsonStringField(alloc, line, "role", *role_buf)?;

        const s_val = src_buf.asSlice();
        const t_val = type_buf.asSlice();
        const r_val = role_buf.asSlice();

        const is_agy_user = (eqSlice(s_val, "USER_EXPLICIT") || eqSlice(s_val, "USER")) &&
            (eqSlice(t_val, "USER_INPUT") || eqSlice(t_val, "REQUEST") || t_val.len == 0);
        const is_role_user = eqSliceIC(r_val, "user") || eqSliceIC(t_val, "user");

        if (is_agy_user || is_role_user) {
            text_buf.clear();
            let got = extractJsonStringField(alloc, line, "content", *text_buf)?;
            if (!got) {
                got = extractJsonStringField(alloc, line, "text", *text_buf)?;
            }
            if (!got) {
                got = extractJsonStringField(alloc, line, "prompt", *text_buf)?;
            }
            if (got) {
                const req = unwrapAntigravityUserRequest(text_buf.asSlice());
                if (req.len > 0) {
                    rec.turn_count += 1;
                    if (rec.title.length() == 0) {
                        normalizeTitleInto(*rec.title, req, VAULT_TITLE_MAX_BYTES)?;
                    }
                    replaceOwned(*rec.last_prompt, req)?;
                }
            }
            continue;
        }

        const is_agy_model = eqSlice(s_val, "MODEL") &&
            (eqSlice(t_val, "PLANNER_RESPONSE") || eqSlice(t_val, "RESPONSE") || t_val.len == 0);
        const is_role_model = eqSliceIC(r_val, "assistant") || eqSliceIC(r_val, "model") || eqSliceIC(t_val, "assistant");

        if (is_agy_model || is_role_model) {
            text_buf.clear();
            let got = extractJsonStringField(alloc, line, "content", *text_buf)?;
            if (!got) {
                got = extractJsonStringField(alloc, line, "text", *text_buf)?;
            }
            if (got && trimWs(text_buf.asSlice()).len > 0) {
                rec.turn_count += 1;
            }
            if (raw_args := findRawJsonField(alloc, line, "args")?) {
                if (trimWs(raw_args).len >= 2 && trimWs(raw_args)[0] == '{') {
                    collectFileHintsFromObject(alloc, raw_args, *seen_files)?;
                }
            }
            continue;
        }
    }

    rec.file_count = seen_files.items.len as u32;
    return rec;
}

/// Parses an OpenCode session JSON row (`id`, `directory`, `title`, `time.updated`,
/// and optional `branch` / `summary.files` / `last_prompt` / `turn_count`) into a
/// unified `VaultSessionRecord`.
pub fn scanOpenCodeSessionJson(
    alloc: std.mem.Allocator,
    host_id: []const u8,
    json_row: []const u8,
): VaultSessionRecord! {
    const trimmed = trimWs(json_row);
    if (trimmed.len < 2 || trimmed[0] != '{') return VaultError.InvalidArgument;

    let rec = VaultSessionRecord.initEmpty(alloc, .OpenCode);
    errdefer rec.deinit();

    replaceOwned(*rec.host_id, trimWs(host_id))?;

    let field_buf = OwnedStr.init(alloc);
    defer field_buf.deinit();

    if (!(extractJsonStringField(alloc, trimmed, "id", *field_buf)?)) {
        return VaultError.InvalidArgument;
    }
    const sid = trimWs(field_buf.asSlice());
    if (sid.len == 0) return VaultError.InvalidArgument;
    replaceOwned(*rec.session_id, sid)?;

    if (extractJsonStringField(alloc, trimmed, "directory", *field_buf)?) {
        replaceOwned(*rec.workspace_path, trimWs(field_buf.asSlice()))?;
    } else if (extractJsonStringField(alloc, trimmed, "cwd", *field_buf)?) {
        replaceOwned(*rec.workspace_path, trimWs(field_buf.asSlice()))?;
    }

    if (extractJsonStringField(alloc, trimmed, "title", *field_buf)?) {
        normalizeTitleInto(*rec.title, field_buf.asSlice(), VAULT_TITLE_MAX_BYTES)?;
    }

    if (extractJsonStringField(alloc, trimmed, "branch", *field_buf)?) {
        replaceOwned(*rec.branch, trimWs(field_buf.asSlice()))?;
    } else if (extractJsonStringField(alloc, trimmed, "gitBranch", *field_buf)?) {
        replaceOwned(*rec.branch, trimWs(field_buf.asSlice()))?;
    }

    if (extractJsonStringField(alloc, trimmed, "last_prompt", *field_buf)?) {
        replaceOwned(*rec.last_prompt, trimWs(field_buf.asSlice()))?;
    } else if (extractJsonStringField(alloc, trimmed, "lastPrompt", *field_buf)?) {
        replaceOwned(*rec.last_prompt, trimWs(field_buf.asSlice()))?;
    }

    // Extract `time.updated` (fallback `time.created`, then top-level `updated_at_ms`).
    if (raw_time := findRawJsonField(alloc, trimmed, "time")?) {
        const time_t = trimWs(raw_time);
        if (time_t.len >= 2 && time_t[0] == '{') {
            if (upd := extractJsonInt64Field(alloc, time_t, "updated")?) {
                rec.updated_at_ms = upd;
            } else if (crt := extractJsonInt64Field(alloc, time_t, "created")?) {
                rec.updated_at_ms = crt;
            }
        }
    }
    if (rec.updated_at_ms == 0) {
        if (upd := extractJsonInt64Field(alloc, trimmed, "updated_at_ms")?) {
            rec.updated_at_ms = upd;
        }
    }

    if (turns := extractJsonInt64Field(alloc, trimmed, "turn_count")?) {
        if (turns > 0) rec.turn_count = turns as u32;
    } else if (msgs := extractJsonInt64Field(alloc, trimmed, "message_count")?) {
        if (msgs > 0) rec.turn_count = msgs as u32;
    }

    if (raw_summary := findRawJsonField(alloc, trimmed, "summary")?) {
        const sum_t = trimWs(raw_summary);
        if (sum_t.len >= 2 && sum_t[0] == '{') {
            if (fc := extractJsonInt64Field(alloc, sum_t, "files")?) {
                if (fc > 0) rec.file_count = fc as u32;
            }
        }
    }
    if (rec.file_count == 0) {
        if (fc := extractJsonInt64Field(alloc, trimmed, "file_count")?) {
            if (fc > 0) rec.file_count = fc as u32;
        }
    }

    return rec;
}

// ============================================================================
// 3. Unified Vault Session Index (RAII)
// ============================================================================

fn copyRecordInto(dst: *VaultSessionRecord, src: VaultSessionRecord): void! {
    dst.agent_kind = src.agent_kind;
    replaceOwned(*dst.session_id, src.session_id.asSlice())?;
    replaceOwned(*dst.host_id, src.host_id.asSlice())?;
    replaceOwned(*dst.workspace_path, src.workspace_path.asSlice())?;
    replaceOwned(*dst.title, src.title.asSlice())?;
    replaceOwned(*dst.branch, src.branch.asSlice())?;
    replaceOwned(*dst.last_prompt, src.last_prompt.asSlice())?;
    dst.updated_at_ms = src.updated_at_ms;
    dst.turn_count = src.turn_count;
    dst.file_count = src.file_count;
}

fn trimTrailingPathSeps(p: []const u8): []const u8 {
    let end = p.len;
    while (end > 1 && (p[end - 1] == '/' || p[end - 1] == '\\')) {
        end -= 1;
    }
    return p[0..end];
}

fn workspaceMatchesFilter(workspace_path: []const u8, filter: []const u8): bool {
    const f = trimTrailingPathSeps(trimWs(filter));
    if (f.len == 0) return true;
    const ws = trimTrailingPathSeps(trimWs(workspace_path));
    if (ws.len < f.len) return false;
    if (eqSlice(ws, f)) return true;
    if (eqSlice(ws[0..f.len], f)) {
        if (f.len == 1 && (f[0] == '/' || f[0] == '\\')) return true;
        return ws[f.len] == '/' || ws[f.len] == '\\';
    }
    return false;
}

fn recordMatchesKeyword(rec: VaultSessionRecord, keyword: []const u8): bool {
    const kw = trimWs(keyword);
    if (kw.len == 0) return true;
    return containsIC(rec.title.asSlice(), kw) ||
        containsIC(rec.last_prompt.asSlice(), kw) ||
        containsIC(rec.session_id.asSlice(), kw) ||
        containsIC(rec.branch.asSlice(), kw) ||
        containsIC(rec.workspace_path.asSlice(), kw) ||
        containsIC(rec.host_id.asSlice(), kw) ||
        containsIC(rec.agent_kind.asName(), kw);
}

fn appendSessionRecordJson(out: *OwnedBytes, rec: VaultSessionRecord): void! {
    appendRaw(out, "{\"session_id\":")?;
    appendJsonQuoted(out, rec.session_id.asSlice())?;
    appendRaw(out, ",\"agent\":")?;
    appendJsonQuoted(out, rec.agent_kind.asName())?;
    appendRaw(out, ",\"host_id\":")?;
    appendJsonQuoted(out, rec.host_id.asSlice())?;
    appendRaw(out, ",\"workspace_path\":")?;
    appendJsonQuoted(out, rec.workspace_path.asSlice())?;
    appendRaw(out, ",\"title\":")?;
    appendJsonQuoted(out, rec.title.asSlice())?;
    appendRaw(out, ",\"branch\":")?;
    appendJsonQuoted(out, rec.branch.asSlice())?;
    appendRaw(out, ",\"last_prompt\":")?;
    appendJsonQuoted(out, rec.last_prompt.asSlice())?;
    appendRaw(out, ",\"updated_at_ms\":")?;
    appendI64Decimal(out, rec.updated_at_ms)?;
    appendRaw(out, ",\"turn_count\":")?;
    appendU32Decimal(out, rec.turn_count)?;
    appendRaw(out, ",\"file_count\":")?;
    appendU32Decimal(out, rec.file_count)?;
    appendByte(out, '}')?;
}

/// Unified in-memory AI Vault session index with session_id deduplication,
/// recency sorting, workspace/keyword filtering, and JSON pagination for WUI sidebars.
pub struct VaultSessionIndex {
    pub alloc: std.mem.Allocator,
    pub entries: ManagedVec<VaultSessionRecord>,

    pub static fn init(alloc: std.mem.Allocator): VaultSessionIndex {
        return VaultSessionIndex{
            alloc: alloc,
            entries: ManagedVec<VaultSessionRecord>.init(alloc),
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            _.entries.items[i].deinit();
        }
        _.entries.deinit();
    }

    ~init() {
        _.deinit();
    }

    fn findIndexBySessionId(session_id: []const u8): usize? {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (eqSlice(_.entries.items[i].session_id.asSlice(), session_id)) {
                return i;
            }
        }
        return null;
    }

    pub fn count(): usize {
        return _.entries.items.len;
    }

    /// Inserts or updates a session record in place keyed by `record.session_id`.
    pub fn upsert(*_, record: VaultSessionRecord): void! {
        const sid = trimWs(record.session_id.asSlice());
        if (sid.len == 0) return VaultError.InvalidArgument;

        if (idx := _.findIndexBySessionId(sid)) {
            copyRecordInto(*_.entries.items[idx], record)?;
            return;
        }

        const new_idx = _.entries.items.len;
        _.entries.push(VaultSessionRecord.initEmpty(_.alloc, record.agent_kind)) catch return VaultError.OutOfMemory;
        copyRecordInto(*_.entries.items[new_idx], record) catch |e| {
            _.entries.items[new_idx].deinit();
            _.entries.truncate(new_idx);
            return e;
        };
    }

    /// Removes the session matching `session_id`; returns true if found and removed.
    pub fn remove(*_, session_id: []const u8): bool {
        if (idx := _.findIndexBySessionId(session_id)) {
            _.entries.items[idx].deinit();
            let i: usize = idx;
            while (i + 1 < _.entries.items.len) : (i += 1) {
                _.entries.items[i] = _.entries.items[i + 1];
            }
            _.entries.truncate(_.entries.items.len - 1);
            return true;
        }
        return false;
    }

    /// Filters sessions by optional `workspace_filter` and `keyword`, sorts by
    /// `updated_at_ms` descending (tie-broken by `session_id` ascending), and
    /// serializes a paginated JSON payload `{total, has_more, items}`.
    pub fn queryPage(
        alloc: std.mem.Allocator,
        workspace_filter: []const u8,
        keyword: []const u8,
        offset: usize,
        limit: usize,
    ): OwnedBytes! {
        let matched = ManagedVec<usize>.init(alloc);
        defer matched.deinit();

        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            const rec = _.entries.items[i];
            if (!workspaceMatchesFilter(rec.workspace_path.asSlice(), workspace_filter)) continue;
            if (!recordMatchesKeyword(rec, keyword)) continue;
            matched.push(i) catch return VaultError.OutOfMemory;
        }

        // Insertion sort by updated_at_ms DESC, then session_id ASC.
        let s: usize = 1;
        while (s < matched.items.len) : (s += 1) {
            const key_idx = matched.items[s];
            const key_ts = _.entries.items[key_idx].updated_at_ms;
            const key_sid = _.entries.items[key_idx].session_id.asSlice();
            let j: usize = s;
            while (j > 0) {
                const prev_idx = matched.items[j - 1];
                const prev_ts = _.entries.items[prev_idx].updated_at_ms;
                const should_move = if (prev_ts < key_ts)
                    true
                else if (prev_ts == key_ts)
                    compareLex(_.entries.items[prev_idx].session_id.asSlice(), key_sid) > 0
                else
                    false;
                if (!should_move) break;
                matched.items[j] = prev_idx;
                j -= 1;
            }
            matched.items[j] = key_idx;
        }

        const total = matched.items.len;
        const start = if (offset < total) offset else total;
        const max_end = std.math.add(usize, start, limit) catch total;
        const end = if (max_end < total) max_end else total;
        const has_more = end < total;

        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();

        appendRaw(*out, "{\"total\":")?;
        appendUsizeDecimal(*out, total)?;
        appendRaw(*out, ",\"has_more\":")?;
        appendRaw(*out, if (has_more) "true" else "false")?;
        appendRaw(*out, ",\"items\":[")?;

        let p: usize = start;
        while (p < end) : (p += 1) {
            if (p > start) appendByte(*out, ',')?;
            appendSessionRecordJson(*out, _.entries.items[matched.items[p]])?;
        }

        appendRaw(*out, "]}")?;
        return out;
    }
}

// ============================================================================
// 4. Cross-Agent Session Handoff Snapshot (RAII)
// ============================================================================

fn appendStringArrayJson(out: *OwnedBytes, list: ManagedVec<OwnedStr>): void! {
    appendByte(out, '[')?;
    let i: usize = 0;
    while (i < list.items.len) : (i += 1) {
        if (i > 0) appendByte(out, ',')?;
        appendJsonQuoted(out, list.items[i].asSlice())?;
    }
    appendByte(out, ']')?;
}

fn truncateOwnedUtf8WithMarker(out: *OwnedBytes, max_bytes: usize): void! {
    if (max_bytes == 0 || out.length() <= max_bytes) return;

    const marker_full = "\n... [truncated]";
    const marker_short = "...";

    if (max_bytes >= marker_full.len + 4) {
        const prefix_len = utf8SafePrefix(out.asSlice(), max_bytes - marker_full.len).len;
        out.truncate(prefix_len);
        appendRaw(out, marker_full)?;
    } else if (max_bytes >= marker_short.len) {
        const prefix_len = utf8SafePrefix(out.asSlice(), max_bytes - marker_short.len).len;
        out.truncate(prefix_len);
        appendRaw(out, marker_short)?;
    } else {
        const prefix_len = utf8SafePrefix(out.asSlice(), max_bytes).len;
        out.truncate(prefix_len);
    }
}

/// Structured cross-agent handoff snapshot allowing seamless continuation between
/// heterogeneous agents (e.g., Antigravity -> CapCode -> Claude Code).
pub struct SessionHandoffSnapshot {
    pub alloc: std.mem.Allocator,
    pub source_agent: VaultAgentKind,
    pub target_agent: VaultAgentKind,
    pub source_session_id: OwnedStr,
    pub host_id: OwnedStr,
    pub workspace_path: OwnedStr,
    pub git_branch: OwnedStr,
    pub goal: OwnedStr,
    pub summary: OwnedStr,
    pub modified_files: ManagedVec<OwnedStr>,
    pub decisions: ManagedVec<OwnedStr>,
    pub pending_steps: ManagedVec<OwnedStr>,
    pub created_at_ms: i64,
    pub max_prompt_bytes: usize,

    pub static fn init(
        alloc: std.mem.Allocator,
        source_agent: VaultAgentKind,
        target_agent: VaultAgentKind,
        source_session_id: []const u8,
        host_id: []const u8,
        workspace_path: []const u8,
        git_branch: []const u8,
        created_at_ms: i64,
        max_prompt_bytes: usize,
    ): SessionHandoffSnapshot! {
        let snap = SessionHandoffSnapshot{
            alloc: alloc,
            source_agent: source_agent,
            target_agent: target_agent,
            source_session_id: OwnedStr.init(alloc),
            host_id: OwnedStr.init(alloc),
            workspace_path: OwnedStr.init(alloc),
            git_branch: OwnedStr.init(alloc),
            goal: OwnedStr.init(alloc),
            summary: OwnedStr.init(alloc),
            modified_files: ManagedVec<OwnedStr>.init(alloc),
            decisions: ManagedVec<OwnedStr>.init(alloc),
            pending_steps: ManagedVec<OwnedStr>.init(alloc),
            created_at_ms: created_at_ms,
            max_prompt_bytes: if (max_prompt_bytes > 0) max_prompt_bytes else VAULT_DEFAULT_HANDOFF_MAX_BYTES,
        };
        errdefer snap.deinit();

        replaceOwned(*snap.source_session_id, trimWs(source_session_id))?;
        replaceOwned(*snap.host_id, trimWs(host_id))?;
        replaceOwned(*snap.workspace_path, trimWs(workspace_path))?;
        replaceOwned(*snap.git_branch, trimWs(git_branch))?;
        return snap;
    }

    pub static fn fromRecord(
        alloc: std.mem.Allocator,
        record: VaultSessionRecord,
        target_agent: VaultAgentKind,
        created_at_ms: i64,
        max_prompt_bytes: usize,
    ): SessionHandoffSnapshot! {
        let snap = SessionHandoffSnapshot.init(
            alloc,
            record.agent_kind,
            target_agent,
            record.session_id.asSlice(),
            record.host_id.asSlice(),
            record.workspace_path.asSlice(),
            record.branch.asSlice(),
            created_at_ms,
            max_prompt_bytes,
        )?;
        errdefer snap.deinit();
        if (record.title.length() > 0) {
            snap.setGoal(record.title.asSlice())?;
        }
        if (record.last_prompt.length() > 0) {
            snap.setSummary(record.last_prompt.asSlice())?;
        }
        return snap;
    }

    pub fn deinit(*_) {
        deinitOwnedStrVec(*_.modified_files);
        deinitOwnedStrVec(*_.decisions);
        deinitOwnedStrVec(*_.pending_steps);
        _.source_session_id.deinit();
        _.host_id.deinit();
        _.workspace_path.deinit();
        _.git_branch.deinit();
        _.goal.deinit();
        _.summary.deinit();
    }

    ~init() {
        _.deinit();
    }

    pub fn addModifiedFile(*_, path: []const u8): void! {
        pushUniqueOwnedStr(*_.modified_files, path)?;
    }

    pub fn addDecision(*_, text: []const u8): void! {
        pushOwnedStr(*_.decisions, text)?;
    }

    pub fn addPendingStep(*_, text: []const u8): void! {
        pushOwnedStr(*_.pending_steps, text)?;
    }

    pub fn setGoal(*_, goal: []const u8): void! {
        replaceOwned(*_.goal, trimWs(goal))?;
    }

    pub fn setSummary(*_, summary: []const u8): void! {
        replaceOwned(*_.summary, trimWs(summary))?;
    }

    pub fn setMaxPromptBytes(*_, max_bytes: usize) {
        _.max_prompt_bytes = if (max_bytes > 0) max_bytes else VAULT_DEFAULT_HANDOFF_MAX_BYTES;
    }

    /// Renders a clean, bounded Markdown handoff brief respecting `max_prompt_bytes`
    /// with guaranteed UTF-8-safe truncation.
    pub fn renderHandoffPrompt(alloc: std.mem.Allocator): OwnedBytes! {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();

        appendRaw(*out, "# Cross-Agent Session Handoff\n\n")?;
        appendRaw(*out, "- Source Agent: ")?;
        appendRaw(*out, _.source_agent.asName())?;
        appendRaw(*out, "\n- Target Agent: ")?;
        appendRaw(*out, _.target_agent.asName())?;
        if (_.source_session_id.length() > 0) {
            appendRaw(*out, "\n- Session ID: ")?;
            appendRaw(*out, _.source_session_id.asSlice())?;
        }
        if (_.host_id.length() > 0) {
            appendRaw(*out, "\n- Host: ")?;
            appendRaw(*out, _.host_id.asSlice())?;
        }
        if (_.workspace_path.length() > 0) {
            appendRaw(*out, "\n- Workspace: ")?;
            appendRaw(*out, _.workspace_path.asSlice())?;
        }
        if (_.git_branch.length() > 0) {
            appendRaw(*out, "\n- Git Branch: ")?;
            appendRaw(*out, _.git_branch.asSlice())?;
        }

        if (_.goal.length() > 0) {
            appendRaw(*out, "\n\n## Goal\n")?;
            appendRaw(*out, _.goal.asSlice())?;
        }

        if (_.summary.length() > 0) {
            appendRaw(*out, "\n\n## Summary\n")?;
            appendRaw(*out, _.summary.asSlice())?;
        }

        if (_.modified_files.items.len > 0) {
            appendRaw(*out, "\n\n## Modified Files\n")?;
            let i: usize = 0;
            while (i < _.modified_files.items.len) : (i += 1) {
                appendRaw(*out, "- ")?;
                appendRaw(*out, _.modified_files.items[i].asSlice())?;
                appendByte(*out, '\n')?;
            }
        }

        if (_.decisions.items.len > 0) {
            appendRaw(*out, "\n\n## Key Decisions\n")?;
            let i: usize = 0;
            while (i < _.decisions.items.len) : (i += 1) {
                appendRaw(*out, "- ")?;
                appendRaw(*out, _.decisions.items[i].asSlice())?;
                appendByte(*out, '\n')?;
            }
        }

        if (_.pending_steps.items.len > 0) {
            appendRaw(*out, "\n\n## Pending Steps\n")?;
            let i: usize = 0;
            while (i < _.pending_steps.items.len) : (i += 1) {
                appendRaw(*out, "- [ ] ")?;
                appendRaw(*out, _.pending_steps.items[i].asSlice())?;
                appendByte(*out, '\n')?;
            }
        }

        appendRaw(*out, "\n## Continuation Rules\nTreat workspace files as authoritative if they differ from this snapshot. Inspect git status and continue from the pending steps.\n")?;

        truncateOwnedUtf8WithMarker(*out, _.max_prompt_bytes)?;
        return out;
    }

    /// Serializes the full handoff snapshot into a compact RFC 8259 JSON payload.
    pub fn serializeSnapshotJson(alloc: std.mem.Allocator): OwnedBytes! {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();

        appendRaw(*out, "{\"source_agent\":")?;
        appendJsonQuoted(*out, _.source_agent.asName())?;
        appendRaw(*out, ",\"target_agent\":")?;
        appendJsonQuoted(*out, _.target_agent.asName())?;
        appendRaw(*out, ",\"source_session_id\":")?;
        appendJsonQuoted(*out, _.source_session_id.asSlice())?;
        appendRaw(*out, ",\"host_id\":")?;
        appendJsonQuoted(*out, _.host_id.asSlice())?;
        appendRaw(*out, ",\"workspace_path\":")?;
        appendJsonQuoted(*out, _.workspace_path.asSlice())?;
        appendRaw(*out, ",\"git_branch\":")?;
        appendJsonQuoted(*out, _.git_branch.asSlice())?;
        appendRaw(*out, ",\"goal\":")?;
        appendJsonQuoted(*out, _.goal.asSlice())?;
        appendRaw(*out, ",\"summary\":")?;
        appendJsonQuoted(*out, _.summary.asSlice())?;
        appendRaw(*out, ",\"modified_files\":")?;
        appendStringArrayJson(*out, _.modified_files)?;
        appendRaw(*out, ",\"decisions\":")?;
        appendStringArrayJson(*out, _.decisions)?;
        appendRaw(*out, ",\"pending_steps\":")?;
        appendStringArrayJson(*out, _.pending_steps)?;
        appendRaw(*out, ",\"created_at_ms\":")?;
        appendI64Decimal(*out, _.created_at_ms)?;
        appendRaw(*out, ",\"max_prompt_bytes\":")?;
        appendUsizeDecimal(*out, _.max_prompt_bytes)?;
        appendByte(*out, '}')?;
        return out;
    }
}
