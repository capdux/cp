// Tests for functional-red-black-tree (npm functional-red-black-tree@1.0.1 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    RED,
    BLACK,
    RBTreeError,
    defaultCompare,
    defaultCompareStrings,
    RBNode,
    RedBlackTree,
    RedBlackTreeIterator,
    createRBTree,
} from "../../packages/functional-red-black-tree/src/index.cp";

struct VisitAcc {
    pub sum: i64,
    pub count: usize,
}

fn sumVisitor(ctx: *anyopaque?, k: i64, v: i64) -> bool {
    if (ctx != null) {
        let acc: *VisitAcc = unsafe { @ptrCast(@alignCast(ctx.?)) };
        acc.sum += k * 10 + v;
        acc.count += 1;
    }
    return false;
}

test("functional-red-black-tree persistence, insert, get, keys, values, and length", () => {
    let arena = std.heap.ArenaAllocator.init(std.testing.allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    let t0 = createRBTree(i64, i64, alloc, null);
    expect(t0.length() == 0);
    expect(t0.get(1) == null);

    let t1 = try t0.insert(5, 50);
    let t2 = try t1.insert(2, 20);
    let t3 = try t2.insert(8, 80);
    let t4 = try t3.insert(1, 10);
    let t5 = try t4.insert(3, 30);
    let t6 = try t5.insert(7, 70);
    let t7 = try t6.insert(9, 90);

    // Persistence: earlier versions remain untouched
    expect(t0.length() == 0);
    expect(t1.length() == 1);
    expect(t7.length() == 7);
    expect(t7.get(5).? == 50);
    expect(t7.get(1).? == 10);
    expect(t7.get(9).? == 90);
    expect(t7.get(42) == null);

    const ks = try t7.keys(std.testing.allocator);
    defer std.testing.allocator.free(ks);
    expect(ks.len == 7);
    expect(ks[0] == 1 and ks[1] == 2 and ks[2] == 3 and ks[3] == 5 and ks[4] == 7 and ks[5] == 8 and ks[6] == 9);

    const vs = try t7.values(std.testing.allocator);
    defer std.testing.allocator.free(vs);
    expect(vs.len == 7);
    expect(vs[0] == 10 and vs[6] == 90);
});

test("functional-red-black-tree iterators: begin, end, at, ge, gt, lt, le, find, next, prev, update", () => {
    let arena = std.heap.ArenaAllocator.init(std.testing.allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    let t = createRBTree(i64, i64, alloc, null);
    let i: i64 = 0;
    while (i < 10) {
        t = try t.insert(i * 2, i * 20);
        i += 1;
    }
    expect(t.length() == 10);

    let it = try t.begin(std.testing.allocator);
    defer it.deinit();
    expect(it.valid());
    expect(it.key().? == 0);
    expect(it.index() == 0);
    expect(it.hasNext());
    expect(!it.hasPrev());

    try it.next();
    expect(it.key().? == 2);
    expect(it.index() == 1);
    expect(it.hasPrev());

    try it.prev();
    expect(it.key().? == 0);

    let it_end = try t.end(std.testing.allocator);
    defer it_end.deinit();
    expect(it_end.key().? == 18);
    expect(it_end.index() == 9);
    expect(!it_end.hasNext());

    let it_at = try t.at(std.testing.allocator, 4);
    defer it_at.deinit();
    expect(it_at.key().? == 8);
    expect(it_at.index() == 4);

    let it_ge = try t.ge(std.testing.allocator, 5);
    defer it_ge.deinit();
    expect(it_ge.key().? == 6);

    let it_gt = try t.gt(std.testing.allocator, 6);
    defer it_gt.deinit();
    expect(it_gt.key().? == 8);

    let it_lt = try t.lt(std.testing.allocator, 6);
    defer it_lt.deinit();
    expect(it_lt.key().? == 4);

    let it_le = try t.le(std.testing.allocator, 6);
    defer it_le.deinit();
    expect(it_le.key().? == 6);

    let it_find = try t.find(std.testing.allocator, 10);
    defer it_find.deinit();
    expect(it_find.valid() and it_find.value().? == 100);

    const t_updated = try it_find.update(999);
    expect(t.get(10).? == 100);
    expect(t_updated.get(10).? == 999);
});

test("functional-red-black-tree remove and forEach / forEachRange", () => {
    let arena = std.heap.ArenaAllocator.init(std.testing.allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    let t = createRBTree(i64, i64, alloc, null);
    let i: i64 = 1;
    while (i <= 20) {
        t = try t.insert(i, i);
        i += 1;
    }
    expect(t.length() == 20);

    let acc = VisitAcc{ .sum = 0, .count = 0 };
    * = t.forEachRange(&acc, &sumVisitor, 5, 10);
    expect(acc.count == 5);

    // Remove half the elements, exercising red leaf, single child, internal swap, and double-black fixup
    let r = t;
    let k: i64 = 1;
    while (k <= 20) {
        if (@mod(k, 2) == 0) {
            r = try r.remove(k);
        }
        k += 1;
    }
    expect(t.length() == 20);
    expect(r.length() == 10);
    expect(r.get(2) == null);
    expect(r.get(3).? == 3);
    expect(r.get(19).? == 19);
});

test("functional-red-black-tree with string keys", () => {
    let arena = std.heap.ArenaAllocator.init(std.testing.allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    let t = createRBTree([]const u8, i32, alloc, &defaultCompareStrings);
    t = try t.insert("banana", 2);
    t = try t.insert("apple", 1);
    t = try t.insert("cherry", 3);
    expect(t.length() == 3);
    expect(t.get("apple").? == 1);
    expect(t.get("cherry").? == 3);
});
