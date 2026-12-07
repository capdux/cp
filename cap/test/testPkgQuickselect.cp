// Tests for quickselect (npm/quickselect@3.0.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { quickselect, defaultCompare } from "quickselect";

fn descCompare(a: f64, b: f64): i32 {
    return if (a > b) -1 else if (a < b) 1 else 0;
}

test("quickselect: partitions f64 slice around k-th smallest element", () => {
    let arr: [20]f64 = [
        65, 28, 59, 33, 21, 56, 22, 95, 50, 12,
        90, 53, 28, 77, 39, 10, 88, 41, 63, 19,
    ];
    const k: usize = 8;
    quickselect(&arr, k, null, null, null);

    const pivot = arr[k];
    let i: usize = 0;
    while (i < k) {
        expect(arr[i] <= pivot).toBe(true);
        i += 1;
    }
    i = k + 1;
    while (i < arr.len) {
        expect(arr[i] >= pivot).toBe(true);
        i += 1;
    }
    expect(pivot == 39.0).toBe(true);
});

test("quickselect: custom descending comparator, subrange, and >600 Floyd-Rivest", () => {
    let arr: [8]f64 = [5, 1, 9, 3, 7, 2, 8, 4];
    quickselect(&arr, 2, 0, 7, &descCompare);
    expect(arr[2] == 7.0).toBe(true);
    expect(arr[0] >= 7.0).toBe(true);
    expect(arr[1] >= 7.0).toBe(true);

    let sub: [6]f64 = [100, 50, 10, 40, 20, 1];
    quickselect(&sub, 2, 1, 4, null);
    expect(sub[0] == 100.0).toBe(true);
    expect(sub[5] == 1.0).toBe(true);
    expect(sub[2] == 20.0).toBe(true);

    expect(defaultCompare(1.0, 2.0) == -1).toBe(true);
    expect(defaultCompare(2.0, 2.0) == 0).toBe(true);
    expect(defaultCompare(3.0, 2.0) == 1).toBe(true);

    const alloc = std.testing.allocator;
    const n: usize = 1000;
    let data = try alloc.alloc(f64, n);
    defer alloc.free(data);

    let i: usize = 0;
    while (i < n) {
        data[i] = @floatFromInt((i * 397 + 13) % n);
        i += 1;
    }
    const k: usize = 500;
    quickselect(data, k, null, null, null);
    expect(data[k] == 500.0).toBe(true);
    i = 0;
    while (i < k) {
        expect(data[i] <= 500.0).toBe(true);
        i += 1;
    }
});
