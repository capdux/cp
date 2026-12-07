// cap/test/testPkgSafemem.cp — Tests for safemem package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    idxCheck,
    lenCheck,
    copyOver,
    tryCopyOver,
    writeBytes,
    prepend,
} from "safemem";

test("safemem: copyOver empty and overlapping forward/backward", () => {
    let empty: [0]i32 = [];
    copyOver(i32, &empty, 0, 0, 0);

    let arr: [6]i32 = [0, 1, 2, 3, 4, 5];
    // Forward overlap: dest < src
    copyOver(i32, &arr, 2, 0, 4);
    expect(arr[0] == 2).toBe(true);
    expect(arr[1] == 3).toBe(true);
    expect(arr[2] == 4).toBe(true);
    expect(arr[3] == 5).toBe(true);

    let arr2: [6]i32 = [10, 20, 30, 40, 50, 60];
    // Backward overlap: dest > src
    copyOver(i32, &arr2, 0, 2, 4);
    expect(arr2[0] == 10).toBe(true);
    expect(arr2[1] == 20).toBe(true);
    expect(arr2[2] == 10).toBe(true);
    expect(arr2[3] == 20).toBe(true);
    expect(arr2[4] == 30).toBe(true);
    expect(arr2[5] == 40).toBe(true);
});

test("safemem: tryCopyOver bounds and overflow checks", () => {
    let arr: [6]i32 = [0, 1, 2, 3, 4, 5];
    const r1 = tryCopyOver(i32, &arr, 2, 1, 7);
    expect(std.meta.isError(r1)).toBe(true);

    const r2 = tryCopyOver(i32, &arr, 10, 0, 1);
    expect(std.meta.isError(r2)).toBe(true);

    const r3 = tryCopyOver(i32, &arr, 1, 2, 3);
    expect(!std.meta.isError(r3)).toBe(true);
    expect(arr[2] == 1).toBe(true);
    expect(arr[3] == 2).toBe(true);
    expect(arr[4] == 3).toBe(true);

    idxCheck(6, 5);
    lenCheck(6, 2, 4);
});

test("safemem: writeBytes", () => {
    let buf: [5]u8 = [1, 2, 3, 4, 5];
    writeBytes(&buf, 0xAB);
    for (b of buf) {
        expect(b == 0xAB).toBe(true);
    }

    let empty: [0]u8 = [];
    writeBytes(&empty, 0xFF);
});

test("safemem: prepend empty, non-empty, and bool", () => {
    const alloc = std.testing.allocator;

    let v1: std.ArrayList(i32) = .empty;
    defer v1.deinit(alloc);
    const s1: [3]i32 = [1, 2, 3];
    try prepend(i32, alloc, &s1, &v1);
    expect(v1.items.len == 3).toBe(true);
    expect(v1.items[0] == 1).toBe(true);
    expect(v1.items[2] == 3).toBe(true);

    let v2: std.ArrayList(i32) = .empty;
    defer v2.deinit(alloc);
    const init2: [3]i32 = [3, 4, 5];
    try v2.appendSlice(alloc, &init2);
    const p2: [2]i32 = [1, 2];
    try prepend(i32, alloc, &p2, &v2);
    expect(v2.items.len == 5).toBe(true);
    expect(v2.items[0] == 1).toBe(true);
    expect(v2.items[1] == 2).toBe(true);
    expect(v2.items[2] == 3).toBe(true);
    expect(v2.items[3] == 4).toBe(true);
    expect(v2.items[4] == 5).toBe(true);

    // Prepend empty slice is a no-op
    const empty_s: [0]i32 = [];
    try prepend(i32, alloc, &empty_s, &v2);
    expect(v2.items.len == 5).toBe(true);

    // Prepend bool
    let vb: std.ArrayList(bool) = .empty;
    defer vb.deinit(alloc);
    try vb.append(alloc, false);
    const pb: [1]bool = [true];
    try prepend(bool, alloc, &pb, &vb);
    expect(vb.items.len == 2).toBe(true);
    expect(vb.items[0] == true).toBe(true);
    expect(vb.items[1] == false).toBe(true);
});
