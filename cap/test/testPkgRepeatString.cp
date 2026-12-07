// Tests for repeat-string (npm/repeat-string@1.6.1)
const std = @import("std");
import { test, expect } from "cap:test";
import { repeat, RepeatCache } from "repeat-string";

test("repeat-string: basic counts 0, 1, 2, 5, 10", () => {
    const alloc = std.testing.allocator;

    const r0 = try repeat(alloc, "a", 0);
    defer alloc.free(r0);
    expect(std.mem.eql(u8, r0, "")).toBe(true);

    const rempty = try repeat(alloc, "", 5);
    defer alloc.free(rempty);
    expect(std.mem.eql(u8, rempty, "")).toBe(true);

    const r1 = try repeat(alloc, "abc", 1);
    defer alloc.free(r1);
    expect(std.mem.eql(u8, r1, "abc")).toBe(true);

    const r2 = try repeat(alloc, "abc", 2);
    defer alloc.free(r2);
    expect(std.mem.eql(u8, r2, "abcabc")).toBe(true);

    const r5 = try repeat(alloc, "A", 5);
    defer alloc.free(r5);
    expect(std.mem.eql(u8, r5, "AAAAA")).toBe(true);

    const r10 = try repeat(alloc, "ab", 10);
    defer alloc.free(r10);
    expect(std.mem.eql(u8, r10, "abababababababababab")).toBe(true);
});

test("repeat-string: RepeatCache reuse and invalidation", () => {
    const alloc = std.testing.allocator;
    let cache = RepeatCache.init(alloc);
    defer cache.deinit();

    const a8 = try cache.repeat("a", 8);
    defer alloc.free(a8);
    expect(std.mem.eql(u8, a8, "aaaaaaaa")).toBe(true);

    const a3 = try cache.repeat("a", 3);
    defer alloc.free(a3);
    expect(std.mem.eql(u8, a3, "aaa")).toBe(true);

    const a13 = try cache.repeat("a", 13);
    defer alloc.free(a13);
    expect(a13.len == 13).toBe(true);
    expect(std.mem.eql(u8, a13, "aaaaaaaaaaaaa")).toBe(true);

    const b4 = try cache.repeat("xy", 4);
    defer alloc.free(b4);
    expect(std.mem.eql(u8, b4, "xyxyxyxy")).toBe(true);
});
