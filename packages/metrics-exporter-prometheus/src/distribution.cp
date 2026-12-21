// packages/metrics-exporter-prometheus/src/distribution.cp
// Distribution abstractions: Classic Prometheus Histogram, Rolling Summary, NativeHistogram, and DistributionBuilder.
const std = @import("std");
import { Matcher } from "./common.cp";
import { NativeHistogram, NativeHistogramConfig } from "./native_histogram.cp";

pub const DEFAULT_SUMMARY_BUCKET_COUNT: u32 = 3;
pub const DEFAULT_SUMMARY_BUCKET_DURATION_NS: u64 = 20_000_000_000; // 20s

/// A quantile configuration (`value` in [0.0, 1.0] and its pre-formatted label string).
pub struct Quantile {
    pub value: f64,
    pub label: []u8,

    pub static fn init(alloc: std.mem.Allocator, q: f64): !Quantile {
        const clamped = if (q < 0.0) 0.0 else if (q > 1.0) 1.0 else q;
        const lbl = std.fmt.allocPrint(alloc, "{d}", .{clamped})?;
        return Quantile{ .value = clamped, .label = lbl };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.label); }
    }

    pub fn clone(alloc: std.mem.Allocator): !Quantile {
        return Quantile{
            .value = _.value,
            .label = unsafe { alloc.dupe(u8, _.label) }?,
        };
    }
}

/// Parse a slice of `f64` quantile thresholds into `Quantile` descriptors.
pub fn parseQuantiles(alloc: std.mem.Allocator, values: []const f64): ![]Quantile {
    let out = unsafe { alloc.alloc(Quantile, values.len) }?;
    let i: usize = 0;
    errdefer {
        let k: usize = 0;
        while (k < i) {
            out[k].deinit(alloc);
            k += 1;
        }
        unsafe { alloc.free(out); }
    }
    while (i < values.len) {
        out[i] = Quantile.init(alloc, values[i])?;
        i += 1;
    }
    return out;
}

/// Default quantiles matching upstream `PrometheusBuilder::new`: `[0.0, 0.5, 0.9, 0.95, 0.99, 0.999, 1.0]`.
pub fn defaultQuantiles(alloc: std.mem.Allocator): ![]Quantile {
    const qs: [7]f64 = [0.0, 0.5, 0.9, 0.95, 0.99, 0.999, 1.0];
    return parseQuantiles(alloc, &qs);
}

/// Cumulative bucket entry `(upper_bound, cumulative_count)`.
pub struct HistogramBucket {
    pub upper_bound: f64,
    pub count: u64,
}

/// Classic Prometheus fixed-bucket histogram.
pub struct ClassicHistogram {
    alloc: std.mem.Allocator,
    bounds: []f64,
    counts: []u64,
    total_count: u64 = 0,
    total_sum: f64 = 0.0,

    pub static fn new(alloc: std.mem.Allocator, bounds_in: []const f64): !ClassicHistogram {
        if (bounds_in.len == 0) return error.EmptyBucketsOrQuantiles;
        const b = unsafe { alloc.dupe(f64, bounds_in) }?;
        errdefer { unsafe { alloc.free(b); } }
        const c = unsafe { alloc.alloc(u64, bounds_in.len) }?;
        @memset(c, 0);
        return ClassicHistogram{
            .alloc = alloc,
            .bounds = b,
            .counts = c,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.alloc.free(_.bounds); }
        unsafe { _.alloc.free(_.counts); }
    }

    pub fn clone(alloc: std.mem.Allocator): !ClassicHistogram {
        const b = unsafe { alloc.dupe(f64, _.bounds) }?;
        errdefer { unsafe { alloc.free(b); } }
        const c = unsafe { alloc.dupe(u64, _.counts) }?;
        return ClassicHistogram{
            .alloc = alloc,
            .bounds = b,
            .counts = c,
            .total_count = _.total_count,
            .total_sum = _.total_sum,
        };
    }

    pub fn record(*_, value: f64) {
        _.total_count += 1;
        _.total_sum += value;
        let i: usize = 0;
        while (i < _.bounds.len) {
            if (value <= _.bounds[i]) {
                _.counts[i] += 1;
            }
            i += 1;
        }
    }

    pub fn recordMany(*_, values: []const f64) {
        for (v of values) _.record(v);
    }

