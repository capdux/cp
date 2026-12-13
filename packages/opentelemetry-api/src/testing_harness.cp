// OpenTelemetry Testing & Verification Utilities (port of src/testing/trace.rs + compliance helpers).
// Provides deterministic test harnesses for Traces, Metrics, Logs, Baggage, and W3C Propagation.

import { KeyValue, Value, InstrumentationScope } from "./common.cp";
import { Baggage } from "./baggage.cp";
import { TraceId, SpanId, TraceFlags, TraceState, SpanContext } from "./trace_ids.cp";
import { Context } from "./context.cp";
import { Span, SpanKind, SpanBuilder, Status, Tracer } from "./trace_api.cp";
import { Severity, LogRecord, Logger } from "./logs_api.cp";
import { LogRecordBuilder } from "./logs_processor.cp";
import { CarrierMap, TextMapCompositePropagator } from "./propagation.cp";
import { ExportedSpanSummary, InMemorySpanExporter } from "./trace_sampling.cp";
import { MetricSnapshot } from "./metrics_instruments.cp";

/// Deterministic test span record used by `TestTracerHarness`.
pub struct TestSpanRecord {
    pub name: string,
    pub kind: SpanKind,
    pub span_context: SpanContext,
    pub parent_span_id: SpanId,
    pub start_time_ns: u64,
    pub end_time_ns: u64,
    pub status: Status,
    pub attribute_count: usize,
    pub event_count: usize,
    pub link_count: usize,

    pub fn durationNs(): u64 {
        if (_.end_time_ns <= _.start_time_ns) { return 0; }
        return _.end_time_ns - _.start_time_ns;
    }

    pub fn isRoot(): bool {
        return !_.parent_span_id.isValid();
    }
}

/// Deterministic in-memory Tracer test harness for asserting span hierarchies and timing.
pub struct TestTracerHarness {
    pub tracer: Tracer,
    pub clock_ns: u64,
    pub recorded: std.ArrayListUnmanaged(TestSpanRecord),

    pub static fn init(name: string, start_clock_ns: u64): TestTracerHarness {
        return TestTracerHarness {
            tracer: Tracer.new(InstrumentationScope.new(name)),
            clock_ns: start_clock_ns,
            recorded: std.ArrayListUnmanaged(TestSpanRecord).empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.tracer.deinit(allocator);
        _.recorded.deinit(allocator);
    }

    pub fn advanceClock(*_, delta_ns: u64): u64 {
        _.clock_ns += delta_ns;
        return _.clock_ns;
    }

    pub fn startSpan(*_, allocator: std.mem.Allocator, name: string, kind: SpanKind, parent_ctx: Context): !Span {
        let b = SpanBuilder.fromName(name);
        b.withKind(kind);
        b.withStartTime(_.clock_ns);
        return try _.tracer.startWithContext(allocator, b, parent_ctx);
    }

    pub fn finishAndRecord(*_, allocator: std.mem.Allocator, span: *Span): !void {
        span.endWithTimestamp(_.clock_ns);
        try _.recorded.append(allocator, TestSpanRecord {
            name: span.name,
            kind: span.kind,
            span_context: span.span_context,
            parent_span_id: span.parent_span_id,
            start_time_ns: span.start_time_ns,
            end_time_ns: span.end_time_ns,
            status: span.status,
            attribute_count: span.attributes.len(),
            event_count: span.events.items.len,
            link_count: span.links.items.len,
        });
    }

    pub fn findByName(name: string): TestSpanRecord? {
        let i: usize = 0;
        while (i < _.recorded.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.recorded.items[i].name, name)) {
                return _.recorded.items[i];
            }
        }
        return null;
    }

    pub fn countByKind(kind: SpanKind): usize {
        let cnt: usize = 0;
        let i: usize = 0;
        while (i < _.recorded.items.len) : (i += 1) {
            if (_.recorded.items[i].kind.eq(kind)) { cnt += 1; }
        }
        return cnt;
    }

    pub fn errorSpanCount(): usize {
        let cnt: usize = 0;
        let i: usize = 0;
        while (i < _.recorded.items.len) : (i += 1) {
            if (_.recorded.items[i].status.isError()) { cnt += 1; }
        }
        return cnt;
    }

    pub fn len(): usize {
        return _.recorded.items.len;
    }

    pub fn clear(*_) {
        _.recorded.clearRetainingCapacity();
    }
}

/// Validation report for a distributed trace's parent-child graph invariants.
pub struct TraceGraphReport {
    pub total_spans: usize,
    pub root_spans: usize,
    pub orphan_spans: usize,
    pub invalid_timestamps: usize,
    pub distinct_trace_ids: usize,

    pub fn isHealthy(): bool {
        return _.total_spans > 0 && _.root_spans >= 1 && _.orphan_spans == 0 && _.invalid_timestamps == 0;
    }
}

