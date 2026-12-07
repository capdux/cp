// cap/test/testPkgSortKeys.cp — Tests for sort-keys package
const std = @import("std");
import { test, expect } from "cap:test";
import { sortKeys, Options, KeyContext } from "sort-keys";

fn reverseCmp(a: string, b: string): i32 {
    const ord = std.mem.order(u8, a, b);
    if (ord == .lt) return 1;
    if (ord == .gt) return -1;
    return 0;
}

fn ignoreUnderscore(ctx: KeyContext): bool {
    return ctx.key.len > 0 && ctx.key[0] == '_';
}

test("sort-keys: basic, deep, custom compare, and ignoreKeys", () => {
    let arena = std.heap.ArenaAllocator.init(std.testing.allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    const parsed = try std.json.parseFromSlice(
        std.json.Value,
        alloc,
        "{\"c\":1,\"a\":{\"z\":2,\"b\":3},\"_keep\":4,\"b\":0}",
        .{},
    );

    // Basic shallow sort
    const s1 = try sortKeys(alloc, parsed.value, Options{});
    const keys1 = s1.object.keys();
    expect(std.mem.eql(u8, keys1[0], "_keep")).toBe(true);
    expect(std.mem.eql(u8, keys1[1], "a")).toBe(true);
    expect(std.mem.eql(u8, keys1[2], "b")).toBe(true);
    expect(std.mem.eql(u8, keys1[3], "c")).toBe(true);
    // Shallow: inner "a" stays z, b
    expect(std.mem.eql(u8, s1.object.get("a").?.object.keys()[0], "z")).toBe(true);

    // Deep sort
    const s2 = try sortKeys(alloc, parsed.value, Options{ deep: true });
    expect(std.mem.eql(u8, s2.object.get("a").?.object.keys()[0], "b")).toBe(true);
    expect(std.mem.eql(u8, s2.object.get("a").?.object.keys()[1], "z")).toBe(true);

    // Custom compare (reverse) + ignoreKeysFn
    const s3 = try sortKeys(alloc, parsed.value, Options{
        compare: reverseCmp,
        ignoreKeysFn: ignoreUnderscore,
    });
    const keys3 = s3.object.keys();
    expect(std.mem.eql(u8, keys3[0], "_keep")).toBe(true);
    expect(std.mem.eql(u8, keys3[1], "c")).toBe(true);
    expect(std.mem.eql(u8, keys3[2], "b")).toBe(true);
    expect(std.mem.eql(u8, keys3[3], "a")).toBe(true);

    // Non-object/non-array returns InvalidInput
    const err_res = sortKeys(alloc, std.json.Value{ .integer = 42 }, Options{});
    expect(err_res == error.InvalidInput).toBe(true);
});
