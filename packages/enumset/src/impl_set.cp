// Compact bitset-backed `EnumSet<T>` and double-ended `EnumSetIter<T>`
// mirroring `enumset/src/impl_set.rs`.

const std = @import("std");
import { EnumMeta } from "./traits.cp";

/// Double-ended iterator over the enum variants present in an `EnumSet<T>`.
/// Mirrors `enumset::EnumSetIter<T>`.
pub struct EnumSetIter<T> {
    pub const Meta = EnumMeta(T);
    pub const Repr = Meta.Repr;

    repr: Repr,

    /// Initializes an iterator over the bits of `repr`.
    pub static fn init(repr: Repr): EnumSetIter<T> {
        return EnumSetIter<T> { repr: repr };
    }

    /// Returns the number of remaining elements in the iterator.
    pub fn len(): usize {
        return _.repr.countOnes();
    }

    /// Returns true if no elements remain.
    pub fn isEmpty(): bool {
        return _.repr.isEmpty();
    }

    /// Pops and returns the lowest-indexed remaining variant, or `null`.
    pub fn next(*_): T? {
        if (idx := _.repr.firstBit()) {
            _.repr.removeBit(idx);
            return Meta.fromBitIndex(idx);
        }
        return null;
    }

    /// Pops and returns the highest-indexed remaining variant, or `null`.
    pub fn nextBack(*_): T? {
        if (idx := _.repr.lastBit()) {
            _.repr.removeBit(idx);
            return Meta.fromBitIndex(idx);
        }
        return null;
    }

    /// Peeks at the lowest-indexed remaining variant without consuming it.
    pub fn peek(): T? {
        if (idx := _.repr.firstBit()) {
            return Meta.fromBitIndex(idx);
        }
        return null;
    }

    /// Peeks at the highest-indexed remaining variant without consuming it.
    pub fn peekBack(): T? {
        if (idx := _.repr.lastBit()) {
            return Meta.fromBitIndex(idx);
        }
        return null;
    }

    /// Consumes the iterator and returns the count of remaining elements.
    pub fn count(*_): usize {
        const n = _.repr.countOnes();
        _.repr = Repr.empty();
        return n;
    }
}

/// Compact bitset-backed set of enum variants `T`, mirroring `enumset::EnumSet<T>`.
///
/// Automatically selects the smallest backing integer (`u8`, `u16`, `u32`, `u64`, `u128`)
/// or multi-word array (`ArrayRepr4`, `ArrayRepr8`) based on `@typeInfo(T).@"enum".fields.len`.
pub struct EnumSet<T> {
    pub const Meta = EnumMeta(T);
    pub const Repr = Meta.Repr;
    pub const VARIANT_COUNT: usize = Meta.VARIANT_COUNT;

    repr: Repr = Repr.empty(),

    /// Creates an empty `EnumSet<T>`.
    pub static fn empty(): EnumSet<T> {
        return EnumSet<T> { repr: Repr.empty() };
    }

    /// Alias for `empty()` matching `EnumSet::new()`.
    pub static fn new(): EnumSet<T> {
        return EnumSet<T>.empty();
    }

    /// Creates an `EnumSet<T>` containing every declared variant of `T`.
    pub static fn all(): EnumSet<T> {
        return EnumSet<T> { repr: Meta.allMask() };
    }

    /// Creates an `EnumSet<T>` containing only the single variant `v`.
    pub static fn only(v: T): EnumSet<T> {
        return EnumSet<T> { repr: Repr.singleBit(Meta.toBitIndex(v)) };
    }

    /// Creates an `EnumSet<T>` from a slice of variants.
    pub static fn fromSlice(items: []const T): EnumSet<T> {
        let s = EnumSet<T>.empty();
        for (item of items) {
            * = s.insert(item);
        }
        return s;
    }

    /// Creates an `EnumSet<T>` from a raw `Repr`, returning `null` if any unknown bits are set.
    pub static fn tryFromRepr(raw: Repr): EnumSet<T>? {
        const mask = Meta.allMask();
        if (!raw.bitAndNot(mask).isEmpty()) {
            return null;
        }
        return EnumSet<T> { repr: raw };
    }

    /// Creates an `EnumSet<T>` from a raw `Repr`, silently truncating any unknown bits.
    pub static fn fromReprTruncated(raw: Repr): EnumSet<T> {
        return EnumSet<T> { repr: raw.bitAnd(Meta.allMask()) };
    }

    /// Creates an `EnumSet<T>` from a `u64` bitmask, returning `null` if any invalid bits are set.
    pub static fn tryFromU64(bits: u64): EnumSet<T>? {
        const repr = Repr.fromU64Truncated(bits);
        if (repr.toU64Truncated() != bits) return null;
        return EnumSet<T>.tryFromRepr(repr);
    }

