// cap/test/testPkgCraneliftBforest.cp — Comprehensive tests for cranelift-bforest package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    DefaultComparator,
    Bound,
    MapForest,
    Map,
    SetForest,
    Set,
} from "cranelift-bforest";

fn keepEvenMap(k: u32, v: *i64): bool {
    v.* += 1;
    return (k % 2) == 0;
}

fn keepEvenSet(k: u32): bool {
    return (k % 2) == 0;
}

test("cranelift-bforest: Map insert, get, getOrLess, split, remove, and iter", () => {
    const alloc = std.heap.page_allocator;
    const Comp = DefaultComparator(u32);
    const comp = Comp.new();

    let forest = MapForest(u32, i64).init(alloc);
    defer forest.deinit();

    let m = Map(u32, i64).new();
    expect(m.isEmpty()).toBe(true);

    // Insert 40 keys to exercise leaf splits and inner-node splits.
    let i: u32 = 0;
    while (i < 40) {
        const k = (i * 7) % 40;
        const prev = m.insert(Comp, k, @as(i64, @intCast(k * 10)), &forest, &comp) catch unreachable;
        expect(prev == null).toBe(true);
        i += 1;
    }
    expect(!m.isEmpty()).toBe(true);
    expect(m.get(Comp, 15, &forest, &comp).? == 150).toBe(true);
    expect(m.get(Comp, 99, &forest, &comp) == null).toBe(true);

    // Replace existing key.
    const old_15 = m.insert(Comp, 15, 999, &forest, &comp) catch unreachable;
    expect(old_15.? == 150).toBe(true);
    expect(m.get(Comp, 15, &forest, &comp).? == 999).toBe(true);

    // Forward iteration must be strictly sorted.
    let it = m.iter(&forest);
    let count: u32 = 0;
    while (entry := it.next()) {
        expect(entry.key == count).toBe(true);
        count += 1;
    }
    expect(count == 40).toBe(true);

    // Remove half the keys to exercise leaf rebalancing and merging.
    let r: u32 = 0;
    while (r < 20) {
        const removed = m.remove(Comp, r * 2 + 1, &forest, &comp);
        expect(removed != null).toBe(true);
        r += 1;
    }
    expect(m.get(Comp, 1, &forest, &comp) == null).toBe(true);
    expect(m.getOrLess(Comp, 5, &forest, &comp).?.key == 4).toBe(true);

    // Range iteration (forward and backward).
    let rng = m.range(Comp, Bound(u32).included(6), Bound(u32).excluded(14), &forest, &comp);
    expect(rng.next().?.key == 6).toBe(true);
    expect(rng.nextBack().?.key == 12).toBe(true);
    expect(rng.next().?.key == 8).toBe(true);
    expect(rng.nextBack().?.key == 10).toBe(true);
    expect(rng.next() == null).toBe(true);

    m.retain(&forest, keepEvenMap);
    expect(m.get(Comp, 6, &forest, &comp).? == 61).toBe(true);

    m.clear(&forest);
    expect(m.isEmpty()).toBe(true);
});

test("cranelift-bforest: Set insert, contains, cursor, retain, and remove", () => {
    const alloc = std.heap.page_allocator;
    const Comp = DefaultComparator(u32);
    const comp = Comp.new();

    let forest = SetForest(u32).init(alloc);
    defer forest.deinit();

    let s = Set(u32).new();
    expect(s.isEmpty()).toBe(true);

    let i: u32 = 0;
    while (i < 50) {
        const added = s.insert(Comp, i, &forest, &comp) catch unreachable;
        expect(added).toBe(true);
        i += 1;
    }
    const dup = s.insert(Comp, 10, &forest, &comp) catch unreachable;
    expect(!dup).toBe(true);
    expect(s.contains(Comp, 25, &forest, &comp)).toBe(true);
    expect(!s.contains(Comp, 100, &forest, &comp)).toBe(true);

    // Cursor navigation.
    let cur = s.cursor(Comp, &forest, &comp);
    expect(cur.gotoFirst().? == 0).toBe(true);
    expect(cur.next().? == 1).toBe(true);
    expect(cur.goto(20)).toBe(true);
    expect(cur.prev().? == 19).toBe(true);
    expect(cur.remove().? == 19).toBe(true);
    expect(!s.contains(Comp, 19, &forest, &comp)).toBe(true);

    s.retain(&forest, keepEvenSet);
    expect(s.contains(Comp, 20, &forest, &comp)).toBe(true);
    expect(!s.contains(Comp, 21, &forest, &comp)).toBe(true);

    let sit = s.iter(&forest);
    let expected: u32 = 0;
    while (k := sit.next()) {
        expect(k == expected).toBe(true);
        expected += 2;
    }
    expect(expected == 50).toBe(true);

    s.clear(&forest);
    expect(s.isEmpty()).toBe(true);
});
