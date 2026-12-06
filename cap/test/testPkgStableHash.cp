// Tests for stable-hash (npm stable-hash@0.0.6 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    Value,
    ObjectEntry,
    StableHasher,
    stableHash,
    jsonStringify,
} from "../../packages/stable-hash/src/index.cp";

test("1. stable-hash — primitive values, JSON string escaping, Date, RegExp, Symbol", () => {
    const allocator = std.testing.allocator;

    const h_undef = try stableHash(allocator, Value.undef());
    defer allocator.free(h_undef);
    expect(std.mem.eql(u8, h_undef, "undefined")).toBe(true);

    const h_null = try stableHash(allocator, Value.nil());
    defer allocator.free(h_null);
    expect(std.mem.eql(u8, h_null, "null")).toBe(true);

    const h_true = try stableHash(allocator, Value.fromBool(true));
    defer allocator.free(h_true);
    expect(std.mem.eql(u8, h_true, "true")).toBe(true);

    const h_int = try stableHash(allocator, Value.fromInt(42));
    defer allocator.free(h_int);
    expect(std.mem.eql(u8, h_int, "42")).toBe(true);

    const h_nan = try stableHash(allocator, Value.fromFloat(std.math.nan(f64)));
    defer allocator.free(h_nan);
    expect(std.mem.eql(u8, h_nan, "NaN")).toBe(true);

    const h_inf = try stableHash(allocator, Value.fromFloat(std.math.inf(f64)));
    defer allocator.free(h_inf);
    expect(std.mem.eql(u8, h_inf, "Infinity")).toBe(true);

    const h_str = try stableHash(allocator, Value.fromString("a\"b\\c\n\t"));
    defer allocator.free(h_str);
    expect(std.mem.eql(u8, h_str, "\"a\\\"b\\\\c\\n\\t\"")).toBe(true);

    const h_date = try stableHash(allocator, Value.fromDateIso("2025-01-01T00:00:00.000Z"));
    defer allocator.free(h_date);
    expect(std.mem.eql(u8, h_date, "2025-01-01T00:00:00.000Z")).toBe(true);

    const h_bad_date = try stableHash(allocator, Value.fromDateIso(null));
    defer allocator.free(h_bad_date);
    expect(std.mem.eql(u8, h_bad_date, "null")).toBe(true);

    const h_re = try stableHash(allocator, Value.fromRegExp("/foo/gi"));
    defer allocator.free(h_re);
    expect(std.mem.eql(u8, h_re, "/foo/gi")).toBe(true);

    const h_sym = try stableHash(allocator, Value.fromSymbol("swr"));
    defer allocator.free(h_sym);
    expect(std.mem.eql(u8, h_sym, "Symbol(swr)")).toBe(true);

    const esc = try jsonStringify(allocator, "\x01");
    defer allocator.free(esc);
    expect(std.mem.eql(u8, esc, "\"\\u0001\"")).toBe(true);
});

test("2. stable-hash — arrays and deterministic object key ordering", () => {
    const allocator = std.testing.allocator;

    const empty_items: [0]Value = [];
    const h_empty_arr = try stableHash(allocator, Value.fromArray(&empty_items));
    defer allocator.free(h_empty_arr);
    expect(std.mem.eql(u8, h_empty_arr, "@")).toBe(true);

    const arr_items: [4]Value = [
        Value.fromInt(1),
        Value.fromString("x"),
        Value.fromBool(false),
        Value.nil(),
    ];
    const h_arr = try stableHash(allocator, Value.fromArray(&arr_items));
    defer allocator.free(h_arr);
    expect(std.mem.eql(u8, h_arr, "@1,\"x\",false,null,")).toBe(true);

    // Keys inserted in different orders must produce the exact same hash (`#b:2,a:1,`),
    // and keys with `undefined` values must be omitted.
    const entries_ab: [3]ObjectEntry = [
        ObjectEntry { key: "a", value: Value.fromInt(1) },
        ObjectEntry { key: "b", value: Value.fromInt(2) },
        ObjectEntry { key: "c", value: Value.undef() },
    ];
    const entries_ba: [2]ObjectEntry = [
        ObjectEntry { key: "b", value: Value.fromInt(2) },
        ObjectEntry { key: "a", value: Value.fromInt(1) },
    ];
    const h_ab = try stableHash(allocator, Value.fromObject(&entries_ab));
    defer allocator.free(h_ab);
    const h_ba = try stableHash(allocator, Value.fromObject(&entries_ba));
    defer allocator.free(h_ba);

    expect(std.mem.eql(u8, h_ab, "#b:2,a:1,")).toBe(true);
    expect(std.mem.eql(u8, h_ab, h_ba)).toBe(true);
});

test("3. stable-hash — Stateful StableHasher opaque identity & memoization", () => {
    const allocator = std.testing.allocator;
    let hasher = StableHasher.init(allocator);
    defer hasher.deinit();

    const op1_first = try hasher.hash(Value.fromOpaque(101));
    defer allocator.free(op1_first);
    expect(std.mem.eql(u8, op1_first, "1~")).toBe(true);

    const op2_first = try hasher.hash(Value.fromOpaque(202));
    defer allocator.free(op2_first);
    expect(std.mem.eql(u8, op2_first, "2~")).toBe(true);

    // Repeating opaque id 101 returns memoized "1~"
    const op1_again = try hasher.hash(Value.fromOpaque(101));
    defer allocator.free(op1_again);
    expect(std.mem.eql(u8, op1_again, "1~")).toBe(true);

    // Identical object IDs are memoized across calls
    const nested: [1]ObjectEntry = [
        ObjectEntry { key: "k", value: Value.fromString("v") },
    ];
    const obj_first = try hasher.hash(Value.fromObjectWithId(303, &nested));
    defer allocator.free(obj_first);
    expect(std.mem.eql(u8, obj_first, "#k:\"v\",")).toBe(true);

    const obj_second = try hasher.hash(Value.fromObjectWithId(303, &nested));
    defer allocator.free(obj_second);
    expect(std.mem.eql(u8, obj_second, "#k:\"v\",")).toBe(true);
});
