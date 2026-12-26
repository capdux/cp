// @agent/telemetry/otelGenAi — OpenTelemetry GenAI v1.30+ Semantic Conventions,
// W3C TraceContext (`traceparent`) codec, and OTLP/JSON (`resourceSpans`) batch exporter.
// 100% Pure-CP, Zero-FFI, Strict-RAII (`~init()` / `deinit()`), zero `unsafe` blocks.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

pub const OTEL_GEN_AI_SCHEMA_URL: []const u8 = "https://opentelemetry.io/schemas/1.30.0";
pub const OTEL_SCOPE_NAME: []const u8 = "@agent/telemetry";
pub const OTEL_SCOPE_VERSION: []const u8 = "0.2.0";

// OpenTelemetry GenAI v1.30+ standard semantic attribute keys
pub const ATTR_SERVICE_NAME: []const u8 = "service.name";
pub const ATTR_SERVICE_VERSION: []const u8 = "service.version";
pub const ATTR_GEN_AI_SYSTEM: []const u8 = "gen_ai.system";
pub const ATTR_GEN_AI_OPERATION_NAME: []const u8 = "gen_ai.operation.name";
pub const ATTR_GEN_AI_REQUEST_MODEL: []const u8 = "gen_ai.request.model";
pub const ATTR_GEN_AI_RESPONSE_MODEL: []const u8 = "gen_ai.response.model";
pub const ATTR_GEN_AI_USAGE_INPUT_TOKENS: []const u8 = "gen_ai.usage.input_tokens";
pub const ATTR_GEN_AI_USAGE_OUTPUT_TOKENS: []const u8 = "gen_ai.usage.output_tokens";
pub const ATTR_GEN_AI_RESPONSE_FINISH_REASONS: []const u8 = "gen_ai.response.finish_reasons";
pub const ATTR_GEN_AI_TOOL_NAME: []const u8 = "gen_ai.tool.name";
pub const ATTR_GEN_AI_TOOL_CALL_ID: []const u8 = "gen_ai.tool.call.id";
pub const ATTR_GEN_AI_AGENT_NAME: []const u8 = "gen_ai.agent.name";
pub const ATTR_GEN_AI_AGENT_ID: []const u8 = "gen_ai.agent.id";
pub const ATTR_ERROR_TYPE: []const u8 = "error.type";

pub const W3C_TRACEPARENT_LEN: usize = 55;
pub const W3C_TRACE_FLAG_SAMPLED: u8 = 0x01;

pub err OtelGenAiError {
    OutOfMemory,
    InvalidTraceparent,
    UnsupportedTraceVersion,
    InvalidTraceId,
    InvalidSpanId,
    InvalidTraceFlags,
    ZeroTraceId,
    ZeroSpanId,
    InvalidSpanTimeRange,
}

// ============================================================================
// 1. W3C TraceContext (`traceparent`: 00-<32hex>-<16hex>-<2hex>)
// ============================================================================

fn parseLowerHexNibble(c: u8): u8? {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return (c - 'a') + 10;
    return null;
}

fn parseLowerHexByte(hi: u8, lo: u8): u8? {
    const h = parseLowerHexNibble(hi) ?? return null;
    const l = parseLowerHexNibble(lo) ?? return null;
    return (h << 4) | l;
}

fn isValidNonZeroLowerHex(slice: []const u8): i8 {
    // Returns: 1 = valid & non-zero, 0 = valid hex but all zeros, -1 = invalid hex char
    let all_zero = true;
    let i: usize = 0;
    while (i < slice.len) : (i += 1) {
        const c = slice[i];
        if (parseLowerHexNibble(c) == null) return -1;
        if (c != '0') all_zero = false;
    }
    return if (all_zero) 0 else 1;
}

fn trimOws(src: []const u8): []const u8 {
    return std.mem.trim(u8, src, " \t");
}

fn hexDigitLower(v: u8): u8 {
    const table = "0123456789abcdef";
    return table[(v & 0x0f) as usize];
}

pub struct W3cTraceContext {
    pub version: u8 = 0,
    pub trace_id: [32]u8,
    pub span_id: [16]u8,
    pub trace_flags: u8 = W3C_TRACE_FLAG_SAMPLED,

    pub static fn parse(header: []const u8): W3cTraceContext! {
        return parseTraceparent(header);
    }

    pub fn isSampled(): bool {
        return (_.trace_flags & W3C_TRACE_FLAG_SAMPLED) != 0;
    }

