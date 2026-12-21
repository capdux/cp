// Ramda 0.32.0 — List Core Module
// Covers: head, tail, initList, last, nth, length, append, prepend, concat, slice,
// take, takeLast, takeWhile, takeLastWhile, drop, dropLast, dropWhile, dropLastWhile,
// dropRepeats, dropRepeatsBy, dropRepeatsWith, reverse, repeat, times, insert, insertAll,
// remove, update, adjust, moveItem, swap, startsWith, endsWith, includes, indexOf,
// lastIndexOf, ofList, pair, none, all, any, find, findIndex, findLast, findLastIndex, forEach.

import {
    RValue,
    equals,
    normalizeIndex,
    clampSliceIndex,
} from "./value.cp";
const std = @import("std");

// ============================================================================
// Element Access: head, tail, initList, last, nth, length
// ============================================================================

/// Returns the first element of a list, or `null` if empty (`R.head`).
pub fn head(comptime T: type, list: []const T): T? {
    if (list.len == 0) return null;
    return list[0];
}

/// `RValue` `R.head`.
pub fn headV(list: []const RValue): RValue {
    if (list.len == 0) return RValue.nil();
    return list[0];
}

/// Returns all but the first element of a list (`R.tail`).
pub fn tail(comptime T: type, list: []const T): []const T {
    if (list.len <= 1) return [];
    return list[1..];
}

/// `RValue` `R.tail`.
pub fn tailV(list: []const RValue): []const RValue {
    if (list.len <= 1) return [];
    return list[1..];
}

/// Returns all but the last element of a list (`R.init` — named `initList`).
pub fn initList(comptime T: type, list: []const T): []const T {
    if (list.len <= 1) return [];
    return list[0 .. list.len - 1];
}

/// `RValue` `R.init`.
pub fn initListV(list: []const RValue): []const RValue {
    if (list.len <= 1) return [];
    return list[0 .. list.len - 1];
}

/// Returns the last element of a list, or `null` if empty (`R.last`).
pub fn lastItem(comptime T: type, list: []const T): T? {
    if (list.len == 0) return null;
    return list[list.len - 1];
}

/// `RValue` `R.last`.
pub fn lastV(list: []const RValue): RValue {
    if (list.len == 0) return RValue.nil();
    return list[list.len - 1];
}

/// Returns the nth element of a list (supports negative indices), or `null` (`R.nth`).
pub fn nth(comptime T: type, idx: i64, list: []const T): T? {
    if (i := normalizeIndex(idx, list.len)) {
        return list[i];
    }
    return null;
}

/// `RValue` `R.nth`.
pub fn nthV(idx: i64, list: []const RValue): RValue {
    if (i := normalizeIndex(idx, list.len)) {
        return list[i];
    }
    return RValue.nil();
}

/// Returns the number of elements in a list (`R.length`).
pub fn length(comptime T: type, list: []const T): usize {
    return list.len;
}

/// `RValue` `R.length` (works on List and String; returns 0 otherwise).
pub fn lengthV(v: RValue): usize {
    return switch (v.tag) {
        .List => v.list_v.len,
        .Str => v.str_v.len,
        else => 0,
    };
}

// ============================================================================
// Construction & Concatenation: ofList, pair, append, prepend, concat, repeat, times
// ============================================================================

/// Returns a singleton list containing the given value (`R.of` — named `ofList`).
pub fn ofList(comptime T: type, alloc: std.mem.Allocator, x: T): ([]T)! {
    let out = try unsafe { alloc.alloc(T, 1) };
    out[0] = x;
    return out;
}

/// `RValue` `R.of`.
pub fn ofVal(alloc: std.mem.Allocator, x: RValue): RValue! {
    let out = try unsafe { alloc.alloc(RValue, 1) };
    out[0] = x;
    return RValue.fromList(out);
}

/// Generic 2-element tuple struct (`R.pair`).
pub fn PairOf(comptime A: type, comptime B: type): type {
    return struct {
        first: A,
        second: B,
    };
}

/// Takes two arguments and returns a two-element list `[fst, snd]` (`R.pair`).
pub fn pair(comptime T: type, alloc: std.mem.Allocator, fst: T, snd: T): ([]T)! {
    let out = try unsafe { alloc.alloc(T, 2) };
    out[0] = fst;
    out[1] = snd;
    return out;
}

