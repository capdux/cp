// Source: crates.io/fixedbitset (https://github.com/petgraph/fixedbitset)
// @cap/bitset — Zero-allocation fixed-size bitsets (`BitSet256` / `BitSet1024`) + dynamic `FixedBitSet`
// 1:1 parity with Rust `fixedbitset` v0.5.9:
// - `FixedBitSet` dynamic SIMD-aligned bitset (`src/fixed_bitset.cp`)
// - `SimdBlock` 256-bit `@Vector(4, u64)` backing store (`src/block.cp`)
// - `IndexRange` trait, `RangeFull`/`RangeFrom`/`RangeTo`/`RangeBounds`/`RangeInclusive`, `Masks` (`src/range.cp`)
// - Lazy double-ended iterators `Ones`, `Zeroes`, `Difference`, `Intersection`, `Union`, `SymmetricDifference`, `IntoOnes` (`src/iter.cp`)
// - Zero-allocation stack-inline `BitSet256` and `BitSet1024` (100% backwards-compatible with existing API).

import { ALL_ONES_U64, BITS } from "./range.cp";
import {
    BIT_MASK_LUT,
    popcount64,
    ctz64,
    clz64,
    setRangeWords,
    clearRangeWords,
    toggleRangeWords,
    countOnesRangeWords,
    containsAllRangeWords,
    containsAnyRangeWords,
} from "./block.cp";
import { Ones, Zeroes } from "./iter.cp";
import { BitSetFormat } from "./fixed_bitset.cp";

pub type BitVec4u64 = @Vector(4, u64);

