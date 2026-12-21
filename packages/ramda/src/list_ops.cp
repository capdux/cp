// Ramda 0.32.0 — List Higher-Order & Structural Operations Module
// Covers: map, mapIndexed, filter, reject, reduce, reduceRight, reduceWhile, reduceBy,
// scan, chain, ap, flatten, unnest, zip, zipWith, zipObj, xprod, transpose, aperture,
// splitAt, splitEvery, splitWhen, splitWhenever, groupBy, groupWith, collectBy, indexBy,
// partition, pluck, project, sort, sortBy, uniq, uniqBy, uniqWith, without, intersperse,
// unfold, mapAccum, mapAccumRight, sequence, traverse, unwind.

import {
    RValue,
    ObjEntry,
    equals,
    compareValues,
    getEntry,
    isReduced,
    unreduced,
    clampSliceIndex,
} from "./value.cp";
import { strEq } from "cap:ascii";
const std = @import("std");

import { ManagedVec } from "cap:col";

// ============================================================================
// Mapping, Filtering & Rejecting
// ============================================================================

/// Applies `func` to each element of `list`, returning a new list (`R.map`).
pub fn mapList(comptime A: type, comptime B: type, alloc: std.mem.Allocator, func: fn (A) B, list: []const A): ([]B)! {
    let out = try unsafe { alloc.alloc(B, list.len) };
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        out[i] = func(list[i]);
    }
    return out;
}

/// `RValue` `R.map`.
pub fn mapV(alloc: std.mem.Allocator, func: fn (RValue) RValue, list: []const RValue): ([]RValue)! {
    return mapList(RValue, RValue, alloc, func, list);
}

/// Applies `func(elem, index)` to each element (`R.addIndex(R.map)`).
pub fn mapIndexed(comptime A: type, comptime B: type, alloc: std.mem.Allocator, func: fn (A, usize) B, list: []const A): ([]B)! {
    let out = try unsafe { alloc.alloc(B, list.len) };
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        out[i] = func(list[i], i);
    }
    return out;
}

/// Keeps elements of `list` that satisfy `pred` (`R.filter`).
pub fn filter(comptime T: type, alloc: std.mem.Allocator, pred: fn (T) bool, list: []const T): ([]T)! {
    let out: std.ArrayList(T) = .empty;
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        if (pred(list[i])) {
            try out.append(alloc, list[i]);
        }
    }
    return out.toOwnedSlice(alloc);
}

/// `RValue` `R.filter`.
pub fn filterV(alloc: std.mem.Allocator, pred: fn (RValue) bool, list: []const RValue): ([]RValue)! {
    return filter(RValue, alloc, pred, list);
}

/// Complement of `filter`: keeps elements for which `pred` returns `false` (`R.reject`).
pub fn reject(comptime T: type, alloc: std.mem.Allocator, pred: fn (T) bool, list: []const T): ([]T)! {
    let out: std.ArrayList(T) = .empty;
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        if (!pred(list[i])) {
            try out.append(alloc, list[i]);
        }
    }
    return out.toOwnedSlice(alloc);
}

/// `RValue` `R.reject`.
pub fn rejectV(alloc: std.mem.Allocator, pred: fn (RValue) bool, list: []const RValue): ([]RValue)! {
    return reject(RValue, alloc, pred, list);
}

// ============================================================================
// Folding, Scanning & Accumulating: reduce, reduceRight, reduceWhile, reduceBy, scan, mapAccum
// ============================================================================

/// Left fold over `list` (`R.reduce`).
pub fn reduce(comptime Acc: type, comptime T: type, reducer: fn (Acc, T) Acc, init_acc: Acc, list: []const T): Acc {
    let acc = init_acc;
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        acc = reducer(acc, list[i]);
    }
    return acc;
}

/// `RValue` `R.reduce` supporting early termination via `R.reduced`.
pub fn reduceV(reducer: fn (RValue, RValue) RValue, init_acc: RValue, list: []const RValue): RValue {
    let acc = init_acc;
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        acc = reducer(acc, list[i]);
        if (isReduced(acc)) {
            return unreduced(acc);
        }
    }
    return acc;
}

/// Right fold over `list` (`R.reduceRight`). Note Ramda's argument order: `reducer(elem, acc)`.
pub fn reduceRight(comptime T: type, comptime Acc: type, reducer: fn (T, Acc) Acc, init_acc: Acc, list: []const T): Acc {
    let acc = init_acc;
    let i: usize = list.len;
    while (i > 0) {
        i -= 1;
        acc = reducer(list[i], acc);
    }
    return acc;
}

