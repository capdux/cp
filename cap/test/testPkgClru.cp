// cap/test/testPkgClru.cp — Tests for clru package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    NonZeroUsize,
    CLruCacheConfig,
    KeyValue,
    PutWeightResult,
    CLruCache,
} from "clru";

fn strLenWeight(_key: *const []const u8, val: *const []const u8): usize {
    return val.*.len;
}

fn putDouble(_key: *const []const u8, mult: i32): i32 {
    return 10 * mult;
}

fn modifyAdd(_key: *const []const u8, val: *i32, delta: i32) {
    val.* += delta;
}

fn tryPutChecked(_key: *const i32, delta: i32): i32! {
    if (delta < 0) {
        return error.InvalidDelta;
    }
    return delta * 2;
}

fn tryModifyChecked(_key: *const i32, val: *i32, delta: i32): !void {
    if (delta < 0) {
        return error.InvalidDelta;
    }
    val.* += delta;
}

fn keepEven(_ctx: u8, _key: *const i32, val: *const i32): bool {
    return @mod(val.*, 2) == 0;
}

test("clru: basic put, get, getMut, peek, pop, eviction", () => {
    const alloc = std.testing.allocator;
    const two = NonZeroUsize.new(2).?;
    let cache = CLruCache<[]const u8, i32>.new(alloc, two);
    defer cache.deinit();

    expect(cache.isEmpty()).toBe(true);
    expect(cache.capacity() == 2).toBe(true);

    expect((try cache.put("apple", 3)) == null).toBe(true);
    expect((try cache.put("banana", 2)) == null).toBe(true);
    expect(cache.isFull()).toBe(true);

    expect(cache.get("apple").?.* == 3).toBe(true);
    expect(cache.get("banana").?.* == 2).toBe(true);
    expect(cache.get("pear") == null).toBe(true);

    // Update existing key returns old value
    expect((try cache.put("banana", 4)).? == 2).toBe(true);
    // Insert new key evicts LRU ("apple")
    expect((try cache.put("pear", 5)) == null).toBe(true);

    expect(cache.get("pear").?.* == 5).toBe(true);
    expect(cache.get("banana").?.* == 4).toBe(true);
    expect(cache.get("apple") == null).toBe(true);
    expect(cache.contains("banana")).toBe(true);
    expect(!cache.contains("apple")).toBe(true);

    // Mutate in place via getMut
    let v = cache.getMut("banana").?;
    v.* = 6;
    expect(cache.peek("banana").?.* == 6).toBe(true);

    // front / back / pop
    expect(std.mem.eql(u8, cache.front().?.key.*, "banana")).toBe(true);
    expect(std.mem.eql(u8, cache.back().?.key.*, "pear")).toBe(true);
    expect(cache.pop("pear").? == 5).toBe(true);
    expect(cache.len() == 1).toBe(true);
});

test("clru: weighted scale and putWithWeight", () => {
    const alloc = std.testing.allocator;
    const cfg = CLruCacheConfig<[]const u8, []const u8>.new(NonZeroUsize.new(6).?)
        .withScale(strLenWeight);
    let cache = try CLruCache<[]const u8, []const u8>.withConfig(alloc, cfg);
    defer cache.deinit();

    const r1 = try cache.putWithWeight("apple", "red");
    expect(r1.isOk() and r1.prev == null).toBe(true);
    expect(cache.len() == 1).toBe(true);
    expect(cache.weight() == 3).toBe(true);

    const r2 = try cache.putWithWeight("apple", "green");
    expect(r2.isOk()).toBe(true);
    expect(std.mem.eql(u8, r2.prev.?, "red")).toBe(true);
    expect(cache.len() == 1).toBe(true);
    expect(cache.weight() == 5).toBe(true);
    expect(cache.isFull()).toBe(true);

    // Weight >= capacity is rejected
    const r3 = try cache.putWithWeight("huge", "123456");
    expect(r3.isRejected()).toBe(true);
});

test("clru: putOrModify, tryPutOrModify, resize, retain, iter, intoIter", () => {
    const alloc = std.testing.allocator;
    let cache = try CLruCache<[]const u8, i32>.withMemory(alloc, NonZeroUsize.new(3).?, 3);
    defer cache.deinit();

    const p1 = try cache.putOrModify(i32, "a", putDouble, modifyAdd, 2);
    expect(p1.* == 20).toBe(true);
    const p2 = try cache.putOrModify(i32, "a", putDouble, modifyAdd, 5);
    expect(p2.* == 25).toBe(true);

    let ic = CLruCache<i32, i32>.new(alloc, NonZeroUsize.new(4).?);
    defer ic.deinit();
    const ok_ptr = try ic.tryPutOrModify(i32, 1, tryPutChecked, tryModifyChecked, 3);
    expect(ok_ptr.* == 6).toBe(true);
    const err_res = ic.tryPutOrModify(i32, 2, tryPutChecked, tryModifyChecked, -1);
    expect(std.meta.isError(err_res)).toBe(true);

    * = try ic.put(2, 7);
    * = try ic.put(3, 8);
    * = try ic.put(4, 9);

    // retain even values
    ic.retain(u8, 0, keepEven);
    expect(ic.len() == 2).toBe(true);
    expect(ic.contains(1)).toBe(true);
    expect(ic.contains(3)).toBe(true);

    // resize down to 1 evicts LRU (key 1)
    try ic.resize(NonZeroUsize.new(1).?);
    expect(ic.len() == 1).toBe(true);
    expect(ic.contains(3)).toBe(true);

    // iter and intoIter
    let it = ic.iter();
    expect(it.len() == 1).toBe(true);
    const first = it.next().?;
    expect(first.key.* == 3 and first.value.* == 8).toBe(true);
    expect(it.next() == null).toBe(true);

    let owned = ic.intoIter();
    defer owned.deinit();
    const kv = owned.next().?;
    expect(kv.key == 3 and kv.value == 8).toBe(true);
    expect(owned.next() == null).toBe(true);
});
