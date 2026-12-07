// Tests for filter-obj (npm/filter-obj@6.1.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Entry,
    StringEntry,
    includeKeys,
    includeKeysByPredicate,
    excludeKeys,
    excludeKeysByPredicate,
} from "filter-obj";

fn isTrueVal(key: []const u8, val: bool): bool {
    * = key;
    return val;
}

fn startsWithA(key: []const u8, val: []const u8): bool {
    * = val;
    return key.len > 0 && key[0] == 'a';
}

test("filter-obj: includeKeys and excludeKeys by key slice", () => {
    const alloc = std.testing.allocator;
    const obj: [4]StringEntry = [
        StringEntry { key: "foo", value: "1", enumerable: true },
        StringEntry { key: "bar", value: "2", enumerable: true },
        StringEntry { key: "baz", value: "3", enumerable: true },
        StringEntry { key: "hidden", value: "4", enumerable: false },
    ];

    const pick: [3][]const u8 = ["bar", "hidden", "missing"];
    const included = try includeKeys([]const u8, alloc, &obj, &pick);
    defer alloc.free(included);
    expect(included.len == 1).toBe(true);
    expect(std.mem.eql(u8, included[0].key, "bar")).toBe(true);
    expect(std.mem.eql(u8, included[0].value, "2")).toBe(true);

    const omit: [1][]const u8 = ["bar"];
    const excluded = try excludeKeys([]const u8, alloc, &obj, &omit);
    defer alloc.free(excluded);
    expect(excluded.len == 2).toBe(true);
    expect(std.mem.eql(u8, excluded[0].key, "foo")).toBe(true);
    expect(std.mem.eql(u8, excluded[1].key, "baz")).toBe(true);
});

test("filter-obj: includeKeysByPredicate and excludeKeysByPredicate", () => {
    const alloc = std.testing.allocator;
    const BoolEntry = Entry(bool);
    const obj: [3]BoolEntry = [
        BoolEntry { key: "foo", value: true, enumerable: true },
        BoolEntry { key: "bar", value: false, enumerable: true },
        BoolEntry { key: "secret", value: true, enumerable: false },
    ];

    const inc = try includeKeysByPredicate(bool, alloc, &obj, isTrueVal);
    defer alloc.free(inc);
    expect(inc.len == 1).toBe(true);
    expect(std.mem.eql(u8, inc[0].key, "foo")).toBe(true);

    const exc = try excludeKeysByPredicate(bool, alloc, &obj, isTrueVal);
    defer alloc.free(exc);
    expect(exc.len == 1).toBe(true);
    expect(std.mem.eql(u8, exc[0].key, "bar")).toBe(true);

    const strs: [2]StringEntry = [
        StringEntry { key: "alpha", value: "a" },
        StringEntry { key: "beta", value: "b" },
    ];
    const inc_a = try includeKeysByPredicate([]const u8, alloc, &strs, startsWithA);
    defer alloc.free(inc_a);
    expect(inc_a.len == 1).toBe(true);
    expect(std.mem.eql(u8, inc_a[0].key, "alpha")).toBe(true);
});
