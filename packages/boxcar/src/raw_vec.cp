// Low-level lock-free append-only RawVec(T) implementation
// Mirrors crates.io/boxcar@0.2.14 src/vec/raw.rs
const std = @import("std");
import {
    SKIP,
    DEFAULT_BUCKETS,
    bucketLen,
    Index,
    BucketIndex,
} from "./location.cp";
import { AllocError, Buckets } from "./buckets.cp";

/// A single slot inside a `RawVec` bucket.
/// `active` transitions from `false` -> `true` with `Release` ordering once `slot` is written.
pub fn Entry(comptime T: type) -> type {
    return struct {
        slot: T,
        active: std.atomic.Value(bool),
    };
}

/// Indexed immutable reference yielded by `RawVec.iter()`.
pub fn IndexedRef(comptime T: type) -> type {
    return struct {
        index: usize,
        value: *const T,
    };
}

/// Indexed mutable reference yielded by `RawVec.iterMut()`.
pub fn IndexedMut(comptime T: type) -> type {
    return struct {
        index: usize,
        value: *T,
    };
}

/// Lock-free append-only raw vector backed by `Buckets(Entry(T), DEFAULT_BUCKETS)`.
pub fn RawVec(comptime T: type) -> type {
    const E = Entry(T);
    const B = Buckets(E, DEFAULT_BUCKETS);
    const Idx = Index(DEFAULT_BUCKETS);

    return struct {
        const Self = @This();

        /// Monotonic raw index (`logical + SKIP`) for claiming unique push slots.
        inflight: std.atomic.Value(usize),
        /// Power-of-two buckets of length 32, 64, 128, ...
        buckets: B,
        /// Number of fully initialized (active) elements.
        count_val: std.atomic.Value(usize),

        /// Construct an empty `RawVec(T)`.
        pub static fn init(alloc: std.mem.Allocator) -> Self {
            return Self {
                inflight: std.atomic.Value(usize).init(SKIP),
                buckets: B.init(alloc),
                count_val: std.atomic.Value(usize).init(0),
            };
        }

        /// Construct an empty `RawVec(T)` with preallocated buckets for `cap` elements.
        pub static fn withCapacity(alloc: std.mem.Allocator, cap: usize) -> AllocError!Self {
            let self_vec = Self.init(alloc);
            errdefer self_vec.deinit();
            if (cap > 0) {
                try self_vec.buckets.reserveMut(Idx.newSaturating(cap - 1));
            }
            return self_vec;
        }

        /// Free all allocated bucket memory.
        pub fn deinit(*_) {
            _.buckets.deinit();
            _.inflight.store(SKIP, .monotonic);
            _.count_val.store(0, .monotonic);
        }

        /// Returns the number of initialized elements in the vector.
        pub fn count() -> usize {
            return _.count_val.load(.acquire);
        }

        /// Returns true if no elements have been initialized.
        pub fn isEmpty() -> bool {
            return _.count() == 0;
        }

        /// Returns the total allocated slot capacity across all allocated buckets.
        pub fn capacity() -> usize {
            return _.buckets.allocatedCapacity();
        }

        /// Returns a read-only pointer to the initialized element at `index`, or `null`.
        pub fn get(index: usize) -> (*const T)? {
            const idx = Idx.new(index) orelse return null;
            const entry = _.buckets.get(idx) orelse return null;
            if (entry.active.load(.acquire)) {
                return &entry.slot;
            }
            return null;
        }

        /// Returns a read-only pointer to `index` assuming it is initialized.
        pub fn getUnchecked(index: usize) -> *const T {
            const idx = Idx.newUnchecked(index);
            const entry = _.buckets.getUnchecked(idx);
            return &entry.slot;
        }

        /// Returns a mutable pointer to the initialized element at `index`, or `null`.
        pub fn getMut(*_, index: usize) -> (*T)? {
            const idx = Idx.new(index) orelse return null;
            const entry = _.buckets.getMut(idx) orelse return null;
            if (entry.active.load(.acquire)) {
                return &entry.slot;
            }
            return null;
        }

        /// Returns a mutable pointer to `index` assuming it is initialized.
        pub fn getUncheckedMut(*_, index: usize) -> *T {
            const idx = Idx.newUnchecked(index);
            const entry = _.buckets.getUncheckedMut(idx);
            return &entry.slot;
        }

        /// Atomically claim the next unique push `Index`.
        fn nextIndex(*_) -> AllocError!Idx {
            const raw = _.inflight.fetchAdd(1, .monotonic);
            if (raw > Idx.MAX_RAW) {
                * = _.inflight.fetchSub(1, .monotonic);
                return AllocError.CapacityOverflow;
            }
            return Idx.fromRaw(raw).?;
        }

        /// Atomically reserve buckets for at least `additional` more elements.
        pub fn reserve(*_, additional: usize) -> AllocError!void {
            if (additional == 0) return;
            const raw_cur = _.inflight.load(.monotonic);
            const logical_cur = if (raw_cur >= SKIP) raw_cur - SKIP else 0;
            const target = std.math.add(usize, logical_cur, additional - 1) catch Idx.MAX_LOGICAL;
            try _.buckets.reserve(Idx.newSaturating(target));
        }

        /// Lock-free append of `value`, returning its assigned logical index.
        pub fn push(*_, value: T) -> AllocError!usize {
            const idx = try _.nextIndex();
            let entry = try _.buckets.getOrAlloc(idx);
            entry.slot = value;
            entry.active.store(true, .release);
            * = _.count_val.fetchAdd(1, .release);
            return idx.get();
        }

        /// Lock-free append where `f(ctx, index)` constructs the value knowing its assigned index.
        /// Mirrors upstream `Vec::push_with`.
        pub fn pushWith(*_, ctx: anytype, comptime f: fn (@TypeOf(ctx), usize) -> T) -> AllocError!usize {
            const idx = try _.nextIndex();
            const logical = idx.get();
            let entry = try _.buckets.getOrAlloc(idx);
            entry.slot = f(ctx, logical);
            entry.active.store(true, .release);
            * = _.count_val.fetchAdd(1, .release);
            return logical;
        }

        /// Clear all elements under exclusive access, keeping allocated bucket memory for reuse.
        pub fn clear(*_) {
            const inflight_raw = _.inflight.load(.monotonic);
            const upper = if (inflight_raw >= SKIP) inflight_raw - SKIP else 0;
            let remaining = upper;
            let b_idx: usize = 0;
            while (remaining > 0 and b_idx < DEFAULT_BUCKETS) {
                const blen = bucketLen(b_idx);
                if (ptr := _.buckets.buckets[b_idx].load(.acquire)) {
                    const limit = if (remaining < blen) remaining else blen;
                    for (j of 0..limit) {
                        ptr[j].active.store(false, .monotonic);
                    }
                }
                if (remaining <= blen) {
                    remaining = 0;
                } else {
                    remaining -= blen;
                }
                b_idx += 1;
            }
            _.inflight.store(SKIP, .monotonic);
            _.count_val.store(0, .monotonic);
        }

        /// Deep-clone this `RawVec(T)` preserving all active entries and their exact indices.
        pub fn clone(alloc: std.mem.Allocator) -> AllocError!Self {
            let copy = Self.init(alloc);
            errdefer copy.deinit();
            const inflight_raw = _.inflight.load(.acquire);
            copy.inflight.store(inflight_raw, .monotonic);

            let active_count: usize = 0;
            for (i of 0..DEFAULT_BUCKETS) {
                if (src_ptr := _.buckets.buckets[i].load(.acquire)) {
                    const blen = bucketLen(@as(usize, @intCast(i)));
                    let dst_slice = unsafe { alloc.alloc(E, blen) } catch return AllocError.OutOfMemory;
                    const dst_bytes = std.mem.sliceAsBytes(dst_slice);
                    @memset(dst_bytes, 0);
                    for (j of 0..blen) {
                        if (src_ptr[j].active.load(.acquire)) {
                            dst_slice[j].slot = src_ptr[j].slot;
                            dst_slice[j].active.store(true, .monotonic);
                            active_count += 1;
                        }
                    }
                    copy.buckets.buckets[i].store(dst_slice.ptr, .release);
                }
            }
            copy.count_val.store(active_count, .release);
            return copy;
        }

        /// Return a forward iterator over all initialized `(index, *const T)` entries.
        pub fn iter(*_) -> RawIter(T) {
            return RawIter(T).init(_);
        }

        /// Return a mutable forward iterator over all initialized `(index, *T)` entries.
        pub fn iterMut(*_) -> RawIterMut(T) {
            return RawIterMut(T).init(_);
        }
    };
}

