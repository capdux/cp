// Tests for traverse (npm/traverse@0.6.14)
const std = @import("std");
import { test, expect } from "cap:test";
import { JsonParser } from "cap:json";
import {
    Value,
    WalkContext,
    Traverse,
    traverse,
    isIndex,
    countBelow,
} from "traverse";

fn doubleNumbersCb(ctx: *WalkContext, raw: *anyopaque) {
    * = raw;
    if (ctx.node.tag == .Number) {
        const replacement = Value.makeNumber(ctx.allocator, ctx.node.num_val * 2.0) catch return;
        ctx.update(replacement, false) catch return;
    }
}

fn removeNegativesCb(ctx: *WalkContext, raw: *anyopaque) {
    * = raw;
    if (ctx.node.tag == .Number && ctx.node.num_val < 0.0) {
        ctx.remove(true) catch return;
    }
}

test("traverse: get, has, set, paths, nodes, and clone", () => {
    const alloc = std.testing.allocator;
    const raw_json = "{\"a\":{\"b\":10},\"arr\":[1,2,3]}";
    let parser = JsonParser.init(alloc, raw_json);
    const jv = try parser.parseValue();
    defer jv.deinit(alloc);

    const root = try Value.fromJson(alloc, jv);
    defer root.deinitTree(alloc);

    let t = traverse(root);
    const p_ab: [2][]const u8 = ["a", "b"];
    expect(t.has(&p_ab)).toBe(true);
    const ab = t.get(&p_ab).?;
    expect(ab.num_val).toBe(10.0);

    const p_new: [3][]const u8 = ["x", "y", "z"];
    const z_val = try Value.makeNumber(alloc, 42.0);
    * = try t.set(alloc, &p_new, z_val);
    expect(t.has(&p_new)).toBe(true);
    expect(t.get(&p_new).?.num_val).toBe(42.0);

    let all_nodes = try t.nodes(alloc);
    defer all_nodes.deinit(alloc);
    expect(all_nodes.items.len >= 9).toBe(true);

    let all_paths = try t.paths(alloc);
    defer {
        for (p of all_paths.items) {
            for (s of p) alloc.free(s);
            alloc.free(p);
        }
        all_paths.deinit(alloc);
    }
    expect(all_paths.items.len == all_nodes.items.len).toBe(true);

    const cloned = try t.clone(alloc);
    defer cloned.deinitTree(alloc);
    let tc = traverse(cloned);
    expect(tc.get(&p_new).?.num_val).toBe(42.0);
});

test("traverse: immutable map and array remove with index shifting", () => {
    const alloc = std.testing.allocator;
    const arr = try Value.makeArray(alloc);
    defer arr.deinitTree(alloc);
    try arr.push(alloc, try Value.makeNumber(alloc, 1.0));
    try arr.push(alloc, try Value.makeNumber(alloc, -5.0));
    try arr.push(alloc, try Value.makeNumber(alloc, 3.0));
    try arr.push(alloc, try Value.makeNumber(alloc, -2.0));
    try arr.push(alloc, try Value.makeNumber(alloc, 4.0));

    let dummy: u8 = 0;
    let t = traverse(arr);
    const doubled = try t.map(alloc, doubleNumbersCb, &dummy);
    defer doubled.deinitTree(alloc);

    // Original unchanged by map
    expect(arr.arr.items[0].num_val).toBe(1.0);
    expect(doubled.arr.items[0].num_val).toBe(2.0);
    expect(doubled.arr.items[2].num_val).toBe(6.0);

    // In-place remove of negative elements with index shifting
    * = try t.forEach(alloc, removeNegativesCb, &dummy);
    expect(arr.arr.items.len).toBe(3);
    expect(arr.arr.items[0].num_val).toBe(1.0);
    expect(arr.arr.items[1].num_val).toBe(3.0);
    expect(arr.arr.items[2].num_val).toBe(4.0);

    expect(isIndex("0")).toBe(true);
    expect(isIndex("01")).toBe(false);
    const asc: [3]usize = [1, 3, 5];
    expect(countBelow(&asc, 4)).toBe(2);
});