/// `RValue` `R.pair`.
pub fn pairV(alloc: std.mem.Allocator, fst: RValue, snd: RValue): RValue! {
    let out = try unsafe { alloc.alloc(RValue, 2) };
    out[0] = fst;
    out[1] = snd;
    return RValue.fromList(out);
}

/// Returns a new list with `el` added to the end (`R.append`).
pub fn append(comptime T: type, alloc: std.mem.Allocator, el: T, list: []const T): ([]T)! {
    let out = try unsafe { alloc.alloc(T, list.len + 1) };
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        out[i] = list[i];
    }
    out[list.len] = el;
    return out;
}

/// `RValue` `R.append`.
pub fn appendV(alloc: std.mem.Allocator, el: RValue, list: []const RValue): ([]RValue)! {
    return append(RValue, alloc, el, list);
}

/// Returns a new list with `el` added to the front (`R.prepend`).
pub fn prepend(comptime T: type, alloc: std.mem.Allocator, el: T, list: []const T): ([]T)! {
    let out = try unsafe { alloc.alloc(T, list.len + 1) };
    out[0] = el;
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        out[i + 1] = list[i];
    }
    return out;
}

/// `RValue` `R.prepend`.
pub fn prependV(alloc: std.mem.Allocator, el: RValue, list: []const RValue): ([]RValue)! {
    return prepend(RValue, alloc, el, list);
}

/// Returns a new list consisting of `first` followed by `second` (`R.concat`).
pub fn concat(comptime T: type, alloc: std.mem.Allocator, first: []const T, second: []const T): ([]T)! {
    let out = try unsafe { alloc.alloc(T, first.len + second.len) };
    let i: usize = 0;
    while (i < first.len) : (i += 1) {
        out[i] = first[i];
    }
    let j: usize = 0;
    while (j < second.len) : (j += 1) {
        out[first.len + j] = second[j];
    }
    return out;
}

/// `RValue` `R.concat` (supports both List and String values).
pub fn concatV(alloc: std.mem.Allocator, first: RValue, second: RValue): RValue! {
    if (first.tag == .List && second.tag == .List) {
        const joined = try concat(RValue, alloc, first.list_v, second.list_v);
        return RValue.fromList(joined);
    }
    if (first.tag == .Str && second.tag == .Str) {
        let out = try unsafe { alloc.alloc(u8, first.str_v.len + second.str_v.len) };
        std.mem.copyForwards(u8, out[0..first.str_v.len], first.str_v);
        std.mem.copyForwards(u8, out[first.str_v.len..], second.str_v);
        return RValue.fromStr(out);
    }
    return RValue.nil();
}

/// Returns a fixed list of size `n` containing a specified identical value (`R.repeat`).
pub fn repeat(comptime T: type, alloc: std.mem.Allocator, value: T, n: usize): ([]T)! {
    let out = try unsafe { alloc.alloc(T, n) };
    let i: usize = 0;
    while (i < n) : (i += 1) {
        out[i] = value;
    }
    return out;
}

/// `RValue` `R.repeat`.
pub fn repeatV(alloc: std.mem.Allocator, value: RValue, n: usize): ([]RValue)! {
    return repeat(RValue, alloc, value, n);
}

/// Calls `fn_idx(0), fn_idx(1), ..., fn_idx(n - 1)` and returns the resulting list (`R.times`).
pub fn times(comptime T: type, alloc: std.mem.Allocator, fn_idx: fn (usize) T, n: usize): ([]T)! {
    let out = try unsafe { alloc.alloc(T, n) };
    let i: usize = 0;
    while (i < n) : (i += 1) {
        out[i] = fn_idx(i);
    }
    return out;
}

/// `RValue` `R.times`.
pub fn timesV(alloc: std.mem.Allocator, fn_idx: fn (usize) RValue, n: usize): ([]RValue)! {
    return times(RValue, alloc, fn_idx, n);
}

// ============================================================================
// Slicing, Taking, Dropping, Reversing & Deduplicating Consecutive Elements
// ============================================================================

