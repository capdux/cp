import { ManagedVec } from "cap:col";
// Source: crates.io/fixedbitset (https://github.com/petgraph/fixedbitset)
// packages/fixedbitset/src/fixed_bitset.cp
// Dynamic heap-backed `FixedBitSet` with 256-bit SIMD word operations, full range/set algebra,
// iterators, binary formatting, and `@cfg(feature = "serde")` binary serialization.
// 1:1 parity with Rust `fixedbitset` v0.5.9 (`src/lib.rs` and `src/serde_impl.rs`).

import {
    BITS,
    BYTES,
    ALL_ONES_U64,
    divRem,
    IndexRange,
    RangeBounds,
    Masks,
} from "./range.cp";
import {
    Block,
    SIMD_U64_COUNT,
    SIMD_BLOCK_BITS,
    BIT_MASK_LUT,
    SimdBlock,
    popcount64,
    ctz64,
    clz64,
} from "./block.cp";

type BitVec4u64 = @Vector(4, u64);
import {
    Ones,
    Zeroes,
    Difference,
    Intersection,
    Union,
    SymmetricDifference,
    IntoOnes,
} from "./iter.cp";

/// Trait for binary (`{:b}` / `{:#b}`) and display formatting of bitsets into caller buffers.
pub trait BitSetFormat {
    /// Formats bits as `'0'`/`'1'` (optionally prefixed with `"0b"` if `alternate == true`) into `out`.
    pub fn formatBinaryInto(alternate: bool, out: []u8) -> usize;
}

/// Computes the number of 64-bit `Block` words needed to hold `bits` bits (rounded up to a multiple of 4
/// so 256-bit SIMD lanes remain aligned and in-bounds).
fn alignedWordCount(bits: usize) -> usize {
    if (bits == 0) {
        return 0;
    }
    const simd_blocks = (bits + SIMD_BLOCK_BITS - 1) / SIMD_BLOCK_BITS;
    return simd_blocks * SIMD_U64_COUNT;
}

/// Computes the exact number of 64-bit `Block` words containing active bits (`ceil(bits / 64)`).
fn activeWordCount(bits: usize) -> usize {
    if (bits == 0) {
        return 0;
    }
    return (bits + BITS - 1) / BITS;
}

/// `FixedBitSet` is a simple fixed-size (growable) set of bits backed by a 256-bit SIMD-aligned
/// dynamic word buffer (`std.ArrayList(u64)`), where each bit can be enabled (`1`/`true`) or
/// disabled (`0`/`false`).
///
/// Mirrors Rust `fixedbitset::FixedBitSet`:
/// - Supports arbitrary bit capacities (`withCapacity`, `grow`, `growAndInsert`, `deinit`).
/// - Accelerated with 4-lane `@Vector(4, u64)` SIMD for `isClear`, `clear`, `unionWith`,
///   `intersectWith`, `differenceWith`, `symmetricDifferenceWith`, `isDisjoint`, `isSubset`,
///   `equals`, and `clone`.
/// - Provides full range ops (`countOnes`, `countZeroes`, `setRange`, `insertRange`, `removeRange`,
///   `toggleRange`, `containsAllInRange`, `containsAnyInRange`) and lazy double-ended iterators
///   (`ones`, `intoOnes`, `zeroes`, `intersection`, `union`, `difference`, `symmetricDifference`).
pub struct FixedBitSet {
    /// Backing 64-bit words, always sized to a multiple of 4 (`SIMD_U64_COUNT`) for 256-bit SIMD.
    pub data: std.ArrayList(u64),
    /// Logical length of the bitset in bits.
    pub length: usize,

    /// Creates a new empty `FixedBitSet` with length 0 and no heap allocation (`FixedBitSet::new`).
    pub static fn new() -> FixedBitSet {
        return FixedBitSet {
            data: .empty,
            length: 0,
        };
    }

    /// Creates a new `FixedBitSet` with `bits` bits, all initially clear (`FixedBitSet::with_capacity`).
    pub static fn withCapacity(bits: usize) -> FixedBitSet {
        let bs = FixedBitSet.new();
        bs.grow(bits);
        return bs;
    }

