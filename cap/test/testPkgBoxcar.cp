// Tests for boxcar (crates.io/boxcar@0.2.14)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Vec,
    Buckets,
    Index,
    Location,
    IntoIter,
    SKIP,
    bucketLen,
    binarySearch,
    fold,
} from "boxcar";

fn makeIndexedValue(_: u8, idx: usize) -> usize {
    return idx * 10 + 7;
}

fn sumFold(acc: usize, _: usize, val: *const usize) -> usize {
    return acc + val.*;
}

fn cmpUsize(a: usize, b: usize) -> std.math.Order {
    return std.math.order(a, b);
}

fn isEven(_: u8, val: *const usize) -> bool {
    return (val.* % 2) == 0;
}

test("boxcar: bucket geometry, Location, and Buckets low-level API", () => {
    const alloc = std.testing.allocator;

    // Bucket lengths: 32, 64, 128, 256...
    expect(bucketLen(0)).toBe(32);
    expect(bucketLen(1)).toBe(64);
    expect(bucketLen(2)).toBe(128);

    const loc0 = Location(8).of(0).?;
    expect(loc0.bucket.raw()).toBe(0);
    expect(loc0.entry).toBe(0);
    expect(loc0.toIndex()).toBe(0);

    const loc31 = Location(8).of(31).?;
    expect(loc31.bucket.raw()).toBe(0);
    expect(loc31.entry).toBe(31);

    const loc32 = Location(8).of(32).?;
    expect(loc32.bucket.raw()).toBe(1);
    expect(loc32.entry).toBe(0);
    expect(loc32.toIndex()).toBe(32);

    let buckets = Buckets(u32, 5).init(alloc);
    defer buckets.deinit();

    const idx20 = Index(5).new(20).?;
    expect(buckets.get(idx20) == null).toBe(true);
    let slot = try buckets.getOrAlloc(idx20);
    expect(slot.* == 0).toBe(true);
    slot.* = 999;
    expect(buckets.get(idx20).?.* == 999).toBe(true);
    expect(buckets.allocatedBuckets()).toBe(1);
    expect(buckets.allocatedCapacity()).toBe(32);
});

test("boxcar: Vec push, get, pointer stability across buckets, iter, revIter, clone", () => {
    const alloc = std.testing.allocator;

    let v = Vec(usize).new(alloc);
    defer v.deinit();

    expect(v.isEmpty()).toBe(true);
    expect(v.count()).toBe(0);

    // Push first element and keep its pointer across 500+ pushes (multiple buckets!)
    const i0 = try v.push(100);
    expect(i0).toBe(0);
    const p0 = v.get(0).?;

    for (k of 1..500) {
        const ku: usize = @intCast(k);
        const idx = try v.push(ku * 2);
        expect(idx).toBe(ku);
    }

    // Pointer stability guarantee: p0 is still valid and unchanged!
    expect(p0.*).toBe(100);
    expect(v.count()).toBe(500);
    expect(v.get(499).?.*).toBe(998);
    expect(v.get(500) == null).toBe(true);

    // Mutable access
    let pm = v.getMut(0).?;
    pm.* = 0;
    expect(v.at(0)).toBe(0);

    // Forward iteration
    let seen: usize = 0;
    let it = v.iter();
    while (item := it.next()) {
        expect(item.index).toBe(seen);
        expect(item.value.*).toBe(seen * 2);
        seen += 1;
    }
    expect(seen).toBe(500);

    // Reverse iteration
    let rit = v.revIter();
    const last_item = rit.next().?;
    expect(last_item.index).toBe(499);
    expect(last_item.value.*).toBe(998);

    // Search, stats, fold, binarySearch
    expect(v.containsValue(246)).toBe(true);
    expect(v.position(246).?).toBe(123);
    expect(binarySearch(usize, &v.raw, 246, cmpUsize).?).toBe(123);
    expect(v.all(@as(u8, 0), isEven)).toBe(true);
    const st = v.stats();
    expect(st.active_count).toBe(500);
    expect(st.allocated_buckets >= 4).toBe(true);

    // Clone & IntoIter
    let cloned = try v.clone(alloc);
    expect(cloned.count()).toBe(500);
    let into = try IntoIter(usize).fromVec(alloc, &cloned);
    defer into.deinit();
    expect(into.remaining()).toBe(500);
    expect(into.next().?).toBe(0);
    expect(into.next().?).toBe(2);
});

test("boxcar: pushWith, withCapacity, clear, and concurrent multi-thread push", () => {
    const alloc = std.testing.allocator;

    let v = try Vec(usize).with_capacity(alloc, 100);
    defer v.deinit();
    expect(v.capacity() >= 100).toBe(true);

    for (k of 0..10) {
        * = k;
        * = try v.pushWith(@as(u8, 0), makeIndexedValue);
    }
    expect(v.count()).toBe(10);
    expect(v.at(0)).toBe(7);
    expect(v.at(9)).toBe(97);

    const total = fold(usize, usize, &v.raw, 0, sumFold);
    expect(total).toBe(520);

    v.clear();
    expect(v.isEmpty()).toBe(true);
    expect(try v.push(42)).toBe(0);
    expect(v.at(0)).toBe(42);

    // Concurrent multi-threaded push test (4 threads x 100 items = 400 items)
    let shared = Vec(usize).new(alloc);
    defer shared.deinit();

    const Worker = struct {
        static fn run(vec: *Vec(usize), base: usize) {
            for (j of 0..100) {
                * = vec.push(base + @as(usize, @intCast(j))) catch unreachable;
            }
        }
    };

    let threads: [4]std.Thread = undefined;
    for (t of 0..4) {
        threads[t] = try std.Thread.spawn(.{}, Worker.run, .{ &shared, @as(usize, @intCast(t)) * 1000 });
    }
    for (t of 0..4) {
        threads[t].join();
    }

    expect(shared.count()).toBe(400);
    let count_seen: usize = 0;
    let vit = shared.values();
    while (_ := vit.next()) {
        count_seen += 1;
    }
    expect(count_seen).toBe(400);
});
