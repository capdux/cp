// packages/metrics-exporter-prometheus/src/native_histogram.cp
// Prometheus Native Histograms with exponential bucketing (schemas -4..=8), automatic downscaling,
// IEEE-754 frexp, and delta-encoded BucketSpans for protobuf exposition.
const std = @import("std");

pub const MIN_SCHEMA: i32 = -4;
pub const MAX_SCHEMA: i32 = 8;
pub const DEFAULT_ZERO_THRESHOLD: f64 = 2.938735877055719e-39; // 2^-128
pub const DEFAULT_MAX_BUCKETS: u32 = 160;

/// Result of IEEE-754 `frexp(f)`: `f = mantissa * 2^exponent`, with `|mantissa| in [0.5, 1.0)`.
pub struct FrexpResult {
    pub mantissa: f64,
    pub exponent: i32,
}

/// IEEE 754 `frexp` implementation matching Go's `math.Frexp` and upstream `native_histogram.rs`.
pub fn frexp(f: f64): FrexpResult {
    if (f == 0.0 or !std.math.isFinite(f)) {
        return FrexpResult{ .mantissa = f, .exponent = 0 };
    }
    const bits: u64 = @bitCast(f);
    const sign_bit: u64 = bits & (@as(u64, 1) << 63);
    let exp_bits: u64 = (bits >> 52) & 0x7FF;
    let mantissa_bits: u64 = bits & 0x000F_FFFF_FFFF_FFFF;

    if (exp_bits == 0) {
        // Subnormal number: normalize mantissa
        const lz: u32 = @clz(mantissa_bits);
        const shift: u6 = @intCast(lz - 12);
        mantissa_bits <<= (shift + 1);
        mantissa_bits &= 0x000F_FFFF_FFFF_FFFF;
        const adj_exp: i32 = 1022 - @as(i32, shift);
        const m_bits: u64 = sign_bit | (@as(u64, 1022) << 52) | mantissa_bits;
        const m: f64 = @bitCast(m_bits);
        return FrexpResult{ .mantissa = m, .exponent = adj_exp - 1022 };
    } else {
        const exponent: i32 = @as(i32, @intCast(exp_bits)) - 1023;
        const m_bits: u64 = sign_bit | (@as(u64, 1022) << 52) | mantissa_bits;
        const m: f64 = @bitCast(m_bits);
        return FrexpResult{ .mantissa = m, .exponent = exponent + 1 };
    }
}

/// Precomputed mantissa bounds in [0.5, 1.0) for schemas 0..=4 (matching Prometheus Go client).
const BOUNDS_S0: [1]f64 = [0.5];
const BOUNDS_S1: [2]f64 = [0.5, 0.7071067811865475];
const BOUNDS_S2: [4]f64 = [0.5, 0.5946035575013605, 0.7071067811865475, 0.8408964152537144];
const BOUNDS_S3: [8]f64 = [
    0.5, 0.5452538663326288, 0.5946035575013605, 0.6484197773255048,
    0.7071067811865475, 0.7711054127039704, 0.8408964152537144, 0.9170040432046711,
];
const BOUNDS_S4: [16]f64 = [
    0.5, 0.5221368912137069, 0.5452538663326288, 0.5693943173783458,
    0.5946035575013605, 0.620928906036742, 0.6484197773255048, 0.6771277734684463,
    0.7071067811865475, 0.7384130729697496, 0.7711054127039704, 0.805245165974627,
    0.8408964152537144, 0.8781260801866495, 0.9170040432046711, 0.9576032806985735,
];

fn lookupMantissaBucket(bounds: []const f64, frac: f64): i32 {
    let lo: usize = 0;
    let hi: usize = bounds.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (bounds[mid] < frac) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return @intCast(lo);
}

/// Compute the exponential bucket index for positive finite value `v > 0` under `schema` (`-4..=8`).
pub fn computeBucketIndex(v: f64, schema: i32): i32 {
    const fr = frexp(v);
    const frac = fr.mantissa;
    const exp = fr.exponent;

    if (schema < 0) {
        const shift: u5 = @intCast(-schema);
        const step: i32 = @as(i32, 1) << shift;
        if (frac == 0.5) {
            // Exact power of 2: `v == 2^(exp - 1)`
            const p = exp - 1;
            return @divFloor(p - 1, step) + 1;
        }
        return @divFloor(exp - 1, step) + 1;
    }

    if (schema <= 4) {
        const bounds: []const f64 = switch (schema) {
            0 => &BOUNDS_S0,
            1 => &BOUNDS_S1,
            2 => &BOUNDS_S2,
            3 => &BOUNDS_S3,
            else => &BOUNDS_S4,
        };
        const shift: u5 = @intCast(schema);
        if (frac == 0.5) {
            return (exp - 1) * (@as(i32, 1) << shift);
        }
        const sub = lookupMantissaBucket(bounds, frac);
        return (exp - 1) * (@as(i32, 1) << shift) + sub;
    }

    // Schemas 5..=8: use exact `ceil(log2(v) * 2^schema)`
    const sh: u5 = @intCast(schema);
    const scale: f64 = @floatFromInt(@as(u32, 1) << sh);
    const idx_f = @ceil(std.math.log2(v) * scale);
    return @intFromFloat(idx_f);
}

