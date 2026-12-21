// Prometheus / OpenMetrics Classic Histogram & Native Exponential Histogram.
// Mirrors `src/metrics/histogram.rs` and `HistogramWithExemplars` in `src/metrics/exemplar.rs`.

const std = @import("std");
import { ManagedVec } from "cap:col";

import { Exemplar } from "./exemplar.cp";
import { LabelPair, PrometheusError, Timestamp } from "./types.cp";

/// Standard default Prometheus HTTP latency histogram bucket boundaries (in seconds).
pub const DEFAULT_BUCKETS: [11]f64 = [
    0.005, 0.01, 0.025, 0.05, 0.1, 0.25, 0.5, 1.0, 2.5, 5.0, 10.0,
];

/// Generate `length` exponentially spaced bucket boundaries starting at `start`
/// with multiplicative `factor` (> 1.0). Mirrors `histogram::exponential_buckets`.
pub fn exponentialBuckets(
    alloc: std.mem.Allocator,
    start: f64,
    factor: f64,
    length: usize,
): ([]f64) ! PrometheusError {
    if (start <= 0.0 || factor <= 1.0 || length == 0) {
        return PrometheusError.InvalidBuckets;
    }
    let out = unsafe { alloc.alloc(f64, length) } catch return PrometheusError.OutOfMemory;
    let cur = start;
    for (i of 0..length) {
        out[i] = cur;
        cur *= factor;
    }
    return out;
}

/// Generate `length` exponentially spaced bucket boundaries spanning `[min, max]`.
/// Mirrors `histogram::exponential_buckets_range`.
pub fn exponentialBucketsRange(
    alloc: std.mem.Allocator,
    min_val: f64,
    max_val: f64,
    length: usize,
): ([]f64) ! PrometheusError {
    if (min_val <= 0.0 || max_val <= min_val || length < 2) {
        return PrometheusError.InvalidBuckets;
    }
    const ratio = max_val / min_val;
    const exp = 1.0 / @as(f64, @floatFromInt(length - 1));
    const factor = std.math.pow(f64, ratio, exp);
    return exponentialBuckets(alloc, min_val, factor, length);
}

/// Generate `length` linearly spaced bucket boundaries starting at `start` with step `width`.
/// Mirrors `histogram::linear_buckets`.
pub fn linearBuckets(
    alloc: std.mem.Allocator,
    start: f64,
    width: f64,
    length: usize,
): ([]f64) ! PrometheusError {
    if (width <= 0.0 || length == 0) {
        return PrometheusError.InvalidBuckets;
    }
    let out = unsafe { alloc.alloc(f64, length) } catch return PrometheusError.OutOfMemory;
    for (i of 0..length) {
        out[i] = start + width * @as(f64, @floatFromInt(i));
    }
    return out;
}

/// A single cumulative histogram bucket `(upper_bound, count, optional exemplar)`.
pub struct BucketEntry {
    pub upper_bound: f64,
    pub count: u64,
    pub exemplar: Exemplar?,
}

/// Snapshot of a classic `Histogram` for encoding or inspection.
pub struct HistogramSnapshot {
    pub sum: f64,
    pub count: u64,
    pub buckets: []const BucketEntry,
    pub created: Timestamp?,
}

/// Classic cumulative Prometheus / OpenMetrics `Histogram` (mirrors `metrics::histogram::Histogram`).
pub struct Histogram {
    alloc: std.mem.Allocator,
    sum_val: f64,
    count_val: u64,
    buckets: std.ArrayList(BucketEntry),
    created: Timestamp?,

