// Extended iterators, diagnostics, search, and bulk operations for boxcar.Vec(T)
const std = @import("std");
import { SKIP, DEFAULT_BUCKETS, bucketLen, entriesBeforeBucket } from "./location.cp";
import { AllocError } from "./buckets.cp";
import { Entry, IndexedRef, RawVec } from "./raw_vec.cp";

/// Runtime diagnostics snapshot for a `boxcar.Vec(T)`.
pub struct VecStats {
    active_count: usize,
    inflight_count: usize,
    allocated_buckets: usize,
    allocated_capacity: usize,
    allocated_bytes: usize,

    /// Ratio of active elements to allocated slot capacity (0.0 if empty).
    pub fn loadFactor() -> f64 {
        if (_.allocated_capacity == 0) return 0.0;
        const a: f64 = @floatFromInt(_.active_count);
        const c: f64 = @floatFromInt(_.allocated_capacity);
        return a / c;
    }

    /// Number of currently uninitialized / spare slots across allocated buckets.
    pub fn spareCapacity() -> usize {
        if (_.allocated_capacity <= _.active_count) return 0;
        return _.allocated_capacity - _.active_count;
    }
}

/// Compute a `VecStats` snapshot for a `RawVec(T)`.
pub fn collectStats(comptime T: type, raw: *const RawVec(T)) -> VecStats {
    const active = raw.count();
    const inflight_raw = raw.inflight.load(.acquire);
    const inflight = if (inflight_raw >= SKIP) inflight_raw - SKIP else 0;
    const nb = raw.buckets.allocatedBuckets();
    const cap = raw.buckets.allocatedCapacity();
    return VecStats {
        active_count: active,
        inflight_count: inflight,
        allocated_buckets: nb,
        allocated_capacity: cap,
        allocated_bytes: cap * @sizeOf(Entry(T)),
    };
}

/// Reverse iterator over active `(index, *const T)` entries of a `RawVec(T)`.
pub fn RevIter(comptime T: type) -> type {
    const RV = RawVec(T);
    const E = Entry(T);
    const Item = IndexedRef(T);

    return struct {
        const Self = @This();
        vec: *const RV,
        bucket_idx: usize,
        entry_idx: usize,
        has_bucket: bool,
        cur_ptr: ([*]const E)?,
        cur_len: usize,

        pub static fn init(vec: *const RV) -> Self {
            // Find highest allocated bucket
            let top: usize = 0;
            let found = false;
            for (i of 0..DEFAULT_BUCKETS) {
                if (vec.buckets.buckets[i].load(.acquire) != null) {
                    top = @as(usize, @intCast(i));
                    found = true;
                }
            }
            if (!found) {
                return Self {
                    vec: vec,
                    bucket_idx: 0,
                    entry_idx: 0,
                    has_bucket: false,
                    cur_ptr: null,
                    cur_len: 0,
                };
            }
            const ptr = vec.buckets.buckets[top].load(.acquire);
            const blen = bucketLen(top);
            return Self {
                vec: vec,
                bucket_idx: top,
                entry_idx: blen,
                has_bucket: true,
                cur_ptr: ptr,
                cur_len: blen,
            };
        }

        pub fn next(*_) -> Item? {
            while (_.has_bucket) {
                if (ptr := _.cur_ptr) {
                    while (_.entry_idx > 0) {
                        _.entry_idx -= 1;
                        const i = _.entry_idx;
                        if (ptr[i].active.load(.acquire)) {
                            const logical = (_.cur_len - SKIP) + i;
                            return Item { index: logical, value: &ptr[i].slot };
                        }
                    }
                }
                if (_.bucket_idx == 0) {
                    _.has_bucket = false;
                    _.cur_ptr = null;
                    return null;
                }
                _.bucket_idx -= 1;
                _.cur_ptr = _.vec.buckets.buckets[_.bucket_idx].load(.acquire);
                _.cur_len = bucketLen(_.bucket_idx);
                _.entry_idx = _.cur_len;
            }
            return null;
        }
    };
}

/// Metadata for a single allocated bucket chunk yielded by `BucketChunkIter`.
pub fn BucketChunk(comptime T: type) -> type {
    return struct {
        bucket_idx: usize,
        start_index: usize,
        entries: []const Entry(T),
    };
}

