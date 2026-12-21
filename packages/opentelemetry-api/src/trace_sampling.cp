// Trace Samplers, B3/Jaeger Propagators, and Span Recording/Exporting Pipeline.
// Extends OpenTelemetry Trace API with deterministic sampling and multi-format propagation.

import { KeyValue } from "./common.cp";
import { TraceId, SpanId, TraceFlags, TraceState, SpanContext } from "./trace_ids.cp";
import { Context } from "./context.cp";
import { Span, SpanKind } from "./trace_api.cp";
import { CarrierMap } from "./propagation.cp";

/// Sampling decision per OpenTelemetry Trace SDK / API spec.
pub enum SamplingDecision {
    /// Span is neither recorded nor sampled.
    Drop,
    /// Span is recorded locally, but `sampled` flag is NOT set.
    RecordOnly,
    /// Span is recorded and `sampled` flag IS set.
    RecordAndSample,

    pub fn isRecording(): bool {
        match (_) {
            .Drop => return false,
            else => return true,
        }
    }

    pub fn isSampled(): bool {
        match (_) {
            .RecordAndSample => return true,
            else => return false,
        }
    }

    pub fn name(): string {
        match (_) {
            .Drop => return "Drop",
            .RecordOnly => return "RecordOnly",
            .RecordAndSample => return "RecordAndSample",
        }
    }

    pub fn eq(other: SamplingDecision): bool {
        return @intFromEnum(_) == @intFromEnum(other);
    }
}

/// Output of a sampler decision.
pub struct SamplingResult {
    pub decision: SamplingDecision,
    pub trace_state: TraceState,
}

/// Built-in deterministic sampler strategies.
pub enum SamplerKind {
    AlwaysOn,
    AlwaysOff,
    TraceIdRatioBased,
    ParentBasedAlwaysOn,
    ParentBasedAlwaysOff,
    ParentBasedRatio,
}

/// Configurable OpenTelemetry Trace Sampler.
pub struct Sampler {
    pub kind: SamplerKind,
    pub ratio: f64,

    pub static fn alwaysOn(): Sampler {
        return Sampler { kind: SamplerKind.AlwaysOn, ratio: 1.0 };
    }

    pub static fn alwaysOff(): Sampler {
        return Sampler { kind: SamplerKind.AlwaysOff, ratio: 0.0 };
    }

    pub static fn traceIdRatioBased(ratio: f64): Sampler {
        let r: f64 = if (ratio < 0.0) { 0.0 } else if (ratio > 1.0) { 1.0 } else { ratio };
        return Sampler { kind: SamplerKind.TraceIdRatioBased, ratio: r };
    }

    pub static fn parentBased(root_ratio: f64): Sampler {
        let r: f64 = if (root_ratio < 0.0) { 0.0 } else if (root_ratio > 1.0) { 1.0 } else { root_ratio };
        return Sampler { kind: SamplerKind.ParentBasedRatio, ratio: r };
    }

    fn ratioSample(trace_id: TraceId): SamplingDecision {
        if (_.ratio <= 0.0) { return SamplingDecision.Drop; }
        if (_.ratio >= 1.0) { return SamplingDecision.RecordAndSample; }
        // Use lower 64 bits of trace_id as deterministic hash
        let lo: u64 = 0;
        let i: usize = 8;
        while (i < 16) : (i += 1) {
            lo = (lo << 8) | @as(u64, trace_id.bytes[i]);
        }
        let max_u64_f: f64 = @as(f64, @floatFromInt(@as(u64, 0xFFFFFFFFFFFFFFFF)));
        let threshold: u64 = @as(u64, @intFromFloat(_.ratio * max_u64_f));
        if (lo <= threshold) {
            return SamplingDecision.RecordAndSample;
        }
        return SamplingDecision.Drop;
    }

