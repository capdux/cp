// Tests for stable-hash (npm stable-hash@0.0.6 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import { stableHash } from "../../packages/stable-hash/src/index.cp";

test("1. stable-hash — primitive values and JSON string escaping", () => {
    const allocator = std.testing.allocator;

    const h_null = try stableHash(allocator, std.json.Value.null);
    defer allocator.free(h_null);
    expect(std.mem.eql(u8, h_null, "null")).toBe(true);

    const h_true = try stableHash(allocator, std.json.Value { bool: true });
    defer allocator.free(h_true);
    expect(std.mem.eql(u8, h_true, "true")).toBe(true);

    const h_int = try stableHash(allocator, std.json.Value { integer: 42 });
    defer allocator.free(h_int);
    expect(std.mem.eql(u8, h_int, "42")).toBe(true);

    const h_nan = try stableHash(allocator, std.json.Value { float: std.math.nan(f64) });
    defer allocator.free(h_nan);
    expect(std.mem.eql(u8, h_nan, "NaN")).toBe(true);

    const h_inf = try stableHash(allocator, std.json.Value { float: std.math.inf(f64) });
    defer allocator.free(h_inf);
    expect(std.mem.eql(u8, h_inf, "Infinity")).toBe(true);

    const h_str = try stableHash(allocator, std.json.Value { string: "a\"b\\c\n\t" });
    defer allocator.free(h_str);
    expect(std.mem.eql(u8, h_str, "\"a\\\"b\\\\c\\n\\t\"")).toBe(true);
});

test("2. stable-hash — arrays and deterministic object key ordering", () => {
    const allocator = std.testing.allocator;

    const p_empty = try std.json.parseFromSlice(std.json.Value, allocator, "[]", .{});
    defer p_empty.deinit();
    const h_empty = try stableHash(allocator, p_empty.value);
    defer allocator.free(h_empty);
    expect(std.mem.eql(u8, h_empty, "@")).toBe(true);

    const p_arr = try std.json.parseFromSlice(std.json.Value, allocator, "[1,\"x\",false,null]", .{});
    defer p_arr.deinit();
    const h_arr = try stableHash(allocator, p_arr.value);
    defer allocator.free(h_arr);
    expect(std.mem.eql(u8, h_arr, "@1,\"x\",false,null,")).toBe(true);

    const p_ab = try std.json.parseFromSlice(std.json.Value, allocator, "{\"a\":1,\"b\":2}", .{});
    defer p_ab.deinit();
    const p_ba = try std.json.parseFromSlice(std.json.Value, allocator, "{\"b\":2,\"a\":1}", .{});
    defer p_ba.deinit();

    const h_ab = try stableHash(allocator, p_ab.value);
    defer allocator.free(h_ab);
    const h_ba = try stableHash(allocator, p_ba.value);
    defer allocator.free(h_ba);

    expect(std.mem.eql(u8, h_ab, "#b:2,a:1,")).toBe(true);
    expect(std.mem.eql(u8, h_ab, h_ba)).toBe(true);
});

test("3. stable-hash — nested objects and arrays", () => {
    const allocator = std.testing.allocator;

    const p1 = try std.json.parseFromSlice(std.json.Value, allocator, "{\"x\":[1,{\"b\":true,\"a\":\"hi\"}],\"a\":0}", .{});
    defer p1.deinit();
    const p2 = try std.json.parseFromSlice(std.json.Value, allocator, "{\"a\":0,\"x\":[1,{\"a\":\"hi\",\"b\":true}]}", .{});
    defer p2.deinit();

    const h1 = try stableHash(allocator, p1.value);
    defer allocator.free(h1);
    const h2 = try stableHash(allocator, p2.value);
    defer allocator.free(h2);

    expect(std.mem.eql(u8, h1, h2)).toBe(true);
    expect(std.mem.eql(u8, h1, "#x:@1,#b:true,a:\"hi\",,a:0,")).toBe(true);
});
