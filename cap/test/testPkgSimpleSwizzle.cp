// Tests for simple-swizzle (npm simple-swizzle@0.2.4 1:1 port)
const std = @import("std");
import { test, expect } from "cap:test";
import { SwizzleArg, isArrayish, swizzle, wrap } from "../../packages/simple-swizzle/src/index.cp";

fn sumInts(values: []const i64): i64 {
    let total: i64 = 0;
    for (v of values) total += v;
    return total;
}

test("1. simple-swizzle — swizzle scalars and arrayish slices", () => {
    let alloc = std.testing.allocator;
    const Arg = SwizzleArg(std.json.Value);
    let nested1: [2]std.json.Value = .{ .{ .integer = 2 }, .{ .integer = 3 } };
    let nested2: [2]std.json.Value = .{ .{ .string = "a" }, .{ .string = "b" } };
    let args: [4]Arg = .{
        .{ .scalar = .{ .integer = 1 } },
        .{ .arrayish = nested1[0..] },
        .{ .scalar = .{ .bool = true } },
        .{ .arrayish = nested2[0..] },
    };

    expect(isArrayish(std.json.Value, args[0])).toBe(false);
    expect(isArrayish(std.json.Value, args[1])).toBe(true);

    let out = try swizzle(std.json.Value, alloc, args[0..]);
    defer alloc.free(out);
    expect(out.len).toBe(6);
    expect(out[0].integer).toBe(1);
    expect(out[1].integer).toBe(2);
    expect(out[2].integer).toBe(3);
    expect(out[3].bool).toBe(true);
    expect(std.mem.eql(u8, out[4].string, "a")).toBe(true);
    expect(std.mem.eql(u8, out[5].string, "b")).toBe(true);
});

test("2. simple-swizzle — empty inputs and empty arrayish slices", () => {
    let alloc = std.testing.allocator;
    const Arg = SwizzleArg(i64);
    let dummy: [1]i64 = .{0};
    let empty_vals: []const i64 = dummy[0..0];
    let args: [2]Arg = .{ .{ .arrayish = empty_vals }, .{ .scalar = 9 } };
    let out = try swizzle(i64, alloc, args[0..]);
    defer alloc.free(out);
    expect(out.len).toBe(1);
    expect(out[0]).toBe(9);
});

test("3. simple-swizzle — wrap(fn) automatically swizzles arguments", () => {
    let alloc = std.testing.allocator;
    const Arg = SwizzleArg(i64);
    let wrapped = wrap(i64, i64, sumInts);
    let pair: [2]i64 = .{ 10, 20 };
    let args: [3]Arg = .{ .{ .scalar = 5 }, .{ .arrayish = pair[0..] }, .{ .scalar = 7 } };
    expect(try wrapped.call(alloc, args[0..])).toBe(42);
});
