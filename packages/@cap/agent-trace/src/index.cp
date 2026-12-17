// @cap/agent-trace — Pure-CP OpenTelemetry GenAI Semantic Conventions (gen_ai.*)
// trace recorder, W3C traceparent propagator, secret redactor, and OTLP/JSON exporter
// for multi-tenant Agents. Zero external C/FFI deps, deterministic `~init()` / `deinit()` RAII.

const std = @import("std");

pub const AGENT_TRACE_VERSION: []const u8 = "1.0.0";
pub const TRACEPARENT_LEN: usize = 55;
pub const TRACE_FLAG_SAMPLED: u8 = 0x01;

pub err AgentTraceError {
    OutOfMemory,
    InvalidTraceParent,
    InvalidHex,
    InvalidVersion,
    AllZeroId,
    InvalidSpanIndex,
}

// ============================================================================
// 1. Hex & JSON Internal Helpers
// ============================================================================

const HEX_LOWER: []const u8 = "0123456789abcdef";

fn hexNibbleLower(ch: u8): u8? {
    if (ch >= '0' && ch <= '9') {
        return ch - '0';
    }
    if (ch >= 'a' && ch <= 'f') {
        return ch - 'a' + 10;
    }
    return null;
}

fn decodeHexLower(hex: []const u8, out: []u8): void! {
    if (hex.len != out.len * 2) {
        return AgentTraceError.InvalidHex;
    }
    let i: usize = 0;
    while (i < out.len) {
        const hi = hexNibbleLower(hex[i * 2]) orelse return AgentTraceError.InvalidHex;
        const lo = hexNibbleLower(hex[i * 2 + 1]) orelse return AgentTraceError.InvalidHex;
        out[i] = (hi << 4) | lo;
        i += 1;
    }
}

fn encodeHexLower(bytes: []const u8, out: []u8) {
    let i: usize = 0;
    while (i < bytes.len) {
        const b = bytes[i];
        out[i * 2] = HEX_LOWER[(b >> 4) & 0x0F];
        out[i * 2 + 1] = HEX_LOWER[b & 0x0F];
        i += 1;
    }
}

fn allZeroBytes(bytes: []const u8): bool {
    let i: usize = 0;
    while (i < bytes.len) {
        if (bytes[i] != 0) {
            return false;
        }
        i += 1;
    }
    return true;
}

fn appendU64(out: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, value: u64): void! {
    let tmp: [32]u8 = undefined;
    const rendered = std.fmt.bufPrint(tmp[0..], "{d}", .{value}) catch return AgentTraceError.OutOfMemory;
    out.appendSlice(alloc, rendered) catch return AgentTraceError.OutOfMemory;
}

fn appendU32(out: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, value: u32): void! {
    appendU64(out, alloc, value as u64)?;
}

fn appendJsonEscaped(out: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, s: []const u8): void! {
    out.append(alloc, '"') catch return AgentTraceError.OutOfMemory;
    let i: usize = 0;
    while (i < s.len) {
        const ch = s[i];
        if (ch == '"') {
            out.appendSlice(alloc, "\\\"") catch return AgentTraceError.OutOfMemory;
        } else if (ch == '\\') {
            out.appendSlice(alloc, "\\\\") catch return AgentTraceError.OutOfMemory;
        } else if (ch == 0x08) {
            out.appendSlice(alloc, "\\b") catch return AgentTraceError.OutOfMemory;
        } else if (ch == 0x0c) {
            out.appendSlice(alloc, "\\f") catch return AgentTraceError.OutOfMemory;
        } else if (ch == '\n') {
            out.appendSlice(alloc, "\\n") catch return AgentTraceError.OutOfMemory;
        } else if (ch == '\r') {
            out.appendSlice(alloc, "\\r") catch return AgentTraceError.OutOfMemory;
        } else if (ch == '\t') {
            out.appendSlice(alloc, "\\t") catch return AgentTraceError.OutOfMemory;
        } else if (ch < 0x20) {
            let esc: [6]u8 = undefined;
            const rendered = std.fmt.bufPrint(esc[0..], "\\u{x:0>4}", .{ch}) catch return AgentTraceError.OutOfMemory;
            out.appendSlice(alloc, rendered) catch return AgentTraceError.OutOfMemory;
        } else {
            out.append(alloc, ch) catch return AgentTraceError.OutOfMemory;
        }
        i += 1;
    }
    out.append(alloc, '"') catch return AgentTraceError.OutOfMemory;
}

// ============================================================================
// 2. W3C Trace Context (TraceId, SpanId, TraceParent)
// ============================================================================