/// Returns elements from `start_idx` (inclusive) to `end_idx` (exclusive), supporting negative indices (`R.slice`).
pub fn slice(comptime T: type, start_idx: i64, end_idx: i64, list: []const T): []const T {
    const lo = clampSliceIndex(start_idx, list.len);
    const hi = clampSliceIndex(end_idx, list.len);
    if (lo >= hi) return [];
    return list[lo..hi];
}

/// `RValue` `R.slice`.
pub fn sliceV(start_idx: i64, end_idx: i64, list: []const RValue): []const RValue {
    return slice(RValue, start_idx, end_idx, list);
}

/// Returns the first `n` elements of `list` (`R.take`). If `n < 0`, returns the whole list (Ramda semantics).
pub fn take(comptime T: type, n: i64, list: []const T): []const T {
    if (n < 0) return list;
    const elem_cnt: usize = @intCast(n);
    if (elem_cnt >= list.len) return list;
    return list[0..elem_cnt];
}

/// `RValue` `R.take`.
pub fn takeV(n: i64, list: []const RValue): []const RValue {
    return take(RValue, n, list);
}

/// Returns the last `n` elements of `list` (`R.takeLast`).
pub fn takeLast(comptime T: type, n: i64, list: []const T): []const T {
    if (n <= 0) return [];
    const elem_cnt: usize = @intCast(n);
    if (elem_cnt >= list.len) return list;
    return list[list.len - elem_cnt ..];
}

/// `RValue` `R.takeLast`.
pub fn takeLastV(n: i64, list: []const RValue): []const RValue {
    return takeLast(RValue, n, list);
}

/// Returns a prefix of `list` while `pred` returns `true` (`R.takeWhile`).
pub fn takeWhile(comptime T: type, pred: fn (T) bool, list: []const T): []const T {
    let i: usize = 0;
    while (i < list.len && pred(list[i])) : (i += 1) {}
    return list[0..i];
}

/// `RValue` `R.takeWhile`.
pub fn takeWhileV(pred: fn (RValue) bool, list: []const RValue): []const RValue {
    return takeWhile(RValue, pred, list);
}

/// Returns a suffix of `list` while `pred` returns `true` from the end (`R.takeLastWhile`).
pub fn takeLastWhile(comptime T: type, pred: fn (T) bool, list: []const T): []const T {
    let i: usize = list.len;
    while (i > 0 && pred(list[i - 1])) : (i -= 1) {}
    return list[i..];
}

/// `RValue` `R.takeLastWhile`.
pub fn takeLastWhileV(pred: fn (RValue) bool, list: []const RValue): []const RValue {
    return takeLastWhile(RValue, pred, list);
}

/// Returns all but the first `n` elements of `list` (`R.drop`).
pub fn drop(comptime T: type, n: i64, list: []const T): []const T {
    if (n <= 0) return list;
    const elem_cnt: usize = @intCast(n);
    if (elem_cnt >= list.len) return [];
    return list[elem_cnt..];
}

/// `RValue` `R.drop`.
pub fn dropV(n: i64, list: []const RValue): []const RValue {
    return drop(RValue, n, list);
}

/// Returns all but the last `n` elements of `list` (`R.dropLast`).
pub fn dropLast(comptime T: type, n: i64, list: []const T): []const T {
    if (n <= 0) return list;
    const elem_cnt: usize = @intCast(n);
    if (elem_cnt >= list.len) return [];
    return list[0 .. list.len - elem_cnt];
}

/// `RValue` `R.dropLast`.
pub fn dropLastV(n: i64, list: []const RValue): []const RValue {
    return dropLast(RValue, n, list);
}

/// Drops leading elements while `pred` returns `true` (`R.dropWhile`).
pub fn dropWhile(comptime T: type, pred: fn (T) bool, list: []const T): []const T {
    let i: usize = 0;
    while (i < list.len && pred(list[i])) : (i += 1) {}
    return list[i..];
}

/// `RValue` `R.dropWhile`.
pub fn dropWhileV(pred: fn (RValue) bool, list: []const RValue): []const RValue {
    return dropWhile(RValue, pred, list);
}

/// Drops trailing elements while `pred` returns `true` (`R.dropLastWhile`).
pub fn dropLastWhile(comptime T: type, pred: fn (T) bool, list: []const T): []const T {
    let i: usize = list.len;
    while (i > 0 && pred(list[i - 1])) : (i -= 1) {}
    return list[0..i];
}

