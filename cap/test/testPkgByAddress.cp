// Tests for by-address (crates.io/by_address@1.2.1)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    ByAddress,
    ByThinAddress,
    byAddress,
    byThinAddress,
    ByAddressHashMap,
    ByThinAddressHashMap,
    ptrEq,
    thinPtrEq,
} from "by-address";

test("by-address: pointer identity vs value equality", () => {
    const a: i32 = 42;
    const b: i32 = 42;
    const pa = byAddress(&a);
    const pa2 = byAddress(&a);
    const pb = byAddress(&b);

    expect(pa.eql(pa2)).toBe(true);
    expect(pa.hash() == pa2.hash()).toBe(true);
    expect(pa.eql(pb)).toBe(false);
    expect(pa.cmp(pa2) == .Equal).toBe(true);
    expect(pa.cmp(pb) != .Equal).toBe(true);
});

test("by-address: fat slice pointers vs thin address", () => {
    const arr: [4]u8 = [1, 2, 3, 4];
    const s4: []const u8 = arr[0..4];
    const s2: []const u8 = arr[0..2];
    const s4_dup: []const u8 = arr[0..4];

    // ByAddress compares both data ptr and length
    expect(byAddress(s4).eql(byAddress(s4_dup))).toBe(true);
    expect(byAddress(s4).eql(byAddress(s2))).toBe(false);
    expect(ptrEq(s4, s2)).toBe(false);

    // ByThinAddress compares only the starting data address
    expect(byThinAddress(s4).eql(byThinAddress(s2))).toBe(true);
    expect(byThinAddress(s4).hash() == byThinAddress(s2).hash()).toBe(true);
    expect(thinPtrEq(s4, s2)).toBe(true);
});

test("by-address: HashMap keyed by ByAddress and ByThinAddress", () => {
    const alloc = std.testing.allocator;
    const x: u32 = 10;
    const y: u32 = 10;

    let map = ByAddressHashMap(*const u32, []const u8).init(alloc);
    defer map.deinit();

    try map.put(byAddress(&x), "first");
    try map.put(byAddress(&y), "second");

    expect(map.count() == 2).toBe(true);
    expect(std.mem.eql(u8, map.get(byAddress(&x)).?, "first")).toBe(true);
    expect(std.mem.eql(u8, map.get(byAddress(&y)).?, "second")).toBe(true);

    const buf: [4]u8 = [9, 8, 7, 6];
    let tmap = ByThinAddressHashMap([]const u8, u32).init(alloc);
    defer tmap.deinit();

    try tmap.put(byThinAddress(@as([]const u8, buf[0..4])), 99);
    expect(tmap.get(byThinAddress(@as([]const u8, buf[0..2]))).? == 99).toBe(true);
});

test("by-address: fromRef and formatDebug", () => {
    const val: u64 = 123;
    const p: *const u64 = &val;
    const wrapped = ByAddress(*const u64).fromRef(&p);
    expect(wrapped.address() == unsafe { @intFromPtr(&val) }).toBe(true);

    let out: [64]u8 = undefined;
    const s = try wrapped.formatDebug(&out);
    expect(std.mem.startsWith(u8, s, "ByAddress(@ 0x")).toBe(true);
});