pub struct TraceId {
    bytes: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],

    pub static fn zero(): TraceId {
        return TraceId {};
    }

    pub static fn fromHex(hex: []const u8): TraceId! {
        let id = TraceId {};
        decodeHexLower(hex, id.bytes[0..])?;
        if (id.isZero()) {
            return AgentTraceError.AllZeroId;
        }
        return id;
    }

    pub fn isZero(): bool {
        return allZeroBytes(_.bytes[0..]);
    }

    pub fn eql(other: TraceId): bool {
        return std.mem.eql(u8, _.bytes[0..], other.bytes[0..]);
    }

    pub fn toHexBuf(out: *[32]u8): []const u8 {
        encodeHexLower(_.bytes[0..], out[0..]);
        return out[0..];
    }

    pub fn toHex(alloc: std.mem.Allocator): []const u8! {
        let buf = alloc.alloc(u8, 32) catch return AgentTraceError.OutOfMemory;
        encodeHexLower(_.bytes[0..], buf);
        return buf;
    }
}

pub struct SpanId {
    bytes: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0],

    pub static fn zero(): SpanId {
        return SpanId {};
    }

    pub static fn fromHex(hex: []const u8): SpanId! {
        let id = SpanId {};
        decodeHexLower(hex, id.bytes[0..])?;
        if (id.isZero()) {
            return AgentTraceError.AllZeroId;
        }
        return id;
    }

    pub fn isZero(): bool {
        return allZeroBytes(_.bytes[0..]);
    }

    pub fn eql(other: SpanId): bool {
        return std.mem.eql(u8, _.bytes[0..], other.bytes[0..]);
    }

    pub fn toHexBuf(out: *[16]u8): []const u8 {
        encodeHexLower(_.bytes[0..], out[0..]);
        return out[0..];
    }

    pub fn toHex(alloc: std.mem.Allocator): []const u8! {
        let buf = alloc.alloc(u8, 16) catch return AgentTraceError.OutOfMemory;
        encodeHexLower(_.bytes[0..], buf);
        return buf;
    }
}

pub struct TraceParent {
    version: u8 = 0,
    trace_id: TraceId = TraceId {},
    span_id: SpanId = SpanId {},
    trace_flags: u8 = TRACE_FLAG_SAMPLED,

    pub fn isSampled(): bool {
        return (_.trace_flags & TRACE_FLAG_SAMPLED) != 0;
    }

    pub fn eql(other: TraceParent): bool {
        return _.version == other.version
            && _.trace_id.eql(other.trace_id)
            && _.span_id.eql(other.span_id)
            && _.trace_flags == other.trace_flags;
    }
}

/// Generates a cryptographically secure non-zero 128-bit W3C TraceId using Zig 0.17 CSPRNG.
pub fn generateTraceId(): TraceId {
    let id = TraceId {};
    let io = std.Io.Threaded.global_single_threaded.io();
    while (true) {
        io.random(id.bytes[0..]);
        if (!id.isZero()) {
            return id;
        }
    }
}

/// Generates a cryptographically secure non-zero 64-bit W3C SpanId using Zig 0.17 CSPRNG.
pub fn generateSpanId(): SpanId {
    let id = SpanId {};
    let io = std.Io.Threaded.global_single_threaded.io();
    while (true) {
        io.random(id.bytes[0..]);
        if (!id.isZero()) {
            return id;
        }
    }
}

/// Parses a strict W3C `traceparent` header:
/// `00-<32-lowercase-hex-trace-id>-<16-lowercase-hex-span-id>-<2-lowercase-hex-flags>`.
/// Strictly rejects invalid length, delimiters, uppercase/invalid hex, unsupported versions
/// (anything other than `00`), and all-zero trace_id or span_id.
pub fn parseTraceParent(header: []const u8): TraceParent! {
    if (header.len != TRACEPARENT_LEN) {
        return AgentTraceError.InvalidTraceParent;
    }
    if (header[2] != '-' || header[35] != '-' || header[52] != '-') {
        return AgentTraceError.InvalidTraceParent;
    }

    let ver_bytes: [1]u8 = [0];
    decodeHexLower(header[0..2], ver_bytes[0..])?;
    if (ver_bytes[0] != 0x00) {
        return AgentTraceError.InvalidVersion;
    }

    const trace_id = TraceId.fromHex(header[3..35])?;
    const span_id = SpanId.fromHex(header[36..52])?;

    let flags_bytes: [1]u8 = [0];
    decodeHexLower(header[53..55], flags_bytes[0..])?;

    return TraceParent {
        version: ver_bytes[0],
        trace_id: trace_id,
        span_id: span_id,
        trace_flags: flags_bytes[0],
    };
}

