// Primitive integer bitset representations (`u8`, `u16`, `u32`, `u64`, `u128`)
// mirroring `enumset/src/repr/primitive.rs`.

const std = @import("std");

/// Returns a bitmask with the lowest `count` bits set for unsigned integer `Int`.
pub fn primitiveMaskForCount(comptime Int: type, count: usize): Int {
    const bits = @bitSizeOf(Int);
    if (count == 0) return @as(Int, 0);
    if (count >= bits) return @as(Int, ~@as(Int, 0));
    const Shift = std.math.Log2Int(Int);
    return @as(Int, (@as(Int, 1) << @as(Shift, @intCast(count))) - @as(Int, 1));
}

/// Returns the single-bit mask `1 << bit` for unsigned integer `Int`.
pub fn primitiveSingleBit(comptime Int: type, bit: usize): Int {
    const Shift = std.math.Log2Int(Int);
    return @as(Int, @as(Int, 1) << @as(Shift, @intCast(bit)));
}

/// Double-ended iterator over set bit indices of a primitive unsigned integer.
/// Mirrors `enumset::repr::PrimitiveIter<T>`.
pub struct PrimitiveIter<Int> {
    pub const BIT_WIDTH: usize = @bitSizeOf(Int);

    bits: Int,

    /// Creates a new iterator yielding set bit indices from lowest to highest (or reverse via `nextBack`).
    pub static fn init(bits: Int): PrimitiveIter<Int> {
        return PrimitiveIter<Int> { bits: bits };
    }

    /// Returns the number of remaining set bits.
    pub fn len(): usize {
        return @intCast(@popCount(_.bits));
    }

    /// Returns true if no set bits remain.
    pub fn isEmpty(): bool {
        return _.bits == 0;
    }

    /// Pops and returns the lowest set bit index, or `null` if empty.
    pub fn next(*_): usize? {
        if (_.bits == 0) return null;
        const tz: usize = @intCast(@ctz(_.bits));
        _.bits &= _.bits - 1;
        return tz;
    }

    /// Pops and returns the highest set bit index, or `null` if empty.
    pub fn nextBack(*_): usize? {
        if (_.bits == 0) return null;
        const lz: usize = @intCast(@clz(_.bits));
        const idx: usize = BIT_WIDTH - 1 - lz;
        _.bits &= ~primitiveSingleBit(Int, idx);
        return idx;
    }

    /// Peeks at the lowest set bit index without consuming it.
    pub fn peek(): usize? {
        if (_.bits == 0) return null;
        return @intCast(@ctz(_.bits));
    }

    /// Peeks at the highest set bit index without consuming it.
    pub fn peekBack(): usize? {
        if (_.bits == 0) return null;
        const lz: usize = @intCast(@clz(_.bits));
        return BIT_WIDTH - 1 - lz;
    }
}

/// Compact primitive integer bitset backing store (`u8`, `u16`, `u32`, `u64`, or `u128`),
/// mirroring `enumset::repr::EnumSetTypeRepr` implemented for primitive integers.
pub struct PrimitiveRepr<Int> {
    pub const BIT_WIDTH: usize = @bitSizeOf(Int);

    pub raw: Int = 0,

    /// Creates an empty representation (all bits 0).
    pub static fn empty(): PrimitiveRepr<Int> {
        return PrimitiveRepr<Int> { raw: 0 };
    }

    /// Creates a representation with all bits set.
    pub static fn allBits(): PrimitiveRepr<Int> {
        return PrimitiveRepr<Int> { raw: ~@as(Int, 0) };
    }

    /// Creates a representation from raw integer bits.
    pub static fn fromRaw(raw: Int): PrimitiveRepr<Int> {
        return PrimitiveRepr<Int> { raw: raw };
    }

    /// Creates a representation with the lowest `count` bits set.
    pub static fn maskOfCount(count: usize): PrimitiveRepr<Int> {
        return PrimitiveRepr<Int> { raw: primitiveMaskForCount(Int, count) };
    }

    /// Creates a representation with only bit `bit` set.
    pub static fn singleBit(bit: usize): PrimitiveRepr<Int> {
        if (bit >= BIT_WIDTH) return PrimitiveRepr<Int>.empty();
        return PrimitiveRepr<Int> { raw: primitiveSingleBit(Int, bit) };
    }

    /// Returns true if all bits are zero.
    pub fn isEmpty(): bool {
        return _.raw == 0;
    }

    /// Returns the number of set bits (`count_ones`).
    pub fn countOnes(): usize {
        return @intCast(@popCount(_.raw));
    }

    /// Returns the number of trailing zero bits.
    pub fn trailingZeros(): usize {
        return @intCast(@ctz(_.raw));
    }

    /// Returns the number of leading zero bits.
    pub fn leadingZeros(): usize {
        return @intCast(@clz(_.raw));
    }

    /// Returns true if bit `bit` is set.
    pub fn hasBit(bit: usize): bool {
        if (bit >= BIT_WIDTH) return false;
        return (_.raw & primitiveSingleBit(Int, bit)) != 0;
    }

    /// Sets bit `bit` in-place.
    pub fn addBit(*_, bit: usize) {
        if (bit < BIT_WIDTH) {
            _.raw |= primitiveSingleBit(Int, bit);
        }
    }

    /// Clears bit `bit` in-place.
    pub fn removeBit(*_, bit: usize) {
        if (bit < BIT_WIDTH) {
            _.raw &= ~primitiveSingleBit(Int, bit);
        }
    }