/// Zero-allocation stack-inline 256-bit fixed bitset backed by 4 `u64` words (`@Vector(4, u64)`).
///
/// Accelerated with single-instruction 256-bit SIMD set algebra (`unionWith`, `intersectWith`,
/// `differenceWith`, `symmetricDiffWith`, `isSubsetOf`, `isDisjoint`, `equals`, `isEmpty`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BitSet256 {
    /// Four 64-bit words storing bits `0..256`.
    pub words: [4]u64,

    /// Creates a new all-zero `BitSet256`.
    pub static fn init() -> BitSet256 {
        const z: BitVec4u64 = @splat(0 as u64);
        return BitSet256 { words: z };
    }

    /// Creates a new all-ones `BitSet256` (all 256 bits set).
    pub static fn full() -> BitSet256 {
        const ones: BitVec4u64 = @splat(ALL_ONES_U64);
        return BitSet256 { words: ones };
    }

    /// Returns the fixed bit capacity (`256`).
    pub fn len() -> usize {
        return 256 as usize;
    }

    /// Clears all 256 bits to `0`.
    pub fn clear(*_) {
        const z: BitVec4u64 = @splat(0 as u64);
        _.words = z;
    }

    /// Returns `true` if `bit` is set (`false` for `bit >= 256`).
    pub fn contains(bit: usize) -> bool {
        if (bit >= 256) {
            return false;
        }
        return (_.words[bit >> 6] & BIT_MASK_LUT[bit & 63]) != (0 as u64);
    }

    /// Sets `bit` and returns `true` if it was previously unset (`false` if already set or out of bounds).
    pub fn insert(*_, bit: usize) -> bool {
        if (bit >= 256) {
            return false;
        }
        const wi = bit >> 6;
        const mask = BIT_MASK_LUT[bit & 63];
        const already = (_.words[wi] & mask) != (0 as u64);
        _.words[wi] = _.words[wi] | mask;
        return !already;
    }

    /// Enables `bit` and returns its previous boolean value (mirrors `FixedBitSet::put`).
    pub fn put(*_, bit: usize) -> bool {
        if (bit >= 256) {
            return false;
        }
        const wi = bit >> 6;
        const mask = BIT_MASK_LUT[bit & 63];
        const prev = (_.words[wi] & mask) != (0 as u64);
        _.words[wi] = _.words[wi] | mask;
        return prev;
    }

    /// Sets `bit` to `enabled` (no-op if `bit >= 256`).
    pub fn set(*_, bit: usize, enabled: bool) {
        if (bit >= 256) {
            return;
        }
        const wi = bit >> 6;
        const mask = BIT_MASK_LUT[bit & 63];
        if (enabled) {
            _.words[wi] = _.words[wi] | mask;
        } else {
            _.words[wi] = _.words[wi] & (~mask);
        }
    }

    /// Copies the boolean value of bit `src_bit` into bit `to`.
    pub fn copyBit(*_, src_bit: usize, to: usize) {
        if (to >= 256) {
            return;
        }
        _.set(to, _.contains(src_bit));
    }

    /// Clears `bit` and returns `true` if it was previously set.
    pub fn remove(*_, bit: usize) -> bool {
        if (bit >= 256) {
            return false;
        }
        const wi = bit >> 6;
        const mask = BIT_MASK_LUT[bit & 63];
        const present = (_.words[wi] & mask) != (0 as u64);
        if (present) {
            _.words[wi] = _.words[wi] ^ mask;
        }
        return present;
    }

    /// Inverts the state of `bit`.
    pub fn toggle(*_, bit: usize) {
        if (bit >= 256) {
            return;
        }
        const wi = bit >> 6;
        _.words[wi] = _.words[wi] ^ BIT_MASK_LUT[bit & 63];
    }

    /// Bulk-sets all bits in `[start, min(end, 256))`.
    pub fn setRange(*_, start: usize, end: usize) {
        const hi = if (end > 256) { 256 as usize } else { end };
        setRangeWords(_.words[0..4], start, hi);
    }

    /// Bulk-clears all bits in `[start, min(end, 256))`.
    pub fn clearRange(*_, start: usize, end: usize) {
        const hi = if (end > 256) { 256 as usize } else { end };
        clearRangeWords(_.words[0..4], start, hi);
    }

    /// Bulk-toggles all bits in `[start, min(end, 256))`.
    pub fn toggleRange(*_, start: usize, end: usize) {
        const hi = if (end > 256) { 256 as usize } else { end };
        toggleRangeWords(_.words[0..4], start, hi);
    }

    /// Counts total set (`1`) bits across all 256 bits.
    pub fn countOnes() -> usize {
        return popcount64(_.words[0]) + popcount64(_.words[1]) + popcount64(_.words[2]) + popcount64(_.words[3]);
    }

    /// Counts total unset (`0`) bits across all 256 bits.
    pub fn countZeroes() -> usize {
        return 256 - _.countOnes();
    }

    /// Counts set (`1`) bits in `[start, min(end, 256))`.
    pub fn countOnesInRange(start: usize, end: usize) -> usize {
        const hi = if (end > 256) { 256 as usize } else { end };
        return countOnesRangeWords(_.words[0..4], start, hi);
    }

    /// Returns `true` if every bit in `[start, min(end, 256))` is set.
    pub fn containsAllInRange(start: usize, end: usize) -> bool {
        const hi = if (end > 256) { 256 as usize } else { end };
        return containsAllRangeWords(_.words[0..4], start, hi);
    }

    /// Returns `true` if at least one bit in `[start, min(end, 256))` is set.
    pub fn containsAnyInRange(start: usize, end: usize) -> bool {
        const hi = if (end > 256) { 256 as usize } else { end };
        return containsAnyRangeWords(_.words[0..4], start, hi);
    }

    /// Returns `true` if all 256 bits are `0`.
    pub fn isEmpty() -> bool {
        const v: BitVec4u64 = _.words;
        return @reduce(.Or, v) == (0 as u64);
    }

    /// Alias matching `FixedBitSet::is_clear`.
    pub fn isClear() -> bool {
        return _.isEmpty();
    }

    /// Returns `true` if all 256 bits are `1`.
    pub fn isFull() -> bool {
        const v: BitVec4u64 = _.words;
        return @reduce(.And, v) == ALL_ONES_U64;
    }

    /// Returns the lowest set bit index, or `null` if empty.
    pub fn firstOne() -> usize? {
        return _.nextOne(0 as usize);
    }

    /// Alias matching `FixedBitSet::minimum`.
    pub fn minimum() -> usize? {
        return _.firstOne();
    }

    /// Returns the highest set bit index, or `null` if empty (`FixedBitSet::maximum`).
    pub fn maximum() -> usize? {
        let i: usize = 4;
        while (i > 0) {
            i -= 1;
            if (_.words[i] != (0 as u64)) {
                return (i << 6) + (BITS - 1 - clz64(_.words[i]));
            }
        }
        return null;
    }

    /// Returns the lowest set bit index `>= from_bit`, or `null` if none exists.
    pub fn nextOne(from_bit: usize) -> usize? {
        if (from_bit >= 256) {
            return null;
        }
        let wi = from_bit >> 6;
        const bi = from_bit & 63;
        if (bi > 0) {
            const shifted = _.words[wi] >> (bi as u6);
            if (shifted != (0 as u64)) {
                return (wi << 6) + bi + ctz64(shifted);
            }
            wi += 1;
        }
        while (wi < 4) {
            if (_.words[wi] != (0 as u64)) {
                return (wi << 6) + ctz64(_.words[wi]);
            }
            wi += 1;
        }
        return null;
    }

    /// In-place SIMD union (`self |= other`).
    pub fn unionWith(*_, other: BitSet256) {
        const va: BitVec4u64 = _.words;
        const vb: BitVec4u64 = other.words;
        _.words = va | vb;
    }

    /// In-place SIMD intersection (`self &= other`).
    pub fn intersectWith(*_, other: BitSet256) {
        const va: BitVec4u64 = _.words;
        const vb: BitVec4u64 = other.words;
        _.words = va & vb;
    }

    /// In-place SIMD difference (`self &= !other`).
    pub fn differenceWith(*_, other: BitSet256) {
        const va: BitVec4u64 = _.words;
        const vb: BitVec4u64 = other.words;
        _.words = va & (va ^ vb);
    }

    /// In-place SIMD symmetric difference (`self ^= other`).
    pub fn symmetricDiffWith(*_, other: BitSet256) {
        const va: BitVec4u64 = _.words;
        const vb: BitVec4u64 = other.words;
        _.words = va ^ vb;
    }

    /// Computes `|self ∪ other|` without mutating.
    pub fn unionCount(other: BitSet256) -> usize {
        return popcount64(_.words[0] | other.words[0])
            + popcount64(_.words[1] | other.words[1])
            + popcount64(_.words[2] | other.words[2])
            + popcount64(_.words[3] | other.words[3]);
    }

    /// Computes `|self ∩ other|` without mutating.
    pub fn intersectionCount(other: BitSet256) -> usize {
        return popcount64(_.words[0] & other.words[0])
            + popcount64(_.words[1] & other.words[1])
            + popcount64(_.words[2] & other.words[2])
            + popcount64(_.words[3] & other.words[3]);
    }

    /// Computes `|self \ other|` without mutating.
    pub fn differenceCount(other: BitSet256) -> usize {
        return popcount64(_.words[0] & (~other.words[0]))
            + popcount64(_.words[1] & (~other.words[1]))
            + popcount64(_.words[2] & (~other.words[2]))
            + popcount64(_.words[3] & (~other.words[3]));
    }

    /// Computes `|self Δ other|` without mutating.
    pub fn symmetricDifferenceCount(other: BitSet256) -> usize {
        return popcount64(_.words[0] ^ other.words[0])
            + popcount64(_.words[1] ^ other.words[1])
            + popcount64(_.words[2] ^ other.words[2])
            + popcount64(_.words[3] ^ other.words[3]);
    }

    /// Returns `true` if `self` is a subset of `other`.
    pub fn isSubsetOf(other: BitSet256) -> bool {
        const va: BitVec4u64 = _.words;
        const vb: BitVec4u64 = other.words;
        return @reduce(.Or, va & (va ^ vb)) == (0 as u64);
    }

    /// Returns `true` if `self` is a superset of `other`.
    pub fn isSupersetOf(other: BitSet256) -> bool {
        return other.isSubsetOf(BitSet256 { words: _.words });
    }

    /// Returns `true` if `self` and `other` share no set bits.
    pub fn isDisjoint(other: BitSet256) -> bool {
        const va: BitVec4u64 = _.words;
        const vb: BitVec4u64 = other.words;
        return @reduce(.Or, va & vb) == (0 as u64);
    }

    /// Fast SIMD equality check.
    pub fn equals(other: BitSet256) -> bool {
        const va: BitVec4u64 = _.words;
        const vb: BitVec4u64 = other.words;
        return @reduce(.Or, va ^ vb) == (0 as u64);
    }
}