/// Formats a `TraceParent` into a caller-provided 55-byte buffer.
pub fn formatTraceParentBuf(tp: TraceParent, out: *[TRACEPARENT_LEN]u8): []const u8! {
    if (tp.version != 0x00) {
        return AgentTraceError.InvalidVersion;
    }
    if (tp.trace_id.isZero() || tp.span_id.isZero()) {
        return AgentTraceError.AllZeroId;
    }
    let ver: [1]u8 = [tp.version];
    let flags: [1]u8 = [tp.trace_flags];
    encodeHexLower(ver[0..], out[0..2]);
    out[2] = '-';
    encodeHexLower(tp.trace_id.bytes[0..], out[3..35]);
    out[35] = '-';
    encodeHexLower(tp.span_id.bytes[0..], out[36..52]);
    out[52] = '-';
    encodeHexLower(flags[0..], out[53..55]);
    return out[0..];
}

/// Allocates and returns the formatted W3C `traceparent` string.
pub fn formatTraceParent(alloc: std.mem.Allocator, tp: TraceParent): []const u8! {
    let buf: [TRACEPARENT_LEN]u8 = undefined;
    const formatted = formatTraceParentBuf(tp, &buf)?;
    return alloc.dupe(u8, formatted) catch return AgentTraceError.OutOfMemory;
}

// ============================================================================
// 3. Secret Redactor
// ============================================================================

fn isAsciiAlphaNumOrUnderscore(ch: u8): bool {
    return (ch >= 'a' && ch <= 'z')
        || (ch >= 'A' && ch <= 'Z')
        || (ch >= '0' && ch <= '9')
        || ch == '_';
}

fn isTokenBoundary(text: []const u8, pos: usize): bool {
    if (pos == 0) {
        return true;
    }
    return !isAsciiAlphaNumOrUnderscore(text[pos - 1]);
}

fn isSkTokenChar(ch: u8): bool {
    return isAsciiAlphaNumOrUnderscore(ch) || ch == '-' || ch == '.';
}

fn isBearerTokenChar(ch: u8): bool {
    return isAsciiAlphaNumOrUnderscore(ch)
        || ch == '-'
        || ch == '.'
        || ch == '+'
        || ch == '/'
        || ch == '='
        || ch == '~';
}

fn isGhpTokenChar(ch: u8): bool {
    return isAsciiAlphaNumOrUnderscore(ch);
}

fn isAizaTokenChar(ch: u8): bool {
    return isAsciiAlphaNumOrUnderscore(ch) || ch == '-';
}

fn isSlackTokenChar(ch: u8): bool {
    return isAsciiAlphaNumOrUnderscore(ch) || ch == '-';
}

fn matchPrefixExact(text: []const u8, pos: usize, prefix: []const u8): bool {
    if (pos + prefix.len > text.len) {
        return false;
    }
    return std.mem.eql(u8, text[pos..pos + prefix.len], prefix);
}

fn matchBearerPrefix(text: []const u8, pos: usize): bool {
    if (pos + 7 > text.len) {
        return false;
    }
    return std.ascii.eqlIgnoreCase(text[pos..pos + 6], "Bearer")
        && (text[pos + 6] == ' ' || text[pos + 6] == '\t');
}

