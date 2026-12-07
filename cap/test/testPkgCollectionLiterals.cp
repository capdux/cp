import {
    Entry,
    entry,
    hashMap,
    stringHashMap,
    hashSet,
    stringHashSet,
    orderedMap,
    orderedSet,
    arrayList,
} from "../../packages/collection-literals/src/index.cp";
const std = @import("std");

fn main(): !void {
    const alloc = std.heap.page_allocator;

    const e0 = entry(u8, u8, 0, '0');
    try std.testing.expectEqual(@as(u8, 0), e0.key);
    try std.testing.expectEqual(@as(u8, '0'), e0.value);

    const E1 = Entry(u8, u8);
    const pairs: [3]E1 = [
        E1{ key: 0, value: '0' },
        E1{ key: 1, value: '1' },
        E1{ key: 2, value: '2' },
    ];

    let hm = try hashMap(u8, u8, alloc, &pairs);
    defer hm.deinit();
    try std.testing.expectEqual(@as(usize, 3), hm.count());
    try std.testing.expectEqual(@as(u8, '1'), hm.get(1).?);

    const E2 = Entry([]const u8, i32);
    const spairs: [2]E2 = [
        E2{ key: "alpha", value: 10 },
        E2{ key: "beta", value: 20 },
    ];

    let shm = try stringHashMap(i32, alloc, &spairs);
    defer shm.deinit();
    try std.testing.expectEqual(@as(i32, 20), shm.get("beta").?);

    const nums: [3]i32 = [88, 99, 88];
    let hs = try hashSet(i32, alloc, &nums);
    defer hs.deinit();
    try std.testing.expectEqual(@as(usize, 2), hs.count());
    try std.testing.expect(hs.contains(99));

    const words: [2][]const u8 = ["Hi", "Hoi"];
    let shs = try stringHashSet(alloc, &words);
    defer shs.deinit();
    try std.testing.expect(shs.contains("Hi"));
    try std.testing.expect(shs.contains("Hoi"));

    let om = try orderedMap(u8, u8, alloc, &pairs);
    defer om.deinit(alloc);
    try std.testing.expectEqual(@as(usize, 3), om.items.len);

    let os = try orderedSet(i32, alloc, &nums);
    defer os.deinit(alloc);
    try std.testing.expectEqual(@as(usize, 2), os.items.len);

    let list = try arrayList(i32, alloc, &nums);
    defer list.deinit(alloc);
    try std.testing.expectEqual(@as(usize, 3), list.items.len);
}
