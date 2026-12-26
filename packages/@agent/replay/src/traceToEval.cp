// @agent/replay/traceToEval — Production Failure Trace Redaction & Minimal Eval
// Regression Fixture Extractor.
// Deterministically scrubs credentials/PII (Bearer tokens, `sk-...` API keys, GitHub
// tokens, AWS access keys, email addresses, and `api_key=` / `password=` pairs),
// isolates the minimal pre-failure context window, truncates oversized fields safely,
// and exports zero-secret Eval JSON regression fixtures.
// 100% Pure-CP, Zero-FFI, Strict-RAII (`~init()` / `deinit()`), zero `unsafe` blocks.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

pub const EVAL_FIXTURE_SCHEMA_VERSION: []const u8 = "agent.eval.fixture.v1";

pub err TraceToEvalError {
    OutOfMemory,
    EmptyTraceId,
    EmptyTurns,
    NoFailingTurnFound,
    InvalidMaxFieldBytes,
}

// ============================================================================
// 1. Public Data Contracts
// ============================================================================

pub struct ProdTraceTurn {
    pub turn_index: u32 = 0,
    pub role: []const u8 = "",
    pub content: []const u8 = "",
    pub tool_name: []const u8 = "",
    pub tool_args: []const u8 = "",
    pub tool_output: []const u8 = "",
    pub is_error: bool = false,
    pub error_code: []const u8 = "",
}

pub struct TraceToEvalConfig {
    pub context_window_before: usize = 3,
    pub max_field_bytes: usize = 512,
    pub redact_secrets: bool = true,
}

pub struct RedactionResult {
    pub text: OwnedBytes,
    pub redacted_count: u32 = 0,

    ~init() {
        _.text.deinit();
    }

    pub fn deinit(*_) {
        _.~init();
    }
}

pub struct SanitizedEvalTurn {
    pub turn_index: u32 = 0,
    pub role: OwnedBytes,
    pub content: OwnedBytes,
    pub tool_name: OwnedBytes,
    pub tool_args: OwnedBytes,
    pub tool_output: OwnedBytes,
    pub is_error: bool = false,
    pub error_code: OwnedBytes,

    pub fn deinit(*_) {
        _.role.deinit();
        _.content.deinit();
        _.tool_name.deinit();
        _.tool_args.deinit();
        _.tool_output.deinit();
        _.error_code.deinit();
    }

    pub fn asView(): ProdTraceTurn {
        return ProdTraceTurn {
            turn_index: _.turn_index,
            role: _.role.asSlice(),
            content: _.content.asSlice(),
            tool_name: _.tool_name.asSlice(),
            tool_args: _.tool_args.asSlice(),
            tool_output: _.tool_output.asSlice(),
            is_error: _.is_error,
            error_code: _.error_code.asSlice(),
        };
    }
}

// ============================================================================
// 2. Internal ASCII / Redaction / JSON Helpers
// ============================================================================

fn toLowerAscii(c: u8): u8 {
    if (c >= 'A' && c <= 'Z') return c + 32;
    return c;
}

