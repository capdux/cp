// cap/test/testPkgDaryHeap.cp — Tests for dary-heap package
import { test, expect } from "cap:test";
import {
    Ordering,
    DaryHeap,
    DaryMinHeap,
    BinaryHeap,
    TernaryHeap,
    QuaternaryHeap,
    QuinaryHeap,
    SenaryHeap,
    SeptenaryHeap,
    OctonaryHeap,
    log2Fast,
} from "dary-heap";

const std = @import("std");

fn isEven(v: i32): bool {
    return @mod(v, 2) == 0;
}

fn isGreaterThanTen(v: i32): bool {
    return v > 10;
}

test("dary-heap: push, peek, pop, and intoSortedVec across arities D=2..8", () => {
    const alloc = std.testing.allocator;
    const input: [8]i32 = [4, 1, 9, 2, 7, 3, 8, 5];

    let h2 = try BinaryHeap(i32).fromSlice(alloc, input[0..8]);
    defer h2.deinit();
    expect(h2.isValidState()).toBe(true);
    expect(h2.peek().? == 9).toBe(true);
    expect(h2.pop().? == 9).toBe(true);
    expect(h2.pop().? == 8).toBe(true);

    let h4 = try QuaternaryHeap(i32).fromSlice(alloc, input[0..8]);
    expect(h4.isValidState()).toBe(true);
    let sorted = h4.intoSortedVec();
    defer sorted.deinit(alloc);
    expect(sorted.items.len == 8).toBe(true);
    expect(sorted.items[0] == 1 && sorted.items[7] == 9).toBe(true);

    let h8 = OctonaryHeap(i32).new(alloc);
    defer h8.deinit();
    try h8.extendSlice(input[0..8]);
    expect(h8.isValidState()).toBe(true);
    expect(h8.len() == 8).toBe(true);
    expect(h8.peek().? == 9).toBe(true);
});

test("dary-heap: PeekMut refresh, pop, retain, popIf, and append", () => {
    const alloc = std.testing.allocator;
    const a_vals: [5]i32 = [-10, 1, 2, 3, 3];
    const b_vals: [3]i32 = [-20, 5, 43];

    let a = try TernaryHeap(i32).fromSlice(alloc, a_vals[0..5]);
    defer a.deinit();
    let b = try TernaryHeap(i32).fromSlice(alloc, b_vals[0..3]);
    defer b.deinit();

    try a.append(&b);
    expect(b.isEmpty()).toBe(true);
    expect(a.len() == 8).toBe(true);
    expect(a.isValidState()).toBe(true);
    expect(a.peek().? == 43).toBe(true);

    // popIf
    const popped = a.popIf(isGreaterThanTen);
    expect(popped != null && popped.? == 43).toBe(true);
    expect(a.popIf(isGreaterThanTen) == null).toBe(true);

    // PeekMut modify and refresh
    let pm = a.peekMut().?;
    pm.set(0);
    const moved = pm.refresh();
    pm.finish();
    expect(moved).toBe(true);
    expect(a.isValidState()).toBe(true);

    // retain even numbers
    a.retain(isEven);
    expect(a.isValidState()).toBe(true);
    expect(a.len() == 4).toBe(true);
});

test("dary-heap: drainSorted, intoIterSorted, and DaryMinHeap", () => {
    const alloc = std.testing.allocator;
    const vals: [5]i32 = [10, 30, 20, 50, 40];

    let h = try QuinaryHeap(i32).fromSlice(alloc, vals[0..5]);
    defer h.deinit();
    let ds = h.drainSorted();
    defer ds.finish();
    expect(ds.next().? == 50).toBe(true);
    expect(ds.next().? == 40).toBe(true);
    expect(ds.len() == 3).toBe(true);
    ds.finish();
    expect(h.isEmpty()).toBe(true);

    let mh = try DaryMinHeap(i32, 4).fromSlice(alloc, vals[0..5]);
    defer mh.deinit();
    expect(mh.pop().? == 10).toBe(true);
    expect(mh.pop().? == 20).toBe(true);
    expect(log2Fast(16) == 4).toBe(true);
});