    /// Creates a new `FixedBitSet` with `bits` bits initialized from `blocks`
    /// (`FixedBitSet::with_capacity_and_blocks`).
    ///
    /// Shorter block slices are zero-padded; longer slices are truncated to `bits`.
    pub static fn withCapacityAndBlocks(bits: usize, blocks: []const u64) -> FixedBitSet {
        let bs = FixedBitSet.withCapacity(bits);
        const active = activeWordCount(bits);
        const take = if (blocks.len < active) { blocks.len } else { active };
        let i: usize = 0;
        while (i < take) {
            bs.data.items[i] = blocks[i];
            i += 1;
        }
        // Clear any trailing bits beyond `bits` in the final active word
        const rem = bits & 63;
        if (rem > 0 && active > 0) {
            const mask = ((1 as u64) << (rem as u6)) - (1 as u64);
            bs.data.items[active - 1] = bs.data.items[active - 1] & mask;
        }
        return bs;
    }

    /// Constructs a `FixedBitSet` with every bit index listed in `indices` set to `true`
    /// (`FromIterator<usize>`).
    pub static fn fromIndices(indices: []const usize) -> FixedBitSet {
        let bs = FixedBitSet.new();
        bs.extendFromSlice(indices);
        return bs;
    }

    /// Releases the heap-allocated backing buffer (`Drop::drop`).
    pub fn deinit(*_) {
        _.data.deinit(std.heap.page_allocator);
        _.length = 0;
    }

    /// Creates an independent deep copy of this bitset (`Clone::clone`).
    pub fn clone() -> FixedBitSet {
        let copy = FixedBitSet.withCapacity(_.length);
        let i: usize = 0;
        while (i < _.data.items.len && i < copy.data.items.len) {
            copy.data.items[i] = _.data.items[i];
            i += 1;
        }
        return copy;
    }

    /// Overwrites `self` with a copy of `source`, reusing existing capacity where possible
    /// (`Clone::clone_from`).
    pub fn cloneFrom(*_, source: FixedBitSet) {
        if (_.length < source.length) {
            _.grow(source.length);
        }
        const src_len = source.data.items.len;
        const dst_len = _.data.items.len;
        let i: usize = 0;
        while (i < src_len && i < dst_len) {
            _.data.items[i] = source.data.items[i];
            i += 1;
        }
        while (i < dst_len) {
            _.data.items[i] = 0 as u64;
            i += 1;
        }
        _.length = source.length;
    }

    /// Grows capacity to at least `bits`, initializing all new bits to `0` (`FixedBitSet::grow`).
    pub fn grow(*_, bits: usize) {
        if (bits <= _.length) {
            return;
        }
        const needed = alignedWordCount(bits);
        while (_.data.items.len < needed) {
            _.data.append(std.heap.page_allocator, 0 as u64) catch return;
        }
        _.length = bits;
    }

    /// Grows the bitset if needed to hold `bit`, then sets `bit` (`FixedBitSet::grow_and_insert`).
    pub fn growAndInsert(*_, bit: usize) {
        if (bit >= _.length) {
            _.grow(bit + 1);
        }
        const wi = bit >> 6;
        if (wi < _.data.items.len) {
            _.data.items[wi] = _.data.items[wi] | BIT_MASK_LUT[bit & 63];
        }
    }

    /// Returns the total length of the bitset in bits (including both set and unset bits).
    pub fn len() -> usize {
        return _.length;
    }

    /// Returns `true` if `len() == 0`.
    pub fn isEmpty() -> bool {
        return _.length == 0;
    }

    /// Returns `true` if all bits in the bitset are unset (`0`), accelerated with 256-bit SIMD.
    pub fn isClear() -> bool {
        let i: usize = 0;
        while (i + 4 <= _.data.items.len) {
            const v: BitVec4u64 = _.data.items[i .. i + 4][0..4].*;
            if (@reduce(.Or, v) != (0 as u64)) {
                return false;
            }
            i += 4;
        }
        while (i < _.data.items.len) {
            if (_.data.items[i] != (0 as u64)) {
                return false;
            }
            i += 1;
        }
        return true;
    }

    /// Returns `true` if every bit in `0..len()` is set (`1`).
    pub fn isFull() -> bool {
        return _.containsAllInRange(0, _.length);
    }

