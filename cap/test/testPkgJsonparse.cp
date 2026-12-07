// Tests for jsonparse (npm/jsonparse@1.3.1)
const std = @import("std");
import { test, expect } from "cap:test";
import { Parser, JsonValue, START, VALUE, LEFT_BRACE, OBJECT } from "jsonparse";

test("jsonparse: parse object, array, primitives, and escapes", () => {
    const alloc = std.testing.allocator;
    let p = try Parser.init(alloc);
    defer p.deinit();

    try p.write("{\"name\":\"hello\\nworld\",\"count\":42,\"ok\":true,\"none\":null,\"arr\":[1,2,3]}");
    expect(p.root_values.items.len == 1).toBe(true);

    const root = p.root_values.items[0];
    const name_v = root.get("name").?;
    expect(std.mem.eql(u8, name_v.string_val, "hello\nworld")).toBe(true);

    const count_v = root.get("count").?;
    expect(count_v.number_val == 42.0).toBe(true);

    const ok_v = root.get("ok").?;
    expect(ok_v.bool_val == true).toBe(true);

    const none_v = root.get("none").?;
    expect(none_v.* == .null_val).toBe(true);

    const arr_v = root.get("arr").?;
    expect(arr_v.array_val.items.len == 3).toBe(true);
    expect(arr_v.array_val.items[2].number_val == 3.0).toBe(true);
});

test("jsonparse: streaming across chunk boundaries and UTF-8 split", () => {
    const alloc = std.testing.allocator;
    let p = try Parser.init(alloc);
    defer p.deinit();

    // Split a 3-byte UTF-8 character (€ = 0xE2 0x82 0xAC) across two writes
    try p.write("{\"price\":\"\xe2");
    try p.write("\x82\xac 10\"}");

    expect(p.root_values.items.len == 1).toBe(true);
    const price = p.root_values.items[0].get("price").?;
    expect(std.mem.eql(u8, price.string_val, "\xe2\x82\xac 10")).toBe(true);
});

test("jsonparse: surrogate pair unicode escape and toknam", () => {
    const alloc = std.testing.allocator;
    let p = try Parser.init(alloc);
    defer p.deinit();

    // U+1F600 (😀) = \uD83D\uDE00 -> UTF-8 F0 9F 98 80
    try p.write("[\"\\uD83D\\uDE00\"]");
    expect(p.root_values.items.len == 1).toBe(true);
    const s = p.root_values.items[0].array_val.items[0].string_val;
    expect(std.mem.eql(u8, s, "\xf0\x9f\x98\x80")).toBe(true);

    expect(std.mem.eql(u8, Parser.toknam(LEFT_BRACE), "LEFT_BRACE")).toBe(true);
    expect(std.mem.eql(u8, Parser.toknam(START), "START")).toBe(true);
    expect(std.mem.eql(u8, Parser.toknam(VALUE), "VALUE")).toBe(true);
    expect(std.mem.eql(u8, Parser.toknam(OBJECT), "OBJECT")).toBe(true);
});
