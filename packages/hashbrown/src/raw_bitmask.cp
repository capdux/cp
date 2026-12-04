// Source: crates.io/hashbrown (https://github.com/rust-lang/hashbrown)
// SwissTable control-byte Tag, H1/H2 hash splitting, BitMask, BitMaskIter,
// and quadratic triangular-number ProbeSeq migrated 1:1 from hashbrown 0.14.5
// (`src/raw/bitmask.rs` and `src/raw/mod.rs`).

/// Compile-time feature flag: enables raw SwissTable BitMask/Tag helpers.
pub const FEATURE_RAW: bool = true;

// ============================================================================
// SwissTable Control Byte Constants & H1 / H2 Hash Splitting (src/raw/mod.rs)
// ============================================================================

/// Control byte representing an empty bucket (`0b1111_1111`).
///
/// The high bit is 1 and the second-highest bit is 1.
pub const EMPTY: u8 = 0b1111_1111;

/// Control byte representing a deleted (tombstone) bucket (`0b1000_0000`).
///
/// The high bit is 1 and all lower bits are 0.
pub const DELETED: u8 = 0b1000_0000;

/// Mask for the 7-bit H2 hash tag stored in full control bytes (`0x7F`).
pub const H2_MASK: u8 = 0x7F;

/// High-bit mask distinguishing special (`EMPTY`/`DELETED`) bytes from full (`H2`) bytes.
pub const CTRL_SPECIAL_BIT: u8 = 0x80;

/// Checks whether a control byte represents a full bucket (high bit == 0).
pub fn isFull(ctrl: u8): bool {
    return (ctrl & 0x80) == 0;
}

/// Checks whether a special control byte (`EMPTY` or `DELETED`) is specifically `EMPTY`.
///
/// Precondition: `ctrl` must be either `EMPTY` (`0xFF`) or `DELETED` (`0x80`).
pub fn specialIsEmpty(ctrl: u8): bool {
    return (ctrl & 0x10) != 0;
}

/// Checks whether a control byte is `EMPTY` (`0xFF`).
pub fn isEmptyCtrl(ctrl: u8): bool {
    return ctrl == EMPTY;
}

/// Checks whether a control byte is `DELETED` (`0x80`).
pub fn isDeletedCtrl(ctrl: u8): bool {
    return ctrl == DELETED;
}

/// Primary hash function (`H1`): uses the lower bits of the 64-bit hash to select
/// the starting bucket index (masked by `bucket_mask`).
pub fn h1(hash: u64): usize {
    return hash as usize;
}

/// Secondary hash function (`H2`): extracts the top 7 bits of the 64-bit hash
/// as a SwissTable control tag in `0x00..=0x7F` (always has high bit 0).
pub fn h2(hash: u64): u8 {
    let top7 = hash >> 57;
    return (top7 & 0x7F) as u8;
}

// ============================================================================
// Tag (SwissTable Control Byte Wrapper)
// ============================================================================

/// Single control byte tag in a SwissTable control array.
///
/// Encodes three states:
/// - `Tag.EMPTY` (`0xFF`): empty bucket; probing may stop when an entire group contains EMPTY.
/// - `Tag.DELETED` (`0x80`): tombstone; slot can be reused for insertion, probing continues.
/// - `0x00..=0x7F`: full bucket holding the 7-bit H2 hash fingerprint.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Tag {
    /// Raw control byte value.
    pub byte: u8,

    /// Control tag representing an empty bucket.
    pub static fn empty(): Tag {
        return Tag { byte: EMPTY };
    }

    /// Control tag representing a deleted tombstone bucket.
    pub static fn deleted(): Tag {
        return Tag { byte: DELETED };
    }

    /// Constructs a full `Tag` from a 64-bit hash value using `h2(hash_val)`.
    pub static fn full(hash_val: u64): Tag {
        return Tag { byte: h2(hash_val) };
    }

    /// Constructs a `Tag` from a raw control byte.
    pub static fn fromByte(b: u8): Tag {
        return Tag { byte: b };
    }

    /// Returns `true` if this tag represents a full bucket (`0x00..=0x7F`).
    pub fn isFull(): bool {
        return (_.byte & 0x80) == 0;
    }

    /// Returns `true` if this tag is `EMPTY` (`0xFF`).
    pub fn isEmpty(): bool {
        return _.byte == EMPTY;
    }

    /// Returns `true` if this tag is `DELETED` (`0x80`).
    pub fn isDeleted(): bool {
        return _.byte == DELETED;
    }

    /// Returns `true` if this tag is either `EMPTY` or `DELETED` (high bit set).
    pub fn isSpecial(): bool {
        return (_.byte & 0x80) != 0;
    }

    /// Returns `true` if this special tag is `EMPTY` rather than `DELETED`.
    pub fn specialIsEmpty(): bool {
        return (_.byte & 0x10) != 0;
    }

    /// Converts a special tag to `EMPTY`, and a full tag to `DELETED`.
    /// Used during in-place rehash (`convert_special_to_empty_and_full_to_deleted`).
    pub fn convertSpecialToEmptyAndFullToDeleted(): Tag {
        if (_.isFull()) {
            return Tag.deleted();
        }
        return Tag.empty();
    }
}