    /// Finds the lowest set bit index in the bitset, or `null` if no bits are set (`minimum`).
    pub fn minimum() -> usize? {
        const words = _.asSlice();
        let i: usize = 0;
        while (i < words.len) {
            if (words[i] != (0 as u64)) {
                const bit = (i * BITS) + ctz64(words[i]);
                if (bit < _.length) {
                    return bit;
                }
                return null;
            }
            i += 1;
        }
        return null;
    }

    /// Finds the highest set bit index in the bitset, or `null` if no bits are set (`maximum`).
    pub fn maximum() -> usize? {
        const words = _.asSlice();
        let i: usize = words.len;
        while (i > 0) {
            i -= 1;
            if (words[i] != (0 as u64)) {
                const bit = (i * BITS) + (BITS - 1 - clz64(words[i]));
                if (bit < _.length) {
                    return bit;
                }
            }
        }
        return null;
    }

    /// Returns `true` if `bit` is enabled (`contains`). Bits outside `len()` return `false`.
    pub fn contains(bit: usize) -> bool {
        if (bit >= _.length) {
            return false;
        }
        return _.containsUnchecked(bit);
    }

    /// Unchecked bit test (`contains_unchecked`); caller guarantees `bit < len()`.
    pub fn containsUnchecked(bit: usize) -> bool {
        return (_.data.items[bit >> 6] & BIT_MASK_LUT[bit & 63]) != (0 as u64);
    }

    /// Clears all bits to `0` using 256-bit SIMD (`clear`).
    pub fn clear(*_) {
        const zv: BitVec4u64 = @splat(0 as u64);
        const z: [4]u64 = zv;
        let i: usize = 0;
        while (i + 4 <= _.data.items.len) {
            @memcpy(_.data.items[i .. i + 4], z[0..4]);
            i += 4;
        }
        while (i < _.data.items.len) {
            _.data.items[i] = 0 as u64;
            i += 1;
        }
    }

    /// Enables `bit` (`insert`). No-op if `bit >= len()`.
    pub fn insert(*_, bit: usize) {
        if (bit >= _.length) {
            return;
        }
        _.insertUnchecked(bit);
    }

    /// Enables `bit` without bounds checking (`insert_unchecked`).
    pub fn insertUnchecked(*_, bit: usize) {
        const wi = bit >> 6;
        _.data.items[wi] = _.data.items[wi] | BIT_MASK_LUT[bit & 63];
    }

    /// Disables `bit` (`remove`). No-op if `bit >= len()`.
    pub fn remove(*_, bit: usize) {
        if (bit >= _.length) {
            return;
        }
        _.removeUnchecked(bit);
    }

    /// Disables `bit` without bounds checking (`remove_unchecked`).
    pub fn removeUnchecked(*_, bit: usize) {
        const wi = bit >> 6;
        _.data.items[wi] = _.data.items[wi] & (~BIT_MASK_LUT[bit & 63]);
    }

    /// Enables `bit` and returns its previous value (`put`). Returns `false` if out of bounds.
    pub fn put(*_, bit: usize) -> bool {
        if (bit >= _.length) {
            return false;
        }
        return _.putUnchecked(bit);
    }

    /// Enables `bit` and returns its previous value without bounds checking (`put_unchecked`).
    pub fn putUnchecked(*_, bit: usize) -> bool {
        const wi = bit >> 6;
        const mask = BIT_MASK_LUT[bit & 63];
        const prev = (_.data.items[wi] & mask) != (0 as u64);
        _.data.items[wi] = _.data.items[wi] | mask;
        return prev;
    }

    /// Inverts `bit` (`toggle`). No-op if `bit >= len()`.
    pub fn toggle(*_, bit: usize) {
        if (bit >= _.length) {
            return;
        }
        _.toggleUnchecked(bit);
    }

    /// Inverts `bit` without bounds checking (`toggle_unchecked`).
    pub fn toggleUnchecked(*_, bit: usize) {
        const wi = bit >> 6;
        _.data.items[wi] = _.data.items[wi] ^ BIT_MASK_LUT[bit & 63];
    }

