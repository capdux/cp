// cap/test/testPkgAppendField.cp — Tests for append-field package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    StepType,
    PathStep,
    deinitValue,
    parsePath,
    setValue,
    appendField,
} from "append-field";

fn strEq(a: []const u8, b: []const u8): bool {
    return std.mem.eql(u8, a, b);
}

test("append-field: parsePath handles simple, nested, indexed, append, and malformed keys", () => {
    const alloc = std.heap.page_allocator;

    const s1 = try parsePath(alloc, "foo[bar][0]");
    defer alloc.free(s1);
    expect(s1.len == 3).toBe(true);
    expect(strEq(s1[0].key, "foo")).toBe(true);
    expect(s1[0].next_type.? == StepType.object).toBe(true);
    expect(strEq(s1[1].key, "bar")).toBe(true);
    expect(s1[1].next_type.? == StepType.array).toBe(true);
    expect(s1[2].step_type == StepType.array).toBe(true);
    expect(s1[2].index == 0).toBe(true);
    expect(s1[2].last).toBe(true);

    const s2 = try parsePath(alloc, "items[]");
    defer alloc.free(s2);
    expect(s2.len == 1).toBe(true);
    expect(strEq(s2[0].key, "items")).toBe(true);
    expect(s2[0].append).toBe(true);
    expect(s2[0].last).toBe(true);

    const s3 = try parsePath(alloc, "[broken");
    defer alloc.free(s3);
    expect(s3.len == 1).toBe(true);
    expect(strEq(s3[0].key, "[broken")).toBe(true);
    expect(s3[0].last).toBe(true);

    const s4 = try parsePath(alloc, "a[][b]");
    defer alloc.free(s4);
    expect(s4.len == 1).toBe(true);
    expect(strEq(s4[0].key, "a[][b]")).toBe(true);
});

test("append-field: appendField scalar, duplicate promotion, nested objects and arrays", () => {
    const alloc = std.heap.page_allocator;
    let store = std.json.Value{ .object = std.json.ObjectMap.init(alloc) };
    defer deinitValue(alloc, &store);

    try appendField(alloc, &store, "name", "alice");
    const name_val = store.object.getPtr("name").?;
    expect(name_val.* == .string).toBe(true);
    expect(strEq(name_val.string, "alice")).toBe(true);

    // Duplicate scalar promotes to array
    try appendField(alloc, &store, "name", "bob");
    const name_arr = store.object.getPtr("name").?;
    expect(name_arr.* == .array).toBe(true);
    expect(name_arr.array.items.len == 2).toBe(true);
    expect(strEq(name_arr.array.items[0].string, "alice")).toBe(true);
    expect(strEq(name_arr.array.items[1].string, "bob")).toBe(true);

    // Append syntax `tags[]`
    try appendField(alloc, &store, "tags[]", "cp");
    try appendField(alloc, &store, "tags[]", "zig");
    const tags = store.object.getPtr("tags").?;
    expect(tags.array.items.len == 2).toBe(true);
    expect(strEq(tags.array.items[0].string, "cp")).toBe(true);
    expect(strEq(tags.array.items[1].string, "zig")).toBe(true);

    // Nested object and array index
    try appendField(alloc, &store, "user[scores][1]", "42");
    const user = store.object.getPtr("user").?;
    const scores = user.object.getPtr("scores").?;
    expect(scores.array.items.len == 2).toBe(true);
    expect(scores.array.items[0] == .null).toBe(true);
    expect(strEq(scores.array.items[1].string, "42")).toBe(true);
});

test("append-field: scalar-to-object and array-to-object coercion", () => {
    const alloc = std.heap.page_allocator;
    let store = std.json.Value{ .object = std.json.ObjectMap.init(alloc) };
    defer deinitValue(alloc, &store);

    // Scalar coerced to object with "" key
    try appendField(alloc, &store, "a", "root");
    try appendField(alloc, &store, "a[b]", "child");
    const a_obj = store.object.getPtr("a").?;
    expect(a_obj.* == .object).toBe(true);
    expect(strEq(a_obj.object.getPtr("").?.string, "root")).toBe(true);
    expect(strEq(a_obj.object.getPtr("b").?.string, "child")).toBe(true);

    // Array coerced to object when accessed with non-digit key
    try appendField(alloc, &store, "mix[0]", "zero");
    try appendField(alloc, &store, "mix[key]", "val");
    const mix_obj = store.object.getPtr("mix").?;
    expect(mix_obj.* == .object).toBe(true);
    expect(strEq(mix_obj.object.getPtr("0").?.string, "zero")).toBe(true);
    expect(strEq(mix_obj.object.getPtr("key").?.string, "val")).toBe(true);
});