/// `RValue` `R.dropLastWhile`.
pub fn dropLastWhileV(pred: fn (RValue) bool, list: []const RValue): []const RValue {
    return dropLastWhile(RValue, pred, list);
}

/// Returns a new list without consecutively repeating elements (`R.dropRepeats`).
pub fn dropRepeats(comptime T: type, alloc: std.mem.Allocator, list: []const T): ([]T)! {
    let out: std.ArrayList(T) = .empty;
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        if (i == 0 || list[i] != list[i - 1]) {
            try out.append(alloc, list[i]);
        }
    }
    return out.toOwnedSlice(alloc);
}

/// `RValue` `R.dropRepeats` using deep `equals`.
pub fn dropRepeatsV(alloc: std.mem.Allocator, list: []const RValue): ([]RValue)! {
    return dropRepeatsWith(RValue, alloc, equals, list);
}

/// Returns a new list without consecutively repeating elements under a custom equality predicate (`R.dropRepeatsWith`).
pub fn dropRepeatsWith(
    comptime T: type,
    alloc: std.mem.Allocator,
    eq_fn: fn (T, T) bool,
    list: []const T,
): ([]T)! {
    let out: std.ArrayList(T) = .empty;
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        if (out.items.len == 0 || !eq_fn(out.items[out.items.len - 1], list[i])) {
            try out.append(alloc, list[i]);
        }
    }
    return out.toOwnedSlice(alloc);
}

/// Returns a new list without consecutively repeating elements as determined by `key_fn` (`R.dropRepeatsBy`).
pub fn dropRepeatsBy(
    comptime T: type,
    comptime K: type,
    alloc: std.mem.Allocator,
    key_fn: fn (T) K,
    list: []const T,
): ([]T)! {
    let out: std.ArrayList(T) = .empty;
    if (list.len == 0) return out.toOwnedSlice(alloc);
    let last_key = key_fn(list[0]);
    try out.append(alloc, list[0]);
    let i: usize = 1;
    while (i < list.len) : (i += 1) {
        const cur_key = key_fn(list[i]);
        if (cur_key != last_key) {
            try out.append(alloc, list[i]);
            last_key = cur_key;
        }
    }
    return out.toOwnedSlice(alloc);
}

/// `RValue` `R.dropRepeatsBy`.
pub fn dropRepeatsByV(
    alloc: std.mem.Allocator,
    key_fn: fn (RValue) RValue,
    list: []const RValue,
): ([]RValue)! {
    let out: std.ArrayList(RValue) = .empty;
    if (list.len == 0) return out.toOwnedSlice(alloc);
    let last_key = key_fn(list[0]);
    try out.append(alloc, list[0]);
    let i: usize = 1;
    while (i < list.len) : (i += 1) {
        const cur_key = key_fn(list[i]);
        if (!equals(cur_key, last_key)) {
            try out.append(alloc, list[i]);
            last_key = cur_key;
        }
    }
    return out.toOwnedSlice(alloc);
}

/// Returns a new list with elements in reverse order (`R.reverse`).
pub fn reverse(comptime T: type, alloc: std.mem.Allocator, list: []const T): ([]T)! {
    let out = try unsafe { alloc.alloc(T, list.len) };
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        out[i] = list[list.len - 1 - i];
    }
    return out;
}

/// `RValue` `R.reverse`.
pub fn reverseV(alloc: std.mem.Allocator, list: []const RValue): ([]RValue)! {
    return reverse(RValue, alloc, list);
}

// ============================================================================
// Immutable Mutations: insert, insertAll, remove, update, adjust, moveItem, swap
// ============================================================================

/// Inserts `elt` at index `idx` of `list` (clamped to `[0, list.len]`) (`R.insert`).
pub fn insert(comptime T: type, alloc: std.mem.Allocator, idx: usize, elt: T, list: []const T): ([]T)! {
    const pos = if (idx < list.len) idx else list.len;
    let out = try unsafe { alloc.alloc(T, list.len + 1) };
    let i: usize = 0;
    while (i < pos) : (i += 1) {
        out[i] = list[i];
    }
    out[pos] = elt;
    let j: usize = pos;
    while (j < list.len) : (j += 1) {
        out[j + 1] = list[j];
    }
    return out;
}