    /// Sets `bit` to `enabled` (`set`). No-op if `bit >= len()`.
    pub fn set(*_, bit: usize, enabled: bool) {
        if (bit >= _.length) {
            return;
        }
        _.setUnchecked(bit, enabled);
    }

    /// Sets `bit` to `enabled` without bounds checking (`set_unchecked`).
    pub fn setUnchecked(*_, bit: usize, enabled: bool) {
        const wi = bit >> 6;
        const mask = BIT_MASK_LUT[bit & 63];
        if (enabled) {
            _.data.items[wi] = _.data.items[wi] | mask;
        } else {
            _.data.items[wi] = _.data.items[wi] & (~mask);
        }
    }

    /// Copies the boolean state of bit `src_bit` to bit `to` (`copy_bit`).
    /// If `src_bit` is out of bounds, `to` is cleared.
    pub fn copyBit(*_, src_bit: usize, to: usize) {
        if (to >= _.length) {
            return;
        }
        const enabled = _.contains(src_bit);
        _.setUnchecked(to, enabled);
    }

    /// Unchecked `copy_bit` (`copy_bit_unchecked`).
    pub fn copyBitUnchecked(*_, src_bit: usize, to: usize) {
        const enabled = _.containsUnchecked(src_bit);
        _.setUnchecked(to, enabled);
    }

    /// Counts set (`1`) bits in the half-open range `[start, end)` (`count_ones`).
    pub fn countOnes(start: usize, end: usize) -> usize {
        let masks = Masks.fromBounds(start, end, _.length);
        let total: usize = 0;
        while (bm := masks.next()) {
            total += popcount64(_.data.items[bm.block] & bm.mask);
        }
        return total;
    }

    /// Counts all set (`1`) bits across the entire bitset (`count_ones(..)`).
    pub fn countAllOnes() -> usize {
        return _.countOnes(0, _.length);
    }

    /// Counts unset (`0`) bits in the half-open range `[start, end)` (`count_zeroes`).
    pub fn countZeroes(start: usize, end: usize) -> usize {
        let masks = Masks.fromBounds(start, end, _.length);
        let total: usize = 0;
        while (bm := masks.next()) {
            total += popcount64((~_.data.items[bm.block]) & bm.mask);
        }
        return total;
    }

    /// Sets every bit in `[start, end)` to `enabled` (`set_range`).
    pub fn setRange(*_, start: usize, end: usize, enabled: bool) {
        if (enabled) {
            _.insertRange(start, end);
        } else {
            _.removeRange(start, end);
        }
    }

    /// Enables every bit in `[start, end)` (`insert_range`).
    pub fn insertRange(*_, start: usize, end: usize) {
        let masks = Masks.fromBounds(start, end, _.length);
        while (bm := masks.next()) {
            _.data.items[bm.block] = _.data.items[bm.block] | bm.mask;
        }
    }

    /// Disables every bit in `[start, end)` (`remove_range`).
    pub fn removeRange(*_, start: usize, end: usize) {
        let masks = Masks.fromBounds(start, end, _.length);
        while (bm := masks.next()) {
            _.data.items[bm.block] = _.data.items[bm.block] & (~bm.mask);
        }
    }

    /// Toggles (inverts) every bit in `[start, end)` (`toggle_range`).
    pub fn toggleRange(*_, start: usize, end: usize) {
        let masks = Masks.fromBounds(start, end, _.length);
        while (bm := masks.next()) {
            _.data.items[bm.block] = _.data.items[bm.block] ^ bm.mask;
        }
    }

    /// Returns `true` if every bit in `[start, end)` is set (`contains_all_in_range`).
    pub fn containsAllInRange(start: usize, end: usize) -> bool {
        let masks = Masks.fromBounds(start, end, _.length);
        while (bm := masks.next()) {
            if ((_.data.items[bm.block] & bm.mask) != bm.mask) {
                return false;
            }
        }
        return true;
    }

    /// Returns `true` if at least one bit in `[start, end)` is set (`contains_any_in_range`).
    pub fn containsAnyInRange(start: usize, end: usize) -> bool {
        let masks = Masks.fromBounds(start, end, _.length);
        while (bm := masks.next()) {
            if ((_.data.items[bm.block] & bm.mask) != (0 as u64)) {
                return true;
            }
        }
        return false;
    }

