// OpenTelemetry LogRecordBuilder, Log Processors (Simple & Batch), Jaeger Propagator, and SpanProcessor Pipeline.

import { KeyValue } from "./common.cp";
import { TraceId, SpanId, TraceFlags, TraceState, SpanContext } from "./trace_ids.cp";
import { Context } from "./context.cp";
import { Span } from "./trace_api.cp";
import { Severity, AnyValue, LogRecord, LogTraceContext, severityName } from "./logs_api.cp";
import { CarrierMap } from "./propagation.cp";
import { InMemorySpanExporter } from "./trace_sampling.cp";

/// Fluent builder for constructing OpenTelemetry `LogRecord` instances.
pub struct LogRecordBuilder {
    pub record: LogRecord,

    pub static fn new(): LogRecordBuilder {
        return LogRecordBuilder { record: LogRecord.empty() };
    }

    pub fn withTimestamp(*_, ts_ns: u64) {
        _.record.timestamp_ns = ts_ns;
    }

    pub fn withObservedTimestamp(*_, ts_ns: u64) {
        _.record.observed_timestamp_ns = ts_ns;
    }

    pub fn withSeverity(*_, sev: Severity, text: string?) {
        _.record.severity_number = sev;
        if (t := text) {
            _.record.severity_text = t;
        } else {
            _.record.severity_text = severityName(sev);
        }
    }

    pub fn withBody(*_, body: AnyValue) {
        _.record.body = body;
    }

    pub fn withBodyString(*_, msg: string) {
        _.record.body = AnyValue.fromString(msg);
    }

    pub fn withTraceContext(*_, sc: SpanContext) {
        if (sc.isValid()) {
            _.record.trace_context = LogTraceContext {
                trace_id: sc.trace_id,
                span_id: sc.span_id,
                trace_flags: sc.trace_flags,
            };
        }
    }

    pub fn withAttribute(*_, allocator: std.mem.Allocator, key: string, val: AnyValue): !void {
        try _.record.addAttribute(allocator, key, val);
    }

    pub fn build(*_): LogRecord {
        let out = _.record;
        _.record = LogRecord.empty();
        return out;
    }
}

/// Statistics tracked by log processors.
pub struct LogProcessorStats {
    pub received_count: u64,
    pub exported_count: u64,
    pub dropped_count: u64,
    pub filtered_count: u64,
    pub flush_count: u64,

    pub static fn zero(): LogProcessorStats {
        return LogProcessorStats {
            received_count: 0,
            exported_count: 0,
            dropped_count: 0,
            filtered_count: 0,
            flush_count: 0,
        };
    }
}

/// Batching & severity-filtering Log Record Processor.
pub struct BatchLogProcessor {
    pub max_queue_size: usize,
    pub max_export_batch_size: usize,
    pub min_severity: Severity,
    pub shutdown_called: bool,
    pub queue: std.ArrayListUnmanaged(LogRecord),
    pub exported_bodies: std.ArrayListUnmanaged(string),
    pub stats: LogProcessorStats,

    pub static fn init(max_queue_size: usize, max_export_batch_size: usize, min_severity: Severity): BatchLogProcessor {
        return BatchLogProcessor {
            max_queue_size: if (max_queue_size == 0) { 2048 } else { max_queue_size },
            max_export_batch_size: if (max_export_batch_size == 0) { 512 } else { max_export_batch_size },
            min_severity: min_severity,
            shutdown_called: false,
            queue: std.ArrayListUnmanaged(LogRecord).empty,
            exported_bodies: std.ArrayListUnmanaged(string).empty,
            stats: LogProcessorStats.zero(),
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.queue.items.len) : (i += 1) {
            _.queue.items[i].deinit(allocator);
        }
        _.queue.deinit(allocator);
        _.exported_bodies.deinit(allocator);
    }

    pub fn onEmit(*_, allocator: std.mem.Allocator, record: LogRecord): !bool {
        _.stats.received_count += 1;
        if (_.shutdown_called) {
            _.stats.dropped_count += 1;
            return false;
        }
        if (sev := record.severity_number) {
            if (!sev.isAtLeast(_.min_severity)) {
                _.stats.filtered_count += 1;
                return false;
            }
        }
        if (_.queue.items.len >= _.max_queue_size) {
            _.stats.dropped_count += 1;
            return false;
        }
        try _.queue.append(allocator, record);
        if (_.queue.items.len >= _.max_export_batch_size) {
            * = try _.forceFlush(allocator);
        }
        return true;
    }