/// `RValue` `R.insert`.
pub fn insertV(alloc: std.mem.Allocator, idx: usize, elt: RValue, list: []const RValue): ([]RValue)! {
    return insert(RValue, alloc, idx, elt, list);
}

/// Inserts all elements of `elts` into `list` starting at `idx` (`R.insertAll`).
pub fn insertAll(comptime T: type, alloc: std.mem.Allocator, idx: usize, elts: []const T, list: []const T): ([]T)! {
    const pos = if (idx < list.len) idx else list.len;
    let out = try unsafe { alloc.alloc(T, list.len + elts.len) };
    let i: usize = 0;
    while (i < pos) : (i += 1) {
        out[i] = list[i];
    }
    let k: usize = 0;
    while (k < elts.len) : (k += 1) {
        out[pos + k] = elts[k];
    }
    let j: usize = pos;
    while (j < list.len) : (j += 1) {
        out[j + elts.len] = list[j];
    }
    return out;
}

/// `RValue` `R.insertAll`.
pub fn insertAllV(alloc: std.mem.Allocator, idx: usize, elts: []const RValue, list: []const RValue): ([]RValue)! {
    return insertAll(RValue, alloc, idx, elts, list);
}

/// Removes `elem_cnt` elements starting at `start_idx` from `list` (`R.remove`).
pub fn remove(comptime T: type, alloc: std.mem.Allocator, start_idx: usize, elem_cnt: usize, list: []const T): ([]T)! {
    if (start_idx >= list.len || elem_cnt == 0) {
        return unsafe { alloc.dupe(T, list) };
    }
    const end_idx = if (start_idx + elem_cnt < list.len) start_idx + elem_cnt else list.len;
    const removed = end_idx - start_idx;
    let out = try unsafe { alloc.alloc(T, list.len - removed) };
    let i: usize = 0;
    while (i < start_idx) : (i += 1) {
        out[i] = list[i];
    }
    let j: usize = end_idx;
    while (j < list.len) : (j += 1) {
        out[start_idx + (j - end_idx)] = list[j];
    }
    return out;
}

/// `RValue` `R.remove`.
pub fn removeV(alloc: std.mem.Allocator, start_idx: usize, elem_cnt: usize, list: []const RValue): ([]RValue)! {
    return remove(RValue, alloc, start_idx, elem_cnt, list);
}

/// Returns a new copy of `list` with element at `idx` (supports negative indices) replaced by `x` (`R.update`).
pub fn update(comptime T: type, alloc: std.mem.Allocator, idx: i64, x: T, list: []const T): ([]T)! {
    let out = try unsafe { alloc.dupe(T, list) };
    if (i := normalizeIndex(idx, list.len)) {
        out[i] = x;
    }
    return out;
}

/// `RValue` `R.update`.
pub fn updateV(alloc: std.mem.Allocator, idx: i64, x: RValue, list: []const RValue): ([]RValue)! {
    return update(RValue, alloc, idx, x, list);
}

/// Applies `func` to the element at `idx` (supports negative indices), returning a new list (`R.adjust`).
pub fn adjust(comptime T: type, alloc: std.mem.Allocator, idx: i64, func: fn (T) T, list: []const T): ([]T)! {
    let out = try unsafe { alloc.dupe(T, list) };
    if (i := normalizeIndex(idx, list.len)) {
        out[i] = func(out[i]);
    }
    return out;
}

/// `RValue` `R.adjust`.
pub fn adjustV(alloc: std.mem.Allocator, idx: i64, func: fn (RValue) RValue, list: []const RValue): ([]RValue)! {
    return adjust(RValue, alloc, idx, func, list);
}