    /// Views the active 64-bit `Block` words of the bitset (`as_slice`).
    pub fn asSlice() -> []const u64 {
        const n = activeWordCount(_.length);
        if (n > _.data.items.len) {
            return _.data.items;
        }
        return _.data.items[0..n];
    }

    /// Views the active 64-bit `Block` words mutably (`as_mut_slice`).
    pub fn asMutSlice(*_) -> []u64 {
        const n = activeWordCount(_.length);
        if (n > _.data.items.len) {
            return _.data.items;
        }
        return _.data.items[0..n];
    }

    /// Returns a lazy double-ended iterator over all set (`1`) bit indices (`ones`).
    pub fn ones() -> Ones {
        return Ones.fromSlice(_.asSlice());
    }

    /// Returns an owning double-ended iterator over all set (`1`) bit indices (`into_ones`).
    pub fn intoOnes() -> IntoOnes {
        let cloned = ManagedVec<u64>.init(std.heap.page_allocator);
        const src = _.asSlice();
        let i: usize = 0;
        while (i < src.len) {
            cloned.push(src[i]) catch break;
            i += 1;
        }
        return IntoOnes.fromOwnedWords(cloned);
    }

    /// Returns a lazy iterator over all unset (`0`) bit indices (`zeroes`).
    pub fn zeroes() -> Zeroes {
        return Zeroes.fromSlice(_.asSlice(), _.length);
    }

    /// Returns a lazy double-ended iterator over the intersection `self ∩ other`.
    pub fn intersection(other: FixedBitSet) -> Intersection {
        return Intersection.fromSlices(_.asSlice(), other.asSlice(), other.length);
    }

    /// Returns a lazy double-ended iterator over the union `self ∪ other`.
    pub fn unionIter(other: FixedBitSet) -> Union {
        return Union.fromSlices(_.asSlice(), _.length, other.asSlice());
    }

    /// Returns a lazy double-ended iterator over the difference `self \ other`.
    pub fn difference(other: FixedBitSet) -> Difference {
        return Difference.fromSlices(_.asSlice(), other.asSlice(), other.length);
    }

    /// Returns a lazy double-ended iterator over the symmetric difference `self Δ other`.
    pub fn symmetricDifference(other: FixedBitSet) -> SymmetricDifference {
        return SymmetricDifference.fromSlices(_.asSlice(), _.length, other.asSlice(), other.length);
    }

    /// In-place SIMD union `self |= other`, growing `self` if `other.len() > self.len()` (`union_with`).
    pub fn unionWith(*_, other: FixedBitSet) {
        if (other.length > _.length) {
            _.grow(other.length);
        }
        const n = if (_.data.items.len < other.data.items.len) { _.data.items.len } else { other.data.items.len };
        let i: usize = 0;
        while (i + 4 <= n) {
            const va: BitVec4u64 = _.data.items[i .. i + 4][0..4].*;
            const vb: BitVec4u64 = other.data.items[i .. i + 4][0..4].*;
            const out: [4]u64 = va | vb;
            @memcpy(_.data.items[i .. i + 4], out[0..4]);
            i += 4;
        }
        while (i < n) {
            _.data.items[i] = _.data.items[i] | other.data.items[i];
            i += 1;
        }
    }

    /// In-place SIMD intersection `self &= other` (`intersect_with`).
    pub fn intersectWith(*_, other: FixedBitSet) {
        const n = if (_.data.items.len < other.data.items.len) { _.data.items.len } else { other.data.items.len };
        let i: usize = 0;
        while (i + 4 <= n) {
            const va: BitVec4u64 = _.data.items[i .. i + 4][0..4].*;
            const vb: BitVec4u64 = other.data.items[i .. i + 4][0..4].*;
            const out: [4]u64 = va & vb;
            @memcpy(_.data.items[i .. i + 4], out[0..4]);
            i += 4;
        }
        while (i < n) {
            _.data.items[i] = _.data.items[i] & other.data.items[i];
            i += 1;
        }
        while (i < _.data.items.len) {
            _.data.items[i] = 0 as u64;
            i += 1;
        }
    }