    /// Creates an `EnumSet<T>` from a `u64` bitmask, truncating invalid/out-of-range bits.
    pub static fn fromU64Truncated(bits: u64): EnumSet<T> {
        return EnumSet<T>.fromReprTruncated(Repr.fromU64Truncated(bits));
    }

    /// Creates an `EnumSet<T>` from a `u128` bitmask, truncating invalid/out-of-range bits.
    pub static fn fromU128Truncated(bits: u128): EnumSet<T> {
        return EnumSet<T>.fromReprTruncated(Repr.fromU128Truncated(bits));
    }

    /// Creates an `EnumSet<T>` from a `u32` bitmask, truncating invalid/out-of-range bits.
    pub static fn fromU32Truncated(bits: u32): EnumSet<T> {
        return EnumSet<T>.fromU64Truncated(@intCast(bits));
    }

    /// Creates an `EnumSet<T>` from a `u16` bitmask, truncating invalid/out-of-range bits.
    pub static fn fromU16Truncated(bits: u16): EnumSet<T> {
        return EnumSet<T>.fromU64Truncated(@intCast(bits));
    }

    /// Creates an `EnumSet<T>` from a `u8` bitmask, truncating invalid/out-of-range bits.
    pub static fn fromU8Truncated(bits: u8): EnumSet<T> {
        return EnumSet<T>.fromU64Truncated(@intCast(bits));
    }

    /// Returns the number of elements in the set.
    pub fn len(): usize {
        return _.repr.countOnes();
    }

    /// Returns true if the set contains no elements.
    pub fn isEmpty(): bool {
        return _.repr.isEmpty();
    }

    /// Returns true if the set contains every declared variant of `T`.
    pub fn isAll(): bool {
        return _.repr.eql(Meta.allMask());
    }

    /// Returns the total number of variants in `T`.
    pub static fn variantCount(): usize {
        return VARIANT_COUNT;
    }

    /// Returns true if the set contains variant `v`.
    pub fn contains(v: T): bool {
        return _.repr.hasBit(Meta.toBitIndex(v));
    }

    /// Returns true if `self` and `other` have no elements in common.
    pub fn isDisjoint(other: EnumSet<T>): bool {
        return _.repr.bitAnd(other.repr).isEmpty();
    }

    /// Returns true if every element of `self` is also in `other`.
    pub fn isSubset(other: EnumSet<T>): bool {
        return _.repr.bitAndNot(other.repr).isEmpty();
    }

    /// Returns true if `self` is a strict subset of `other` (`self ⊂ other`).
    pub fn isProperSubset(other: EnumSet<T>): bool {
        return _.isSubset(other) and !_.eql(other);
    }

    /// Returns true if every element of `other` is also in `self`.
    pub fn isSuperset(other: EnumSet<T>): bool {
        return other.isSubset(_.*);
    }

    /// Returns true if `self` is a strict superset of `other` (`self ⊃ other`).
    pub fn isProperSuperset(other: EnumSet<T>): bool {
        return other.isProperSubset(_.*);
    }

    /// Returns true if `self` and `other` contain the exact same variants.
    pub fn eql(other: EnumSet<T>): bool {
        return _.repr.eql(other.repr);
    }

    /// Lexicographical ordering of sets by their underlying bit representation.
    pub fn order(other: EnumSet<T>): std.math.Order {
        return _.repr.order(other.repr);
    }

    /// Returns the lowest-indexed variant in the set, or `null` if empty.
    pub fn first(): T? {
        if (idx := _.repr.firstBit()) {
            return Meta.fromBitIndex(idx);
        }
        return null;
    }

    /// Returns the highest-indexed variant in the set, or `null` if empty.
    pub fn last(): T? {
        if (idx := _.repr.lastBit()) {
            return Meta.fromBitIndex(idx);
        }
        return null;
    }

    /// Returns the `n`-th (0-indexed) variant in ascending order, or `null` if `n >= len()`.
    pub fn nth(n: usize): T? {
        let it = _.iter();
        let cur: usize = 0;
        while (v := it.next()) {
            if (cur == n) return v;
            cur += 1;
        }
        return null;
    }

    /// Returns the union of `self` and `other` (`self | other`).
    pub fn unionWith(other: EnumSet<T>): EnumSet<T> {
        return EnumSet<T> { repr: _.repr.bitOr(other.repr) };
    }

    /// Returns the intersection of `self` and `other` (`self & other`).
    pub fn intersection(other: EnumSet<T>): EnumSet<T> {
        return EnumSet<T> { repr: _.repr.bitAnd(other.repr) };
    }

    /// Returns the set difference (`self \ other`).
    pub fn difference(other: EnumSet<T>): EnumSet<T> {
        return EnumSet<T> { repr: _.repr.bitAndNot(other.repr) };
    }

    /// Returns the symmetric difference (`self ^ other`).
    pub fn symmetricDifference(other: EnumSet<T>): EnumSet<T> {
        return EnumSet<T> { repr: _.repr.bitXor(other.repr) };
    }