/// Masks sensitive credentials and API tokens before trace export:
/// - OpenAI / Anthropic `sk-...` -> `[REDACTED:sk]`
/// - HTTP `Bearer <token>` (case-insensitive) -> `Bearer [REDACTED]`
/// - GitHub `ghp_...` -> `[REDACTED:ghp]`
/// - Google API `AIza...` -> `[REDACTED:AIza]`
/// - Slack `xoxb-...` -> `[REDACTED:xoxb]`
fn redactSecretsImpl(alloc: std.mem.Allocator, text: []const u8): []const u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    let i: usize = 0;
    while (i < text.len) {
        if (isTokenBoundary(text, i)) {
            // 1. Bearer <token>
            if (matchBearerPrefix(text, i)) {
                let j = i + 6;
                while (j < text.len && (text[j] == ' ' || text[j] == '\t')) {
                    j += 1;
                }
                const tok_start = j;
                while (j < text.len && isBearerTokenChar(text[j])) {
                    j += 1;
                }
                if (j - tok_start >= 6) {
                    out.appendSlice(alloc, "Bearer [REDACTED]") catch return AgentTraceError.OutOfMemory;
                    i = j;
                    continue;
                }
            }

            // 2. sk-...
            if (matchPrefixExact(text, i, "sk-")) {
                let j = i + 3;
                while (j < text.len && isSkTokenChar(text[j])) {
                    j += 1;
                }
                if (j - (i + 3) >= 8) {
                    out.appendSlice(alloc, "[REDACTED:sk]") catch return AgentTraceError.OutOfMemory;
                    i = j;
                    continue;
                }
            }

            // 3. ghp_...
            if (matchPrefixExact(text, i, "ghp_")) {
                let j = i + 4;
                while (j < text.len && isGhpTokenChar(text[j])) {
                    j += 1;
                }
                if (j - (i + 4) >= 8) {
                    out.appendSlice(alloc, "[REDACTED:ghp]") catch return AgentTraceError.OutOfMemory;
                    i = j;
                    continue;
                }
            }

            // 4. AIza...
            if (matchPrefixExact(text, i, "AIza")) {
                let j = i + 4;
                while (j < text.len && isAizaTokenChar(text[j])) {
                    j += 1;
                }
                if (j - (i + 4) >= 8) {
                    out.appendSlice(alloc, "[REDACTED:AIza]") catch return AgentTraceError.OutOfMemory;
                    i = j;
                    continue;
                }
            }

            // 5. xoxb-...
            if (matchPrefixExact(text, i, "xoxb-")) {
                let j = i + 5;
                while (j < text.len && isSlackTokenChar(text[j])) {
                    j += 1;
                }
                if (j - (i + 5) >= 8) {
                    out.appendSlice(alloc, "[REDACTED:xoxb]") catch return AgentTraceError.OutOfMemory;
                    i = j;
                    continue;
                }
            }
        }

        out.append(alloc, text[i]) catch return AgentTraceError.OutOfMemory;
        i += 1;
    }

    return out.toOwnedSlice(alloc) catch return AgentTraceError.OutOfMemory;
}

/// Masks sensitive credentials and API tokens before trace export:
/// - OpenAI / Anthropic `sk-...` -> `[REDACTED:sk]`
/// - HTTP `Bearer <token>` (case-insensitive) -> `Bearer [REDACTED]`
/// - GitHub `ghp_...` -> `[REDACTED:ghp]`
/// - Google API `AIza...` -> `[REDACTED:AIza]`
/// - Slack `xoxb-...` -> `[REDACTED:xoxb]`
pub fn redactSecrets(alloc: std.mem.Allocator, text: []const u8): []const u8! {
    return redactSecretsImpl(alloc, text);
}

// ============================================================================
// 4. GenAI Span Recorder & OTLP/JSON Exporter
// ============================================================================

pub enum GenAiSpanKind {
    AgentRun,
    LlmChat,
    ToolCall,
    Retrieval,
    HarnessPhase,
    Handoff,

    pub fn asStr(): []const u8 {
        match (_) {
            .AgentRun => return "agent_run",
            .LlmChat => return "llm_chat",
            .ToolCall => return "tool_call",
            .Retrieval => return "retrieval",
            .HarnessPhase => return "harness_phase",
            .Handoff => return "handoff",
        }
    }

    pub fn genAiOperationName(): []const u8 {
        match (_) {
            .AgentRun => return "invoke_agent",
            .LlmChat => return "chat",
            .ToolCall => return "execute_tool",
            .Retrieval => return "retrieval",
            .HarnessPhase => return "harness_phase",
            .Handoff => return "handoff",
        }
    }

    /// Maps to OTLP SpanKind enum (1 = INTERNAL, 3 = CLIENT).
    pub fn otlpSpanKind(): u32 {
        match (_) {
            .LlmChat => return 3,
            .ToolCall => return 3,
            .Retrieval => return 3,
            .AgentRun => return 1,
            .HarnessPhase => return 1,
            .Handoff => return 1,
        }
    }
}

pub struct GenAiSpan {
    trace_id: TraceId = TraceId {},
    span_id: SpanId = SpanId {},
    parent_span_id: SpanId = SpanId {},
    tenant_id: []const u8 = "",
    name: []const u8 = "",
    kind: GenAiSpanKind = .AgentRun,
    start_ms: u64 = 0,
    end_ms: u64 = 0,
    status_ok: bool = true,
    error_msg: []const u8 = "",
    gen_ai_system: []const u8 = "",
    gen_ai_model: []const u8 = "",
    input_tokens: u64 = 0,
    output_tokens: u64 = 0,
    cost_micro_usd: u64 = 0,
    tool_name: []const u8 = "",
    attributes_summary: []const u8 = "",