    /// In-place SIMD difference `self &= !other` (`difference_with`).
    pub fn differenceWith(*_, other: FixedBitSet) {
        const n = if (_.data.items.len < other.data.items.len) { _.data.items.len } else { other.data.items.len };
        let i: usize = 0;
        while (i + 4 <= n) {
            const va: BitVec4u64 = _.data.items[i .. i + 4][0..4].*;
            const vb: BitVec4u64 = other.data.items[i .. i + 4][0..4].*;
            const out: [4]u64 = va & (~vb);
            @memcpy(_.data.items[i .. i + 4], out[0..4]);
            i += 4;
        }
        while (i < n) {
            _.data.items[i] = _.data.items[i] & (~other.data.items[i]);
            i += 1;
        }
    }

    /// In-place SIMD symmetric difference `self ^= other`, growing `self` if needed (`symmetric_difference_with`).
    pub fn symmetricDifferenceWith(*_, other: FixedBitSet) {
        if (other.length > _.length) {
            _.grow(other.length);
        }
        const n = if (_.data.items.len < other.data.items.len) { _.data.items.len } else { other.data.items.len };
        let i: usize = 0;
        while (i + 4 <= n) {
            const va: BitVec4u64 = _.data.items[i .. i + 4][0..4].*;
            const vb: BitVec4u64 = other.data.items[i .. i + 4][0..4].*;
            const out: [4]u64 = va ^ vb;
            @memcpy(_.data.items[i .. i + 4], out[0..4]);
            i += 4;
        }
        while (i < n) {
            _.data.items[i] = _.data.items[i] ^ other.data.items[i];
            i += 1;
        }
    }

    /// Returns a new `FixedBitSet` equal to `self & other` (`BitAnd`).
    pub fn bitand(other: FixedBitSet) -> FixedBitSet {
        const min_len = if (_.length <= other.length) { _.length } else { other.length };
        let res = FixedBitSet.withCapacity(min_len);
        const n = res.data.items.len;
        let i: usize = 0;
        while (i < n) {
            res.data.items[i] = _.data.items[i] & other.data.items[i];
            i += 1;
        }
        return res;
    }

    /// Returns a new `FixedBitSet` equal to `self | other` (`BitOr`).
    pub fn bitor(other: FixedBitSet) -> FixedBitSet {
        const max_len = if (_.length >= other.length) { _.length } else { other.length };
        let res = FixedBitSet.withCapacity(max_len);
        let i: usize = 0;
        while (i < res.data.items.len) {
            const a = if (i < _.data.items.len) { _.data.items[i] } else { 0 as u64 };
            const b = if (i < other.data.items.len) { other.data.items[i] } else { 0 as u64 };
            res.data.items[i] = a | b;
            i += 1;
        }
        return res;
    }

    /// Returns a new `FixedBitSet` equal to `self ^ other` (`BitXor`).
    pub fn bitxor(other: FixedBitSet) -> FixedBitSet {
        const max_len = if (_.length >= other.length) { _.length } else { other.length };
        let res = FixedBitSet.withCapacity(max_len);
        let i: usize = 0;
        while (i < res.data.items.len) {
            const a = if (i < _.data.items.len) { _.data.items[i] } else { 0 as u64 };
            const b = if (i < other.data.items.len) { other.data.items[i] } else { 0 as u64 };
            res.data.items[i] = a ^ b;
            i += 1;
        }
        return res;
    }

    /// Computes `|self ∪ other|` without allocating or mutating (`union_count`).
    pub fn unionCount(other: FixedBitSet) -> usize {
        const a = _.asSlice();
        const b = other.asSlice();
        const common = if (a.len < b.len) { a.len } else { b.len };
        let total: usize = 0;
        let i: usize = 0;
        while (i < common) {
            total += popcount64(a[i] | b[i]);
            i += 1;
        }
        while (i < a.len) {
            total += popcount64(a[i]);
            i += 1;
        }
        while (i < b.len) {
            total += popcount64(b[i]);
            i += 1;
        }
        return total;
    }

    /// Computes `|self ∩ other|` without allocating or mutating (`intersection_count`).
    pub fn intersectionCount(other: FixedBitSet) -> usize {
        const a = _.asSlice();
        const b = other.asSlice();
        const common = if (a.len < b.len) { a.len } else { b.len };
        let total: usize = 0;
        let i: usize = 0;
        while (i < common) {
            total += popcount64(a[i] & b[i]);
            i += 1;
        }
        return total;
    }