/// `RValue` `R.reduceRight`.
pub fn reduceRightV(reducer: fn (RValue, RValue) RValue, init_acc: RValue, list: []const RValue): RValue {
    return reduceRight(RValue, RValue, reducer, init_acc, list);
}

/// Left fold that short-circuits as soon as `pred(acc, elem)` returns `false` (`R.reduceWhile`).
pub fn reduceWhile(
    comptime Acc: type,
    comptime T: type,
    pred: fn (Acc, T) bool,
    reducer: fn (Acc, T) Acc,
    init_acc: Acc,
    list: []const T,
): Acc {
    let acc = init_acc;
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        if (!pred(acc, list[i])) break;
        acc = reducer(acc, list[i]);
    }
    return acc;
}

/// `RValue` `R.reduceWhile`.
pub fn reduceWhileV(
    pred: fn (RValue, RValue) bool,
    reducer: fn (RValue, RValue) RValue,
    init_acc: RValue,
    list: []const RValue,
): RValue {
    return reduceWhile(RValue, RValue, pred, reducer, init_acc, list);
}

/// Key-value group result for `reduceBy`.
pub fn KeyedAcc(comptime Acc: type): type {
    return struct {
        key: []const u8,
        value: Acc,
    };
}

/// Groups elements by `key_fn` and reduces each group with `value_fn` starting from `init_acc` (`R.reduceBy`).
pub fn reduceBy(
    comptime T: type,
    comptime Acc: type,
    alloc: std.mem.Allocator,
    value_fn: fn (Acc, T) Acc,
    init_acc: Acc,
    key_fn: fn (T) []const u8,
    list: []const T,
): ([]KeyedAcc(Acc))! {
    let out: std.ArrayList(KeyedAcc(Acc)) = .empty;
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        const k = key_fn(list[i]);
        let found = false;
        let j: usize = 0;
        while (j < out.items.len) : (j += 1) {
            if (strEq(out.items[j].key, k)) {
                out.items[j].value = value_fn(out.items[j].value, list[i]);
                found = true;
                break;
            }
        }
        if (!found) {
            const EntryT = KeyedAcc(Acc);
            try out.append(alloc, EntryT{ key: k, value: value_fn(init_acc, list[i]) });
        }
    }
    return out.toOwnedSlice(alloc);
}

/// Like `reduce`, but returns a list of successively reduced values including `init_acc` (`R.scan`).
pub fn scan(
    comptime Acc: type,
    comptime T: type,
    alloc: std.mem.Allocator,
    reducer: fn (Acc, T) Acc,
    init_acc: Acc,
    list: []const T,
): ([]Acc)! {
    let out = try unsafe { alloc.alloc(Acc, list.len + 1) };
    let acc = init_acc;
    out[0] = acc;
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        acc = reducer(acc, list[i]);
        out[i + 1] = acc;
    }
    return out;
}

/// `RValue` `R.scan`.
pub fn scanV(alloc: std.mem.Allocator, reducer: fn (RValue, RValue) RValue, init_acc: RValue, list: []const RValue): ([]RValue)! {
    return scan(RValue, RValue, alloc, reducer, init_acc, list);
}

/// Step result returned by `mapAccum` / `mapAccumRight` callbacks.
pub fn AccumStep(comptime Acc: type, comptime B: type): type {
    return struct {
        acc: Acc,
        value: B,
    };
}

/// Final result returned by `mapAccum` / `mapAccumRight`.
pub fn MapAccumResult(comptime Acc: type, comptime B: type): type {
    return struct {
        acc: Acc,
        values: []B,
    };
}

/// Maps over `list` left-to-right while threading an accumulator (`R.mapAccum`).
pub fn mapAccum(
    comptime Acc: type,
    comptime A: type,
    comptime B: type,
    alloc: std.mem.Allocator,
    func: fn (Acc, A) AccumStep(Acc, B),
    init_acc: Acc,
    list: []const A,
): (MapAccumResult(Acc, B))! {
    let out = try unsafe { alloc.alloc(B, list.len) };
    let acc = init_acc;
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        const step = func(acc, list[i]);
        acc = step.acc;
        out[i] = step.value;
    }
    const ResT = MapAccumResult(Acc, B);
    return ResT{ acc: acc, values: out };
}

