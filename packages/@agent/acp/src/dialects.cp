// Origin: _ref/orca/src/main/acp/acp-dialects/{opencode-dialect,antigravity-dialect,antigravity-quota-notice}.ts & src/main/claude/structured/ (stablyai/orca MIT, absorbed 2026-12-27)
// Pure Safe Strict-RAII CLI dialect normalizers for OpenCode, Antigravity (agy),
// Claude Code stream-json, Codex, and CapCode.

const std = @import("std");
import { OwnedBytes, OwnedStr, ManagedVec } from "cap:col";

pub const DIALECT_MAX_NOTICE_BYTES: usize = 16384;
pub const DIALECT_MAX_RESET_PARTS: usize = 6;

const MS_PER_SECOND: i64 = 1000;
const MS_PER_MINUTE: i64 = 60_000;
const MS_PER_HOUR: i64 = 3_600_000;
const MS_PER_DAY: i64 = 86_400_000;

pub enum DialectSource {
    OpenCode,
    Antigravity,
    ClaudeCode,
    Codex,
    CapCode,

    pub fn label(): []const u8 {
        return switch (_) {
            .OpenCode => "opencode",
            .Antigravity => "antigravity",
            .ClaudeCode => "claude-code",
            .Codex => "codex",
            .CapCode => "capcode",
        };
    }
}

pub enum NormalizedEventKind {
    TextDelta,
    ThoughtDelta,
    ToolStart,
    ToolOutput,
    ToolEnd,
    ApprovalRequest,
    RateLimit,
    ProviderError,
    SessionWrongFolder,
    ChildSession,
    BackgroundShell,
    GoalUpdate,
    ContextUsage,
    TurnFinished,
    Ignored,
}

pub struct NormalizedDialectEvent {
    pub source: DialectSource,
    pub kind: NormalizedEventKind,
    pub session_id: OwnedStr,
    pub call_id: OwnedStr,
    pub tool_name: OwnedStr,
    pub text: OwnedStr,
    pub exit_code: i32,
    pub has_exit_code: bool,
    pub resets_at_ms: i64,
    pub retry_after_ms: i64,
    pub input_tokens: u64,
    pub output_tokens: u64,
    pub is_background: bool,
    pub needs_approval: bool,

    pub static fn init(
        alloc: std.mem.Allocator,
        source: DialectSource,
        kind: NormalizedEventKind,
    ): NormalizedDialectEvent {
        return NormalizedDialectEvent{
            source: source,
            kind: kind,
            session_id: OwnedStr.init(alloc),
            call_id: OwnedStr.init(alloc),
            tool_name: OwnedStr.init(alloc),
            text: OwnedStr.init(alloc),
            exit_code: 0,
            has_exit_code: false,
            resets_at_ms: 0,
            retry_after_ms: 0,
            input_tokens: 0,
            output_tokens: 0,
            is_background: false,
            needs_approval: false,
        };
    }

    pub fn deinit(*_) {
        _.session_id.deinit();
        _.call_id.deinit();
        _.tool_name.deinit();
        _.text.deinit();
    }

    ~init() {
        _.deinit();
    }
}

// ============================================================================
// Pure-CP ASCII & Substring Helpers (zero-alloc)
// ============================================================================

fn toLowerAscii(c: u8): u8 {
    if (c >= 'A' && c <= 'Z') return c + 32;
    return c;
}

fn isAsciiAlpha(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

fn isAsciiDigit(c: u8): bool {
    return c >= '0' && c <= '9';
}

fn isAsciiWord(c: u8): bool {
    return isAsciiAlpha(c) || isAsciiDigit(c) || c == '_';
}

fn isAsciiSpace(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

fn trimAscii(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len && isAsciiSpace(s[start])) {
        start += 1;
    }
    let end: usize = s.len;
    while (end > start && isAsciiSpace(s[end - 1])) {
        end -= 1;
    }
    return s[start..end];
}

fn eqBytes(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) return false;
        i += 1;
    }
    return true;
}

fn eqIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        if (toLowerAscii(a[i]) != toLowerAscii(b[i])) return false;
        i += 1;
    }
    return true;
}

fn hasPrefix(s: []const u8, prefix: []const u8): bool {
    if (s.len < prefix.len) return false;
    return eqBytes(s[0..prefix.len], prefix);
}

fn hasPrefixIgnoreCase(s: []const u8, prefix: []const u8): bool {
    if (s.len < prefix.len) return false;
    return eqIgnoreCase(s[0..prefix.len], prefix);
}

fn containsBytes(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    if (haystack.len < needle.len) return false;
    let i: usize = 0;
    const limit = haystack.len - needle.len + 1;
    while (i < limit) {
        if (eqBytes(haystack[i .. i + needle.len], needle)) return true;
        i += 1;
    }
    return false;
}

fn containsIgnoreCase(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    if (haystack.len < needle.len) return false;
    let i: usize = 0;
    const limit = haystack.len - needle.len + 1;
    while (i < limit) {
        if (eqIgnoreCase(haystack[i .. i + needle.len], needle)) return true;
        i += 1;
    }
    return false;
}

fn hexNibble(c: u8): u8? {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return null;
}

fn isHexChar(c: u8): bool {
    return hexNibble(c) != null;
}

fn isUuid36(s: []const u8): bool {
    if (s.len != 36) return false;
    let i: usize = 0;
    while (i < 36) {
        if (i == 8 || i == 13 || i == 18 || i == 23) {
            if (s[i] != '-') return false;
        } else {
            if (!isHexChar(s[i])) return false;
        }
        i += 1;
    }
    return true;
}

// ============================================================================
// Pure-CP Quota Reset Duration Parser (`provider-reset-wait.ts` parity)
// ============================================================================

struct UnitMatch {
    unit_ms: i64,
    consumed: usize,
}

fn matchDurationUnit(s: []const u8): UnitMatch? {
    const names: [21][]const u8 = [
        "milliseconds", "millisecond", "ms",
        "days", "day", "d",
        "hours", "hour", "hrs", "hr", "h",
        "minutes", "minute", "mins", "min", "m",
        "seconds", "second", "secs", "sec", "s",
    ];
    const scales: [21]i64 = [
        1, 1, 1,
        MS_PER_DAY, MS_PER_DAY, MS_PER_DAY,
        MS_PER_HOUR, MS_PER_HOUR, MS_PER_HOUR, MS_PER_HOUR, MS_PER_HOUR,
        MS_PER_MINUTE, MS_PER_MINUTE, MS_PER_MINUTE, MS_PER_MINUTE, MS_PER_MINUTE,
        MS_PER_SECOND, MS_PER_SECOND, MS_PER_SECOND, MS_PER_SECOND, MS_PER_SECOND,
    ];

    let idx: usize = 0;
    while (idx < names.len) {
        const nm = names[idx];
        if (hasPrefixIgnoreCase(s, nm)) {
            if (s.len == nm.len || !isAsciiAlpha(s[nm.len])) {
                return UnitMatch{
                    unit_ms: scales[idx],
                    consumed: nm.len,
                };
            }
        }
        idx += 1;
    }
    return null;
}

fn parseWaitAfterLead(after_lead: []const u8): i64? {
    let pos: usize = 0;
    let total_ms: i64 = 0;
    let parts: usize = 0;

    while (pos < after_lead.len && parts < DIALECT_MAX_RESET_PARTS) {
        const start_pos = pos;
        let int_digits: usize = 0;
        let int_val: i64 = 0;
        while (pos < after_lead.len && isAsciiDigit(after_lead[pos]) && int_digits < 9) {
            int_val = int_val * 10 + ((after_lead[pos] - '0') as i64);
            pos += 1;
            int_digits += 1;
        }
        if (int_digits == 0) {
            pos = start_pos;
            break;
        }

        // Optional fractional part (e.g. "1.5h" or "2.5s")
        let frac_num: i64 = 0;
        let frac_den: i64 = 1;
        if (pos < after_lead.len && after_lead[pos] == '.' && pos + 1 < after_lead.len && isAsciiDigit(after_lead[pos + 1])) {
            pos += 1;
            let frac_digits: usize = 0;
            while (pos < after_lead.len && isAsciiDigit(after_lead[pos]) && frac_digits < 6) {
                frac_num = frac_num * 10 + ((after_lead[pos] - '0') as i64);
                frac_den *= 10;
                pos += 1;
                frac_digits += 1;
            }
            while (pos < after_lead.len && isAsciiDigit(after_lead[pos])) {
                pos += 1;
            }
        }

        // Optional spaces before unit
        while (pos < after_lead.len && isAsciiSpace(after_lead[pos])) {
            pos += 1;
        }

        const unit_opt = matchDurationUnit(after_lead[pos..]);
        if (u := unit_opt) {
            pos += u.consumed;
            const whole_ms = std.math.mul(i64, int_val, u.unit_ms) catch return null;
            const frac_ms = @divTrunc(frac_num * u.unit_ms, frac_den);
            const part_ms = std.math.add(i64, whole_ms, frac_ms) catch return null;
            total_ms = std.math.add(i64, total_ms, part_ms) catch return null;
            parts += 1;

            // Optional separator: whitespace, ',', 'and', whitespace
            while (pos < after_lead.len && isAsciiSpace(after_lead[pos])) {
                pos += 1;
            }
            if (pos < after_lead.len && after_lead[pos] == ',') {
                pos += 1;
            }
            while (pos < after_lead.len && isAsciiSpace(after_lead[pos])) {
                pos += 1;
            }
            if (hasPrefixIgnoreCase(after_lead[pos..], "and") &&
                (pos + 3 == after_lead.len || !isAsciiAlpha(after_lead[pos + 3])))
            {
                pos += 3;
                while (pos < after_lead.len && isAsciiSpace(after_lead[pos])) {
                    pos += 1;
                }
            }
        } else {
            pos = start_pos;
            break;
        }
    }

    if (parts > 0 && total_ms > 0) return total_ms;
    return null;
}

