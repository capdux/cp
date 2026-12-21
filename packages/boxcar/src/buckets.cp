// Lock-free power-of-two lazily-allocated Buckets<T, BUCKETS>
// Mirrors crates.io/boxcar@0.2.14 src/buckets.rs
const std = @import("std");
import {
    SKIP,
    bucketLen,
    entriesBeforeBucket,
    maxCapacity,
    BucketIndex,
    Location,
    Index,
} from "./location.cp";

/// Error set for bucket allocation failures.
pub const AllocError = error{
    OutOfMemory,
    CapacityOverflow,
};

/// A lazily-initialized, lock-free array implemented as a sequence of power-of-two buckets.
/// Bucket `i` has length `32 << i` (`32, 64, 128, 256, ...`) and is allocated on demand
/// via atomic CAS so pointers to previously allocated elements remain stable forever.
pub fn Buckets(comptime T: type, comptime BUCKETS: usize) -> type {
    const Idx = Index(BUCKETS);
    const BIdx = BucketIndex(BUCKETS);
    const Loc = Location(BUCKETS);

    return struct {
        const Self = @This();
        pub const BucketPtr = ([*]T)?;
        pub const AtomicBucketPtr = std.atomic.Value(BucketPtr);

        alloc: std.mem.Allocator,
        buckets: [BUCKETS]AtomicBucketPtr,

        /// Construct a new empty `Buckets` with all bucket pointers initialized to `null`.
        pub static fn init(alloc: std.mem.Allocator) -> Self {
            let res = Self {
                alloc: alloc,
                buckets: undefined,
            };
            for (i of 0..BUCKETS) {
                res.buckets[i] = AtomicBucketPtr.init(null);
            }
            return res;
        }

        /// Alias for `init(alloc)`.
        pub static fn new(alloc: std.mem.Allocator) -> Self {
            return Self.init(alloc);
        }

        /// Free all allocated buckets.
        pub fn deinit(*_) {
            for (i of 0..BUCKETS) {
                const ptr_opt = _.buckets[i].load(.monotonic);
                if (ptr := ptr_opt) {
                    const blen = bucketLen(@as(usize, @intCast(i)));
                    unsafe { _.alloc.free(ptr[0..blen]); }
                    _.buckets[i].store(null, .monotonic);
                }
            }
        }

        /// Allocate and zero-initialize a single bucket of length `blen`.
        static fn allocZeroedBucket(alloc: std.mem.Allocator, blen: usize) -> AllocError![*]T {
            const slice = unsafe { alloc.alloc(T, blen) } catch return AllocError.OutOfMemory;
            // Zero-initialize raw backing memory (mirrors upstream alloc_zeroed + MaybeZeroable)
            const byte_slice = std.mem.sliceAsBytes(slice);
            @memset(byte_slice, 0);
            return slice.ptr;
        }

        /// Atomically allocate bucket `b` if not already allocated, returning its base pointer.
        /// If another thread races and wins the CAS, our speculative allocation is freed.
        pub fn getOrAllocBucket(*_, b: BIdx) -> AllocError![*]T {
            const slot = &_.buckets[b.idx];
            if (existing := slot.load(.acquire)) {
                return existing;
            }

            const blen = b.len();
            const fresh = try allocZeroedBucket(_.alloc, blen);

            if (winner := slot.cmpxchgStrong(null, fresh, .acq_rel, .acquire)) {
                // Lost race: another thread installed a bucket first; free ours.
                unsafe { _.alloc.free(fresh[0..blen]); }
                return winner.?;
            }
            return fresh;
        }

        /// Non-atomic fast path for exclusive mutable access: allocate bucket `b` if null.
        pub fn getOrAllocBucketMut(*_, b: BIdx) -> AllocError![*]T {
            const slot = &_.buckets[b.idx];
            if (existing := slot.load(.monotonic)) {
                return existing;
            }
            const blen = b.len();
            const fresh = try allocZeroedBucket(_.alloc, blen);
            slot.store(fresh, .release);
            return fresh;
        }

        /// Retrieve a read-only pointer to the element at `index`, or `null` if its bucket is unallocated.
        pub fn get(index: Idx) -> (*const T)? {
            const loc = index.location();
            const ptr_opt = _.buckets[loc.bucket.idx].load(.acquire);
            if (ptr := ptr_opt) {
                return &ptr[loc.entry];
            }
            return null;
        }

        /// Retrieve a mutable pointer to the element at `index`, or `null` if its bucket is unallocated.
        pub fn getMut(*_, index: Idx) -> (*T)? {
            const loc = index.location();
            const ptr_opt = _.buckets[loc.bucket.idx].load(.acquire);
            if (ptr := ptr_opt) {
                return &ptr[loc.entry];
            }
            return null;
        }

        /// Retrieve a read-only pointer to `index` assuming its bucket is already allocated.
        pub fn getUnchecked(index: Idx) -> *const T {
            const loc = index.location();
            const ptr = _.buckets[loc.bucket.idx].load(.acquire).?;
            return &ptr[loc.entry];
        }

        /// Retrieve a mutable pointer to `index` assuming its bucket is already allocated.
        pub fn getUncheckedMut(*_, index: Idx) -> *T {
            const loc = index.location();
            const ptr = _.buckets[loc.bucket.idx].load(.acquire).?;
            return &ptr[loc.entry];
        }

        /// Retrieve a mutable pointer to the element at `index`, allocating its bucket if necessary.
        pub fn getOrAlloc(*_, index: Idx) -> AllocError!*T {
            const loc = index.location();
            const ptr = try _.getOrAllocBucket(loc.bucket);
            return &ptr[loc.entry];
        }

        /// Retrieve a mutable pointer to `index` under exclusive access, allocating if necessary.
        pub fn getOrAllocMut(*_, index: Idx) -> AllocError!*T {
            const loc = index.location();
            const ptr = try _.getOrAllocBucketMut(loc.bucket);
            return &ptr[loc.entry];
        }

        /// Ensure all buckets up to and including `highest_index`'s bucket are allocated (lock-free).
        pub fn reserve(*_, highest_index: Idx) -> AllocError!void {
            const target_bucket = highest_index.bucket().idx;
            for (i of 0..(target_bucket + 1)) {
                * = try _.getOrAllocBucket(BIdx.newUnchecked(@as(usize, @intCast(i))));
            }
        }

        /// Ensure all buckets up to and including `highest_index`'s bucket are allocated (exclusive).
        pub fn reserveMut(*_, highest_index: Idx) -> AllocError!void {
            const target_bucket = highest_index.bucket().idx;
            for (i of 0..(target_bucket + 1)) {
                * = try _.getOrAllocBucketMut(BIdx.newUnchecked(@as(usize, @intCast(i))));
            }
        }

        /// Return the number of currently allocated buckets.
        pub fn allocatedBuckets() -> usize {
            let n: usize = 0;
            for (i of 0..BUCKETS) {
                if (_.buckets[i].load(.acquire) != null) {
                    n += 1;
                }
            }
            return n;
        }

        /// Return the total number of element slots across all currently allocated buckets.
        pub fn allocatedCapacity() -> usize {
            let cap: usize = 0;
            for (i of 0..BUCKETS) {
                if (_.buckets[i].load(.acquire) != null) {
                    cap += bucketLen(@as(usize, @intCast(i)));
                }
            }
            return cap;
        }

        /// Return the slice for bucket `b` if allocated, or `null`.
        pub fn bucketSlice(b: BIdx) -> ([]const T)? {
            const ptr_opt = _.buckets[b.idx].load(.acquire);
            if (ptr := ptr_opt) {
                return ptr[0..b.len()];
            }
            return null;
        }

        /// Return the mutable slice for bucket `b` if allocated, or `null`.
        pub fn bucketSliceMut(*_, b: BIdx) -> ([]T)? {
            const ptr_opt = _.buckets[b.idx].load(.acquire);
            if (ptr := ptr_opt) {
                return ptr[0..b.len()];
            }
            return null;
        }

        /// Return maximum theoretical capacity for this `BUCKETS` count.
        pub static fn maxCap() -> usize {
            return maxCapacity(BUCKETS);
        }

        /// Take ownership of bucket `b`, replacing its slot with `null`.
        pub fn takeBucket(*_, b: BIdx) -> ([]T)? {
            const ptr_opt = _.buckets[b.idx].swap(null, .acq_rel);
            if (ptr := ptr_opt) {
                return ptr[0..b.len()];
            }
            return null;
        }

        /// Iterate over all allocated slots in order, yielding `{ index, ptr }`.
        pub fn iter() -> BucketsIter(T, BUCKETS) {
            return BucketsIter(T, BUCKETS).init(_);
        }

        /// Iterate mutably over all allocated slots in order.
        pub fn iterMut(*_) -> BucketsIterMut(T, BUCKETS) {
            return BucketsIterMut(T, BUCKETS).init(_);
        }

        /// Deep-clone all allocated buckets using `alloc`.
        pub fn clone(alloc: std.mem.Allocator) -> AllocError!Self {
            let copy = Self.init(alloc);
            errdefer copy.deinit();
            for (i of 0..BUCKETS) {
                if (src_ptr := _.buckets[i].load(.acquire)) {
                    const blen = bucketLen(@as(usize, @intCast(i)));
                    const dst_slice = unsafe { alloc.alloc(T, blen) } catch return AllocError.OutOfMemory;
                    @memcpy(dst_slice, src_ptr[0..blen]);
                    copy.buckets[i].store(dst_slice.ptr, .release);
                }
            }
            return copy;
        }
    };
}