/// Maps over `list` right-to-left while threading an accumulator (`R.mapAccumRight`).
pub fn mapAccumRight(
    comptime Acc: type,
    comptime A: type,
    comptime B: type,
    alloc: std.mem.Allocator,
    func: fn (A, Acc) AccumStep(Acc, B),
    init_acc: Acc,
    list: []const A,
): (MapAccumResult(Acc, B))! {
    let out = try unsafe { alloc.alloc(B, list.len) };
    let acc = init_acc;
    let i: usize = list.len;
    while (i > 0) {
        i -= 1;
        const step = func(list[i], acc);
        acc = step.acc;
        out[i] = step.value;
    }
    const ResT = MapAccumResult(Acc, B);
    return ResT{ acc: acc, values: out };
}

/// Builds a list from a seed value using an iterator function returning `null` to stop (`R.unfold`).
pub fn UnfoldStep(comptime T: type, comptime Seed: type): type {
    return struct {
        value: T,
        next_seed: Seed,
    };
}

pub fn unfold(
    comptime T: type,
    comptime Seed: type,
    alloc: std.mem.Allocator,
    func: fn (Seed) UnfoldStep(T, Seed)?,
    seed: Seed,
): ([]T)! {
    let out: std.ArrayList(T) = .empty;
    let cur = seed;
    while (step := func(cur)) {
        try out.append(alloc, step.value);
        cur = step.next_seed;
    }
    return out.toOwnedSlice(alloc);
}

// ============================================================================
// Flattening, Chaining & Applicative: flatten, unnest, chain, ap
// ============================================================================

fn flattenInto(alloc: std.mem.Allocator, out: *std.ArrayList(RValue), v: RValue): void! {
    if (v.tag == .List) {
        let i: usize = 0;
        while (i < v.list_v.len) : (i += 1) {
            try flattenInto(alloc, out, v.list_v[i]);
        }
    } else {
        try out.append(alloc, v);
    }
}

/// Recursively flattens nested `RValue.List` values to a single flat list (`R.flatten`).
pub fn flatten(alloc: std.mem.Allocator, list: []const RValue): ([]RValue)! {
    let out: std.ArrayList(RValue) = .empty;
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        try flattenInto(alloc, *out, list[i]);
    }
    return out.toOwnedSlice(alloc);
}

/// Flattens a list of slices by one level (`R.unnest` for typed slices).
pub fn unnest(comptime T: type, alloc: std.mem.Allocator, nested: []const []const T): ([]T)! {
    let total: usize = 0;
    let i: usize = 0;
    while (i < nested.len) : (i += 1) {
        total += nested[i].len;
    }
    let out = try unsafe { alloc.alloc(T, total) };
    let pos: usize = 0;
    let j: usize = 0;
    while (j < nested.len) : (j += 1) {
        let k: usize = 0;
        while (k < nested[j].len) : (k += 1) {
            out[pos] = nested[j][k];
            pos += 1;
        }
    }
    return out;
}

/// Removes one level of nesting from an `RValue` list (`R.unnest`).
pub fn unnestV(alloc: std.mem.Allocator, list: []const RValue): ([]RValue)! {
    let out: std.ArrayList(RValue) = .empty;
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        if (list[i].tag == .List) {
            let j: usize = 0;
            while (j < list[i].list_v.len) : (j += 1) {
                try out.append(alloc, list[i].list_v[j]);
            }
        } else {
            try out.append(alloc, list[i]);
        }
    }
    return out.toOwnedSlice(alloc);
}

/// Maps `func` over `list` and concatenates the resulting slices (`R.chain` / `flatMap`).
pub fn chain(
    comptime A: type,
    comptime B: type,
    alloc: std.mem.Allocator,
    func: fn (A) []const B,
    list: []const A,
): ([]B)! {
    let out: std.ArrayList(B) = .empty;
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        const chunk = func(list[i]);
        let j: usize = 0;
        while (j < chunk.len) : (j += 1) {
            try out.append(alloc, chunk[j]);
        }
    }
    return out.toOwnedSlice(alloc);
}

/// Applies a list of functions to a list of values (Cartesian applicative `R.ap`).
pub fn ap(
    comptime A: type,
    comptime B: type,
    alloc: std.mem.Allocator,
    fns: []const (fn (A) B),
    values: []const A,
): ([]B)! {
    let out = try unsafe { alloc.alloc(B, fns.len * values.len) };
    let pos: usize = 0;
    let i: usize = 0;
    while (i < fns.len) : (i += 1) {
        let j: usize = 0;
        while (j < values.len) : (j += 1) {
            out[pos] = fns[i](values[j]);
            pos += 1;
        }
    }
    return out;
}

/// `RValue` `R.ap`.
pub fn apV(alloc: std.mem.Allocator, fns: []const (fn (RValue) RValue), values: []const RValue): ([]RValue)! {
    return ap(RValue, RValue, alloc, fns, values);
}