    pub fn traceIdSlice(): []const u8 {
        return _.trace_id[0..];
    }

    pub fn spanIdSlice(): []const u8 {
        return _.span_id[0..];
    }

    /// Formats this context into W3C `traceparent` header bytes:
    /// `<2hex>-<32hex>-<16hex>-<2hex>` (always 55 lowercase ASCII bytes).
    pub fn formatTraceparent(alloc: std.mem.Allocator): OwnedBytes! {
        if (_.version != 0) return OtelGenAiError.UnsupportedTraceVersion;
        const tid_chk = isValidNonZeroLowerHex(_.trace_id[0..]);
        if (tid_chk < 0) return OtelGenAiError.InvalidTraceId;
        if (tid_chk == 0) return OtelGenAiError.ZeroTraceId;
        const sid_chk = isValidNonZeroLowerHex(_.span_id[0..]);
        if (sid_chk < 0) return OtelGenAiError.InvalidSpanId;
        if (sid_chk == 0) return OtelGenAiError.ZeroSpanId;

        let out = OwnedBytes.init(alloc);
        out.reserve(W3C_TRACEPARENT_LEN) catch return OtelGenAiError.OutOfMemory;

        let ver_buf: [2]u8 = [hexDigitLower(_.version >> 4), hexDigitLower(_.version)];
        let flg_buf: [2]u8 = [hexDigitLower(_.trace_flags >> 4), hexDigitLower(_.trace_flags)];

        out.appendSlice(ver_buf[0..]) catch return OtelGenAiError.OutOfMemory;
        out.appendByte('-') catch return OtelGenAiError.OutOfMemory;
        out.appendSlice(_.trace_id[0..]) catch return OtelGenAiError.OutOfMemory;
        out.appendByte('-') catch return OtelGenAiError.OutOfMemory;
        out.appendSlice(_.span_id[0..]) catch return OtelGenAiError.OutOfMemory;
        out.appendByte('-') catch return OtelGenAiError.OutOfMemory;
        out.appendSlice(flg_buf[0..]) catch return OtelGenAiError.OutOfMemory;
        return out;
    }
}

/// Strictly parses a W3C TraceContext v00 `traceparent` header:
/// `00-<32 lowercase hex>-<16 lowercase hex>-<2 lowercase hex>`.
/// Rejects malformed delimiters, non-00 versions, non-lowercase/non-hex bytes,
/// and all-zero `trace_id` or `span_id`.
pub fn parseTraceparent(header: []const u8): W3cTraceContext! {
    const clean = trimOws(header);
    if (clean.len != W3C_TRACEPARENT_LEN) {
        return OtelGenAiError.InvalidTraceparent;
    }
    if (clean[2] != '-' || clean[35] != '-' || clean[52] != '-') {
        return OtelGenAiError.InvalidTraceparent;
    }

    const version = parseLowerHexByte(clean[0], clean[1]) ?? return OtelGenAiError.InvalidTraceparent;
    if (version != 0) {
        return OtelGenAiError.UnsupportedTraceVersion;
    }

    const tid_slice = clean[3..35];
    const tid_chk = isValidNonZeroLowerHex(tid_slice);
    if (tid_chk < 0) return OtelGenAiError.InvalidTraceId;
    if (tid_chk == 0) return OtelGenAiError.ZeroTraceId;

    const sid_slice = clean[36..52];
    const sid_chk = isValidNonZeroLowerHex(sid_slice);
    if (sid_chk < 0) return OtelGenAiError.InvalidSpanId;
    if (sid_chk == 0) return OtelGenAiError.ZeroSpanId;

    const flags = parseLowerHexByte(clean[53], clean[54]) ?? return OtelGenAiError.InvalidTraceFlags;

    let tid: [32]u8 = undefined;
    @memcpy(tid[0..], tid_slice);
    let sid: [16]u8 = undefined;
    @memcpy(sid[0..], sid_slice);

    return W3cTraceContext {
        version: version,
        trace_id: tid,
        span_id: sid,
        trace_flags: flags,
    };
}

/// Free-function helper mirroring `W3cTraceContext.formatTraceparent(alloc)`.
pub fn formatTraceparent(alloc: std.mem.Allocator, trace_ctx: W3cTraceContext): OwnedBytes! {
    return trace_ctx.formatTraceparent(alloc);
}

// ============================================================================
// 2. OTel GenAI Semantic Enums & Span Descriptor
// ============================================================================

