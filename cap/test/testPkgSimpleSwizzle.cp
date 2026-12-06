// Tests for simple-swizzle (npm simple-swizzle@0.2.4 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    SwizzleValue,
    SwizzleArg,
    isArrayish,
    swizzle,
    wrap,
} from "../../packages/simple-swizzle/src/index.cp";

fn sumInts(values: []const SwizzleValue): i64 {
    let total: i64 = 0;
    for (v of values) {
        switch (v) {
            .int => |n| {
                total += n;
            },
            else => {},
        }
    }
    return total;
}

test("1. simple-swizzle — swizzle scalars and arrayish slices", () => {
    let alloc = std.testing.allocator;
    let nested1: [2]SwizzleValue = .{
        SwizzleValue{ .int = 2 },
        SwizzleValue{ .int = 3 },
    };
    let nested2: [2]SwizzleValue = .{
        SwizzleValue{ .str = "a" },
        SwizzleValue{ .str = "b" },
    };
    let args: [4]SwizzleArg = .{
        SwizzleArg.fromInt(1),
        SwizzleArg.fromSlice(nested1[0..]),
        SwizzleArg.fromBool(true),
        SwizzleArg.fromSlice(nested2[0..]),
    };

    expect(isArrayish(args[0])).toBe(false);
    expect(isArrayish(args[1])).toBe(true);

    let out = try swizzle(alloc, args[0..]);
    defer alloc.free(out);

    expect(out.len).toBe(6);
    expect(out[0].eql(SwizzleValue{ .int = 1 })).toBe(true);
    expect(out[1].eql(SwizzleValue{ .int = 2 })).toBe(true);
    expect(out[2].eql(SwizzleValue{ .int = 3 })).toBe(true);
    expect(out[3].eql(SwizzleValue{ .boolean = true })).toBe(true);
    expect(out[4].eql(SwizzleValue{ .str = "a" })).toBe(true);
    expect(out[5].eql(SwizzleValue{ .str = "b" })).toBe(true);
});

test("2. simple-swizzle — empty inputs and empty arrayish slices", () => {
    let alloc = std.testing.allocator;
    let dummy: [1]SwizzleValue = .{SwizzleValue{ .null_val = {} }};
    let empty_vals: []const SwizzleValue = dummy[0..0];
    let args: [2]SwizzleArg = .{
        SwizzleArg.fromSlice(empty_vals),
        SwizzleArg.fromNull(),
    };

    let out = try swizzle(alloc, args[0..]);
    defer alloc.free(out);

    expect(out.len).toBe(1);
    expect(out[0].eql(SwizzleValue{ .null_val = {} })).toBe(true);
});

test("3. simple-swizzle — wrap(fn) automatically swizzles arguments", () => {
    let alloc = std.testing.allocator;
    let wrapped = wrap(i64, sumInts);

    let pair: [2]SwizzleValue = .{
        SwizzleValue{ .int = 10 },
        SwizzleValue{ .int = 20 },
    };
    let args: [3]SwizzleArg = .{
        SwizzleArg.fromInt(5),
        SwizzleArg.fromSlice(pair[0..]),
        SwizzleArg.fromInt(7),
    };

    let total = try wrapped.call(alloc, args[0..]);
    expect(total).toBe(42);
});
