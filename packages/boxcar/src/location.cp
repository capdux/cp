// Bucket geometry, power-of-two index mapping, and Location arithmetic
// Mirrors crates.io/boxcar@0.2.14 src/buckets.rs
const std = @import("std");

/// Number of leading small buckets skipped so the first bucket starts at length 32.
pub const SKIP_BUCKET: usize = 5;

/// Length of bucket 0 (`1 << SKIP_BUCKET = 32`).
pub const SKIP: usize = @as(usize, 1) << SKIP_BUCKET;

/// Bit width of `usize` on the target architecture (64 on x86_64/aarch64, 32 on 32-bit).
pub const USIZE_BITS: usize = @bitSizeOf(usize);

/// Compute the number of buckets required to cover indices up to `2^bits - 1`.
/// Mirrors upstream `boxcar::buckets::buckets_for_index_bits`.
pub fn bucketsForIndexBits(comptime bits: usize) -> usize {
    if (bits <= SKIP_BUCKET) return 1;
    return bits - SKIP_BUCKET;
}

/// Default number of buckets for `boxcar::Vec`: covers `2^(USIZE_BITS - 1) - SKIP` elements.
pub const DEFAULT_BUCKETS: usize = bucketsForIndexBits(USIZE_BITS - 1);

/// Return the number of entries in bucket `bucket_idx` (`32 << bucket_idx`).
pub fn bucketLen(bucket_idx: usize) -> usize {
    const shift: std.math.Log2Int(usize) = @intCast(bucket_idx + SKIP_BUCKET);
    return @as(usize, 1) << shift;
}

/// Return the total number of entries across all buckets strictly before `bucket_idx`.
pub fn entriesBeforeBucket(bucket_idx: usize) -> usize {
    return bucketLen(bucket_idx) - SKIP;
}

/// Return the maximum capacity addressable by `num_buckets` buckets.
pub fn maxCapacity(comptime num_buckets: usize) -> usize {
    if (num_buckets == 0) return 0;
    const total_bits = num_buckets + SKIP_BUCKET;
    if (total_bits >= USIZE_BITS) {
        return std.math.maxInt(usize) - SKIP;
    }
    const shift: std.math.Log2Int(usize) = @intCast(total_bits);
    return (@as(usize, 1) << shift) - SKIP;
}

/// Maximum valid logical index for `num_buckets` buckets.
pub fn maxIndex(comptime num_buckets: usize) -> usize {
    const cap = maxCapacity(num_buckets);
    return if (cap == 0) 0 else cap - 1;
}

/// A validated bucket index in `0..BUCKETS`.
pub fn BucketIndex(comptime BUCKETS: usize) -> type {
    return struct {
        const Self = @This();
        idx: usize,

        pub static fn new(idx: usize) -> Self? {
            if (idx >= BUCKETS) return null;
            return Self { idx: idx };
        }

        pub static fn newUnchecked(idx: usize) -> Self {
            std.debug.assert(idx < BUCKETS);
            return Self { idx: idx };
        }

        pub static fn first() -> Self {
            return Self { idx: 0 };
        }

        pub static fn last() -> Self {
            return Self { idx: BUCKETS - 1 };
        }

        pub fn raw() -> usize {
            return _.idx;
        }

        /// Length (number of slots) in this bucket.
        pub fn len() -> usize {
            return bucketLen(_.idx);
        }

        /// First logical index stored in this bucket.
        pub fn startIndex() -> usize {
            return entriesBeforeBucket(_.idx);
        }

        /// One-past-the-end logical index for this bucket.
        pub fn endIndex() -> usize {
            return _.startIndex() + _.len();
        }

        /// Advance to the next bucket index, or `null` if already at the last bucket.
        pub fn next() -> Self? {
            if (_.idx + 1 >= BUCKETS) return null;
            return Self { idx: _.idx + 1 };
        }

        /// Step back to the previous bucket index, or `null` if at bucket 0.
        pub fn prev() -> Self? {
            if (_.idx == 0) return null;
            return Self { idx: _.idx - 1 };
        }

        pub fn eql(other: Self) -> bool {
            return _.idx == other.idx;
        }
    };
}

