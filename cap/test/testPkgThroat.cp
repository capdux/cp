// Tests for throat (npm/throat@6.0.2)
const std = @import("std");
import { test, expect } from "cap:test";
import { Throat, BoundThroat, BlockQueue, Delayed, throat, throatBound } from "throat";

struct LogCtx {
    buf: *[16]u32,
    len: *usize,
    val: u32,
}

fn recordTask(raw: (*anyopaque)?) {
    if (ptr := raw) {
        let ctx: *LogCtx = unsafe { @ptrCast(@alignCast(ptr)) };
        ctx.buf[ctx.len.*] = ctx.val;
        ctx.len.* += 1;
    }
}

test("throat: bounded concurrency and FIFO release ordering", () => {
    const alloc = std.testing.allocator;
    let t = try throat(alloc, 2);
    defer t.deinit();

    let order: [16]u32 = std.mem.zeroes([16]u32);
    let count: usize = 0;
    let c1 = LogCtx { buf: &order, len: &count, val: 1 };
    let c2 = LogCtx { buf: &order, len: &count, val: 2 };
    let c3 = LogCtx { buf: &order, len: &count, val: 3 };
    let c4 = LogCtx { buf: &order, len: &count, val: 4 };

    expect(try t.submit(&recordTask, &c1)).toBe(true);
    expect(try t.submit(&recordTask, &c2)).toBe(true);
    expect(try t.submit(&recordTask, &c3)).toBe(false);
    expect(try t.submit(&recordTask, &c4)).toBe(false);

    expect(t.activeCount() == 2).toBe(true);
    expect(t.pendingCount() == 2).toBe(true);
    expect(t.availableSlots() == 0).toBe(true);
    expect(count == 2).toBe(true);

    expect(t.release()).toBe(true);
    expect(count == 3).toBe(true);
    expect(order[2] == 3).toBe(true);
    expect(t.pendingCount() == 1).toBe(true);

    expect(t.release()).toBe(true);
    expect(count == 4).toBe(true);
    expect(order[3] == 4).toBe(true);
    expect(t.pendingCount() == 0).toBe(true);

    expect(t.release()).toBe(false);
    expect(t.release()).toBe(false);
    expect(t.activeCount() == 0).toBe(true);
    expect(t.availableSlots() == 2).toBe(true);
    expect(t.completedCount() == 4).toBe(true);
});

test("throat: early-bound throatBound & multi-block FIFO queue (>64 items)", () => {
    const alloc = std.testing.allocator;
    let q = try BlockQueue.init(alloc);
    defer q.deinit();

    for (i of 0..150) {
        try q.push(Delayed { id: @intCast(i), task: &recordTask, ctx: null });
    }
    expect(q.len() == 150).toBe(true);
    for (i of 0..150) {
        const d = q.shift().?;
        expect(d.id == @as(u64, @intCast(i))).toBe(true);
    }
    expect(q.shift() == null).toBe(true);

    let bt = try throatBound(alloc, 1, &recordTask);
    defer bt.deinit();
    let order: [16]u32 = std.mem.zeroes([16]u32);
    let count: usize = 0;
    let c1 = LogCtx { buf: &order, len: &count, val: 10 };
    let c2 = LogCtx { buf: &order, len: &count, val: 20 };
    expect(try bt.call(&c1)).toBe(true);
    expect(try bt.call(&c2)).toBe(false);
    expect(bt.release()).toBe(true);
    expect(count == 2 && order[0] == 10 && order[1] == 20).toBe(true);
});
