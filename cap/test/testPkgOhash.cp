// Tests for ohash (npm ohash@2.0.12 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    Value,
    ObjectEntry,
    NamedObject,
    MapEntry,
    FunctionVal,
    DiffType,
    compareStrings,
    serialize,
    serializeString,
    digest,
    hash,
    objectHash,
    murmurHash,
    murmurHashValue,
    isEqual,
    diff,
    freeDiffEntries,
} from "../../packages/ohash/src/index.cp";

test("1. ohash — compareStrings & deterministic serialize", () => {
    const alloc = std.testing.allocator;

    expect(compareStrings("a", "b") < 0).toBe(true);
    expect(compareStrings("b", "a") > 0).toBe(true);
    expect(compareStrings("same", "same")).toBe(0);
    // Lowercase sorts before uppercase in tie-breaker (codeA > codeB ? -1 : 1)
    expect(compareStrings("a", "A") < 0).toBe(true);

    const s_str = try serializeString(alloc, "hello");
    defer alloc.free(s_str);
    expect(std.mem.eql(u8, s_str, "'hello'")).toBe(true);

    const s_null = try serialize(alloc, Value.fromNull());
    defer alloc.free(s_null);
    expect(std.mem.eql(u8, s_null, "null")).toBe(true);

    const s_bi = try serialize(alloc, Value.fromBigInt(9007199254740993));
    defer alloc.free(s_bi);
    expect(std.mem.eql(u8, s_bi, "9007199254740993n")).toBe(true);

    // Object key order is normalized deterministically
    const entries_a: [2]ObjectEntry = [
        ObjectEntry { key: "b", value: Value.fromInt(2) },
        ObjectEntry { key: "a", value: Value.fromInt(1) },
    ];
    const entries_b: [2]ObjectEntry = [
        ObjectEntry { key: "a", value: Value.fromInt(1) },
        ObjectEntry { key: "b", value: Value.fromInt(2) },
    ];
    const obj_a = Value.fromObject(&entries_a);
    const obj_b = Value.fromObject(&entries_b);

    const sa = try serialize(alloc, obj_a);
    defer alloc.free(sa);
    expect(std.mem.eql(u8, sa, "{a:1,b:2}")).toBe(true);
    expect(try isEqual(alloc, obj_a, obj_b)).toBe(true);

    // Set, Map, Date, RegExp, Bytes
    const set_items: [2]Value = [Value.fromString("z"), Value.fromString("a")];
    const s_set = try serialize(alloc, Value.fromSet(&set_items));
    defer alloc.free(s_set);
    expect(std.mem.eql(u8, s_set, "Set['a','z']")).toBe(true);

    const map_items: [2]MapEntry = [
        MapEntry { key: Value.fromString("k2"), value: Value.fromBool(false) },
        MapEntry { key: Value.fromString("k1"), value: Value.fromBool(true) },
    ];
    const s_map = try serialize(alloc, Value.fromMap(&map_items));
    defer alloc.free(s_map);
    expect(std.mem.eql(u8, s_map, "Map{k1:true,k2:false}")).toBe(true);

    const raw_bytes: [3]u8 = [1, 2, 3];
    const s_bytes = try serialize(alloc, Value.fromBytes(&raw_bytes));
    defer alloc.free(s_bytes);
    expect(std.mem.eql(u8, s_bytes, "Uint8Array[1,2,3]")).toBe(true);

    const s_date = try serialize(alloc, Value { date_iso: "2026-01-01T00:00:00.000Z" });
    defer alloc.free(s_date);
    expect(std.mem.eql(u8, s_date, "Date(2026-01-01T00:00:00.000Z)")).toBe(true);
});

test("2. ohash — digest, hash, objectHash & murmurHash", () => {
    const alloc = std.testing.allocator;

    // SHA-256 of "" is 47DEQpj8HBSa-_TImW-5JCeuQeRkm5NMpJWZG3hSuFU (43 chars base64url)
    const d_empty = try digest(alloc, "");
    defer alloc.free(d_empty);
    expect(d_empty.len).toBe(43);
    expect(std.mem.eql(u8, d_empty, "47DEQpj8HBSa-_TImW-5JCeuQeRkm5NMpJWZG3hSuFU")).toBe(true);

    const e1: [2]ObjectEntry = [
        ObjectEntry { key: "x", value: Value.fromInt(10) },
        ObjectEntry { key: "y", value: Value.fromString("ok") },
    ];
    const e2: [2]ObjectEntry = [
        ObjectEntry { key: "y", value: Value.fromString("ok") },
        ObjectEntry { key: "x", value: Value.fromInt(10) },
    ];
    const h1 = try hash(alloc, Value.fromObject(&e1));
    defer alloc.free(h1);
    const h2 = try objectHash(alloc, Value.fromObject(&e2));
    defer alloc.free(h2);
    expect(std.mem.eql(u8, h1, h2)).toBe(true);

    // MurmurHash3 x86 32-bit determinism
    const m1 = murmurHash("hello world", 0);
    const m2 = murmurHash("hello world", 0);
    const m3 = murmurHash("hello world!", 0);
    expect(m1).toBe(m2);
    expect(m1 != m3).toBe(true);

    const mv1 = try murmurHashValue(alloc, Value.fromObject(&e1), 0);
    const mv2 = try murmurHashValue(alloc, Value.fromObject(&e2), 0);
    expect(mv1).toBe(mv2);
});

test("3. ohash — structural diff (added, removed, changed, __proto__ ignored)", () => {
    const alloc = std.testing.allocator;

    const old_entries: [3]ObjectEntry = [
        ObjectEntry { key: "keep", value: Value.fromInt(1) },
        ObjectEntry { key: "change", value: Value.fromString("old") },
        ObjectEntry { key: "drop", value: Value.fromBool(true) },
    ];
    const new_entries: [3]ObjectEntry = [
        ObjectEntry { key: "keep", value: Value.fromInt(1) },
        ObjectEntry { key: "change", value: Value.fromString("new") },
        ObjectEntry { key: "add", value: Value.fromInt(99) },
    ];

    const diffs = try diff(alloc, Value.fromObject(&old_entries), Value.fromObject(&new_entries));
    defer freeDiffEntries(alloc, diffs);

    expect(diffs.len).toBe(3);

    expect(std.mem.eql(u8, diffs[0].key, "change")).toBe(true);
    expect(diffs[0].kind == DiffType.changed).toBe(true);
    const s0 = try diffs[0].toString(alloc);
    defer alloc.free(s0);
    expect(std.mem.eql(u8, s0, "Changed `change` from `'old'` to `'new'`")).toBe(true);

    expect(std.mem.eql(u8, diffs[1].key, "drop")).toBe(true);
    expect(diffs[1].kind == DiffType.removed).toBe(true);

    expect(std.mem.eql(u8, diffs[2].key, "add")).toBe(true);
    expect(diffs[2].kind == DiffType.added).toBe(true);
});
