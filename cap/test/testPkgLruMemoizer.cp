// cap/test/testPkgLruMemoizer.cp — Tests for lru-memoizer package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    MemoizerEvent,
    MemoizerOptions,
    syncMemoizer,
    asyncMemoizer,
    deepFreeze,
} from "lru-memoizer";

let g_sync_loads: usize = 0;
let g_hit_count: usize = 0;
let g_miss_count: usize = 0;
let g_queue_count: usize = 0;
let g_loaded_count: usize = 0;
let g_cb_calls: usize = 0;
let g_cb_err_calls: usize = 0;

fn sampleSyncLoad(arg: []const u8, buf: []u8): []const u8 {
    g_sync_loads += 1;
    const prefix = "val:";
    std.mem.copyForwards(u8, buf[0..prefix.len], prefix);
    std.mem.copyForwards(u8, buf[prefix.len .. prefix.len + arg.len], arg);
    return buf[0 .. prefix.len + arg.len];
}

fn sampleBypass(arg: []const u8): bool {
    return std.mem.eql(u8, arg, "skip");
}

fn sampleItemTtl(arg: []const u8, _: []const u8): u64 {
    return if (std.mem.eql(u8, arg, "short")) 100 else 1000;
}

fn onEvent(ev: MemoizerEvent, _: []const u8, _: u64) {
    if (ev == .hit) g_hit_count += 1;
    if (ev == .miss) g_miss_count += 1;
    if (ev == .queue) g_queue_count += 1;
    if (ev == .loaded) g_loaded_count += 1;
}

fn sampleAsyncCb(err: bool, _: []const u8) {
    g_cb_calls += 1;
    if (err) g_cb_err_calls += 1;
}

fn sampleAsyncLoad(arg: []const u8, buf: []u8): ([]const u8)? {
    if (std.mem.eql(u8, arg, "fail")) return null;
    return sampleSyncLoad(arg, buf);
}

test("lru-memoizer: syncMemoizer hit/miss, bypass, itemTTL, del, reset, keys", () => {
    const alloc = std.testing.allocator;
    g_sync_loads = 0;
    g_hit_count = 0;
    g_miss_count = 0;

    let m = syncMemoizer(alloc, sampleSyncLoad, MemoizerOptions {
        max: 16,
        clone: true,
        freeze: true,
        bypass: sampleBypass,
        item_ttl: sampleItemTtl,
    });
    defer m.deinit();
    try m.on(.hit, onEvent);
    try m.on(.miss, onEvent);

    let buf: [64]u8 = undefined;
    const r1 = try m.call("short", 10, &buf);
    expect(std.mem.eql(u8, r1, "val:short")).toBe(true);
    expect(g_sync_loads).toBe(1);
    expect(g_miss_count).toBe(1);

    // Hit before TTL expires
    const r2 = try m.call("short", 50, &buf);
    expect(std.mem.eql(u8, r2, "val:short")).toBe(true);
    expect(g_sync_loads).toBe(1);
    expect(g_hit_count).toBe(1);

    // Expired after itemTTL=100 (10 + 100 = 110)
    * = try m.call("short", 120, &buf);
    expect(g_sync_loads).toBe(2);

    // Bypass always misses
    * = try m.call("skip", 120, &buf);
    * = try m.call("skip", 120, &buf);
    expect(g_sync_loads).toBe(4);

    const ks = try m.keys(120);
    defer alloc.free(ks);
    expect(ks.len).toBe(1);

    m.del("short");
    const ks2 = try m.keys(120);
    defer alloc.free(ks2);
    expect(ks2.len).toBe(0);

    m.reset();
    expect(std.mem.eql(u8, deepFreeze("ok"), "ok")).toBe(true);
});

test("lru-memoizer: asyncMemoizer coalescing queue, queueTTL, error non-caching", () => {
    const alloc = std.testing.allocator;
    g_hit_count = 0;
    g_miss_count = 0;
    g_queue_count = 0;
    g_loaded_count = 0;
    g_cb_calls = 0;
    g_cb_err_calls = 0;

    let am = asyncMemoizer(alloc, sampleAsyncLoad, MemoizerOptions {
        max: 16,
        queue_ttl_ns: 500,
    });
    defer am.deinit();
    try am.on(.hit, onEvent);
    try am.on(.miss, onEvent);
    try am.on(.queue, onEvent);
    try am.on(.loaded, onEvent);

    // First request initiates load; second coalesces into queue
    expect(try am.beginOrQueue("user1", 100, sampleAsyncCb)).toBe(true);
    expect(try am.beginOrQueue("user1", 200, sampleAsyncCb)).toBe(false);
    expect(g_miss_count).toBe(1);
    expect(g_queue_count).toBe(1);

    // Resolve fans out to both queued callbacks
    am.completeLoad("user1", "alice", 250);
    expect(g_loaded_count).toBe(1);
    expect(g_cb_calls).toBe(2);

    // Subsequent call hits cache
    expect(try am.beginOrQueue("user1", 300, sampleAsyncCb)).toBe(false);
    expect(g_hit_count).toBe(1);
    expect(g_cb_calls).toBe(3);

    // Errors are not cached
    try am.call("fail", 400, sampleAsyncCb);
    expect(g_cb_err_calls).toBe(1);
    try am.call("fail", 410, sampleAsyncCb);
    expect(g_cb_err_calls).toBe(2);
});