// ============================================================================
// Bit-counting Helpers (portable SWAR trailing/leading zeros)
// ============================================================================

/// Counts trailing zero bits in a 64-bit unsigned integer (returns 64 if `x == 0`).
pub fn trailingZerosU64(x: u64): usize {
    if (x == 0) {
        return 64;
    }
    let mut_x = x;
    let count: usize = 0;
    if ((mut_x & 0x0000_0000_FFFF_FFFF) == 0) {
        count = count + 32;
        mut_x = mut_x >> 32;
    }
    if ((mut_x & 0x0000_0000_0000_FFFF) == 0) {
        count = count + 16;
        mut_x = mut_x >> 16;
    }
    if ((mut_x & 0x0000_0000_0000_00FF) == 0) {
        count = count + 8;
        mut_x = mut_x >> 8;
    }
    if ((mut_x & 0x0000_0000_0000_000F) == 0) {
        count = count + 4;
        mut_x = mut_x >> 4;
    }
    if ((mut_x & 0x0000_0000_0000_0003) == 0) {
        count = count + 2;
        mut_x = mut_x >> 2;
    }
    if ((mut_x & 0x0000_0000_0000_0001) == 0) {
        count = count + 1;
    }
    return count;
}

/// Counts leading zero bits in a 64-bit unsigned integer (returns 64 if `x == 0`).
pub fn leadingZerosU64(x: u64): usize {
    if (x == 0) {
        return 64;
    }
    let mut_x = x;
    let count: usize = 0;
    if ((mut_x & 0xFFFF_FFFF_0000_0000) == 0) {
        count = count + 32;
        mut_x = mut_x << 32;
    }
    if ((mut_x & 0xFFFF_0000_0000_0000) == 0) {
        count = count + 16;
        mut_x = mut_x << 16;
    }
    if ((mut_x & 0xFF00_0000_0000_0000) == 0) {
        count = count + 8;
        mut_x = mut_x << 8;
    }
    if ((mut_x & 0xF000_0000_0000_0000) == 0) {
        count = count + 4;
        mut_x = mut_x << 4;
    }
    if ((mut_x & 0xC000_0000_0000_0000) == 0) {
        count = count + 2;
        mut_x = mut_x << 2;
    }
    if ((mut_x & 0x8000_0000_0000_0000) == 0) {
        count = count + 1;
    }
    return count;
}

/// Counts trailing zero bits in a 16-bit unsigned integer (returns 16 if `x == 0`).
pub fn trailingZerosU16(x: u16): usize {
    if (x == 0) {
        return 16;
    }
    return trailingZerosU64(x as u64);
}

/// Counts leading zero bits in a 16-bit unsigned integer (returns 16 if `x == 0`).
pub fn leadingZerosU16(x: u16): usize {
    if (x == 0) {
        return 16;
    }
    return leadingZerosU64((x as u64) << 48);
}

/// Counts the number of set bits (popcount) in a 64-bit unsigned integer.
pub fn countOnesU64(x: u64): usize {
    let mut_x = x;
    let c: usize = 0;
    while (mut_x != 0) {
        mut_x = mut_x & (mut_x - 1);
        c = c + 1;
    }
    return c;
}

/// Counts the number of set bits (popcount) in a 16-bit unsigned integer.
pub fn countOnesU16(x: u16): usize {
    return countOnesU64(x as u64);
}

// ============================================================================
// Generic 64-bit Sparse BitMask (stride = 8, 8 elements per group)
// ============================================================================

/// Stride in bits between elements in the generic 64-bit `BitMask`.
pub const BITMASK_STRIDE: usize = 8;

/// Mask of all active high-bits in the generic 64-bit `BitMask`.
pub const BITMASK_MASK: u64 = 0x8080_8080_8080_8080;

/// Iteration mask applied before iterating over a generic 64-bit `BitMask`.
pub const BITMASK_ITER_MASK: u64 = 0xFFFF_FFFF_FFFF_FFFF;