// ============================================================================
// Zipping, Cartesian Product & Transposition: zip, zipWith, zipObj, xprod, transpose
// ============================================================================

/// Generic zipped pair struct.
pub fn ZipPair(comptime A: type, comptime B: type): type {
    return struct {
        first: A,
        second: B,
    };
}

/// Creates a list of pairs from two lists, truncated to the shorter list (`R.zip`).
pub fn zip(comptime A: type, comptime B: type, alloc: std.mem.Allocator, xs: []const A, ys: []const B): ([]ZipPair(A, B))! {
    const PairT = ZipPair(A, B);
    const n = if (xs.len < ys.len) xs.len else ys.len;
    let out = try unsafe { alloc.alloc(PairT, n) };
    let i: usize = 0;
    while (i < n) : (i += 1) {
        out[i] = PairT{ first: xs[i], second: ys[i] };
    }
    return out;
}

/// Combines two lists element-wise using `func` (`R.zipWith`).
pub fn zipWith(
    comptime A: type,
    comptime B: type,
    comptime C: type,
    alloc: std.mem.Allocator,
    func: fn (A, B) C,
    xs: []const A,
    ys: []const B,
): ([]C)! {
    const n = if (xs.len < ys.len) xs.len else ys.len;
    let out = try unsafe { alloc.alloc(C, n) };
    let i: usize = 0;
    while (i < n) : (i += 1) {
        out[i] = func(xs[i], ys[i]);
    }
    return out;
}

/// Creates an `RValue.Obj` from parallel lists of keys and values (`R.zipObj`).
pub fn zipObj(alloc: std.mem.Allocator, keys: []const []const u8, vals: []const RValue): RValue! {
    const n = if (keys.len < vals.len) keys.len else vals.len;
    let out: std.ArrayList(ObjEntry) = .empty;
    let i: usize = 0;
    while (i < n) : (i += 1) {
        let updated = false;
        let j: usize = 0;
        while (j < out.items.len) : (j += 1) {
            if (strEq(out.items[j].key, keys[i])) {
                out.items[j].value = vals[i];
                updated = true;
                break;
            }
        }
        if (!updated) {
            try out.append(alloc, ObjEntry{ key: keys[i], value: vals[i] });
        }
    }
    return RValue.fromObj(try out.toOwnedSlice(alloc));
}

/// Creates a list of all possible pairs from `xs` and `ys` (`R.xprod`).
pub fn xprod(comptime A: type, comptime B: type, alloc: std.mem.Allocator, xs: []const A, ys: []const B): ([]ZipPair(A, B))! {
    const PairT = ZipPair(A, B);
    let out = try unsafe { alloc.alloc(PairT, xs.len * ys.len) };
    let pos: usize = 0;
    let i: usize = 0;
    while (i < xs.len) : (i += 1) {
        let j: usize = 0;
        while (j < ys.len) : (j += 1) {
            out[pos] = PairT{ first: xs[i], second: ys[j] };
            pos += 1;
        }
    }
    return out;
}

/// Transposes rows and columns of a 2D list (handles ragged rows like Ramda `R.transpose`).
pub fn transpose(comptime T: type, alloc: std.mem.Allocator, outer: []const []const T): ([][]T)! {
    let max_cols: usize = 0;
    let r: usize = 0;
    while (r < outer.len) : (r += 1) {
        if (outer[r].len > max_cols) max_cols = outer[r].len;
    }
    let out = try unsafe { alloc.alloc([]T, max_cols) };
    let c: usize = 0;
    while (c < max_cols) : (c += 1) {
        let col: std.ArrayList(T) = .empty;
        let row: usize = 0;
        while (row < outer.len) : (row += 1) {
            if (c < outer[row].len) {
                try col.append(alloc, outer[row][c]);
            }
        }
        out[c] = try col.toOwnedSlice(alloc);
    }
    return out;
}

// ============================================================================
// Windowing, Splitting, Grouping & Partitioning:
// aperture, splitAt, splitEvery, splitWhen, splitWhenever, groupBy, groupWith,
// collectBy, indexBy, partition
// ============================================================================

/// Returns sliding windows of size `n` over `list` (`R.aperture`).
pub fn aperture(comptime T: type, alloc: std.mem.Allocator, n: usize, list: []const T): ([][]const T)! {
    if (n == 0 || n > list.len) return unsafe { alloc.alloc([]const T, 0) };
    const elem_cnt = list.len - n + 1;
    let out = try unsafe { alloc.alloc([]const T, elem_cnt) };
    let i: usize = 0;
    while (i < elem_cnt) : (i += 1) {
        out[i] = list[i .. i + n];
    }
    return out;
}