/// Forward iterator over initialized entries of a `RawVec(T)`.
pub fn RawIter(comptime T: type) -> type {
    const RV = RawVec(T);
    const E = Entry(T);
    const Item = IndexedRef(T);

    return struct {
        const Self = @This();
        vec: *const RV,
        bucket_idx: usize,
        entry_idx: usize,
        cur_ptr: ([*]const E)?,
        cur_len: usize,
        yielded: usize,
        total_hint: usize,

        pub static fn init(vec: *const RV) -> Self {
            return Self {
                vec: vec,
                bucket_idx: 0,
                entry_idx: 0,
                cur_ptr: null,
                cur_len: 0,
                yielded: 0,
                total_hint: vec.count(),
            };
        }

        pub fn next(*_) -> Item? {
            if (_.yielded >= _.total_hint) {
                // Refresh count in case concurrent pushes occurred, or finish if exhausted
                const latest = _.vec.count();
                if (_.yielded >= latest) {
                    return null;
                }
                _.total_hint = latest;
            }

            while (true) {
                if (ptr := _.cur_ptr) {
                    while (_.entry_idx < _.cur_len) {
                        const i = _.entry_idx;
                        _.entry_idx += 1;
                        if (ptr[i].active.load(.acquire)) {
                            const logical = (_.cur_len - SKIP) + i;
                            _.yielded += 1;
                            return Item { index: logical, value: &ptr[i].slot };
                        }
                    }
                    _.cur_ptr = null;
                    _.bucket_idx += 1;
                }

                while (_.bucket_idx < DEFAULT_BUCKETS) {
                    if (raw := _.vec.buckets.buckets[_.bucket_idx].load(.acquire)) {
                        _.cur_ptr = raw;
                        _.cur_len = bucketLen(_.bucket_idx);
                        _.entry_idx = 0;
                        break;
                    }
                    _.bucket_idx += 1;
                }

                if (_.cur_ptr == null) {
                    return null;
                }
            }
        }
    };
}