    /// Returns the complement (`all() \ self`), masked strictly to valid enum variants.
    pub fn complement(): EnumSet<T> {
        return EnumSet<T> { repr: _.repr.bitNot().bitAnd(Meta.allMask()) };
    }

    /// Inserts variant `v`. Returns `true` if `v` was newly inserted, `false` if already present.
    pub fn insert(*_, v: T): bool {
        const idx = Meta.toBitIndex(v);
        const existed = _.repr.hasBit(idx);
        _.repr.addBit(idx);
        return !existed;
    }

    /// Inserts all variants from `other` into `self` in-place.
    pub fn insertAll(*_, other: EnumSet<T>) {
        _.repr = _.repr.bitOr(other.repr);
    }

    /// Removes variant `v`. Returns `true` if `v` was present, `false` otherwise.
    pub fn remove(*_, v: T): bool {
        const idx = Meta.toBitIndex(v);
        const existed = _.repr.hasBit(idx);
        _.repr.removeBit(idx);
        return existed;
    }

    /// Removes all variants present in `other` from `self` in-place.
    pub fn removeAll(*_, other: EnumSet<T>) {
        _.repr = _.repr.bitAndNot(other.repr);
    }

    /// Toggles membership of variant `v` in-place, returning its new membership state.
    pub fn toggle(*_, v: T): bool {
        const idx = Meta.toBitIndex(v);
        _.repr.toggleBit(idx);
        return _.repr.hasBit(idx);
    }

    /// Clears all elements from the set.
    pub fn clear(*_) {
        _.repr = Repr.empty();
    }

    /// Removes and returns the lowest-indexed variant, or `null` if empty.
    pub fn popFirst(*_): T? {
        if (idx := _.repr.firstBit()) {
            _.repr.removeBit(idx);
            return Meta.fromBitIndex(idx);
        }
        return null;
    }

    /// Removes and returns the highest-indexed variant, or `null` if empty.
    pub fn popLast(*_): T? {
        if (idx := _.repr.lastBit()) {
            _.repr.removeBit(idx);
            return Meta.fromBitIndex(idx);
        }
        return null;
    }

    /// Retains only variants for which `pred(v)` returns `true`.
    pub fn retain(*_, pred: *const fn (T) bool) {
        let it = _.iter();
        while (v := it.next()) {
            if (!pred(v)) {
                * = _.remove(v);
            }
        }
    }

    /// Returns the underlying `Repr` bitset.
    pub fn asRepr(): Repr {
        return _.repr;
    }

    /// Returns the underlying bits as a `u64` (truncated if `BIT_WIDTH > 64`).
    pub fn asU64Truncated(): u64 {
        return _.repr.toU64Truncated();
    }

    /// Returns the underlying bits as a `u64`, or `null` if bits >= 64 are set.
    pub fn asU64(): u64? {
        return _.repr.toU64();
    }

    /// Returns the underlying bits as a `u32` (truncated).
    pub fn asU32Truncated(): u32 {
        return @truncate(_.repr.toU64Truncated());
    }

    /// Returns the underlying bits as a `u16` (truncated).
    pub fn asU16Truncated(): u16 {
        return @truncate(_.repr.toU64Truncated());
    }

    /// Returns the underlying bits as a `u8` (truncated).
    pub fn asU8Truncated(): u8 {
        return @truncate(_.repr.toU64Truncated());
    }

    /// Returns a 64-bit hash of the set.
    pub fn hash64(): u64 {
        return _.repr.hash64();
    }

    /// Copies all present variants into `out` in ascending order, returning the slice written.
    pub fn toSlice(out: []T): []T {
        let count: usize = 0;
        let it = _.iter();
        while (v := it.next()) {
            if (count >= out.len) break;
            out[count] = v;
            count += 1;
        }
        return out[0..count];
    }

    /// Formats the set as `EnumSet(A | B | C)` (or `EnumSet()` when empty) into `buf`.
    pub fn format(buf: []u8): ![]const u8 {
        const prefix = "EnumSet(";
        if (buf.len < prefix.len + 1) return error.NoSpaceLeft;
        @memcpy(buf[0..prefix.len], prefix);
        let pos: usize = prefix.len;
        let it = _.iter();
        let first_item = true;
        while (v := it.next()) {
            const name = Meta.variantName(v);
            const sep_len: usize = if (first_item) 0 else 3;
            if (pos + sep_len + name.len + 1 > buf.len) return error.NoSpaceLeft;
            if (!first_item) {
                @memcpy(buf[pos..pos + 3], " | ");
                pos += 3;
            }
            @memcpy(buf[pos..pos + name.len], name);
            pos += name.len;
            first_item = false;
        }
        buf[pos] = ')';
        pos += 1;
        return buf[0..pos];
    }

    /// Returns a double-ended iterator over all variants in the set.
    pub fn iter(): EnumSetIter<T> {
        return EnumSetIter<T>.init(_.repr);
    }
}