/// Item yielded by `BucketsIter`.
pub fn BucketSlotRef(comptime T: type) -> type {
    return struct {
        index: usize,
        ptr: *const T,
    };
}

/// Mutable item yielded by `BucketsIterMut`.
pub fn BucketSlotMut(comptime T: type) -> type {
    return struct {
        index: usize,
        ptr: *T,
    };
}

/// Forward iterator over all allocated slots in a `Buckets(T, BUCKETS)`.
pub fn BucketsIter(comptime T: type, comptime BUCKETS: usize) -> type {
    const B = Buckets(T, BUCKETS);
    const Item = BucketSlotRef(T);
    return struct {
        const Self = @This();
        table: *const B,
        bucket_idx: usize,
        entry_idx: usize,
        cur_ptr: ([*]const T)?,
        cur_len: usize,

        pub static fn init(table: *const B) -> Self {
            return Self {
                table: table,
                bucket_idx: 0,
                entry_idx: 0,
                cur_ptr: null,
                cur_len: 0,
            };
        }

        pub fn next(*_) -> Item? {
            while (true) {
                if (ptr := _.cur_ptr) {
                    if (_.entry_idx < _.cur_len) {
                        const logical = (_.cur_len - SKIP) + _.entry_idx;
                        const p = &ptr[_.entry_idx];
                        _.entry_idx += 1;
                        return Item { index: logical, ptr: p };
                    }
                    _.cur_ptr = null;
                    _.bucket_idx += 1;
                }

                while (_.bucket_idx < BUCKETS) {
                    if (raw := _.table.buckets[_.bucket_idx].load(.acquire)) {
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

/// Mutable forward iterator over all allocated slots in a `Buckets(T, BUCKETS)`.
pub fn BucketsIterMut(comptime T: type, comptime BUCKETS: usize) -> type {
    const B = Buckets(T, BUCKETS);
    const Item = BucketSlotMut(T);
    return struct {
        const Self = @This();
        table: *B,
        bucket_idx: usize,
        entry_idx: usize,
        cur_ptr: ([*]T)?,
        cur_len: usize,

        pub static fn init(table: *B) -> Self {
            return Self {
                table: table,
                bucket_idx: 0,
                entry_idx: 0,
                cur_ptr: null,
                cur_len: 0,
            };
        }

        pub fn next(*_) -> Item? {
            while (true) {
                if (ptr := _.cur_ptr) {
                    if (_.entry_idx < _.cur_len) {
                        const logical = (_.cur_len - SKIP) + _.entry_idx;
                        const p = &ptr[_.entry_idx];
                        _.entry_idx += 1;
                        return Item { index: logical, ptr: p };
                    }
                    _.cur_ptr = null;
                    _.bucket_idx += 1;
                }

                while (_.bucket_idx < BUCKETS) {
                    if (raw := _.table.buckets[_.bucket_idx].load(.acquire)) {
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
