// Tests for shallowequal (npm/shallowequal@1.1.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { shallowEqual } from "shallowequal";

fn caseInsensitiveCompare(a: std.json.Value, b: std.json.Value, key: ([]const u8)?, ctx: (*anyopaque)?) -> bool? {
    * = key;
    * = ctx;
    if (a == .string and b == .string) {
        return std.ascii.eqlIgnoreCase(a.string, b.string);
    }
    return null;
}

fn alwaysFalseCompare(a: std.json.Value, b: std.json.Value, key: ([]const u8)?, ctx: (*anyopaque)?) -> bool? {
    * = a;
    * = b;
    * = key;
    * = ctx;
    return false;
}

test("shallowequal: primitives and type mismatches", () => {
    expect(shallowEqual(.null, .null, null, null)).toBe(true);
    expect(shallowEqual(std.json.Value{ bool: true }, std.json.Value{ bool: true }, null, null)).toBe(true);
    expect(shallowEqual(std.json.Value{ bool: true }, std.json.Value{ bool: false }, null, null)).toBe(false);
    expect(shallowEqual(std.json.Value{ integer: 42 }, std.json.Value{ integer: 42 }, null, null)).toBe(true);
    expect(shallowEqual(std.json.Value{ integer: 42 }, std.json.Value{ float: 42.0 }, null, null)).toBe(true);
    expect(shallowEqual(std.json.Value{ string: "abc" }, std.json.Value{ string: "abc" }, null, null)).toBe(true);
    expect(shallowEqual(std.json.Value{ string: "abc" }, std.json.Value{ string: "def" }, null, null)).toBe(false);
    expect(shallowEqual(std.json.Value{ float: std.math.nan(f64) }, std.json.Value{ float: std.math.nan(f64) }, null, null)).toBe(false);
});

test("shallowequal: shallow object comparison and custom compare", () => {
    const alloc = std.testing.allocator;
    let objA = std.json.ObjectMap.empty;
    defer objA.deinit(alloc);
    try objA.put(alloc, "a", std.json.Value{ integer: 1 });
    try objA.put(alloc, "b", std.json.Value{ string: "Hello" });

    let objB = std.json.ObjectMap.empty;
    defer objB.deinit(alloc);
    try objB.put(alloc, "a", std.json.Value{ integer: 1 });
    try objB.put(alloc, "b", std.json.Value{ string: "Hello" });

    const valA = std.json.Value{ object: objA };
    const valB = std.json.Value{ object: objB };
    expect(shallowEqual(valA, valB, null, null)).toBe(true);
    expect(shallowEqual(valA, valB, alwaysFalseCompare, null)).toBe(false);

    try objB.put(alloc, "b", std.json.Value{ string: "hello" });
    const valB2 = std.json.Value{ object: objB };
    expect(shallowEqual(valA, valB2, null, null)).toBe(false);
    expect(shallowEqual(valA, valB2, caseInsensitiveCompare, null)).toBe(true);

    try objB.put(alloc, "c", std.json.Value{ bool: true });
    const valB3 = std.json.Value{ object: objB };
    expect(shallowEqual(valA, valB3, null, null)).toBe(false);
});
