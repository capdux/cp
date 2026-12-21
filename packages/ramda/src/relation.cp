// Ramda 0.32.0 — Relation Module
// Covers: equals, identical, eqBy, clamp, gt, gte, lt, lte, min, max, minBy, maxBy,
// ascend, descend, ascendNatural, descendNatural, comparator, sortWith, innerJoin,
// difference, differenceWith, symmetricDifference, symmetricDifferenceWith,
// intersection, union, unionWith, pathEq, propEq, countBy, count.

import {
    RValue,
    ObjEntry,
    PathSegment,
    equals,
    identical,
    compareValues,
    getEntry,
    normalizeIndex,
} from "./value.cp";
import { isDigit, strEq } from "cap:ascii";
const std = @import("std");

// ============================================================================
// Ordering & Comparison Primitives
// ============================================================================

/// Returns `true` if the first argument is greater than the second (`R.gt`).
pub fn gt(comptime T: type, a: T, b: T): bool {
    return a > b;
}

/// Returns `true` if the first argument is greater than or equal to the second (`R.gte`).
pub fn gte(comptime T: type, a: T, b: T): bool {
    return a >= b;
}

/// Returns `true` if the first argument is less than the second (`R.lt`).
pub fn lt(comptime T: type, a: T, b: T): bool {
    return a < b;
}

/// Returns `true` if the first argument is less than or equal to the second (`R.lte`).
pub fn lte(comptime T: type, a: T, b: T): bool {
    return a <= b;
}

/// `RValue` ordering comparisons.
pub fn gtV(a: RValue, b: RValue): bool {
    return compareValues(a, b) > 0;
}

pub fn gteV(a: RValue, b: RValue): bool {
    return compareValues(a, b) >= 0;
}

pub fn ltV(a: RValue, b: RValue): bool {
    return compareValues(a, b) < 0;
}

pub fn lteV(a: RValue, b: RValue): bool {
    return compareValues(a, b) <= 0;
}

/// Returns the smaller of its two arguments (`R.min`).
pub fn min(comptime T: type, a: T, b: T): T {
    return if (b < a) b else a;
}

/// Returns the larger of its two arguments (`R.max`).
pub fn max(comptime T: type, a: T, b: T): T {
    return if (b > a) b else a;
}

/// `RValue` `min` and `max`.
pub fn minV(a: RValue, b: RValue): RValue {
    return if (compareValues(b, a) < 0) b else a;
}

pub fn maxV(a: RValue, b: RValue): RValue {
    return if (compareValues(b, a) > 0) b else a;
}

/// Takes a key function and two values, returning the value with the smaller key (`R.minBy`).
pub fn minBy(comptime T: type, comptime K: type, key_fn: fn (T) K, a: T, b: T): T {
    return if (key_fn(b) < key_fn(a)) b else a;
}

/// Takes a key function and two values, returning the value with the larger key (`R.maxBy`).
pub fn maxBy(comptime T: type, comptime K: type, key_fn: fn (T) K, a: T, b: T): T {
    return if (key_fn(b) > key_fn(a)) b else a;
}

/// `RValue` `minBy` and `maxBy`.
pub fn minByV(key_fn: fn (RValue) RValue, a: RValue, b: RValue): RValue {
    return if (compareValues(key_fn(b), key_fn(a)) < 0) b else a;
}

pub fn maxByV(key_fn: fn (RValue) RValue, a: RValue, b: RValue): RValue {
    return if (compareValues(key_fn(b), key_fn(a)) > 0) b else a;
}

/// Restricts a value to be within `[min_v, max_v]` (`R.clamp`).
/// Returns `null` if `min_v > max_v` (mirrors Ramda throwing RangeError).
pub fn clampChecked(comptime T: type, min_v: T, max_v: T, value: T): T? {
    if (min_v > max_v) return null;
    if (value < min_v) return min_v;
    if (value > max_v) return max_v;
    return value;
}

/// Restricts a value to `[min_v, max_v]` (`R.clamp`). If `min_v > max_v`, returns `min_v`.
pub fn clamp(comptime T: type, min_v: T, max_v: T, value: T): T {
    if (min_v > max_v) return min_v;
    if (value < min_v) return min_v;
    if (value > max_v) return max_v;
    return value;
}