fn matchResetLeadAt(text: []const u8, pos: usize): usize? {
    if (pos > 0 && isAsciiWord(text[pos - 1])) return null;
    const leads: [6][]const u8 = [
        "resets in",
        "reset in",
        "resets after",
        "reset after",
        "retry in",
        "try again in",
    ];
    let idx: usize = 0;
    while (idx < leads.len) {
        const lead = leads[idx];
        if (hasPrefixIgnoreCase(text[pos..], lead)) {
            let cur = pos + lead.len;
            if (cur < text.len && isAsciiSpace(text[cur])) {
                while (cur < text.len && isAsciiSpace(text[cur])) {
                    cur += 1;
                }
                if (cur < text.len && text[cur] == '~') {
                    cur += 1;
                    while (cur < text.len && isAsciiSpace(text[cur])) {
                        cur += 1;
                    }
                }
                return cur;
            }
        }
        idx += 1;
    }
    return null;
}

/// Parses provider reset durations such as "Resets in 1h23m45s", "Resets in 15m30s",
/// "Resets in 45s", "Please retry in 3 hours, and 5 minutes", or "Try again in ~500ms".
pub fn parseQuotaResetDurationMs(text: []const u8): i64? {
    let i: usize = 0;
    while (i < text.len) {
        if (after_pos := matchResetLeadAt(text, i)) {
            if (dur := parseWaitAfterLead(text[after_pos..])) {
                return dur;
            }
        }
        i += 1;
    }
    return null;
}

// ============================================================================
// Pure-CP Zero-Alloc JSON Scanner & Field Extractor
// ============================================================================

struct JsonSpan {
    start: usize,
    end: usize,
}

fn skipWs(s: []const u8, start: usize): usize {
    let i = start;
    while (i < s.len && isAsciiSpace(s[i])) {
        i += 1;
    }
    return i;
}

fn scanJsonStringEnd(s: []const u8, quote_pos: usize): usize? {
    if (quote_pos >= s.len || s[quote_pos] != '"') return null;
    let i = quote_pos + 1;
    while (i < s.len) {
        const c = s[i];
        if (c == '\\') {
            i += 2;
            continue;
        }
        if (c == '"') return i + 1;
        i += 1;
    }
    return null;
}

fn scanJsonValueEnd(s: []const u8, start: usize): usize? {
    const pos = skipWs(s, start);
    if (pos >= s.len) return null;
    const ch = s[pos];
    if (ch == '"') {
        return scanJsonStringEnd(s, pos);
    }
    if (ch == '{' || ch == '[') {
        let depth: usize = 0;
        let i = pos;
        while (i < s.len) {
            const c = s[i];
            if (c == '"') {
                const str_end = scanJsonStringEnd(s, i) ?? return null;
                i = str_end;
                continue;
            }
            if (c == '{' || c == '[') {
                depth += 1;
            } else if (c == '}' || c == ']') {
                if (depth == 0) return null;
                depth -= 1;
                if (depth == 0) return i + 1;
            }
            i += 1;
        }
        return null;
    }
    // Primitive: number, true, false, null
    let i = pos;
    while (i < s.len) {
        const c = s[i];
        if (c == ',' || c == '}' || c == ']' || isAsciiSpace(c)) break;
        i += 1;
    }
    if (i == pos) return null;
    return i;
}

fn jsonQuotedMatchesKey(raw_quoted: []const u8, key: []const u8): bool {
    if (raw_quoted.len < 2 || raw_quoted[0] != '"' || raw_quoted[raw_quoted.len - 1] != '"') {
        return false;
    }
    return eqBytes(raw_quoted[1 .. raw_quoted.len - 1], key);
}

/// Finds a direct property of a JSON object slice `{ ... }`.
fn findObjectField(obj: []const u8, key: []const u8): JsonSpan? {
    const start = skipWs(obj, 0);
    if (start >= obj.len || obj[start] != '{') return null;
    let i = skipWs(obj, start + 1);
    while (i < obj.len) {
        if (obj[i] == '}') return null;
        if (obj[i] == ',') {
            i = skipWs(obj, i + 1);
            continue;
        }
        if (obj[i] != '"') return null;
        const key_end = scanJsonStringEnd(obj, i) ?? return null;
        const key_token = obj[i..key_end];
        i = skipWs(obj, key_end);
        if (i >= obj.len || obj[i] != ':') return null;
        const val_start = skipWs(obj, i + 1);
        const val_end = scanJsonValueEnd(obj, val_start) ?? return null;
        if (jsonQuotedMatchesKey(key_token, key)) {
            return JsonSpan{ start: val_start, end: val_end };
        }
        i = skipWs(obj, val_end);
    }
    return null;
}

/// Searches any JSON object/array slice for the first property named `key` (ignoring string contents).
fn findDeepField(json: []const u8, key: []const u8): JsonSpan? {
    let i: usize = 0;
    while (i < json.len) {
        const c = json[i];
        if (c == '"') {
            const key_end = scanJsonStringEnd(json, i) ?? return null;
            const after_key = skipWs(json, key_end);
            if (after_key < json.len && json[after_key] == ':') {
                const val_start = skipWs(json, after_key + 1);
                if (jsonQuotedMatchesKey(json[i..key_end], key)) {
                    const val_end = scanJsonValueEnd(json, val_start) ?? return null;
                    return JsonSpan{ start: val_start, end: val_end };
                }
                i = val_start;
                continue;
            }
            i = key_end;
            continue;
        }
        i += 1;
    }
    return null;
}

fn findFieldSlice(obj: []const u8, key: []const u8): ([]const u8)? {
    if (sp := findObjectField(obj, key)) {
        return obj[sp.start..sp.end];
    }
    return null;
}

fn findDeepFieldSlice(json: []const u8, key: []const u8): ([]const u8)? {
    if (sp := findDeepField(json, key)) {
        return json[sp.start..sp.end];
    }
    return null;
}

fn appendUtf8Codepoint(dst: *OwnedStr, cp: u32): void! {
    if (cp <= 0x7F) {
        dst.appendByte(cp as u8)?;
    } else if (cp <= 0x7FF) {
        dst.appendByte((0xC0 | ((cp >> 6) & 0x1F)) as u8)?;
        dst.appendByte((0x80 | (cp & 0x3F)) as u8)?;
    } else if (cp <= 0xFFFF) {
        dst.appendByte((0xE0 | ((cp >> 12) & 0x0F)) as u8)?;
        dst.appendByte((0x80 | ((cp >> 6) & 0x3F)) as u8)?;
        dst.appendByte((0x80 | (cp & 0x3F)) as u8)?;
    } else {
        dst.appendByte((0xF0 | ((cp >> 18) & 0x07)) as u8)?;
        dst.appendByte((0x80 | ((cp >> 12) & 0x3F)) as u8)?;
        dst.appendByte((0x80 | ((cp >> 6) & 0x3F)) as u8)?;
        dst.appendByte((0x80 | (cp & 0x3F)) as u8)?;
    }
}