pub enum GenAiOperation: u8 {
    Chat = 0,
    Embeddings = 1,
    ExecuteTool = 2,
    InvokeAgent = 3,
    CreateAgent = 4,

    pub fn asOtelName(): []const u8 {
        return switch (_) {
            .Chat => "chat",
            .Embeddings => "embeddings",
            .ExecuteTool => "execute_tool",
            .InvokeAgent => "invoke_agent",
            .CreateAgent => "create_agent",
        };
    }

    pub fn otlpSpanKind(): u8 {
        // OTLP SpanKind: 1=INTERNAL, 3=CLIENT
        return switch (_) {
            .Chat => 3,
            .Embeddings => 3,
            .ExecuteTool => 1,
            .InvokeAgent => 1,
            .CreateAgent => 1,
        };
    }
}

pub enum OtelSpanStatus: u8 {
    Unset = 0,
    Ok = 1,
    Error = 2,

    pub fn otlpCode(): u8 {
        return switch (_) {
            .Unset => 0,
            .Ok => 1,
            .Error => 2,
        };
    }

    pub fn asLabel(): []const u8 {
        return switch (_) {
            .Unset => "unset",
            .Ok => "ok",
            .Error => "error",
        };
    }
}

pub struct OtelGenAiSpan {
    pub trace_id: []const u8 = "",
    pub span_id: []const u8 = "",
    pub parent_span_id: []const u8 = "",
    pub name: []const u8 = "",
    pub system: []const u8 = "",
    pub operation: GenAiOperation = .Chat,
    pub request_model: []const u8 = "",
    pub response_model: []const u8 = "",
    pub input_tokens: u64 = 0,
    pub output_tokens: u64 = 0,
    pub record_zero_usage: bool = false,
    /// Comma-separated finish reasons (e.g. "stop" or "tool_calls,stop"),
    /// serialized as an OTLP `arrayValue` of `stringValue` per GenAI v1.30+.
    pub finish_reasons: []const u8 = "",
    pub tool_name: []const u8 = "",
    pub tool_call_id: []const u8 = "",
    pub agent_name: []const u8 = "",
    pub agent_id: []const u8 = "",
    pub error_type: []const u8 = "",
    pub start_time_unix_nano: u64 = 0,
    pub end_time_unix_nano: u64 = 0,
    pub status: OtelSpanStatus = .Unset,
    pub status_message: []const u8 = "",
}

// ============================================================================
// 3. Internal Owned Span Storage & OTLP/JSON Serialization Helpers
// ============================================================================

struct StoredOtelGenAiSpan {
    trace_id: OwnedBytes,
    span_id: OwnedBytes,
    parent_span_id: OwnedBytes,
    name: OwnedBytes,
    system: OwnedBytes,
    operation: GenAiOperation,
    request_model: OwnedBytes,
    response_model: OwnedBytes,
    input_tokens: u64,
    output_tokens: u64,
    record_zero_usage: bool,
    finish_reasons: OwnedBytes,
    tool_name: OwnedBytes,
    tool_call_id: OwnedBytes,
    agent_name: OwnedBytes,
    agent_id: OwnedBytes,
    error_type: OwnedBytes,
    start_time_unix_nano: u64,
    end_time_unix_nano: u64,
    status: OtelSpanStatus,
    status_message: OwnedBytes,

    fn deinit(*_) {
        _.trace_id.deinit();
        _.span_id.deinit();
        _.parent_span_id.deinit();
        _.name.deinit();
        _.system.deinit();
        _.request_model.deinit();
        _.response_model.deinit();
        _.finish_reasons.deinit();
        _.tool_name.deinit();
        _.tool_call_id.deinit();
        _.agent_name.deinit();
        _.agent_id.deinit();
        _.error_type.deinit();
        _.status_message.deinit();
    }
}

fn copyOwnedBytes(alloc: std.mem.Allocator, src: []const u8): OwnedBytes! {
    return OwnedBytes.fromSlice(alloc, src) catch return OtelGenAiError.OutOfMemory;
}

fn appendStr(dst: *OwnedBytes, src: []const u8): void! {
    if (src.len > 0) {
        dst.appendSlice(src) catch return OtelGenAiError.OutOfMemory;
    }
}

fn appendByte(dst: *OwnedBytes, b: u8): void! {
    dst.appendByte(b) catch return OtelGenAiError.OutOfMemory;
}

