// packages/enum-map/src/map.cp — Compact array-backed EnumMap<K, V>
// Mirrors crates.io/enum-map src/lib.rs and src/enum_map_impls.rs.

const std = @import("std");
import {
    EnumMapError,
    Ordering,
    Entry,
    InitGuard,
    EnumStorage,
    enumLen,
    intoUsize,
    fromUsize,
    compareValues,
    hashValueBytes,
} from "./internal.cp";
import {
    Iter,
    IterMut,
    IntoIter,
    Values,
    ValuesMut,
    IntoValues,
    Keys,
} from "./iter.cp";

/// An enum mapping backed by a compact fixed-size array `[enumLen(K)]V`.
/// Every variant of `K` maps to a unique slot in O(1) with zero heap allocation.
pub struct EnumMap<K, V> {
    pub array: EnumStorage(K, V);

    /// Creates an `EnumMap<K, V>` where every variant is initialized to `default_val`.
    pub static fn init(default_val: V): EnumMap<K, V> {
        const N = comptime enumLen(K);
        return EnumMap<K, V> {
            array: [default_val; N],
        };
    }

    /// Creates a zero-initialized `EnumMap<K, V>` (`std.mem.zeroes`).
    pub static fn default(): EnumMap<K, V> {
        return EnumMap<K, V> {
            array: std.mem.zeroes(EnumStorage(K, V)),
        };
    }

    /// Creates an `EnumMap<K, V>` directly from its backing array.
    pub static fn fromArray(arr: EnumStorage(K, V)): EnumMap<K, V> {
        return EnumMap<K, V> { array: arr };
    }

    /// Creates an `EnumMap<K, V>` by invoking `cb(key)` for each variant in order.
    pub static fn fromFn(cb: fn (K) V): EnumMap<K, V> {
        let m = EnumMap<K, V> { array: undefined };
        let guard = InitGuard<K, V>.init(&m.array);
        while (!guard.isComplete()) {
            const k = guard.currentKey();
            guard.push(cb(k));
        }
        return m;
    }

    /// Creates an `EnumMap<K, V>` by invoking fallible `cb(key)` for each variant.
    pub static fn tryFromFn(cb: auto): EnumMap<K, V> ! EnumMapError {
        let m = EnumMap<K, V> { array: undefined };
        let guard = InitGuard<K, V>.init(&m.array);
        while (!guard.isComplete()) {
            const k = guard.currentKey();
            const v = cb(k)?;
            guard.push(v);
        }
        return m;
    }

    /// Creates an `EnumMap<K, V>` initialized with `fallback`, then populated from `entries`.
    pub static fn fromEntries(entries: []const Entry<K, V>, fallback: V): EnumMap<K, V> {
        let m = EnumMap<K, V>.init(fallback);
        for (e of entries) {
            m.set(e.key, e.value);
        }
        return m;
    }

    /// Returns the number of entries in the map (always equal to `enumLen(K)`).
    pub fn len(): usize {
        return enumLen(K);
    }

    /// Returns `true` if `K` has zero variants.
    pub fn isEmpty(): bool {
        return enumLen(K) == 0;
    }

    /// Returns the value stored for `key` (by value copy).
    pub fn get(key: K): V {
        return _.array[intoUsize(K, key)];
    }

    /// Returns a const pointer to the value stored for `key`.
    pub fn getPtr(*_, key: K): *const V {
        return &_.array[intoUsize(K, key)];
    }

    /// Returns a mutable pointer to the value stored for `key`.
    pub fn getMut(*_, key: K): *V {
        return &_.array[intoUsize(K, key)];
    }

    /// Stores `val` at `key`.
    pub fn set(*_, key: K, val: V) {
        _.array[intoUsize(K, key)] = val;
    }

    /// Replaces the value at `key` with `val` and returns the previous value.
    pub fn replace(*_, key: K, val: V): V {
        const idx = intoUsize(K, key);
        const prev = _.array[idx];
        _.array[idx] = val;
        return prev;
    }

    /// Swaps the values stored at keys `a` and `b`.
    pub fn swap(*_, a: K, b: K) {
        const ia = intoUsize(K, a);
        const ib = intoUsize(K, b);
        const tmp = _.array[ia];
        _.array[ia] = _.array[ib];
        _.array[ib] = tmp;
    }

    /// Resets every slot to `default_val`.
    pub fn clear(*_, default_val: V) {
        for (i of 0..enumLen(K)) {
            _.array[i] = default_val;
        }
    }

    /// Resets every slot to zeroed default (`std.mem.zeroes(V)`).
    pub fn clearZero(*_) {
        _.array = std.mem.zeroes(EnumStorage(K, V));
    }

    /// Fills every slot with `val`.
    pub fn fill(*_, val: V) {
        _.clear(val);
    }

    /// Returns a copy of the underlying `[enumLen(K)]V` array.
    pub fn intoArray(): EnumStorage(K, V) {
        return _.array;
    }

    /// Returns a const pointer to the underlying array.
    pub fn asArray(*_): *const EnumStorage(K, V) {
        return &_.array;
    }

    /// Returns a mutable pointer to the underlying array.
    pub fn asMutArray(*_): *EnumStorage(K, V) {
        return &_.array;
    }