/// Clamps an `RValue` between `min_v` and `max_v`.
pub fn clampV(min_v: RValue, max_v: RValue, value: RValue): RValue {
    if (compareValues(min_v, max_v) > 0) return min_v;
    if (compareValues(value, min_v) < 0) return min_v;
    if (compareValues(value, max_v) > 0) return max_v;
    return value;
}

/// Returns `true` if `f(a)` and `f(b)` are equal (`R.eqBy`).
pub fn eqBy(comptime T: type, comptime K: type, f: fn (T) K, a: T, b: T): bool {
    return f(a) == f(b);
}

/// `RValue` `eqBy` using deep `R.equals`.
pub fn eqByV(f: fn (RValue) RValue, a: RValue, b: RValue): bool {
    return equals(f(a), f(b));
}

// ============================================================================
// Comparators: ascend, descend, natural sort, comparator, sortWith
// ============================================================================

/// Makes an ascending comparator result (`-1`, `0`, `1`) from a projection function (`R.ascend`).
pub fn ascend(comptime T: type, comptime K: type, proj: fn (T) K, a: T, b: T): i32 {
    const ka = proj(a);
    const kb = proj(b);
    if (ka < kb) return -1;
    if (ka > kb) return 1;
    return 0;
}

/// Makes a descending comparator result (`-1`, `0`, `1`) from a projection function (`R.descend`).
pub fn descend(comptime T: type, comptime K: type, proj: fn (T) K, a: T, b: T): i32 {
    const ka = proj(a);
    const kb = proj(b);
    if (ka > kb) return -1;
    if (ka < kb) return 1;
    return 0;
}

/// `RValue` ascending comparator from projection.
pub fn ascendV(proj: fn (RValue) RValue, a: RValue, b: RValue): i32 {
    return compareValues(proj(a), proj(b));
}

/// `RValue` descending comparator from projection.
pub fn descendV(proj: fn (RValue) RValue, a: RValue, b: RValue): i32 {
    return -compareValues(proj(a), proj(b));
}

/// Natural (human-friendly alphanumeric) string comparison (`"item2" < "item10"`).
/// Mirrors `R.ascendNatural` / `Intl.Collator({ numeric: true })`.
pub fn compareNatural(a: []const u8, b: []const u8): i32 {
    let ia: usize = 0;
    let ib: usize = 0;
    while (ia < a.len && ib < b.len) {
        const ca = a[ia];
        const cb = b[ib];
        if (isDigit(ca) && isDigit(cb)) {
            const start_a = ia;
            const start_b = ib;
            while (ia < a.len && isDigit(a[ia])) : (ia += 1) {}
            while (ib < b.len && isDigit(b[ib])) : (ib += 1) {}
            // Strip leading zeros for numeric value comparison
            let za = start_a;
            while (za < ia && a[za] == '0') : (za += 1) {}
            let zb = start_b;
            while (zb < ib && b[zb] == '0') : (zb += 1) {}
            const len_a = ia - za;
            const len_b = ib - zb;
            if (len_a != len_b) {
                return if (len_a < len_b) -1 else 1;
            }
            let k: usize = 0;
            while (k < len_a) : (k += 1) {
                if (a[za + k] != b[zb + k]) {
                    return if (a[za + k] < b[zb + k]) -1 else 1;
                }
            }
            // If numerically equal, shorter zero-prefix comes first
            const raw_len_a = ia - start_a;
            const raw_len_b = ib - start_b;
            if (raw_len_a != raw_len_b) {
                return if (raw_len_a < raw_len_b) -1 else 1;
            }
        } else {
            if (ca != cb) {
                return if (ca < cb) -1 else 1;
            }
            ia += 1;
            ib += 1;
        }
    }
    if (ia < a.len) return 1;
    if (ib < b.len) return -1;
    return 0;
}

/// Ascending natural string comparator (`R.ascendNatural`).
pub fn ascendNatural(comptime T: type, proj: fn (T) []const u8, a: T, b: T): i32 {
    return compareNatural(proj(a), proj(b));
}

/// Descending natural string comparator (`R.descendNatural`).
pub fn descendNatural(comptime T: type, proj: fn (T) []const u8, a: T, b: T): i32 {
    return -compareNatural(proj(a), proj(b));
}

