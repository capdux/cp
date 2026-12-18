// cap/test/testPkgEgoTree.cp — Comprehensive tests for ego-tree package
const std = @import("std");
import { test, expect } from "cap:test";
import { Tree, NodeId, NodeRef, NodeMut } from "ego-tree";

fn doubleI32(x: i32): i32 {
    return x * 2;
}

fn descI32(a: NodeRef(i32), b: NodeRef(i32)): std.math.Order {
    return std.math.order(b.value(), a.value());
}

fn negKey(n: NodeRef(i32)): i32 {
    return -n.value();
}

fn addTen(ctx: *i32, n: *NodeMut(i32)) {
    n.valuePtr().* += ctx.*;
}

test("ego-tree: tree construction, axes, siblings, detach, and reparent", () => {
    const alloc = std.heap.page_allocator;
    let tree = try Tree(i32).new(alloc, 1);
    defer tree.deinit(alloc);

    let root = tree.rootMut();
    let c2 = try root.append(alloc, 2);
    let c3 = try root.append(alloc, 3);
    * = try c3.append(alloc, 4);
    * = try c3.append(alloc, 5);
    * = try root.prepend(alloc, 0);

    // Children of root should be [0, 2, 3]
    let children_it = tree.root().children();
    expect(children_it.next().?.value()).toBe(0);
    expect(children_it.next().?.value()).toBe(2);
    expect(children_it.next().?.value()).toBe(3);
    expect(children_it.next() == null).toBe(true);

    // Double-ended children iteration
    let rev_it = tree.root().children();
    expect(rev_it.nextBack().?.value()).toBe(3);
    expect(rev_it.nextBack().?.value()).toBe(2);
    expect(rev_it.nextBack().?.value()).toBe(0);
    expect(rev_it.nextBack() == null).toBe(true);

    // insertBefore / insertAfter on c2
    * = try c2.insertBefore(alloc, 10);
    * = try c2.insertAfter(alloc, 20);
    expect(tree.get(c2.id()).?.prevSibling().?.value()).toBe(10);
    expect(tree.get(c2.id()).?.nextSibling().?.value()).toBe(20);

    // Reparent children of c3 onto c2
    c2.reparentFromIdAppend(c3.id());
    expect(tree.get(c3.id()).?.hasChildren()).toBe(false);
    expect(tree.get(c2.id()).?.firstChild().?.value()).toBe(4);
    expect(tree.get(c2.id()).?.lastChild().?.value()).toBe(5);

    // Detach c3
    c3.detach();
    expect(tree.get(c3.id()).?.parent() == null).toBe(true);
});

test("ego-tree: descendants, traverse, cloneSubtree, extendTree, map, and forEachDescendant", () => {
    const alloc = std.heap.page_allocator;
    let t1 = try Tree(i32).new(alloc, 1);
    defer t1.deinit(alloc);
    let r1 = t1.rootMut();
    let n2 = try r1.append(alloc, 2);
    * = try n2.append(alloc, 3);

    // Descendants pre-order: [1, 2, 3]
    let desc = t1.root().descendants();
    expect(desc.next().?.value()).toBe(1);
    expect(desc.next().?.value()).toBe(2);
    expect(desc.next().?.value()).toBe(3);
    expect(desc.next() == null).toBe(true);

    // Clone subtree of n2 and append to root
    let cloned = try n2.cloneSubtree(alloc);
    * = r1.appendId(cloned.id());
    expect(t1.root().lastChild().?.value()).toBe(2);
    expect(t1.root().lastChild().?.firstChild().?.value()).toBe(3);

    // Extend with another tree
    let sub = try Tree(i32).new(alloc, 90);
    defer sub.deinit(alloc);
    let sub_root = sub.rootMut();
    * = try sub_root.append(alloc, 91);
    * = try r1.appendSubtree(alloc, &sub);
    expect(t1.root().lastChild().?.value()).toBe(90);
    expect(t1.root().lastChild().?.firstChild().?.value()).toBe(91);

    // Map values
    let doubled = try t1.map(i32, alloc, doubleI32);
    defer doubled.deinit(alloc);
    expect(doubled.root().value()).toBe(2);
    expect(doubled.root().lastChild().?.value()).toBe(180);

    // forEachDescendant mutation
    let delta: i32 = 10;
    let r_mut = doubled.rootMut();
    r_mut.forEachDescendant(&delta, addTen);
    expect(doubled.root().value()).toBe(12);
    expect(doubled.root().lastChild().?.value()).toBe(190);
});

test("ego-tree: sort, sortBy, sortByKey, display formatting, and JSON serde roundtrip", () => {
    const alloc = std.heap.page_allocator;
    let tree = try Tree(i32).new(alloc, 0);
    defer tree.deinit(alloc);
    let r = tree.rootMut();
    * = try r.append(alloc, 30);
    * = try r.append(alloc, 10);
    * = try r.append(alloc, 20);

    try r.sort(alloc);
    let it1 = tree.root().children();
    expect(it1.next().?.value()).toBe(10);
    expect(it1.next().?.value()).toBe(20);
    expect(it1.next().?.value()).toBe(30);

    try r.sortBy(alloc, descI32);
    let it2 = tree.root().children();
    expect(it2.next().?.value()).toBe(30);
    expect(it2.next().?.value()).toBe(20);
    expect(it2.next().?.value()).toBe(10);

    try r.sortByKey(alloc, i32, negKey);
    expect(tree.root().firstChild().?.value()).toBe(30);

    // Display & Debug formatting
    const disp = try tree.formatTreeAlloc(alloc);
    defer alloc.free(disp);
    expect(std.mem.indexOf(u8, disp, "├── 30\n") != null).toBe(true);
    expect(std.mem.indexOf(u8, disp, "└── 10\n") != null).toBe(true);

    const dbg = try tree.formatDebugAlloc(alloc);
    defer alloc.free(dbg);
    expect(std.mem.eql(u8, dbg, "Tree { 0 => { 30, 20, 10 } }")).toBe(true);

    // JSON serde roundtrip
    const json = try tree.toJsonAlloc(alloc);
    defer alloc.free(json);
    let parsed = try Tree(i32).fromJson(alloc, json);
    defer parsed.deinit(alloc);
    expect(parsed.root().value()).toBe(0);
    let pit = parsed.root().children();
    expect(pit.next().?.value()).toBe(30);
    expect(pit.next().?.value()).toBe(20);
    expect(pit.next().?.value()).toBe(10);
    expect(pit.next() == null).toBe(true);
});