    /// Create a `Histogram` with the given finite upper-bound `bucket_bounds`.
    /// A `+Inf` bucket is automatically appended.
    pub static fn init(
        alloc: std.mem.Allocator,
        bucket_bounds: []const f64,
    ): Histogram ! PrometheusError {
        let list = ManagedVec<BucketEntry>.init(alloc);

        // Validate strictly increasing finite bounds (ignore any user-supplied +Inf since we add it)
        let prev: f64? = null;
        for (i of 0..bucket_bounds.len) {
            const b = bucket_bounds[i];
            if (std.math.isNan(b)) {
                return PrometheusError.InvalidBuckets;
            }
            if (std.math.isPositiveInf(b)) {
                continue;
            }
            if (p := prev) {
                if (b <= p) {
                    return PrometheusError.InvalidBuckets;
                }
            }
            prev = b;
            list.push(BucketEntry {
                upper_bound: b,
                count: 0,
                exemplar: null,
            }) catch return PrometheusError.OutOfMemory;
        }

        // Append mandatory +Inf bucket
        list.push(BucketEntry {
            upper_bound: std.math.inf(f64),
            count: 0,
            exemplar: null,
        }) catch return PrometheusError.OutOfMemory;

        return Histogram {
            alloc: alloc,
            sum_val: 0.0,
            count_val: 0,
            buckets: list,
            created: null,
        };
    }

    /// Create a `Histogram` with `DEFAULT_BUCKETS`.
    pub static fn initDefault(alloc: std.mem.Allocator): Histogram ! PrometheusError {
        return Histogram.init(alloc, &DEFAULT_BUCKETS);
    }

    /// Release all memory owned by this histogram, including any attached exemplars.
    pub fn deinit(*_) {
        for (i of 0.._.buckets.items.len) {
            if (ex := _.buckets.items[i].exemplar) {
                let owned = ex;
                owned.deinit(_.alloc);
                _.buckets.items[i].exemplar = null;
            }
        }
        _.buckets.deinit(_.alloc);
    }

    /// Observe a single floating-point value `v`.
    pub fn observe(*_, v: f64) {
        _.sum_val += v;
        _.count_val += 1;
        // Binary search for the first bucket with upper_bound >= v (cumulative: increment only matched bucket?
        // No: we store cumulative counts directly so reading buckets is O(1) per bucket!)
        for (i of 0.._.buckets.items.len) {
            if (v <= _.buckets.items[i].upper_bound) {
                _.buckets.items[i].count += 1;
            }
        }
    }

    /// Observe `v` and attach an OpenMetrics `Exemplar` to the tightest matching bucket.
    pub fn observeWithExemplar(
        *_,
        v: f64,
        labels: []const LabelPair,
        ts: Timestamp?,
    ): void ! PrometheusError {
        _.sum_val += v;
        _.count_val += 1;
        let tightest_idx: usize? = null;
        for (i of 0.._.buckets.items.len) {
            if (v <= _.buckets.items[i].upper_bound) {
                _.buckets.items[i].count += 1;
                if (tightest_idx == null) {
                    tightest_idx = i;
                }
            }
        }
        if (idx := tightest_idx) {
            const new_ex = try Exemplar.init(_.alloc, labels, v, ts);
            if (old := _.buckets.items[idx].exemplar) {
                let owned = old;
                owned.deinit(_.alloc);
            }
            _.buckets.items[idx].exemplar = new_ex;
        }
    }

    /// Return the sum of all observed values.
    pub fn sum(): f64 {
        return _.sum_val;
    }

    /// Return the total number of observations.
    pub fn count(): u64 {
        return _.count_val;
    }

    /// Return the slice of cumulative buckets (including `+Inf`).
    pub fn getBuckets(): []const BucketEntry {
        return _.buckets.items;
    }

    /// Return a `HistogramSnapshot` view.
    pub fn snapshot(): HistogramSnapshot {
        return HistogramSnapshot {
            sum: _.sum_val,
            count: _.count_val,
            buckets: _.buckets.items,
            created: _.created,
        };
    }

    /// Set the optional creation timestamp.
    pub fn setCreated(*_, ts: Timestamp) {
        _.created = ts;
    }

    /// Return the optional creation timestamp.
    pub fn createdTimestamp(): Timestamp? {
        return _.created;
    }

    /// Reset all counts, sum, and exemplars to zero while keeping bucket boundaries.
    pub fn reset(*_) {
        _.sum_val = 0.0;
        _.count_val = 0;
        for (i of 0.._.buckets.items.len) {
            _.buckets.items[i].count = 0;
            if (ex := _.buckets.items[i].exemplar) {
                let owned = ex;
                owned.deinit(_.alloc);
                _.buckets.items[i].exemplar = null;
            }
        }
    }
}

