// Tests for lodash.isequal (npm/lodash.isequal@4.5.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    JsTag,
    JsProp,
    JsMapEntry,
    JsObject,
    JsValue,
    JsArena,
    CustomizerResult,
    isEqual,
    isEqualWith,
    isMatch,
    isEqualUnordered,
    keys,
    getSymbols,
} from "lodash.isequal";

fn caseInsensitiveCustomizer(a: *const JsValue, b: *const JsValue, key_name: ([]const u8)?, index: usize?): CustomizerResult {
    * = key_name;
    * = index;
    switch (a.*) {
        .str_val => |sa| switch (b.*) {
            .str_val => |sb| return if (std.ascii.eqlIgnoreCase(sa, sb)) .equal else .not_equal,
            else => return .undecided,
        },
        else => return .undecided,
    }
}

test("lodash.isequal: primitives, NaN, -0/+0, Date, RegExp, Error, TypedArray", () => {
    const alloc = std.testing.allocator;
    let arena = JsArena.init(alloc);
    defer arena.deinit();

    const nan1 = try arena.number(std.math.nan(f64));
    const nan2 = try arena.number(std.math.nan(f64));
    expect(try isEqual(alloc, nan1, nan2)).toBe(true);

    const neg0 = try arena.number(-0.0);
    const pos0 = try arena.number(0.0);
    expect(try isEqual(alloc, neg0, pos0)).toBe(true);

    const d1 = try arena.date(1700000000000.0);
    const d2 = try arena.date(1700000000000.0);
    const d3 = try arena.date(1700000000001.0);
    expect(try isEqual(alloc, d1, d2)).toBe(true);
    expect(try isEqual(alloc, d1, d3)).toBe(false);

    const r1 = try arena.regexp("^foo$", "gi");
    const r2 = try arena.regexp("^foo$", "gi");
    const r3 = try arena.regexp("^foo$", "g");
    expect(try isEqual(alloc, r1, r2)).toBe(true);
    expect(try isEqual(alloc, r1, r3)).toBe(false);

    const e1 = try arena.errObj("TypeError", "bad arg");
    const e2 = try arena.errObj("TypeError", "bad arg");
    const e3 = try arena.errObj("RangeError", "bad arg");
    expect(try isEqual(alloc, e1, e2)).toBe(true);
    expect(try isEqual(alloc, e1, e3)).toBe(false);

    const b1: [4]u8 = [1, 2, 3, 4];
    const b2: [4]u8 = [1, 2, 3, 4];
    const ta1 = try arena.typedArray(.uint8_tag, b1[0..4]);
    const ta2 = try arena.typedArray(.uint8_tag, b2[0..4]);
    const ta3 = try arena.typedArray(.int8_tag, b2[0..4]);
    expect(try isEqual(alloc, ta1, ta2)).toBe(true);
    expect(try isEqual(alloc, ta1, ta3)).toBe(false);
});

test("lodash.isequal: nested objects, symbol keys, arrays, Maps, Sets", () => {
    const alloc = std.testing.allocator;
    let arena = JsArena.init(alloc);
    defer arena.deinit();

    const v1 = try arena.integer(1);
    const v2 = try arena.str("hello");
    const arr_items_a: [2]*const JsValue = [v1, v2];
    const arr_items_b: [2]*const JsValue = [v1, v2];
    const arr_a = try arena.array(arr_items_a[0..2]);
    const arr_b = try arena.array(arr_items_b[0..2]);

    const props_a: [2]JsProp = [JsProp.named("list", arr_a), JsProp.sym(42, v1)];
    const props_b: [2]JsProp = [JsProp.sym(42, v1), JsProp.named("list", arr_b)];
    const obj_a = try arena.object(props_a[0..2]);
    const obj_b = try arena.object(props_b[0..2]);
    expect(try isEqual(alloc, obj_a, obj_b)).toBe(true);

    const obj_keys = try keys(alloc, obj_a);
    defer alloc.free(obj_keys);
    expect(obj_keys.len == 1).toBe(true);
    const obj_syms = try getSymbols(alloc, obj_a);
    defer alloc.free(obj_syms);
    expect(obj_syms.len == 1 && obj_syms[0] == 42).toBe(true);

    // Unordered Set equality
    const s1_items: [2]*const JsValue = [v1, v2];
    const s2_items: [2]*const JsValue = [v2, v1];
    const set1 = try arena.set(s1_items[0..2]);
    const set2 = try arena.set(s2_items[0..2]);
    expect(try isEqual(alloc, set1, set2)).toBe(true);

    // Unordered Map equality
    const m1_entries: [2]JsMapEntry = [
        JsMapEntry { key: v1, val: v2 },
        JsMapEntry { key: v2, val: v1 },
    ];
    const m2_entries: [2]JsMapEntry = [
        JsMapEntry { key: v2, val: v1 },
        JsMapEntry { key: v1, val: v2 },
    ];
    const map1 = try arena.map(m1_entries[0..2]);
    const map2 = try arena.map(m2_entries[0..2]);
    expect(try isEqual(alloc, map1, map2)).toBe(true);
});

test("lodash.isequal: circular references, isEqualWith, isMatch, isEqualUnordered", () => {
    const alloc = std.testing.allocator;
    let arena = JsArena.init(alloc);
    defer arena.deinit();

    // Build two distinct circular objects: a.self = a, b.self = b
    let cyc_a = try arena.allocVal(JsValue.undef());
    let cyc_b = try arena.allocVal(JsValue.undef());
    const n1 = try arena.integer(10);
    const props_a_arr: [2]JsProp = [JsProp.named("val", n1), JsProp.named("self", cyc_a)];
    const props_b_arr: [2]JsProp = [JsProp.named("val", n1), JsProp.named("self", cyc_b)];
    const pa = try arena.allocator().dupe(JsProp, props_a_arr[0..2]);
    const pb = try arena.allocator().dupe(JsProp, props_b_arr[0..2]);
    cyc_a.* = JsValue.fromObject(JsObject.plain(pa));
    cyc_b.* = JsValue.fromObject(JsObject.plain(pb));
    expect(try isEqual(alloc, cyc_a, cyc_b)).toBe(true);

    // isEqualWith customizer
    const s_hi = try arena.str("Hello");
    const s_lo = try arena.str("hello");
    expect(try isEqual(alloc, s_hi, s_lo)).toBe(false);
    expect(try isEqualWith(alloc, s_hi, s_lo, &caseInsensitiveCustomizer)).toBe(true);

    // isMatch partial
    const full_props: [2]JsProp = [JsProp.named("a", n1), JsProp.named("b", s_hi)];
    const sub_props: [1]JsProp = [JsProp.named("a", n1)];
    const full_obj = try arena.object(full_props[0..2]);
    const sub_obj = try arena.object(sub_props[0..1]);
    expect(try isMatch(alloc, full_obj, sub_obj)).toBe(true);

    // isEqualUnordered
    const u1_items: [2]*const JsValue = [n1, s_hi];
    const u2_items: [2]*const JsValue = [s_hi, n1];
    const u1 = try arena.array(u1_items[0..2]);
    const u2 = try arena.array(u2_items[0..2]);
    expect(try isEqual(alloc, u1, u2)).toBe(false);
    expect(try isEqualUnordered(alloc, u1, u2)).toBe(true);
});