fn isAlpha(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

fn isUpperAlphaNum(c: u8): bool {
    return (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
}

fn isDigit(c: u8): bool {
    return c >= '0' && c <= '9';
}

fn isAlphaNum(c: u8): bool {
    return isAlpha(c) || isDigit(c);
}

fn isIdentChar(c: u8): bool {
    return isAlphaNum(c) || c == '_';
}

fn isBearerTokenChar(c: u8): bool {
    return isAlphaNum(c) || c == '.' || c == '_' || c == '~' || c == '+' || c == '/' || c == '-' || c == '=';
}

fn isSkKeyChar(c: u8): bool {
    return isAlphaNum(c) || c == '_' || c == '-';
}

fn isEmailLocalChar(c: u8): bool {
    return isAlphaNum(c) || c == '.' || c == '_' || c == '%' || c == '+' || c == '-';
}

fn isEmailDomainChar(c: u8): bool {
    return isAlphaNum(c) || c == '-';
}

fn isKvStopChar(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n' ||
        c == '&' || c == ';' || c == ',' || c == ')' ||
        c == ']' || c == '}' || c == '"' || c == '\'';
}

fn hasPrefixAt(src: []const u8, pos: usize, prefix: []const u8): bool {
    if (pos + prefix.len > src.len) return false;
    let j: usize = 0;
    while (j < prefix.len) : (j += 1) {
        if (src[pos + j] != prefix[j]) return false;
    }
    return true;
}

fn hasPrefixIgnoreCaseAt(src: []const u8, pos: usize, prefix: []const u8): bool {
    if (pos + prefix.len > src.len) return false;
    let j: usize = 0;
    while (j < prefix.len) : (j += 1) {
        if (toLowerAscii(src[pos + j]) != toLowerAscii(prefix[j])) return false;
    }
    return true;
}

fn hasBoundaryBefore(src: []const u8, pos: usize): bool {
    if (pos == 0) return true;
    return !isIdentChar(src[pos - 1]);
}

fn appendStr(dst: *OwnedBytes, src: []const u8): void! {
    if (src.len > 0) {
        dst.appendSlice(src) catch return TraceToEvalError.OutOfMemory;
    }
}

fn appendByte(dst: *OwnedBytes, b: u8): void! {
    dst.appendByte(b) catch return TraceToEvalError.OutOfMemory;
}

fn appendU64Dec(dst: *OwnedBytes, v: u64): void! {
    let tmp: [24]u8 = undefined;
    const text = std.fmt.bufPrint(&tmp, "{d}", .{v}) catch return TraceToEvalError.OutOfMemory;
    appendStr(dst, text)?;
}

fn hexDigitLower(v: u8): u8 {
    const table = "0123456789abcdef";
    return table[(v & 0x0f) as usize];
}

fn appendJsonStr(dst: *OwnedBytes, s: []const u8): void! {
    appendByte(dst, '"')?;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (c == '"') {
            appendStr(dst, "\\\"")?;
        } else if (c == '\\') {
            appendStr(dst, "\\\\")?;
        } else if (c == '\n') {
            appendStr(dst, "\\n")?;
        } else if (c == '\r') {
            appendStr(dst, "\\r")?;
        } else if (c == '\t') {
            appendStr(dst, "\\t")?;
        } else if (c < 0x20) {
            let esc: [6]u8 = [
                '\\', 'u', '0', '0',
                hexDigitLower(c >> 4),
                hexDigitLower(c),
            ];
            appendStr(dst, esc[0..])?;
        } else {
            appendByte(dst, c)?;
        }
    }
    appendByte(dst, '"')?;
}

struct KvMatch {
    prefix_end: usize,
    value_end: usize,
    closing_quote: u8,
}

fn matchSecretKeyNameLen(src: []const u8, pos: usize): usize {
    if (pos > 0 && (isIdentChar(src[pos - 1]) || src[pos - 1] == '-')) return 0;

    if (hasPrefixIgnoreCaseAt(src, pos, "client_secret")) return 13;
    if (hasPrefixIgnoreCaseAt(src, pos, "access_token")) return 12;
    if (hasPrefixIgnoreCaseAt(src, pos, "private_key")) return 11;
    if (hasPrefixIgnoreCaseAt(src, pos, "auth_token")) return 10;
    if (hasPrefixIgnoreCaseAt(src, pos, "secret_key")) return 10;
    if (hasPrefixIgnoreCaseAt(src, pos, "password")) return 8;
    if (hasPrefixIgnoreCaseAt(src, pos, "api_key")) return 7;
    if (hasPrefixIgnoreCaseAt(src, pos, "api-key")) return 7;
    if (hasPrefixIgnoreCaseAt(src, pos, "apikey")) return 6;
    if (hasPrefixIgnoreCaseAt(src, pos, "passwd")) return 6;
    if (hasPrefixIgnoreCaseAt(src, pos, "secret")) return 6;
    return 0;
}

fn tryMatchSecretKv(src: []const u8, pos: usize): KvMatch? {
    const key_len = matchSecretKeyNameLen(src, pos);
    if (key_len == 0) return null;

    let p = pos + key_len;
    if (p < src.len && (isIdentChar(src[p]) || src[p] == '-')) return null;

    // Optional closing quote on JSON key (e.g. `"api_key": "..."`)
    if (p < src.len && (src[p] == '"' || src[p] == '\'')) {
        p += 1;
    }
    while (p < src.len && (src[p] == ' ' || src[p] == '\t')) : (p += 1) {}
    if (p >= src.len || (src[p] != '=' && src[p] != ':')) return null;
    p += 1;
    while (p < src.len && (src[p] == ' ' || src[p] == '\t')) : (p += 1) {}
    if (p >= src.len) return null;

    if (src[p] == '"' || src[p] == '\'') {
        const q = src[p];
        p += 1;
        const val_start = p;
        if (hasPrefixAt(src, val_start, "[REDACTED_")) return null;
        while (p < src.len && src[p] != q && src[p] != '\n' && src[p] != '\r') {
            if (src[p] == '\\' && p + 1 < src.len) {
                p += 2;
            } else {
                p += 1;
            }
        }
        if (p == val_start) return null;
        const has_close = p < src.len && src[p] == q;
        return KvMatch {
            prefix_end: val_start,
            value_end: if (has_close) p + 1 else p,
            closing_quote: if (has_close) q else 0,
        };
    }

    const val_start = p;
    if (hasPrefixAt(src, val_start, "[REDACTED_")) return null;
    while (p < src.len && !isKvStopChar(src[p])) : (p += 1) {}
    if (p == val_start) return null;
    return KvMatch {
        prefix_end: val_start,
        value_end: p,
        closing_quote: 0,
    };
}

fn tryMatchBearerEnd(src: []const u8, pos: usize): usize {
    if (!hasBoundaryBefore(src, pos)) return 0;
    if (!hasPrefixIgnoreCaseAt(src, pos, "bearer")) return 0;
    let p = pos + 6;
    if (p >= src.len || (src[p] != ' ' && src[p] != '\t')) return 0;
    while (p < src.len && (src[p] == ' ' || src[p] == '\t')) : (p += 1) {}
    if (p >= src.len || hasPrefixAt(src, p, "[REDACTED_")) return 0;
    const tok_start = p;
    while (p < src.len && isBearerTokenChar(src[p])) : (p += 1) {}
    if (p - tok_start < 4) return 0;
    return p;
}

fn tryMatchSkKeyEnd(src: []const u8, pos: usize): usize {
    if (!hasBoundaryBefore(src, pos)) return 0;
    if (!hasPrefixAt(src, pos, "sk-")) return 0;
    let p = pos + 3;
    while (p < src.len && isSkKeyChar(src[p])) : (p += 1) {}
    if (p - (pos + 3) < 12) return 0;
    return p;
}

fn tryMatchGithubTokenEnd(src: []const u8, pos: usize): usize {
    if (!hasBoundaryBefore(src, pos)) return 0;
    let prefix_len: usize = 0;
    let min_tail: usize = 8;
    if (hasPrefixAt(src, pos, "ghp_") ||
        hasPrefixAt(src, pos, "gho_") ||
        hasPrefixAt(src, pos, "ghu_") ||
        hasPrefixAt(src, pos, "ghs_") ||
        hasPrefixAt(src, pos, "ghr_"))
    {
        prefix_len = 4;
        min_tail = 8;
    } else if (hasPrefixAt(src, pos, "github_pat_")) {
        prefix_len = 11;
        min_tail = 12;
    } else {
        return 0;
    }
    let p = pos + prefix_len;
    while (p < src.len && isIdentChar(src[p])) : (p += 1) {}
    if (p - (pos + prefix_len) < min_tail) return 0;
    return p;
}

fn tryMatchAwsKeyEnd(src: []const u8, pos: usize): usize {
    if (!hasBoundaryBefore(src, pos)) return 0;
    if (!hasPrefixAt(src, pos, "AKIA") && !hasPrefixAt(src, pos, "ASIA")) return 0;
    let p = pos + 4;
    while (p < src.len && isUpperAlphaNum(src[p])) : (p += 1) {}
    const tail = p - (pos + 4);
    if (tail < 12 || tail > 32) return 0;
    if (p < src.len && isIdentChar(src[p])) return 0;
    return p;
}

fn tryMatchEmailEnd(src: []const u8, pos: usize): usize {
    if (pos > 0 && (isEmailLocalChar(src[pos - 1]) || src[pos - 1] == '@')) return 0;
    if (!isAlphaNum(src[pos])) return 0;

    let p = pos;
    while (p < src.len && isEmailLocalChar(src[p])) : (p += 1) {}
    if (p == pos || p >= src.len || src[p] != '@') return 0;
    if (src[p - 1] == '.') return 0;
    p += 1; // skip '@'

    const dom_start = p;
    let label_count: usize = 0;
    let last_label_start: usize = p;
    let last_label_all_alpha = true;

    while (p < src.len) {
        const lbl_start = p;
        let all_alpha = true;
        while (p < src.len && isEmailDomainChar(src[p])) : (p += 1) {
            if (!isAlpha(src[p])) all_alpha = false;
        }
        const lbl_len = p - lbl_start;
        if (lbl_len == 0 || src[lbl_start] == '-' || src[p - 1] == '-') {
            return 0;
        }
        label_count += 1;
        last_label_start = lbl_start;
        last_label_all_alpha = all_alpha;
        if (p < src.len && src[p] == '.') {
            p += 1;
            continue;
        }
        break;
    }

    if (p == dom_start || label_count < 2) return 0;
    const tld_len = p - last_label_start;
    if (!last_label_all_alpha || tld_len < 2 || tld_len > 24) return 0;
    if (p < src.len && isIdentChar(src[p])) return 0;
    return p;
}

// ============================================================================
// 3. Deterministic Secret & PII Redactor
// ============================================================================

fn redactInto(out: *OwnedBytes, raw: []const u8): u32! {
    if (raw.len == 0) return 0;

    out.reserve(raw.len) catch return TraceToEvalError.OutOfMemory;
    let count: u32 = 0;
    let i: usize = 0;

    while (i < raw.len) {
        // 1. Bearer <token>
        const bearer_end = tryMatchBearerEnd(raw, i);
        if (bearer_end > i) {
            appendStr(out, "Bearer [REDACTED_BEARER]")?;
            count += 1;
            i = bearer_end;
            continue;
        }

        // 2. sk-[A-Za-z0-9_-]{12,}
        const sk_end = tryMatchSkKeyEnd(raw, i);
        if (sk_end > i) {
            appendStr(out, "[REDACTED_API_KEY]")?;
            count += 1;
            i = sk_end;
            continue;
        }

        // 3. GitHub token (ghp_..., github_pat_...)
        const gh_end = tryMatchGithubTokenEnd(raw, i);
        if (gh_end > i) {
            appendStr(out, "[REDACTED_GH_TOKEN]")?;
            count += 1;
            i = gh_end;
            continue;
        }

        // 4. AWS access key (AKIA... / ASIA...)
        const aws_end = tryMatchAwsKeyEnd(raw, i);
        if (aws_end > i) {
            appendStr(out, "[REDACTED_AWS_KEY]")?;
            count += 1;
            i = aws_end;
            continue;
        }

        // 5. Key-value credential pairs (`api_key=`, `password=`, `"secret": "..."`, etc.)
        if (kv := tryMatchSecretKv(raw, i)) {
            appendStr(out, raw[i..kv.prefix_end])?;
            appendStr(out, "[REDACTED_SECRET]")?;
            if (kv.closing_quote != 0) {
                appendByte(out, kv.closing_quote)?;
            }
            count += 1;
            i = kv.value_end;
            continue;
        }

        // 6. Email address
        const email_end = tryMatchEmailEnd(raw, i);
        if (email_end > i) {
            appendStr(out, "[REDACTED_EMAIL]")?;
            count += 1;
            i = email_end;
            continue;
        }

        appendByte(out, raw[i])?;
        i += 1;
    }

    return count;
}

/// Deterministically scans `raw` and replaces Bearer tokens, `sk-...` API keys,
/// GitHub tokens (`ghp_...`/`github_pat_...`), AWS access keys (`AKIA...`/`ASIA...`),
/// email addresses, and `api_key=` / `password=` / `secret=` pairs with `[REDACTED_*]`
/// markers. Returns both the redacted text and the exact redaction count.
pub fn redactSensitiveTextWithCount(alloc: std.mem.Allocator, raw: []const u8): RedactionResult! {
    let out = OwnedBytes.init(alloc);
    const count = redactInto(*out, raw)?;
    return RedactionResult {
        text: move out,
        redacted_count: count,
    };
}

/// Deterministically scrubs credentials and PII from `raw` and returns the redacted bytes.
pub fn redactSensitiveText(alloc: std.mem.Allocator, raw: []const u8): OwnedBytes! {
    let out = OwnedBytes.init(alloc);
    * = redactInto(*out, raw)?;
    return out;
}

// ============================================================================
// 4. EvalRegressionFixture & Minimal Failure Window Extraction
// ============================================================================

fn truncateUtf8Safe(buf: *OwnedBytes, max_bytes: usize): void! {
    if (buf.length() <= max_bytes) return;
    if (max_bytes <= 3) {
        buf.truncate(max_bytes);
        return;
    }
    let cut: usize = max_bytes - 3;
    const data = buf.asSlice();
    // Avoid slicing in the middle of a multi-byte UTF-8 continuation byte (10xxxxxx).
    while (cut > 0 && (data[cut] & 0xC0) == 0x80) {
        cut -= 1;
    }
    buf.truncate(cut);
    appendStr(buf, "...")?;
}

fn sanitizeField(
    alloc: std.mem.Allocator,
    raw: []const u8,
    cfg: TraceToEvalConfig,
    redacted_total: *u32,
): OwnedBytes! {
    let out = OwnedBytes.init(alloc);
    if (cfg.redact_secrets) {
        const count = redactInto(*out, raw)?;
        redacted_total.* += count;
    } else {
        appendStr(*out, raw)?;
    }
    truncateUtf8Safe(*out, cfg.max_field_bytes)?;
    return out;
}

pub struct EvalRegressionFixture {
    alloc: std.mem.Allocator,
    active: bool = true,
    pub fixture_id: OwnedBytes,
    pub source_trace_id: OwnedBytes,
    pub domain: OwnedBytes,
    pub failing_turn_index: u32 = 0,
    pub error_code: OwnedBytes,
    pub redacted_count: u32 = 0,
    pub minimized_turns: ManagedVec<SanitizedEvalTurn>,
    pub expected_guard_assertion: OwnedBytes,

    ~init() {
        if (_.active) {
            _.fixture_id.deinit();
            _.source_trace_id.deinit();
            _.domain.deinit();
            _.error_code.deinit();
            _.expected_guard_assertion.deinit();
            let i: usize = 0;
            while (i < _.minimized_turns.items.len) : (i += 1) {
                _.minimized_turns.items[i].deinit();
            }
            _.minimized_turns.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn turnCount(): usize {
        return _.minimized_turns.items.len;
    }

    pub fn turnAt(idx: usize): ProdTraceTurn? {
        if (idx >= _.minimized_turns.items.len) return null;
        return _.minimized_turns.items[idx].asView();
    }

    /// Serializes this minimized, redacted regression fixture to standard Eval JSON.
    pub fn toEvalJson(alloc: std.mem.Allocator): OwnedBytes! {
        let out = OwnedBytes.init(alloc);

        appendStr(*out, "{\"schema_version\":")?;
        appendJsonStr(*out, EVAL_FIXTURE_SCHEMA_VERSION)?;
        appendStr(*out, ",\"fixture_id\":")?;
        appendJsonStr(*out, _.fixture_id.asSlice())?;
        appendStr(*out, ",\"source_trace_id\":")?;
        appendJsonStr(*out, _.source_trace_id.asSlice())?;
        appendStr(*out, ",\"domain\":")?;
        appendJsonStr(*out, _.domain.asSlice())?;
        appendStr(*out, ",\"failing_turn_index\":")?;
        appendU64Dec(*out, _.failing_turn_index as u64)?;
        appendStr(*out, ",\"error_code\":")?;
        appendJsonStr(*out, _.error_code.asSlice())?;
        appendStr(*out, ",\"redacted_count\":")?;
        appendU64Dec(*out, _.redacted_count as u64)?;
        appendStr(*out, ",\"expected_guard_assertion\":")?;
        appendJsonStr(*out, _.expected_guard_assertion.asSlice())?;
        appendStr(*out, ",\"minimized_turns\":[")?;

        let i: usize = 0;
        while (i < _.minimized_turns.items.len) : (i += 1) {
            if (i > 0) {
                appendByte(*out, ',')?;
            }
            const t = _.minimized_turns.items[i];
            appendStr(*out, "{\"turn_index\":")?;
            appendU64Dec(*out, t.turn_index as u64)?;
            appendStr(*out, ",\"role\":")?;
            appendJsonStr(*out, t.role.asSlice())?;
            appendStr(*out, ",\"content\":")?;
            appendJsonStr(*out, t.content.asSlice())?;
            appendStr(*out, ",\"tool_name\":")?;
            appendJsonStr(*out, t.tool_name.asSlice())?;
            appendStr(*out, ",\"tool_args\":")?;
            appendJsonStr(*out, t.tool_args.asSlice())?;
            appendStr(*out, ",\"tool_output\":")?;
            appendJsonStr(*out, t.tool_output.asSlice())?;
            appendStr(*out, ",\"is_error\":")?;
            appendStr(*out, if (t.is_error) "true" else "false")?;
            appendStr(*out, ",\"error_code\":")?;
            appendJsonStr(*out, t.error_code.asSlice())?;
            appendByte(*out, '}')?;
        }

        appendStr(*out, "]}")?;
        return out;
    }
}

/// Locates the first failing turn in `turns`, slices at most `cfg.context_window_before`
/// preceding turns plus the failing turn, redacts all credentials/PII before truncating
/// fields to `cfg.max_field_bytes`, and returns an RAII-owned `EvalRegressionFixture`.
pub fn extractEvalFixtureFromTrace(
    alloc: std.mem.Allocator,
    trace_id: []const u8,
    domain: []const u8,
    turns: []const ProdTraceTurn,
    cfg: TraceToEvalConfig,
): EvalRegressionFixture! {
    if (trace_id.len == 0) return TraceToEvalError.EmptyTraceId;
    if (turns.len == 0) return TraceToEvalError.EmptyTurns;
    if (cfg.max_field_bytes == 0) return TraceToEvalError.InvalidMaxFieldBytes;

    let fail_pos: usize = turns.len;
    let i: usize = 0;
    while (i < turns.len) : (i += 1) {
        if (turns[i].is_error || turns[i].error_code.len > 0) {
            fail_pos = i;
            break;
        }
    }
    if (fail_pos == turns.len) {
        return TraceToEvalError.NoFailingTurnFound;
    }

    const win_start: usize = if (fail_pos > cfg.context_window_before)
        fail_pos - cfg.context_window_before
    else
        0;
    const win_end: usize = fail_pos + 1;

    let redacted_total: u32 = 0;
    let src_trace_id = sanitizeField(alloc, trace_id, cfg, *redacted_total)?;
    const eff_domain = if (domain.len > 0) domain else "default";
    let clean_domain = sanitizeField(alloc, eff_domain, cfg, *redacted_total)?;

    const failing = turns[fail_pos];
    let clean_err_code = sanitizeField(alloc, failing.error_code, cfg, *redacted_total)?;

    let minimized = ManagedVec<SanitizedEvalTurn>.init(alloc);
    // Use an inner helper scope or manual cleanup on error only via a dedicated guard:
    // Reserve full window up-front so per-turn pushes cannot fail after ownership transfer.
    const win_len = win_end - win_start;
    minimized.reserve(win_len) catch return TraceToEvalError.OutOfMemory;

    let k: usize = win_start;
    while (k < win_end) : (k += 1) {
        const cur = turns[k];
        let r_role = sanitizeField(alloc, cur.role, cfg, *redacted_total) catch {
            let c: usize = 0;
            while (c < minimized.items.len) : (c += 1) {
                minimized.items[c].deinit();
            }
            return TraceToEvalError.OutOfMemory;
        };
        let r_content = sanitizeField(alloc, cur.content, cfg, *redacted_total) catch {
            let c: usize = 0;
            while (c < minimized.items.len) : (c += 1) {
                minimized.items[c].deinit();
            }
            return TraceToEvalError.OutOfMemory;
        };
        let r_tool_name = sanitizeField(alloc, cur.tool_name, cfg, *redacted_total) catch {
            let c: usize = 0;
            while (c < minimized.items.len) : (c += 1) {
                minimized.items[c].deinit();
            }
            return TraceToEvalError.OutOfMemory;
        };
        let r_tool_args = sanitizeField(alloc, cur.tool_args, cfg, *redacted_total) catch {
            let c: usize = 0;
            while (c < minimized.items.len) : (c += 1) {
                minimized.items[c].deinit();
            }
            return TraceToEvalError.OutOfMemory;
        };
        let r_tool_output = sanitizeField(alloc, cur.tool_output, cfg, *redacted_total) catch {
            let c: usize = 0;
            while (c < minimized.items.len) : (c += 1) {
                minimized.items[c].deinit();
            }
            return TraceToEvalError.OutOfMemory;
        };
        let r_error_code = sanitizeField(alloc, cur.error_code, cfg, *redacted_total) catch {
            let c: usize = 0;
            while (c < minimized.items.len) : (c += 1) {
                minimized.items[c].deinit();
            }
            return TraceToEvalError.OutOfMemory;
        };

        minimized.appendAssumeCapacity(SanitizedEvalTurn {
            turn_index: cur.turn_index,
            role: move r_role,
            content: move r_content,
            tool_name: move r_tool_name,
            tool_args: move r_tool_args,
            tool_output: move r_tool_output,
            is_error: cur.is_error,
            error_code: move r_error_code,
        });
    }

    // Build deterministic fixture_id: "eval-<domain>-<trace_id>-t<failing_turn_index>"
    let fixture_id = OwnedBytes.init(alloc);
    let build_err = false;
    appendStr(*fixture_id, "eval-") catch { build_err = true; };
    if (!build_err) { appendStr(*fixture_id, clean_domain.asSlice()) catch { build_err = true; }; }
    if (!build_err) { appendByte(*fixture_id, '-') catch { build_err = true; }; }
    if (!build_err) { appendStr(*fixture_id, src_trace_id.asSlice()) catch { build_err = true; }; }
    if (!build_err) { appendStr(*fixture_id, "-t") catch { build_err = true; }; }
    if (!build_err) { appendU64Dec(*fixture_id, failing.turn_index as u64) catch { build_err = true; }; }

    // Build expected_guard_assertion
    let assertion = OwnedBytes.init(alloc);
    const last_turn = minimized.items[minimized.items.len - 1];
    if (!build_err) {
        if (clean_err_code.length() > 0 && last_turn.tool_name.length() > 0) {
            appendStr(*assertion, "prevent_error:") catch { build_err = true; };
            if (!build_err) { appendStr(*assertion, clean_err_code.asSlice()) catch { build_err = true; }; }
            if (!build_err) { appendStr(*assertion, "@tool:") catch { build_err = true; }; }
            if (!build_err) { appendStr(*assertion, last_turn.tool_name.asSlice()) catch { build_err = true; }; }
        } else if (clean_err_code.length() > 0) {
            appendStr(*assertion, "prevent_error:") catch { build_err = true; };
            if (!build_err) { appendStr(*assertion, clean_err_code.asSlice()) catch { build_err = true; }; }
        } else if (last_turn.tool_name.length() > 0) {
            appendStr(*assertion, "prevent_tool_failure:") catch { build_err = true; };
            if (!build_err) { appendStr(*assertion, last_turn.tool_name.asSlice()) catch { build_err = true; }; }
        } else {
            appendStr(*assertion, "prevent_turn_error") catch { build_err = true; };
        }
    }

    if (build_err) {
        let c: usize = 0;
        while (c < minimized.items.len) : (c += 1) {
            minimized.items[c].deinit();
        }
        return TraceToEvalError.OutOfMemory;
    }

    return EvalRegressionFixture {
        alloc: alloc,
        active: true,
        fixture_id: move fixture_id,
        source_trace_id: move src_trace_id,
        domain: move clean_domain,
        failing_turn_index: failing.turn_index,
        error_code: move clean_err_code,
        redacted_count: redacted_total,
        minimized_turns: move minimized,
        expected_guard_assertion: move assertion,
    };
}
