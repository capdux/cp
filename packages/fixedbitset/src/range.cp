// Source: crates.io/fixedbitset (https://github.com/petgraph/fixedbitset)
// packages/fixedbitset/src/range.cp
// Range abstraction (`IndexRange` trait + range structs) and bit-block `Masks` iterator.
// 1:1 parity with Rust `fixedbitset` v0.5.9 (`src/range.rs` and `Masks` in `src/lib.rs`).

/// Number of bits per scalar `u64` block (`64`).
pub const BITS: usize = 64;

/// Number of bytes per scalar `u64` block (`8`).
pub const BYTES: usize = 8;

/// All-ones 64-bit mask constant.
pub const ALL_ONES_U64: u64 = 0xFFFFFFFFFFFFFFFF as u64;

/// Computes `(x / denominator, x % denominator)` in a single helper.
pub fn divRem(x: usize, denominator: usize) -> [2]usize {
    return [x / denominator, x % denominator];
}

/// **IndexRange** is implemented by range types representing `..`, `a..`, `..b`, `c..d`, or `c..=d`.
///
/// Mirrors Rust `fixedbitset::IndexRange`.
pub trait IndexRange {
    /// Start index (inclusive), or `null` if unbounded below (`..` / `..b`).
    pub fn rangeStart() -> usize?;
    /// End index (exclusive), or `null` if unbounded above (`..` / `a..`).
    pub fn rangeEnd() -> usize?;
}

/// Unbounded full range (`..`), covering `[0, len)`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct RangeFull {
    /// Zero-sized marker field.
    pub marker: u8,

    /// Constructs a new `RangeFull` (`..`).
    pub static fn full() -> RangeFull {
        return RangeFull { marker: 0 };
    }
}

impl IndexRange for RangeFull {
    pub fn rangeStart() -> usize? {
        return null;
    }
    pub fn rangeEnd() -> usize? {
        return null;
    }
}

/// Half-open range bounded only below (`start..`), covering `[start, len)`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct RangeFrom {
    /// Inclusive start index.
    pub start: usize,

    /// Constructs a `RangeFrom` starting at `start`.
    pub static fn from(start: usize) -> RangeFrom {
        return RangeFrom { start: start };
    }
}

impl IndexRange for RangeFrom {
    pub fn rangeStart() -> usize? {
        return _.start;
    }
    pub fn rangeEnd() -> usize? {
        return null;
    }
}

/// Half-open range bounded only above (`..end`), covering `[0, end)`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct RangeTo {
    /// Exclusive end index.
    pub end: usize,

    /// Constructs a `RangeTo` ending at `end` (exclusive).
    pub static fn to(end: usize) -> RangeTo {
        return RangeTo { end: end };
    }
}

impl IndexRange for RangeTo {
    pub fn rangeStart() -> usize? {
        return null;
    }
    pub fn rangeEnd() -> usize? {
        return _.end;
    }
}

/// Half-open range bounded on both ends (`start..end`), covering `[start, end)`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct RangeBounds {
    /// Inclusive start index.
    pub start: usize,
    /// Exclusive end index.
    pub end: usize,

    /// Constructs a `RangeBounds` for `[start, end)`.
    pub static fn between(start: usize, end: usize) -> RangeBounds {
        return RangeBounds { start: start, end: end };
    }

    /// Returns the number of elements in `[start, end)` (`0` if `start >= end`).
    pub fn len() -> usize {
        if (_.end <= _.start) {
            return 0;
        }
        return _.end - _.start;
    }

    /// Returns `true` if the range is empty (`start >= end`).
    pub fn isEmpty() -> bool {
        return _.start >= _.end;
    }
}

impl IndexRange for RangeBounds {
    pub fn rangeStart() -> usize? {
        return _.start;
    }
    pub fn rangeEnd() -> usize? {
        return _.end;
    }
}

