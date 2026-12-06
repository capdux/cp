// Tests for rope-sequence (npm rope-sequence@1.3.4 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    RopeSequence,
    GOOD_LEAF_SIZE,
} from "../../packages/rope-sequence/src/index.cp";

struct CollectCtx {
    items: *std.ArrayList(i64),
    alloc: std.mem.Allocator,
    stop_at: usize,
}

fn collectCallback(ctx: *CollectCtx, elem: i64, idx: usize): bool {
    * = idx;
    if (ctx.items.items.len >= ctx.stop_at) return false;
    ctx.items.append(ctx.alloc, elem) catch return false;
    return true;
}

fn doubleCallback(ctx: usize, elem: i64, idx: usize): i64 {
    return elem * @as(i64, @intCast(ctx)) + @as(i64, @intCast(idx));
}

test("1. rope-sequence — empty, from, append, prepend & get", () => {
    let arena = std.heap.ArenaAllocator.init(std.testing.allocator);
    defer arena.deinit();
    let alloc = arena.allocator();

    let empty_rope = RopeSequence<i64>.empty();
    expect(empty_rope.len()).toBe(0);
    expect(empty_rope.get(0) == null).toBe(true);

    let a: [3]i64 = .{ 1, 2, 3 };
    let b: [3]i64 = .{ 4, 5, 6 };
    let c: [1]i64 = .{ 0 };

    let r1 = try RopeSequence<i64>.from(alloc, a[0..]);
    let r2 = try r1.appendSlice(alloc, b[0..]);
    let r3 = try r2.prependSlice(alloc, c[0..]);

    // Persistence: r1 is unchanged
    expect(r1.len()).toBe(3);
    expect(r2.len()).toBe(6);
    expect(r3.len()).toBe(7);

    expect(r3.get(0) ?? -1).toBe(0);
    expect(r3.get(3) ?? -1).toBe(3);
    expect(r3.get(6) ?? -1).toBe(6);
    expect(r3.get(7) == null).toBe(true);
});

test("2. rope-sequence — large tree balancing (> GOOD_LEAF_SIZE), slice & flatten", () => {
    let arena = std.heap.ArenaAllocator.init(std.testing.allocator);
    defer arena.deinit();
    let alloc = arena.allocator();

    let rope = RopeSequence<i64>.empty();
    let chunk: [50]i64 = undefined;
    let batch: usize = 0;
    while (batch < 12) {
        let j: usize = 0;
        while (j < 50) {
            chunk[j] = @as(i64, @intCast(batch * 50 + j));
            j = j + 1;
        }
        rope = try rope.appendSlice(alloc, chunk[0..]);
        batch = batch + 1;
    }

    expect(rope.len()).toBe(600);
    expect(rope.getDepth() > 0).toBe(true);
    expect(GOOD_LEAF_SIZE).toBe(200);
    expect(rope.get(0) ?? -1).toBe(0);
    expect(rope.get(250) ?? -1).toBe(250);
    expect(rope.get(599) ?? -1).toBe(599);

    let sub = try rope.slice(alloc, 195, 210);
    expect(sub.len()).toBe(15);
    let flat = try sub.flatten(alloc);
    expect(flat.len).toBe(15);
    expect(flat[0]).toBe(195);
    expect(flat[14]).toBe(209);
});

test("3. rope-sequence — forEach forward, reverse, early stop & map", () => {
    let arena = std.heap.ArenaAllocator.init(std.testing.allocator);
    defer arena.deinit();
    let alloc = arena.allocator();

    let vals: [5]i64 = .{ 10, 20, 30, 40, 50 };
    let rope = try RopeSequence<i64>.from(alloc, vals[0..]);

    let fwd = std.ArrayList(i64).empty;
    let ctx_fwd = CollectCtx{ items: &fwd, alloc: alloc, stop_at: 3 };
    rope.forEach(&ctx_fwd, collectCallback, 0, 5);
    expect(fwd.items.len).toBe(3);
    expect(fwd.items[0]).toBe(10);
    expect(fwd.items[2]).toBe(30);

    let rev = std.ArrayList(i64).empty;
    let ctx_rev = CollectCtx{ items: &rev, alloc: alloc, stop_at: 10 };
    rope.forEach(&ctx_rev, collectCallback, 5, 2);
    expect(rev.items.len).toBe(3);
    expect(rev.items[0]).toBe(50);
    expect(rev.items[1]).toBe(40);
    expect(rev.items[2]).toBe(30);

    let mapped = try rope.map(i64, alloc, @as(usize, 2), doubleCallback, 1, 4);
    expect(mapped.len).toBe(3);
    expect(mapped[0]).toBe(41);
    expect(mapped[1]).toBe(62);
    expect(mapped[2]).toBe(83);
});