    pub fn count(): u64 {
        return _.total_count;
    }

    pub fn sum(): f64 {
        return _.total_sum;
    }

    pub fn buckets(alloc: std.mem.Allocator): ![]HistogramBucket {
        let out = unsafe { alloc.alloc(HistogramBucket, _.bounds.len) }?;
        let i: usize = 0;
        while (i < _.bounds.len) {
            out[i] = HistogramBucket{ .upper_bound = _.bounds[i], .count = _.counts[i] };
            i += 1;
        }
        return out;
    }
}

/// Time-windowed rolling summary backed by a ring of sample buckets.
pub struct RollingSummary {
    alloc: std.mem.Allocator,
    bucket_count: u32,
    bucket_duration_ns: u64,
    buckets: []std.ArrayList(f64),
    head: usize = 0,
    last_rotate_ns: u64 = 0,
    total_count: u64 = 0,
    total_sum: f64 = 0.0,

    pub static fn new(alloc: std.mem.Allocator, bucket_count: u32, bucket_duration_ns: u64): !RollingSummary {
        const bc: u32 = if (bucket_count == 0) DEFAULT_SUMMARY_BUCKET_COUNT else bucket_count;
        const bd: u64 = if (bucket_duration_ns == 0) DEFAULT_SUMMARY_BUCKET_DURATION_NS else bucket_duration_ns;
        let arr = unsafe { alloc.alloc(std.ArrayList(f64), bc) }?;
        let i: usize = 0;
        while (i < arr.len) {
            arr[i] = .empty;
            i += 1;
        }
        return RollingSummary{
            .alloc = alloc,
            .bucket_count = bc,
            .bucket_duration_ns = bd,
            .buckets = arr,
        };
    }

    pub fn deinit(*_) {
        for (*b of _.buckets) b.deinit(_.alloc);
        unsafe { _.alloc.free(_.buckets); }
    }

    pub fn clone(alloc: std.mem.Allocator): !RollingSummary {
        let copy = RollingSummary.new(alloc, _.bucket_count, _.bucket_duration_ns)?;
        errdefer copy.deinit();
        copy.head = _.head;
        copy.last_rotate_ns = _.last_rotate_ns;
        copy.total_count = _.total_count;
        copy.total_sum = _.total_sum;
        let i: usize = 0;
        while (i < _.buckets.len) {
            copy.buckets[i].appendSlice(alloc, _.buckets[i].items)?;
            i += 1;
        }
        return copy;
    }

    pub fn add(*_, value: f64, now_ns: u64): !void {
        _.maybeRotate(now_ns);
        _.buckets[_.head].append(_.alloc, value)?;
        _.total_count += 1;
        _.total_sum += value;
    }

    pub fn maybeRotate(*_, now_ns: u64) {
        if (_.last_rotate_ns == 0) {
            _.last_rotate_ns = now_ns;
            return;
        }
        if (now_ns <= _.last_rotate_ns) return;
        const elapsed = now_ns - _.last_rotate_ns;
        const steps = elapsed / _.bucket_duration_ns;
        if (steps == 0) return;
        const clamped = @min(steps, @as(u64, _.bucket_count));
        let s: u64 = 0;
        while (s < clamped) {
            _.head = (_.head + 1) % _.buckets.len;
            _.buckets[_.head].clearRetainingCapacity();
            s += 1;
        }
        _.last_rotate_ns = now_ns;
    }

    pub fn count(): u64 {
        return _.total_count;
    }

    pub fn sum(): f64 {
        return _.total_sum;
    }

    /// Collect all active window samples, sort them, and compute quantile `q` in `[0.0, 1.0]`.
    pub fn snapshotSorted(alloc: std.mem.Allocator): ![]f64 {
        let merged: std.ArrayList(f64) = .empty;
        errdefer merged.deinit(alloc);
        for (b of _.buckets) {
            merged.appendSlice(alloc, b.items)?;
        }
        const slice = merged.toOwnedSlice(alloc)?;
        std.mem.sort(f64, slice, {}, f64Asc);
        return slice;
    }

    pub static fn quantileFromSorted(sorted: []const f64, q: f64): f64? {
        if (sorted.len == 0) return null;
        if (q <= 0.0) return sorted[0];
        if (q >= 1.0) return sorted[sorted.len - 1];
        const pos = q * @as(f64, @floatFromInt(sorted.len - 1));
        const idx: usize = @intFromFloat(@round(pos));
        return sorted[@min(idx, sorted.len - 1)];
    }
}

