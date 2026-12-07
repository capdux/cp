// Tests for retain-mut (crates.io/retain_mut@0.1.9)
const std = @import("std");
import { test, expect } from "cap:test";
import { BoundedDeque, RingDeque } from "cap:collections";
import {
    retainMutSlice,
    retainMutSliceCtx,
    retainMutList,
    retainMutListCtx,
    retainMutRingDeque,
    retainMutBoundedDeque,
} from "retain-mut";

fn tripleAndKeepEven(x: *i32): bool {
    x.* *= 3;
    return @mod(x.*, 2) == 0;
}

fn keepAll(x: *i32): bool {
    x.* += 1;
    return true;
}

fn keepNone(x: *i32): bool {
    x.* = 0;
    return false;
}

struct ThresholdCtx {
    factor: i32,
    min_val: i32,
}

fn scaleAndFilter(ctx: *ThresholdCtx, x: *i32): bool {
    x.* *= ctx.factor;
    return x.* >= ctx.min_val;
}

test("retain-mut: retainMutSlice basic doc example", () => {
    let arr: [4]i32 = [1, 2, 3, 4];
    const new_len = retainMutSlice(i32, arr[0..], tripleAndKeepEven);
    expect(new_len).toBe(2);
    expect(arr[0]).toBe(6);
    expect(arr[1]).toBe(12);
});

test("retain-mut: retainMutList all kept and none kept", () => {
    const alloc = std.testing.allocator;
    let list: std.ArrayListUnmanaged(i32) = .empty;
    defer list.deinit(alloc);
    const seed: [3]i32 = [10, 20, 30];
    try list.appendSlice(alloc, &seed);

    retainMutList(i32, &list, keepAll);
    expect(list.items.len).toBe(3);
    expect(list.items[0]).toBe(11);
    expect(list.items[2]).toBe(31);

    retainMutList(i32, &list, keepNone);
    expect(list.items.len).toBe(0);
});

test("retain-mut: retainMutListCtx stateful predicate", () => {
    const alloc = std.testing.allocator;
    let list: std.ArrayListUnmanaged(i32) = .empty;
    defer list.deinit(alloc);
    const seed: [5]i32 = [1, 2, 3, 4, 5];
    try list.appendSlice(alloc, &seed);

    let ctx = ThresholdCtx{ factor: 10, min_val: 30 };
    retainMutListCtx(i32, ThresholdCtx, &list, &ctx, scaleAndFilter);
    expect(list.items.len).toBe(3);
    expect(list.items[0]).toBe(30);
    expect(list.items[1]).toBe(40);
    expect(list.items[2]).toBe(50);

    let arr: [3]i32 = [2, 5, 1];
    const n = retainMutSliceCtx(i32, ThresholdCtx, arr[0..], &ctx, scaleAndFilter);
    expect(n).toBe(1);
    expect(arr[0]).toBe(50);
});

test("retain-mut: retainMutRingDeque with wrapped ring buffer", () => {
    const alloc = std.testing.allocator;
    let dq = RingDeque(i32).init(alloc);
    defer dq.deinit();

    // Push & pop to wrap head around
    try dq.pushBack(100);
    try dq.pushBack(200);
    * = dq.popFront();
    * = dq.popFront();
    try dq.pushBack(1);
    try dq.pushBack(2);
    try dq.pushBack(3);
    try dq.pushBack(4);

    retainMutRingDeque(i32, &dq, tripleAndKeepEven);
    expect(dq.len()).toBe(2);
    expect(dq.popFront().?).toBe(6);
    expect(dq.popFront().?).toBe(12);
    expect(dq.isEmpty()).toBe(true);
});

test("retain-mut: retainMutBoundedDeque wrapped", () => {
    let dq = BoundedDeque(i32, 6).init();
    try dq.pushBack(99);
    * = dq.popFront();
    try dq.pushBack(1);
    try dq.pushBack(2);
    try dq.pushBack(3);
    try dq.pushBack(4);

    retainMutBoundedDeque(i32, 6, &dq, tripleAndKeepEven);
    expect(dq.len()).toBe(2);
    expect(dq.popFront().?).toBe(6);
    expect(dq.popFront().?).toBe(12);
});
