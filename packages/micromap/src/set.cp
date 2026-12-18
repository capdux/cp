// Fixed-capacity stack-allocated linear-search set (`Set(T, N)`), backed by `Map(T, void, N)`.
// Ported 1:1 from Rust `micromap` 0.3.0 (`src/set.rs`, `ctors.rs`, `methods.rs`,
// `bitand.rs`, `sub.rs`, `eq.rs`, `extend.rs`, `from.rs`, `clone.rs`, `debug.rs`,
// `display.rs`, `serialization.rs`).

const std = @import("std");
import {
    MicroMapError,
    appendDebugValue,
    appendDisplayValue,
} from "./common.cp";
import * as map_mod from "./map.cp";
import {
    SetDifferenceIter,
    SetDrainIter,
    SetIntersectionIter,
    SetIntoIter,
    SetIter,
    SetSymmetricDifferenceIter,
    SetUnionIter,
} from "./set_ops.cp";

/// A fast, stack-allocated, fixed-capacity set backed by `Map(T, void, N)`.
/// Mirrors Rust `micromap::Set<T, N>`.
pub fn Set(comptime T: type, comptime N: usize): type {
    const InnerMap = map_mod.Map(T, void, N);
    return struct {
        const Self = @This();

        map: InnerMap,

        /// Creates a new empty `Set(T, N)`.
        pub static fn new(): Self {
            return Self{
                map: InnerMap.new(),
            };
        }

        /// Creates a new empty `Set(T, N)` (`Default` trait equivalent).
        pub static fn default(): Self {
            return Self.new();
        }

        /// Builds a `Set(T, N)` from a fixed-size array of elements.
        /// Mirrors `impl<T, const N: usize> From<[T; N]> for Set<T, N>`.
        pub static fn fromArray(comptime M: usize, items: [M]T): Self {
            let s = Self.new();
            for (item of items) {
                * = s.insert(item);
            }
            return s;
        }

        /// Builds a `Set(T, N)` from a slice of elements, asserting capacity.
        pub static fn fromSlice(items: []const T): Self {
            let s = Self.new();
            for (item of items) {
                * = s.insert(item);
            }
            return s;
        }

        /// Builds a `Set(T, N)` from a slice, returning `CapacityExceeded` if unique items exceed `N`.
        pub static fn fromSliceChecked(items: []const T): MicroMapError!Self {
            let s = Self.new();
            for (item of items) {
                * = try s.insertChecked(item);
            }
            return s;
        }

        /// Returns a value copy of this set (`Clone` trait equivalent).
        pub fn clone(): Self {
            return Self{
                map: _.map.clone(),
            };
        }

        /// Returns the number of elements in the set.
        pub fn len(): usize {
            return _.map.len();
        }

        /// Returns the compile-time fixed capacity `N` of the set.
        pub fn capacity(): usize {
            * = _;
            return N;
        }

        /// Returns `true` if the set contains no elements.
        pub fn isEmpty(): bool {
            return _.map.isEmpty();
        }

        /// Returns `true` if the set has reached its fixed capacity `N`.
        pub fn isFull(): bool {
            return _.map.isFull();
        }

        /// Returns how many additional unique elements can still be inserted.
        pub fn remainingCapacity(): usize {
            return _.map.remainingCapacity();
        }

        /// Removes all elements from the set.
        pub fn clear(*_) {
            _.map.clear();
        }

        /// Returns `true` if the set contains a value equal to `k`.
        pub fn contains(k: T): bool {
            return _.map.containsKey(k);
        }

        /// Returns an immutable pointer to the stored element equal to `k`, or `null`.
        pub fn get(k: T): (*const T)? {
            if (kv := _.map.getKeyValue(k)) {
                return kv.key;
            }
            return null;
        }

        /// Returns a copy of the stored element equal to `k`, or `null`.
        pub fn getVal(k: T): T? {
            if (ptr := _.get(k)) {
                return ptr.*;
            }
            return null;
        }

        /// Adds a value to the set.
        /// Returns `true` if the value was newly inserted, `false` if it was already present.
        /// Asserts that `len() < N` when inserting a new element.
        static fn unitVal() {}

        pub fn insert(*_, k: T): bool {
            return _.map.insert(k, unitVal()) == null;
        }

        /// Attempts to insert `k` without panicking on overflow.
        /// Returns `null` if inserted or already present, or returns `k` back if the set was full.
        /// Mirrors Rust `Set::checked_insert`.
        pub fn checkedInsert(*_, k: T): T? {
            if (_.map.containsKey(k)) {
                return null;
            }
            if (_.map.isFull()) {
                return k;
            }
            * = _.map.insert(k, {});
            return null;
        }

        /// Error-returning checked insert: returns `true` if newly inserted, `false` if already present,
        /// or `CapacityExceeded` if full.
        pub fn insertChecked(*_, k: T): MicroMapError!bool {
            const prev = try _.map.insertChecked(k, {});
            return prev == null;
        }

        /// Adds `value` to the set, replacing any existing equal element and returning it.
        /// Mirrors Rust `Set::replace`.
        pub fn replace(*_, value: T): T? {
            if (prev := _.map.insertKeyValue(value, {})) {
                return prev.key;
            }
            return null;
        }

        /// Removes a value from the set. Returns `true` if the value was present.
        pub fn remove(*_, k: T): bool {
            return _.map.remove(k) != null;
        }

        /// Removes and returns the stored element equal to `k`, if any.
        /// Mirrors Rust `Set::take`.
        pub fn take(*_, k: T): T? {
            if (pair := _.map.removeEntry(k)) {
                return pair.key;
            }
            return null;
        }

        /// Retains only the elements specified by `predicate(&elem)`.
        /// Mirrors Rust `Set::retain`.
        pub fn retain(*_, predicate: fn(*const T) bool) {
            let i: usize = 0;
            while (i < _.map.count) {
                if (predicate(&_.map.pairs[i].key)) {
                    i += 1;
                } else {
                    * = _.map.swapRemoveIndex(i);
                }
            }
        }

        /// Context-carrying variant of `retain`.
        pub fn retainCtx(*_, comptime Ctx: type, ctx: *Ctx, predicate: fn(*Ctx, *const T) bool) {
            let i: usize = 0;
            while (i < _.map.count) {
                if (predicate(ctx, &_.map.pairs[i].key)) {
                    i += 1;
                } else {
                    * = _.map.swapRemoveIndex(i);
                }
            }
        }

        /// Extends this set with all elements from `items`.
        pub fn extendFromSlice(*_, items: []const T): MicroMapError!void {
            for (item of items) {
                * = try _.insertChecked(item);
            }
        }

        /// Extends this set with all elements from another `Set(T, M)`.
        pub fn extendFromSet(*_, comptime M: usize, other: *const Set(T, M)): MicroMapError!void {
            for (i of 0..other.map.count) {
                * = try _.insertChecked(other.map.pairs[i].key);
            }
        }

        /// Returns `true` if `self` has no elements in common with `other`.
        /// Mirrors Rust `Set::is_disjoint`.
        pub fn isDisjoint(comptime M: usize, other: *const Set(T, M)): bool {
            if (_.len() <= other.len()) {
                for (i of 0.._.map.count) {
                    if (other.contains(_.map.pairs[i].key)) {
                        return false;
                    }
                }
            } else {
                for (i of 0..other.map.count) {
                    if (_.contains(other.map.pairs[i].key)) {
                        return false;
                    }
                }
            }
            return true;
        }

        /// Returns `true` if `self` is a subset of `other` (every element of `self` is in `other`).
        /// Mirrors Rust `Set::is_subset`.
        pub fn isSubset(comptime M: usize, other: *const Set(T, M)): bool {
            if (_.len() > other.len()) {
                return false;
            }
            for (i of 0.._.map.count) {
                if (!other.contains(_.map.pairs[i].key)) {
                    return false;
                }
            }
            return true;
        }

        /// Returns `true` if `self` is a superset of `other` (every element of `other` is in `self`).
        /// Mirrors Rust `Set::is_superset`.
        pub fn isSuperset(comptime M: usize, other: *const Set(T, M)): bool {
            return other.isSubset(N, &_);
        }

        /// Returns `true` if `self` is a strict subset of `other` (`self ⊂ other`).
        pub fn isProperSubset(comptime M: usize, other: *const Set(T, M)): bool {
            return _.len() < other.len() && _.isSubset(M, other);
        }

        /// Returns `true` if `self` is a strict superset of `other` (`self ⊃ other`).
        pub fn isProperSuperset(comptime M: usize, other: *const Set(T, M)): bool {
            return _.len() > other.len() && _.isSuperset(M, other);
        }

        /// Returns a new `Set(T, N)` containing only elements satisfying `predicate`.
        pub fn filter(predicate: fn(*const T) bool): Self {
            let out = Self.new();
            for (i of 0.._.map.count) {
                const elem = _.map.pairs[i].key;
                if (predicate(&elem)) {
                    * = out.insert(elem);
                }
            }
            return out;
        }

        /// Copies elements into `dest` and returns the number of elements written.
        pub fn copyToSlice(dest: []T): usize {
            const n = @min(_.map.count, dest.len);
            for (i of 0..n) {
                dest[i] = _.map.pairs[i].key;
            }
            return n;
        }

        /// Returns a new `Set(T, N)` containing the intersection `self & other`.
        /// Mirrors Rust `impl BitAnd<&Set<T, M>> for &Set<T, N>`.
        pub fn bitAnd(*_, comptime M: usize, other: *const Set(T, M)): Self {
            let out = Self.new();
            let it = _.intersection(M, other);
            while (item := it.next()) {
                * = out.insert(item.*);
            }
            return out;
        }

        /// Returns a new `Set(T, N)` containing the difference `self - other`.
        /// Mirrors Rust `impl Sub<&Set<T, M>> for &Set<T, N>`.
        pub fn sub(*_, comptime M: usize, other: *const Set(T, M)): Self {
            let out = Self.new();
            let it = _.difference(M, other);
            while (item := it.next()) {
                * = out.insert(item.*);
            }
            return out;
        }

        /// Returns a new `Set(T, N + M)` containing the union `self | other`.
        pub fn bitOr(*_, comptime M: usize, other: *const Set(T, M)): Set(T, N + M) {
            let out = Set(T, N + M).new();
            let it = _.unionIter(M, other);
            while (item := it.next()) {
                * = out.insert(item.*);
            }
            return out;
        }

        /// Returns a new `Set(T, N + M)` containing the symmetric difference `self ^ other`.
        pub fn bitXor(*_, comptime M: usize, other: *const Set(T, M)): Set(T, N + M) {
            let out = Set(T, N + M).new();
            let it = _.symmetricDifference(M, other);
            while (item := it.next()) {
                * = out.insert(item.*);
            }
            return out;
        }

        /// Returns an immutable double-ended iterator visiting all elements.
        pub fn iter(): SetIter(T, N) {
            return SetIter(T, N).init(&_.map.pairs, _.map.count);
        }

        /// Converts this set into an owning double-ended iterator over elements.
        pub fn intoIter(): SetIntoIter(T, N) {
            return SetIntoIter(T, N).init(_.map.pairs, _.map.count);
        }

        /// Clears the set, returning all elements as a draining iterator.
        pub fn drain(*_): SetDrainIter(T, N) {
            return SetDrainIter(T, N).init(&_.map.pairs, &_.map.count);
        }

        /// Returns a lazy iterator over elements in `self` that are not in `other`.
        pub fn difference(*_, comptime M: usize, other: *const Set(T, M)): SetDifferenceIter(T, N, M) {
            return SetDifferenceIter(T, N, M).init(
                &_.map.pairs,
                _.map.count,
                &other.map.pairs,
                other.map.count,
            );
        }

        /// Returns a lazy iterator over elements present in both `self` and `other`.
        pub fn intersection(*_, comptime M: usize, other: *const Set(T, M)): SetIntersectionIter(T, N, M) {
            return SetIntersectionIter(T, N, M).init(
                &_.map.pairs,
                _.map.count,
                &other.map.pairs,
                other.map.count,
            );
        }

        /// Returns a lazy iterator over elements in `self` or `other` without duplicates.
        pub fn unionIter(*_, comptime M: usize, other: *const Set(T, M)): SetUnionIter(T, N, M) {
            return SetUnionIter(T, N, M).init(
                &_.map.pairs,
                _.map.count,
                &other.map.pairs,
                other.map.count,
            );
        }

        /// Returns a lazy iterator over elements in `self` or `other` but not both.
        pub fn symmetricDifference(
            *_,
            comptime M: usize,
            other: *const Set(T, M),
        ): SetSymmetricDifferenceIter(T, N, M) {
            return SetSymmetricDifferenceIter(T, N, M).init(
                &_.map.pairs,
                _.map.count,
                &other.map.pairs,
                other.map.count,
            );
        }

        /// Order-independent equality check against another `Set(T, M)`.
        pub fn eql(comptime M: usize, other: *const Set(T, M)): bool {
            return _.map.eql(M, &other.map);
        }

        /// Formats the set in Rust Display style: `{a, b, c}`.
        pub fn formatDisplay(alloc: std.mem.Allocator): ![]u8 {
            let out: std.ArrayListUnmanaged(u8) = .empty;
            errdefer out.deinit(alloc);
            try out.append(alloc, '{');
            for (i of 0.._.map.count) {
                if (i > 0) try out.appendSlice(alloc, ", ");
                try appendDisplayValue(T, alloc, &out, _.map.pairs[i].key);
            }
            try out.append(alloc, '}');
            return try out.toOwnedSlice(alloc);
        }

        /// Formats the set in Rust Debug style: `{a, b, c}` with quoted strings.
        pub fn formatDebug(alloc: std.mem.Allocator): ![]u8 {
            let out: std.ArrayListUnmanaged(u8) = .empty;
            errdefer out.deinit(alloc);
            try out.append(alloc, '{');
            for (i of 0.._.map.count) {
                if (i > 0) try out.appendSlice(alloc, ", ");
                try appendDebugValue(T, alloc, &out, _.map.pairs[i].key);
            }
            try out.append(alloc, '}');
            return try out.toOwnedSlice(alloc);
        }

        /// Serializes the set as a JSON array `[a, b, c]`.
        /// Mirrors Rust `serde::Serialize` for `Set<T, N>`.
        pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
            let out: std.ArrayListUnmanaged(u8) = .empty;
            errdefer out.deinit(alloc);
            try out.append(alloc, '[');
            for (i of 0.._.map.count) {
                if (i > 0) try out.append(alloc, ',');
                try appendDebugValue(T, alloc, &out, _.map.pairs[i].key);
            }
            try out.append(alloc, ']');
            return try out.toOwnedSlice(alloc);
        }
    };
}