/// Iterator over raw allocated bucket slices for bulk scanning.
pub fn BucketChunkIter(comptime T: type) -> type {
    const RV = RawVec(T);
    const Chunk = BucketChunk(T);

    return struct {
        const Self = @This();
        vec: *const RV,
        bucket_idx: usize,

        pub static fn init(vec: *const RV) -> Self {
            return Self {
                vec: vec,
                bucket_idx: 0,
            };
        }

        pub fn next(*_) -> Chunk? {
            while (_.bucket_idx < DEFAULT_BUCKETS) {
                const idx = _.bucket_idx;
                _.bucket_idx += 1;
                if (ptr := _.vec.buckets.buckets[idx].load(.acquire)) {
                    const blen = bucketLen(idx);
                    return Chunk {
                        bucket_idx: idx,
                        start_index: entriesBeforeBucket(idx),
                        entries: ptr[0..blen],
                    };
                }
            }
            return null;
        }
    };
}

/// Check if `raw` contains an element equal to `needle`.
pub fn contains(comptime T: type, raw: *const RawVec(T), needle: T) -> bool {
    let it = RawIter(T).init(raw);
    while (item := it.next()) {
        if (std.meta.eql(item.value.*, needle)) {
            return true;
        }
    }
    return false;
}

/// Return the first index whose element equals `needle`, or `null`.
pub fn positionOf(comptime T: type, raw: *const RawVec(T), needle: T) -> usize? {
    let it = RawIter(T).init(raw);
    while (item := it.next()) {
        if (std.meta.eql(item.value.*, needle)) {
            return item.index;
        }
    }
    return null;
}

/// Return the first `(index, *const T)` satisfying `pred(ctx, value)`, or `null`.
pub fn findWhere(
    comptime T: type,
    raw: *const RawVec(T),
    ctx: anytype,
    comptime pred: fn (@TypeOf(ctx), *const T) -> bool,
) -> IndexedRef(T)? {
    let it = RawIter(T).init(raw);
    while (item := it.next()) {
        if (pred(ctx, item.value)) {
            return item;
        }
    }
    return null;
}

/// Fold all active elements in index order using an accumulator `init_acc`.
pub fn fold(
    comptime T: type,
    comptime Acc: type,
    raw: *const RawVec(T),
    init_acc: Acc,
    comptime f: fn (Acc, usize, *const T) -> Acc,
) -> Acc {
    let acc = init_acc;
    let it = RawIter(T).init(raw);
    while (item := it.next()) {
        acc = f(acc, item.index, item.value);
    }
    return acc;
}

/// Invoke `f(ctx, index, value)` for each active element in index order.
pub fn forEach(
    comptime T: type,
    raw: *const RawVec(T),
    ctx: anytype,
    comptime f: fn (@TypeOf(ctx), usize, *const T) -> void,
) {
    let it = RawIter(T).init(raw);
    while (item := it.next()) {
        f(ctx, item.index, item.value);
    }
}

/// Map all active elements of `raw` into a newly allocated `RawVec(U)`.
pub fn mapToRawVec(
    comptime T: type,
    comptime U: type,
    alloc: std.mem.Allocator,
    raw: *const RawVec(T),
    comptime f: fn (*const T) -> U,
) -> AllocError!RawVec(U) {
    let out = try RawVec(U).withCapacity(alloc, raw.count());
    errdefer out.deinit();
    let it = RawIter(T).init(raw);
    while (item := it.next()) {
        * = try out.push(f(item.value));
    }
    return out;
}

/// Filter active elements satisfying `pred` into a newly allocated `RawVec(T)`.
pub fn filterToRawVec(
    comptime T: type,
    alloc: std.mem.Allocator,
    raw: *const RawVec(T),
    comptime pred: fn (*const T) -> bool,
) -> AllocError!RawVec(T) {
    let out = RawVec(T).init(alloc);
    errdefer out.deinit();
    let it = RawIter(T).init(raw);
    while (item := it.next()) {
        if (pred(item.value)) {
            * = try out.push(item.value.*);
        }
    }
    return out;
}

/// Binary search on a densely-populated sorted `RawVec(T)`.
/// Returns the matching index if found, or `null` otherwise.
pub fn binarySearch(
    comptime T: type,
    raw: *const RawVec(T),
    needle: T,
    comptime cmp_fn: fn (T, T) -> std.math.Order,
) -> usize? {
    let lo: usize = 0;
    let hi: usize = raw.count();
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const p = raw.get(mid) orelse return null;
        switch (cmp_fn(p.*, needle)) {
            .eq => return mid,
            .lt => lo = mid + 1,
            .gt => hi = mid,
        }
    }
    return null;
}

/// Push a batch of `items` into `raw` and return the starting index of the first pushed item.
pub fn pushBatch(comptime T: type, raw: *RawVec(T), items: []const T) -> AllocError!usize {
    if (items.len == 0) return raw.count();
    try raw.reserve(items.len);
    const first_idx = try raw.push(items[0]);
    for (i of 1..items.len) {
        * = try raw.push(items[i]);
    }
    return first_idx;
}
