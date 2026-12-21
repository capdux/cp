// Sorting, deduplication, binary search, chaining, and unwrap helpers matching `const-str/__ctfe/{sorted, chain, unwrap}.rs`.

const std = @import("std");
import { compare, cmpIgnoreAsciiCase, equal } from "./bytes.cp";

/// Returns a newly allocated slice containing `items` sorted lexicographically ascending (`const_str::sorted!`).
pub fn sortedStrings(allocator: std.mem.Allocator, items: []const []const u8): ([][]const u8)! {
    let out = try unsafe { allocator.dupe([]const u8, items) };
    sortSliceAsc(out);
    return out;
}

/// Returns a newly allocated slice containing `items` sorted lexicographically descending.
pub fn sortedStringsDesc(allocator: std.mem.Allocator, items: []const []const u8): ([][]const u8)! {
    let out = try unsafe { allocator.dupe([]const u8, items) };
    sortSliceDesc(out);
    return out;
}

/// Returns a newly allocated slice containing `items` sorted ignoring ASCII case.
pub fn sortedStringsIgnoreCase(allocator: std.mem.Allocator, items: []const []const u8): ([][]const u8)! {
    let out = try unsafe { allocator.dupe([]const u8, items) };
    let i: usize = 1;
    while (i < out.len) : (i += 1) {
        const key = out[i];
        let j = i;
        while (j > 0 and cmpIgnoreAsciiCase(out[j - 1], key) == .Greater) {
            out[j] = out[j - 1];
            j -= 1;
        }
        out[j] = key;
    }
    return out;
}

/// Sorts a mutable string slice in-place in ascending lexicographical order.
pub fn sortSliceAsc(items: [][]const u8) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j = i;
        while (j > 0 and compare(items[j - 1], key) == .Greater) {
            items[j] = items[j - 1];
            j -= 1;
        }
        items[j] = key;
    }
}

/// Sorts a mutable string slice in-place in descending lexicographical order.
pub fn sortSliceDesc(items: [][]const u8) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j = i;
        while (j > 0 and compare(items[j - 1], key) == .Less) {
            items[j] = items[j - 1];
            j -= 1;
        }
        items[j] = key;
    }
}

/// Returns true if `items` is sorted in non-decreasing lexicographical order.
pub fn isSortedStrings(items: []const []const u8): bool {
    if (items.len <= 1) return true;
    for (i of 1..items.len) {
        if (compare(items[i - 1], items[i]) == .Greater) return false;
    }
    return true;
}

/// Returns a sorted, deduplicated slice of strings.
pub fn sortedUniqueStrings(allocator: std.mem.Allocator, items: []const []const u8): ([][]const u8)! {
    const sorted = try sortedStrings(allocator, items);
    defer { unsafe { allocator.free(sorted); } }
    let out = std.ArrayList([]const u8).empty;
    errdefer out.deinit(allocator);
    for (s of sorted) {
        if (out.items.len == 0 or !equal(out.items[out.items.len - 1], s)) {
            try out.append(allocator, s);
        }
    }
    return out.toOwnedSlice(allocator);
}

/// Binary searches a sorted slice of strings for `target`, returning its index or `null`.
pub fn binarySearchStrings(sorted_items: []const []const u8, target: []const u8): usize? {
    let lo: usize = 0;
    let hi: usize = sorted_items.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        switch (compare(sorted_items[mid], target)) {
            .Equal => return mid,
            .Less => lo = mid + 1,
            .Greater => hi = mid,
        }
    }
    return null;
}

/// Returns the lexicographically smallest string in `items`, or `null` if empty.
pub fn minString(items: []const []const u8): ([]const u8)? {
    if (items.len == 0) return null;
    let best = items[0];
    for (i of 1..items.len) {
        if (compare(items[i], best) == .Less) best = items[i];
    }
    return best;
}

/// Returns the lexicographically largest string in `items`, or `null` if empty.
pub fn maxString(items: []const []const u8): ([]const u8)? {
    if (items.len == 0) return null;
    let best = items[0];
    for (i of 1..items.len) {
        if (compare(items[i], best) == .Greater) best = items[i];
    }
    return best;
}

/// Sorts bytes in ascending order into a newly allocated buffer.
pub fn sortedBytes(allocator: std.mem.Allocator, bytes: []const u8): ([]u8)! {
    let out = try unsafe { allocator.dupe(u8, bytes) };
    let i: usize = 1;
    while (i < out.len) : (i += 1) {
        const key = out[i];
        let j = i;
        while (j > 0 and out[j - 1] > key) {
            out[j] = out[j - 1];
            j -= 1;
        }
        out[j] = key;
    }
    return out;
}

/// Chains two string slices into a single newly allocated slice (`const_str::chain!`).
pub fn chainSlices(allocator: std.mem.Allocator, a: []const []const u8, b: []const []const u8): ([][]const u8)! {
    let out = try unsafe { allocator.alloc([]const u8, a.len + b.len) };
    for (i of 0..a.len) out[i] = a[i];
    for (i of 0..b.len) out[a.len + i] = b[i];
    return out;
}

/// Unwraps an optional string, returning `fallback` if `null` (`const_str::unwrap!`).
pub fn unwrapOr(opt: ([]const u8)?, fallback: []const u8): []const u8 {
    return opt orelse fallback;
}

/// Unwraps an optional string, returning `""` if `null`.
pub fn unwrapOrEmpty(opt: ([]const u8)?): []const u8 {
    return opt orelse "";
}