/// A bit mask which contains the result of a `Match` operation on a `Group`
/// and allows iterating through matching lane indices.
///
/// Mirrors `hashbrown::raw::bitmask::BitMask` for the generic 64-bit word backend
/// (`BITMASK_STRIDE = 8`, 8 lanes per group, high bit of each byte represents a match).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BitMask {
    /// Raw 64-bit bitmask word.
    pub bits: u64,

    /// Constructs a `BitMask` from a raw 64-bit word.
    pub static fn new(bits: u64): BitMask {
        return BitMask { bits: bits };
    }

    /// Returns an empty `BitMask` with no bits set.
    pub static fn empty(): BitMask {
        return BitMask { bits: 0 };
    }

    /// Returns a new `BitMask` with all active lane bits inverted.
    pub fn invert(): BitMask {
        return BitMask { bits: _.bits ^ BITMASK_MASK };
    }

    /// Returns a new `BitMask` with the lowest set bit removed.
    pub fn removeLowestBit(): BitMask {
        if (_.bits == 0) {
            return BitMask { bits: 0 };
        }
        return BitMask { bits: _.bits & (_.bits - 1) };
    }

    /// Returns whether the `BitMask` has at least one set bit.
    pub fn anyBitSet(): bool {
        return _.bits != 0;
    }

    /// Returns the index of the first (lowest) set bit in the `BitMask`, if any.
    pub fn lowestSetBit(): usize? {
        if (_.bits == 0) {
            return null;
        }
        return trailingZerosU64(_.bits) / BITMASK_STRIDE;
    }

    /// Returns the index of the first set bit without checking for zero.
    pub fn lowestSetBitNonzero(): usize {
        return trailingZerosU64(_.bits) / BITMASK_STRIDE;
    }

    /// Returns the number of trailing zero lanes in the `BitMask`.
    pub fn trailingZeros(): usize {
        return trailingZerosU64(_.bits) / BITMASK_STRIDE;
    }

    /// Returns the number of leading zero lanes in the `BitMask`.
    pub fn leadingZeros(): usize {
        return leadingZerosU64(_.bits) / BITMASK_STRIDE;
    }

    /// Returns the number of matching lanes in the `BitMask`.
    pub fn countMatches(): usize {
        return countOnesU64(_.bits & BITMASK_MASK);
    }

    /// Converts this `BitMask` into a `BitMaskIter` yielding each set lane index.
    pub fn intoIter(): BitMaskIter {
        return BitMaskIter {
            mask: BitMask { bits: _.bits & BITMASK_ITER_MASK },
        };
    }
}

/// Iterator over the contents of a `BitMask`, returning the lane indices of set bits.
///
/// Mirrors `hashbrown::raw::bitmask::BitMaskIter`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BitMaskIter {
    /// Remaining unvisited bitmask.
    pub mask: BitMask,

    /// Flips the bit in the mask for the entry at the given lane `index`.
    /// Returns the bit's previous state (`true` if it was set).
    @cfg(FEATURE_RAW)
    pub fn flip(*_, index: usize): bool {
        let shift = (index * BITMASK_STRIDE + BITMASK_STRIDE - 1) as u64;
        let bit_mask: u64 = (1 as u64) << shift;
        _.mask.bits = _.mask.bits ^ bit_mask;
        return (_.mask.bits & bit_mask) == 0;
    }

    /// Advances the iterator and returns the next set lane index, or `null`.
    pub fn next(*_): usize? {
        let bit = _.mask.lowestSetBit();
        if (bit == null) {
            return null;
        }
        _.mask = _.mask.removeLowestBit();
        return bit;
    }

    /// Returns `true` if there are remaining set bits to yield.
    pub fn hasNext(): bool {
        return _.mask.anyBitSet();
    }

    /// Returns the number of remaining set lane indices.
    pub fn remaining(): usize {
        return _.mask.countMatches();
    }
}

// ============================================================================
// Dense 16-bit SSE2 BitMask (stride = 1, 16 elements per group)
// ============================================================================

/// Stride in bits for the 16-lane SSE2 `BitMask16`.
pub const BITMASK16_STRIDE: usize = 1;

/// Mask of all 16 lanes in `BitMask16`.
pub const BITMASK16_MASK: u16 = 0xFFFF;