impl BitSetFormat for BitSet256 {
    pub fn formatBinaryInto(alternate: bool, out: []u8) -> usize {
        let pos: usize = 0;
        if (alternate) {
            if (pos < out.len) { out[pos] = '0' as u8; pos += 1; }
            if (pos < out.len) { out[pos] = 'b' as u8; pos += 1; }
        }
        let i: usize = 0;
        while (i < 256 && pos < out.len) {
            out[pos] = if (_.contains(i)) { '1' as u8 } else { '0' as u8 };
            pos += 1;
            i += 1;
        }
        return pos;
    }
}

/// Zero-allocation stack-inline 1024-bit fixed bitset backed by 16 `u64` words (4 x 256-bit SIMD lanes).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BitSet1024 {
    /// Sixteen 64-bit words storing bits `0..1024`.
    pub words: [16]u64,

    /// Creates a new all-zero `BitSet1024`.
    pub static fn init() -> BitSet1024 {
        let w: [16]u64 = undefined;
        const zv: BitVec4u64 = @splat(0 as u64);
        const z: [4]u64 = zv;
        let i: usize = 0;
        while (i < 16) {
            @memcpy(w[i .. i + 4], z[0..4]);
            i += 4;
        }
        return BitSet1024 { words: w };
    }

    /// Creates a new all-ones `BitSet1024` (all 1024 bits set).
    pub static fn full() -> BitSet1024 {
        let w: [16]u64 = undefined;
        const ones_v: BitVec4u64 = @splat(ALL_ONES_U64);
        const ones: [4]u64 = ones_v;
        let i: usize = 0;
        while (i < 16) {
            @memcpy(w[i .. i + 4], ones[0..4]);
            i += 4;
        }
        return BitSet1024 { words: w };
    }

    /// Returns the fixed bit capacity (`1024`).
    pub fn len() -> usize {
        return 1024 as usize;
    }

    /// Clears all 1024 bits to `0`.
    pub fn clear(*_) {
        const zv: BitVec4u64 = @splat(0 as u64);
        const z: [4]u64 = zv;
        let i: usize = 0;
        while (i < 16) {
            @memcpy(_.words[i .. i + 4], z[0..4]);
            i += 4;
        }
    }

    /// Returns `true` if `bit` is set (`false` for `bit >= 1024`).
    pub fn contains(bit: usize) -> bool {
        if (bit >= 1024) {
            return false;
        }
        return (_.words[bit >> 6] & BIT_MASK_LUT[bit & 63]) != (0 as u64);
    }

    /// Sets `bit` and returns `true` if it was previously unset.
    pub fn insert(*_, bit: usize) -> bool {
        if (bit >= 1024) {
            return false;
        }
        const wi = bit >> 6;
        const mask = BIT_MASK_LUT[bit & 63];
        const already = (_.words[wi] & mask) != (0 as u64);
        _.words[wi] = _.words[wi] | mask;
        return !already;
    }

    /// Enables `bit` and returns its previous boolean value (mirrors `FixedBitSet::put`).
    pub fn put(*_, bit: usize) -> bool {
        if (bit >= 1024) {
            return false;
        }
        const wi = bit >> 6;
        const mask = BIT_MASK_LUT[bit & 63];
        const prev = (_.words[wi] & mask) != (0 as u64);
        _.words[wi] = _.words[wi] | mask;
        return prev;
    }

    /// Sets `bit` to `enabled` (no-op if `bit >= 1024`).
    pub fn set(*_, bit: usize, enabled: bool) {
        if (bit >= 1024) {
            return;
        }
        const wi = bit >> 6;
        const mask = BIT_MASK_LUT[bit & 63];
        if (enabled) {
            _.words[wi] = _.words[wi] | mask;
        } else {
            _.words[wi] = _.words[wi] & (~mask);
        }
    }

    /// Copies the boolean value of bit `src_bit` into bit `to`.
    pub fn copyBit(*_, src_bit: usize, to: usize) {
        if (to >= 1024) {
            return;
        }
        _.set(to, _.contains(src_bit));
    }

    /// Clears `bit` and returns `true` if it was previously set.
    pub fn remove(*_, bit: usize) -> bool {
        if (bit >= 1024) {
            return false;
        }
        const wi = bit >> 6;
        const mask = BIT_MASK_LUT[bit & 63];
        const present = (_.words[wi] & mask) != (0 as u64);
        if (present) {
            _.words[wi] = _.words[wi] ^ mask;
        }
        return present;
    }

    /// Inverts the state of `bit`.
    pub fn toggle(*_, bit: usize) {
        if (bit >= 1024) {
            return;
        }
        const wi = bit >> 6;
        _.words[wi] = _.words[wi] ^ BIT_MASK_LUT[bit & 63];
    }

    /// Bulk-sets all bits in `[start, min(end, 1024))`.
    pub fn setRange(*_, start: usize, end: usize) {
        const hi = if (end > 1024) { 1024 as usize } else { end };
        setRangeWords(_.words[0..16], start, hi);
    }

    /// Bulk-clears all bits in `[start, min(end, 1024))`.
    pub fn clearRange(*_, start: usize, end: usize) {
        const hi = if (end > 1024) { 1024 as usize } else { end };
        clearRangeWords(_.words[0..16], start, hi);
    }

    /// Bulk-toggles all bits in `[start, min(end, 1024))`.
    pub fn toggleRange(*_, start: usize, end: usize) {
        const hi = if (end > 1024) { 1024 as usize } else { end };
        toggleRangeWords(_.words[0..16], start, hi);
    }

    /// Counts total set (`1`) bits across all 1024 bits.
    pub fn countOnes() -> usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < 16) {
            total += popcount64(_.words[i]);
            i += 1;
        }
        return total;
    }

    /// Counts total unset (`0`) bits across all 1024 bits.
    pub fn countZeroes() -> usize {
        return 1024 - _.countOnes();
    }

    /// Counts set (`1`) bits in `[start, min(end, 1024))`.
    pub fn countOnesInRange(start: usize, end: usize) -> usize {
        const hi = if (end > 1024) { 1024 as usize } else { end };
        return countOnesRangeWords(_.words[0..16], start, hi);
    }

    /// Returns `true` if every bit in `[start, min(end, 1024))` is set.
    pub fn containsAllInRange(start: usize, end: usize) -> bool {
        const hi = if (end > 1024) { 1024 as usize } else { end };
        return containsAllRangeWords(_.words[0..16], start, hi);
    }

    /// Returns `true` if at least one bit in `[start, min(end, 1024))` is set.
    pub fn containsAnyInRange(start: usize, end: usize) -> bool {
        const hi = if (end > 1024) { 1024 as usize } else { end };
        return containsAnyRangeWords(_.words[0..16], start, hi);
    }

    /// Returns `true` if all 1024 bits are `0`.
    pub fn isEmpty() -> bool {
        const v0: BitVec4u64 = _.words[0..4][0..4].*;
        const v1: BitVec4u64 = _.words[4..8][0..4].*;
        const v2: BitVec4u64 = _.words[8..12][0..4].*;
        const v3: BitVec4u64 = _.words[12..16][0..4].*;
        return @reduce(.Or, (v0 | v1) | (v2 | v3)) == (0 as u64);
    }

    /// Alias matching `FixedBitSet::is_clear`.
    pub fn isClear() -> bool {
        return _.isEmpty();
    }

    /// Returns `true` if all 1024 bits are `1`.
    pub fn isFull() -> bool {
        const v0: BitVec4u64 = _.words[0..4][0..4].*;
        const v1: BitVec4u64 = _.words[4..8][0..4].*;
        const v2: BitVec4u64 = _.words[8..12][0..4].*;
        const v3: BitVec4u64 = _.words[12..16][0..4].*;
        return @reduce(.And, (v0 & v1) & (v2 & v3)) == ALL_ONES_U64;
    }

    /// Returns the lowest set bit index, or `null` if empty.
    pub fn firstOne() -> usize? {
        return _.nextOne(0 as usize);
    }

    /// Alias matching `FixedBitSet::minimum`.
    pub fn minimum() -> usize? {
        return _.firstOne();
    }

    /// Returns the highest set bit index, or `null` if empty (`FixedBitSet::maximum`).
    pub fn maximum() -> usize? {
        let i: usize = 16;
        while (i > 0) {
            i -= 1;
            if (_.words[i] != (0 as u64)) {
                return (i << 6) + (BITS - 1 - clz64(_.words[i]));
            }
        }
        return null;
    }

    /// Returns the lowest set bit index `>= from_bit`, or `null` if none exists.
    pub fn nextOne(from_bit: usize) -> usize? {
        if (from_bit >= 1024) {
            return null;
        }
        let wi = from_bit >> 6;
        const bi = from_bit & 63;
        if (bi > 0) {
            const shifted = _.words[wi] >> (bi as u6);
            if (shifted != (0 as u64)) {
                return (wi << 6) + bi + ctz64(shifted);
            }
            wi += 1;
        }
        while (wi < 16) {
            if (_.words[wi] != (0 as u64)) {
                return (wi << 6) + ctz64(_.words[wi]);
            }
            wi += 1;
        }
        return null;
    }

    /// In-place SIMD union (`self |= other`).
    pub fn unionWith(*_, other: BitSet1024) {
        let i: usize = 0;
        while (i < 16) {
            const va: BitVec4u64 = _.words[i .. i + 4][0..4].*;
            const vb: BitVec4u64 = other.words[i .. i + 4][0..4].*;
            const out: [4]u64 = va | vb;
            @memcpy(_.words[i .. i + 4], out[0..4]);
            i += 4;
        }
    }

    /// In-place SIMD intersection (`self &= other`).
    pub fn intersectWith(*_, other: BitSet1024) {
        let i: usize = 0;
        while (i < 16) {
            const va: BitVec4u64 = _.words[i .. i + 4][0..4].*;
            const vb: BitVec4u64 = other.words[i .. i + 4][0..4].*;
            const out: [4]u64 = va & vb;
            @memcpy(_.words[i .. i + 4], out[0..4]);
            i += 4;
        }
    }

    /// In-place SIMD difference (`self &= !other`).
    pub fn differenceWith(*_, other: BitSet1024) {
        let i: usize = 0;
        while (i < 16) {
            const va: BitVec4u64 = _.words[i .. i + 4][0..4].*;
            const vb: BitVec4u64 = other.words[i .. i + 4][0..4].*;
            const out: [4]u64 = va & (va ^ vb);
            @memcpy(_.words[i .. i + 4], out[0..4]);
            i += 4;
        }
    }

    /// In-place SIMD symmetric difference (`self ^= other`).
    pub fn symmetricDiffWith(*_, other: BitSet1024) {
        let i: usize = 0;
        while (i < 16) {
            const va: BitVec4u64 = _.words[i .. i + 4][0..4].*;
            const vb: BitVec4u64 = other.words[i .. i + 4][0..4].*;
            const out: [4]u64 = va ^ vb;
            @memcpy(_.words[i .. i + 4], out[0..4]);
            i += 4;
        }
    }

    /// Computes `|self ∪ other|` without mutating.
    pub fn unionCount(other: BitSet1024) -> usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < 16) {
            total += popcount64(_.words[i] | other.words[i]);
            i += 1;
        }
        return total;
    }

    /// Computes `|self ∩ other|` without mutating.
    pub fn intersectionCount(other: BitSet1024) -> usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < 16) {
            total += popcount64(_.words[i] & other.words[i]);
            i += 1;
        }
        return total;
    }

    /// Computes `|self \ other|` without mutating.
    pub fn differenceCount(other: BitSet1024) -> usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < 16) {
            total += popcount64(_.words[i] & (~other.words[i]));
            i += 1;
        }
        return total;
    }

    /// Computes `|self Δ other|` without mutating.
    pub fn symmetricDifferenceCount(other: BitSet1024) -> usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < 16) {
            total += popcount64(_.words[i] ^ other.words[i]);
            i += 1;
        }
        return total;
    }

    /// Returns `true` if `self` is a subset of `other`.
    pub fn isSubsetOf(other: BitSet1024) -> bool {
        let acc: BitVec4u64 = @splat(0 as u64);
        let i: usize = 0;
        while (i < 16) {
            const va: BitVec4u64 = _.words[i .. i + 4][0..4].*;
            const vb: BitVec4u64 = other.words[i .. i + 4][0..4].*;
            acc = acc | (va & (va ^ vb));
            i += 4;
        }
        return @reduce(.Or, acc) == (0 as u64);
    }

    /// Returns `true` if `self` is a superset of `other`.
    pub fn isSupersetOf(other: BitSet1024) -> bool {
        return other.isSubsetOf(BitSet1024 { words: _.words });
    }

    /// Returns `true` if `self` and `other` share no set bits.
    pub fn isDisjoint(other: BitSet1024) -> bool {
        let acc: BitVec4u64 = @splat(0 as u64);
        let i: usize = 0;
        while (i < 16) {
            const va: BitVec4u64 = _.words[i .. i + 4][0..4].*;
            const vb: BitVec4u64 = other.words[i .. i + 4][0..4].*;
            acc = acc | (va & vb);
            i += 4;
        }
        return @reduce(.Or, acc) == (0 as u64);
    }

    /// Fast SIMD equality check.
    pub fn equals(other: BitSet1024) -> bool {
        let acc: BitVec4u64 = @splat(0 as u64);
        let i: usize = 0;
        while (i < 16) {
            const va: BitVec4u64 = _.words[i .. i + 4][0..4].*;
            const vb: BitVec4u64 = other.words[i .. i + 4][0..4].*;
            acc = acc | (va ^ vb);
            i += 4;
        }
        return @reduce(.Or, acc) == (0 as u64);
    }
}