/// Makes a three-way comparator (`-1`, `0`, `1`) from a strict less-than predicate (`R.comparator`).
pub fn comparator(comptime T: type, less_fn: fn (T, T) bool, a: T, b: T): i32 {
    if (less_fn(a, b)) return -1;
    if (less_fn(b, a)) return 1;
    return 0;
}

/// Sorts a copy of `list` using a sequence of tie-breaking comparator functions (`R.sortWith`).
/// Uses stable insertion/merge sort so equal elements preserve original relative order.
pub fn sortWith(
    comptime T: type,
    alloc: std.mem.Allocator,
    comparators: []const (fn (T, T) i32),
    list: []const T,
): ([]T)! {
    let out = try unsafe { alloc.dupe(T, list) };
    if (out.len <= 1 || comparators.len == 0) return out;
    let i: usize = 1;
    while (i < out.len) : (i += 1) {
        const key = out[i];
        let j: usize = i;
        while (j > 0) {
            let cmp: i32 = 0;
            let c: usize = 0;
            while (c < comparators.len && cmp == 0) : (c += 1) {
                cmp = comparators[c](out[j - 1], key);
            }
            if (cmp <= 0) break;
            out[j] = out[j - 1];
            j -= 1;
        }
        out[j] = key;
    }
    return out;
}

/// `RValue` `sortWith`.
pub fn sortWithV(
    alloc: std.mem.Allocator,
    comparators: []const (fn (RValue, RValue) i32),
    list: []const RValue,
): ([]RValue)! {
    return sortWith(RValue, alloc, comparators, list);
}

// ============================================================================
// Set & Join Operations: innerJoin, difference, symmetricDifference, intersection, union
// ============================================================================

/// Returns the elements of `xs` for which `pred(x, y)` is true for at least one `y` in `ys` (`R.innerJoin`).
pub fn innerJoin(
    comptime A: type,
    comptime B: type,
    alloc: std.mem.Allocator,
    pred: fn (A, B) bool,
    xs: []const A,
    ys: []const B,
): ([]A)! {
    let out: std.ArrayList(A) = .empty;
    let i: usize = 0;
    while (i < xs.len) : (i += 1) {
        let j: usize = 0;
        while (j < ys.len) : (j += 1) {
            if (pred(xs[i], ys[j])) {
                try out.append(alloc, xs[i]);
                break;
            }
        }
    }
    return out.toOwnedSlice(alloc);
}

/// `RValue` `innerJoin`.
pub fn innerJoinV(
    alloc: std.mem.Allocator,
    pred: fn (RValue, RValue) bool,
    xs: []const RValue,
    ys: []const RValue,
): ([]RValue)! {
    return innerJoin(RValue, RValue, alloc, pred, xs, ys);
}

fn containsWith(comptime T: type, eq_fn: fn (T, T) bool, slice: []const T, item: T): bool {
    let i: usize = 0;
    while (i < slice.len) : (i += 1) {
        if (eq_fn(slice[i], item)) return true;
    }
    return false;
}

fn containsScalar(comptime T: type, slice: []const T, item: T): bool {
    let i: usize = 0;
    while (i < slice.len) : (i += 1) {
        if (slice[i] == item) return true;
    }
    return false;
}

/// Finds the set (no duplicates) of all elements in `first` not contained in `second` (`R.difference`).
pub fn difference(comptime T: type, alloc: std.mem.Allocator, first: []const T, second: []const T): ([]T)! {
    let out: std.ArrayList(T) = .empty;
    let i: usize = 0;
    while (i < first.len) : (i += 1) {
        const item = first[i];
        if (!containsScalar(T, second, item) && !containsScalar(T, out.items, item)) {
            try out.append(alloc, item);
        }
    }
    return out.toOwnedSlice(alloc);
}

/// `RValue` `R.difference` using deep structural `equals`.
pub fn differenceV(alloc: std.mem.Allocator, first: []const RValue, second: []const RValue): ([]RValue)! {
    return differenceWith(RValue, alloc, equals, first, second);
}