/// Pair of list slices returned by `splitAt` / `splitWhen`.
pub fn SplitPair(comptime T: type): type {
    return struct {
        first: []const T,
        second: []const T,
    };
}

/// Splits a list at index `idx` (supports negative indices) (`R.splitAt`).
pub fn splitAt(comptime T: type, idx: i64, list: []const T): SplitPair(T) {
    const PairT = SplitPair(T);
    const pos = clampSliceIndex(idx, list.len);
    return PairT{ first: list[0..pos], second: list[pos..] };
}

/// Splits a list into chunks of size `n` (`R.splitEvery`).
pub fn splitEvery(comptime T: type, alloc: std.mem.Allocator, n: usize, list: []const T): ([][]const T)! {
    if (n == 0 || list.len == 0) return unsafe { alloc.alloc([]const T, 0) };
    const num_chunks = (list.len + n - 1) / n;
    let out = try unsafe { alloc.alloc([]const T, num_chunks) };
    let i: usize = 0;
    let pos: usize = 0;
    while (pos < list.len) : (i += 1) {
        const end = if (pos + n < list.len) pos + n else list.len;
        out[i] = list[pos..end];
        pos = end;
    }
    return out;
}

/// Splits `list` at the first element satisfying `pred` (`R.splitWhen`).
pub fn splitWhen(comptime T: type, pred: fn (T) bool, list: []const T): SplitPair(T) {
    const PairT = SplitPair(T);
    let i: usize = 0;
    while (i < list.len && !pred(list[i])) : (i += 1) {}
    return PairT{ first: list[0..i], second: list[i..] };
}

/// Splits `list` at every element satisfying `pred`, omitting separator elements and empty chunks (`R.splitWhenever`).
pub fn splitWhenever(comptime T: type, alloc: std.mem.Allocator, pred: fn (T) bool, list: []const T): ([][]const T)! {
    let out: std.ArrayList([]const T) = .empty;
    let start: usize = 0;
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        if (pred(list[i])) {
            if (i > start) {
                try out.append(alloc, list[start..i]);
            }
            start = i + 1;
        }
    }
    if (start < list.len) {
        try out.append(alloc, list[start..]);
    }
    return out.toOwnedSlice(alloc);
}

/// Grouped bucket entry returned by `groupBy`.
pub fn GroupBucket(comptime T: type): type {
    return struct {
        key: []const u8,
        items: []T,
    };
}

/// Splits `list` into groups keyed by `key_fn` (`R.groupBy`).
pub fn groupBy(comptime T: type, alloc: std.mem.Allocator, key_fn: fn (T) []const u8, list: []const T): ([]GroupBucket(T))! {
    let keys_list = ManagedVec<[]const u8>.init(alloc);
    let buckets: std.ArrayList(std.ArrayList(T)) = .empty;
    defer buckets.deinit(alloc);

    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        const k = key_fn(list[i]);
        let found_idx: usize? = null;
        let j: usize = 0;
        while (j < keys_list.items.len) : (j += 1) {
            if (strEq(keys_list.items[j], k)) {
                found_idx = j;
                break;
            }
        }
        if (idx := found_idx) {
            try buckets.items[idx].append(alloc, list[i]);
        } else {
            try keys_list.push(k);
            let b = ManagedVec<T>.init(alloc);
            try b.push(list[i]);
            try buckets.append(alloc, b);
        }
    }
    const BucketT = GroupBucket(T);
    let out = try unsafe { alloc.alloc(BucketT, keys_list.items.len) };
    let b_idx: usize = 0;
    while (b_idx < keys_list.items.len) : (b_idx += 1) {
        out[b_idx] = BucketT{
            key: keys_list.items[b_idx],
            items: try buckets.items[b_idx].toOwnedSlice(alloc),
        };
    }
    return out;
}

/// `RValue` `R.groupBy` returning an `RValue.Obj` of `RValue.List` buckets.
pub fn groupByV(alloc: std.mem.Allocator, key_fn: fn (RValue) []const u8, list: []const RValue): RValue! {
    const groups = try groupBy(RValue, alloc, key_fn, list);
    defer { unsafe { alloc.free(groups); } }
    let entries = try unsafe { alloc.alloc(ObjEntry, groups.len) };
    let i: usize = 0;
    while (i < groups.len) : (i += 1) {
        entries[i] = ObjEntry{ key: groups[i].key, value: RValue.fromList(groups[i].items) };
    }
    return RValue.fromObj(entries);
}