/// Validate parent-child references and timestamp monotonicity across exported spans.
pub fn validateTraceGraph(spans: []const ExportedSpanSummary): TraceGraphReport {
    let rep = TraceGraphReport {
        total_spans: spans.len,
        root_spans: 0,
        orphan_spans: 0,
        invalid_timestamps: 0,
        distinct_trace_ids: 0,
    };
    let i: usize = 0;
    while (i < spans.len) : (i += 1) {
        let sp = spans[i];
        if (sp.end_time_ns < sp.start_time_ns) {
            rep.invalid_timestamps += 1;
        }
        if (!sp.parent_span_id.isValid()) {
            rep.root_spans += 1;
        } else {
            let found_parent: bool = false;
            let j: usize = 0;
            while (j < spans.len) : (j += 1) {
                if (spans[j].span_id.eq(sp.parent_span_id) && spans[j].trace_id.eq(sp.trace_id)) {
                    found_parent = true;
                    break;
                }
            }
            if (!found_parent) {
                rep.orphan_spans += 1;
            }
        }
        // Check if trace_id appeared earlier
        let seen: bool = false;
        let k: usize = 0;
        while (k < i) : (k += 1) {
            if (spans[k].trace_id.eq(sp.trace_id)) {
                seen = true;
                break;
            }
        }
        if (!seen) {
            rep.distinct_trace_ids += 1;
        }
    }
    return rep;
}

/// Result of a W3C propagation roundtrip verification.
pub struct PropagationCheckResult {
    pub trace_id_matched: bool,
    pub span_id_matched: bool,
    pub flags_matched: bool,
    pub baggage_count_matched: bool,
    pub all_passed: bool,
}

/// Verify that injecting `ctx` and extracting it back preserves TraceContext and Baggage.
pub fn verifyW3cPropagationRoundtrip(
    allocator: std.mem.Allocator,
    ctx: Context,
): !PropagationCheckResult {
    let carrier = CarrierMap.empty();
    defer carrier.deinit(allocator);
    let prop = TextMapCompositePropagator.w3cDefault();
    try prop.injectContext(allocator, ctx, &carrier);

    let base = Context.empty();
    defer base.deinit(allocator);
    let out = try prop.extractWithContext(allocator, base, carrier);
    defer out.deinit(allocator);

    let sc_in = ctx.activeSpanContext();
    let sc_out = out.activeSpanContext();
    let tid_ok: bool = sc_in.trace_id.eq(sc_out.trace_id);
    let sid_ok: bool = sc_in.span_id.eq(sc_out.span_id);
    let fl_ok: bool = sc_in.trace_flags.eq(sc_out.trace_flags);
    let bag_ok: bool = ctx.baggage.len() == out.baggage.len();
    return PropagationCheckResult {
        trace_id_matched: tid_ok,
        span_id_matched: sid_ok,
        flags_matched: fl_ok,
        baggage_count_matched: bag_ok,
        all_passed: tid_ok && sid_ok && fl_ok && bag_ok,
    };
}

/// In-memory logger test harness for verifying structured log records and severity filtering.
pub struct TestLoggerHarness {
    pub logger: Logger,

    pub static fn init(name: string, min_severity: Severity): TestLoggerHarness {
        let l = Logger.new(InstrumentationScope.new(name));
        l.min_severity = min_severity;
        return TestLoggerHarness { logger: l };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.logger.deinit(allocator);
    }

    pub fn logMessage(
        *_,
        allocator: std.mem.Allocator,
        sev: Severity,
        ts_ns: u64,
        msg: string,
        sc: SpanContext?,
    ): !bool {
        let b = LogRecordBuilder.new();
        b.withTimestamp(ts_ns);
        b.withObservedTimestamp(ts_ns);
        b.withSeverity(sev, null);
        b.withBodyString(msg);
        if (ctx_sc := sc) {
            b.withTraceContext(ctx_sc);
        }
        return try _.logger.emit(allocator, b.build());
    }

    pub fn countAtLeast(sev: Severity): usize {
        let cnt: usize = 0;
        let i: usize = 0;
        while (i < _.logger.emitted_records.items.len) : (i += 1) {
            if (s := _.logger.emitted_records.items[i].severity_number) {
                if (s.isAtLeast(sev)) { cnt += 1; }
            }
        }
        return cnt;
    }

    pub fn totalEmitted(): usize {
        return _.logger.recordCount();
    }
}

/// Verify that a `Baggage` instance roundtrips cleanly through `formatHeader` -> `parseHeader`.
pub fn verifyBaggageRoundtrip(allocator: std.mem.Allocator, bag: Baggage): !bool {
    let hdr = try bag.formatHeader(allocator);
    defer allocator.free(hdr);
    let parsed = try Baggage.parseHeader(allocator, hdr);
    defer parsed.deinit(allocator);
    if (parsed.len() != bag.len()) { return false; }
    let i: usize = 0;
    while (i < bag.members.items.len) : (i += 1) {
        let m = bag.members.items[i];
        if (got := parsed.get(m.key)) {
            if (!std.mem.eql(u8, got, m.value)) { return false; }
        } else {
            return false;
        }
    }
    return true;
}

/// Compare two `MetricSnapshot` lists by count and name alignment.
pub fn metricSnapshotsAligned(a: []const MetricSnapshot, b: []const MetricSnapshot): bool {
    if (a.len != b.len) { return false; }
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (!std.mem.eql(u8, a[i].name, b[i].name)) { return false; }
    }
    return true;
}
