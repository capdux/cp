// Tests for jsonify (npm/jsonify@0.0.1)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Value,
    isValid,
    parse,
    parseSafe,
    parseWithReviver,
    stringify,
    stringifyPretty,
    stringifyWithOptions,
    StringifyOptions,
    quoteString,
} from "jsonify";

fn doubleNumbersReviver(alloc: std.mem.Allocator, key: []const u8, val: Value): anyerror!Value? {
    * = alloc;
    if (std.mem.eql(u8, key, "secret")) {
        return null;
    }
    if (val.isNumber()) {
        return Value {
            tag: .Number,
            num_val: val.num_val * 2.0,
        };
    }
    return val;
}

fn dropInternalReplacer(alloc: std.mem.Allocator, key: []const u8, val: Value): anyerror!Value? {
    * = alloc;
    if (key.len > 0 && key[0] == '_') {
        return null;
    }
    return val;
}

test("jsonify: parse, validate, and compact stringify roundtrip", () => {
    let arena = std.heap.ArenaAllocator.init(std.testing.allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    const raw = "{\"a\":1,\"b\":[true,null,\"hi\"]}";
    expect(isValid(raw)).toBe(true);
    expect(isValid("{bad}")).toBe(false);

    const parsed = try parse(alloc, raw);
    expect(parsed.isObject()).toBe(true);
    expect(parsed.get("a").?.asNumber()).toBe(1.0);

    const out = try stringify(alloc, parsed);
    expect(std.mem.eql(u8, out, raw)).toBe(true);
});

test("jsonify: parseSafe reports syntax error info on invalid JSON", () => {
    let arena = std.heap.ArenaAllocator.init(std.testing.allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    const ok = parseSafe(alloc, "[1,2,3]");
    expect(ok.isOk()).toBe(true);

    const bad = parseSafe(alloc, "{\"x\": }");
    expect(bad.isOk()).toBe(false);
    expect(bad.err_info != null).toBe(true);
    expect(bad.err_info.?.line).toBe(1);
});

test("jsonify: parseWithReviver transforms numbers and strips keys", () => {
    let arena = std.heap.ArenaAllocator.init(std.testing.allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    const revived = (try parseWithReviver(alloc, "{\"x\":5,\"secret\":99,\"arr\":[1,2]}", &doubleNumbersReviver)).?;
    expect(revived.get("x").?.asNumber()).toBe(10.0);
    expect(revived.get("secret") == null).toBe(true);
    const arr = revived.get("arr").?.asArray().?;
    expect(arr[0].asNumber()).toBe(2.0);
    expect(arr[1].asNumber()).toBe(4.0);
});

test("jsonify: stringifyWithOptions supports replacer keys, replacer fn, custom indent, and Crockford escaping", () => {
    let arena = std.heap.ArenaAllocator.init(std.testing.allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    const val = try parse(alloc, "{\"b\":2,\"a\":1,\"_hidden\":3}");

    // Whitelist key replacer
    const keys: [2][]const u8 = ["a", "b"];
    const filtered = try stringifyWithOptions(alloc, val, StringifyOptions {
        replacer_keys: keys[0..2],
    });
    expect(std.mem.eql(u8, filtered, "{\"a\":1,\"b\":2}")).toBe(true);

    // Function replacer + custom tab indent
    const tab_out = try stringifyWithOptions(alloc, val, StringifyOptions {
        space_str: "\t",
        replacer_fn: &dropInternalReplacer,
    });
    expect(std.mem.eql(u8, tab_out, "{\n\t\"b\": 2,\n\t\"a\": 1\n}")).toBe(true);

    // Pretty print via cap:json fast path
    const pretty = try stringifyPretty(alloc, val, 2);
    expect(pretty.len > 10).toBe(true);

    // Crockford Unicode control escaping (U+2028 line separator -> \u2028)
    const quoted = try quoteString(alloc, "a\xe2\x80\xa8b", true);
    expect(std.mem.eql(u8, quoted, "\"a\\u2028b\"")).toBe(true);
});
