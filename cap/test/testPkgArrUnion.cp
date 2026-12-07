// Tests for arr-union (npm/arr-union@3.1.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { arrUnion, arrUnionInto, arrUnionStrings, contains, containsString } from "arr-union";

test("arr-union: merges integer slices preserving order and uniqueness", () => {
    const alloc = std.testing.allocator;
    const a: [3]i32 = [1, 2, 3];
    const b: [3]i32 = [2, 3, 4];
    const c: [2]i32 = [4, 5];
    const lists: [3][]const i32 = [a[0..3], b[0..3], c[0..2]];
    const res = try arrUnion(i32, alloc, lists[0..3]);
    defer alloc.free(res);

    expect(res.len).toBe(5);
    expect(res[0]).toBe(1);
    expect(res[1]).toBe(2);
    expect(res[2]).toBe(3);
    expect(res[3]).toBe(4);
    expect(res[4]).toBe(5);
    expect(contains(i32, res, 3)).toBe(true);
    expect(contains(i32, res, 9)).toBe(false);
});

test("arr-union: arrUnionInto mutates initial ArrayList in place", () => {
    const alloc = std.testing.allocator;
    let init: std.ArrayListUnmanaged(i32) = .empty;
    defer init.deinit(alloc);
    try init.append(alloc, 10);
    try init.append(alloc, 20);

    const extra1: [2]i32 = [20, 30];
    const extra2: [2]i32 = [10, 40];
    const lists: [2][]const i32 = [extra1[0..2], extra2[0..2]];
    try arrUnionInto(i32, alloc, &init, lists[0..2]);

    expect(init.items.len).toBe(4);
    expect(init.items[0]).toBe(10);
    expect(init.items[1]).toBe(20);
    expect(init.items[2]).toBe(30);
    expect(init.items[3]).toBe(40);
});

test("arr-union: merges string slices with content equality", () => {
    const alloc = std.testing.allocator;
    const a: [2][]const u8 = ["a", "b"];
    const b: [2][]const u8 = ["b", "c"];
    const c: [2][]const u8 = ["d", "a"];
    const lists: [3][]const []const u8 = [a[0..2], b[0..2], c[0..2]];
    const res = try arrUnionStrings(alloc, lists[0..3]);
    defer alloc.free(res);

    expect(res.len).toBe(4);
    expect(std.mem.eql(u8, res[0], "a")).toBe(true);
    expect(std.mem.eql(u8, res[1], "b")).toBe(true);
    expect(std.mem.eql(u8, res[2], "c")).toBe(true);
    expect(std.mem.eql(u8, res[3], "d")).toBe(true);
    expect(containsString(res, "c")).toBe(true);
    expect(containsString(res, "z")).toBe(false);
});