    pub fn durationMs(): u64 {
        if (_.end_ms >= _.start_ms) {
            return _.end_ms - _.start_ms;
        }
        return 0;
    }

    pub fn totalTokens(): u64 {
        return _.input_tokens + _.output_tokens;
    }

    pub fn isRoot(): bool {
        return _.parent_span_id.isZero();
    }

    fn freeOwned(*_, alloc: std.mem.Allocator) {
        alloc.free(_.tenant_id);
        alloc.free(_.name);
        alloc.free(_.error_msg);
        alloc.free(_.gen_ai_system);
        alloc.free(_.gen_ai_model);
        alloc.free(_.tool_name);
        alloc.free(_.attributes_summary);
        _.tenant_id = "";
        _.name = "";
        _.error_msg = "";
        _.gen_ai_system = "";
        _.gen_ai_model = "";
        _.tool_name = "";
        _.attributes_summary = "";
    }
}

fn appendOtlpStringAttr(
    out: *std.ArrayListUnmanaged(u8),
    alloc: std.mem.Allocator,
    first: *bool,
    key: []const u8,
    value: []const u8,
): void! {
    if (!first.*) {
        out.append(alloc, ',') catch return AgentTraceError.OutOfMemory;
    }
    first.* = false;
    out.appendSlice(alloc, "{\"key\":") catch return AgentTraceError.OutOfMemory;
    appendJsonEscaped(out, alloc, key)?;
    out.appendSlice(alloc, ",\"value\":{\"stringValue\":") catch return AgentTraceError.OutOfMemory;
    appendJsonEscaped(out, alloc, value)?;
    out.appendSlice(alloc, "}}") catch return AgentTraceError.OutOfMemory;
}

fn appendOtlpIntAttr(
    out: *std.ArrayListUnmanaged(u8),
    alloc: std.mem.Allocator,
    first: *bool,
    key: []const u8,
    value: u64,
): void! {
    if (!first.*) {
        out.append(alloc, ',') catch return AgentTraceError.OutOfMemory;
    }
    first.* = false;
    out.appendSlice(alloc, "{\"key\":") catch return AgentTraceError.OutOfMemory;
    appendJsonEscaped(out, alloc, key)?;
    out.appendSlice(alloc, ",\"value\":{\"intValue\":\"") catch return AgentTraceError.OutOfMemory;
    appendU64(out, alloc, value)?;
    out.appendSlice(alloc, "\"}}") catch return AgentTraceError.OutOfMemory;
}

pub class AgentTracer {
    alloc: std.mem.Allocator,
    service_name: []const u8 = "",
    tenant_id: []const u8 = "",
    trace_id: TraceId = TraceId {},
    spans: std.ArrayListUnmanaged(GenAiSpan) = .empty,
    active: bool = true,

    /// Creates a new tracer with a freshly generated CSPRNG W3C `TraceId`.
    pub static fn init(
        alloc: std.mem.Allocator,
        service_name: []const u8,
        tenant_id: []const u8,
    ): AgentTracer! {
        return AgentTracer.initWithTraceId(alloc, service_name, tenant_id, generateTraceId());
    }

    /// Creates a tracer bound to an explicit non-zero `TraceId`.
    pub static fn initWithTraceId(
        alloc: std.mem.Allocator,
        service_name: []const u8,
        tenant_id: []const u8,
        trace_id: TraceId,
    ): AgentTracer! {
        if (trace_id.isZero()) {
            return AgentTraceError.AllZeroId;
        }
        const owned_service = alloc.dupe(u8, service_name) catch return AgentTraceError.OutOfMemory;
        errdefer alloc.free(owned_service);
        const owned_tenant = alloc.dupe(u8, tenant_id) catch return AgentTraceError.OutOfMemory;
        return AgentTracer {
            alloc: alloc,
            service_name: owned_service,
            tenant_id: owned_tenant,
            trace_id: trace_id,
            spans: .empty,
            active: true,
        };
    }

    /// Creates a tracer continuing from an incoming W3C `traceparent` header.
    pub static fn initFromTraceParent(
        alloc: std.mem.Allocator,
        service_name: []const u8,
        tenant_id: []const u8,
        header: []const u8,
    ): AgentTracer! {
        const tp = parseTraceParent(header)?;
        return AgentTracer.initWithTraceId(alloc, service_name, tenant_id, tp.trace_id);
    }

