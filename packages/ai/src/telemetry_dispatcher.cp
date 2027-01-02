// Telemetry Dispatcher, TracingChannel, GenAI Semantic Conventions & Metrics Collector
// (1:1 port of ai@7.1.1 src/telemetry/create-telemetry-dispatcher.ts, telemetry-registry.ts,
// tracing-channel.ts, filter-included-context.ts, redact-telemetry-credentials.ts).

import { strEq } from "cap:ascii";
import { JSONValue, LanguageModelUsage, FinishReason, finishReasonName } from "./types.cp";
import { Span, SpanAttribute } from "./telemetry.cp";
import { isSensitiveKey, REDACTED_PLACEHOLDER } from "./logger.cp";
import { currentTimeMs, appendEscapedJsonString } from "./util.cp";
const std = @import("std");

import { ManagedVec, OwnedBytes } from "cap:col";

// ============================================================================
// OpenTelemetry GenAI Semantic Convention Attribute Keys (gen_ai.*)
// ============================================================================

pub const GEN_AI_SYSTEM: string = "gen_ai.system";
pub const GEN_AI_REQUEST_MODEL: string = "gen_ai.request.model";
pub const GEN_AI_REQUEST_MAX_TOKENS: string = "gen_ai.request.max_tokens";
pub const GEN_AI_REQUEST_TEMPERATURE: string = "gen_ai.request.temperature";
pub const GEN_AI_REQUEST_TOP_P: string = "gen_ai.request.top_p";
pub const GEN_AI_RESPONSE_ID: string = "gen_ai.response.id";
pub const GEN_AI_RESPONSE_MODEL: string = "gen_ai.response.model";
pub const GEN_AI_RESPONSE_FINISH_REASONS: string = "gen_ai.response.finish_reasons";
pub const GEN_AI_USAGE_INPUT_TOKENS: string = "gen_ai.usage.input_tokens";
pub const GEN_AI_USAGE_OUTPUT_TOKENS: string = "gen_ai.usage.output_tokens";
pub const GEN_AI_OPERATION_NAME: string = "gen_ai.operation.name";

pub fn attachGenAISemanticAttributes(
    allocator: std.mem.Allocator,
    span: *Span,
    provider: string,
    model_id: string,
    operation: string,
    usage: LanguageModelUsage,
    finish_reason: FinishReason
)! {
    try span.setStringAttribute(allocator, GEN_AI_SYSTEM, provider);
    try span.setStringAttribute(allocator, GEN_AI_REQUEST_MODEL, model_id);
    try span.setStringAttribute(allocator, GEN_AI_OPERATION_NAME, operation);
    try span.setIntAttribute(allocator, GEN_AI_USAGE_INPUT_TOKENS, @intCast(usage.input_tokens));
    try span.setIntAttribute(allocator, GEN_AI_USAGE_OUTPUT_TOKENS, @intCast(usage.output_tokens));
    try span.setStringAttribute(allocator, GEN_AI_RESPONSE_FINISH_REASONS, finishReasonName(finish_reason));
}

// ============================================================================
// Telemetry Event Filter & Credential Redactor
// ============================================================================

pub fn redactSpanAttributes(allocator: std.mem.Allocator, attrs: []const SpanAttribute): ![]SpanAttribute {
    let out = try unsafe { allocator.alloc(SpanAttribute, attrs.len) };
    let i: usize = 0;
    while (i < attrs.len) {
        let a = attrs[i];
        if (isSensitiveKey(a.key)) {
            out[i] = SpanAttribute{ key: a.key, value: JSONValue.fromString(REDACTED_PLACEHOLDER) };
        } else {
            out[i] = a;
        }
        i += 1;
    }
    return out;
}

// ============================================================================
// TracingChannel (Pub/Sub Diagnostics Channel for AI SDK Operations)
// ============================================================================

pub struct TracingChannelMessage {
    channel: string,
    event_name: string,
    timestamp_ms: i64 = 0,
    payload: JSONValue = JSONValue.nil(),
}

pub type TracingSubscriberFn = fn (TracingChannelMessage) void;

pub struct TracingChannel {
    name: string,
    subscribers: ManagedVec<TracingSubscriberFn> = ManagedVec<TracingSubscriberFn>.init(std.heap.page_allocator),
    published_count: u64 = 0,

    pub static fn init(name: string): TracingChannel {
        return TracingChannel{ name: name };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.subscribers.deinit();
    }

    pub fn subscribe(*_, allocator: std.mem.Allocator, cb: TracingSubscriberFn)! {
        if (_.subscribers.buf.len == 0) _.subscribers.alloc = allocator;
        try _.subscribers.push(cb);
    }