    /// Computes `|self \ other|` without allocating or mutating (`difference_count`).
    pub fn differenceCount(other: FixedBitSet) -> usize {
        const a = _.asSlice();
        const b = other.asSlice();
        const common = if (a.len < b.len) { a.len } else { b.len };
        let total: usize = 0;
        let i: usize = 0;
        while (i < common) {
            total += popcount64(a[i] & (~b[i]));
            i += 1;
        }
        while (i < a.len) {
            total += popcount64(a[i]);
            i += 1;
        }
        return total;
    }

    /// Computes `|self Δ other|` without allocating or mutating (`symmetric_difference_count`).
    pub fn symmetricDifferenceCount(other: FixedBitSet) -> usize {
        const a = _.asSlice();
        const b = other.asSlice();
        const common = if (a.len < b.len) { a.len } else { b.len };
        let total: usize = 0;
        let i: usize = 0;
        while (i < common) {
            total += popcount64(a[i] ^ b[i]);
            i += 1;
        }
        while (i < a.len) {
            total += popcount64(a[i]);
            i += 1;
        }
        while (i < b.len) {
            total += popcount64(b[i]);
            i += 1;
        }
        return total;
    }

    /// Returns `true` if `self` and `other` have no set bits in common (`is_disjoint`).
    pub fn isDisjoint(other: FixedBitSet) -> bool {
        const n = if (_.data.items.len < other.data.items.len) { _.data.items.len } else { other.data.items.len };
        let i: usize = 0;
        while (i + 4 <= n) {
            const va: BitVec4u64 = _.data.items[i .. i + 4][0..4].*;
            const vb: BitVec4u64 = other.data.items[i .. i + 4][0..4].*;
            if (@reduce(.Or, va & vb) != (0 as u64)) {
                return false;
            }
            i += 4;
        }
        while (i < n) {
            if ((_.data.items[i] & other.data.items[i]) != (0 as u64)) {
                return false;
            }
            i += 1;
        }
        return true;
    }

    /// Returns `true` if every bit set in `self` is also set in `other` (`is_subset`).
    pub fn isSubset(other: FixedBitSet) -> bool {
        const n = if (_.data.items.len < other.data.items.len) { _.data.items.len } else { other.data.items.len };
        let i: usize = 0;
        while (i + 4 <= n) {
            const va: BitVec4u64 = _.data.items[i .. i + 4][0..4].*;
            const vb: BitVec4u64 = other.data.items[i .. i + 4][0..4].*;
            if (@reduce(.Or, va & (~vb)) != (0 as u64)) {
                return false;
            }
            i += 4;
        }
        while (i < n) {
            if ((_.data.items[i] & (~other.data.items[i])) != (0 as u64)) {
                return false;
            }
            i += 1;
        }
        while (i < _.data.items.len) {
            if (_.data.items[i] != (0 as u64)) {
                return false;
            }
            i += 1;
        }
        return true;
    }

    /// Returns `true` if `self` contains all bits set in `other` (`is_superset`).
    pub fn isSuperset(other: FixedBitSet) -> bool {
        return other.isSubset(FixedBitSet { data: _.data, length: _.length });
    }

    /// Structural equality check comparing both `length` and all backing words (`PartialEq::eq`).
    pub fn equals(other: FixedBitSet) -> bool {
        if (_.length != other.length) {
            return false;
        }
        const a = _.asSlice();
        const b = other.asSlice();
        if (a.len != b.len) {
            return false;
        }
        let i: usize = 0;
        while (i < a.len) {
            if (a[i] != b[i]) {
                return false;
            }
            i += 1;
        }
        return true;
    }

    /// Total ordering comparison (`Ord::cmp`), comparing `length` first then words lexicographically.
    pub fn cmp(other: FixedBitSet) -> i32 {
        if (_.length < other.length) {
            return -1 as i32;
        }
        if (_.length > other.length) {
            return 1 as i32;
        }
        const a = _.asSlice();
        const b = other.asSlice();
        let i: usize = 0;
        while (i < a.len && i < b.len) {
            if (a[i] < b[i]) {
                return -1 as i32;
            }
            if (a[i] > b[i]) {
                return 1 as i32;
            }
            i += 1;
        }
        return 0 as i32;
    }