/// Finds the set of all elements in `first` not in `second`, comparing with `eq_fn` (`R.differenceWith`).
pub fn differenceWith(
    comptime T: type,
    alloc: std.mem.Allocator,
    eq_fn: fn (T, T) bool,
    first: []const T,
    second: []const T,
): ([]T)! {
    let out: std.ArrayList(T) = .empty;
    let i: usize = 0;
    while (i < first.len) : (i += 1) {
        const item = first[i];
        if (!containsWith(T, eq_fn, second, item) && !containsWith(T, eq_fn, out.items, item)) {
            try out.append(alloc, item);
        }
    }
    return out.toOwnedSlice(alloc);
}

/// Finds the set of all elements not contained in both lists (`R.symmetricDifference`).
pub fn symmetricDifference(comptime T: type, alloc: std.mem.Allocator, first: []const T, second: []const T): ([]T)! {
    const left = try difference(T, alloc, first, second);
    defer { unsafe { alloc.free(left); } }
    const right = try difference(T, alloc, second, first);
    defer { unsafe { alloc.free(right); } }
    let out = try unsafe { alloc.alloc(T, left.len + right.len) };
    let i: usize = 0;
    while (i < left.len) : (i += 1) {
        out[i] = left[i];
    }
    let j: usize = 0;
    while (j < right.len) : (j += 1) {
        out[left.len + j] = right[j];
    }
    return out;
}

/// `RValue` `R.symmetricDifference`.
pub fn symmetricDifferenceV(alloc: std.mem.Allocator, first: []const RValue, second: []const RValue): ([]RValue)! {
    return symmetricDifferenceWith(RValue, alloc, equals, first, second);
}

/// Symmetric difference using a custom equality predicate (`R.symmetricDifferenceWith`).
pub fn symmetricDifferenceWith(
    comptime T: type,
    alloc: std.mem.Allocator,
    eq_fn: fn (T, T) bool,
    first: []const T,
    second: []const T,
): ([]T)! {
    const left = try differenceWith(T, alloc, eq_fn, first, second);
    defer { unsafe { alloc.free(left); } }
    const right = try differenceWith(T, alloc, eq_fn, second, first);
    defer { unsafe { alloc.free(right); } }
    let out = try unsafe { alloc.alloc(T, left.len + right.len) };
    let i: usize = 0;
    while (i < left.len) : (i += 1) {
        out[i] = left[i];
    }
    let j: usize = 0;
    while (j < right.len) : (j += 1) {
        out[left.len + j] = right[j];
    }
    return out;
}

/// Returns the deduplicated list of elements present in both `first` and `second` (`R.intersection`).
pub fn intersection(comptime T: type, alloc: std.mem.Allocator, first: []const T, second: []const T): ([]T)! {
    let out: std.ArrayList(T) = .empty;
    let i: usize = 0;
    while (i < first.len) : (i += 1) {
        const item = first[i];
        if (containsScalar(T, second, item) && !containsScalar(T, out.items, item)) {
            try out.append(alloc, item);
        }
    }
    return out.toOwnedSlice(alloc);
}

/// `RValue` `R.intersection` using deep structural `equals`.
pub fn intersectionV(alloc: std.mem.Allocator, first: []const RValue, second: []const RValue): ([]RValue)! {
    let out: std.ArrayList(RValue) = .empty;
    let i: usize = 0;
    while (i < first.len) : (i += 1) {
        const item = first[i];
        if (containsWith(RValue, equals, second, item) && !containsWith(RValue, equals, out.items, item)) {
            try out.append(alloc, item);
        }
    }
    return out.toOwnedSlice(alloc);
}

/// Combines two lists into a set of all unique elements (`R.union`).
pub fn unionList(comptime T: type, alloc: std.mem.Allocator, first: []const T, second: []const T): ([]T)! {
    let out: std.ArrayList(T) = .empty;
    let i: usize = 0;
    while (i < first.len) : (i += 1) {
        if (!containsScalar(T, out.items, first[i])) {
            try out.append(alloc, first[i]);
        }
    }
    let j: usize = 0;
    while (j < second.len) : (j += 1) {
        if (!containsScalar(T, out.items, second[j])) {
            try out.append(alloc, second[j]);
        }
    }
    return out.toOwnedSlice(alloc);
}

/// `RValue` `R.union` using deep structural `equals`.
pub fn unionV(alloc: std.mem.Allocator, first: []const RValue, second: []const RValue): ([]RValue)! {
    return unionWith(RValue, alloc, equals, first, second);
}

