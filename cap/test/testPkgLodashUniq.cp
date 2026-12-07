// Tests for lodash.uniq (npm/lodash.uniq@4.5.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    LARGE_ARRAY_SIZE,
    JsVal,
    eq,
    Hash,
    ListCache,
    MapCache,
    SetCache,
    uniq,
    uniqBy,
    uniqWith,
    uniqI64,
    uniqF64,
    uniqStr,
    sortedUniq,
} from "lodash.uniq";

fn floorIteratee(v: JsVal): JsVal {
    if (f := v.asFloat()) {
        return JsVal.fromNum(@floor(f));
    }
    return v;
}

fn absEqualComparator(a: JsVal, b: JsVal): bool {
    if (fa := a.asFloat()) {
        if (fb := b.asFloat()) {
            return @abs(fa) == @abs(fb);
        }
    }
    return eq(a, b);
}

test("lodash.uniq: SameValueZero eq, NaN, and -0/+0 deduplication", () => {
    const alloc = std.testing.allocator;
    expect(eq(JsVal.fromNum(std.math.nan(f64)), JsVal.fromNum(std.math.nan(f64)))).toBe(true);
    expect(eq(JsVal.fromNum(-0.0), JsVal.fromNum(0.0))).toBe(true);
    expect(eq(JsVal.fromInt(2), JsVal.fromNum(2.0))).toBe(true);

    const input: [8]JsVal = [
        JsVal.fromInt(2),
        JsVal.fromInt(1),
        JsVal.fromInt(2),
        JsVal.fromNum(std.math.nan(f64)),
        JsVal.fromNum(std.math.nan(f64)),
        JsVal.fromNum(-0.0),
        JsVal.fromNum(0.0),
        JsVal.fromStr("a"),
    ];
    const out = try uniq(alloc, input[0..8]);
    defer alloc.free(out);
    expect(out.len == 5).toBe(true);
    expect(eq(out[0], JsVal.fromInt(2))).toBe(true);
    expect(eq(out[1], JsVal.fromInt(1))).toBe(true);
    expect(out[2].isNaN()).toBe(true);
    expect(eq(out[3], JsVal.fromNum(0.0))).toBe(true);
    expect(eq(out[4], JsVal.fromStr("a"))).toBe(true);
});

test("lodash.uniq: large array (>= 200) switches to SetCache O(1) path", () => {
    const alloc = std.testing.allocator;
    let buf: [260]JsVal = undefined;
    for (i of 0..260) {
        buf[i] = JsVal.fromInt(@intCast(@mod(i, 37)));
    }
    expect(buf.len >= LARGE_ARRAY_SIZE).toBe(true);
    const out = try uniq(alloc, buf[0..260]);
    defer alloc.free(out);
    expect(out.len == 37).toBe(true);
    expect(eq(out[0], JsVal.fromInt(0))).toBe(true);
    expect(eq(out[36], JsVal.fromInt(36))).toBe(true);
});

test("lodash.uniq: uniqBy, uniqWith, sortedUniq, and typed fast paths", () => {
    const alloc = std.testing.allocator;
    const floats: [4]JsVal = [
        JsVal.fromNum(2.1),
        JsVal.fromNum(1.2),
        JsVal.fromNum(2.9),
        JsVal.fromNum(1.8),
    ];
    const by_out = try uniqBy(alloc, floats[0..4], &floorIteratee);
    defer alloc.free(by_out);
    expect(by_out.len == 2).toBe(true);
    expect(eq(by_out[0], JsVal.fromNum(2.1))).toBe(true);
    expect(eq(by_out[1], JsVal.fromNum(1.2))).toBe(true);

    const signed: [4]JsVal = [JsVal.fromInt(-3), JsVal.fromInt(3), JsVal.fromInt(5), JsVal.fromInt(-5)];
    const with_out = try uniqWith(alloc, signed[0..4], &absEqualComparator);
    defer alloc.free(with_out);
    expect(with_out.len == 2).toBe(true);
    expect(eq(with_out[0], JsVal.fromInt(-3))).toBe(true);
    expect(eq(with_out[1], JsVal.fromInt(5))).toBe(true);

    const ints: [6]i64 = [4, 2, 4, 9, 2, 1];
    const ui = try uniqI64(alloc, ints[0..6]);
    defer alloc.free(ui);
    expect(ui.len == 4).toBe(true);
    expect(ui[0] == 4 && ui[1] == 2 && ui[2] == 9 && ui[3] == 1).toBe(true);

    const strs: [5][]const u8 = ["foo", "bar", "foo", "baz", "bar"];
    const us = try uniqStr(alloc, strs[0..5]);
    defer alloc.free(us);
    expect(us.len == 3).toBe(true);
    expect(std.mem.eql(u8, us[2], "baz")).toBe(true);

    const f_in: [4]f64 = [std.math.nan(f64), -0.0, 0.0, std.math.nan(f64)];
    const uf = try uniqF64(alloc, f_in[0..4]);
    defer alloc.free(uf);
    expect(uf.len == 2).toBe(true);

    const sorted_in: [5]JsVal = [JsVal.fromInt(1), JsVal.fromInt(1), JsVal.fromInt(2), JsVal.fromInt(3), JsVal.fromInt(3)];
    const su = try sortedUniq(alloc, sorted_in[0..5]);
    defer alloc.free(su);
    expect(su.len == 3).toBe(true);
});

test("lodash.uniq: Hash, ListCache, MapCache, and SetCache direct operations", () => {
    const alloc = std.testing.allocator;
    let h = Hash.init(alloc);
    defer h.deinit();
    try h.set("k", JsVal.fromInt(7));
    expect(h.has("k") && h.size == 1).toBe(true);
    expect(h.delete("k") && h.size == 0).toBe(true);

    let mc = MapCache.init(alloc);
    defer mc.deinit();
    try mc.set(JsVal.fromStr("s"), JsVal.fromInt(1));
    try mc.set(JsVal.fromObj(99), JsVal.fromInt(2));
    try mc.set(JsVal.fromNum(std.math.nan(f64)), JsVal.fromInt(3));
    expect(mc.size == 3).toBe(true);
    expect(eq(mc.get(JsVal.fromNum(std.math.nan(f64))).?, JsVal.fromInt(3))).toBe(true);
    expect(mc.delete(JsVal.fromObj(99)) && mc.size == 2).toBe(true);

    let sc = SetCache.init(alloc);
    defer sc.deinit();
    try sc.add(JsVal.fromStr("hello"));
    try sc.add(JsVal.fromStr("hello"));
    expect(sc.has(JsVal.fromStr("hello")) && sc.size() == 1).toBe(true);

    let lc = ListCache.init(alloc);
    defer lc.deinit();
    try lc.set(JsVal.fromObj(1), JsVal.fromStr("one"));
    expect(lc.has(JsVal.fromObj(1))).toBe(true);
});
