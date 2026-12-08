import {
    CacheableError,
    HashAlgorithm,
    PerStoreTtl,
    shorthandToMilliseconds,
    shorthandToTime,
    getCascadingTtl,
    capTtl,
    calculateTtlFromExpiration,
    hash,
    CacheableMemory,
    MemoryStoreOptions,
    CacheableOptions,
    Cacheable,
} from "../../packages/cacheable/src/index.cp";
const std = @import("std");

let g_loader_calls: u32 = 0;
let g_hits: u32 = 0;
let g_misses: u32 = 0;

fn sampleLoader(key: []const u8): []const u8 {
    g_loader_calls += 1;
    * = key;
    return "computed-value";
}

fn onHit(_: []const u8, _: []const u8) { g_hits += 1; }
fn onMiss(_: []const u8) { g_misses += 1; }

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Shorthand TTL, cascading TTL, capTtl, and hashing
    try std.testing.expectEqual(@as(u64, 5000), try shorthandToMilliseconds("5s"));
    try std.testing.expectEqual(@as(u64, 3600000), try shorthandToMilliseconds("1h"));
    try std.testing.expectEqual(@as(i64, 15000), try shorthandToTime("5s", 10000));
    try std.testing.expectError(CacheableError.InvalidTtl, shorthandToMilliseconds("bad"));

    try std.testing.expectEqual(@as(u64, 300), getCascadingTtl(1000, 500, 300).?);
    try std.testing.expectEqual(@as(u64, 500), getCascadingTtl(1000, 500, null).?);
    try std.testing.expectEqual(@as(u64, 400), capTtl(1000, 400).?);
    try std.testing.expectEqual(@as(u64, 2500), calculateTtlFromExpiration(5000, 12500, 10000).?);

    const h256 = try hash(alloc, "hello", HashAlgorithm.SHA256);
    defer alloc.free(h256);
    try std.testing.expectEqualStrings("2cf24dba5fb0a30e26e83b2ac5b9e29e1b161e5c1fa7425e73043362938b9824", h256);

    const hdjb = try hash(alloc, "cacheable", HashAlgorithm.DJB2);
    defer alloc.free(hdjb);
    try std.testing.expectEqual(@as(usize, 8), hdjb.len);

    // 2. CacheableMemory LRU eviction & TTL expiry
    let mem = CacheableMemory.init(alloc, MemoryStoreOptions{ .lru_size = 2, .namespace = "app" });
    defer mem.deinit();
    try mem.set("a", "1", 5000, 1000);
    try mem.set("b", "2", 5000, 1000);
    try std.testing.expectEqualStrings("1", mem.get("a", 1100).?);
    try mem.set("c", "3", 5000, 1200);
    try std.testing.expect(mem.get("b", 1300) == null);
    try std.testing.expectEqualStrings("1", mem.get("a", 1300).?);
    try std.testing.expectEqualStrings("3", mem.get("c", 1300).?);
    try std.testing.expect(mem.get("a", 6500) == null);

    // 3. Two-tier Cacheable (primary + secondary backfill, stats, tags, sync, getOrSet, take)
    let cache = Cacheable.init(alloc, CacheableOptions{
        .ttl = 10000,
        .max_ttl = 8000,
        .stats = true,
        .tags = true,
        .enable_sync = true,
        .cache_id = "node-1",
        .has_secondary = true,
        .on_hit = onHit,
        .on_miss = onMiss,
    });
    defer cache.deinit();

    const user_tags: [2][]const u8 = ["users", "tier1"];
    try cache.set("u:1", "Alice", 5000, null, &user_tags, 1000);
    try std.testing.expectEqualStrings("Alice", cache.get("u:1", 1100).?);
    try std.testing.expectEqual(@as(u64, 1), cache.stats.hits);
    try std.testing.expectEqual(@as(u32, 1), g_hits);

    // Evict from primary only -> secondary hit backfills primary!
    * = cache.primary.delete("u:1");
    try std.testing.expect(!cache.primary.has("u:1", 1200));
    try std.testing.expectEqualStrings("Alice", cache.get("u:1", 1200).?);
    try std.testing.expect(cache.primary.has("u:1", 1200));

    // Tag invalidation deletes from both tiers
    const removed_n = try cache.deleteByTag("users");
    try std.testing.expectEqual(@as(usize, 1), removed_n);
    try std.testing.expect(!cache.has("u:1", 1300));

    // getOrSet caches loader result
    const v1 = try cache.getOrSet("computed:k", sampleLoader, 3000, 2000);
    const v2 = try cache.getOrSet("computed:k", sampleLoader, 3000, 2100);
    try std.testing.expectEqualStrings("computed-value", v1);
    try std.testing.expectEqualStrings("computed-value", v2);
    try std.testing.expectEqual(@as(u32, 1), g_loader_calls);

    // take retrieves and removes
    const taken = cache.take(alloc, "computed:k", 2200).?;
    defer alloc.free(taken);
    try std.testing.expectEqualStrings("computed-value", taken);
    try std.testing.expect(!cache.has("computed:k", 2300));

    // PerStoreTtl respected
    const empty_tags: [0][]const u8 = [];
    try cache.set("ps:1", "val", null, PerStoreTtl{ .primary = 1000, .secondary = 5000 }, &empty_tags, 3000);
    try std.testing.expect(!cache.primary.has("ps:1", 4500));
    try std.testing.expect(cache.has("ps:1", 4500));
}
