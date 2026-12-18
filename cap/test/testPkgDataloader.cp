// Tests for dataloader (npm/dataloader@2.2.3)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    DataLoader,
    DataLoaderError,
    LoadResult,
    Options,
    IntDataLoader,
    StringDataLoader,
    getValidMaxBatchSize,
} from "dataloader";

struct MockDb {
    call_count: usize = 0,
    last_batch_len: usize = 0,
    should_fail: bool = false,
    return_wrong_len: bool = false,
}

fn intBatchLoad(
    alloc: std.mem.Allocator,
    keys: []const i64,
    out: *std.ArrayListUnmanaged(LoadResult(i64)),
    ctx: (*anyopaque)?,
): anyerror!void {
    if (ptr := ctx) {
        let db: *MockDb = unsafe { @ptrCast(@alignCast(ptr)) };
        db.call_count += 1;
        db.last_batch_len = keys.len;
        if (db.should_fail) return error.DbDown;
        if (db.return_wrong_len) {
            try out.append(alloc, .{ .value = 0 });
            return;
        }
    }
    for (k of keys) {
        if (k < 0) {
            try out.append(alloc, .{ .err = "negative key not allowed" });
        } else {
            try out.append(alloc, .{ .value = k * 10 });
        }
    }
}

fn strBatchLoad(
    alloc: std.mem.Allocator,
    keys: []const []const u8,
    out: *std.ArrayListUnmanaged(LoadResult(usize)),
    ctx: (*anyopaque)?,
): anyerror!void {
    if (ptr := ctx) {
        let db: *MockDb = unsafe { @ptrCast(@alignCast(ptr)) };
        db.call_count += 1;
        db.last_batch_len = keys.len;
    }
    for (k of keys) {
        try out.append(alloc, .{ .value = k.len });
    }
}

fn absKey(k: i64): i64 {
    return if (k < 0) -k else k;
}

test("dataloader: basic batching and memoization", () => {
    const alloc = std.testing.allocator;
    let db = MockDb {};
    let loader = try IntDataLoader(i64).init(alloc, &intBatchLoad, &db, Options(i64) {
        name: "users",
    });
    defer loader.deinit();

    expect(std.mem.eql(u8, loader.getName().?, "users")).toBe(true);

    const c1 = try loader.load(1);
    const c2 = try loader.load(2);
    const c3 = try loader.load(1); // cache hit!
    expect(c1.isResolved()).toBe(false);
    expect(loader.pendingBatchCount()).toBe(1);

    loader.dispatch();

    expect(db.call_count).toBe(1);
    expect(db.last_batch_len).toBe(2); // keys 1 and 2 deduplicated
    expect(try c1.unwrap()).toBe(10);
    expect(try c2.unwrap()).toBe(20);
    expect(try c3.unwrap()).toBe(10);
    expect(loader.stats.cache_hits).toBe(1);
    expect(loader.stats.cache_misses).toBe(2);
});

test("dataloader: max_batch_size splits batches and batch=false forces size 1", () => {
    const alloc = std.testing.allocator;
    let db = MockDb {};
    let loader = try IntDataLoader(i64).init(alloc, &intBatchLoad, &db, Options(i64) {
        max_batch_size: 2,
    });
    defer loader.deinit();

    const keys: [5]i64 = [1, 2, 3, 4, 5];
    const cells = try loader.loadMany(&keys);
    defer alloc.free(cells);
    expect(loader.pendingBatchCount()).toBe(3);

    loader.dispatch();
    expect(db.call_count).toBe(3);
    expect(try cells[0].unwrap()).toBe(10);
    expect(try cells[4].unwrap()).toBe(50);

    expect(getValidMaxBatchSize(i64, Options(i64) { batch: false, max_batch_size: 100 }) catch 0).toBe(1);
    expect(getValidMaxBatchSize(i64, Options(i64) { batch: true, max_batch_size: 0 }) == DataLoaderError.InvalidMaxBatchSize).toBe(true);
});

test("dataloader: prime, primeError, clear, clearAll and per-key errors", () => {
    const alloc = std.testing.allocator;
    let db = MockDb {};
    let loader = try IntDataLoader(i64).init(alloc, &intBatchLoad, &db, Options(i64).default());
    defer loader.deinit();

    * = try loader.prime(7, 777);
    * = try loader.prime(7, 999); // ignored, already exists
    * = try loader.primeError(8, "primed failure");

    const c7 = try loader.load(7);
    const c8 = try loader.load(8);
    const cneg = try loader.load(-5);
    loader.dispatch();

    expect(try c7.unwrap()).toBe(777);
    expect(c8.result().isErr()).toBe(true);
    expect(std.mem.eql(u8, c8.errorMessage().?, "primed failure")).toBe(true);
    expect(cneg.result().isErr()).toBe(true);
    expect(db.call_count).toBe(1);
    expect(db.last_batch_len).toBe(1); // only -5 hit backend

    * = loader.clear(7);
    expect(try loader.loadSync(7)).toBe(70);
    * = loader.clearAll();
    expect(loader.cacheSize()).toBe(0);
});

test("dataloader: failed batch evicts keys from cache and custom cache_key_fn", () => {
    const alloc = std.testing.allocator;
    let db = MockDb { should_fail: true };
    let loader = try IntDataLoader(i64).init(alloc, &intBatchLoad, &db, Options(i64) {
        cache_key_fn: &absKey,
    });
    defer loader.deinit();

    const c1 = try loader.load(3);
    loader.dispatch();
    expect(c1.result().isErr()).toBe(true);
    expect(loader.cacheSize()).toBe(0); // evicted on failure

    db.should_fail = false;
    const c2 = try loader.load(3);
    const c3 = try loader.load(-3); // same cache key via absKey
    loader.dispatch();
    expect(try c2.unwrap()).toBe(30);
    expect(try c3.unwrap()).toBe(30);
});

test("dataloader: string keys and wrong batch length failure", () => {
    const alloc = std.testing.allocator;
    let db = MockDb {};
    let sloader = try StringDataLoader(usize).init(alloc, &strBatchLoad, &db, Options([]const u8).default());
    defer sloader.deinit();

    const a = try sloader.load("hello");
    const b = try sloader.load("world!");
    sloader.dispatch();
    expect(try a.unwrap()).toBe(5);
    expect(try b.unwrap()).toBe(6);

    let bad_db = MockDb { return_wrong_len: true };
    let bad_loader = try IntDataLoader(i64).init(alloc, &intBatchLoad, &bad_db, Options(i64).default());
    defer bad_loader.deinit();
    const x = try bad_loader.load(1);
    const y = try bad_loader.load(2);
    bad_loader.dispatch();
    expect(x.result().isErr()).toBe(true);
    expect(y.result().isErr()).toBe(true);
});
