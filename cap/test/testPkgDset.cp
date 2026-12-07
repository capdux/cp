// Tests for dset (npm/dset@3.1.4)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Value,
    dset,
    dsetKeys,
    dsetMerge,
    dsetMergeKeys,
    merge,
    isUnsafeKey,
    isArrayIndexKey,
} from "dset";

test("dset: nested object and array creation via dot path and key slice", () => {
    const alloc = std.testing.allocator;
    let root = Value.initObject();
    defer root.deinit(alloc);

    try dset(alloc, &root, "a.b.c", Value.initInt(42));
    const a = root.get("a").?;
    const b = a.get("b").?;
    const c = b.get("c").?;
    expect(c.int_val == 42).toBe(true);

    // Numeric segment creates an array automatically
    try dset(alloc, &root, "items.0.name", try Value.initString(alloc, "alpha"));
    try dset(alloc, &root, "items.2.name", try Value.initString(alloc, "gamma"));
    const items = root.get("items").?;
    expect(items.array_val.items.len == 3).toBe(true);
    expect(std.mem.eql(u8, items.at(0).?.get("name").?.str_val, "alpha")).toBe(true);
    expect(items.at(1).?.* == .null_val).toBe(true);
    expect(std.mem.eql(u8, items.at(2).?.get("name").?.str_val, "gamma")).toBe(true);

    // Explicit key slice with dots inside key name
    const segs: [2][]const u8 = ["x.y", "z"];
    try dsetKeys(alloc, &root, &segs, Value.initBool(true));
    expect(root.get("x.y").?.get("z").?.bool_val).toBe(true);
});

test("dset: prototype pollution guard and dsetMerge", () => {
    const alloc = std.testing.allocator;
    expect(isUnsafeKey("__proto__")).toBe(true);
    expect(isUnsafeKey("constructor")).toBe(true);
    expect(isUnsafeKey("prototype")).toBe(true);
    expect(isUnsafeKey("safe")).toBe(false);
    expect(isArrayIndexKey("0")).toBe(true);
    expect(isArrayIndexKey("12")).toBe(true);
    expect(isArrayIndexKey("1.5")).toBe(false);
    expect(isArrayIndexKey("foo")).toBe(false);

    let root = Value.initObject();
    defer root.deinit(alloc);

    try dset(alloc, &root, "__proto__.polluted", Value.initBool(true));
    try dset(alloc, &root, "a.constructor.bad", Value.initInt(1));
    try dset(alloc, &root, "a.prototype.bad", Value.initInt(2));
    expect(root.get("__proto__") == null).toBe(true);

    // dsetMerge preserves sibling keys
    let obj1 = Value.initObject();
    try dset(alloc, &obj1, "x", Value.initInt(1));
    try dsetMerge(alloc, &root, "cfg", obj1);

    let obj2 = Value.initObject();
    try dset(alloc, &obj2, "y", Value.initInt(2));
    const keys: [1][]const u8 = ["cfg"];
    try dsetMergeKeys(alloc, &root, &keys, obj2);

    const cfg = root.get("cfg").?;
    expect(cfg.get("x").?.int_val == 1).toBe(true);
    expect(cfg.get("y").?.int_val == 2).toBe(true);

    // Direct merge of primitives overwrites
    let m = try merge(alloc, Value.initInt(10), Value.initInt(20));
    defer m.deinit(alloc);
    expect(m.int_val == 20).toBe(true);
});
