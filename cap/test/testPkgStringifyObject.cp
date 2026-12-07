// Tests for stringify-object (npm/stringify-object@7.0.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { JsonValue } from "cap:json";
import {
    StringifyOptions,
    stringifyObject,
    stringifyJson,
    isIdentifier,
    quoteJsString,
    isRegexpTag,
} from "stringify-object";

fn filterOutBar(key: []const u8, val: *const JsonValue): bool {
    * = val;
    return !std.mem.eql(u8, key, "bar");
}

test("stringify-object: primitives, quotes & identifiers", () => {
    const alloc = std.testing.allocator;

    expect(isIdentifier("foo")).toBe(true);
    expect(isIdentifier("$bar_1")).toBe(true);
    expect(isIdentifier("foo-bar")).toBe(false);
    expect(isIdentifier("1abc")).toBe(false);
    expect(isRegexpTag("[object RegExp]")).toBe(true);
    expect(isRegexpTag("[object Object]")).toBe(false);

    const q1 = try quoteJsString(alloc, "it's\n\"ok\"", true);
    defer alloc.free(q1);
    expect(std.mem.eql(u8, q1, "'it\\'s\\n\"ok\"'")).toBe(true);

    const q2 = try quoteJsString(alloc, "it's\n\"ok\"", false);
    defer alloc.free(q2);
    expect(std.mem.eql(u8, q2, "\"it's\\n\\\"ok\\\"\"")).toBe(true);
});

test("stringify-object: objects, arrays, indent & filter", () => {
    const alloc = std.testing.allocator;

    const s1 = try stringifyJson(alloc, "{\"foo\":\"bar\",\"a-b\":[1,true,null],\"__proto__\":1}", .{
        indent: "  ",
        single_quotes: true,
    });
    defer alloc.free(s1);
    const expected1 = "{\n  foo: 'bar',\n  'a-b': [\n    1,\n    true,\n    null\n  ]\n}";
    expect(std.mem.eql(u8, s1, expected1)).toBe(true);

    const s2 = try stringifyJson(alloc, "{\"foo\":1,\"bar\":2,\"baz\":3}", .{
        indent: "  ",
        filter: &filterOutBar,
    });
    defer alloc.free(s2);
    expect(std.mem.eql(u8, s2, "{\n  foo: 1,\n  baz: 3\n}")).toBe(true);
});

test("stringify-object: inlineCharacterLimit", () => {
    const alloc = std.testing.allocator;

    const s_inline = try stringifyJson(alloc, "{\"a\":[1,2,3]}", .{
        indent: "  ",
        inline_character_limit: 20,
    });
    defer alloc.free(s_inline);
    expect(std.mem.eql(u8, s_inline, "{a: [1, 2, 3]}")).toBe(true);

    const s_split = try stringifyJson(alloc, "{\"a\":[1,2,3]}", .{
        indent: "  ",
        inline_character_limit: 10,
    });
    defer alloc.free(s_split);
    expect(std.mem.eql(u8, s_split, "{\n  a: [1, 2, 3]\n}")).toBe(true);
});