/// Moves the item at `from_idx` to `to_idx` (supports negative indices) (`R.move` — named `moveItem`).
pub fn moveItem(comptime T: type, alloc: std.mem.Allocator, from_idx: i64, to_idx: i64, list: []const T): ([]T)! {
    const f_opt = normalizeIndex(from_idx, list.len);
    const t_opt = normalizeIndex(to_idx, list.len);
    if (f_opt == null || t_opt == null) {
        return unsafe { alloc.dupe(T, list) };
    }
    const f = f_opt.?;
    const t = t_opt.?;
    let out = try unsafe { alloc.dupe(T, list) };
    if (f == t) return out;
    const item = out[f];
    if (f < t) {
        let i = f;
        while (i < t) : (i += 1) {
            out[i] = out[i + 1];
        }
    } else {
        let i = f;
        while (i > t) : (i -= 1) {
            out[i] = out[i - 1];
        }
    }
    out[t] = item;
    return out;
}

/// `RValue` `R.move`.
pub fn moveItemV(alloc: std.mem.Allocator, from_idx: i64, to_idx: i64, list: []const RValue): ([]RValue)! {
    return moveItem(RValue, alloc, from_idx, to_idx, list);
}

/// Swaps the elements at `idx_a` and `idx_b` (supports negative indices) (`R.swap`).
pub fn swap(comptime T: type, alloc: std.mem.Allocator, idx_a: i64, idx_b: i64, list: []const T): ([]T)! {
    let out = try unsafe { alloc.dupe(T, list) };
    const a_opt = normalizeIndex(idx_a, list.len);
    const b_opt = normalizeIndex(idx_b, list.len);
    if (a_opt != null && b_opt != null) {
        const a = a_opt.?;
        const b = b_opt.?;
        const tmp = out[a];
        out[a] = out[b];
        out[b] = tmp;
    }
    return out;
}

/// `RValue` `R.swap`.
pub fn swapV(alloc: std.mem.Allocator, idx_a: i64, idx_b: i64, list: []const RValue): ([]RValue)! {
    return swap(RValue, alloc, idx_a, idx_b, list);
}

// ============================================================================
// Searching, Predicates & Iteration: startsWith, endsWith, includes, indexOf,
// lastIndexOf, all, any, none, find, findIndex, findLast, findLastIndex, forEach
// ============================================================================

/// Checks if `list` starts with the sublist `prefix` (`R.startsWith`).
pub fn startsWithList(comptime T: type, prefix: []const T, list: []const T): bool {
    if (prefix.len > list.len) return false;
    let i: usize = 0;
    while (i < prefix.len) : (i += 1) {
        if (list[i] != prefix[i]) return false;
    }
    return true;
}

/// `RValue` `R.startsWith`.
pub fn startsWithV(prefix: []const RValue, list: []const RValue): bool {
    if (prefix.len > list.len) return false;
    let i: usize = 0;
    while (i < prefix.len) : (i += 1) {
        if (!equals(list[i], prefix[i])) return false;
    }
    return true;
}

/// Checks if `list` ends with the sublist `suffix` (`R.endsWith`).
pub fn endsWithList(comptime T: type, suffix: []const T, list: []const T): bool {
    if (suffix.len > list.len) return false;
    const offset = list.len - suffix.len;
    let i: usize = 0;
    while (i < suffix.len) : (i += 1) {
        if (list[offset + i] != suffix[i]) return false;
    }
    return true;
}

/// `RValue` `R.endsWith`.
pub fn endsWithV(suffix: []const RValue, list: []const RValue): bool {
    if (suffix.len > list.len) return false;
    const offset = list.len - suffix.len;
    let i: usize = 0;
    while (i < suffix.len) : (i += 1) {
        if (!equals(list[offset + i], suffix[i])) return false;
    }
    return true;
}

/// Returns the first index of `target` in `list`, or `-1` if not found (`R.indexOf`).
pub fn indexOf(comptime T: type, target: T, list: []const T): i64 {
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        if (list[i] == target) return @intCast(i);
    }
    return -1;
}

/// `RValue` `R.indexOf` using deep `equals`.
pub fn indexOfV(target: RValue, list: []const RValue): i64 {
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        if (equals(list[i], target)) return @intCast(i);
    }
    return -1;
}

/// Returns the last index of `target` in `list`, or `-1` if not found (`R.lastIndexOf`).
pub fn lastIndexOf(comptime T: type, target: T, list: []const T): i64 {
    if (list.len == 0) return -1;
    let i: usize = list.len;
    while (i > 0) {
        i -= 1;
        if (list[i] == target) return @intCast(i);
    }
    return -1;
}