fn decodeJsonStringInto(raw: []const u8, dst: *OwnedStr): void! {
    dst.clear();
    if (raw.len < 2 || raw[0] != '"' || raw[raw.len - 1] != '"') {
        dst.appendSlice(raw)?;
        return;
    }
    const inner = raw[1 .. raw.len - 1];
    let i: usize = 0;
    while (i < inner.len) {
        if (inner[i] == '\\' && i + 1 < inner.len) {
            const esc = inner[i + 1];
            if (esc == '"') {
                dst.appendByte('"')?;
                i += 2;
            } else if (esc == '\\') {
                dst.appendByte('\\')?;
                i += 2;
            } else if (esc == '/') {
                dst.appendByte('/')?;
                i += 2;
            } else if (esc == 'n') {
                dst.appendByte('\n')?;
                i += 2;
            } else if (esc == 'r') {
                dst.appendByte('\r')?;
                i += 2;
            } else if (esc == 't') {
                dst.appendByte('\t')?;
                i += 2;
            } else if (esc == 'b') {
                dst.appendByte(0x08)?;
                i += 2;
            } else if (esc == 'f') {
                dst.appendByte(0x0C)?;
                i += 2;
            } else if (esc == 'u' && i + 5 < inner.len) {
                const h0 = hexNibble(inner[i + 2]);
                const h1 = hexNibble(inner[i + 3]);
                const h2 = hexNibble(inner[i + 4]);
                const h3 = hexNibble(inner[i + 5]);
                if (h0 != null && h1 != null && h2 != null && h3 != null) {
                    const cp: u32 = ((h0.? as u32) << 12) | ((h1.? as u32) << 8) | ((h2.? as u32) << 4) | (h3.? as u32);
                    appendUtf8Codepoint(dst, cp)?;
                    i += 6;
                } else {
                    dst.appendByte(inner[i])?;
                    i += 1;
                }
            } else {
                dst.appendByte(esc)?;
                i += 2;
            }
        } else {
            dst.appendByte(inner[i])?;
            i += 1;
        }
    }
}

fn parseJsonI64(raw: []const u8): i64? {
    const trimmed = trimAscii(raw);
    if (trimmed.len == 0) return null;
    let neg = false;
    let i: usize = 0;
    if (trimmed[0] == '-') {
        neg = true;
        i = 1;
    } else if (trimmed[0] == '+') {
        i = 1;
    }
    if (i >= trimmed.len || !isAsciiDigit(trimmed[i])) return null;
    let acc: i64 = 0;
    while (i < trimmed.len && isAsciiDigit(trimmed[i])) {
        const d = (trimmed[i] - '0') as i64;
        acc = std.math.mul(i64, acc, 10) catch return null;
        acc = std.math.add(i64, acc, d) catch return null;
        i += 1;
    }
    if (i < trimmed.len && trimmed[i] == '.') {
        i += 1;
        while (i < trimmed.len && isAsciiDigit(trimmed[i])) {
            i += 1;
        }
    }
    if (i != trimmed.len) return null;
    return if (neg) -acc else acc;
}

fn parseJsonU64(raw: []const u8): u64? {
    const trimmed = trimAscii(raw);
    if (trimmed.len == 0) return null;
    let i: usize = 0;
    if (!isAsciiDigit(trimmed[0])) return null;
    let acc: u64 = 0;
    while (i < trimmed.len && isAsciiDigit(trimmed[i])) {
        const d = (trimmed[i] - '0') as u64;
        acc = std.math.mul(u64, acc, 10) catch return null;
        acc = std.math.add(u64, acc, d) catch return null;
        i += 1;
    }
    if (i != trimmed.len) return null;
    return acc;
}

fn parseJsonBool(raw: []const u8): bool? {
    const trimmed = trimAscii(raw);
    if (eqBytes(trimmed, "true")) return true;
    if (eqBytes(trimmed, "false")) return false;
    return null;
}

fn isJsonString(raw: []const u8): bool {
    return raw.len >= 2 && raw[0] == '"' && raw[raw.len - 1] == '"';
}

fn jsonStrEq(raw: []const u8, expected: []const u8): bool {
    return jsonQuotedMatchesKey(raw, expected);
}

fn setOwnedFromJsonStr(dst: *OwnedStr, raw: []const u8): void! {
    if (isJsonString(raw)) {
        decodeJsonStringInto(raw, dst)?;
    } else {
        dst.clear();
        dst.appendSlice(raw)?;
    }
}

fn setOwnedSlice(dst: *OwnedStr, src: []const u8): void! {
    dst.clear();
    dst.appendSlice(src)?;
}

// ============================================================================
// 1. OpenCode Dialect Normalizer (`opencode-dialect.ts` parity)
// ============================================================================

fn isProviderBillingRefusalText(text: []const u8): bool {
    return containsIgnoreCase(text, "billing") ||
        containsIgnoreCase(text, "payment required") ||
        containsIgnoreCase(text, "insufficient credit") ||
        containsIgnoreCase(text, "insufficient balance") ||
        containsIgnoreCase(text, "credit balance is too low") ||
        containsIgnoreCase(text, "spend limit");
}

fn parseFieldI64(obj: []const u8, key: []const u8): i64? {
    if (s := findFieldSlice(obj, key)) return parseJsonI64(s);
    return null;
}

fn parseDeepFieldI64(json: []const u8, key: []const u8): i64? {
    if (s := findDeepFieldSlice(json, key)) return parseJsonI64(s);
    return null;
}

fn parseFieldBool(obj: []const u8, key: []const u8): bool {
    if (s := findFieldSlice(obj, key)) {
        return parseJsonBool(s) ?? false;
    }
    return false;
}

fn isOpenCodeProviderErrorName(name_raw: []const u8): bool {
    const names: [15][]const u8 = [
        "APIError",
        "provider.error",
        "provider.rate-limit",
        "provider.quota",
        "provider.chatgpt-limit",
        "provider.free-limit",
        "provider.budget-limit",
        "provider.model-budget-limit",
        "provider.go-limit",
        "provider.transport",
        "provider.internal",
        "provider.invalid-output",
        "provider.invalid-request",
        "provider.unknown",
        "provider.timeout",
    ];
    let i: usize = 0;
    while (i < names.len) {
        if (jsonStrEq(name_raw, names[i])) return true;
        i += 1;
    }
    return false;
}

fn extractUsageTokens(json: []const u8, ev: *NormalizedDialectEvent) {
    if (usage_obj := findDeepFieldSlice(json, "usage")) {
        if (in_raw := findObjectField(usage_obj, "input_tokens")) {
            if (v := parseJsonU64(usage_obj[in_raw.start..in_raw.end])) {
                ev.input_tokens = v;
            }
        } else if (in_raw2 := findObjectField(usage_obj, "inputTokens")) {
            if (v := parseJsonU64(usage_obj[in_raw2.start..in_raw2.end])) {
                ev.input_tokens = v;
            }
        }
        if (out_raw := findObjectField(usage_obj, "output_tokens")) {
            if (v := parseJsonU64(usage_obj[out_raw.start..out_raw.end])) {
                ev.output_tokens = v;
            }
        } else if (out_raw2 := findObjectField(usage_obj, "outputTokens")) {
            if (v := parseJsonU64(usage_obj[out_raw2.start..out_raw2.end])) {
                ev.output_tokens = v;
            }
        }
    } else {
        if (in_raw := findDeepFieldSlice(json, "input_tokens")) {
            if (v := parseJsonU64(in_raw)) ev.input_tokens = v;
        } else if (in_raw2 := findDeepFieldSlice(json, "inputTokens")) {
            if (v := parseJsonU64(in_raw2)) ev.input_tokens = v;
        }
        if (out_raw := findDeepFieldSlice(json, "output_tokens")) {
            if (v := parseJsonU64(out_raw)) ev.output_tokens = v;
        } else if (out_raw2 := findDeepFieldSlice(json, "outputTokens")) {
            if (v := parseJsonU64(out_raw2)) ev.output_tokens = v;
        }
    }
}