fn f64Asc(_ctx: void, a: f64, b: f64): bool {
    * = _ctx;
    return a < b;
}

/// Summary distribution pairing a `RollingSummary` with its target quantiles.
pub struct SummaryDistribution {
    pub summary: RollingSummary,
    pub quantiles: []Quantile,
    alloc: std.mem.Allocator,

    pub fn deinit(*_) {
        _.summary.deinit();
        for (*q of _.quantiles) q.deinit(_.alloc);
        unsafe { _.alloc.free(_.quantiles); }
    }

    pub fn clone(alloc: std.mem.Allocator): !SummaryDistribution {
        let s = _.summary.clone(alloc)?;
        errdefer s.deinit();
        let qs = unsafe { alloc.alloc(Quantile, _.quantiles.len) }?;
        let i: usize = 0;
        errdefer {
            let k: usize = 0;
            while (k < i) {
                qs[k].deinit(alloc);
                k += 1;
            }
            unsafe { alloc.free(qs); }
        }
        while (i < _.quantiles.len) {
            qs[i] = _.quantiles[i].clone(alloc)?;
            i += 1;
        }
        return SummaryDistribution{ .summary = s, .quantiles = qs, .alloc = alloc };
    }
}

/// Timestamped histogram sample `(value, timestamp_ns)`.
pub struct TimestampedSample {
    pub value: f64,
    pub timestamp_ns: u64,
}

/// Unified Prometheus distribution: classic `Histogram`, rolling `Summary`, or `NativeHistogram`.
pub const Distribution = union(enum) {
    histogram: ClassicHistogram,
    summary: SummaryDistribution,
    native_histogram: NativeHistogram,

    pub static fn newHistogram(alloc: std.mem.Allocator, buckets: []const f64): !Distribution {
        return .{ .histogram = ClassicHistogram.new(alloc, buckets)? };
    }

    pub static fn newSummary(
        alloc: std.mem.Allocator,
        quantiles: []const Quantile,
        bucket_duration_ns: u64,
        bucket_count: u32,
    ): !Distribution {
        let s = RollingSummary.new(alloc, bucket_count, bucket_duration_ns)?;
        errdefer s.deinit();
        let qs = unsafe { alloc.alloc(Quantile, quantiles.len) }?;
        let i: usize = 0;
        errdefer {
            let k: usize = 0;
            while (k < i) {
                qs[k].deinit(alloc);
                k += 1;
            }
            unsafe { alloc.free(qs); }
        }
        while (i < quantiles.len) {
            qs[i] = quantiles[i].clone(alloc)?;
            i += 1;
        }
        return .{ .summary = SummaryDistribution{ .summary = s, .quantiles = qs, .alloc = alloc } };
    }

    pub static fn newNativeHistogram(alloc: std.mem.Allocator, cfg: NativeHistogramConfig): Distribution {
        return .{ .native_histogram = NativeHistogram.new(alloc, cfg) };
    }

    pub fn deinit(*_) {
        switch (_.*) {
            .histogram => |*h| h.deinit(),
            .summary => |*s| s.deinit(),
            .native_histogram => |*nh| nh.deinit(),
        }
    }

    pub fn clone(alloc: std.mem.Allocator): !Distribution {
        return switch (_) {
            .histogram => |h| .{ .histogram = h.clone(alloc)? },
            .summary => |s| .{ .summary = s.clone(alloc)? },
            .native_histogram => |nh| .{ .native_histogram = nh.clone(alloc)? },
        };
    }

    pub fn recordSamples(*_, samples: []const TimestampedSample): !void {
        switch (_.*) {
            .histogram => |*h| {
                for (s of samples) h.record(s.value);
            },
            .summary => |*s| {
                for (sample of samples) {
                    s.summary.add(sample.value, sample.timestamp_ns)?;
                }
            },
            .native_histogram => |*nh| {
                for (s of samples) {
                    nh.observe(s.value)?;
                }
            },
        }
    }
};

pub struct BucketOverride {
    pub matcher: Matcher,
    pub buckets: []f64,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.matcher.deinit(alloc);
        unsafe { alloc.free(_.buckets); }
    }
}

