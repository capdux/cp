// Comprehensive tests for packages/rayon-cond (crates.io/rayon-cond@0.4.0)
const std = @import("std");
import {
    CondIterator,
    ExecMode,
    Ordering,
    Either,
    EnumerateItem,
    Pair,
    ParallelConfig,
} from "../../packages/rayon-cond/src/index.cp";

fn expectEqI64(actual: i64, expected: i64): !void {
    if (actual != expected) {
        std.debug.print("FAIL: expected {d}, got {d}\n", .{ expected, actual });
        return error.TestExpectedEqual;
    }
}

fn expectEqUsize(actual: usize, expected: usize): !void {
    if (actual != expected) {
        std.debug.print("FAIL: expected {d}, got {d}\n", .{ expected, actual });
        return error.TestExpectedEqual;
    }
}

fn doubleI64(x: i64): i64 { return x * 2; }
fn isEvenPtr(x: *const i64): bool { return @mod(x.*, 2) == 0; }
fn isEvenVal(x: i64): bool { return @mod(x, 2) == 0; }
fn isPositiveVal(x: i64): bool { return x > 0; }
fn zeroId(): i64 { return 0; }
fn addI64(a: i64, b: i64): i64 { return a + b; }
fn addOneMut(x: *i64) { x.* += 1; }
fn filterEvenHalf(x: i64): i64? {
    if (@mod(x, 2) == 0) return @divTrunc(x, 2);
    return null;
}
fn negKey(x: *const i64): i64 { return -x.*; }
fn splitParity(x: i64): Either(i64, i64) {
    const E = Either(i64, i64);
    if (@mod(x, 2) == 0) return E{ .left = x };
    return E{ .right = x };
}
fn expandPair(alloc: std.mem.Allocator, x: i64): anyerror![]i64 {
    let out = try alloc.alloc(i64, 2);
    out[0] = x;
    out[1] = x * 10;
    return out;
}

let g_atomic_sum: std.atomic.Value(i64) = std.atomic.Value(i64).init(0);
fn accumAtomic(x: i64) {
    * = g_atomic_sum.fetchAdd(x, .monotonic);
}

fn testSerialAndParallelCore(alloc: std.mem.Allocator, parallel: bool): !void {
    const I64Iter = CondIterator(i64);
    const data: [6]i64 = [1, 2, 3, 4, 5, 6];

    let it = try I64Iter.new(alloc, &data, parallel);
    defer it.deinit();

    if (it.isParallel() != parallel) return error.TestUnexpectedResult;
    if (it.isSerial() == parallel) return error.TestUnexpectedResult;
    try expectEqUsize(it.len(), 6);
    try expectEqUsize(it.count(), 6);
    try expectEqI64(it.sum(), 21);
    try expectEqI64(it.product(), 720);
    try expectEqI64(it.min().?, 1);
    try expectEqI64(it.max().?, 6);
    try expectEqI64(it.minByKey(i64, negKey).?, 6);
    try expectEqI64(it.maxByKey(i64, negKey).?, 1);
    try expectEqI64(it.reduce(zeroId, addI64), 21);
    try expectEqI64(it.reduceWith(addI64).?, 21);
    try expectEqI64(it.fold(i64, zeroId, addI64), 21);
    try expectEqI64(it.foldWith(i64, 100, addI64), 121);

    let mapped = try it.map(i64, doubleI64);
    defer mapped.deinit();
    try expectEqI64(mapped.sum(), 42);

    let updated = try it.update(addOneMut);
    defer updated.deinit();
    try expectEqI64(updated.sum(), 27);

    let evens = try it.filter(isEvenPtr);
    defer evens.deinit();
    try expectEqUsize(evens.len(), 3);
    try expectEqI64(evens.sum(), 12);

    let fm = try it.filterMap(i64, filterEvenHalf);
    defer fm.deinit();
    try expectEqUsize(fm.len(), 3);
    try expectEqI64(fm.sum(), 6);

    let flat = try it.flatMap(i64, expandPair);
    defer flat.deinit();
    try expectEqUsize(flat.len(), 12);
    try expectEqI64(flat.sum(), 231);

    try expectEqI64(it.findFirst(isEvenPtr).?, 2);
    try expectEqI64(it.findLast(isEvenPtr).?, 6);
    if (!it.any(isEvenVal)) return error.TestUnexpectedResult;
    if (!it.all(isPositiveVal)) return error.TestUnexpectedResult;
    try expectEqUsize(it.positionFirst(isEvenVal).?, 1);
    try expectEqUsize(it.positionLast(isEvenVal).?, 5);

    let pos = try it.positions(isEvenVal);
    defer pos.deinit();
    try expectEqUsize(pos.len(), 3);
}

