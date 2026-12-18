// Unit tests for packages/json-stringify-safe (1:1 port of npm json-stringify-safe@5.0.1)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    Serializer,
    getSerialize,
    stringify,
} from "../../packages/json-stringify-safe/src/index.cp";

fn customCycle(
    alloc: std.mem.Allocator,
    _: *const anyopaque,
    key: []const u8,
    _: *const anyopaque,
): std.mem.Allocator.Error![]u8 {
    return if (std.mem.eql(u8, key, "a")) alloc.dupe(u8, "1") else alloc.dupe(u8, "2");
}

test("1. json-stringify-safe — getSerialize root cycle, nested cycle, and DAG non-cycle", () => {
    const alloc = std.heap.page_allocator;
    let root: u8 = 0;
    let children: u8 = 1;
    let bob: u8 = 2;
    let eve: u8 = 3;
    let shared: u8 = 4;

    let ser = getSerialize(null);
    defer ser.deinit(alloc);

    // Push root
    expect((ser.next(alloc, &root, "", &root)?) == null).toBe(true);
    // Root self-reference -> "[Circular ~]"
    const c_root = (ser.next(alloc, &root, "self", &root)?) ?? unreachable;
    defer alloc.free(c_root);
    expect(std.mem.eql(u8, c_root, "[Circular ~]")).toBe(true);

    // Nested path: root -> children -> 0 (bob) -> self (bob) => "[Circular ~.children.0]"
    expect((ser.next(alloc, &root, "children", &children)?) == null).toBe(true);
    expect((ser.next(alloc, &children, "0", &bob)?) == null).toBe(true);
    const c_bob = (ser.next(alloc, &bob, "self", &bob)?) ?? unreachable;
    defer alloc.free(c_bob);
    expect(std.mem.eql(u8, c_bob, "[Circular ~.children.0]")).toBe(true);

    // Sibling branch: root -> children -> 1 (eve) -> self (eve) => "[Circular ~.children.1]"
    expect((ser.next(alloc, &children, "1", &eve)?) == null).toBe(true);
    const c_eve = (ser.next(alloc, &eve, "self", &eve)?) ?? unreachable;
    defer alloc.free(c_eve);
    expect(std.mem.eql(u8, c_eve, "[Circular ~.children.1]")).toBe(true);

    // Shared non-circular DAG reference under sibling keys must NOT be flagged circular
    expect((ser.next(alloc, &root, "s1", &shared)?) == null).toBe(true);
    expect((ser.next(alloc, &root, "s2", &shared)?) == null).toBe(true);
});

test("2. json-stringify-safe — custom cycleReplacer & std.json.Value stringify", () => {
    const alloc = std.heap.page_allocator;
    let obj: u8 = 0;

    let ser = getSerialize(customCycle);
    defer ser.deinit(alloc);
    expect((ser.next(alloc, &obj, "", &obj)?) == null).toBe(true);
    const ca = (ser.next(alloc, &obj, "a", &obj)?) ?? unreachable;
    defer alloc.free(ca);
    expect(std.mem.eql(u8, ca, "1")).toBe(true);
    const cb = (ser.next(alloc, &obj, "b", &obj)?) ?? unreachable;
    defer alloc.free(cb);
    expect(std.mem.eql(u8, cb, "2")).toBe(true);

    let map: std.json.ObjectMap = .empty;
    defer map.deinit(alloc);
    map.put(alloc, "name", std.json.Value{ .string = "Alice" })?;
    map.put(alloc, "self", std.json.Value{ .string = "[Circular ~]" })?;
    const out = stringify(alloc, std.json.Value{ .object = map }, .minified)?;
    defer alloc.free(out);
    expect(std.mem.eql(u8, out, "{\"name\":\"Alice\",\"self\":\"[Circular ~]\"}")).toBe(true);
});
