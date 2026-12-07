// Tests for uluru (crates.io/uluru@3.1.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { LRUCache } from "uluru";

struct Item {
    id: u32,
    name: []const u8,
}

fn matchId(target: u32, item: *const Item): bool {
    return item.id == target;
}

fn extractName(target: u32, item: *Item): ([]const u8)? {
    if (item.id == target) {
        return item.name;
    }
    return null;
}

test("uluru: insert, eviction, find, and recency order", () => {
    let cache = LRUCache(Item, 3).init();
    expect(cache.isEmpty()).toBe(true);
    expect(cache.len()).toBe(0);
    expect(cache.capacity()).toBe(3);

    expect(cache.insert(Item { id: 1, name: "Mercury" }) == null).toBe(true);
    expect(cache.insert(Item { id: 2, name: "Venus" }) == null).toBe(true);
    expect(cache.insert(Item { id: 3, name: "Earth" }) == null).toBe(true);
    expect(cache.isFull()).toBe(true);
    expect(cache.len()).toBe(3);

    // Order is now MRU->LRU: 3, 2, 1
    expect(cache.front().?.id).toBe(3);
    expect(cache.back().?.id).toBe(1);

    // Find 1 -> touches 1, order becomes 1, 3, 2
    const hit = cache.find(@as(u32, 1), matchId);
    expect(hit != null).toBe(true);
    expect(std.mem.eql(u8, hit.?.name, "Mercury")).toBe(true);
    expect(cache.front().?.id).toBe(1);

    // Insert 4 -> evicts LRU (2)
    const evicted = cache.insert(Item { id: 4, name: "Mars" });
    expect(evicted != null).toBe(true);
    expect(evicted.?.id).toBe(2);

    // 2 should no longer be present
    expect(cache.find(@as(u32, 2), matchId) == null).toBe(true);

    // Order should be 4, 1, 3
    let it = cache.iter();
    expect(it.next().?.id).toBe(4);
    expect(it.next().?.id).toBe(1);
    expect(it.next().?.id).toBe(3);
    expect(it.next() == null).toBe(true);
});

test("uluru: lookup, touch, get, remove, and clear", () => {
    let cache = LRUCache(Item, 4).new();
    * = cache.insert(Item { id: 10, name: "Alpha" });
    * = cache.insert(Item { id: 20, name: "Beta" });
    * = cache.insert(Item { id: 30, name: "Gamma" });

    const name = cache.lookup([]const u8, @as(u32, 10), extractName);
    expect(name != null).toBe(true);
    expect(std.mem.eql(u8, name.?, "Alpha")).toBe(true);
    expect(cache.get(0).?.id).toBe(10);
    expect(cache.get(1).?.id).toBe(30);
    expect(cache.get(2).?.id).toBe(20);
    expect(cache.get(3) == null).toBe(true);

    expect(cache.touch(@as(u32, 20), matchId)).toBe(true);
    expect(cache.touch(@as(u32, 99), matchId)).toBe(false);
    expect(cache.front().?.id).toBe(20);

    const removed = cache.remove(@as(u32, 10), matchId);
    expect(removed != null).toBe(true);
    expect(removed.?.id).toBe(10);
    expect(cache.len()).toBe(2);

    // Remaining order: 20, 30
    expect(cache.get(0).?.id).toBe(20);
    expect(cache.get(1).?.id).toBe(30);

    cache.clear();
    expect(cache.isEmpty()).toBe(true);
    expect(cache.front() == null).toBe(true);
});
