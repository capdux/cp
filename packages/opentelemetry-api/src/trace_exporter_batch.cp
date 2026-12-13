// OpenTelemetry BatchSpanProcessor, Random/Deterministic ID Generators, and Span Tree Analysis.

import { TraceId, SpanId } from "./trace_ids.cp";
import { Context } from "./context.cp";
import { Span } from "./trace_api.cp";
import { BatchSpanProcessorConfig, ExportedSpanSummary, InMemorySpanExporter } from "./trace_sampling.cp";

/// Cryptographic or deterministic ID generator for `TraceId` (128-bit) and `SpanId` (64-bit).
pub struct IdGenerator {
    pub deterministic: bool,
    pub seed_hi: u64,
    pub seed_lo: u64,

    pub static fn random(): IdGenerator {
        return IdGenerator { deterministic: false, seed_hi: 0, seed_lo: 0 };
    }

    pub static fn seeded(seed: u64): IdGenerator {
        return IdGenerator {
            deterministic: true,
            seed_hi: seed ^ 0x9E3779B97F4A7C15,
            seed_lo: if (seed == 0) { 1 } else { seed },
        };
    }

    fn nextWord(*_): u64 {
        // SplitMix64 deterministic step
        _.seed_lo = _.seed_lo +% 0x9E3779B97F4A7C15;
        let z: u64 = _.seed_lo;
        z = (z ^ (z >> 30)) *% 0xBF58476D1CE4E5B9;
        z = (z ^ (z >> 27)) *% 0x94D049BB133111EB;
        return z ^ (z >> 31);
    }

    pub fn newTraceId(*_): TraceId {
        if (!_.deterministic) {
            while (true) {
                let buf: [16]u8 = [0; 16];
                std.crypto.random.bytes(&buf);
                let tid = TraceId.fromBytes(buf);
                if (tid.isValid()) { return tid; }
            }
        }
        let hi: u64 = _.nextWord();
        let lo: u64 = _.nextWord();
        if (hi == 0 && lo == 0) { lo = 1; }
        let full: u128 = (@as(u128, hi) << 64) | @as(u128, lo);
        return TraceId.fromU128(full);
    }

    pub fn newSpanId(*_): SpanId {
        if (!_.deterministic) {
            while (true) {
                let buf: [8]u8 = [0; 8];
                std.crypto.random.bytes(&buf);
                let sid = SpanId.fromBytes(buf);
                if (sid.isValid()) { return sid; }
            }
        }
        let w: u64 = _.nextWord();
        if (w == 0) { w = 1; }
        return SpanId.fromU64(w);
    }
}

/// Statistics for `BatchSpanProcessor`.
pub struct BatchSpanStats {
    pub enqueued_spans: u64,
    pub exported_spans: u64,
    pub dropped_spans: u64,
    pub batches_flushed: u64,

    pub static fn zero(): BatchSpanStats {
        return BatchSpanStats {
            enqueued_spans: 0,
            exported_spans: 0,
            dropped_spans: 0,
            batches_flushed: 0,
        };
    }
}

/// Bounded-queue BatchSpanProcessor exporting ended sampled spans in configurable batches.
pub struct BatchSpanProcessor {
    pub config: BatchSpanProcessorConfig,
    pub queue: std.ArrayListUnmanaged(ExportedSpanSummary),
    pub exporter: InMemorySpanExporter,
    pub stats: BatchSpanStats,
    pub shutdown_called: bool,