impl BitSetFormat for BitSet1024 {
    pub fn formatBinaryInto(alternate: bool, out: []u8) -> usize {
        let pos: usize = 0;
        if (alternate) {
            if (pos < out.len) { out[pos] = '0' as u8; pos += 1; }
            if (pos < out.len) { out[pos] = 'b' as u8; pos += 1; }
        }
        let i: usize = 0;
        while (i < 1024 && pos < out.len) {
            out[pos] = if (_.contains(i)) { '1' as u8 } else { '0' as u8 };
            pos += 1;
            i += 1;
        }
        return pos;
    }
}

export {
    BITS,
    BYTES,
    ALL_ONES_U64,
    divRem,
    IndexRange,
    RangeFull,
    RangeFrom,
    RangeTo,
    RangeBounds,
    RangeInclusive,
    BlockMask,
    Masks,
} from "./range.cp";

export {
    Block,
    SIMD_U64_COUNT,
    SIMD_BLOCK_BITS,
    BIT_MASK_LUT,
    POPCOUNT8_LUT,
    popcount64,
    ctz64,
    clz64,
    setRangeWords,
    clearRangeWords,
    toggleRangeWords,
    countOnesRangeWords,
    containsAllRangeWords,
    containsAnyRangeWords,
    SimdBlock,
    SIMD_BACKEND_NAME,
    SIMD_BACKEND_BITS,
} from "./block.cp";

export {
    BitIterator,
    DoubleEndedBitIterator,
    lastPositiveBitAndUnset,
    firstPositiveBitAndUnset,
    Ones,
    Zeroes,
    Difference,
    Intersection,
    Union,
    SymmetricDifference,
    IntoOnes,
} from "./iter.cp";

export {
    BitSetFormat,
    FixedBitSet,
} from "./fixed_bitset.cp";

export {
    BitSet256,
    BitSet1024,
};
