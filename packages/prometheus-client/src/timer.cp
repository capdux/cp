// Scrape Helpers: Duration Timers, Label Filtering, and Snapshot Rate/Delta Utilities.

const std = @import("std");
import { Gauge, FloatGauge } from "./gauge.cp";
import { Histogram, NativeHistogram } from "./histogram.cp";
import { ParsedDocument, ParsedFamily, ParsedSample } from "./parser.cp";
import { LabelPair, PrometheusError, Timestamp } from "./types.cp";

/// Monotonic duration timer that observes elapsed seconds into a `Histogram` on `stop()`.
pub struct HistogramTimer {
    histogram: *Histogram,
    start_ns: i128,
    stopped: bool,

    pub static fn start(h: *Histogram, now_ns: i128): HistogramTimer {
        return HistogramTimer {
            histogram: h,
            start_ns: now_ns,
            stopped: false,
        };
    }

    /// Compute elapsed seconds given `now_ns` without stopping the timer.
    pub fn elapsedSeconds(now_ns: i128): f64 {
        const diff = now_ns - _.start_ns;
        if (diff <= 0) {
            return 0.0;
        }
        return @as(f64, @floatFromInt(diff)) / 1_000_000_000.0;
    }

    /// Stop the timer at `now_ns`, observe elapsed seconds into the histogram, and return the duration.
    pub fn stop(*_, now_ns: i128): f64 {
        if (_.stopped) {
            return 0.0;
        }
        _.stopped = true;
        const secs = _.elapsedSeconds(now_ns);
        _.histogram.*.observe(secs);
        return secs;
    }

    /// Stop the timer and record an exemplar alongside the observed duration.
    pub fn stopWithExemplar(
        *_,
        now_ns: i128,
        labels: []const LabelPair,
        ts: Timestamp?,
    ): f64 ! PrometheusError {
        if (_.stopped) {
            return 0.0;
        }
        _.stopped = true;
        const secs = _.elapsedSeconds(now_ns);
        try _.histogram.*.observeWithExemplar(secs, labels, ts);
        return secs;
    }

    /// Cancel the timer without recording an observation.
    pub fn discard(*_) {
        _.stopped = true;
    }
}

/// Monotonic duration timer that observes elapsed seconds into a `NativeHistogram` on `stop()`.
pub struct NativeHistogramTimer {
    histogram: *NativeHistogram,
    start_ns: i128,
    stopped: bool,

    pub static fn start(h: *NativeHistogram, now_ns: i128): NativeHistogramTimer {
        return NativeHistogramTimer {
            histogram: h,
            start_ns: now_ns,
            stopped: false,
        };
    }

    pub fn stop(*_, now_ns: i128): f64 ! PrometheusError {
        if (_.stopped) {
            return 0.0;
        }
        _.stopped = true;
        const diff = now_ns - _.start_ns;
        const secs = if (diff <= 0) 0.0 else @as(f64, @floatFromInt(diff)) / 1_000_000_000.0;
        try _.histogram.*.observe(secs);
        return secs;
    }

    pub fn discard(*_) {
        _.stopped = true;
    }
}

/// Duration timer that sets a `FloatGauge` to elapsed seconds on `stop()`.
pub struct GaugeTimer {
    gauge: *FloatGauge,
    start_ns: i128,
    stopped: bool,

    pub static fn start(g: *FloatGauge, now_ns: i128): GaugeTimer {
        return GaugeTimer {
            gauge: g,
            start_ns: now_ns,
            stopped: false,
        };
    }

    pub fn stop(*_, now_ns: i128): f64 {
        if (_.stopped) {
            return 0.0;
        }
        _.stopped = true;
        const diff = now_ns - _.start_ns;
        const secs = if (diff <= 0) 0.0 else @as(f64, @floatFromInt(diff)) / 1_000_000_000.0;
        * = _.gauge.*.set(secs);
        return secs;
    }
}

// ============================================================================
// Label Matchers & Scrape Filtering
// ============================================================================

/// Match operator for Prometheus label selector predicates.
pub enum LabelMatchOp {
    /// Exact equality (`=`).
    Equal,
    /// Inequality (`!=`).
    NotEqual,
    /// Prefix match (`=~ "prefix.*"`).
    Prefix,
    /// Substring match (`=~ ".*sub.*"`).
    Contains,
}

/// A single label matcher predicate (`name <op> pattern`).
pub struct LabelMatcher {
    pub name: []const u8,
    pub op: LabelMatchOp,
    pub pattern: []const u8,

    pub static fn equal(name: []const u8, val: []const u8): LabelMatcher {
        return LabelMatcher { name: name, op: .Equal, pattern: val };
    }

    pub static fn notEqual(name: []const u8, val: []const u8): LabelMatcher {
        return LabelMatcher { name: name, op: .NotEqual, pattern: val };
    }

    pub static fn prefix(name: []const u8, pref: []const u8): LabelMatcher {
        return LabelMatcher { name: name, op: .Prefix, pattern: pref };
    }