/// Combines two lists into a set using a custom equality predicate (`R.unionWith`).
pub fn unionWith(
    comptime T: type,
    alloc: std.mem.Allocator,
    eq_fn: fn (T, T) bool,
    first: []const T,
    second: []const T,
): ([]T)! {
    let out: std.ArrayList(T) = .empty;
    let i: usize = 0;
    while (i < first.len) : (i += 1) {
        if (!containsWith(T, eq_fn, out.items, first[i])) {
            try out.append(alloc, first[i]);
        }
    }
    let j: usize = 0;
    while (j < second.len) : (j += 1) {
        if (!containsWith(T, eq_fn, out.items, second[j])) {
            try out.append(alloc, second[j]);
        }
    }
    return out.toOwnedSlice(alloc);
}

// ============================================================================
// Property & Path Equality + Counting (propEq, pathEq, count, countBy)
// ============================================================================

/// Returns `true` if `obj[name]` deeply equals `val` (`R.propEq`).
pub fn propEq(val: RValue, name: []const u8, obj: RValue): bool {
    if (obj.tag != .Obj) return false;
    if (found := getEntry(obj.obj_v, name)) {
        return equals(found, val);
    }
    return false;
}

/// Returns `true` if the nested value at `segments` deeply equals `val` (`R.pathEq`).
pub fn pathEq(val: RValue, segments: []const PathSegment, obj: RValue): bool {
    let cur = obj;
    let i: usize = 0;
    while (i < segments.len) : (i += 1) {
        const seg = segments[i];
        if (seg.kind == .Key) {
            if (cur.tag != .Obj) return false;
            if (next := getEntry(cur.obj_v, seg.key)) {
                cur = next;
            } else {
                return false;
            }
        } else {
            if (cur.tag != .List) return false;
            if (idx := normalizeIndex(seg.index, cur.list_v.len)) {
                cur = cur.list_v[idx];
            } else {
                return false;
            }
        }
    }
    return equals(cur, val);
}

/// Returns the number of elements in `list` satisfying `pred` (`R.count`).
pub fn countIf(comptime T: type, pred: fn (T) bool, list: []const T): usize {
    let total: usize = 0;
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        if (pred(list[i])) total += 1;
    }
    return total;
}

/// `RValue` `R.count`.
pub fn countV(pred: fn (RValue) bool, list: []const RValue): usize {
    return countIf(RValue, pred, list);
}

/// Key-count entry produced by `countBy`.
pub struct CountEntry {
    key: []const u8,
    count: usize,
}

/// Counts elements of `list` grouped by the string key returned by `key_fn` (`R.countBy`).
pub fn countBy(
    comptime T: type,
    alloc: std.mem.Allocator,
    key_fn: fn (T) []const u8,
    list: []const T,
): ([]CountEntry)! {
    let out: std.ArrayList(CountEntry) = .empty;
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        const k = key_fn(list[i]);
        let found = false;
        let j: usize = 0;
        while (j < out.items.len) : (j += 1) {
            if (strEq(out.items[j].key, k)) {
                out.items[j].count += 1;
                found = true;
                break;
            }
        }
        if (!found) {
            try out.append(alloc, CountEntry{ key: k, count: 1 });
        }
    }
    return out.toOwnedSlice(alloc);
}

/// `RValue` `countBy` returning an `RValue.Obj` mapping each key to an `Int` count.
pub fn countByV(
    alloc: std.mem.Allocator,
    key_fn: fn (RValue) []const u8,
    list: []const RValue,
): RValue! {
    const counts = try countBy(RValue, alloc, key_fn, list);
    defer { unsafe { alloc.free(counts); } }
    let entries = try unsafe { alloc.alloc(ObjEntry, counts.len) };
    let i: usize = 0;
    while (i < counts.len) : (i += 1) {
        entries[i] = ObjEntry{ key: counts[i].key, value: RValue.fromInt(@intCast(counts[i].count)) };
    }
    return RValue.fromObj(entries);
}

/// Checks if two `RValue` values are identical (re-exported convenience).
pub fn isIdentical(a: RValue, b: RValue): bool {
    return identical(a, b);
}