/// Groups elements into a list of lists by `key_fn`, discarding the keys (`R.collectBy`).
pub fn collectBy(comptime T: type, alloc: std.mem.Allocator, key_fn: fn (T) []const u8, list: []const T): ([][]T)! {
    const groups = try groupBy(T, alloc, key_fn, list);
    defer { unsafe { alloc.free(groups); } }
    let out = try unsafe { alloc.alloc([]T, groups.len) };
    let i: usize = 0;
    while (i < groups.len) : (i += 1) {
        out[i] = groups[i].items;
    }
    return out;
}

/// Groups consecutive elements where `pred(a, b)` is true (`R.groupWith`).
pub fn groupWith(comptime T: type, alloc: std.mem.Allocator, pred: fn (T, T) bool, list: []const T): ([][]const T)! {
    let out: std.ArrayList([]const T) = .empty;
    let i: usize = 0;
    while (i < list.len) {
        let next = i + 1;
        while (next < list.len && pred(list[next - 1], list[next])) : (next += 1) {}
        try out.append(alloc, list[i..next]);
        i = next;
    }
    return out.toOwnedSlice(alloc);
}

/// Key-item entry returned by `indexBy`.
pub fn IndexedEntry(comptime T: type): type {
    return struct {
        key: []const u8,
        value: T,
    };
}

/// Indexes `list` by `key_fn` (later elements overwrite earlier ones with the same key) (`R.indexBy`).
pub fn indexBy(comptime T: type, alloc: std.mem.Allocator, key_fn: fn (T) []const u8, list: []const T): ([]IndexedEntry(T))! {
    let out: std.ArrayList(IndexedEntry(T)) = .empty;
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        const k = key_fn(list[i]);
        let updated = false;
        let j: usize = 0;
        while (j < out.items.len) : (j += 1) {
            if (strEq(out.items[j].key, k)) {
                out.items[j].value = list[i];
                updated = true;
                break;
            }
        }
        if (!updated) {
            const EntryT = IndexedEntry(T);
            try out.append(alloc, EntryT{ key: k, value: list[i] });
        }
    }
    return out.toOwnedSlice(alloc);
}

/// Result of `partition`: `[matching, non_matching]`.
pub fn PartitionPair(comptime T: type): type {
    return struct {
        matched: []T,
        rest: []T,
    };
}

/// Splits `list` into elements that satisfy `pred` and elements that do not (`R.partition`).
pub fn partition(comptime T: type, alloc: std.mem.Allocator, pred: fn (T) bool, list: []const T): (PartitionPair(T))! {
    let matched: std.ArrayList(T) = .empty;
    let rest: std.ArrayList(T) = .empty;
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        if (pred(list[i])) {
            try matched.append(alloc, list[i]);
        } else {
            try rest.append(alloc, list[i]);
        }
    }
    const PartT = PartitionPair(T);
    return PartT{
        matched: try matched.toOwnedSlice(alloc),
        rest: try rest.toOwnedSlice(alloc),
    };
}

/// `RValue` `R.partition`.
pub fn partitionV(alloc: std.mem.Allocator, pred: fn (RValue) bool, list: []const RValue): (PartitionPair(RValue))! {
    return partition(RValue, alloc, pred, list);
}

// ============================================================================
// Pluck, Project, Sorting, Uniqueness, Without, Intersperse, Unwind
// ============================================================================

/// Extracts property `key` from every `RValue.Obj` in `list` (`R.pluck`).
pub fn pluck(alloc: std.mem.Allocator, key: []const u8, list: []const RValue): ([]RValue)! {
    let out = try unsafe { alloc.alloc(RValue, list.len) };
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        if (list[i].tag == .Obj) {
            if (val := getEntry(list[i].obj_v, key)) {
                out[i] = val;
            } else {
                out[i] = RValue.nil();
            }
        } else {
            out[i] = RValue.nil();
        }
    }
    return out;
}

/// Picks a subset of `props_list` from every `RValue.Obj` in `list` (`R.project`).
pub fn project(alloc: std.mem.Allocator, props_list: []const []const u8, list: []const RValue): ([]RValue)! {
    let out = try unsafe { alloc.alloc(RValue, list.len) };
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        let entries: std.ArrayList(ObjEntry) = .empty;
        if (list[i].tag == .Obj) {
            let p: usize = 0;
            while (p < props_list.len) : (p += 1) {
                if (val := getEntry(list[i].obj_v, props_list[p])) {
                    try entries.append(alloc, ObjEntry{ key: props_list[p], value: val });
                } else {
                    try entries.append(alloc, ObjEntry{ key: props_list[p], value: RValue.nil() });
                }
            }
        }
        out[i] = RValue.fromObj(try entries.toOwnedSlice(alloc));
    }
    return out;
}

