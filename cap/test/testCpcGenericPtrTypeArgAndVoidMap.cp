// Regression test for cpc generic pointer type arguments (*T / *const T) and void-value Zig HashMaps ({})
const std = @import("std");
import { test, expect_eq } from "cap:test";
import { JmesValue } from "cap:jmespath";

struct Node {
    pub val: i32 = 0;
}

fn mutate(x: *i32) {
    x.* += 10;
}

fn takeVoid(v: void): i32 {
    * = v;
    return 99;
}

test("generic container pointer type arguments (*T / *const T)", () => {
    const alloc = std.testing.allocator;

    // Local value class pointer in ArrayListUnmanaged
    let list = std.ArrayListUnmanaged(*Node).empty;
    defer list.deinit(alloc);
    let n = Node { val: 42 };
    list.append(alloc, *n)?;
    expect_eq(list.items.len, 1);
    expect_eq(list.items[0].val, 42);

    // Imported type pointer in ArrayListUnmanaged (globals-registered type)
    let jlist = std.ArrayListUnmanaged(*JmesValue).empty;
    defer jlist.deinit(alloc);
    expect_eq(jlist.items.len, 0);

    // Const pointer type arg and pointer-keyed void map
    let clist = std.ArrayListUnmanaged(*const Node).empty;
    defer clist.deinit(alloc);
    clist.append(alloc, &n)?;
    expect_eq(clist.items[0].val, 42);

    let ptrSet = std.AutoHashMapUnmanaged(*Node, void).empty;
    defer ptrSet.deinit(alloc);
    ptrSet.put(alloc, *n, {})?;
    try std.testing.expect(ptrSet.contains(*n));

    // Local const pointer type alias
    const NodePtr = *Node;
    let plist = std.ArrayListUnmanaged(NodePtr).empty;
    defer plist.deinit(alloc);
    plist.append(alloc, *n)?;
    expect_eq(plist.items[0].val, 42);
});

test("void-value Zig HashMap put with {} literal", () => {
    const alloc = std.testing.allocator;

    let seen = std.AutoHashMapUnmanaged(usize, void).empty;
    defer seen.deinit(alloc);
    seen.put(alloc, 42, {})?;
    try std.testing.expect(seen.contains(42));
    try std.testing.expect(!seen.contains(7));

    let strSeen = std.StringHashMapUnmanaged(void).empty;
    defer strSeen.deinit(alloc);
    strSeen.put(alloc, "alpha", {})?;
    try std.testing.expect(strSeen.contains("alpha"));

    let managed = std.AutoHashMap(usize, void).init(alloc);
    defer managed.deinit();
    managed.put(7, {})?;
    try std.testing.expect(managed.contains(7));

    // Direct void parameter call
    expect_eq(takeVoid({}), 99);
});

test("non-regression: empty struct literal and mutable borrow", () => {
    const s: Node = {};
    expect_eq(s.val, 0);

    let val: i32 = 5;
    mutate(*val);
    expect_eq(val, 15);
});