    /// Returns a const slice of all stored values in variant order.
    pub fn asSlice(*_): []const V {
        return &_.array;
    }

    /// Returns a mutable slice of all stored values in variant order.
    pub fn asMutSlice(*_): []V {
        return &_.array;
    }

    /// Returns a shallow copy of this map.
    pub fn clone(): EnumMap<K, V> {
        return EnumMap<K, V> { array: _.array };
    }

    /// Applies `entries` into this map, overwriting matching keys (mirrors `Extend`).
    pub fn extend(*_, entries: []const Entry<K, V>) {
        for (e of entries) {
            _.array[intoUsize(K, e.key)] = e.value;
        }
    }

    /// Transforms every entry `(key, value)` into a new `EnumMap<K, T>`.
    pub fn map(comptime T: type, f: fn (K, V) T): EnumMap<K, T> {
        let out = EnumMap<K, T> { array: undefined };
        for (i of 0..enumLen(K)) {
            out.array[i] = f(fromUsize(K, i), _.array[i]);
        }
        return out;
    }

    /// Fallibly transforms every entry `(key, value)` into a new `EnumMap<K, T>`.
    pub fn tryMap(comptime T: type, f: auto): EnumMap<K, T> ! EnumMapError {
        let out = EnumMap<K, T> { array: undefined };
        for (i of 0..enumLen(K)) {
            out.array[i] = f(fromUsize(K, i), _.array[i])?;
        }
        return out;
    }

    /// Reduces all `(key, value)` pairs into a single accumulator value.
    pub fn fold(comptime Acc: type, initial: Acc, f: fn (Acc, K, V) Acc): Acc {
        let acc = initial;
        for (i of 0..enumLen(K)) {
            acc = f(acc, fromUsize(K, i), _.array[i]);
        }
        return acc;
    }

    /// Returns `true` if `pred(key, value)` holds for at least one entry.
    pub fn any(pred: fn (K, V) bool): bool {
        for (i of 0..enumLen(K)) {
            if (pred(fromUsize(K, i), _.array[i])) return true;
        }
        return false;
    }

    /// Returns `true` if `pred(key, value)` holds for every entry.
    pub fn all(pred: fn (K, V) bool): bool {
        for (i of 0..enumLen(K)) {
            if (!pred(fromUsize(K, i), _.array[i])) return false;
        }
        return true;
    }

    /// Finds the first key whose value equals `target`, or `null` if none match.
    pub fn findKey(target: V): K? {
        for (i of 0..enumLen(K)) {
            if (std.meta.eql(_.array[i], target)) {
                return fromUsize(K, i);
            }
        }
        return null;
    }

    /// Element-wise equality comparison (`PartialEq` / `Eq`).
    pub fn eql(other: EnumMap<K, V>): bool {
        for (i of 0..enumLen(K)) {
            if (!std.meta.eql(_.array[i], other.array[i])) return false;
        }
        return true;
    }

    /// Lexicographical comparison in variant order (`Ord` / `PartialOrd`).
    pub fn cmp(other: EnumMap<K, V>): Ordering {
        for (i of 0..enumLen(K)) {
            const ord = compareValues(V, _.array[i], other.array[i]);
            if (ord != Ordering.Equal) return ord;
        }
        return Ordering.Equal;
    }

    pub fn lt(other: EnumMap<K, V>): bool { return _.cmp(other) == Ordering.Less; }
    pub fn le(other: EnumMap<K, V>): bool { return _.cmp(other) != Ordering.Greater; }
    pub fn gt(other: EnumMap<K, V>): bool { return _.cmp(other) == Ordering.Greater; }
    pub fn ge(other: EnumMap<K, V>): bool { return _.cmp(other) != Ordering.Less; }

    /// Computes a deterministic 64-bit FNV-1a hash across all values in variant order.
    pub fn hashCode(): u64 {
        let h: u64 = 14695981039346656037;
        for (i of 0..enumLen(K)) {
            h = hashValueBytes(V, h, _.array[i]);
        }
        return h;
    }

    /// Returns an immutable double-ended iterator over `(K, *const V)`.
    pub fn iter(*_): Iter<K, V> {
        return Iter<K, V>.init(&_.array);
    }

    /// Returns a mutable double-ended iterator over `(K, *V)`.
    pub fn iterMut(*_): IterMut<K, V> {
        return IterMut<K, V>.init(&_.array);
    }

    /// Returns an owning double-ended iterator over `(K, V)`.
    pub fn intoIter(): IntoIter<K, V> {
        return IntoIter<K, V>.init(_.array);
    }

    /// Returns an immutable double-ended iterator over `*const V`.
    pub fn values(*_): Values<V> {
        return Values<V>.init(&_.array);
    }

    /// Returns a mutable double-ended iterator over `*V`.
    pub fn valuesMut(*_): ValuesMut<V> {
        return ValuesMut<V>.init(&_.array);
    }

    /// Returns an owning double-ended iterator over `V`.
    pub fn intoValues(): IntoValues<K, V> {
        return IntoValues<K, V>.init(_.array);
    }

    /// Returns a double-ended iterator over all keys of `K`.
    pub static fn keys(): Keys<K> {
        return Keys<K>.init();
    }
}
