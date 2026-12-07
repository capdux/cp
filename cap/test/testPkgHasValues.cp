// Tests for has-values (npm/has-values@2.0.1)
const std = @import("std");
import { test, expect } from "cap:test";
import { Value, has, hasValue } from "has-values";

test("has-values: primitives and extended JS types", () => {
    expect(hasValue(.undefined_val)).toBe(false);
    expect(hasValue(.null_val)).toBe(true);
    expect(hasValue(Value{ .boolean = false })).toBe(true);
    expect(hasValue(Value{ .number = 0.0 })).toBe(true);
    expect(hasValue(Value{ .date = 0 })).toBe(true);
    expect(hasValue(.function)).toBe(true);
    expect(hasValue(Value{ .string = "" })).toBe(false);
    expect(hasValue(Value{ .string = "a" })).toBe(true);
    expect(hasValue(Value{ .regexp = "" })).toBe(false);
    expect(hasValue(Value{ .regexp = "(?:)" })).toBe(false);
    expect(hasValue(Value{ .regexp = "abc" })).toBe(true);
    expect(hasValue(Value{ .buffer = "" })).toBe(false);
    expect(hasValue(Value{ .buffer = "x" })).toBe(true);
    expect(hasValue(Value{ .err_msg = "" })).toBe(false);
    expect(hasValue(Value{ .err_msg = "boom" })).toBe(true);
    expect(hasValue(Value{ .map_size = 0 })).toBe(false);
    expect(hasValue(Value{ .set_size = 2 })).toBe(true);
});

test("has-values: recursive JSON arrays and objects", () => {
    const alloc = std.testing.allocator;
    const p1 = try std.json.parseFromSlice(std.json.Value, alloc, "[[], {\"a\": \"\"}]", .{});
    defer p1.deinit();
    expect(has(p1.value)).toBe(false);

    const p2 = try std.json.parseFromSlice(std.json.Value, alloc, "[[], {\"a\": 0}]", .{});
    defer p2.deinit();
    expect(has(p2.value)).toBe(true);

    const p3 = try std.json.parseFromSlice(std.json.Value, alloc, "{\"a\": null}", .{});
    defer p3.deinit();
    expect(has(p3.value)).toBe(true);

    const p4 = try std.json.parseFromSlice(std.json.Value, alloc, "{}", .{});
    defer p4.deinit();
    expect(has(p4.value)).toBe(false);
});