    ~init() {
        if (_.active) {
            let i: usize = 0;
            while (i < _.spans.items.len) {
                _.spans.items[i].freeOwned(_.alloc);
                i += 1;
            }
            _.spans.deinit(_.alloc);
            _.alloc.free(_.service_name);
            _.alloc.free(_.tenant_id);
            _.service_name = "";
            _.tenant_id = "";
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    /// Starts a new GenAI span under `parent_span_id` (pass `SpanId.zero()` for a root span).
    /// Returns the index of the newly recorded span.
    pub fn startSpan(
        *_,
        name: []const u8,
        kind: GenAiSpanKind,
        parent_span_id: SpanId,
        start_ms: u64,
    ): usize! {
        const owned_tenant = _.alloc.dupe(u8, _.tenant_id) catch return AgentTraceError.OutOfMemory;
        errdefer _.alloc.free(owned_tenant);
        const owned_name = _.alloc.dupe(u8, name) catch return AgentTraceError.OutOfMemory;
        errdefer _.alloc.free(owned_name);
        const owned_err = _.alloc.dupe(u8, "") catch return AgentTraceError.OutOfMemory;
        errdefer _.alloc.free(owned_err);
        const owned_sys = _.alloc.dupe(u8, "") catch return AgentTraceError.OutOfMemory;
        errdefer _.alloc.free(owned_sys);
        const owned_model = _.alloc.dupe(u8, "") catch return AgentTraceError.OutOfMemory;
        errdefer _.alloc.free(owned_model);
        const owned_tool = _.alloc.dupe(u8, "") catch return AgentTraceError.OutOfMemory;
        errdefer _.alloc.free(owned_tool);
        const owned_summary = _.alloc.dupe(u8, "") catch return AgentTraceError.OutOfMemory;
        errdefer _.alloc.free(owned_summary);

        const idx = _.spans.items.len;
        const span = GenAiSpan {
            trace_id: _.trace_id,
            span_id: generateSpanId(),
            parent_span_id: parent_span_id,
            tenant_id: owned_tenant,
            name: owned_name,
            kind: kind,
            start_ms: start_ms,
            end_ms: start_ms,
            status_ok: true,
            error_msg: owned_err,
            gen_ai_system: owned_sys,
            gen_ai_model: owned_model,
            input_tokens: 0,
            output_tokens: 0,
            cost_micro_usd: 0,
            tool_name: owned_tool,
            attributes_summary: owned_summary,
        };
        _.spans.append(_.alloc, span) catch return AgentTraceError.OutOfMemory;
        return idx;
    }

    /// Completes span `idx` with end timestamp, status flag, and optional error message.
    pub fn endSpan(*_, idx: usize, end_ms: u64, ok: bool, err_msg: []const u8): void! {
        if (idx >= _.spans.items.len) {
            return AgentTraceError.InvalidSpanIndex;
        }
        const owned_err = _.alloc.dupe(u8, err_msg) catch return AgentTraceError.OutOfMemory;
        _.alloc.free(_.spans.items[idx].error_msg);
        _.spans.items[idx].end_ms = end_ms;
        _.spans.items[idx].status_ok = ok;
        _.spans.items[idx].error_msg = owned_err;
    }

    /// Records OpenTelemetry GenAI LLM system, model, token usage, and cost on span `idx`.
    pub fn setLlmUsage(
        *_,
        idx: usize,
        system: []const u8,
        model: []const u8,
        in_tok: u64,
        out_tok: u64,
        cost_micro_usd: u64,
    ): void! {
        if (idx >= _.spans.items.len) {
            return AgentTraceError.InvalidSpanIndex;
        }
        const owned_sys = _.alloc.dupe(u8, system) catch return AgentTraceError.OutOfMemory;
        errdefer _.alloc.free(owned_sys);
        const owned_model = _.alloc.dupe(u8, model) catch return AgentTraceError.OutOfMemory;

        _.alloc.free(_.spans.items[idx].gen_ai_system);
        _.alloc.free(_.spans.items[idx].gen_ai_model);
        _.spans.items[idx].gen_ai_system = owned_sys;
        _.spans.items[idx].gen_ai_model = owned_model;
        _.spans.items[idx].input_tokens = in_tok;
        _.spans.items[idx].output_tokens = out_tok;
        _.spans.items[idx].cost_micro_usd = cost_micro_usd;
    }

    /// Records tool name and attributes summary on span `idx`.
    pub fn setToolInfo(*_, idx: usize, tool_name: []const u8, summary: []const u8): void! {
        if (idx >= _.spans.items.len) {
            return AgentTraceError.InvalidSpanIndex;
        }
        const owned_tool = _.alloc.dupe(u8, tool_name) catch return AgentTraceError.OutOfMemory;
        errdefer _.alloc.free(owned_tool);
        const owned_summary = _.alloc.dupe(u8, summary) catch return AgentTraceError.OutOfMemory;

        _.alloc.free(_.spans.items[idx].tool_name);
        _.alloc.free(_.spans.items[idx].attributes_summary);
        _.spans.items[idx].tool_name = owned_tool;
        _.spans.items[idx].attributes_summary = owned_summary;
    }

    /// Builds a W3C `TraceParent` for propagating context downstream from span `idx`.
    pub fn traceParentForSpan(idx: usize, sampled: bool): TraceParent! {
        if (idx >= _.spans.items.len) {
            return AgentTraceError.InvalidSpanIndex;
        }
        const flags: u8 = if (sampled) TRACE_FLAG_SAMPLED else 0x00;
        return TraceParent {
            version: 0x00,
            trace_id: _.trace_id,
            span_id: _.spans.items[idx].span_id,
            trace_flags: flags,
        };
    }

    pub fn spanCount(): usize {
        return _.spans.items.len;
    }

    pub fn spanAt(idx: usize): GenAiSpan? {
        if (idx >= _.spans.items.len) {
            return null;
        }
        return _.spans.items[idx];
    }

    pub fn totalInputTokens(): u64 {
        let total: u64 = 0;
        let i: usize = 0;
        while (i < _.spans.items.len) {
            total += _.spans.items[i].input_tokens;
            i += 1;
        }
        return total;
    }

    pub fn totalOutputTokens(): u64 {
        let total: u64 = 0;
        let i: usize = 0;
        while (i < _.spans.items.len) {
            total += _.spans.items[i].output_tokens;
            i += 1;
        }
        return total;
    }

    pub fn totalTokens(): u64 {
        return _.totalInputTokens() + _.totalOutputTokens();
    }

    pub fn totalCostMicroUsd(): u64 {
        let total: u64 = 0;
        let i: usize = 0;
        while (i < _.spans.items.len) {
            total += _.spans.items[i].cost_micro_usd;
            i += 1;
        }
        return total;
    }

    /// Instance helper delegating to `redactSecrets`.
    pub fn redactSecrets(alloc: std.mem.Allocator, text: []const u8): []const u8! {
        * = _;
        return redactSecretsImpl(alloc, text);
    }

    /// Exports all recorded spans as valid OTLP/HTTP `resourceSpans` JSON with
    /// OpenTelemetry GenAI Semantic Convention (`gen_ai.*`) attributes.
    /// Automatically redacts secrets in span names, summaries, tool names, and error messages.
    pub fn exportOtlpJson(alloc: std.mem.Allocator): []const u8! {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);

        out.appendSlice(alloc, "{\"resourceSpans\":[{\"resource\":{\"attributes\":[") catch return AgentTraceError.OutOfMemory;

        let res_first = true;
        appendOtlpStringAttr(&out, alloc, &res_first, "service.name", _.service_name)?;
        if (_.tenant_id.len > 0) {
            appendOtlpStringAttr(&out, alloc, &res_first, "tenant.id", _.tenant_id)?;
        }

        out.appendSlice(alloc, "]},\"scopeSpans\":[{\"scope\":{\"name\":\"@cap/agent-trace\",\"version\":\"") catch return AgentTraceError.OutOfMemory;
        out.appendSlice(alloc, AGENT_TRACE_VERSION) catch return AgentTraceError.OutOfMemory;
        out.appendSlice(alloc, "\"},\"spans\":[") catch return AgentTraceError.OutOfMemory;

        let i: usize = 0;
        while (i < _.spans.items.len) {
            if (i > 0) {
                out.append(alloc, ',') catch return AgentTraceError.OutOfMemory;
            }
            const span = _.spans.items[i];

            let tid_hex: [32]u8 = undefined;
            const tid_str = span.trace_id.toHexBuf(&tid_hex);
            let sid_hex: [16]u8 = undefined;
            const sid_str = span.span_id.toHexBuf(&sid_hex);

            out.appendSlice(alloc, "{\"traceId\":\"") catch return AgentTraceError.OutOfMemory;
            out.appendSlice(alloc, tid_str) catch return AgentTraceError.OutOfMemory;
            out.appendSlice(alloc, "\",\"spanId\":\"") catch return AgentTraceError.OutOfMemory;
            out.appendSlice(alloc, sid_str) catch return AgentTraceError.OutOfMemory;
            out.append(alloc, '"') catch return AgentTraceError.OutOfMemory;

            if (!span.parent_span_id.isZero()) {
                let pid_hex: [16]u8 = undefined;
                const pid_str = span.parent_span_id.toHexBuf(&pid_hex);
                out.appendSlice(alloc, ",\"parentSpanId\":\"") catch return AgentTraceError.OutOfMemory;
                out.appendSlice(alloc, pid_str) catch return AgentTraceError.OutOfMemory;
                out.append(alloc, '"') catch return AgentTraceError.OutOfMemory;
            }

            const safe_name = redactSecretsImpl(alloc, span.name)?;
            defer alloc.free(safe_name);
            out.appendSlice(alloc, ",\"name\":") catch return AgentTraceError.OutOfMemory;
            appendJsonEscaped(&out, alloc, safe_name)?;

            out.appendSlice(alloc, ",\"kind\":") catch return AgentTraceError.OutOfMemory;
            appendU32(&out, alloc, span.kind.otlpSpanKind())?;

            out.appendSlice(alloc, ",\"startTimeUnixNano\":\"") catch return AgentTraceError.OutOfMemory;
            appendU64(&out, alloc, span.start_ms * 1000000)?;
            out.appendSlice(alloc, "\",\"endTimeUnixNano\":\"") catch return AgentTraceError.OutOfMemory;
            appendU64(&out, alloc, span.end_ms * 1000000)?;
            out.appendSlice(alloc, "\",\"attributes\":[") catch return AgentTraceError.OutOfMemory;

            let attr_first = true;
            appendOtlpStringAttr(&out, alloc, &attr_first, "gen_ai.operation.name", span.kind.genAiOperationName())?;
            appendOtlpStringAttr(&out, alloc, &attr_first, "cap.span.kind", span.kind.asStr())?;

            if (span.tenant_id.len > 0) {
                appendOtlpStringAttr(&out, alloc, &attr_first, "tenant.id", span.tenant_id)?;
            }
            if (span.gen_ai_system.len > 0) {
                appendOtlpStringAttr(&out, alloc, &attr_first, "gen_ai.system", span.gen_ai_system)?;
            }
            if (span.gen_ai_model.len > 0) {
                appendOtlpStringAttr(&out, alloc, &attr_first, "gen_ai.request.model", span.gen_ai_model)?;
            }
            if (span.input_tokens > 0 || span.gen_ai_system.len > 0) {
                appendOtlpIntAttr(&out, alloc, &attr_first, "gen_ai.usage.input_tokens", span.input_tokens)?;
            }
            if (span.output_tokens > 0 || span.gen_ai_system.len > 0) {
                appendOtlpIntAttr(&out, alloc, &attr_first, "gen_ai.usage.output_tokens", span.output_tokens)?;
            }
            if (span.cost_micro_usd > 0) {
                appendOtlpIntAttr(&out, alloc, &attr_first, "gen_ai.usage.cost_micro_usd", span.cost_micro_usd)?;
            }
            if (span.tool_name.len > 0) {
                const safe_tool = redactSecretsImpl(alloc, span.tool_name)?;
                defer alloc.free(safe_tool);
                appendOtlpStringAttr(&out, alloc, &attr_first, "gen_ai.tool.name", safe_tool)?;
            }
            if (span.attributes_summary.len > 0) {
                const safe_summary = redactSecretsImpl(alloc, span.attributes_summary)?;
                defer alloc.free(safe_summary);
                appendOtlpStringAttr(&out, alloc, &attr_first, "cap.attributes.summary", safe_summary)?;
            }

            out.appendSlice(alloc, "],\"status\":") catch return AgentTraceError.OutOfMemory;
            if (span.status_ok) {
                out.appendSlice(alloc, "{\"code\":1}") catch return AgentTraceError.OutOfMemory;
            } else {
                const safe_err = redactSecretsImpl(alloc, span.error_msg)?;
                defer alloc.free(safe_err);
                out.appendSlice(alloc, "{\"code\":2,\"message\":") catch return AgentTraceError.OutOfMemory;
                appendJsonEscaped(&out, alloc, safe_err)?;
                out.append(alloc, '}') catch return AgentTraceError.OutOfMemory;
            }

            out.append(alloc, '}') catch return AgentTraceError.OutOfMemory;
            i += 1;
        }

        out.appendSlice(alloc, "]}]}]}") catch return AgentTraceError.OutOfMemory;
        return out.toOwnedSlice(alloc) catch return AgentTraceError.OutOfMemory;
    }
}