// ============================================================================
// Prometheus Native Exponential Histogram (mirrors native histogram in histogram.rs)
// ============================================================================

/// Configuration for a Prometheus Native Exponential Histogram.
pub struct NativeHistogramConfig {
    /// Resolution schema in `-4..=8` (default: 3).
    pub schema: i32 = 3,
    /// Threshold around zero below which observations fall into the zero bucket.
    pub zero_threshold: f64 = 1e-128,
    /// Maximum number of populated buckets before schema downscaling (0 = unlimited).
    pub max_buckets: u32 = 160,
}

/// A contiguous span of exponential buckets in Prometheus Native Histogram protobuf format.
pub struct BucketSpan {
    /// Gap offset from the previous span (or absolute start index for the first span).
    pub offset: i32,
    /// Number of consecutive buckets in this span.
    pub length: u32,
}

/// A single populated exponential bucket `(index, count)`.
pub struct NativeBucket {
    pub index: i32,
    pub count: u64,
}

/// Encoded spans + delta counts for either the positive or negative side of a native histogram.
pub struct NativeSideEncoding {
    pub spans: std.ArrayList(BucketSpan),
    pub deltas: std.ArrayList(i64),

    pub static fn init(): NativeSideEncoding {
        return NativeSideEncoding {
            spans: .empty,
            deltas: .empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.spans.deinit(alloc);
        _.deltas.deinit(alloc);
    }
}

/// Compute the Prometheus native histogram exponential bucket index for positive `v > 0`
/// at resolution `schema` (`-4..=8`): `ceil(log2(v) * 2^schema)`.
pub fn nativeBucketIndex(v: f64, schema: i32): i32 {
    const log2_v = std.math.log2(v);
    const scale = std.math.pow(f64, 2.0, @as(f64, @floatFromInt(schema)));
    const raw = @ceil(log2_v * scale);
    return @intFromFloat(raw);
}

/// Compute the upper bound of bucket `index` at resolution `schema`: `2^(index / 2^schema)`.
pub fn nativeBucketUpperBound(index: i32, schema: i32): f64 {
    const scale = std.math.pow(f64, 2.0, @as(f64, @floatFromInt(schema)));
    return std.math.pow(f64, 2.0, @as(f64, @floatFromInt(index)) / scale);
}

/// Prometheus Native Exponential Histogram (mirrors `Histogram` native mode in `histogram.rs`).
pub struct NativeHistogram {
    alloc: std.mem.Allocator,
    pub schema: i32,
    pub zero_threshold: f64,
    pub max_buckets: u32,
    pub sum_val: f64,
    pub count_val: u64,
    pub zero_count: u64,
    pub positive_buckets: std.ArrayList(NativeBucket),
    pub negative_buckets: std.ArrayList(NativeBucket),
    created: Timestamp?,

    pub static fn init(
        alloc: std.mem.Allocator,
        cfg: NativeHistogramConfig,
    ): NativeHistogram ! PrometheusError {
        if (cfg.schema < -4 || cfg.schema > 8) {
            return PrometheusError.InvalidSchema;
        }
        return NativeHistogram {
            alloc: alloc,
            schema: cfg.schema,
            zero_threshold: cfg.zero_threshold,
            max_buckets: cfg.max_buckets,
            sum_val: 0.0,
            count_val: 0,
            zero_count: 0,
            positive_buckets: .empty,
            negative_buckets: .empty,
            created: null,
        };
    }

    pub fn deinit(*_) {
        _.positive_buckets.deinit(_.alloc);
        _.negative_buckets.deinit(_.alloc);
    }

    /// Observe a sample `v` into the zero, positive, or negative exponential bucket.
    pub fn observe(*_, v: f64): void ! PrometheusError {
        if (std.math.isNan(v)) {
            return;
        }
        _.sum_val += v;
        _.count_val += 1;

        const abs_v = @abs(v);
        if (abs_v <= _.zero_threshold) {
            _.zero_count += 1;
            return;
        }

        const idx = nativeBucketIndex(abs_v, _.schema);
        if (v > 0.0) {
            try insertSortedBucket(_.alloc, &_.positive_buckets, idx, 1);
        } else {
            try insertSortedBucket(_.alloc, &_.negative_buckets, idx, 1);
        }

        // Downscale schema if bucket count exceeds max_buckets
        if (_.max_buckets > 0) {
            while ((_.positive_buckets.items.len + _.negative_buckets.items.len) > _.max_buckets && _.schema > -4) {
                try _.downscale();
            }
        }
    }