fn appendU64Dec(dst: *OwnedBytes, v: u64): void! {
    let tmp: [24]u8 = undefined;
    const text = std.fmt.bufPrint(&tmp, "{d}", .{v}) catch return OtelGenAiError.OutOfMemory;
    appendStr(dst, text)?;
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

fn appendAttrString(dst: *OwnedBytes, key: []const u8, val: []const u8, need_comma: *bool): void! {
    if (need_comma.*) {
        appendByte(dst, ',')?;
    }
    appendStr(dst, "{\"key\":")?;
    appendJsonStr(dst, key)?;
    appendStr(dst, ",\"value\":{\"stringValue\":")?;
    appendJsonStr(dst, val)?;
    appendStr(dst, "}}")?;
    need_comma.* = true;
}

fn appendAttrInt(dst: *OwnedBytes, key: []const u8, val: u64, need_comma: *bool): void! {
    if (need_comma.*) {
        appendByte(dst, ',')?;
    }
    appendStr(dst, "{\"key\":")?;
    appendJsonStr(dst, key)?;
    appendStr(dst, ",\"value\":{\"intValue\":\"")?;
    appendU64Dec(dst, val)?;
    appendStr(dst, "\"}}")?;
    need_comma.* = true;
}

fn appendAttrStringArrayCsv(dst: *OwnedBytes, key: []const u8, csv: []const u8, need_comma: *bool): void! {
    // Check if there is at least one non-empty token in csv
    let has_any = false;
    let scan: usize = 0;
    while (scan < csv.len) {
        let end = scan;
        while (end < csv.len && csv[end] != ',') : (end += 1) {}
        if (trimOws(csv[scan..end]).len > 0) {
            has_any = true;
            break;
        }
        scan = if (end < csv.len) end + 1 else csv.len;
    }
    if (!has_any) return;

    if (need_comma.*) {
        appendByte(dst, ',')?;
    }
    appendStr(dst, "{\"key\":")?;
    appendJsonStr(dst, key)?;
    appendStr(dst, ",\"value\":{\"arrayValue\":{\"values\":[")?;

    let pos: usize = 0;
    let first_item = true;
    while (pos < csv.len) {
        let end = pos;
        while (end < csv.len && csv[end] != ',') : (end += 1) {}
        const item = trimOws(csv[pos..end]);
        if (item.len > 0) {
            if (!first_item) {
                appendByte(dst, ',')?;
            }
            appendStr(dst, "{\"stringValue\":")?;
            appendJsonStr(dst, item)?;
            appendByte(dst, '}')?;
            first_item = false;
        }
        pos = if (end < csv.len) end + 1 else csv.len;
    }

    appendStr(dst, "]}}}")?;
    need_comma.* = true;
}

fn synthesizeSpanName(alloc: std.mem.Allocator, span: OtelGenAiSpan): OwnedBytes! {
    if (span.name.len > 0) {
        return copyOwnedBytes(alloc, span.name);
    }
    let out = OwnedBytes.init(alloc);
    appendStr(*out, span.operation.asOtelName())?;
    const suffix = switch (span.operation) {
        .Chat => span.request_model,
        .Embeddings => span.request_model,
        .ExecuteTool => span.tool_name,
        .InvokeAgent => span.agent_name,
        .CreateAgent => span.agent_name,
    };
    if (suffix.len > 0) {
        appendByte(*out, ' ')?;
        appendStr(*out, suffix)?;
    }
    return out;
}

// ============================================================================
// 4. OtelGenAiBatchExporter (OTLP/JSON `resourceSpans`)
// ============================================================================

pub struct OtelGenAiBatchExporter {
    alloc: std.mem.Allocator,
    spans: ManagedVec<StoredOtelGenAiSpan>,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): OtelGenAiBatchExporter {
        return OtelGenAiBatchExporter {
            alloc: alloc,
            spans: ManagedVec<StoredOtelGenAiSpan>.init(alloc),
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            let i: usize = 0;
            while (i < _.spans.items.len) : (i += 1) {
                _.spans.items[i].deinit();
            }
            _.spans.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn count(): usize {
        return _.spans.items.len;
    }

    pub fn isEmpty(): bool {
        return _.spans.items.len == 0;
    }

    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _.spans.items.len) : (i += 1) {
            _.spans.items[i].deinit();
        }
        _.spans.clearRetainingCapacity();
    }

    /// Validates and records a GenAI span into the batch buffer.
    /// Deep-copies all string fields into RAII `OwnedBytes` so caller slices may be ephemeral.
    pub fn addSpan(*_, span: OtelGenAiSpan): void! {
        if (span.end_time_unix_nano > 0 && span.end_time_unix_nano < span.start_time_unix_nano) {
            return OtelGenAiError.InvalidSpanTimeRange;
        }

        let trace_id = copyOwnedBytes(_.alloc, span.trace_id)?;
        let span_id = copyOwnedBytes(_.alloc, span.span_id)?;
        let parent_span_id = copyOwnedBytes(_.alloc, span.parent_span_id)?;
        let name = synthesizeSpanName(_.alloc, span)?;
        let system = copyOwnedBytes(_.alloc, span.system)?;
        let request_model = copyOwnedBytes(_.alloc, span.request_model)?;
        let response_model = copyOwnedBytes(_.alloc, span.response_model)?;
        let finish_reasons = copyOwnedBytes(_.alloc, span.finish_reasons)?;
        let tool_name = copyOwnedBytes(_.alloc, span.tool_name)?;
        let tool_call_id = copyOwnedBytes(_.alloc, span.tool_call_id)?;
        let agent_name = copyOwnedBytes(_.alloc, span.agent_name)?;
        let agent_id = copyOwnedBytes(_.alloc, span.agent_id)?;
        let error_type = copyOwnedBytes(_.alloc, span.error_type)?;
        let status_message = copyOwnedBytes(_.alloc, span.status_message)?;

        // Reserve before moving so `appendAssumeCapacity` cannot fail after ownership transfer.
        _.spans.reserve(1) catch return OtelGenAiError.OutOfMemory;
        _.spans.appendAssumeCapacity(StoredOtelGenAiSpan {
            trace_id: move trace_id,
            span_id: move span_id,
            parent_span_id: move parent_span_id,
            name: move name,
            system: move system,
            operation: span.operation,
            request_model: move request_model,
            response_model: move response_model,
            input_tokens: span.input_tokens,
            output_tokens: span.output_tokens,
            record_zero_usage: span.record_zero_usage,
            finish_reasons: move finish_reasons,
            tool_name: move tool_name,
            tool_call_id: move tool_call_id,
            agent_name: move agent_name,
            agent_id: move agent_id,
            error_type: move error_type,
            start_time_unix_nano: span.start_time_unix_nano,
            end_time_unix_nano: span.end_time_unix_nano,
            status: span.status,
            status_message: move status_message,
        });
    }

    /// Convenience helper that binds a `W3cTraceContext` (`trace_id` & `span_id`) to `span`.
    pub fn addSpanWithContext(
        *_,
        trace_ctx: W3cTraceContext,
        parent_span_id: []const u8,
        span: OtelGenAiSpan,
    ): void! {
        _.addSpan(OtelGenAiSpan {
            trace_id: trace_ctx.traceIdSlice(),
            span_id: trace_ctx.spanIdSlice(),
            parent_span_id: parent_span_id,
            name: span.name,
            system: span.system,
            operation: span.operation,
            request_model: span.request_model,
            response_model: span.response_model,
            input_tokens: span.input_tokens,
            output_tokens: span.output_tokens,
            record_zero_usage: span.record_zero_usage,
            finish_reasons: span.finish_reasons,
            tool_name: span.tool_name,
            tool_call_id: span.tool_call_id,
            agent_name: span.agent_name,
            agent_id: span.agent_id,
            error_type: span.error_type,
            start_time_unix_nano: span.start_time_unix_nano,
            end_time_unix_nano: span.end_time_unix_nano,
            status: span.status,
            status_message: span.status_message,
        })?;
    }

    /// Exports all buffered spans as a standard OTLP/JSON `resourceSpans` payload
    /// compatible with Grafana Tempo, Jaeger, Langfuse, Datadog, and OTel Collector.
    pub fn exportOtlpJson(
        alloc: std.mem.Allocator,
        service_name: []const u8,
        service_version: []const u8,
    ): OwnedBytes! {
        let out = OwnedBytes.init(alloc);
        const eff_service = if (service_name.len > 0) service_name else "cap-agent";

        appendStr(*out, "{\"resourceSpans\":[{\"resource\":{\"attributes\":[")?;
        let res_comma = false;
        appendAttrString(*out, ATTR_SERVICE_NAME, eff_service, *res_comma)?;
        if (service_version.len > 0) {
            appendAttrString(*out, ATTR_SERVICE_VERSION, service_version, *res_comma)?;
        }
        appendStr(*out, "]},\"scopeSpans\":[{\"scope\":{\"name\":")?;
        appendJsonStr(*out, OTEL_SCOPE_NAME)?;
        appendStr(*out, ",\"version\":")?;
        appendJsonStr(*out, OTEL_SCOPE_VERSION)?;
        appendStr(*out, "},\"schemaUrl\":")?;
        appendJsonStr(*out, OTEL_GEN_AI_SCHEMA_URL)?;
        appendStr(*out, ",\"spans\":[")?;

        let i: usize = 0;
        while (i < _.spans.items.len) : (i += 1) {
            if (i > 0) {
                appendByte(*out, ',')?;
            }
            const sp = _.spans.items[i];
            appendStr(*out, "{\"traceId\":")?;
            appendJsonStr(*out, sp.trace_id.asSlice())?;
            appendStr(*out, ",\"spanId\":")?;
            appendJsonStr(*out, sp.span_id.asSlice())?;
            if (sp.parent_span_id.length() > 0) {
                appendStr(*out, ",\"parentSpanId\":")?;
                appendJsonStr(*out, sp.parent_span_id.asSlice())?;
            }
            appendStr(*out, ",\"name\":")?;
            appendJsonStr(*out, sp.name.asSlice())?;
            appendStr(*out, ",\"kind\":")?;
            appendU64Dec(*out, sp.operation.otlpSpanKind() as u64)?;
            appendStr(*out, ",\"startTimeUnixNano\":\"")?;
            appendU64Dec(*out, sp.start_time_unix_nano)?;
            appendStr(*out, "\",\"endTimeUnixNano\":\"")?;
            appendU64Dec(*out, sp.end_time_unix_nano)?;
            appendStr(*out, "\",\"attributes\":[")?;

            let attr_comma = false;
            appendAttrString(*out, ATTR_GEN_AI_OPERATION_NAME, sp.operation.asOtelName(), *attr_comma)?;
            if (sp.system.length() > 0) {
                appendAttrString(*out, ATTR_GEN_AI_SYSTEM, sp.system.asSlice(), *attr_comma)?;
            }
            if (sp.request_model.length() > 0) {
                appendAttrString(*out, ATTR_GEN_AI_REQUEST_MODEL, sp.request_model.asSlice(), *attr_comma)?;
            }
            if (sp.response_model.length() > 0) {
                appendAttrString(*out, ATTR_GEN_AI_RESPONSE_MODEL, sp.response_model.asSlice(), *attr_comma)?;
            }
            if (sp.input_tokens > 0 || sp.record_zero_usage) {
                appendAttrInt(*out, ATTR_GEN_AI_USAGE_INPUT_TOKENS, sp.input_tokens, *attr_comma)?;
            }
            if (sp.output_tokens > 0 || sp.record_zero_usage) {
                appendAttrInt(*out, ATTR_GEN_AI_USAGE_OUTPUT_TOKENS, sp.output_tokens, *attr_comma)?;
            }
            if (sp.finish_reasons.length() > 0) {
                appendAttrStringArrayCsv(*out, ATTR_GEN_AI_RESPONSE_FINISH_REASONS, sp.finish_reasons.asSlice(), *attr_comma)?;
            }
            if (sp.tool_name.length() > 0) {
                appendAttrString(*out, ATTR_GEN_AI_TOOL_NAME, sp.tool_name.asSlice(), *attr_comma)?;
            }
            if (sp.tool_call_id.length() > 0) {
                appendAttrString(*out, ATTR_GEN_AI_TOOL_CALL_ID, sp.tool_call_id.asSlice(), *attr_comma)?;
            }
            if (sp.agent_name.length() > 0) {
                appendAttrString(*out, ATTR_GEN_AI_AGENT_NAME, sp.agent_name.asSlice(), *attr_comma)?;
            }
            if (sp.agent_id.length() > 0) {
                appendAttrString(*out, ATTR_GEN_AI_AGENT_ID, sp.agent_id.asSlice(), *attr_comma)?;
            }
            if (sp.error_type.length() > 0) {
                appendAttrString(*out, ATTR_ERROR_TYPE, sp.error_type.asSlice(), *attr_comma)?;
            }

            appendStr(*out, "],\"status\":{\"code\":")?;
            appendU64Dec(*out, sp.status.otlpCode() as u64)?;
            if (sp.status_message.length() > 0) {
                appendStr(*out, ",\"message\":")?;
                appendJsonStr(*out, sp.status_message.asSlice())?;
            }
            appendStr(*out, "}}")?;
        }

        appendStr(*out, "]}]}]}")?;
        return out;
    }
}
