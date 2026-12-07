// Dense 256-bit bitset (`BitSet256`) backed by `U256` with O(1) set operations
// and bit-scan iteration (`BitSet256Iter`).

import { U256 } from "./u256.cp";

/// Iterator over set bit indices (`0..255`) in ascending order.
pub struct BitSet256Iter {
    remaining: U256,

    /// Return the next set bit index in ascending order, or `null` when exhausted.
    pub fn next(*_): u32? {
        if (_.remaining.isZero()) {
            return null;
        }
        const idx = _.remaining.trailingZeros();
        // Clear lowest set bit: `x & (x - 1)`
        _.remaining = _.remaining.bitAnd(_.remaining.wrappingSub(U256.ONE));
        return idx;
    }

    /// Return how many set bits remain to be yielded.
    pub fn countRemaining(): u32 {
        return _.remaining.countOnes();
    }
}

/// Compact 256-element bitset backed directly by a single `U256`.
pub struct BitSet256 {
    bits: U256,

    /// Construct an empty bitset.
    pub static fn empty(): BitSet256 {
        return BitSet256{ .bits = U256.ZERO };
    }

    /// Construct a full bitset with all 256 bits set.
    pub static fn full(): BitSet256 {
        return BitSet256{ .bits = U256.MAX };
    }

    /// Construct a bitset from a raw `U256` bitmask.
    pub static fn fromU256(mask: U256): BitSet256 {
        return BitSet256{ .bits = mask };
    }

    /// Construct a singleton bitset containing only `idx` (empty if `idx >= 256`).
    pub static fn singleton(idx: u32): BitSet256 {
        if (idx >= 256) {
            return BitSet256.empty();
        }
        return BitSet256{ .bits = U256.ONE.wrappingShl(idx) };
    }

    /// Construct a bitset with bits `[0, n)` set (clamped to 256).
    pub static fn lowMask(n: u32): BitSet256 {
        if (n == 0) {
            return BitSet256.empty();
        }
        if (n >= 256) {
            return BitSet256.full();
        }
        return BitSet256{ .bits = U256.ONE.wrappingShl(n).wrappingSub(U256.ONE) };
    }

    /// Return the underlying `U256` bitmask.
    pub fn toU256(): U256 {
        return _.bits;
    }

    /// Return `true` if no bits are set.
    pub fn isEmpty(): bool {
        return _.bits.isZero();
    }

    /// Return `true` if all 256 bits are set.
    pub fn isFull(): bool {
        return _.bits.eql(U256.MAX);
    }

    /// Return the number of set bits (`0..=256`).
    pub fn count(): u32 {
        return _.bits.countOnes();
    }

    /// Return `true` if bit `idx` is set (returns `false` if `idx >= 256`).
    pub fn contains(idx: u32): bool {
        if (idx >= 256) {
            return false;
        }
        return !_.bits.bitAnd(U256.ONE.wrappingShl(idx)).isZero();
    }

    /// Set bit `idx` to `1`. Returns `true` if it was newly inserted.
    pub fn insert(*_, idx: u32): bool {
        if (idx >= 256) {
            return false;
        }
        const mask = U256.ONE.wrappingShl(idx);
        const already = !_.bits.bitAnd(mask).isZero();
        _.bits = _.bits.bitOr(mask);
        return !already;
    }

    /// Clear bit `idx` to `0`. Returns `true` if it was previously set.
    pub fn remove(*_, idx: u32): bool {
        if (idx >= 256) {
            return false;
        }
        const mask = U256.ONE.wrappingShl(idx);
        const already = !_.bits.bitAnd(mask).isZero();
        _.bits = _.bits.bitAnd(mask.bitNot());
        return already;
    }

    /// Toggle bit `idx`.
    pub fn toggle(*_, idx: u32) {
        if (idx >= 256) {
            return;
        }
        _.bits = _.bits.bitXor(U256.ONE.wrappingShl(idx));
    }

    /// Clear all bits.
    pub fn clear(*_) {
        _.bits = U256.ZERO;
    }

    /// Set union `self | other`.
    pub fn unionWith(other: BitSet256): BitSet256 {
        return BitSet256{ .bits = _.bits.bitOr(other.bits) };
    }

    /// Set intersection `self & other`.
    pub fn intersectWith(other: BitSet256): BitSet256 {
        return BitSet256{ .bits = _.bits.bitAnd(other.bits) };
    }

    /// Set difference `self & ~other`.
    pub fn differenceWith(other: BitSet256): BitSet256 {
        return BitSet256{ .bits = _.bits.bitAnd(other.bits.bitNot()) };
    }

    /// Symmetric difference `self ^ other`.
    pub fn symDiffWith(other: BitSet256): BitSet256 {
        return BitSet256{ .bits = _.bits.bitXor(other.bits) };
    }

    /// Bitwise complement `~self`.
    pub fn complement(): BitSet256 {
        return BitSet256{ .bits = _.bits.bitNot() };
    }

    /// Equality comparison.
    pub fn eql(other: BitSet256): bool {
        return _.bits.eql(other.bits);
    }

    /// Returns `true` if `self` is a subset of `other`.
    pub fn isSubsetOf(other: BitSet256): bool {
        return _.bits.bitAnd(other.bits).eql(_.bits);
    }

    /// Returns `true` if `self` is a superset of `other`.
    pub fn isSupersetOf(other: BitSet256): bool {
        return other.isSubsetOf(_);
    }

    /// Returns `true` if `self` and `other` share no common bits.
    pub fn isDisjoint(other: BitSet256): bool {
        return _.bits.bitAnd(other.bits).isZero();
    }

    /// Return the lowest set bit index, or `null` if empty.
    pub fn firstOne(): u32? {
        if (_.bits.isZero()) {
            return null;
        }
        return _.bits.trailingZeros();
    }

    /// Return the highest set bit index, or `null` if empty.
    pub fn lastOne(): u32? {
        if (_.bits.isZero()) {
            return null;
        }
        return 255 - _.bits.leadingZeros();
    }

    /// Remove and return the lowest set bit index, or `null` if empty.
    pub fn popFirst(*_): u32? {
        if (_.bits.isZero()) {
            return null;
        }
        const idx = _.bits.trailingZeros();
        _.bits = _.bits.bitAnd(_.bits.wrappingSub(U256.ONE));
        return idx;
    }

    /// Create an ascending iterator over all set bit indices.
    pub fn iter(): BitSet256Iter {
        return BitSet256Iter{ .remaining = _.bits };
    }
}