/// Returns a new stably sorted copy of `list` according to comparator `cmp` (`R.sort`).
pub fn sort(comptime T: type, alloc: std.mem.Allocator, cmp: fn (T, T) i32, list: []const T): ([]T)! {
    let out = try unsafe { alloc.dupe(T, list) };
    if (out.len <= 1) return out;
    let i: usize = 1;
    while (i < out.len) : (i += 1) {
        const key = out[i];
        let j = i;
        while (j > 0 && cmp(out[j - 1], key) > 0) : (j -= 1) {
            out[j] = out[j - 1];
        }
        out[j] = key;
    }
    return out;
}

/// Sorts a copy of `list` by the scalar key returned by `key_fn` (`R.sortBy`).
pub fn sortBy(comptime T: type, comptime K: type, alloc: std.mem.Allocator, key_fn: fn (T) K, list: []const T): ([]T)! {
    let out = try unsafe { alloc.dupe(T, list) };
    if (out.len <= 1) return out;
    let i: usize = 1;
    while (i < out.len) : (i += 1) {
        const item = out[i];
        const k = key_fn(item);
        let j = i;
        while (j > 0 && key_fn(out[j - 1]) > k) : (j -= 1) {
            out[j] = out[j - 1];
        }
        out[j] = item;
    }
    return out;
}

/// `RValue` `R.sortBy` using `compareValues`.
pub fn sortByV(alloc: std.mem.Allocator, key_fn: fn (RValue) RValue, list: []const RValue): ([]RValue)! {
    let out = try unsafe { alloc.dupe(RValue, list) };
    if (out.len <= 1) return out;
    let i: usize = 1;
    while (i < out.len) : (i += 1) {
        const item = out[i];
        const k = key_fn(item);
        let j = i;
        while (j > 0 && compareValues(key_fn(out[j - 1]), k) > 0) : (j -= 1) {
            out[j] = out[j - 1];
        }
        out[j] = item;
    }
    return out;
}

/// Returns a new list with only unique elements (preserving first occurrence) (`R.uniq`).
pub fn uniq(comptime T: type, alloc: std.mem.Allocator, list: []const T): ([]T)! {
    let out: std.ArrayList(T) = .empty;
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        let seen = false;
        let j: usize = 0;
        while (j < out.items.len) : (j += 1) {
            if (out.items[j] == list[i]) {
                seen = true;
                break;
            }
        }
        if (!seen) {
            try out.append(alloc, list[i]);
        }
    }
    return out.toOwnedSlice(alloc);
}

/// `RValue` `R.uniq` using deep `equals`.
pub fn uniqV(alloc: std.mem.Allocator, list: []const RValue): ([]RValue)! {
    return uniqWith(RValue, alloc, equals, list);
}

/// Returns a new list with unique elements as determined by `key_fn` (`R.uniqBy`).
pub fn uniqBy(comptime T: type, comptime K: type, alloc: std.mem.Allocator, key_fn: fn (T) K, list: []const T): ([]T)! {
    let out: std.ArrayList(T) = .empty;
    let seen_keys = ManagedVec<K>.init(alloc);
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        const k = key_fn(list[i]);
        let seen = false;
        let j: usize = 0;
        while (j < seen_keys.items.len) : (j += 1) {
            if (seen_keys.items[j] == k) {
                seen = true;
                break;
            }
        }
        if (!seen) {
            try seen_keys.push(k);
            try out.append(alloc, list[i]);
        }
    }
    return out.toOwnedSlice(alloc);
}

/// `RValue` `R.uniqBy`.
pub fn uniqByV(alloc: std.mem.Allocator, key_fn: fn (RValue) RValue, list: []const RValue): ([]RValue)! {
    let out: std.ArrayList(RValue) = .empty;
    let seen_keys = ManagedVec<RValue>.init(alloc);
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        const k = key_fn(list[i]);
        let seen = false;
        let j: usize = 0;
        while (j < seen_keys.items.len) : (j += 1) {
            if (equals(seen_keys.items[j], k)) {
                seen = true;
                break;
            }
        }
        if (!seen) {
            try seen_keys.push(k);
            try out.append(alloc, list[i]);
        }
    }
    return out.toOwnedSlice(alloc);
}