/// `RValue` `R.lastIndexOf` using deep `equals`.
pub fn lastIndexOfV(target: RValue, list: []const RValue): i64 {
    if (list.len == 0) return -1;
    let i: usize = list.len;
    while (i > 0) {
        i -= 1;
        if (equals(list[i], target)) return @intCast(i);
    }
    return -1;
}

/// Returns `true` if `target` is contained in `list` (`R.includes`).
pub fn includes(comptime T: type, target: T, list: []const T): bool {
    return indexOf(T, target, list) >= 0;
}

/// `RValue` `R.includes` using deep `equals`.
pub fn includesV(target: RValue, list: []const RValue): bool {
    return indexOfV(target, list) >= 0;
}

/// Returns `true` if all elements of `list` satisfy `pred` (`R.all`).
pub fn all(comptime T: type, pred: fn (T) bool, list: []const T): bool {
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        if (!pred(list[i])) return false;
    }
    return true;
}

/// `RValue` `R.all`.
pub fn allV(pred: fn (RValue) bool, list: []const RValue): bool {
    return all(RValue, pred, list);
}

/// Returns `true` if at least one element of `list` satisfies `pred` (`R.any` — named `anyMatch` because `any` is reserved).
pub fn anyMatch(comptime T: type, pred: fn (T) bool, list: []const T): bool {
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        if (pred(list[i])) return true;
    }
    return false;
}

/// `RValue` `R.any`.
pub fn anyV(pred: fn (RValue) bool, list: []const RValue): bool {
    return anyMatch(RValue, pred, list);
}

/// Returns `true` if no element of `list` satisfies `pred` (`R.none`).
pub fn none(comptime T: type, pred: fn (T) bool, list: []const T): bool {
    return !anyMatch(T, pred, list);
}

/// `RValue` `R.none`.
pub fn noneV(pred: fn (RValue) bool, list: []const RValue): bool {
    return !anyMatch(RValue, pred, list);
}

/// Returns the first element matching `pred`, or `null` (`R.find`).
pub fn find(comptime T: type, pred: fn (T) bool, list: []const T): T? {
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        if (pred(list[i])) return list[i];
    }
    return null;
}

/// `RValue` `R.find`.
pub fn findV(pred: fn (RValue) bool, list: []const RValue): RValue? {
    return find(RValue, pred, list);
}

/// Returns the index of the first element matching `pred`, or `-1` (`R.findIndex`).
pub fn findIndex(comptime T: type, pred: fn (T) bool, list: []const T): i64 {
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        if (pred(list[i])) return @intCast(i);
    }
    return -1;
}

/// `RValue` `R.findIndex`.
pub fn findIndexV(pred: fn (RValue) bool, list: []const RValue): i64 {
    return findIndex(RValue, pred, list);
}

/// Returns the last element matching `pred`, or `null` (`R.findLast`).
pub fn findLast(comptime T: type, pred: fn (T) bool, list: []const T): T? {
    let i: usize = list.len;
    while (i > 0) {
        i -= 1;
        if (pred(list[i])) return list[i];
    }
    return null;
}

/// `RValue` `R.findLast`.
pub fn findLastV(pred: fn (RValue) bool, list: []const RValue): RValue? {
    return findLast(RValue, pred, list);
}

/// Returns the index of the last element matching `pred`, or `-1` (`R.findLastIndex`).
pub fn findLastIndex(comptime T: type, pred: fn (T) bool, list: []const T): i64 {
    let i: usize = list.len;
    while (i > 0) {
        i -= 1;
        if (pred(list[i])) return @intCast(i);
    }
    return -1;
}

/// `RValue` `R.findLastIndex`.
pub fn findLastIndexV(pred: fn (RValue) bool, list: []const RValue): i64 {
    return findLastIndex(RValue, pred, list);
}

/// Iterates over `list`, calling `func` on each element, and returns `list` (`R.forEach`).
pub fn forEach(comptime T: type, func: fn (T) void, list: []const T): []const T {
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        func(list[i]);
    }
    return list;
}

/// `RValue` `R.forEach`.
pub fn forEachV(func: fn (RValue) void, list: []const RValue): []const RValue {
    return forEach(RValue, func, list);
}