pub fn normalizeOpenCodeLine(
    alloc: std.mem.Allocator,
    line: []const u8,
    now_ms: i64,
): NormalizedDialectEvent! {
    let ev = NormalizedDialectEvent.init(alloc, .OpenCode, .Ignored);
    const trimmed = trimAscii(line);
    if (trimmed.len == 0) return ev;

    if (trimmed[0] != '{') {
        if (dur := parseQuotaResetDurationMs(trimmed)) {
            ev.kind = .RateLimit;
            ev.retry_after_ms = dur;
            ev.resets_at_ms = now_ms + dur;
            setOwnedSlice(*ev.text, trimmed)?;
            return ev;
        }
        return ev;
    }

    // Common metadata extraction
    if (sid := findDeepFieldSlice(trimmed, "sessionId")) {
        if (isJsonString(sid)) setOwnedFromJsonStr(*ev.session_id, sid)?;
    } else if (sid2 := findDeepFieldSlice(trimmed, "session_id")) {
        if (isJsonString(sid2)) setOwnedFromJsonStr(*ev.session_id, sid2)?;
    }
    if (cid := findDeepFieldSlice(trimmed, "toolCallId")) {
        if (isJsonString(cid)) setOwnedFromJsonStr(*ev.call_id, cid)?;
    }
    if (tname := findDeepFieldSlice(trimmed, "toolName")) {
        if (isJsonString(tname)) setOwnedFromJsonStr(*ev.tool_name, tname)?;
    } else if (title := findDeepFieldSlice(trimmed, "title")) {
        if (isJsonString(title)) setOwnedFromJsonStr(*ev.tool_name, title)?;
    }

    // 1. JSON-RPC error object checks (sessionInOtherFolder, provider.quota, provider.rate-limit, provider errors)
    if (err_obj := findObjectField(trimmed, "error")) {
        const err_slice = trimmed[err_obj.start..err_obj.end];
        const err_code = parseFieldI64(err_slice, "code");
        if (msg := findObjectField(err_slice, "message")) {
            setOwnedFromJsonStr(*ev.text, err_slice[msg.start..msg.end])?;
        }
        const data_slice = findFieldSlice(err_slice, "data") ?? err_slice;

        // OpenCode 2.x sessionInOtherFolder (-32602 with sessionId + cwd)
        if (err_code != null && err_code.? == -32602) {
            const has_sid = findObjectField(data_slice, "sessionId") != null;
            const has_cwd = findObjectField(data_slice, "cwd") != null;
            if (has_sid && has_cwd) {
                ev.kind = .SessionWrongFolder;
                if (dsid := findFieldSlice(data_slice, "sessionId")) {
                    setOwnedFromJsonStr(*ev.session_id, dsid)?;
                }
                if (ev.text.isEmpty()) {
                    if (dcwd := findFieldSlice(data_slice, "cwd")) {
                        setOwnedFromJsonStr(*ev.text, dcwd)?;
                    }
                }
                return ev;
            }
        }

        // OpenCode provider.quota / provider.rate-limit / status 402 / APIError / provider.*
        const status_val = parseFieldI64(data_slice, "status");
        if (ename := findFieldSlice(data_slice, "errorName")) {
            const is_quota_or_rl = jsonStrEq(ename, "provider.quota") || jsonStrEq(ename, "provider.rate-limit");
            const is_billing_402 = (status_val != null && status_val.? == 402) || isProviderBillingRefusalText(ev.text.asSlice());
            if (is_quota_or_rl && !is_billing_402) {
                ev.kind = .RateLimit;
                let has_reset = false;
                let has_retry = false;
                if (ra := findFieldSlice(data_slice, "resetsAt")) {
                    if (v := parseJsonI64(ra)) {
                        ev.resets_at_ms = v;
                        has_reset = true;
                    }
                }
                if (rt := findFieldSlice(data_slice, "retryAfterMs")) {
                    if (v := parseJsonI64(rt)) {
                        if (v >= 0) {
                            ev.retry_after_ms = v;
                            has_retry = true;
                        }
                    }
                }
                if (!has_reset && has_retry) {
                    ev.resets_at_ms = now_ms + ev.retry_after_ms;
                } else if (has_reset && !has_retry && ev.resets_at_ms > now_ms) {
                    ev.retry_after_ms = ev.resets_at_ms - now_ms;
                } else if (!has_reset && !has_retry) {
                    if (dur := parseQuotaResetDurationMs(ev.text.asSlice())) {
                        ev.retry_after_ms = dur;
                        ev.resets_at_ms = now_ms + dur;
                    }
                }
                return ev;
            }
            if (isOpenCodeProviderErrorName(ename) || is_billing_402) {
                ev.kind = .ProviderError;
                if (ev.text.isEmpty()) setOwnedFromJsonStr(*ev.text, ename)?;
                return ev;
            }
        } else if (status_val != null && status_val.? == 402) {
            ev.kind = .ProviderError;
            return ev;
        } else if (status_val != null && status_val.? == 429) {
            ev.kind = .RateLimit;
            if (dur := parseQuotaResetDurationMs(ev.text.asSlice())) {
                ev.retry_after_ms = dur;
                ev.resets_at_ms = now_ms + dur;
            }
            return ev;
        }
    }

    // Also allow flattened top-level OpenCode error payloads (without JSON-RPC envelope)
    if (ename_top := findFieldSlice(trimmed, "errorName")) {
        const status_top = parseFieldI64(trimmed, "status");
        if (msg := findFieldSlice(trimmed, "message")) {
            setOwnedFromJsonStr(*ev.text, msg)?;
        }
        const is_quota_or_rl = jsonStrEq(ename_top, "provider.quota") || jsonStrEq(ename_top, "provider.rate-limit");
        const is_billing_402 = (status_top != null && status_top.? == 402) || isProviderBillingRefusalText(ev.text.asSlice());
        if (is_quota_or_rl && !is_billing_402) {
            ev.kind = .RateLimit;
            if (ra := findFieldSlice(trimmed, "resetsAt")) {
                if (v := parseJsonI64(ra)) ev.resets_at_ms = v;
            }
            if (rt := findFieldSlice(trimmed, "retryAfterMs")) {
                if (v := parseJsonI64(rt)) {
                    if (v >= 0) ev.retry_after_ms = v;
                }
            }
            if (ev.resets_at_ms == 0 && ev.retry_after_ms > 0) {
                ev.resets_at_ms = now_ms + ev.retry_after_ms;
            } else if (ev.retry_after_ms == 0 && ev.resets_at_ms > now_ms) {
                ev.retry_after_ms = ev.resets_at_ms - now_ms;
            }
            return ev;
        }
        if (isOpenCodeProviderErrorName(ename_top) || is_billing_402) {
            ev.kind = .ProviderError;
            if (ev.text.isEmpty()) setOwnedFromJsonStr(*ev.text, ename_top)?;
            return ev;
        }
    }

    // 2. Method-level dispatch: child session, permission request
    if (method := findFieldSlice(trimmed, "method")) {
        if (jsonStrEq(method, "opencode/session/child_update") ||
            jsonStrEq(method, "_opencode/session/child_update"))
        {
            ev.kind = .ChildSession;
            if (csid := findDeepFieldSlice(trimmed, "childSessionId")) {
                setOwnedFromJsonStr(*ev.session_id, csid)?;
            }
            if (st := findDeepFieldSlice(trimmed, "status")) {
                setOwnedFromJsonStr(*ev.text, st)?;
            } else if (t := findDeepFieldSlice(trimmed, "title")) {
                setOwnedFromJsonStr(*ev.text, t)?;
            }
            return ev;
        }
        if (jsonStrEq(method, "session/request_permission") ||
            containsIgnoreCase(method, "elicitation") ||
            containsIgnoreCase(method, "permission"))
        {
            ev.kind = .ApprovalRequest;
            ev.needs_approval = true;
            if (msg := findDeepFieldSlice(trimmed, "message")) {
                setOwnedFromJsonStr(*ev.text, msg)?;
            } else if (t := findDeepFieldSlice(trimmed, "title")) {
                setOwnedFromJsonStr(*ev.text, t)?;
            }
            return ev;
        }
    }

    // 3. Session updates (goal, retry, tool_call / tool_call_update, chunks, usage)
    const update_slice = findDeepFieldSlice(trimmed, "update") ?? trimmed;
    if (su := findFieldSlice(update_slice, "sessionUpdate")) {
        if (jsonStrEq(su, "session_info_update")) {
            if (meta_obj := findFieldSlice(update_slice, "_meta")) {
                // Goal updates (`opencode/goal`)
                if (goal := findFieldSlice(meta_obj, "opencode/goal")) {
                    ev.kind = .GoalUpdate;
                    if (eqBytes(trimAscii(goal), "null")) {
                        setOwnedSlice(*ev.text, "cleared")?;
                    } else {
                        if (gid := findFieldSlice(goal, "id")) {
                            setOwnedFromJsonStr(*ev.call_id, gid)?;
                        }
                        if (obj := findFieldSlice(goal, "objective")) {
                            setOwnedFromJsonStr(*ev.text, obj)?;
                        } else if (st := findFieldSlice(goal, "status")) {
                            setOwnedFromJsonStr(*ev.text, st)?;
                        }
                    }
                    return ev;
                }
                // Scheduled provider retry (`opencode/retry`)
                if (retry_val := findFieldSlice(meta_obj, "opencode/retry")) {
                    if (!eqBytes(trimAscii(retry_val), "null")) {
                        if (err_inner := findFieldSlice(retry_val, "error")) {
                            if (msg := findFieldSlice(err_inner, "message")) {
                                setOwnedFromJsonStr(*ev.text, msg)?;
                            }
                            if (et := findFieldSlice(err_inner, "type")) {
                                if (jsonStrEq(et, "provider.rate-limit") || jsonStrEq(et, "provider.quota")) {
                                    ev.kind = .RateLimit;
                                    return ev;
                                }
                            }
                        }
                        ev.kind = .ProviderError;
                        return ev;
                    }
                }
            }
        }

        if (jsonStrEq(su, "tool_call") || jsonStrEq(su, "tool_call_update")) {
            const status_raw = findFieldSlice(update_slice, "status");
            const raw_out = findFieldSlice(update_slice, "rawOutput");
            let has_text_out = false;

            if (ro := raw_out) {
                // Extract direct output/stdout/exitCode
                if (out_s := findFieldSlice(ro, "output")) {
                    if (isJsonString(out_s)) {
                        setOwnedFromJsonStr(*ev.text, out_s)?;
                        has_text_out = true;
                    }
                } else if (stdout_s := findFieldSlice(ro, "stdout")) {
                    if (isJsonString(stdout_s)) {
                        setOwnedFromJsonStr(*ev.text, stdout_s)?;
                        has_text_out = true;
                    }
                }
                if (ec := findFieldSlice(ro, "exitCode")) {
                    if (v := parseJsonI64(ec)) {
                        ev.exit_code = v as i32;
                        ev.has_exit_code = true;
                    }
                } else if (ec2 := findFieldSlice(ro, "exit_code")) {
                    if (v := parseJsonI64(ec2)) {
                        ev.exit_code = v as i32;
                        ev.has_exit_code = true;
                    }
                }

                // Normalize OpenCode rawOutput.metadata.{exit, output, shellID, status}
                if (md := findFieldSlice(ro, "metadata")) {
                    if (!has_text_out) {
                        if (mo := findFieldSlice(md, "output")) {
                            if (isJsonString(mo)) {
                                setOwnedFromJsonStr(*ev.text, mo)?;
                                has_text_out = true;
                            }
                        }
                    }
                    if (!ev.has_exit_code) {
                        if (me := findFieldSlice(md, "exit")) {
                            if (v := parseJsonI64(me)) {
                                ev.exit_code = v as i32;
                                ev.has_exit_code = true;
                            }
                        }
                    }
                    if (shell_id := findFieldSlice(md, "shellID")) {
                        if (isJsonString(shell_id)) {
                            ev.is_background = true;
                            ev.kind = .BackgroundShell;
                            setOwnedFromJsonStr(*ev.call_id, shell_id)?;
                            if (ev.text.isEmpty()) {
                                if (ms := findFieldSlice(md, "status")) {
                                    setOwnedFromJsonStr(*ev.text, ms)?;
                                }
                            }
                            return ev;
                        }
                    }
                }
            }

            if (st := status_raw) {
                if (jsonStrEq(st, "completed") || jsonStrEq(st, "failed")) {
                    ev.kind = .ToolEnd;
                    return ev;
                }
            }
            if (ev.has_exit_code) {
                ev.kind = .ToolEnd;
                return ev;
            }
            if (has_text_out) {
                ev.kind = .ToolOutput;
                return ev;
            }
            ev.kind = if (jsonStrEq(su, "tool_call")) .ToolStart else .ToolOutput;
            return ev;
        }

        if (jsonStrEq(su, "agent_message_chunk")) {
            ev.kind = .TextDelta;
            if (content := findFieldSlice(update_slice, "content")) {
                if (t := findFieldSlice(content, "text")) {
                    setOwnedFromJsonStr(*ev.text, t)?;
                }
            }
            return ev;
        }
        if (jsonStrEq(su, "agent_thought_chunk")) {
            ev.kind = .ThoughtDelta;
            if (content := findFieldSlice(update_slice, "content")) {
                if (t := findFieldSlice(content, "text")) {
                    setOwnedFromJsonStr(*ev.text, t)?;
                }
            }
            return ev;
        }
        if (jsonStrEq(su, "usage_update")) {
            ev.kind = .ContextUsage;
            extractUsageTokens(update_slice, *ev);
            return ev;
        }
    }

    // 4. Turn completion (`stopReason`)
    if (sr := findDeepFieldSlice(trimmed, "stopReason")) {
        if (jsonStrEq(sr, "rate_limit")) {
            ev.kind = .RateLimit;
            return ev;
        }
        if (jsonStrEq(sr, "end_turn") || jsonStrEq(sr, "completed") || jsonStrEq(sr, "max_tokens")) {
            ev.kind = .TurnFinished;
            setOwnedFromJsonStr(*ev.text, sr)?;
            extractUsageTokens(trimmed, *ev);
            return ev;
        }
    }

    return ev;
}

