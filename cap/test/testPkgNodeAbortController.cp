// Tests for node-abort-controller (npm/node-abort-controller@3.1.1)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    AbortError,
    AbortEvent,
    AbortSignal,
    AbortController,
} from "node-abort-controller";

const Counter = struct {
    hits: usize = 0,
    last_aborted: bool = false,
};

fn onAbortHit(ev: AbortEvent, ctx: usize) {
    unsafe {
        let c: *Counter = @ptrFromInt(ctx);
        c.hits += 1;
        c.last_aborted = ev.target.aborted;
    }
}

fn onSecondHit(_: AbortEvent, ctx: usize) {
    unsafe {
        let c: *Counter = @ptrFromInt(ctx);
        c.hits += 10;
    }
}

test("node-abort-controller: initial state and toString/toStringTag", () => {
    let ctrl = AbortController.init();
    defer ctrl.deinit(std.testing.allocator);

    expect(ctrl.signal.aborted).toBe(false);
    expect(ctrl.signal.reason == null).toBe(true);
    expect(std.mem.eql(u8, ctrl.toString(), "[object AbortController]")).toBe(true);
    expect(std.mem.eql(u8, ctrl.toStringTag(), "AbortController")).toBe(true);
    expect(std.mem.eql(u8, ctrl.signal.toString(), "[object AbortSignal]")).toBe(true);
    expect(std.mem.eql(u8, ctrl.signal.toStringTag(), "AbortSignal")).toBe(true);
    try ctrl.signal.throwIfAborted();
});

test("node-abort-controller: abort fires onabort and listeners once", () => {
    const alloc = std.testing.allocator;
    let ctrl = AbortController.init();
    defer ctrl.deinit(alloc);

    let counter = Counter {};
    const ctx = unsafe { @intFromPtr(&counter) };
    ctrl.signal.onabort = onAbortHit;
    ctrl.signal.onabort_ctx = ctx;
    try ctrl.signal.addEventListener(alloc, "abort", onSecondHit, ctx);

    ctrl.abort("user_cancelled");
    expect(ctrl.signal.aborted).toBe(true);
    expect(std.mem.eql(u8, ctrl.signal.reason.?, "user_cancelled")).toBe(true);
    expect(counter.hits).toBe(11);
    expect(counter.last_aborted).toBe(true);

    // Idempotent second abort does not re-fire
    ctrl.abort("ignored");
    expect(counter.hits).toBe(11);
    expect(std.mem.eql(u8, ctrl.signal.reason.?, "user_cancelled")).toBe(true);
});

test("node-abort-controller: removeEventListener and throwIfAborted", () => {
    const alloc = std.testing.allocator;
    let ctrl = AbortController.init();
    defer ctrl.deinit(alloc);

    let counter = Counter {};
    const ctx = unsafe { @intFromPtr(&counter) };
    try ctrl.signal.addEventListener(alloc, "abort", onAbortHit, ctx);
    ctrl.signal.removeEventListener("abort", onAbortHit);

    ctrl.abort(null);
    expect(counter.hits).toBe(0);
    expect(std.mem.eql(u8, ctrl.signal.reason.?, "AbortError")).toBe(true);

    const err_res = ctrl.signal.throwIfAborted();
    expect(err_res == AbortError.AbortError).toBe(true);

    const pre = AbortSignal.createAborted("TimeoutError");
    expect(pre.aborted).toBe(true);
    expect(pre.throwIfAborted() == AbortError.TimeoutError).toBe(true);

    const t0 = AbortSignal.timeout(0);
    expect(t0.aborted).toBe(true);
    expect(t0.throwIfAborted() == AbortError.TimeoutError).toBe(true);
});