    pub static fn contains(name: []const u8, sub: []const u8): LabelMatcher {
        return LabelMatcher { name: name, op: .Contains, pattern: sub };
    }

    /// Evaluate this matcher against a label value (empty string if label is absent).
    pub fn matchesValue(val: []const u8): bool {
        return switch (_.op) {
            .Equal => std.mem.eql(u8, val, _.pattern),
            .NotEqual => !std.mem.eql(u8, val, _.pattern),
            .Prefix => std.mem.startsWith(u8, val, _.pattern),
            .Contains => std.mem.indexOf(u8, val, _.pattern) != null,
        };
    }

    /// Evaluate this matcher against a `ParsedSample` (supports `__name__` pseudo-label).
    pub fn matchesSample(sample: *const ParsedSample): bool {
        if (std.mem.eql(u8, _.name, "__name__")) {
            return _.matchesValue(sample.*.name);
        }
        for (i of 0..sample.*.labels.pairs.items.len) {
            if (std.mem.eql(u8, sample.*.labels.pairs.items[i].name, _.name)) {
                return _.matchesValue(sample.*.labels.pairs.items[i].value);
            }
        }
        return _.matchesValue("");
    }
}

/// Evaluate whether `sample` satisfies ALL matchers in `matchers`.
pub fn matchesAll(sample: *const ParsedSample, matchers: []const LabelMatcher): bool {
    for (i of 0..matchers.len) {
        if (!matchers[i].matchesSample(sample)) {
            return false;
        }
    }
    return true;
}

/// Filter all samples in a `ParsedDocument` that satisfy `matchers`, returning pointers to matches.
pub fn selectSamples(
    alloc: std.mem.Allocator,
    doc: *const ParsedDocument,
    matchers: []const LabelMatcher,
): std.ArrayList(*const ParsedSample) ! PrometheusError {
    let out: std.ArrayList(*const ParsedSample) = .empty;
    errdefer out.deinit(alloc);

    for (f_idx of 0..doc.*.families.items.len) {
        const fam = &doc.*.families.items[f_idx];
        for (s_idx of 0..fam.*.samples.items.len) {
            const sample = &fam.*.samples.items[s_idx];
            if (matchesAll(sample, matchers)) {
                out.append(alloc, sample) catch return PrometheusError.OutOfMemory;
            }
        }
    }
    return out;
}

// ============================================================================
// Counter Rate & Delta Computation Between Two Scrapes
// ============================================================================

/// Result of comparing a counter sample across two scrape snapshots.
pub struct RateSample {
    pub name: []const u8,
    pub delta: f64,
    pub rate_per_second: f64,
    pub counter_reset: bool,
}

/// Compute counter delta and per-second rate between `prev_val` and `curr_val`
/// separated by `elapsed_seconds` (> 0). Handles counter resets cleanly.
pub fn computeCounterRate(
    name: []const u8,
    prev_val: f64,
    curr_val: f64,
    elapsed_seconds: f64,
): RateSample {
    const reset = curr_val < prev_val;
    const delta = if (reset) curr_val else (curr_val - prev_val);
    const rate = if (elapsed_seconds > 0.0) (delta / elapsed_seconds) else 0.0;
    return RateSample {
        name: name,
        delta: delta,
        rate_per_second: rate,
        counter_reset: reset,
    };
}

/// Compute an approximate quantile (`0.0..=1.0`) from a classic histogram's cumulative
/// buckets using PromQL `histogram_quantile` linear interpolation.
pub fn histogramQuantile(h: *const Histogram, q: f64): f64 {
    if (std.math.isNan(q) || q < 0.0 || q > 1.0) {
        return std.math.nan(f64);
    }
    const buckets = h.*.getBuckets();
    if (buckets.len == 0) {
        return std.math.nan(f64);
    }
    const total = buckets[buckets.len - 1].count;
    if (total == 0) {
        return std.math.nan(f64);
    }
    if (buckets.len == 1) {
        return buckets[0].upper_bound;
    }

    const rank = q * @as(f64, @floatFromInt(total));
    let b_idx: usize = 0;
    while (b_idx < buckets.len - 1 && @as(f64, @floatFromInt(buckets[b_idx].count)) < rank) {
        b_idx += 1;
    }

    if (b_idx == buckets.len - 1) {
        // Fell in +Inf bucket: return highest finite upper bound
        return buckets[buckets.len - 2].upper_bound;
    }

    const bucket_end = buckets[b_idx].upper_bound;
    let bucket_start: f64 = 0.0;
    let prev_count: u64 = 0;
    if (b_idx > 0) {
        bucket_start = buckets[b_idx - 1].upper_bound;
        prev_count = buckets[b_idx - 1].count;
    }

    const count_in_bucket = buckets[b_idx].count - prev_count;
    if (count_in_bucket == 0) {
        return bucket_end;
    }
    const fraction = (rank - @as(f64, @floatFromInt(prev_count))) / @as(f64, @floatFromInt(count_in_bucket));
    return bucket_start + (bucket_end - bucket_start) * fraction;
}