/// Mutable forward iterator over initialized entries of a `RawVec(T)`.
pub fn RawIterMut(comptime T: type) -> type {
    const RV = RawVec(T);
    const E = Entry(T);
    const Item = IndexedMut(T);

    return struct {
        const Self = @This();
        vec: *RV,
        bucket_idx: usize,
        entry_idx: usize,
        cur_ptr: ([*]E)?,
        cur_len: usize,
        yielded: usize,
        total_hint: usize,

        pub static fn init(vec: *RV) -> Self {
            return Self {
                vec: vec,
                bucket_idx: 0,
                entry_idx: 0,
                cur_ptr: null,
                cur_len: 0,
                yielded: 0,
                total_hint: vec.count(),
            };
        }

        pub fn next(*_) -> Item? {
            if (_.yielded >= _.total_hint) {
                return null;
            }

            while (true) {
                if (ptr := _.cur_ptr) {
                    while (_.entry_idx < _.cur_len) {
                        const i = _.entry_idx;
                        _.entry_idx += 1;
                        if (ptr[i].active.load(.acquire)) {
                            const logical = (_.cur_len - SKIP) + i;
                            _.yielded += 1;
                            return Item { index: logical, value: &ptr[i].slot };
                        }
                    }
                    _.cur_ptr = null;
                    _.bucket_idx += 1;
                }

                while (_.bucket_idx < DEFAULT_BUCKETS) {
                    if (raw := _.vec.buckets.buckets[_.bucket_idx].load(.acquire)) {
                        _.cur_ptr = raw;
                        _.cur_len = bucketLen(_.bucket_idx);
                        _.entry_idx = 0;
                        break;
                    }
                    _.bucket_idx += 1;
                }

                if (_.cur_ptr == null) {
                    return null;
                }
            }
        }
    };
}