    /// Evaluate whether a span with `trace_id` under `parent_ctx` should be sampled.
    pub fn shouldSample(parent_ctx: Context, trace_id: TraceId, span_kind: SpanKind): SamplingResult {
        * = span_kind;
        let parent_sc = parent_ctx.activeSpanContext();
        match (_.kind) {
            .AlwaysOn => return SamplingResult { decision: SamplingDecision.RecordAndSample, trace_state: parent_sc.trace_state },
            .AlwaysOff => return SamplingResult { decision: SamplingDecision.Drop, trace_state: parent_sc.trace_state },
            .TraceIdRatioBased => return SamplingResult { decision: _.ratioSample(trace_id), trace_state: parent_sc.trace_state },
            .ParentBasedAlwaysOn => {
                if (parent_sc.isValid()) {
                    let decision: SamplingDecision = if (parent_sc.isSampled()) { SamplingDecision.RecordAndSample } else { SamplingDecision.Drop };
                    return SamplingResult { decision: decision, trace_state: parent_sc.trace_state };
                }
                return SamplingResult { decision: SamplingDecision.RecordAndSample, trace_state: TraceState.empty() };
            },
            .ParentBasedAlwaysOff => {
                if (parent_sc.isValid()) {
                    let decision: SamplingDecision = if (parent_sc.isSampled()) { SamplingDecision.RecordAndSample } else { SamplingDecision.Drop };
                    return SamplingResult { decision: decision, trace_state: parent_sc.trace_state };
                }
                return SamplingResult { decision: SamplingDecision.Drop, trace_state: TraceState.empty() };
            },
            .ParentBasedRatio => {
                if (parent_sc.isValid()) {
                    let decision: SamplingDecision = if (parent_sc.isSampled()) { SamplingDecision.RecordAndSample } else { SamplingDecision.Drop };
                    return SamplingResult { decision: decision, trace_state: parent_sc.trace_state };
                }
                return SamplingResult { decision: _.ratioSample(trace_id), trace_state: TraceState.empty() };
            },
        }
    }
}

// Zipkin B3 propagation constants
pub const HEADER_B3_SINGLE: string = "b3";
pub const HEADER_B3_TRACE_ID: string = "x-b3-traceid";
pub const HEADER_B3_SPAN_ID: string = "x-b3-spanid";
pub const HEADER_B3_SAMPLED: string = "x-b3-sampled";

/// Zipkin B3 Propagator supporting both single-header (`b3`) and multi-header (`x-b3-*`) formats.
pub struct B3Propagator {
    pub single_header: bool,

    pub static fn singleHeader(): B3Propagator {
        return B3Propagator { single_header: true };
    }

    pub static fn multiHeader(): B3Propagator {
        return B3Propagator { single_header: false };
    }

    pub fn injectContext(allocator: std.mem.Allocator, ctx: Context, carrier: *CarrierMap): !void {
        let sc = ctx.activeSpanContext();
        if (!sc.isValid()) { return; }
        let tid_hex = sc.trace_id.toHex();
        let sid_hex = sc.span_id.toHex();
        let sampled_ch: u8 = if (sc.isSampled()) { '1' } else { '0' };

        if (_.single_header) {
            let val = try std.fmt.allocPrint(allocator, "{s}-{s}-{c}", .{ tid_hex[0..32], sid_hex[0..16], sampled_ch });
            try carrier.setOwned(allocator, HEADER_B3_SINGLE, val);
        } else {
            let t_buf = try unsafe { allocator.alloc(u8, 32) };
            let i: usize = 0;
            while (i < 32) : (i += 1) { t_buf[i] = tid_hex[i]; }
            try carrier.setOwned(allocator, HEADER_B3_TRACE_ID, t_buf);

            let s_buf = try unsafe { allocator.alloc(u8, 16) };
            let j: usize = 0;
            while (j < 16) : (j += 1) { s_buf[j] = sid_hex[j]; }
            try carrier.setOwned(allocator, HEADER_B3_SPAN_ID, s_buf);

            let f_buf = try unsafe { allocator.alloc(u8, 1) };
            f_buf[0] = sampled_ch;
            try carrier.setOwned(allocator, HEADER_B3_SAMPLED, f_buf);
        }
    }