// ============================================================================
// 2. Antigravity (`agy`) Dialect Normalizer (`antigravity-dialect.ts` parity)
// ============================================================================

fn isAntigravityQuotaNoticeText(text: []const u8): bool {
    if (text.len == 0 || text.len > DIALECT_MAX_NOTICE_BYTES) return false;
    return containsIgnoreCase(text, "individual quota reached") ||
        containsIgnoreCase(text, "third-party quota reached") ||
        containsIgnoreCase(text, "weekly quota reached") ||
        containsIgnoreCase(text, "usage limit reached") ||
        containsIgnoreCase(text, "quota limit reached") ||
        containsIgnoreCase(text, "usage limit has been reached") ||
        containsIgnoreCase(text, "exhausted your quota") ||
        containsIgnoreCase(text, "exhausted your capacity") ||
        containsIgnoreCase(text, "prepaid balance is insufficient") ||
        containsIgnoreCase(text, "ai credits balance is too low") ||
        containsIgnoreCase(text, "resource_exhausted") ||
        containsIgnoreCase(text, "rate limit");
}

fn isAntigravityExecutorErrorText(text: []const u8): bool {
    if (text.len == 0 || text.len > DIALECT_MAX_NOTICE_BYTES) return false;
    return containsIgnoreCase(text, "agent executor error:") ||
        containsIgnoreCase(text, "failed to construct executor:") ||
        containsIgnoreCase(text, "api key not valid") ||
        containsIgnoreCase(text, "failed to rebuild agent:") ||
        containsIgnoreCase(text, "corrupted thought signature") ||
        containsIgnoreCase(text, "validation_required") ||
        containsIgnoreCase(text, "aiplatform.endpoints.predict") ||
        containsIgnoreCase(text, "cloud code assist api error") ||
        containsIgnoreCase(text, "mediaresolve: request inline media budget exceeded") ||
        containsIgnoreCase(text, "unknown model id:") ||
        containsIgnoreCase(text, "model_placeholder_") ||
        containsIgnoreCase(text, "network issue connecting to the server");
}

fn appendAliasedInputField(
    raw_in: []const u8,
    canonical_key: []const u8,
    alias_a: []const u8,
    alias_b: []const u8,
    alias_c: []const u8,
    dst: *OwnedStr,
    tmp: *OwnedStr,
): void! {
    let found_opt: ([]const u8)? = findFieldSlice(raw_in, canonical_key);
    if (found_opt == null && alias_a.len > 0) found_opt = findFieldSlice(raw_in, alias_a);
    if (found_opt == null && alias_b.len > 0) found_opt = findFieldSlice(raw_in, alias_b);
    if (found_opt == null && alias_c.len > 0) found_opt = findFieldSlice(raw_in, alias_c);
    if (raw_val := found_opt) {
        if (!dst.isEmpty()) dst.appendSlice(" ")?;
        dst.appendSlice(canonical_key)?;
        dst.appendByte('=')?;
        if (isJsonString(raw_val)) {
            decodeJsonStringInto(raw_val, tmp)?;
            dst.appendSlice(tmp.asSlice())?;
        } else {
            dst.appendSlice(raw_val)?;
        }
    }
}

fn normalizeAgyToolInputInto(alloc: std.mem.Allocator, raw_in: []const u8, dst: *OwnedStr): void! {
    let tmp = OwnedStr.init(alloc);
    dst.clear();
    // Canonicalize CommandLine/command_line/commandLine -> command
    appendAliasedInputField(raw_in, "command", "CommandLine", "command_line", "commandLine", dst, *tmp)?;
    // Canonicalize Cwd/WorkingDirectory/working_dir -> cwd
    appendAliasedInputField(raw_in, "cwd", "Cwd", "WorkingDirectory", "working_dir", dst, *tmp)?;
    // Canonicalize Path/AbsolutePath/TargetFile -> file_path
    appendAliasedInputField(raw_in, "file_path", "Path", "TargetFile", "AbsolutePath", dst, *tmp)?;
    // Canonicalize Query/Pattern/Url/DirectoryPath
    appendAliasedInputField(raw_in, "query", "Query", "", "", dst, *tmp)?;
    appendAliasedInputField(raw_in, "pattern", "Pattern", "", "", dst, *tmp)?;
    appendAliasedInputField(raw_in, "url", "Url", "", "", dst, *tmp)?;
    appendAliasedInputField(raw_in, "directory", "DirectoryPath", "SearchDirectory", "", dst, *tmp)?;
    // Fallback to raw_in if no known alias keys matched
    if (dst.isEmpty()) {
        dst.appendSlice(raw_in)?;
    }
}

