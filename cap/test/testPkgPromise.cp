import {
    PromiseError,
    PromiseState,
    PromiseValue,
    SettledStatus,
    HandlerOutcome,
    PromisePool,
    RejectionTrackingOptions,
    all,
    allSettled,
    race,
    promiseAny,
    NodeCallback,
    nodeify,
    NodeAsync,
    denodeify,
} from "../../packages/promise/src/index.cp";
const std = @import("std");

fn doubleInt(ctx: (*anyopaque)?, v: PromiseValue): HandlerOutcome {
    * = ctx;
    return HandlerOutcome.ok(PromiseValue.okInt((v.asInt() ?? 0) * 2));
}

fn failHandler(ctx: (*anyopaque)?, v: PromiseValue): HandlerOutcome {
    * = ctx;
    * = v;
    return HandlerOutcome.fail("TypeError: boom");
}

fn recoverHandler(ctx: (*anyopaque)?, v: PromiseValue): HandlerOutcome {
    * = ctx;
    * = v;
    return HandlerOutcome.ok(PromiseValue.okInt(99));
}

fn bumpCounter(ctx: (*anyopaque)?) {
    let ptr: *usize = unsafe { @ptrCast(@alignCast(ctx.?)) };
    ptr.* += 1;
}

fn recordNodeCb(ctx: (*anyopaque)?, err: string?, val: PromiseValue) {
    let ptr: *i64 = unsafe { @ptrCast(@alignCast(ctx.?)) };
    if (err == null) {
        ptr.* = val.asInt() ?? -1;
    } else {
        ptr.* = -999;
    }
}

fn main(): !void {
    const alloc = std.heap.page_allocator;
    let pool = PromisePool.init(alloc);
    defer pool.deinit();

    // 1. Core resolve, then chaining, async microtask flush, synchronous inspection
    const p0 = try pool.resolveValue(PromiseValue.okInt(21));
    const p1 = try pool.then(p0, &doubleInt, null, null);
    try std.testing.expect(pool.isPending(p1));
    * = pool.flush();
    try std.testing.expect(pool.isFulfilled(p1));
    const v1 = try pool.getValue(p1);
    try std.testing.expectEqual(@as(i64?, 42), v1.asInt());

    // 2. Self-resolution rejection & catchError recovery + finallyHook
    const self_p = try pool.create();
    try pool.resolve(self_p, PromiseValue{ .promise_id = self_p });
    try std.testing.expect(pool.isRejected(self_p));

    const p2 = try pool.then(p1, &failHandler, null, null);
    const p3 = try pool.catchError(p2, &recoverHandler, null);
    let finally_hits: usize = 0;
    const p4 = try pool.finallyHook(p3, &bumpCounter, &finally_hits);
    * = pool.flush();
    try std.testing.expectEqual(@as(usize, 1), finally_hits);
    const v4 = try pool.getValue(p4);
    try std.testing.expectEqual(@as(i64?, 99), v4.asInt());

    // 3. ES6 combinators: all, allSettled, race, any
    const a = try pool.resolveValue(PromiseValue.okInt(10));
    const b = try pool.resolveValue(PromiseValue.okInt(20));
    const r = try pool.rejectReason(PromiseValue.errStr("nope"));

    const ids_ok: [2]usize = [a, b];
    const all_ok = try all(&pool, &ids_ok);
    const all_val = try pool.getValue(all_ok);
    const vals = all_val.asList().?;
    try std.testing.expectEqual(@as(usize, 2), vals.len);
    try std.testing.expectEqual(@as(i64?, 10), vals[0].asInt());
    try std.testing.expectEqual(@as(i64?, 20), vals[1].asInt());

    const ids_mix: [2]usize = [r, b];
    const all_fail = try all(&pool, &ids_mix);
    try std.testing.expect(pool.isRejected(all_fail));

    const settled = try allSettled(&pool, alloc, &ids_mix);
    defer alloc.free(settled);
    try std.testing.expectEqual(SettledStatus.rejected, settled[0].status);
    try std.testing.expectEqual(SettledStatus.fulfilled, settled[1].status);

    const raced = try race(&pool, &ids_mix);
    try std.testing.expect(pool.isRejected(raced));

    const any_ok = try promiseAny(&pool, &ids_mix);
    const any_val = try pool.getValue(any_ok);
    try std.testing.expectEqual(@as(i64?, 20), any_val.asInt());

    const ids_rej: [1]usize = [r];
    const any_fail = try promiseAny(&pool, &ids_rej);
    try std.testing.expect(pool.isRejected(any_fail));

    // 4. Node extensions: nodeify & denodeify
    let cb_out: i64 = 0;
    try nodeify(&pool, b, NodeCallback{ .func = &recordNodeCb, .ctx = &cb_out });
    try std.testing.expectEqual(@as(i64, 20), cb_out);
    const den = try denodeify(&pool, NodeAsync{ .func = &doubleInt }, PromiseValue.okInt(7));
    const den_val = try pool.getValue(den);
    try std.testing.expectEqual(@as(i64?, 14), den_val.asInt());

    // 5. Rejection tracking (whitelist 100ms timeout + late handling)
    pool.tracker.enable(RejectionTrackingOptions{ .all_rejections = false });
    pool.now_ms = 1000;
    const unh1 = try pool.rejectReason(PromiseValue.errStr("TypeError: unhandled"));
    try std.testing.expectEqual(@as(usize, 0), pool.tracker.tick(1050));
    try std.testing.expectEqual(@as(usize, 1), pool.tracker.tick(1100));
    try std.testing.expectEqual(@as(usize, 1), pool.tracker.unhandled_logged);
    * = try pool.catchError(unh1, &recoverHandler, null);
    try std.testing.expectEqual(@as(usize, 1), pool.tracker.late_handled);
}
