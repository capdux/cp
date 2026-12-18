// Tests for type-map (crates.io/type-map@0.5.1)
const std = @import("std");
import { test, expect } from "cap:test";
import { TypeMap, KvPair, concurrent } from "type-map";

struct MyType {
    val: i32,
}

struct MyType2 {
    label: []const u8,

    pub static fn defaultVal() -> MyType2 {
        return MyType2 { label: "" };
    }
}

test("type-map: insert, get, getMut, remove, entry (upstream test_type_map)", () => {
    const alloc = std.testing.allocator;
    let map = TypeMap.new(alloc);
    defer map.deinit();

    expect(map.isEmpty()).toBe(true);

    const prev1 = try map.insert(i32, 5);
    expect(prev1 == null).toBe(true);
    const prev2 = try map.insert(MyType, MyType { val: 10 });
    expect(prev2 == null).toBe(true);

    expect(map.len() == 2).toBe(true);
    expect(map.contains(i32)).toBe(true);
    expect(map.get(i32).?.* == 5).toBe(true);
    expect(map.getMut(i32).?.* == 5).toBe(true);

    const removed = map.remove(i32);
    expect(removed.? == 5).toBe(true);
    expect(map.get(i32) == null).toBe(true);
    expect(map.get(bool) == null).toBe(true);
    expect(map.get(MyType).?.val == 10).toBe(true);

    let entry = map.entry(MyType2);
    let v = try entry.orInsertWith(&MyType2.defaultVal);
    v.label = "Hello";
    expect(std.mem.eql(u8, map.get(MyType2).?.label, "Hello")).toBe(true);

    // Occupied entry insert/remove
    let occ = map.entry(MyType);
    switch (occ) {
        .Occupied => |*o| {
            const old = try o.insert(MyType { val: 42 });
            expect(old.val == 10).toBe(true);
            expect(o.get().val == 42).toBe(true);
            const taken: MyType = o.remove();
            expect(taken.val == 42).toBe(true);
        },
        .Vacant => expect(false).toBe(true),
    }
    expect(map.contains(MyType)).toBe(false);
});

test("type-map: KvPair insert and extract", () => {
    const alloc = std.testing.allocator;
    let map = TypeMap.new(alloc);
    defer map.deinit();

    let pair = try KvPair.new(alloc, u64, 999);
    // Wrong type leaves pair intact
    expect(pair.extract(alloc, i32) == null).toBe(true);

    const old_pair = try map.insertKvPair(pair);
    expect(old_pair == null).toBe(true);
    expect(map.get(u64).?.* == 999).toBe(true);

    let pair2 = try KvPair.new(alloc, u64, 1000);
    let replaced = (try map.insertKvPair(pair2)).?;
    const extracted = replaced.extract(alloc, u64).?;
    expect(extracted == 999).toBe(true);
    expect(map.get(u64).?.* == 1000).toBe(true);
});

test("type-map: concurrent TypeMap", () => {
    const alloc = std.testing.allocator;
    let cmap = concurrent.TypeMap.new(alloc);
    defer cmap.deinit();

    expect((try cmap.insert(i32, 7)) == null).toBe(true);
    expect(cmap.contains(i32)).toBe(true);
    expect(cmap.get(i32).?.* == 7).toBe(true);
    const prev = try cmap.insert(i32, 8);
    expect(prev.? == 7).toBe(true);
    expect(cmap.remove(i32).? == 8).toBe(true);
    expect(cmap.contains(i32)).toBe(false);
});