    /// Halve resolution by decreasing `schema` by 1 and merging adjacent buckets.
    pub fn downscale(*_): void ! PrometheusError {
        if (_.schema <= -4) {
            return;
        }
        _.schema -= 1;
        try mergeDownscaleSide(_.alloc, &_.positive_buckets);
        try mergeDownscaleSide(_.alloc, &_.negative_buckets);
    }

    /// Encode positive buckets into Prometheus protobuf `BucketSpan` + signed delta counts.
    pub fn encodePositiveSpans(alloc: std.mem.Allocator): NativeSideEncoding ! PrometheusError {
        return buildSpansAndDeltas(alloc, _.positive_buckets.items);
    }

    /// Encode negative buckets into Prometheus protobuf `BucketSpan` + signed delta counts.
    pub fn encodeNegativeSpans(alloc: std.mem.Allocator): NativeSideEncoding ! PrometheusError {
        return buildSpansAndDeltas(alloc, _.negative_buckets.items);
    }

    pub fn sum(): f64 { return _.sum_val; }
    pub fn count(): u64 { return _.count_val; }
    pub fn createdTimestamp(): Timestamp? { return _.created; }
}

fn insertSortedBucket(
    alloc: std.mem.Allocator,
    list: *std.ArrayList(NativeBucket),
    idx: i32,
    delta: u64,
): void ! PrometheusError {
    // Binary search for existing bucket index
    let lo: usize = 0;
    let hi: usize = list.*.items.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (list.*.items[mid].index == idx) {
            list.*.items[mid].count += delta;
            return;
        } else if (list.*.items[mid].index < idx) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    list.*.insert(alloc, lo, NativeBucket { index: idx, count: delta }) catch {
        return PrometheusError.OutOfMemory;
    };
}

fn mergeDownscaleSide(
    alloc: std.mem.Allocator,
    list: *std.ArrayList(NativeBucket),
): void ! PrometheusError {
    if (list.*.items.len == 0) {
        return;
    }
    let merged: std.ArrayList(NativeBucket) = .empty;
    errdefer merged.deinit(alloc);

    for (i of 0..list.*.items.len) {
        const b = list.*.items[i];
        // Pair adjacent indices (2k-1, 2k) -> k
        const new_idx: i32 = @divFloor(b.index + 1, 2);
        if (merged.items.len > 0 && merged.items[merged.items.len - 1].index == new_idx) {
            merged.items[merged.items.len - 1].count += b.count;
        } else {
            merged.append(alloc, NativeBucket { index: new_idx, count: b.count }) catch {
                return PrometheusError.OutOfMemory;
            };
        }
    }
    list.*.deinit(alloc);
    list.* = merged;
}

fn buildSpansAndDeltas(
    alloc: std.mem.Allocator,
    buckets: []const NativeBucket,
): NativeSideEncoding ! PrometheusError {
    let enc = NativeSideEncoding.init();
    errdefer enc.deinit(alloc);

    if (buckets.len == 0) {
        return enc;
    }

    let prev_end: i32 = 0;
    let prev_count: i64 = 0;
    let i: usize = 0;
    while (i < buckets.len) {
        const start_idx = buckets[i].index;
        const offset = if (enc.spans.items.len == 0) start_idx else (start_idx - prev_end);
        let span_len: u32 = 0;
        let expected_idx = start_idx;
        while (i < buckets.len && buckets[i].index == expected_idx) {
            const cur_count: i64 = @intCast(buckets[i].count);
            const delta = cur_count - prev_count;
            enc.deltas.append(alloc, delta) catch return PrometheusError.OutOfMemory;
            prev_count = cur_count;
            span_len += 1;
            expected_idx += 1;
            i += 1;
        }
        enc.spans.append(alloc, BucketSpan {
            offset: offset,
            length: span_len,
        }) catch return PrometheusError.OutOfMemory;
        prev_end = expected_idx;
    }

    return enc;
}