    pub fn hasSubscribers(): bool {
        return _.subscribers.items.len > 0;
    }

    pub fn publish(*_, event_name: string, payload: JSONValue) {
        _.published_count += 1;
        if (_.subscribers.items.len == 0) return;
        let msg = TracingChannelMessage{
            channel: _.name,
            event_name: event_name,
            timestamp_ms: currentTimeMs(),
            payload: payload,
        };
        for (sub of _.subscribers.items) {
            sub(msg);
        }
    }
}

// ============================================================================
// Metrics Collector (Counters, Gauges, Histograms & Prometheus Text Export)
// ============================================================================

pub struct MetricCounter {
    name: string,
    value: u64 = 0,
}

pub struct MetricGauge {
    name: string,
    value: f64 = 0.0,
}

pub struct MetricHistogram {
    name: string,
    count: u64 = 0,
    sum: f64 = 0.0,
    min_val: f64 = 1e18,
    max_val: f64 = -1e18,

    pub fn observe(*_, val: f64) {
        _.count += 1;
        _.sum += val;
        if (val < _.min_val) _.min_val = val;
        if (val > _.max_val) _.max_val = val;
    }

    pub fn mean(): f64 {
        if (_.count == 0) return 0.0;
        return _.sum / @as(f64, @floatFromInt(_.count));
    }
}

pub struct MetricsRegistry {
    counters: ManagedVec<MetricCounter> = ManagedVec<MetricCounter>.init(std.heap.page_allocator),
    gauges: ManagedVec<MetricGauge> = ManagedVec<MetricGauge>.init(std.heap.page_allocator),
    histograms: ManagedVec<MetricHistogram> = ManagedVec<MetricHistogram>.init(std.heap.page_allocator),

    pub static fn init(): MetricsRegistry {
        return MetricsRegistry{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.counters.deinit();
        _.gauges.deinit();
        _.histograms.deinit();
    }

    pub fn incCounter(*_, allocator: std.mem.Allocator, name: string, delta: u64)! {
        let i: usize = 0;
        while (i < _.counters.items.len) {
            if (strEq(_.counters.items[i].name, name)) {
                _.counters.items[i].value += delta;
                return;
            }
            i += 1;
        }
        if (_.counters.buf.len == 0) _.counters.alloc = allocator;
        try _.counters.push(MetricCounter{ name: name, value: delta });
    }

    pub fn getCounter(name: string): u64 {
        for (c of _.counters.items) {
            if (strEq(c.name, name)) return c.value;
        }
        return 0;
    }

    pub fn setGauge(*_, allocator: std.mem.Allocator, name: string, val: f64)! {
        let i: usize = 0;
        while (i < _.gauges.items.len) {
            if (strEq(_.gauges.items[i].name, name)) {
                _.gauges.items[i].value = val;
                return;
            }
            i += 1;
        }
        if (_.gauges.buf.len == 0) _.gauges.alloc = allocator;
        try _.gauges.push(MetricGauge{ name: name, value: val });
    }

    pub fn observeHistogram(*_, allocator: std.mem.Allocator, name: string, val: f64)! {
        let i: usize = 0;
        while (i < _.histograms.items.len) {
            if (strEq(_.histograms.items[i].name, name)) {
                _.histograms.items[i].observe(val);
                return;
            }
            i += 1;
        }
        let h = MetricHistogram{ name: name };
        h.observe(val);
        if (_.histograms.buf.len == 0) _.histograms.alloc = allocator;
        try _.histograms.push(h);
    }

    pub fn exportPrometheusText(allocator: std.mem.Allocator): !string {
        let buf = OwnedBytes.init(allocator);
        for (c of _.counters.items) {
            let line = try std.fmt.allocPrint(allocator, "# TYPE {s} counter\n{s} {d}\n", .{ c.name, c.name, c.value });
            defer { unsafe { allocator.free(line); } }
            try buf.appendSlice(line);
        }
        for (g of _.gauges.items) {
            let line = try std.fmt.allocPrint(allocator, "# TYPE {s} gauge\n{s} {d}\n", .{ g.name, g.name, g.value });
            defer { unsafe { allocator.free(line); } }
            try buf.appendSlice(line);
        }
        for (h of _.histograms.items) {
            let line = try std.fmt.allocPrint(
                allocator,
                "# TYPE {s} summary\n{s}_count {d}\n{s}_sum {d}\n",
                .{ h.name, h.name, h.count, h.name, h.sum }
            );
            defer { unsafe { allocator.free(line); } }
            try buf.appendSlice(line);
        }
        return try buf.toOwnedSlice();
    }
}
