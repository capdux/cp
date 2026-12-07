// `MixedEnumSet<T>`, `MixedValue<T>`, and `MixedEnumSetIter<T>` preserving unknown bits
// alongside known enum variants, mirroring `enumset/src/impl_set_mixed.rs`.

const std = @import("std");
import { EnumMeta } from "./traits.cp";
import { EnumSet } from "./impl_set.cp";

/// Discriminator for `MixedValue<T>` (either a known enum variant or an unknown bit index).
pub enum MixedValueKind {
    Known,
    Unknown,
}

/// An element yielded by `MixedEnumSetIter<T>`: either a known variant of `T` or an unknown bit index.
/// Mirrors `enumset::MixedValue<T>`.
pub struct MixedValue<T> {
    pub kind: MixedValueKind,
    pub known: T?,
    pub unknown_bit: usize,

    /// Constructs a known variant value.
    pub static fn fromKnown(v: T): MixedValue<T> {
        return MixedValue<T> { kind: .Known, known: v, unknown_bit: 0 };
    }

    /// Constructs an unknown bit-index value.
    pub static fn fromUnknown(bit: usize): MixedValue<T> {
        return MixedValue<T> { kind: .Unknown, known: null, unknown_bit: bit };
    }

    /// Returns true if this value represents a known variant of `T`.
    pub fn isKnown(): bool {
        return _.kind == .Known;
    }

    /// Returns true if this value represents an unknown/reserved bit.
    pub fn isUnknown(): bool {
        return _.kind == .Unknown;
    }

    /// Returns the known variant if present, otherwise `null`.
    pub fn asKnown(): T? {
        return _.known;
    }

    /// Returns the unknown bit index if unknown, otherwise `null`.
    pub fn asUnknownBit(): usize? {
        if (_.kind == .Unknown) return _.unknown_bit;
        return null;
    }
}

/// Double-ended iterator over both known variants and unknown bit indices in a `MixedEnumSet<T>`.
/// Mirrors `enumset::MixedEnumSetIter<T>`.
pub struct MixedEnumSetIter<T> {
    pub const Meta = EnumMeta(T);
    pub const Repr = Meta.Repr;

    repr: Repr,

    pub static fn init(repr: Repr): MixedEnumSetIter<T> {
        return MixedEnumSetIter<T> { repr: repr };
    }

    pub fn len(): usize {
        return _.repr.countOnes();
    }

    pub fn isEmpty(): bool {
        return _.repr.isEmpty();
    }

    pub fn next(*_): MixedValue<T>? {
        if (idx := _.repr.firstBit()) {
            _.repr.removeBit(idx);
            if (v := Meta.tryFromBitIndex(idx)) {
                return MixedValue<T>.fromKnown(v);
            }
            return MixedValue<T>.fromUnknown(idx);
        }
        return null;
    }

    pub fn nextBack(*_): MixedValue<T>? {
        if (idx := _.repr.lastBit()) {
            _.repr.removeBit(idx);
            if (v := Meta.tryFromBitIndex(idx)) {
                return MixedValue<T>.fromKnown(v);
            }
            return MixedValue<T>.fromUnknown(idx);
        }
        return null;
    }
}

/// Bitset that stores both known `EnumSet<T>` variants AND preserves any unknown/future
/// protocol bits without truncation, mirroring `enumset::MixedEnumSet<T>`.
pub struct MixedEnumSet<T> {
    pub const Meta = EnumMeta(T);
    pub const Repr = Meta.Repr;

    repr: Repr = Repr.empty(),

    /// Creates an empty `MixedEnumSet<T>`.
    pub static fn empty(): MixedEnumSet<T> {
        return MixedEnumSet<T> { repr: Repr.empty() };
    }

    /// Creates a `MixedEnumSet<T>` containing all known variants (no unknown bits).
    pub static fn allKnown(): MixedEnumSet<T> {
        return MixedEnumSet<T> { repr: Meta.allMask() };
    }

    /// Creates a `MixedEnumSet<T>` with every bit in `Repr` set (known + unknown).
    pub static fn allBits(): MixedEnumSet<T> {
        return MixedEnumSet<T> { repr: Repr.allBits() };
    }

    /// Wraps a known `EnumSet<T>` into a `MixedEnumSet<T>`.
    pub static fn fromEnumSet(set: EnumSet<T>): MixedEnumSet<T> {
        return MixedEnumSet<T> { repr: set.asRepr() };
    }

    /// Creates a `MixedEnumSet<T>` from raw `Repr` bits, preserving all unknown bits.
    pub static fn fromRepr(raw: Repr): MixedEnumSet<T> {
        return MixedEnumSet<T> { repr: raw };
    }

    /// Creates a `MixedEnumSet<T>` from raw `u64` bits, preserving unknown bits within `BIT_WIDTH`.
    pub static fn fromU64Truncated(bits: u64): MixedEnumSet<T> {
        return MixedEnumSet<T> { repr: Repr.fromU64Truncated(bits) };
    }

    /// Returns the total number of set bits (known + unknown).
    pub fn len(): usize {
        return _.repr.countOnes();
    }

