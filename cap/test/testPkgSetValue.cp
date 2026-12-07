// Tests for set-value (npm/set-value@4.1.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { strEq } from "cap:ascii";
import { Options, SetValueError, SplitCache, setValue, split, freeSegments } from "set-value";

test("set-value: nested object paths and escaped dots", () => {
    let arena = std.heap.ArenaAllocator.init(std.testing.allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    let root = std.json.Value{ .object = std.json.ObjectMap.init(alloc) };
    try setValue(alloc, &root, "a.b.c", std.json.Value{ .string = "hello" }, Options{});
    try setValue(alloc, &root, "a\\.b.c", std.json.Value{ .integer = 42 }, Options{});

    const a = root.object.get("a").?;
    const b = a.object.get("b").?;
    expect(strEq(b.object.get("c").?.string, "hello")).toBe(true);
    const ab = root.object.get("a.b").?;
    expect(ab.object.get("c").?.integer).toBe(42);
});

test("set-value: array creation, deletion, and merge option", () => {
    let arena = std.heap.ArenaAllocator.init(std.testing.allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    let root = std.json.Value{ .object = std.json.ObjectMap.init(alloc) };
    try setValue(alloc, &root, "items.0.name", std.json.Value{ .string = "first" }, Options{});
    try setValue(alloc, &root, "items.2.name", std.json.Value{ .string = "third" }, Options{});
    const items = root.object.get("items").?.array;
    expect(items.items.len).toBe(3);
    expect(strEq(items.items[0].object.get("name").?.string, "first")).toBe(true);
    expect(items.items[1] == .null).toBe(true);
    expect(strEq(items.items[2].object.get("name").?.string, "third")).toBe(true);

    // Delete via null (undefined)
    try setValue(alloc, &root, "items.0.name", null, Options{});
    expect(items.items[0].object.get("name") == null).toBe(true);

    // Merge plain objects
    let extra = std.json.ObjectMap.init(alloc);
    try extra.put("b", std.json.Value{ .integer = 2 });
    try setValue(alloc, &root, "cfg.a", std.json.Value{ .integer = 1 }, Options{});
    try setValue(alloc, &root, "cfg", std.json.Value{ .object = extra }, Options{ merge: true });
    const cfg = root.object.get("cfg").?.object;
    expect(cfg.get("a").?.integer).toBe(1);
    expect(cfg.get("b").?.integer).toBe(2);
});

test("set-value: prototype pollution protection, preservePaths, and SplitCache", () => {
    let arena = std.heap.ArenaAllocator.init(std.testing.allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    let root = std.json.Value{ .object = std.json.ObjectMap.init(alloc) };
    const r1 = setValue(alloc, &root, "__proto__.polluted", std.json.Value{ .bool = true }, Options{});
    expect(r1 == SetValueError.UnsafeKey).toBe(true);
    const r2 = setValue(alloc, &root, "a.constructor.b", std.json.Value{ .bool = true }, Options{});
    expect(r2 == SetValueError.UnsafeKey).toBe(true);

    // preservePaths keeps file paths with '/' intact when separator != '/'
    try setValue(alloc, &root, "foo/bar.baz", std.json.Value{ .integer = 7 }, Options{});
    expect(root.object.get("foo/bar.baz").?.integer).toBe(7);

    // Custom separator '/'
    try setValue(alloc, &root, "x/y", std.json.Value{ .integer = 9 }, Options{ separator: '/' });
    expect(root.object.get("x").?.object.get("y").?.integer).toBe(9);

    // SplitCache memoization
    let cache = SplitCache.init(std.testing.allocator);
    defer cache.deinit();
    const s1 = try cache.getOrSplit("a.0.b", Options{});
    const s2 = try cache.getOrSplit("a.0.b", Options{});
    expect(s1.len).toBe(3);
    expect(s2.len).toBe(3);
    expect(s1[1].index).toBe(0);
    cache.clear();

    const segs = try split(std.testing.allocator, "p.q", Options{});
    defer freeSegments(std.testing.allocator, segs);
    expect(segs.len).toBe(2);
});