    /// Toggles bit `bit` in-place.
    pub fn toggleBit(*_, bit: usize) {
        if (bit < BIT_WIDTH) {
            _.raw ^= primitiveSingleBit(Int, bit);
        }
    }

    /// Returns bitwise AND (`self & other`).
    pub fn bitAnd(other: PrimitiveRepr<Int>): PrimitiveRepr<Int> {
        return PrimitiveRepr<Int> { raw: _.raw & other.raw };
    }

    /// Returns bitwise OR (`self | other`).
    pub fn bitOr(other: PrimitiveRepr<Int>): PrimitiveRepr<Int> {
        return PrimitiveRepr<Int> { raw: _.raw | other.raw };
    }

    /// Returns bitwise XOR (`self ^ other`).
    pub fn bitXor(other: PrimitiveRepr<Int>): PrimitiveRepr<Int> {
        return PrimitiveRepr<Int> { raw: _.raw ^ other.raw };
    }

    /// Returns bitwise NOT (`~self`).
    pub fn bitNot(): PrimitiveRepr<Int> {
        return PrimitiveRepr<Int> { raw: ~_.raw };
    }

    /// Returns set difference (`self & ~other`).
    pub fn bitAndNot(other: PrimitiveRepr<Int>): PrimitiveRepr<Int> {
        return PrimitiveRepr<Int> { raw: _.raw & ~other.raw };
    }

    /// Returns true if `self` and `other` have identical bit patterns.
    pub fn eql(other: PrimitiveRepr<Int>): bool {
        return _.raw == other.raw;
    }

    /// Lexicographical comparison of bit patterns.
    pub fn order(other: PrimitiveRepr<Int>): std.math.Order {
        return std.math.order(_.raw, other.raw);
    }

    /// Returns the lowest set bit index, or `null` if empty.
    pub fn firstBit(): usize? {
        if (_.raw == 0) return null;
        return @intCast(@ctz(_.raw));
    }

    /// Returns the highest set bit index, or `null` if empty.
    pub fn lastBit(): usize? {
        if (_.raw == 0) return null;
        const lz: usize = @intCast(@clz(_.raw));
        return BIT_WIDTH - 1 - lz;
    }

    /// Returns a double-ended iterator over all set bit indices.
    pub fn iter(): PrimitiveIter<Int> {
        return PrimitiveIter<Int>.init(_.raw);
    }

    /// Lossless conversion to `u8` (returns `null` if bits >= 8 are set).
    pub fn toU8(): u8? {
        if (_.raw > 0xFF) return null;
        return @intCast(_.raw);
    }

    /// Truncating conversion to `u8`.
    pub fn toU8Truncated(): u8 {
        return @truncate(_.raw);
    }

    /// Lossless conversion to `u16` (returns `null` if bits >= 16 are set).
    pub fn toU16(): u16? {
        if (_.raw > 0xFFFF) return null;
        return @intCast(_.raw);
    }

    /// Truncating conversion to `u16`.
    pub fn toU16Truncated(): u16 {
        return @truncate(_.raw);
    }

    /// Lossless conversion to `u32` (returns `null` if bits >= 32 are set).
    pub fn toU32(): u32? {
        if (_.raw > 0xFFFFFFFF) return null;
        return @intCast(_.raw);
    }

    /// Truncating conversion to `u32`.
    pub fn toU32Truncated(): u32 {
        return @truncate(_.raw);
    }

    /// Lossless conversion to `u64` (returns `null` if bits >= 64 are set).
    pub fn toU64(): u64? {
        if (_.raw > 0xFFFFFFFFFFFFFFFF) return null;
        return @intCast(_.raw);
    }

    /// Truncating conversion to `u64`.
    pub fn toU64Truncated(): u64 {
        return @truncate(_.raw);
    }

    /// Conversion to `u128` (always lossless for primitive reprs).
    pub fn toU128(): u128 {
        return @intCast(_.raw);
    }

    /// Constructs from `u64`, truncating bits above `BIT_WIDTH`.
    pub static fn fromU64Truncated(v: u64): PrimitiveRepr<Int> {
        if (BIT_WIDTH >= 64) {
            return PrimitiveRepr<Int> { raw: @intCast(v) };
        }
        return PrimitiveRepr<Int> { raw: @truncate(v) };
    }

    /// Constructs from `u128`, truncating bits above `BIT_WIDTH`.
    pub static fn fromU128Truncated(v: u128): PrimitiveRepr<Int> {
        return PrimitiveRepr<Int> { raw: @truncate(v) };
    }

    /// Computes a 64-bit hash of the underlying bitset.
    pub fn hash64(): u64 {
        let x: u64 = _.toU64Truncated();
        if (BIT_WIDTH == 128) {
            const hi: u64 = @truncate(_.raw >> 64);
            x ^= hi *% 0x9E3779B97F4A7C15;
        }
        x ^= x >> 30;
        x *%= 0xBF58476D1CE4E5B9;
        x ^= x >> 27;
        x *%= 0x94D049BB133111EB;
        x ^= x >> 31;
        return x;
    }
}

/// Concrete primitive repr aliases matching upstream `u8`/`u16`/`u32`/`u64`/`u128` reprs.
pub type ReprU8 = PrimitiveRepr<u8>;
pub type ReprU16 = PrimitiveRepr<u16>;
pub type ReprU32 = PrimitiveRepr<u32>;
pub type ReprU64 = PrimitiveRepr<u64>;
pub type ReprU128 = PrimitiveRepr<u128>;
