// Tests for classcat (npm/classcat@5.0.5)
const std = @import("std");
import { test, expect } from "cap:test";
import { ClassEntry, ClassValue, cc } from "classcat";

test("classcat: primitives and null", () => {
    const alloc = std.testing.allocator;

    const s1 = try cc(alloc, .{ .str = "btn" });
    defer alloc.free(s1);
    expect(std.mem.eql(u8, s1, "btn")).toBe(true);

    const s2 = try cc(alloc, .{ .integer = 42 });
    defer alloc.free(s2);
    expect(std.mem.eql(u8, s2, "42")).toBe(true);

    const s3 = try cc(alloc, .none);
    defer alloc.free(s3);
    expect(s3.len == 0).toBe(true);
});

test("classcat: object and nested arrays", () => {
    const alloc = std.testing.allocator;

    const obj_entries: [3]ClassEntry = [
        ClassEntry { key: "btn", enabled: true },
        ClassEntry { key: "disabled", enabled: false },
        ClassEntry { key: "primary", enabled: true },
    ];
    const obj_out = try cc(alloc, .{ .object = &obj_entries });
    defer alloc.free(obj_out);
    expect(std.mem.eql(u8, obj_out, "btn primary")).toBe(true);

    const inner: [2]ClassValue = [
        .{ .str = "inner-a" },
        .none,
    ];
    const outer: [4]ClassValue = [
        .{ .str = "outer" },
        .{ .str = "" },
        .{ .array = &inner },
        .{ .object = &obj_entries },
    ];
    const arr_out = try cc(alloc, .{ .array = &outer });
    defer alloc.free(arr_out);
    expect(std.mem.eql(u8, arr_out, "outer inner-a btn primary")).toBe(true);
});