    /// Computes a 64-bit FNV-1a hash over `length` and all active words (`Hash::hash`).
    pub fn hash64() -> u64 {
        let h: u64 = (0xcbf29ce484222325 as u64) ^ (_.length as u64);
        h = h *% (0x100000001b3 as u64);
        const words = _.asSlice();
        let i: usize = 0;
        while (i < words.len) {
            h = (h ^ words[i]) *% (0x100000001b3 as u64);
            i += 1;
        }
        return h;
    }

    /// Extends the bitset by enabling every index in `indices`, growing automatically (`Extend<usize>`).
    pub fn extendFromSlice(*_, indices: []const usize) {
        let i: usize = 0;
        while (i < indices.len) {
            _.growAndInsert(indices[i]);
            i += 1;
        }
    }
}

impl BitSetFormat for FixedBitSet {
    pub fn formatBinaryInto(alternate: bool, out: []u8) -> usize {
        let pos: usize = 0;
        if (alternate) {
            if (pos < out.len) {
                out[pos] = '0' as u8;
                pos += 1;
            }
            if (pos < out.len) {
                out[pos] = 'b' as u8;
                pos += 1;
            }
        }
        let i: usize = 0;
        while (i < _.length && pos < out.len) {
            out[pos] = if (_.containsUnchecked(i)) { '1' as u8 } else { '0' as u8 };
            pos += 1;
            i += 1;
        }
        return pos;
    }
}

/// Returns the serialized byte count for a `FixedBitSet` (`8` bytes for `length: u64` + `words * 8`).
@cfg(feature = "serde")
pub fn serializedFixedBitSetSize(bs: FixedBitSet) -> usize {
    return 8 + (bs.asSlice().len * BYTES);
}

/// Serializes a `FixedBitSet` into a little-endian binary buffer (`length: u64` followed by LE `u64` words),
/// mirroring `src/serde_impl.rs` (`Serialize` + `BitSetByteSerializer`).
@cfg(feature = "serde")
pub fn serializeFixedBitSet(bs: FixedBitSet, out: []u8) -> usize {
    const needed = serializedFixedBitSetSize(bs);
    if (out.len < needed) {
        return 0;
    }
    const len_u64: u64 = bs.length as u64;
    let b: usize = 0;
    while (b < 8) {
        out[b] = ((len_u64 >> ((b * 8) as u6)) & (0xFF as u64)) as u8;
        b += 1;
    }
    const words = bs.asSlice();
    let pos: usize = 8;
    let w: usize = 0;
    while (w < words.len) {
        const word = words[w];
        let k: usize = 0;
        while (k < 8) {
            out[pos] = ((word >> ((k * 8) as u6)) & (0xFF as u64)) as u8;
            pos += 1;
            k += 1;
        }
        w += 1;
    }
    return pos;
}

/// Deserializes a `FixedBitSet` from a little-endian binary buffer produced by [`serializeFixedBitSet`],
/// mirroring `src/serde_impl.rs` (`Deserialize` + `bytes_to_data`).
@cfg(feature = "serde")
pub fn deserializeFixedBitSet(input: []const u8) -> FixedBitSet? {
    if (input.len < 8) {
        return null;
    }
    let len_u64: u64 = 0;
    let b: usize = 0;
    while (b < 8) {
        len_u64 = len_u64 | ((input[b] as u64) << ((b * 8) as u6));
        b += 1;
    }
    const length: usize = len_u64 as usize;
    let bs = FixedBitSet.withCapacity(length);
    const payload = input[8..];
    let wi: usize = 0;
    let offset: usize = 0;
    const active = activeWordCount(length);
    while (offset < payload.len && wi < active) {
        let word: u64 = 0;
        let k: usize = 0;
        while (k < 8 && (offset + k) < payload.len) {
            word = word | ((payload[offset + k] as u64) << ((k * 8) as u6));
            k += 1;
        }
        bs.data.items[wi] = word;
        wi += 1;
        offset += 8;
    }
    return bs;
}
