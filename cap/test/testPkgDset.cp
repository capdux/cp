// Tests for dset (npm/dset@3.1.4)
const std = @import("std");
import { test, expect } from "cap:test";
import { dset, dsetParts } from "dset";

test("dset: nested object & array assignment with prototype-pollution guard", () => {
    let arena = std.heap.ArenaAllocator.init(std.testing.allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    let root = std.json.Value { .object = std.json.ObjectMap.init(alloc) };
    try dset(alloc, &root, "a.b.c", std.json.Value { .integer = 42 });
    const a = root.object.get("a").?;
    const b = a.object.get("b").?;
    expect(b.object.get("c").?.integer).toBe(42);

    try dset(alloc, &root, "arr.1", std.json.Value { .string = "hi" });
    const arr = root.object.get("arr").?.array;
    expect(arr.items.len).toBe(2);
    expect(std.mem.eql(u8, arr.items[1].string, "hi")).toBe(true);

    // Prototype pollution guard
    try dset(alloc, &root, "__proto__.polluted", std.json.Value { .bool = true });
    expect(root.object.get("__proto__") == null).toBe(true);

    const ks: [2][]const u8 = ["x", "y"];
    try dsetParts(alloc, &root, &ks, std.json.Value { .bool = true });
    expect(root.object.get("x").?.object.get("y").?.bool).toBe(true);
});