/// Dense 16-bit mask used by the 16-byte SSE2 `GroupSse2` implementation
/// (`src/raw/sse2.rs`, `BITMASK_STRIDE = 1`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BitMask16 {
    /// Raw 16-bit mask word (bit `i` corresponds to lane `i` in `0..16`).
    pub bits: u16,

    /// Constructs a `BitMask16` from a raw `u16`.
    pub static fn new(bits: u16): BitMask16 {
        return BitMask16 { bits: bits };
    }

    /// Returns an empty `BitMask16`.
    pub static fn empty(): BitMask16 {
        return BitMask16 { bits: 0 };
    }

    /// Inverts all 16 lane bits.
    pub fn invert(): BitMask16 {
        return BitMask16 { bits: _.bits ^ BITMASK16_MASK };
    }

    /// Removes the lowest set bit.
    pub fn removeLowestBit(): BitMask16 {
        if (_.bits == 0) {
            return BitMask16 { bits: 0 };
        }
        return BitMask16 { bits: _.bits & (_.bits - 1) };
    }

    /// Returns `true` if any bit is set.
    pub fn anyBitSet(): bool {
        return _.bits != 0;
    }

    /// Returns the lowest set bit index (`0..16`), or `null`.
    pub fn lowestSetBit(): usize? {
        if (_.bits == 0) {
            return null;
        }
        return trailingZerosU16(_.bits);
    }

    /// Returns the number of trailing zero bits.
    pub fn trailingZeros(): usize {
        return trailingZerosU16(_.bits);
    }

    /// Returns the number of leading zero bits.
    pub fn leadingZeros(): usize {
        return leadingZerosU16(_.bits);
    }

    /// Returns the number of set bits.
    pub fn countMatches(): usize {
        return countOnesU16(_.bits);
    }

    /// Converts into a `BitMask16Iter`.
    pub fn intoIter(): BitMask16Iter {
        return BitMask16Iter { mask: _ };
    }
}

/// Iterator over a dense 16-bit `BitMask16`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BitMask16Iter {
    /// Remaining unvisited 16-bit mask.
    pub mask: BitMask16,

    /// Flips bit `index` (`0..16`), returning its previous state.
    pub fn flip(*_, index: usize): bool {
        let bit_mask: u16 = ((1 as u32) << (index as u32)) as u16;
        _.mask.bits = _.mask.bits ^ bit_mask;
        return (_.mask.bits & bit_mask) == 0;
    }

    /// Yields the next set lane index in `0..16`, or `null`.
    pub fn next(*_): usize? {
        let bit = _.mask.lowestSetBit();
        if (bit == null) {
            return null;
        }
        _.mask = _.mask.removeLowestBit();
        return bit;
    }

    /// Returns `true` if more lanes remain.
    pub fn hasNext(): bool {
        return _.mask.anyBitSet();
    }
}

// ============================================================================
// ProbeSeq (Quadratic Triangular-Number Probing, src/raw/mod.rs)
// ============================================================================

/// Default SwissTable group width (8 bytes for portable 64-bit SWAR `Group`).
pub const GROUP_WIDTH: usize = 8;

/// Probe sequence based on triangular numbers, which is guaranteed (since our
/// table size is a power of two) to visit every group of elements exactly once.
///
/// A triangular probe has us jump by 1 more group every time. So first we
/// jump by 1 group (meaning we just continue our linear scan), then 2 groups
/// (skipping over 1 group), then 3 groups (skipping over 2 groups), and so on.
///
/// Proof that the probe will visit every group in the table:
/// See `hashbrown/src/raw/mod.rs` (`ProbeSeq`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ProbeSeq {
    /// Current bucket offset within `0..=bucket_mask`.
    pub pos: usize,
    /// Current triangular step stride (multiples of `Group.WIDTH`).
    pub stride: usize,
    /// Group width used for this probe sequence (default `GROUP_WIDTH = 8`).
    pub group_width: usize,

    /// Initializes a new `ProbeSeq` starting at `h1(hash_val) & bucket_mask`.
    pub static fn start(hash_val: u64, bucket_mask: usize): ProbeSeq {
        return ProbeSeq {
            pos: h1(hash_val) & bucket_mask,
            stride: 0,
            group_width: GROUP_WIDTH,
        };
    }

    /// Initializes a new `ProbeSeq` with an explicit group width (e.g. 8 or 16).
    pub static fn startWithWidth(hash_val: u64, bucket_mask: usize, width: usize): ProbeSeq {
        return ProbeSeq {
            pos: h1(hash_val) & bucket_mask,
            stride: 0,
            group_width: width,
        };
    }

    /// Advances the probe sequence to the next group using triangular probing:
    /// `stride += group_width; pos = (pos + stride) & bucket_mask;`.
    pub fn moveNext(*_, bucket_mask: usize) {
        _.stride = _.stride + _.group_width;
        _.pos = (_.pos + _.stride) & bucket_mask;
    }

    /// Returns the current bucket index in `0..=bucket_mask`.
    pub fn currentPos(): usize {
        return _.pos;
    }

    /// Returns the bucket index for a lane `bit` within the current group.
    pub fn bucketAt(bit: usize, bucket_mask: usize): usize {
        return (_.pos + bit) & bucket_mask;
    }
}