pub struct NativeHistogramOverride {
    pub matcher: Matcher,
    pub config: NativeHistogramConfig,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.matcher.deinit(alloc);
    }
}

/// Builds the right `Distribution` for each metric name honoring native-histogram overrides,
/// classic bucket overrides, global buckets, and fallback rolling summaries.
pub struct DistributionBuilder {
    alloc: std.mem.Allocator,
    quantiles: []Quantile,
    global_buckets: ([]f64)? = null,
    bucket_duration_ns: u64 = DEFAULT_SUMMARY_BUCKET_DURATION_NS,
    bucket_count: u32 = DEFAULT_SUMMARY_BUCKET_COUNT,
    bucket_overrides: std.ArrayList(BucketOverride),
    native_histogram_overrides: std.ArrayList(NativeHistogramOverride),

    pub static fn init(alloc: std.mem.Allocator): !DistributionBuilder {
        return DistributionBuilder{
            .alloc = alloc,
            .quantiles = defaultQuantiles(alloc)?,
            .bucket_overrides = .empty,
            .native_histogram_overrides = .empty,
        };
    }

    pub fn deinit(*_) {
        for (*q of _.quantiles) q.deinit(_.alloc);
        unsafe { _.alloc.free(_.quantiles); }
        if (b := _.global_buckets) unsafe { _.alloc.free(b); }
        for (*o of _.bucket_overrides.items) o.deinit(_.alloc);
        _.bucket_overrides.deinit(_.alloc);
        for (*no of _.native_histogram_overrides.items) no.deinit(_.alloc);
        _.native_histogram_overrides.deinit(_.alloc);
    }

    pub fn setQuantiles(*_, values: []const f64): !void {
        if (values.len == 0) return error.EmptyBucketsOrQuantiles;
        const nq = parseQuantiles(_.alloc, values)?;
        for (*q of _.quantiles) q.deinit(_.alloc);
        unsafe { _.alloc.free(_.quantiles); }
        _.quantiles = nq;
    }

    pub fn setGlobalBuckets(*_, values: []const f64): !void {
        if (values.len == 0) return error.EmptyBucketsOrQuantiles;
        const nb = unsafe { _.alloc.dupe(f64, values) }?;
        if (old := _.global_buckets) unsafe { _.alloc.free(old); }
        _.global_buckets = nb;
    }

    pub fn setBucketDurationNs(*_, duration_ns: u64): !void {
        if (duration_ns == 0) return error.ZeroBucketDuration;
        _.bucket_duration_ns = duration_ns;
    }

    pub fn setBucketCount(*_, count: u32): !void {
        if (count == 0) return error.ZeroBucketDuration;
        _.bucket_count = count;
    }

    pub fn addBucketOverride(*_, matcher: Matcher, buckets: []const f64): !void {
        if (buckets.len == 0) {
            let m = matcher;
            m.deinit(_.alloc);
            return error.EmptyBucketsOrQuantiles;
        }
        const b = unsafe { _.alloc.dupe(f64, buckets) }?;
        errdefer { unsafe { _.alloc.free(b); } }
        _.bucket_overrides.append(_.alloc, BucketOverride{ .matcher = matcher, .buckets = b })?;
    }

    pub fn addNativeHistogramOverride(*_, matcher: Matcher, cfg: NativeHistogramConfig): !void {
        _.native_histogram_overrides.append(_.alloc, NativeHistogramOverride{
            .matcher = matcher,
            .config = cfg,
        })?;
    }

    /// Select and instantiate a `Distribution` for metric `name` (priority: native override > bucket override > global buckets > summary).
    pub fn getDistribution(alloc: std.mem.Allocator, name: []const u8): !Distribution {
        for (no of _.native_histogram_overrides.items) {
            if (no.matcher.matches(name)) {
                return Distribution.newNativeHistogram(alloc, no.config);
            }
        }
        for (bo of _.bucket_overrides.items) {
            if (bo.matcher.matches(name)) {
                return Distribution.newHistogram(alloc, bo.buckets);
            }
        }
        if (gb := _.global_buckets) {
            return Distribution.newHistogram(alloc, gb);
        }
        return Distribution.newSummary(alloc, _.quantiles, _.bucket_duration_ns, _.bucket_count);
    }
}