/// Closed inclusive range (`start..=end`), covering `[start, end + 1)`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct RangeInclusive {
    /// Inclusive start index.
    pub start: usize,
    /// Inclusive end index.
    pub end: usize,

    /// Constructs a `RangeInclusive` for `[start, end]`.
    pub static fn between(start: usize, end: usize) -> RangeInclusive {
        return RangeInclusive { start: start, end: end };
    }
}

impl IndexRange for RangeInclusive {
    pub fn rangeStart() -> usize? {
        return _.start;
    }
    pub fn rangeEnd() -> usize? {
        return _.end + 1;
    }
}

/// A single `(block_index, bit_mask)` entry produced by [`Masks`].
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BlockMask {
    /// Index of the 64-bit word (`Block`) in the bitset backing array.
    pub block: usize,
    /// Bitmask selecting the bits within `block` covered by the range.
    pub mask: u64,
}

/// Iterator over `(block, mask)` pairs covering an arbitrary bit range `[start, end)`.
///
/// Mirrors Rust `fixedbitset::Masks` (`Iterator`, `FusedIterator`, `ExactSizeIterator`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Masks {
    /// Current (first remaining) block index.
    pub first_block: usize,
    /// Bitmask for `first_block`.
    pub first_mask: u64,
    /// Final block index.
    pub last_block: usize,
    /// Bitmask for `last_block`.
    pub last_mask: u64,

    /// Constructs a `Masks` iterator from explicit optional bounds clamped to `length`.
    pub static fn fromOptionalBounds(start_opt: usize?, end_opt: usize?, length: usize) -> Masks {
        const start = start_opt ?? (0 as usize);
        const raw_end = end_opt ?? length;
        const end = if (raw_end > length) { length } else { raw_end };
        if (start >= end) {
            return Masks {
                first_block: 1,
                first_mask: 0,
                last_block: 0,
                last_mask: 0,
            };
        }
        const first_block = start >> 6;
        const first_rem = start & 63;
        const last_block = end >> 6;
        const last_rem = end & 63;
        const f_mask: u64 = ALL_ONES_U64 << (first_rem as u6);
        // Equivalent to `MAX >> (BITS - last_rem)` with exact semantics when `last_rem == 0`.
        const l_mask: u64 = if (last_rem == 0) {
            0 as u64
        } else {
            (ALL_ONES_U64 >> (1 as u6)) >> ((BITS - last_rem - 1) as u6)
        };
        return Masks {
            first_block: first_block,
            first_mask: f_mask,
            last_block: last_block,
            last_mask: l_mask,
        };
    }

    /// Constructs a `Masks` iterator from an explicit `[start, end)` half-open range.
    pub static fn fromBounds(start: usize, end: usize, length: usize) -> Masks {
        return Masks.fromOptionalBounds(start, end, length);
    }

    /// Constructs a `Masks` iterator covering the entire bitset `[0, length)`.
    pub static fn full(length: usize) -> Masks {
        return Masks.fromOptionalBounds(null, null, length);
    }

    /// Advances the iterator and returns the next [`BlockMask`], or `null` when exhausted.
    pub fn next(*_) -> BlockMask? {
        if (_.first_block < _.last_block) {
            const res = BlockMask {
                block: _.first_block,
                mask: _.first_mask,
            };
            _.first_block += 1;
            _.first_mask = ALL_ONES_U64;
            return res;
        }
        if (_.first_block == _.last_block) {
            const mask = _.first_mask & _.last_mask;
            const blk = _.first_block;
            _.first_block += 1;
            if (mask == (0 as u64)) {
                return null;
            }
            return BlockMask { block: blk, mask: mask };
        }
        return null;
    }

    /// Returns the exact upper bound on remaining `(block, mask)` items (mirrors `ExactSizeIterator`).
    pub fn remainingBlocks() -> usize {
        if (_.first_block > _.last_block) {
            return 0;
        }
        return (_.last_block - _.first_block) + 1;
    }

    /// Returns `true` if no further blocks remain.
    pub fn isExhausted() -> bool {
        return _.first_block > _.last_block;
    }
}