fn testIndexedCombinatorsAndLargeParallel(alloc: std.mem.Allocator): !void {
    const I64Iter = CondIterator(i64);
    const a: [4]i64 = [1, 2, 3, 4];
    const b: [4]i64 = [10, 20, 30, 40];

    let it = try I64Iter.fromSerial(alloc, &a);
    defer it.deinit();

    let chained = try it.chain(&b);
    defer chained.deinit();
    try expectEqUsize(chained.len(), 8);
    try expectEqI64(chained.sum(), 110);

    let zipped = try it.zipEq(i64, &b);
    defer zipped.deinit();
    try expectEqUsize(zipped.len(), 4);
    try expectEqI64(zipped.asSlice()[2].first, 3);
    try expectEqI64(zipped.asSlice()[2].second, 30);

    let inter = try it.intersperse(0);
    defer inter.deinit();
    try expectEqUsize(inter.len(), 7);
    try expectEqI64(inter.asSlice()[1], 0);

    let rev_it = try it.rev();
    defer rev_it.deinit();
    try expectEqI64(rev_it.asSlice()[0], 4);
    try expectEqI64(rev_it.asSlice()[3], 1);

    let stepped = try chained.stepBy(2);
    defer stepped.deinit();
    try expectEqUsize(stepped.len(), 4);

    let part = try it.partition(isEvenPtr);
    defer alloc.free(part.first);
    defer alloc.free(part.second);
    try expectEqUsize(part.first.len, 2);
    try expectEqUsize(part.second.len, 2);

    let pmap = try it.partitionMap(i64, i64, splitParity);
    defer alloc.free(pmap.first);
    defer alloc.free(pmap.second);
    try expectEqUsize(pmap.first.len, 2);
    try expectEqUsize(pmap.second.len, 2);

    if (!it.eq(&a)) return error.TestUnexpectedResult;
    if (!it.lt(&b)) return error.TestUnexpectedResult;
    if (it.cmp(&b) != Ordering.Less) return error.TestUnexpectedResult;

    // Large parallel dispatch across multiple threads (>= 64 items)
    let big = try alloc.alloc(i64, 512);
    defer alloc.free(big);
    let idx: usize = 0;
    while (idx < 512) {
        big[idx] = i64(idx + 1);
        idx += 1;
    }
    let par_it = try I64Iter.fromParallel(alloc, big);
    defer par_it.deinit();
    const expected_sum: i64 = 512 * 513 / 2;
    try expectEqI64(par_it.reduce(zeroId, addI64), expected_sum);

    g_atomic_sum.store(0, .monotonic);
    par_it.forEach(accumAtomic);
    try expectEqI64(g_atomic_sum.load(.monotonic), expected_sum);

    let par_mapped = try par_it.map(i64, doubleI64);
    defer par_mapped.deinit();
    try expectEqI64(par_mapped.reduce(zeroId, addI64), expected_sum * 2);
}

fn main(): !void {
    const alloc = std.heap.page_allocator;
    try testSerialAndParallelCore(alloc, false);
    try testSerialAndParallelCore(alloc, true);
    try testIndexedCombinatorsAndLargeParallel(alloc);
    std.debug.print("testPkgRayonCond: ALL TESTS PASSED\n", .{});
}
