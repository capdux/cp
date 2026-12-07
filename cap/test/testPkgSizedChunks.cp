// cap/test/testPkgSizedChunks.cp — Tests for sized-chunks package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Chunk,
    RingBuffer,
    SparseChunk,
    InlineArray,
    Ordering,
    RangeBounds,
    DEFAULT_CAPACITY,
} from "sized-chunks";

fn cmpI32(a: i32, b: i32): Ordering {
    if (a < b) return Ordering.Less;
    if (a > b) return Ordering.Greater;
    return Ordering.Equal;
}

fn eqI32(a: i32, b: i32): bool {
    return a == b;
}

test("sized-chunks: Chunk push, pop, insert, remove, splitOff, append", () => {
    let chunk = try Chunk<i32>.withCapacity(16);
    expect(chunk.isEmpty()).toBe(true);
    expect(chunk.capacity()).toBe(16);

    try chunk.pushBack(10);
    try chunk.pushBack(20);
    try chunk.pushFront(5);
    expect(chunk.len()).toBe(3);
    expect(try chunk.at(0)).toBe(5);
    expect(try chunk.at(1)).toBe(10);
    expect(try chunk.at(2)).toBe(20);

    try chunk.insertOrdered(15, cmpI32);
    expect(chunk.len()).toBe(4);
    expect(try chunk.at(2)).toBe(15);

    const removed = try chunk.remove(1);
    expect(removed).toBe(10);
    expect(chunk.len()).toBe(3);

    let right = try chunk.splitOff(1);
    expect(chunk.len()).toBe(1);
    expect(right.len()).toBe(2);
    try chunk.append(&right);
    expect(chunk.len()).toBe(3);
    expect(right.isEmpty()).toBe(true);
});

test("sized-chunks: RingBuffer wraparound, slice, rotate, and iterators", () => {
    let rb = try RingBuffer<i32>.withCapacity(8);
    try rb.pushBack(1);
    try rb.pushBack(2);
    try rb.pushBack(3);
    try rb.pushFront(0);
    expect(rb.len()).toBe(4);
    expect(try rb.at(0)).toBe(0);
    expect(try rb.at(3)).toBe(3);

    let sl = try rb.slice(RangeBounds.fromTo(1, 4));
    expect(sl.len()).toBe(3);
    expect(try sl.at(0)).toBe(1);
    expect(try sl.at(2)).toBe(3);

    let sl_mut = try rb.sliceMut(RangeBounds.full());
    try sl_mut.rotateLeft(1);
    expect(try rb.at(0)).toBe(1);
    expect(try rb.at(3)).toBe(0);

    let it = rb.iter();
    const first_ptr = it.next() ?? return error.TestFailed;
    expect(first_ptr.*).toBe(1);
});

test("sized-chunks: SparseChunk insert, get, remove, entries, optionIter", () => {
    let sc = try SparseChunk<i32>.withCapacity(32);
    expect(sc.isEmpty()).toBe(true);
    * = try sc.insert(18, 5);
    * = try sc.insert(5, 23);
    expect(sc.len()).toBe(2);
    expect(sc.firstIndex() ?? 99).toBe(5);
    expect(sc.lastIndex() ?? 99).toBe(18);

    const p5 = sc.get(5) ?? return error.TestFailed;
    expect(p5.*).toBe(23);
    expect(sc.get(6) == null).toBe(true);

    let ents = sc.entries();
    const e1 = ents.next() ?? return error.TestFailed;
    expect(e1.index).toBe(5);
    expect(e1.value.*).toBe(23);

    const popped = sc.pop() ?? return error.TestFailed;
    expect(popped).toBe(23);
    expect(sc.len()).toBe(1);
});

test("sized-chunks: InlineArray push, pop, insert, remove, splitOff", () => {
    let arr = try InlineArray<i32, [64]u8>.new();
    expect(arr.capacity()).toBe(14);
    expect(DEFAULT_CAPACITY).toBe(64);

    try arr.push(1);
    try arr.push(3);
    try arr.insert(1, 2);
    expect(arr.len()).toBe(3);
    expect(try arr.at(1)).toBe(2);

    let tail = try arr.splitOff(1);
    expect(arr.len()).toBe(1);
    expect(tail.len()).toBe(2);
    expect(tail.pop() ?? 0).toBe(3);
});