/// Configuration for a Prometheus Native Histogram.
pub struct NativeHistogramConfig {
    pub schema: i32 = 3,
    pub zero_threshold: f64 = DEFAULT_ZERO_THRESHOLD,
    pub max_buckets: u32 = DEFAULT_MAX_BUCKETS,

    pub static fn default(): NativeHistogramConfig {
        return NativeHistogramConfig{};
    }

    pub static fn withMaxBuckets(max_buckets: u32, zero_threshold: f64): NativeHistogramConfig {
        return NativeHistogramConfig{
            .schema = MAX_SCHEMA,
            .zero_threshold = if (zero_threshold < 0.0) 0.0 else zero_threshold,
            .max_buckets = max_buckets,
        };
    }

    pub fn clampSchema(): i32 {
        if (_.schema < MIN_SCHEMA) return MIN_SCHEMA;
        if (_.schema > MAX_SCHEMA) return MAX_SCHEMA;
        return _.schema;
    }
}

/// Contiguous span of populated exponential buckets (matching `io.prometheus.client.BucketSpan`).
pub struct BucketSpan {
    pub offset: i32,
    pub length: u32,
}

/// Lower (exclusive) and upper (inclusive) bounds of an exponential native histogram bucket.
pub struct BucketBounds {
    pub lower: f64,
    pub upper: f64,
}

/// Exponential base factor `2^(2^-schema)` for native histogram bucket boundaries.
pub fn bucketBaseFactor(schema_val: i32): f64 {
    const exp: f64 = std.math.pow(f64, 2.0, @as(f64, @floatFromInt(-schema_val)));
    return std.math.pow(f64, 2.0, exp);
}

/// Single `(bucket_index, count)` entry in a sorted sparse bucket list.
pub struct BucketEntry {
    pub index: i32,
    pub count: u64,
}

/// Immutable snapshot of a `NativeHistogram` ready for protobuf or text serialization.
pub struct NativeHistogramSnapshot {
    pub count: u64,
    pub sum: f64,
    pub schema: i32,
    pub zero_threshold: f64,
    pub zero_count: u64,
    pub positive_spans: []BucketSpan,
    pub positive_deltas: []i64,
    pub negative_spans: []BucketSpan,
    pub negative_deltas: []i64,
    alloc: std.mem.Allocator,

    pub fn deinit(*_) {
        unsafe { _.alloc.free(_.positive_spans); }
        unsafe { _.alloc.free(_.positive_deltas); }
        unsafe { _.alloc.free(_.negative_spans); }
        unsafe { _.alloc.free(_.negative_deltas); }
    }
}

/// Prometheus Native Histogram with positive, negative, and zero buckets plus automatic downscaling.
pub struct NativeHistogram {
    alloc: std.mem.Allocator,
    schema_val: i32,
    zero_threshold: f64,
    max_buckets: u32,
    total_count: u64 = 0,
    total_sum: f64 = 0.0,
    zero_count_val: u64 = 0,
    positive_buckets: std.ArrayList(BucketEntry),
    negative_buckets: std.ArrayList(BucketEntry),

    pub static fn new(alloc: std.mem.Allocator, config: NativeHistogramConfig): NativeHistogram {
        return NativeHistogram{
            .alloc = alloc,
            .schema_val = config.clampSchema(),
            .zero_threshold = if (config.zero_threshold < 0.0) 0.0 else config.zero_threshold,
            .max_buckets = config.max_buckets,
            .positive_buckets = .empty,
            .negative_buckets = .empty,
        };
    }