fn extractChildUuidPrefix(tool_call_id: []const u8, root_sid: []const u8): ([]const u8)? {
    let colon: usize = 0;
    let found = false;
    while (colon < tool_call_id.len) {
        if (tool_call_id[colon] == ':') {
            found = true;
            break;
        }
        colon += 1;
    }
    if (!found || colon == 0 || colon + 1 >= tool_call_id.len) return null;
    const prefix = tool_call_id[0..colon];
    if (!isUuid36(prefix)) return null;
    if (root_sid.len > 0 && eqIgnoreCase(prefix, root_sid)) return null;
    return prefix;
}

pub fn normalizeAntigravityLine(
    alloc: std.mem.Allocator,
    line: []const u8,
    now_ms: i64,
): NormalizedDialectEvent! {
    let ev = NormalizedDialectEvent.init(alloc, .Antigravity, .Ignored);
    const trimmed = trimAscii(line);
    if (trimmed.len == 0) return ev;

    // Raw text / warning-framed notice line (non-JSON)
    if (trimmed[0] != '{') {
        if (isAntigravityQuotaNoticeText(trimmed)) {
            ev.kind = .RateLimit;
            setOwnedSlice(*ev.text, trimmed)?;
            if (dur := parseQuotaResetDurationMs(trimmed)) {
                ev.retry_after_ms = dur;
                ev.resets_at_ms = now_ms + dur;
            }
            return ev;
        }
        if (dur := parseQuotaResetDurationMs(trimmed)) {
            ev.kind = .RateLimit;
            ev.retry_after_ms = dur;
            ev.resets_at_ms = now_ms + dur;
            setOwnedSlice(*ev.text, trimmed)?;
            return ev;
        }
        if (isAntigravityExecutorErrorText(trimmed)) {
            ev.kind = .ProviderError;
            setOwnedSlice(*ev.text, trimmed)?;
            return ev;
        }
        return ev;
    }

    // Extract common identifiers
    if (sid := findDeepFieldSlice(trimmed, "sessionId")) {
        if (isJsonString(sid)) setOwnedFromJsonStr(*ev.session_id, sid)?;
    } else if (sid2 := findDeepFieldSlice(trimmed, "session_id")) {
        if (isJsonString(sid2)) setOwnedFromJsonStr(*ev.session_id, sid2)?;
    }
    if (cid := findDeepFieldSlice(trimmed, "toolCallId")) {
        if (isJsonString(cid)) setOwnedFromJsonStr(*ev.call_id, cid)?;
    }
    if (tname := findDeepFieldSlice(trimmed, "toolName")) {
        if (isJsonString(tname)) setOwnedFromJsonStr(*ev.tool_name, tname)?;
    } else if (nm := findDeepFieldSlice(trimmed, "name")) {
        if (isJsonString(nm)) setOwnedFromJsonStr(*ev.tool_name, nm)?;
    } else if (title := findDeepFieldSlice(trimmed, "title")) {
        if (isJsonString(title)) setOwnedFromJsonStr(*ev.tool_name, title)?;
    }

    // 1. JSON-RPC error object (quota notice or executor/provider error)
    if (err_obj := findFieldSlice(trimmed, "error")) {
        let combined = OwnedStr.init(alloc);
        if (msg := findFieldSlice(err_obj, "message")) {
            decodeJsonStringInto(msg, *ev.text)?;
            combined.appendSlice(ev.text.asSlice())?;
        }
        if (data_s := findFieldSlice(err_obj, "data")) {
            let tmp_d = OwnedStr.init(alloc);
            if (isJsonString(data_s)) {
                decodeJsonStringInto(data_s, *tmp_d)?;
            } else {
                tmp_d.appendSlice(data_s)?;
            }
            if (!combined.isEmpty()) combined.appendByte('\n')?;
            combined.appendSlice(tmp_d.asSlice())?;
            if (ev.text.isEmpty()) setOwnedSlice(*ev.text, tmp_d.asSlice())?;
        }

        const c_slice = combined.asSlice();
        if (isAntigravityQuotaNoticeText(c_slice)) {
            ev.kind = .RateLimit;
            if (dur := parseQuotaResetDurationMs(c_slice)) {
                ev.retry_after_ms = dur;
                ev.resets_at_ms = now_ms + dur;
            }
            return ev;
        }
        if (dur := parseQuotaResetDurationMs(c_slice)) {
            ev.kind = .RateLimit;
            ev.retry_after_ms = dur;
            ev.resets_at_ms = now_ms + dur;
            return ev;
        }
        ev.kind = .ProviderError;
        return ev;
    }

    // 2. Method-level dispatch: elicitation / ask_question / permission / child_update
    if (method := findFieldSlice(trimmed, "method")) {
        if (jsonStrEq(method, "antigravity/session/child_update")) {
            ev.kind = .ChildSession;
            if (csid := findDeepFieldSlice(trimmed, "childSessionId")) {
                setOwnedFromJsonStr(*ev.session_id, csid)?;
            }
            if (err_s := findDeepFieldSlice(trimmed, "error")) {
                setOwnedFromJsonStr(*ev.text, err_s)?;
            } else if (lbl := findDeepFieldSlice(trimmed, "label")) {
                setOwnedFromJsonStr(*ev.text, lbl)?;
            } else if (st := findDeepFieldSlice(trimmed, "state")) {
                setOwnedFromJsonStr(*ev.text, st)?;
            }
            return ev;
        }
        if (jsonStrEq(method, "session/request_permission") ||
            containsIgnoreCase(method, "elicitation") ||
            containsIgnoreCase(method, "ask_question") ||
            containsIgnoreCase(method, "permission"))
        {
            ev.kind = .ApprovalRequest;
            ev.needs_approval = true;
            if (warn := findDeepFieldSlice(trimmed, "agy.security.warning")) {
                if (wmsg := findFieldSlice(warn, "message")) {
                    setOwnedFromJsonStr(*ev.text, wmsg)?;
                } else if (wtitle := findFieldSlice(warn, "title")) {
                    setOwnedFromJsonStr(*ev.text, wtitle)?;
                }
            }
            if (ev.text.isEmpty()) {
                if (q := findDeepFieldSlice(trimmed, "question")) {
                    setOwnedFromJsonStr(*ev.text, q)?;
                } else if (msg := findDeepFieldSlice(trimmed, "message")) {
                    setOwnedFromJsonStr(*ev.text, msg)?;
                } else if (t := findDeepFieldSlice(trimmed, "title")) {
                    setOwnedFromJsonStr(*ev.text, t)?;
                }
            }
            return ev;
        }
    }

    // 3. Session updates
    const update_slice = findDeepFieldSlice(trimmed, "update") ?? trimmed;
    if (su := findFieldSlice(update_slice, "sessionUpdate")) {
        // Child-prefixed toolCallId (`<uuid>:<call>`) -> ChildSession
        if ((jsonStrEq(su, "tool_call") || jsonStrEq(su, "tool_call_update")) && !ev.call_id.isEmpty()) {
            if (child_uuid := extractChildUuidPrefix(ev.call_id.asSlice(), ev.session_id.asSlice())) {
                ev.kind = .ChildSession;
                let saved = OwnedStr.fromSlice(alloc, child_uuid)?;
                setOwnedSlice(*ev.session_id, saved.asSlice())?;
                if (raw_in := findFieldSlice(update_slice, "rawInput")) {
                    normalizeAgyToolInputInto(alloc, raw_in, *ev.text)?;
                }
                return ev;
            }
        }

        if (jsonStrEq(su, "tool_call") || jsonStrEq(su, "tool_call_update")) {
            // ask_question / ask_permission / elicitation tool calls -> ApprovalRequest
            if (eqIgnoreCase(ev.tool_name.asSlice(), "ask_question") ||
                eqIgnoreCase(ev.tool_name.asSlice(), "ask_permission") ||
                containsIgnoreCase(ev.tool_name.asSlice(), "elicitation"))
            {
                ev.kind = .ApprovalRequest;
                ev.needs_approval = true;
                if (raw_in := findFieldSlice(update_slice, "rawInput")) {
                    normalizeAgyToolInputInto(alloc, raw_in, *ev.text)?;
                }
                return ev;
            }

            if (bg := findFieldSlice(update_slice, "background")) {
                if (b := parseJsonBool(bg)) ev.is_background = b;
            } else if (bg2 := findDeepFieldSlice(update_slice, "IsDaemon")) {
                if (b := parseJsonBool(bg2)) ev.is_background = b;
            }

            let has_out = false;
            if (ro := findFieldSlice(update_slice, "rawOutput")) {
                if (co := findFieldSlice(ro, "combinedOutput")) {
                    setOwnedFromJsonStr(*ev.text, co)?;
                    has_out = true;
                } else if (co2 := findFieldSlice(ro, "combined_output")) {
                    setOwnedFromJsonStr(*ev.text, co2)?;
                    has_out = true;
                } else if (so := findFieldSlice(ro, "stdout")) {
                    setOwnedFromJsonStr(*ev.text, so)?;
                    has_out = true;
                }
                if (ec := findFieldSlice(ro, "exitCode")) {
                    if (v := parseJsonI64(ec)) {
                        ev.exit_code = v as i32;
                        ev.has_exit_code = true;
                    }
                } else if (ec2 := findFieldSlice(ro, "exit_code")) {
                    if (v := parseJsonI64(ec2)) {
                        ev.exit_code = v as i32;
                        ev.has_exit_code = true;
                    }
                }
            }

            if (!has_out) {
                if (ri := findFieldSlice(update_slice, "rawInput")) {
                    normalizeAgyToolInputInto(alloc, ri, *ev.text)?;
                }
            }

            if (st := findFieldSlice(update_slice, "status")) {
                if (jsonStrEq(st, "completed") || jsonStrEq(st, "failed")) {
                    ev.kind = .ToolEnd;
                    return ev;
                }
            }
            if (ev.has_exit_code) {
                ev.kind = .ToolEnd;
                return ev;
            }
            if (has_out) {
                ev.kind = .ToolOutput;
                return ev;
            }
            ev.kind = if (jsonStrEq(su, "tool_call")) .ToolStart else .ToolOutput;
            return ev;
        }

        if (jsonStrEq(su, "agent_message_chunk")) {
            if (content := findFieldSlice(update_slice, "content")) {
                if (t := findFieldSlice(content, "text")) {
                    decodeJsonStringInto(t, *ev.text)?;
                }
            }
            const txt = ev.text.asSlice();
            if (isAntigravityQuotaNoticeText(txt)) {
                ev.kind = .RateLimit;
                if (dur := parseQuotaResetDurationMs(txt)) {
                    ev.retry_after_ms = dur;
                    ev.resets_at_ms = now_ms + dur;
                }
                return ev;
            }
            if (isAntigravityExecutorErrorText(txt)) {
                ev.kind = .ProviderError;
                return ev;
            }
            ev.kind = .TextDelta;
            return ev;
        }

        if (jsonStrEq(su, "agent_thought_chunk")) {
            ev.kind = .ThoughtDelta;
            if (content := findFieldSlice(update_slice, "content")) {
                if (t := findFieldSlice(content, "text")) {
                    decodeJsonStringInto(t, *ev.text)?;
                }
            }
            return ev;
        }

        if (jsonStrEq(su, "usage_update")) {
            ev.kind = .ContextUsage;
            extractUsageTokens(update_slice, *ev);
            return ev;
        }
    }

    // 4. Turn completion
    if (sr := findDeepFieldSlice(trimmed, "stopReason")) {
        if (jsonStrEq(sr, "rate_limit")) {
            ev.kind = .RateLimit;
            return ev;
        }
        if (jsonStrEq(sr, "end_turn") || jsonStrEq(sr, "completed")) {
            ev.kind = .TurnFinished;
            setOwnedFromJsonStr(*ev.text, sr)?;
            extractUsageTokens(trimmed, *ev);
            return ev;
        }
    }

    return ev;
}

