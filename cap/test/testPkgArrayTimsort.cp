// Tests for array-timsort (npm/array-timsort@1.0.3)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    DEFAULT_MIN_MERGE,
    DEFAULT_MIN_GALLOPING,
    log10,
    minRunLength,
    alphabeticalCompare,
    alphabeticalCompareStr,
    numericCompare,
    sort,
    sortRange,
    sortStrings,
} from "array-timsort";

test("array-timsort: helpers, alphabeticalCompare, and small array sort", () => {
    const alloc = std.testing.allocator;

    expect(DEFAULT_MIN_MERGE == 32).toBe(true);
    expect(DEFAULT_MIN_GALLOPING == 7).toBe(true);
    expect(log10(0) == 0).toBe(true);
    expect(log10(9) == 0).toBe(true);
    expect(log10(10) == 1).toBe(true);
    expect(log10(999) == 2).toBe(true);
    expect(log10(1000000) == 6).toBe(true);
    expect(minRunLength(10) == 10).toBe(true);
    expect(minRunLength(64) == 16).toBe(true);
    expect(minRunLength(65) == 17).toBe(true);

    // Default alphabetical sort: "10" < "2"
    expect(alphabeticalCompare(10, 2) < 0).toBe(true);
    expect(alphabeticalCompareStr("abc", "abd") < 0).toBe(true);

    let arr: [5]i64 = [10, 2, 1, 20, 3];
    const perm = try sort(alloc, &arr, null);
    defer alloc.free(perm);
    expect(arr[0] == 1).toBe(true);
    expect(arr[1] == 10).toBe(true);
    expect(arr[2] == 2).toBe(true);
    expect(arr[3] == 20).toBe(true);
    expect(arr[4] == 3).toBe(true);
    expect(perm[0] == 2).toBe(true);
    expect(perm[1] == 0).toBe(true);
});

test("array-timsort: large array mergeLow/mergeHigh/galloping and subrange sort", () => {
    const alloc = std.testing.allocator;

    // 200 elements exercising multiple runs, mergeLow, mergeHigh, and galloping
    let data = try alloc.alloc(i64, 200);
    defer alloc.free(data);

    let i: usize = 0;
    while (i < 200) {
        const v: i64 = @as(i64, @intCast((i * 73 + 19) % 200));
        data[i] = v;
        i += 1;
    }

    const perm = try sort(alloc, data, numericCompare);
    defer alloc.free(perm);

    let j: usize = 1;
    while (j < 200) {
        expect(data[j - 1] <= data[j]).toBe(true);
        j += 1;
    }

    // Subrange sort [2, 6)
    let sub: [8]i64 = [99, 88, 5, 1, 4, 2, 77, 66];
    const sub_perm = try sortRange(alloc, &sub, numericCompare, 2, 6);
    defer alloc.free(sub_perm);
    expect(sub[0] == 99 && sub[1] == 88).toBe(true);
    expect(sub[2] == 1 && sub[3] == 2 && sub[4] == 4 && sub[5] == 5).toBe(true);
    expect(sub[6] == 77 && sub[7] == 66).toBe(true);

    // String sorting
    let words: [4][]const u8 = ["banana", "apple", "cherry", "apricot"];
    const w_perm = try sortStrings(alloc, &words, null);
    defer alloc.free(w_perm);
    expect(std.mem.eql(u8, words[0], "apple")).toBe(true);
    expect(std.mem.eql(u8, words[1], "apricot")).toBe(true);
    expect(std.mem.eql(u8, words[2], "banana")).toBe(true);
    expect(std.mem.eql(u8, words[3], "cherry")).toBe(true);
    expect(w_perm[0] == 1 && w_perm[1] == 3).toBe(true);
});