    pub fn extractWithContext(allocator: std.mem.Allocator, base: Context, carrier: CarrierMap): !Context {
        if (single := carrier.get(HEADER_B3_SINGLE)) {
            let s = std.mem.trim(u8, single, " \t");
            if (s.len >= 49 && s[32] == '-') {
                if (tid := TraceId.fromHex(s[0..32])) {
                    if (sid := SpanId.fromHex(s[33..49])) {
                        let sampled: bool = (s.len >= 51 && s[49] == '-' && (s[50] == '1' || s[50] == 'd'));
                        let flags = if (sampled) { TraceFlags.sampled() } else { TraceFlags.default() };
                        let sc = SpanContext.new(tid, sid, flags, true, TraceState.empty());
                        return try base.withSpanContext(allocator, sc);
                    }
                }
            }
        }
        if (t_hdr := carrier.get(HEADER_B3_TRACE_ID)) {
            if (s_hdr := carrier.get(HEADER_B3_SPAN_ID)) {
                if (tid := TraceId.fromHex(std.mem.trim(u8, t_hdr, " \t"))) {
                    if (sid := SpanId.fromHex(std.mem.trim(u8, s_hdr, " \t"))) {
                        let sampled: bool = false;
                        if (fl_hdr := carrier.get(HEADER_B3_SAMPLED)) {
                            let f = std.mem.trim(u8, fl_hdr, " \t");
                            if (f.len > 0 && (f[0] == '1' || std.ascii.eqlIgnoreCase(f, "true"))) {
                                sampled = true;
                            }
                        }
                        let flags = if (sampled) { TraceFlags.sampled() } else { TraceFlags.default() };
                        let sc = SpanContext.new(tid, sid, flags, true, TraceState.empty());
                        return try base.withSpanContext(allocator, sc);
                    }
                }
            }
        }
        return try base.cloneContext(allocator);
    }
}

/// Configuration for batching span exports.
pub struct BatchSpanProcessorConfig {
    pub max_queue_size: usize,
    pub max_export_batch_size: usize,
    pub scheduled_delay_ms: u64,
    pub export_timeout_ms: u64,

    pub static fn default(): BatchSpanProcessorConfig {
        return BatchSpanProcessorConfig {
            max_queue_size: 2048,
            max_export_batch_size: 512,
            scheduled_delay_ms: 5000,
            export_timeout_ms: 30000,
        };
    }
}

/// Immutable exported span summary for in-memory testing and OTLP encoding.
pub struct ExportedSpanSummary {
    pub name: string,
    pub kind: SpanKind,
    pub trace_id: TraceId,
    pub span_id: SpanId,
    pub parent_span_id: SpanId,
    pub start_time_ns: u64,
    pub end_time_ns: u64,
    pub attribute_count: usize,
    pub event_count: usize,
    pub link_count: usize,
    pub is_error: bool,
}

/// In-memory span collector/exporter for unit tests and local diagnostics.
pub struct InMemorySpanExporter {
    pub spans: std.ArrayListUnmanaged(ExportedSpanSummary),
    pub max_capacity: usize,
    pub dropped_spans: usize,

    pub static fn init(max_capacity: usize): InMemorySpanExporter {
        return InMemorySpanExporter {
            spans: std.ArrayListUnmanaged(ExportedSpanSummary).empty,
            max_capacity: if (max_capacity == 0) { 2048 } else { max_capacity },
            dropped_spans: 0,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.spans.deinit(allocator);
    }

    pub fn exportSpan(*_, allocator: std.mem.Allocator, span: Span): !bool {
        if (_.spans.items.len >= _.max_capacity) {
            _.dropped_spans += 1;
            return false;
        }
        try _.spans.append(allocator, ExportedSpanSummary {
            name: span.name,
            kind: span.kind,
            trace_id: span.span_context.trace_id,
            span_id: span.span_context.span_id,
            parent_span_id: span.parent_span_id,
            start_time_ns: span.start_time_ns,
            end_time_ns: span.end_time_ns,
            attribute_count: span.attributes.len(),
            event_count: span.events.items.len,
            link_count: span.links.items.len,
            is_error: span.status.isError(),
        });
        return true;
    }

    pub fn count(): usize {
        return _.spans.items.len;
    }

    pub fn reset(*_) {
        _.spans.clearRetainingCapacity();
        _.dropped_spans = 0;
    }
}
