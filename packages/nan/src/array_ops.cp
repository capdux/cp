// nan::array_ops — V8 Array manipulation helpers backed by NanObjectStore
const std = @import("std");
import { NanValue } from "./value.cp";
import { NanObjectStore } from "./object_store.cp";
import { nanStrictEquals, nanToString } from "./converters.cp";

/// Find the first index of `target` in array `arr_id` using `===`.
pub fn arrayIndexOf(store: *NanObjectStore, arr_id: u64, target: NanValue, from_index: usize): usize? {
    let len = store.arrayLength(arr_id);
    if (from_index >= len) return null;
    let i = from_index;
    while (i < len) : (i += 1) {
        let el = store.getElement(arr_id, i).fromMaybe(NanValue.undefinedVal());
        if (nanStrictEquals(el, target)) return i;
    }
    return null;
}

/// Find the last index of `target` in array `arr_id` using `===`.
pub fn arrayLastIndexOf(store: *NanObjectStore, arr_id: u64, target: NanValue): usize? {
    let len = store.arrayLength(arr_id);
    let i = len;
    while (i > 0) {
        i -= 1;
        let el = store.getElement(arr_id, i).fromMaybe(NanValue.undefinedVal());
        if (nanStrictEquals(el, target)) return i;
    }
    return null;
}

/// Check whether `target` exists in array `arr_id`.
pub fn arrayIncludes(store: *NanObjectStore, arr_id: u64, target: NanValue): bool {
    return arrayIndexOf(store, arr_id, target, 0) != null;
}

/// Create a new array containing elements `[start..end)` of `arr_id`.
pub fn arraySlice(store: *NanObjectStore, allocator: std.mem.Allocator, arr_id: u64, start: usize, end: usize): !NanValue {
    let len = store.arrayLength(arr_id);
    let s = if (start > len) len else start;
    let e = if (end > len) len else end;
    let count = if (e > s) e - s else 0;
    let out = try store.newArray(allocator, 0);
    let i: usize = 0;
    while (i < count) : (i += 1) {
        let el = store.getElement(arr_id, s + i).fromMaybe(NanValue.undefinedVal());
        * = try store.arrayPush(allocator, out.obj_id, el);
    }
    return out;
}

/// Concatenate two arrays into a newly allocated array.
pub fn arrayConcat(store: *NanObjectStore, allocator: std.mem.Allocator, a_id: u64, b_id: u64): !NanValue {
    let out = try store.newArray(allocator, 0);
    let len_a = store.arrayLength(a_id);
    let i: usize = 0;
    while (i < len_a) : (i += 1) {
        let el = store.getElement(a_id, i).fromMaybe(NanValue.undefinedVal());
        * = try store.arrayPush(allocator, out.obj_id, el);
    }
    let len_b = store.arrayLength(b_id);
    let j: usize = 0;
    while (j < len_b) : (j += 1) {
        let el = store.getElement(b_id, j).fromMaybe(NanValue.undefinedVal());
        * = try store.arrayPush(allocator, out.obj_id, el);
    }
    return out;
}

/// Reverse elements of array `arr_id` in place.
pub fn arrayReverse(store: *NanObjectStore, allocator: std.mem.Allocator, arr_id: u64): !void {
    let len = store.arrayLength(arr_id);
    if (len < 2) return;
    let lo: usize = 0;
    let hi: usize = len - 1;
    while (lo < hi) {
        let a = store.getElement(arr_id, lo).fromMaybe(NanValue.undefinedVal());
        let b = store.getElement(arr_id, hi).fromMaybe(NanValue.undefinedVal());
        * = try store.setElement(allocator, arr_id, lo, b);
        * = try store.setElement(allocator, arr_id, hi, a);
        lo += 1;
        hi -= 1;
    }
}

/// Fill elements `[start..end)` of `arr_id` with `fill_val`.
pub fn arrayFill(store: *NanObjectStore, allocator: std.mem.Allocator, arr_id: u64, fill_val: NanValue, start: usize, end: usize): !void {
    let len = store.arrayLength(arr_id);
    let s = if (start > len) len else start;
    let e = if (end > len) len else end;
    let i = s;
    while (i < e) : (i += 1) {
        * = try store.setElement(allocator, arr_id, i, fill_val);
    }
}

/// Join array elements into a newly allocated string separated by `sep`.
pub fn arrayJoin(store: *NanObjectStore, allocator: std.mem.Allocator, arr_id: u64, sep: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    let len = store.arrayLength(arr_id);
    let i: usize = 0;
    while (i < len) : (i += 1) {
        if (i > 0) try out.appendSlice(allocator, sep);
        let el = store.getElement(arr_id, i).fromMaybe(NanValue.undefinedVal());
        if (!el.isNullOrUndefined()) {
            const s = try nanToString(allocator, el);
            defer allocator.free(s);
            try out.appendSlice(allocator, s);
        }
    }
    return try out.toOwnedSlice(allocator);
}

/// Shift the first element off an array and return it.
pub fn arrayShift(store: *NanObjectStore, allocator: std.mem.Allocator, arr_id: u64): !NanValue {
    let len = store.arrayLength(arr_id);
    if (len == 0) return NanValue.undefinedVal();
    let first = store.getElement(arr_id, 0).fromMaybe(NanValue.undefinedVal());
    let i: usize = 1;
    while (i < len) : (i += 1) {
        let next_v = store.getElement(arr_id, i).fromMaybe(NanValue.undefinedVal());
        * = try store.setElement(allocator, arr_id, i - 1, next_v);
    }
    * = store.arrayPop(arr_id);
    return first;
}

/// Map an array of values through a transform function into a new array.
pub fn arrayMap(store: *NanObjectStore, allocator: std.mem.Allocator, arr_id: u64, f: *const fn (NanValue, usize) NanValue): !NanValue {
    let len = store.arrayLength(arr_id);
    let out = try store.newArray(allocator, 0);
    let i: usize = 0;
    while (i < len) : (i += 1) {
        let el = store.getElement(arr_id, i).fromMaybe(NanValue.undefinedVal());
        * = try store.arrayPush(allocator, out.obj_id, f(el, i));
    }
    return out;
}

/// Filter an array of values through a predicate function into a new array.
pub fn arrayFilter(store: *NanObjectStore, allocator: std.mem.Allocator, arr_id: u64, pred: *const fn (NanValue, usize) bool): !NanValue {
    let len = store.arrayLength(arr_id);
    let out = try store.newArray(allocator, 0);
    let i: usize = 0;
    while (i < len) : (i += 1) {
        let el = store.getElement(arr_id, i).fromMaybe(NanValue.undefinedVal());
        if (pred(el, i)) {
            * = try store.arrayPush(allocator, out.obj_id, el);
        }
    }
    return out;
}