    /// Returns true if no bits (known or unknown) are set.
    pub fn isEmpty(): bool {
        return _.repr.isEmpty();
    }

    /// Returns the subset of known enum variants as an `EnumSet<T>`.
    pub fn known(): EnumSet<T> {
        return EnumSet<T>.fromReprTruncated(_.repr);
    }

    /// Returns a `Repr` containing only the unknown (out-of-range) bits.
    pub fn unknownBits(): Repr {
        return _.repr.bitAndNot(Meta.allMask());
    }

    /// Returns true if any unknown bits are set.
    pub fn hasUnknownBits(): bool {
        return !_.unknownBits().isEmpty();
    }

    /// Returns the number of unknown bits set.
    pub fn unknownCount(): usize {
        return _.unknownBits().countOnes();
    }

    /// Converts to `EnumSet<T>` if and only if no unknown bits are set; otherwise `null`.
    pub fn tryIntoEnumSet(): EnumSet<T>? {
        if (_.hasUnknownBits()) return null;
        return _.known();
    }

    /// Strips all unknown bits in-place.
    pub fn clearUnknownBits(*_) {
        _.repr = _.repr.bitAnd(Meta.allMask());
    }

    /// Returns true if known variant `v` is set.
    pub fn containsKnown(v: T): bool {
        return _.repr.hasBit(Meta.toBitIndex(v));
    }

    /// Returns true if raw bit index `bit` is set.
    pub fn containsBit(bit: usize): bool {
        return _.repr.hasBit(bit);
    }

    /// Inserts known variant `v`. Returns `true` if newly inserted.
    pub fn insertKnown(*_, v: T): bool {
        const idx = Meta.toBitIndex(v);
        const existed = _.repr.hasBit(idx);
        _.repr.addBit(idx);
        return !existed;
    }

    /// Inserts raw bit index `bit` (known or unknown). Returns `true` if newly inserted.
    pub fn insertBit(*_, bit: usize): bool {
        if (bit >= Meta.BIT_WIDTH) return false;
        const existed = _.repr.hasBit(bit);
        _.repr.addBit(bit);
        return !existed;
    }

    /// Removes known variant `v`. Returns `true` if it was present.
    pub fn removeKnown(*_, v: T): bool {
        const idx = Meta.toBitIndex(v);
        const existed = _.repr.hasBit(idx);
        _.repr.removeBit(idx);
        return existed;
    }

    /// Removes raw bit index `bit`. Returns `true` if it was present.
    pub fn removeBit(*_, bit: usize): bool {
        if (bit >= Meta.BIT_WIDTH) return false;
        const existed = _.repr.hasBit(bit);
        _.repr.removeBit(bit);
        return existed;
    }

    /// Clears all bits (known and unknown).
    pub fn clear(*_) {
        _.repr = Repr.empty();
    }

    /// Returns the union of `self` and `other` (preserving unknown bits from both).
    pub fn unionWith(other: MixedEnumSet<T>): MixedEnumSet<T> {
        return MixedEnumSet<T> { repr: _.repr.bitOr(other.repr) };
    }

    /// Returns the intersection of `self` and `other`.
    pub fn intersection(other: MixedEnumSet<T>): MixedEnumSet<T> {
        return MixedEnumSet<T> { repr: _.repr.bitAnd(other.repr) };
    }

    /// Returns the set difference (`self \ other`).
    pub fn difference(other: MixedEnumSet<T>): MixedEnumSet<T> {
        return MixedEnumSet<T> { repr: _.repr.bitAndNot(other.repr) };
    }

    /// Returns the symmetric difference (`self ^ other`).
    pub fn symmetricDifference(other: MixedEnumSet<T>): MixedEnumSet<T> {
        return MixedEnumSet<T> { repr: _.repr.bitXor(other.repr) };
    }

    /// Returns the complement across all bits in `Repr`.
    pub fn complementAllBits(): MixedEnumSet<T> {
        return MixedEnumSet<T> { repr: _.repr.bitNot() };
    }

    /// Returns true if `self` and `other` have identical known and unknown bits.
    pub fn eql(other: MixedEnumSet<T>): bool {
        return _.repr.eql(other.repr);
    }

    /// Returns true if `self` is a subset of `other` (across both known and unknown bits).
    pub fn isSubset(other: MixedEnumSet<T>): bool {
        return _.repr.bitAndNot(other.repr).isEmpty();
    }

    /// Returns true if `self` and `other` share no bits.
    pub fn isDisjoint(other: MixedEnumSet<T>): bool {
        return _.repr.bitAnd(other.repr).isEmpty();
    }

    /// Returns the raw `Repr`.
    pub fn asRepr(): Repr {
        return _.repr;
    }

    /// Returns the raw bits as `u64` (truncated).
    pub fn asU64Truncated(): u64 {
        return _.repr.toU64Truncated();
    }

    /// Returns a double-ended iterator yielding `MixedValue<T>` items.
    pub fn iter(): MixedEnumSetIter<T> {
        return MixedEnumSetIter<T>.init(_.repr);
    }
}