    pub fn deinit(*_) {
        _.positive_buckets.deinit(_.alloc);
        _.negative_buckets.deinit(_.alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): !NativeHistogram {
        let copy = NativeHistogram{
            .alloc = alloc,
            .schema_val = _.schema_val,
            .zero_threshold = _.zero_threshold,
            .max_buckets = _.max_buckets,
            .total_count = _.total_count,
            .total_sum = _.total_sum,
            .zero_count_val = _.zero_count_val,
            .positive_buckets = .empty,
            .negative_buckets = .empty,
        };
        errdefer copy.deinit();
        copy.positive_buckets.appendSlice(alloc, _.positive_buckets.items)?;
        copy.negative_buckets.appendSlice(alloc, _.negative_buckets.items)?;
        return copy;
    }

    pub fn count(): u64 {
        return _.total_count;
    }

    pub fn sum(): f64 {
        return _.total_sum;
    }

    pub fn zeroCount(): u64 {
        return _.zero_count_val;
    }

    pub fn schema(): i32 {
        return _.schema_val;
    }

    pub fn zeroThreshold(): f64 {
        return _.zero_threshold;
    }

    pub fn populatedBucketCount(): usize {
        return _.positive_buckets.items.len + _.negative_buckets.items.len;
    }

    /// Observe a single floating-point sample.
    pub fn observe(*_, value: f64): !void {
        if (std.math.isNan(value)) {
            _.total_count += 1;
            _.total_sum += value;
            return;
        }
        _.total_count += 1;
        _.total_sum += value;

        if (!std.math.isFinite(value)) {
            return;
        }

        const abs_val = @abs(value);
        if (abs_val <= _.zero_threshold) {
            _.zero_count_val += 1;
            return;
        }

        const idx = computeBucketIndex(abs_val, _.schema_val);
        if (value > 0.0) {
            incrementSparseBucket(_.alloc, &_.positive_buckets, idx, 1)?;
        } else {
            incrementSparseBucket(_.alloc, &_.negative_buckets, idx, 1)?;
        }

        // Automatically downscale schema if populated buckets exceed `max_buckets`.
        if (_.max_buckets > 0) {
            while (_.populatedBucketCount() > _.max_buckets and _.schema_val > MIN_SCHEMA) {
                _.downscale(1)?;
            }
        }
    }

    /// Observe multiple samples in sequence.
    pub fn observeMany(*_, values: []const f64): !void {
        for (v of values) {
            _.observe(v)?;
        }
    }

    /// Reduce resolution by `delta` schema levels, merging adjacent buckets.
    pub fn downscale(*_, delta: i32): !void {
        if (delta <= 0 or _.schema_val <= MIN_SCHEMA) return;
        const target = @max(MIN_SCHEMA, _.schema_val - delta);
        const shift_amt: u5 = @intCast(_.schema_val - target);
        if (shift_amt == 0) return;

        let new_pos: std.ArrayList(BucketEntry) = .empty;
        errdefer new_pos.deinit(_.alloc);
        for (e of _.positive_buckets.items) {
            const merged_idx = mergeBucketIndex(e.index, shift_amt);
            incrementSparseBucket(_.alloc, &new_pos, merged_idx, e.count)?;
        }
        _.positive_buckets.deinit(_.alloc);
        _.positive_buckets = new_pos;

        let new_neg: std.ArrayList(BucketEntry) = .empty;
        errdefer new_neg.deinit(_.alloc);
        for (e of _.negative_buckets.items) {
            const merged_idx = mergeBucketIndex(e.index, shift_amt);
            incrementSparseBucket(_.alloc, &new_neg, merged_idx, e.count)?;
        }
        _.negative_buckets.deinit(_.alloc);
        _.negative_buckets = new_neg;
        _.schema_val = target;
    }

    /// Reset all observations while preserving configuration.
    pub fn reset(*_) {
        _.total_count = 0;
        _.total_sum = 0.0;
        _.zero_count_val = 0;
        _.positive_buckets.clearRetainingCapacity();
        _.negative_buckets.clearRetainingCapacity();
    }

    /// Merge another `NativeHistogram` into `_`, automatically downscaling to the coarser schema.
    pub fn merge(*_, other: *const NativeHistogram): !void {
        if (other.schema_val < _.schema_val) {
            _.downscale(_.schema_val - other.schema_val)?;
        }
        _.total_count += other.total_count;
        _.total_sum += other.total_sum;
        _.zero_count_val += other.zero_count_val;
        if (other.zero_threshold > _.zero_threshold) {
            _.zero_threshold = other.zero_threshold;
        }
        const diff: u5 = if (other.schema_val > _.schema_val) @intCast(other.schema_val - _.schema_val) else 0;
        for (e of other.positive_buckets.items) {
            const idx = if (diff > 0) mergeBucketIndex(e.index, diff) else e.index;
            incrementSparseBucket(_.alloc, &_.positive_buckets, idx, e.count)?;
        }
        for (e of other.negative_buckets.items) {
            const idx = if (diff > 0) mergeBucketIndex(e.index, diff) else e.index;
            incrementSparseBucket(_.alloc, &_.negative_buckets, idx, e.count)?;
        }
        if (_.max_buckets > 0) {
            while (_.populatedBucketCount() > _.max_buckets and _.schema_val > MIN_SCHEMA) {
                _.downscale(1)?;
            }
        }
    }

    /// Compute `(lower_bound, upper_bound]` for a positive bucket `index` under `schema`.
    pub static fn bucketBounds(index: i32, schema_val: i32): BucketBounds {
        const base = bucketBaseFactor(schema_val);
        const lower = std.math.pow(f64, base, @as(f64, @floatFromInt(index - 1)));
        const upper = std.math.pow(f64, base, @as(f64, @floatFromInt(index)));
        return BucketBounds{ .lower = lower, .upper = upper };
    }

    /// Build a delta-encoded `NativeHistogramSnapshot` suitable for Prometheus protobuf export.
    pub fn snapshot(alloc: std.mem.Allocator): !NativeHistogramSnapshot {
        const pos = encodeSpansAndDeltas(alloc, _.positive_buckets.items)?;
        errdefer {
            unsafe { alloc.free(pos.spans); }
            unsafe { alloc.free(pos.deltas); }
        }
        const neg = encodeSpansAndDeltas(alloc, _.negative_buckets.items)?;
        return NativeHistogramSnapshot{
            .count = _.total_count,
            .sum = _.total_sum,
            .schema = _.schema_val,
            .zero_threshold = _.zero_threshold,
            .zero_count = _.zero_count_val,
            .positive_spans = pos.spans,
            .positive_deltas = pos.deltas,
            .negative_spans = neg.spans,
            .negative_deltas = neg.deltas,
            .alloc = alloc,
        };
    }
}

fn mergeBucketIndex(index: i32, shift: u5): i32 {
    const divisor: i32 = @as(i32, 1) << shift;
    return @divFloor(index - 1, divisor) + 1;
}

fn incrementSparseBucket(
    alloc: std.mem.Allocator,
    list: *std.ArrayList(BucketEntry),
    index: i32,
    delta: u64,
): !void {
    // Binary search for `index` in sorted `list`.
    let lo: usize = 0;
    let hi: usize = list.items.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (list.items[mid].index < index) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    if (lo < list.items.len and list.items[lo].index == index) {
        list.items[lo].count += delta;
        return;
    }
    list.insert(alloc, lo, BucketEntry{ .index = index, .count = delta })?;
}

const EncodedSpans = struct {
    spans: []BucketSpan,
    deltas: []i64,
};

fn encodeSpansAndDeltas(alloc: std.mem.Allocator, buckets: []const BucketEntry): !EncodedSpans {
    let spans: std.ArrayList(BucketSpan) = .empty;
    errdefer spans.deinit(alloc);
    let deltas: std.ArrayList(i64) = .empty;
    errdefer deltas.deinit(alloc);

    if (buckets.len == 0) {
        return EncodedSpans{
            .spans = spans.toOwnedSlice(alloc)?,
            .deltas = deltas.toOwnedSlice(alloc)?,
        };
    }

    let prev_count: i64 = 0;
    let span_start_idx: i32 = buckets[0].index;
    let prev_idx: i32 = buckets[0].index;
    let span_len: u32 = 1;

    // First span offset is absolute bucket index
    spans.append(alloc, BucketSpan{ .offset = span_start_idx, .length = 1 })?;
    const d0: i64 = @as(i64, @intCast(buckets[0].count)) - prev_count;
    deltas.append(alloc, d0)?;
    prev_count = @intCast(buckets[0].count);

    let i: usize = 1;
    while (i < buckets.len) {
        const b = buckets[i];
        const gap = b.index - prev_idx - 1;
        if (gap == 0) {
            spans.items[spans.items.len - 1].length += 1;
            span_len += 1;
        } else {
            spans.append(alloc, BucketSpan{ .offset = gap, .length = 1 })?;
            span_len = 1;
        }
        const di: i64 = @as(i64, @intCast(b.count)) - prev_count;
        deltas.append(alloc, di)?;
        prev_count = @intCast(b.count);
        prev_idx = b.index;
        i += 1;
    }

    return EncodedSpans{
        .spans = spans.toOwnedSlice(alloc)?,
        .deltas = deltas.toOwnedSlice(alloc)?,
    };
}
