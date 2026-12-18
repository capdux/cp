// cap/test/testPkgEnumMap.cp — Tests for enum-map package
import { test, expect } from "cap:test";
import {
    EnumMap,
    EnumMapError,
    Ordering,
    Entry,
    enumLen,
    intoUsize,
    fromUsize,
    tryFromUsize,
    keyName,
    keyFromName,
    allKeys,
    toJsonI64Alloc,
    fromJsonI64,
    asPodBytes,
    fromPodBytes,
    ArbitrarySource,
} from "enum-map";

const std = @import("std");

enum Color {
    Red,
    Green,
    Blue,
}

fn colorScore(c: Color): i64 {
    return switch (c) {
        Color.Red => 10,
        Color.Green => 20,
        Color.Blue => 30,
    };
}

fn tryColorScore(c: Color): i64 ! EnumMapError {
    if (c == Color.Blue) return EnumMapError.InvalidKey;
    return colorScore(c);
}

fn doubleVal(_k: Color, v: i64): i64 {
    return v * 2;
}

fn sumFold(acc: i64, _k: Color, v: i64): i64 {
    return acc + v;
}

fn isPositive(_k: Color, v: i64): bool {
    return v > 0;
}

fn isEnumErr(res: auto, expected: EnumMapError): bool {
    * = res catch (e) {
        return e == expected;
    };
    return false;
}

test("enum-map core operations, fromFn, swap, map, fold", () => {
    expect(enumLen(Color)).toBe(3);
    expect(enumLen(bool)).toBe(2);
    expect(intoUsize(Color, Color.Green)).toBe(1);
    expect(fromUsize(Color, 2) == Color.Blue).toBe(true);
    expect(tryFromUsize(Color, 99) == null).toBe(true);
    expect(std.mem.eql(u8, keyName(Color, Color.Red), "Red")).toBe(true);
    expect((keyFromName(Color, "Blue") orelse unreachable) == Color.Blue).toBe(true);
    expect(keyFromName(Color, "Yellow") == null).toBe(true);

    let m = EnumMap(Color, i64).fromFn(colorScore);
    expect(m.len()).toBe(3);
    expect(m.get(Color.Red)).toBe(10);
    expect(m.get(Color.Green)).toBe(20);
    expect(m.get(Color.Blue)).toBe(30);

    const prev = EnumMap(Color, i64).replace(&m, Color.Red, 15);
    expect(prev).toBe(10);
    expect(m.get(Color.Red)).toBe(15);

    m.swap(Color.Red, Color.Blue);
    expect(m.get(Color.Red)).toBe(30);
    expect(m.get(Color.Blue)).toBe(15);

    const doubled = m.map(i64, doubleVal);
    expect(doubled.get(Color.Red)).toBe(60);
    expect(doubled.fold(i64, 0, sumFold)).toBe(130);
    expect(doubled.all(isPositive)).toBe(true);
    expect((doubled.findKey(40) orelse unreachable) == Color.Green).toBe(true);

    expect(isEnumErr(EnumMap(Color, i64).tryFromFn(tryColorScore), EnumMapError.InvalidKey)).toBe(true);
});

test("enum-map double-ended iterators, iterMut, values, keys", () => {
    let m = EnumMap(Color, i64).fromFn(colorScore);

    let it = m.iter();
    expect(it.len()).toBe(3);
    const first = it.next() orelse unreachable;
    expect(first.key == Color.Red).toBe(true);
    expect(first.value.*).toBe(10);
    const last = it.nextBack() orelse unreachable;
    expect(last.key == Color.Blue).toBe(true);
    expect(last.value.*).toBe(30);
    const mid = it.next() orelse unreachable;
    expect(mid.key == Color.Green).toBe(true);
    expect(mid.value.*).toBe(20);
    expect(it.next() == null).toBe(true);

    // Mutate via iterMut
    let mit = m.iterMut();
    while (entry := mit.next()) {
        entry.value.* += 1;
    }
    expect(m.get(Color.Red)).toBe(11);
    expect(m.get(Color.Green)).toBe(21);
    expect(m.get(Color.Blue)).toBe(31);

    // Owning intoValues
    let iv = m.intoValues();
    expect(iv.nextBack() orelse unreachable).toBe(31);
    expect(iv.next() orelse unreachable).toBe(11);
    expect(iv.len()).toBe(1);

    // Keys iterator
    let ks = EnumMap(Color, i64).keys();
    expect((ks.next() orelse unreachable) == Color.Red).toBe(true);
    expect((ks.nextBack() orelse unreachable) == Color.Blue).toBe(true);
    expect((ks.next() orelse unreachable) == Color.Green).toBe(true);
});

test("enum-map bool key, cmp, eql, hashCode", () => {
    let b1 = EnumMap(bool, i32).init(0);
    b1.set(false, 1);
    b1.set(true, 2);

    const b2_arr: [2]i32 = [1, 3];
    let b2 = EnumMap(bool, i32).fromArray(b2_arr);
    expect(b1.eql(b2)).toBe(false);
    expect(b1.cmp(b2) == Ordering.Less).toBe(true);
    expect(b1.lt(b2)).toBe(true);

    b2.set(true, 2);
    expect(b1.eql(b2)).toBe(true);
    expect(b1.hashCode()).toBe(b2.hashCode());
});

test("enum-map JSON serde, POD bytes, and arbitrary", () => {
    const alloc = std.heap.page_allocator;
    const m = EnumMap(Color, i64).fromFn(colorScore);

    const json = toJsonI64Alloc(Color, alloc, m) catch unreachable;
    defer alloc.free(json);
    expect(std.mem.eql(u8, json, "{\"Red\":10,\"Green\":20,\"Blue\":30}")).toBe(true);

    const parsed = fromJsonI64(Color, " { \"Blue\": 30, \"Red\": 10, \"Green\": 20 } ") catch unreachable;
    expect(parsed.eql(m)).toBe(true);

    // Strict serde errors: missing, duplicate, unknown
    expect(isEnumErr(fromJsonI64(Color, "{\"Red\":1}"), EnumMapError.MissingKey)).toBe(true);
    expect(isEnumErr(fromJsonI64(Color, "{\"Red\":1,\"Red\":2,\"Green\":3,\"Blue\":4}"), EnumMapError.DuplicateKey)).toBe(true);
    expect(isEnumErr(fromJsonI64(Color, "{\"Red\":1,\"Purple\":2}"), EnumMapError.InvalidKey)).toBe(true);

    // POD bytes round-trip
    const raw = asPodBytes(Color, i64, &m);
    const restored = fromPodBytes(Color, i64, raw) catch unreachable;
    expect(restored.eql(m)).toBe(true);

    // ArbitrarySource
    let arb = ArbitrarySource.init(raw);
    const from_arb = arb.arbitraryEnumMap(Color, i64) catch unreachable;
    expect(from_arb.eql(m)).toBe(true);
});
