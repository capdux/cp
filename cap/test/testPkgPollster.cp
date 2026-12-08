// cap/test/testPkgPollster.cp — Comprehensive tests for `pollster`
const std = @import("std");
import { expect, expect_eq } from "cap:test";
import { Poll, Signal, Waker, Context, Ready, blockOn } from "pollster";

struct ImmediateWakeFuture {
    polled: u32 = 0,
    result: i32,

    pub fn poll(*_, cx: *Context): Poll(i32) {
        _.polled += 1;
        if (_.polled == 1) {
            // Wake immediately before returning pending
            cx.waker().wakeByRef();
            return .pending;
        }
        return .{ .ready = _.result };
    }
}

struct CrossThreadFuture {
    done: std.atomic.Value(bool) = std.atomic.Value(bool).init(false),
    spawned: bool = false,
    worker: std.Thread? = null,
    value: i64,

    static fn workerFn(done: *std.atomic.Value(bool), waker: Waker) {
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            std.Thread.yield() catch {};
        }
        done.store(true, .seq_cst);
        waker.wake();
    }

    pub fn poll(*_, cx: *Context): Poll(i64) {
        if (_.done.load(.seq_cst)) {
            if (t := _.worker) {
                t.join();
                _.worker = null;
            }
            return .{ .ready = _.value };
        }
        if (!_.spawned) {
            _.spawned = true;
            const w = cx.waker().clone();
            _.worker = std.Thread.spawn(.{}, workerFn, .{ &_.done, w }) catch null;
        }
        return .pending;
    }
}

fn main(): !void {
    // 1. Poll helpers
    const p_ready: Poll(u32) = .{ .ready = 42 };
    const p_pending: Poll(u32) = .pending;
    expect(p_ready.isReady());
    expect(!p_ready.isPending());
    expect(p_pending.isPending());
    expect(!p_pending.isReady());

    // 2. Fast path: Ready future completes on speculative first poll
    let r = Ready(i32).init(123);
    const r_val = blockOn(i32, &r);
    expect_eq(r_val, 123);

    // 3. Self-waking future (slow path without blocking forever)
    let iw = ImmediateWakeFuture{ .result = 999 };
    const iw_val = blockOn(i32, &iw);
    expect_eq(iw_val, 999);
    expect_eq(iw.polled, 2);

    // 4. Cross-thread wakeup via Waker
    let ct = CrossThreadFuture{ .value = 7777 };
    const ct_val = blockOn(i64, &ct);
    expect_eq(ct_val, 7777);

    // 5. Waker.willWake identity check
    let s1 = Signal.init();
    let s2 = Signal.init();
    const w1 = Waker.fromSignal(&s1);
    const w1b = w1.clone();
    const w2 = Waker.fromSignal(&s2);
    expect(w1.willWake(w1b));
    expect(!w1.willWake(w2));
}