    pub static fn init(config: BatchSpanProcessorConfig): BatchSpanProcessor {
        return BatchSpanProcessor {
            config: config,
            queue: std.ArrayListUnmanaged(ExportedSpanSummary).empty,
            exporter: InMemorySpanExporter.init(config.max_queue_size * 4),
            stats: BatchSpanStats.zero(),
            shutdown_called: false,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.queue.deinit(allocator);
        _.exporter.deinit(allocator);
    }

    pub fn onStart(*_, span: *Span, parent_ctx: Context) {
        * = span;
        * = parent_ctx;
    }

    pub fn onEnd(*_, allocator: std.mem.Allocator, span: Span): !bool {
        if (_.shutdown_called) { return false; }
        if (!span.span_context.isSampled()) { return false; }
        if (_.queue.items.len >= _.config.max_queue_size) {
            _.stats.dropped_spans += 1;
            return false;
        }
        try _.queue.append(allocator, ExportedSpanSummary {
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
        _.stats.enqueued_spans += 1;
        if (_.queue.items.len >= _.config.max_export_batch_size) {
            * = try _.flushBatch(allocator);
        }
        return true;
    }

    pub fn flushBatch(*_, allocator: std.mem.Allocator): !usize {
        if (_.queue.items.len == 0) { return 0; }
        let take: usize = if (_.queue.items.len < _.config.max_export_batch_size) {
            _.queue.items.len
        } else {
            _.config.max_export_batch_size
        };
        let i: usize = 0;
        while (i < take) : (i += 1) {
            if (_.exporter.spans.items.len < _.exporter.max_capacity) {
                try _.exporter.spans.append(allocator, _.queue.items[i]);
                _.stats.exported_spans += 1;
            } else {
                _.stats.dropped_spans += 1;
            }
        }
        // Shift remaining items left
        let rem: usize = _.queue.items.len - take;
        let k: usize = 0;
        while (k < rem) : (k += 1) {
            _.queue.items[k] = _.queue.items[k + take];
        }
        _.queue.items.len = rem;
        _.stats.batches_flushed += 1;
        return take;
    }

    pub fn forceFlush(*_, allocator: std.mem.Allocator): !usize {
        let total: usize = 0;
        while (_.queue.items.len > 0) {
            total += try _.flushBatch(allocator);
        }
        return total;
    }

    pub fn shutdown(*_, allocator: std.mem.Allocator): !usize {
        let flushed: usize = try _.forceFlush(allocator);
        _.shutdown_called = true;
        return flushed;
    }
}

/// Trace tree summary computed over a slice of exported spans.
pub struct TraceSummary {
    pub trace_id: TraceId,
    pub span_count: usize,
    pub root_count: usize,
    pub error_count: usize,
    pub min_start_ns: u64,
    pub max_end_ns: u64,
    pub total_self_duration_ns: u64,

    pub fn wallClockDurationNs(): u64 {
        if (_.max_end_ns <= _.min_start_ns) { return 0; }
        return _.max_end_ns - _.min_start_ns;
    }
}

/// Summarize all spans matching `trace_id` from an exported span list.
pub fn summarizeTrace(spans: []const ExportedSpanSummary, trace_id: TraceId): TraceSummary {
    let sum = TraceSummary {
        trace_id: trace_id,
        span_count: 0,
        root_count: 0,
        error_count: 0,
        min_start_ns: 0xFFFFFFFFFFFFFFFF,
        max_end_ns: 0,
        total_self_duration_ns: 0,
    };
    let i: usize = 0;
    while (i < spans.len) : (i += 1) {
        let sp = spans[i];
        if (!sp.trace_id.eq(trace_id)) { continue; }
        sum.span_count += 1;
        if (!sp.parent_span_id.isValid()) { sum.root_count += 1; }
        if (sp.is_error) { sum.error_count += 1; }
        if (sp.start_time_ns < sum.min_start_ns) { sum.min_start_ns = sp.start_time_ns; }
        if (sp.end_time_ns > sum.max_end_ns) { sum.max_end_ns = sp.end_time_ns; }
        if (sp.end_time_ns > sp.start_time_ns) {
            sum.total_self_duration_ns += (sp.end_time_ns - sp.start_time_ns);
        }
    }
    if (sum.span_count == 0) {
        sum.min_start_ns = 0;
    }
    return sum;
}

/// Count direct child spans of `parent_span_id` inside `spans`.
pub fn countChildSpans(spans: []const ExportedSpanSummary, parent_span_id: SpanId): usize {
    let count: usize = 0;
    let i: usize = 0;
    while (i < spans.len) : (i += 1) {
        if (spans[i].parent_span_id.eq(parent_span_id)) {
            count += 1;
        }
    }
    return count;
}

/// Find the slowest span (longest duration) in `spans`.
pub fn findSlowestSpan(spans: []const ExportedSpanSummary): ExportedSpanSummary? {
    if (spans.len == 0) { return null; }
    let best = spans[0];
    let best_dur: u64 = if (best.end_time_ns > best.start_time_ns) { best.end_time_ns - best.start_time_ns } else { 0 };
    let i: usize = 1;
    while (i < spans.len) : (i += 1) {
        let s = spans[i];
        let d: u64 = if (s.end_time_ns > s.start_time_ns) { s.end_time_ns - s.start_time_ns } else { 0 };
        if (d > best_dur) {
            best = s;
            best_dur = d;
        }
    }
    return best;
}