    pub fn forceFlush(*_, allocator: std.mem.Allocator): !usize {
        let exported: usize = 0;
        let i: usize = 0;
        while (i < _.queue.items.len) : (i += 1) {
            let rec = &_.queue.items[i];
            if (rec.body.kind == .String) {
                try _.exported_bodies.append(allocator, rec.body.str_val);
            }
            rec.deinit(allocator);
            exported += 1;
        }
        _.queue.clearRetainingCapacity();
        _.stats.exported_count += @as(u64, @intCast(exported));
        _.stats.flush_count += 1;
        return exported;
    }

    pub fn shutdown(*_, allocator: std.mem.Allocator): !usize {
        let flushed: usize = try _.forceFlush(allocator);
        _.shutdown_called = true;
        return flushed;
    }
}

// Jaeger `uber-trace-id` propagation support (`{trace-id}:{span-id}:{parent-span-id}:{flags}`)
pub const HEADER_UBER_TRACE_ID: string = "uber-trace-id";

/// Jaeger `uber-trace-id` header propagator.
pub struct JaegerPropagator {
    pub static fn new(): JaegerPropagator {
        return JaegerPropagator {};
    }

    pub fn injectContext(allocator: std.mem.Allocator, ctx: Context, carrier: *CarrierMap): !void {
        let sc = ctx.activeSpanContext();
        if (!sc.isValid()) { return; }
        let tid = sc.trace_id.toHex();
        let sid = sc.span_id.toHex();
        let flag_ch: u8 = if (sc.isSampled()) { '1' } else { '0' };
        let val = try std.fmt.allocPrint(allocator, "{s}:{s}:0:{c}", .{ tid[0..32], sid[0..16], flag_ch });
        try carrier.setOwned(allocator, HEADER_UBER_TRACE_ID, val);
    }

    pub fn extractWithContext(allocator: std.mem.Allocator, base: Context, carrier: CarrierMap): !Context {
        if (hdr := carrier.get(HEADER_UBER_TRACE_ID)) {
            let it = std.mem.splitScalar(u8, std.mem.trim(u8, hdr, " \t"), ':');
            let p1 = it.next() orelse return try base.cloneContext(allocator);
            let p2 = it.next() orelse return try base.cloneContext(allocator);
            * = it.next() orelse return try base.cloneContext(allocator);
            let p4 = it.next() orelse return try base.cloneContext(allocator);
            if (tid := TraceId.fromHex(p1)) {
                if (sid := SpanId.fromHex(p2)) {
                    let sampled: bool = (p4.len > 0 && ((p4[p4.len - 1] - '0') & 1) != 0);
                    let flags = if (sampled) { TraceFlags.sampled() } else { TraceFlags.default() };
                    let sc = SpanContext.new(tid, sid, flags, true, TraceState.empty());
                    return try base.withSpanContext(allocator, sc);
                }
            }
        }
        return try base.cloneContext(allocator);
    }
}

/// Simple synchronous SpanProcessor forwarding ended spans directly to an `InMemorySpanExporter`.
pub struct SimpleSpanProcessor {
    pub exporter: InMemorySpanExporter,
    pub started_count: u64,
    pub ended_count: u64,
    pub shutdown_called: bool,

    pub static fn init(max_capacity: usize): SimpleSpanProcessor {
        return SimpleSpanProcessor {
            exporter: InMemorySpanExporter.init(max_capacity),
            started_count: 0,
            ended_count: 0,
            shutdown_called: false,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.exporter.deinit(allocator);
    }

    pub fn onStart(*_, span: *Span, parent_ctx: Context) {
        * = span;
        * = parent_ctx;
        if (_.shutdown_called) { return; }
        _.started_count += 1;
    }

    pub fn onEnd(*_, allocator: std.mem.Allocator, span: Span): !bool {
        if (_.shutdown_called) { return false; }
        _.ended_count += 1;
        if (!span.span_context.isSampled()) {
            return false;
        }
        return try _.exporter.exportSpan(allocator, span);
    }

    pub fn shutdown(*_) {
        _.shutdown_called = true;
    }
}