/// Decomposed `(bucket, entry)` coordinates inside a `Buckets` table.
pub fn Location(comptime BUCKETS: usize) -> type {
    const BIdx = BucketIndex(BUCKETS);
    return struct {
        const Self = @This();
        bucket: BIdx,
        entry: usize,
        bucket_len: usize,

        /// Compute the `(bucket, entry)` location for a logical `index` in O(1) via `@clz`.
        pub static fn of(index: usize) -> Self? {
            const skipped = std.math.add(usize, index, SKIP) catch return null;
            const lz: usize = @clz(skipped);
            const highest_bit: usize = (USIZE_BITS - 1) - lz;
            if (highest_bit < SKIP_BUCKET) return null;
            const bucket_num = highest_bit - SKIP_BUCKET;
            if (bucket_num >= BUCKETS) return null;
            const blen: usize = @as(usize, 1) << @intCast(highest_bit);
            const entry_idx = skipped - blen;
            return Self {
                bucket: BIdx.newUnchecked(bucket_num),
                entry: entry_idx,
                bucket_len: blen,
            };
        }

        /// Compute the `(bucket, entry)` location from a pre-offset raw index (`index + SKIP`).
        pub static fn fromRaw(raw_index: usize) -> Self? {
            if (raw_index < SKIP) return null;
            const lz: usize = @clz(raw_index);
            const highest_bit: usize = (USIZE_BITS - 1) - lz;
            if (highest_bit < SKIP_BUCKET) return null;
            const bucket_num = highest_bit - SKIP_BUCKET;
            if (bucket_num >= BUCKETS) return null;
            const blen: usize = @as(usize, 1) << @intCast(highest_bit);
            const entry_idx = raw_index - blen;
            return Self {
                bucket: BIdx.newUnchecked(bucket_num),
                entry: entry_idx,
                bucket_len: blen,
            };
        }

        /// Convert this location back to its logical element index.
        pub fn toIndex() -> usize {
            return (_.bucket_len - SKIP) + _.entry;
        }

        /// Return the next sequential location, or `null` if at the end of the last bucket.
        pub fn next() -> Self? {
            if (_.entry + 1 < _.bucket_len) {
                return Self {
                    bucket: _.bucket,
                    entry: _.entry + 1,
                    bucket_len: _.bucket_len,
                };
            }
            if (nb := _.bucket.next()) {
                return Self {
                    bucket: nb,
                    entry: 0,
                    bucket_len: nb.len(),
                };
            }
            return null;
        }

        pub fn eql(other: Self) -> bool {
            return _.bucket.idx == other.bucket.idx and _.entry == other.entry;
        }
    };
}

/// A validated index into a `Buckets<T, BUCKETS>` container.
/// Internally stores `raw = logical_index + SKIP` (mirrors upstream `NonZeroUsize`).
pub fn Index(comptime BUCKETS: usize) -> type {
    const Loc = Location(BUCKETS);
    const BIdx = BucketIndex(BUCKETS);
    return struct {
        const Self = @This();
        raw: usize,

        pub const MAX_LOGICAL: usize = maxIndex(BUCKETS);
        pub const MAX_RAW: usize = MAX_LOGICAL + SKIP;

        /// Construct an `Index` from a logical index, returning `null` if out of bounds.
        pub static fn new(index: usize) -> Self? {
            if (index > MAX_LOGICAL) return null;
            return Self { raw: index + SKIP };
        }

        /// Construct an `Index` saturating at `MAX_LOGICAL`.
        pub static fn newSaturating(index: usize) -> Self {
            const clamped = if (index > MAX_LOGICAL) MAX_LOGICAL else index;
            return Self { raw: clamped + SKIP };
        }

        /// Construct an `Index` from a raw (`logical + SKIP`) value.
        pub static fn fromRaw(raw_val: usize) -> Self? {
            if (raw_val < SKIP or raw_val > MAX_RAW) return null;
            return Self { raw: raw_val };
        }

        /// Construct an `Index` without bounds checking.
        pub static fn newUnchecked(index: usize) -> Self {
            std.debug.assert(index <= MAX_LOGICAL);
            return Self { raw: index + SKIP };
        }

        /// Return the logical 0-based index.
        pub fn get() -> usize {
            return _.raw - SKIP;
        }

        /// Return the internal raw (`logical + SKIP`) value.
        pub fn intoRaw() -> usize {
            return _.raw;
        }

        /// Compute the `(bucket, entry)` `Location` for this index.
        pub fn location() -> Loc {
            return Loc.fromRaw(_.raw).?;
        }

        /// Return the `BucketIndex` containing this index.
        pub fn bucket() -> BIdx {
            return _.location().bucket;
        }

        /// Return the offset within its bucket.
        pub fn entry() -> usize {
            return _.location().entry;
        }

        /// Checked addition on the logical index.
        pub fn checkedAdd(delta: usize) -> Self? {
            const next_logical = std.math.add(usize, _.get(), delta) catch return null;
            return Self.new(next_logical);
        }

        /// Saturating addition on the logical index.
        pub fn saturatingAdd(delta: usize) -> Self {
            const next_logical = std.math.add(usize, _.get(), delta) catch MAX_LOGICAL;
            return Self.newSaturating(next_logical);
        }

        pub fn eql(other: Self) -> bool {
            return _.raw == other.raw;
        }
    };
}
