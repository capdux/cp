// Tests for map-cache (npm/map-cache@0.2.2)
const std = @import("std");
import { test, expect } from "cap:test";
import { MapCache, StringMapCache } from "map-cache";

test("map-cache: set, get, has, del, chaining, and __proto__ guard", () => {
    const alloc = std.testing.allocator;

    let cache = StringMapCache.init(alloc);
    defer cache.deinit();

    expect(cache.has("foo")).toBe(false);
    expect(cache.get("foo") == null).toBe(true);

    let c2 = try cache.set("foo", "bar");
    * = try c2.set("baz", "qux");

    expect(cache.has("foo")).toBe(true);
    expect(std.mem.eql(u8, cache.get("foo").?, "bar")).toBe(true);
    expect(std.mem.eql(u8, cache.get("baz").?, "qux")).toBe(true);
    expect(cache.count()).toBe(2);

    // Overwrite existing key without leaking memory
    * = try cache.set("foo", "updated");
    expect(std.mem.eql(u8, cache.get("foo").?, "updated")).toBe(true);
    expect(cache.count()).toBe(2);

    // Prototype-pollution guard
    * = try cache.set("__proto__", "evil");
    expect(cache.has("__proto__")).toBe(false);
    expect(cache.get("__proto__") == null).toBe(true);
    expect(cache.del("__proto__")).toBe(false);

    // Delete existing and missing keys
    expect(cache.del("foo")).toBe(true);
    expect(cache.has("foo")).toBe(false);
    expect(cache.del("foo")).toBe(false);
    expect(cache.count()).toBe(1);

    cache.clear();
    expect(cache.count()).toBe(0);

    // Generic integer value cache
    let int_cache = MapCache(i64).init(alloc);
    defer int_cache.deinit();
    * = try int_cache.set("answer", 42);
    expect(int_cache.get("answer").?).toBe(42);
});