/// Returns a new list with unique elements according to custom equality predicate `eq_fn` (`R.uniqWith`).
pub fn uniqWith(comptime T: type, alloc: std.mem.Allocator, eq_fn: fn (T, T) bool, list: []const T): ([]T)! {
    let out: std.ArrayList(T) = .empty;
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        let seen = false;
        let j: usize = 0;
        while (j < out.items.len) : (j += 1) {
            if (eq_fn(out.items[j], list[i])) {
                seen = true;
                break;
            }
        }
        if (!seen) {
            try out.append(alloc, list[i]);
        }
    }
    return out.toOwnedSlice(alloc);
}

/// Returns a list without all values contained in `exclude` (`R.without`).
pub fn without(comptime T: type, alloc: std.mem.Allocator, exclude: []const T, list: []const T): ([]T)! {
    let out: std.ArrayList(T) = .empty;
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        let drop_it = false;
        let j: usize = 0;
        while (j < exclude.len) : (j += 1) {
            if (exclude[j] == list[i]) {
                drop_it = true;
                break;
            }
        }
        if (!drop_it) {
            try out.append(alloc, list[i]);
        }
    }
    return out.toOwnedSlice(alloc);
}

/// `RValue` `R.without` using deep `equals`.
pub fn withoutV(alloc: std.mem.Allocator, exclude: []const RValue, list: []const RValue): ([]RValue)! {
    let out: std.ArrayList(RValue) = .empty;
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        let drop_it = false;
        let j: usize = 0;
        while (j < exclude.len) : (j += 1) {
            if (equals(exclude[j], list[i])) {
                drop_it = true;
                break;
            }
        }
        if (!drop_it) {
            try out.append(alloc, list[i]);
        }
    }
    return out.toOwnedSlice(alloc);
}

/// Creates a new list with `sep` interposed between elements of `list` (`R.intersperse`).
pub fn intersperse(comptime T: type, alloc: std.mem.Allocator, sep: T, list: []const T): ([]T)! {
    if (list.len <= 1) return unsafe { alloc.dupe(T, list) };
    let out = try unsafe { alloc.alloc(T, list.len * 2 - 1) };
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        out[i * 2] = list[i];
        if (i + 1 < list.len) {
            out[i * 2 + 1] = sep;
        }
    }
    return out;
}

/// `RValue` `R.intersperse`.
pub fn intersperseV(alloc: std.mem.Allocator, sep: RValue, list: []const RValue): ([]RValue)! {
    return intersperse(RValue, alloc, sep, list);
}

/// Sequences a list of optionals `[]const (T?)` into an optional list `([]T)?` (`R.sequence` for Maybe).
pub fn sequenceOpt(comptime T: type, alloc: std.mem.Allocator, list: []const (T?)): (([]T)?)! {
    let out = try unsafe { alloc.alloc(T, list.len) };
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        if (v := list[i]) {
            out[i] = v;
        } else {
            unsafe { alloc.free(out); }
            return null;
        }
    }
    return out;
}

/// Maps `func` returning `B?` over `list` and sequences the results into `([]B)?` (`R.traverse` for Maybe).
pub fn traverseOpt(comptime A: type, comptime B: type, alloc: std.mem.Allocator, func: fn (A) B?, list: []const A): (([]B)?)! {
    let out = try unsafe { alloc.alloc(B, list.len) };
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        if (v := func(list[i])) {
            out[i] = v;
        } else {
            unsafe { alloc.free(out); }
            return null;
        }
    }
    return out;
}

/// Unwinds an `RValue.Obj` on a list-valued property `key`, producing one object per element (`R.unwind`).
pub fn unwind(alloc: std.mem.Allocator, key: []const u8, obj: RValue): ([]RValue)! {
    if (obj.tag != .Obj) {
        let single = try unsafe { alloc.alloc(RValue, 1) };
        single[0] = obj;
        return single;
    }
    const found = getEntry(obj.obj_v, key);
    if (found == null || found.?.tag != .List) {
        let single = try unsafe { alloc.alloc(RValue, 1) };
        single[0] = obj;
        return single;
    }
    const items = found.?.list_v;
    let out = try unsafe { alloc.alloc(RValue, items.len) };
    let i: usize = 0;
    while (i < items.len) : (i += 1) {
        let entries = try unsafe { alloc.alloc(ObjEntry, obj.obj_v.len) };
        let j: usize = 0;
        while (j < obj.obj_v.len) : (j += 1) {
            if (strEq(obj.obj_v[j].key, key)) {
                entries[j] = ObjEntry{ key: key, value: items[i] };
            } else {
                entries[j] = obj.obj_v[j];
            }
        }
        out[i] = RValue.fromObj(entries);
    }
    return out;
}
