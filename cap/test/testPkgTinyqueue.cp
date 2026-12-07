// Tests for tinyqueue (npm/tinyqueue@3.0.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { TinyQueue, defaultCompare } from "tinyqueue";

fn cmpI32(a: i32, b: i32): i32 {
    return defaultCompare(i32, a, b);
}

fn cmpDesc(a: i32, b: i32): i32 {
    return defaultCompare(i32, b, a);
}

test("tinyqueue: push, peek, pop maintain min-heap order", () => {
    const alloc = std.testing.allocator;
    const Q = TinyQueue(i32, cmpI32);
    let q = Q.init();
    defer q.deinit(alloc);

    expect(q.peek() == null).toBe(true);
    expect(q.pop() == null).toBe(true);

    const input: [8]i32 = [5, 1, 9, 3, 7, 2, 8, 4];
    for (i of 0..input.len) {
        try q.push(alloc, input[i]);
    }
    expect(q.length == 8).toBe(true);
    expect(q.peek().? == 1).toBe(true);

    const expected: [8]i32 = [1, 2, 3, 4, 5, 7, 8, 9];
    for (i of 0..expected.len) {
        expect(q.pop().? == expected[i]).toBe(true);
    }
    expect(q.length == 0).toBe(true);
    expect(q.pop() == null).toBe(true);
});

test("tinyqueue: initFromSlice and custom max-heap comparator", () => {
    const alloc = std.testing.allocator;
    const MaxQ = TinyQueue(i32, cmpDesc);
    const seed: [5]i32 = [10, 40, 20, 50, 30];
    let q = try MaxQ.initFromSlice(alloc, &seed);
    defer q.deinit(alloc);

    expect(q.peek().? == 50).toBe(true);
    expect(q.pop().? == 50).toBe(true);
    expect(q.pop().? == 40).toBe(true);
    expect(q.pop().? == 30).toBe(true);
    expect(q.pop().? == 20).toBe(true);
    expect(q.pop().? == 10).toBe(true);
});