// ============================================================================
// 3. Claude Code (`--output-format stream-json`) Dialect Normalizer
// ============================================================================

fn extractFirstArrayObjectWithType(arr: []const u8, want_type: []const u8): ([]const u8)? {
    const start = skipWs(arr, 0);
    if (start >= arr.len || arr[start] != '[') return null;
    let i = skipWs(arr, start + 1);
    while (i < arr.len) {
        if (arr[i] == ']') return null;
        if (arr[i] == ',') {
            i = skipWs(arr, i + 1);
            continue;
        }
        const elem_end = scanJsonValueEnd(arr, i) ?? return null;
        const elem = arr[i..elem_end];
        if (elem.len > 0 && elem[0] == '{') {
            if (tp := findFieldSlice(elem, "type")) {
                if (jsonStrEq(tp, want_type)) {
                    return elem;
                }
            }
        }
        i = skipWs(arr, elem_end);
    }
    return null;
}

pub fn normalizeClaudeCodeLine(
    alloc: std.mem.Allocator,
    line: []const u8,
    now_ms: i64,
): NormalizedDialectEvent! {
    let ev = NormalizedDialectEvent.init(alloc, .ClaudeCode, .Ignored);
    const trimmed = trimAscii(line);
    if (trimmed.len == 0) return ev;

    if (trimmed[0] != '{') {
        if (containsIgnoreCase(trimmed, "rate_limit") || containsIgnoreCase(trimmed, "429")) {
            ev.kind = .RateLimit;
            setOwnedSlice(*ev.text, trimmed)?;
            if (dur := parseQuotaResetDurationMs(trimmed)) {
                ev.retry_after_ms = dur;
                ev.resets_at_ms = now_ms + dur;
            }
        }
        return ev;
    }

    // Session ID
    if (sid := findFieldSlice(trimmed, "session_id")) {
        if (isJsonString(sid)) setOwnedFromJsonStr(*ev.session_id, sid)?;
    } else if (sid2 := findFieldSlice(trimmed, "sessionId")) {
        if (isJsonString(sid2)) setOwnedFromJsonStr(*ev.session_id, sid2)?;
    }

    const top_type_opt = findFieldSlice(trimmed, "type");
    if (top_type := top_type_opt) {
        // 1. "assistant" -> tool_use (.ToolStart) / thinking (.ThoughtDelta) / text (.TextDelta)
        if (jsonStrEq(top_type, "assistant")) {
            const msg_slice = findFieldSlice(trimmed, "message") ?? trimmed;
            extractUsageTokens(msg_slice, *ev);
            if (content_arr := findFieldSlice(msg_slice, "content")) {
                if (tu := extractFirstArrayObjectWithType(content_arr, "tool_use")) {
                    if (id := findFieldSlice(tu, "id")) setOwnedFromJsonStr(*ev.call_id, id)?;
                    if (nm := findFieldSlice(tu, "name")) setOwnedFromJsonStr(*ev.tool_name, nm)?;
                    if (inp := findFieldSlice(tu, "input")) setOwnedSlice(*ev.text, inp)?;
                    if (eqIgnoreCase(ev.tool_name.asSlice(), "AskUserQuestion")) {
                        ev.kind = .ApprovalRequest;
                        ev.needs_approval = true;
                    } else {
                        ev.kind = .ToolStart;
                    }
                    return ev;
                }
                if (th := extractFirstArrayObjectWithType(content_arr, "thinking")) {
                    ev.kind = .ThoughtDelta;
                    if (t := findFieldSlice(th, "thinking")) {
                        setOwnedFromJsonStr(*ev.text, t)?;
                    } else if (t2 := findFieldSlice(th, "text")) {
                        setOwnedFromJsonStr(*ev.text, t2)?;
                    }
                    return ev;
                }
                if (tb := extractFirstArrayObjectWithType(content_arr, "text")) {
                    ev.kind = .TextDelta;
                    if (t := findFieldSlice(tb, "text")) {
                        setOwnedFromJsonStr(*ev.text, t)?;
                    }
                    return ev;
                }
            }
            return ev;
        }

        // 2. "user" -> tool_result (.ToolEnd)
        if (jsonStrEq(top_type, "user")) {
            const msg_slice = findFieldSlice(trimmed, "message") ?? trimmed;
            if (content_arr := findFieldSlice(msg_slice, "content")) {
                if (tr := extractFirstArrayObjectWithType(content_arr, "tool_result")) {
                    ev.kind = .ToolEnd;
                    if (tid := findFieldSlice(tr, "tool_use_id")) {
                        setOwnedFromJsonStr(*ev.call_id, tid)?;
                    }
                    if (c := findFieldSlice(tr, "content")) {
                        setOwnedFromJsonStr(*ev.text, c)?;
                    }
                    if (ie := findFieldSlice(tr, "is_error")) {
                        if (b := parseJsonBool(ie)) {
                            ev.exit_code = if (b) 1 else 0;
                            ev.has_exit_code = true;
                        }
                    } else {
                        ev.exit_code = 0;
                        ev.has_exit_code = true;
                    }
                    return ev;
                }
            }
            return ev;
        }

        // 3. "result" -> .TurnFinished (extracting input_tokens & output_tokens)
        if (jsonStrEq(top_type, "result")) {
            extractUsageTokens(trimmed, *ev);
            if (res := findFieldSlice(trimmed, "result")) {
                if (isJsonString(res)) setOwnedFromJsonStr(*ev.text, res)?;
            }
            const is_err = parseFieldBool(trimmed, "is_error");
            if (is_err && (containsIgnoreCase(ev.text.asSlice(), "rate limit") || containsBytes(ev.text.asSlice(), "429"))) {
                ev.kind = .RateLimit;
                if (dur := parseQuotaResetDurationMs(ev.text.asSlice())) {
                    ev.retry_after_ms = dur;
                    ev.resets_at_ms = now_ms + dur;
                }
                return ev;
            }
            ev.kind = .TurnFinished;
            return ev;
        }

        // 4. "control_request" / "permission_prompt" -> .ApprovalRequest
        if (jsonStrEq(top_type, "control_request") || jsonStrEq(top_type, "permission_prompt")) {
            ev.kind = .ApprovalRequest;
            ev.needs_approval = true;
            if (rid := findFieldSlice(trimmed, "request_id")) {
                setOwnedFromJsonStr(*ev.call_id, rid)?;
            } else if (id := findFieldSlice(trimmed, "id")) {
                setOwnedFromJsonStr(*ev.call_id, id)?;
            }
            const req_slice = findFieldSlice(trimmed, "request") ?? trimmed;
            if (tn := findFieldSlice(req_slice, "tool_name")) {
                setOwnedFromJsonStr(*ev.tool_name, tn)?;
            } else if (st := findFieldSlice(req_slice, "subtype")) {
                setOwnedFromJsonStr(*ev.tool_name, st)?;
            }
            if (desc := findFieldSlice(req_slice, "description")) {
                setOwnedFromJsonStr(*ev.text, desc)?;
            } else if (msg := findFieldSlice(req_slice, "message")) {
                setOwnedFromJsonStr(*ev.text, msg)?;
            } else if (inp := findFieldSlice(req_slice, "input")) {
                setOwnedSlice(*ev.text, inp)?;
            }
            return ev;
        }

        // 5. "rate_limit_event" -> .RateLimit
        if (jsonStrEq(top_type, "rate_limit_event")) {
            ev.kind = .RateLimit;
            if (msg := findDeepFieldSlice(trimmed, "message")) {
                setOwnedFromJsonStr(*ev.text, msg)?;
            } else if (st := findDeepFieldSlice(trimmed, "status")) {
                setOwnedFromJsonStr(*ev.text, st)?;
            }
            if (ra := findDeepFieldSlice(trimmed, "resetsAt")) {
                if (v := parseJsonI64(ra)) ev.resets_at_ms = v;
            } else if (ra2 := findDeepFieldSlice(trimmed, "resets_at")) {
                if (v := parseJsonI64(ra2)) ev.resets_at_ms = v;
            }
            if (rt := findDeepFieldSlice(trimmed, "retryAfterMs")) {
                if (v := parseJsonI64(rt)) {
                    if (v >= 0) ev.retry_after_ms = v;
                }
            } else if (rt2 := findDeepFieldSlice(trimmed, "retry_after_ms")) {
                if (v := parseJsonI64(rt2)) {
                    if (v >= 0) ev.retry_after_ms = v;
                }
            } else if (rt3 := findDeepFieldSlice(trimmed, "retry_after")) {
                if (v := parseJsonI64(rt3)) {
                    if (v >= 0) ev.retry_after_ms = v * MS_PER_SECOND;
                }
            }
            if (ev.resets_at_ms == 0 && ev.retry_after_ms > 0) {
                ev.resets_at_ms = now_ms + ev.retry_after_ms;
            } else if (ev.retry_after_ms == 0 && ev.resets_at_ms > now_ms) {
                ev.retry_after_ms = ev.resets_at_ms - now_ms;
            } else if (ev.resets_at_ms == 0 && ev.retry_after_ms == 0) {
                if (dur := parseQuotaResetDurationMs(ev.text.asSlice())) {
                    ev.retry_after_ms = dur;
                    ev.resets_at_ms = now_ms + dur;
                }
            }
            return ev;
        }

        // 6. "stream_event" -> Anthropic SSE delta wrapper
        if (jsonStrEq(top_type, "stream_event")) {
            const inner = findFieldSlice(trimmed, "event") ?? trimmed;
            if (delta := findFieldSlice(inner, "delta")) {
                if (dt := findFieldSlice(delta, "type")) {
                    if (jsonStrEq(dt, "text_delta")) {
                        ev.kind = .TextDelta;
                        if (t := findFieldSlice(delta, "text")) setOwnedFromJsonStr(*ev.text, t)?;
                        return ev;
                    }
                    if (jsonStrEq(dt, "thinking_delta")) {
                        ev.kind = .ThoughtDelta;
                        if (t := findFieldSlice(delta, "thinking")) setOwnedFromJsonStr(*ev.text, t)?;
                        return ev;
                    }
                }
            }
            return ev;
        }

        // 7. "error" -> .RateLimit (if 429) or .ProviderError
        if (jsonStrEq(top_type, "error")) {
            if (msg := findDeepFieldSlice(trimmed, "message")) {
                setOwnedFromJsonStr(*ev.text, msg)?;
            }
            const status_code = parseDeepFieldI64(trimmed, "status");
            if ((status_code != null && status_code.? == 429) ||
                containsIgnoreCase(trimmed, "rate_limit") ||
                containsIgnoreCase(ev.text.asSlice(), "429"))
            {
                ev.kind = .RateLimit;
                if (dur := parseQuotaResetDurationMs(ev.text.asSlice())) {
                    ev.retry_after_ms = dur;
                    ev.resets_at_ms = now_ms + dur;
                }
                return ev;
            }
            ev.kind = .ProviderError;
            return ev;
        }

        // 8. "system" -> background shell notifications
        if (jsonStrEq(top_type, "system")) {
            if (st := findFieldSlice(trimmed, "subtype")) {
                if (jsonStrEq(st, "task_notification") || jsonStrEq(st, "background_task")) {
                    ev.kind = .BackgroundShell;
                    ev.is_background = true;
                    if (tid := findFieldSlice(trimmed, "task_id")) setOwnedFromJsonStr(*ev.call_id, tid)?;
                    if (sum := findFieldSlice(trimmed, "summary")) setOwnedFromJsonStr(*ev.text, sum)?;
                    return ev;
                }
            }
        }
    }

    // Fallback: status 429 anywhere in JSON error object
    if (sc := findDeepFieldSlice(trimmed, "status")) {
        if (v := parseJsonI64(sc)) {
            if (v == 429) {
                ev.kind = .RateLimit;
                if (msg := findDeepFieldSlice(trimmed, "message")) {
                    setOwnedFromJsonStr(*ev.text, msg)?;
                }
                if (dur := parseQuotaResetDurationMs(ev.text.asSlice())) {
                    ev.retry_after_ms = dur;
                    ev.resets_at_ms = now_ms + dur;
                }
                return ev;
            }
        }
    }

    return ev;
}

// ============================================================================
// 4. Unified Multi-Dialect Dispatcher
// ============================================================================

fn normalizeGenericLine(
    alloc: std.mem.Allocator,
    source: DialectSource,
    line: []const u8,
    now_ms: i64,
): NormalizedDialectEvent! {
    let ev = normalizeOpenCodeLine(alloc, line, now_ms)?;
    ev.source = source;
    if (ev.kind != .Ignored) return ev;

    let claude_ev = normalizeClaudeCodeLine(alloc, line, now_ms)?;
    claude_ev.source = source;
    return claude_ev;
}

pub fn normalizeDialectLine(
    alloc: std.mem.Allocator,
    source: DialectSource,
    line: []const u8,
    now_ms: i64,
): NormalizedDialectEvent! {
    return switch (source) {
        .OpenCode => normalizeOpenCodeLine(alloc, line, now_ms),
        .Antigravity => normalizeAntigravityLine(alloc, line, now_ms),
        .ClaudeCode => normalizeClaudeCodeLine(alloc, line, now_ms),
        .Codex => normalizeGenericLine(alloc, .Codex, line, now_ms),
        .CapCode => normalizeGenericLine(alloc, .CapCode, line, now_ms),
    };
}
