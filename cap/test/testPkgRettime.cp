// Tests for rettime (npm/rettime@0.11.13)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    AbortSignal,
    Emitter,
    HookKind,
    ListenerOptions,
    ListenerResult,
    TypedEvent,
} from "rettime";

fn addOne(ev: *TypedEvent, ctx: usize): ListenerResult {
    * = ev;
    let ptr: *i64 = unsafe { @ptrFromInt(ctx) };
    ptr.* += 1;
    return ListenerResult.fromInt(ptr.*);
}

fn addTenAndStop(ev: *TypedEvent, ctx: usize): ListenerResult {
    let ptr: *i64 = unsafe { @ptrFromInt(ctx) };
    ptr.* += 10;
    ev.stopImmediatePropagation();
    return ListenerResult.fromInt(ptr.*);
}

fn recordOrder(ev: *TypedEvent, ctx: usize): ListenerResult {
    * = ev;
    let ptr: *i64 = unsafe { @ptrFromInt(ctx) };
    ptr.* = ptr.* * 10 + 1;
    return ListenerResult.fromInt(1);
}

fn recordOrderTwo(ev: *TypedEvent, ctx: usize): ListenerResult {
    * = ev;
    let ptr: *i64 = unsafe { @ptrFromInt(ctx) };
    ptr.* = ptr.* * 10 + 2;
    return ListenerResult.fromInt(2);
}

fn hookCounter(event_type: []const u8, lid: u64, ctx: usize) {
    * = event_type;
    * = lid;
    let ptr: *i64 = unsafe { @ptrFromInt(ctx) };
    ptr.* += 1;
}

test("rettime: on, once, off, emit, listeners, listenerCount", () => {
    const alloc = std.testing.allocator;
    let emitter = Emitter.init(alloc);
    defer emitter.deinit();

    let count: i64 = 0;
    const ctx = unsafe { @intFromPtr(&count) };
    * = try emitter.on("ping", addOne, ctx, ListenerOptions {});
    * = try emitter.once("ping", addOne, ctx, ListenerOptions {});
    expect(emitter.listenerCount("ping") == 2).toBe(true);

    let ev = TypedEvent.init("ping", "hello");
    expect(try emitter.emit(&ev)).toBe(true);
    expect(count == 2).toBe(true);
    expect(emitter.listenerCount("ping") == 1).toBe(true);

    expect(try emitter.emit(&ev)).toBe(true);
    expect(count == 3).toBe(true);

    expect(emitter.off("ping", addOne)).toBe(true);
    expect(emitter.listenerCount("ping") == 0).toBe(true);
    expect(try emitter.emit(&ev)).toBe(false);
});

test("rettime: earlyOn ordering, wildcard *, emitCollect, and stopImmediatePropagation", () => {
    const alloc = std.testing.allocator;
    let emitter = Emitter.init(alloc);
    defer emitter.deinit();

    let order: i64 = 0;
    const octx = unsafe { @intFromPtr(&order) };
    * = try emitter.on("step", recordOrderTwo, octx, ListenerOptions {});
    * = try emitter.earlyOn("step", recordOrder, octx, ListenerOptions {});
    * = try emitter.on("*", addOne, octx, ListenerOptions {});

    let ev = TypedEvent.init("step", "");
    const results = try emitter.emitCollect(alloc, &ev);
    defer alloc.free(results);
    expect(results.len == 2).toBe(true);
    expect(results[0].int_val == 1 && results[1].int_val == 2).toBe(true);
    expect(order == 13).toBe(true);

    emitter.removeAllListeners(null);
    let stop_count: i64 = 0;
    const sctx = unsafe { @intFromPtr(&stop_count) };
    * = try emitter.on("halt", addTenAndStop, sctx, ListenerOptions {});
    * = try emitter.on("halt", addOne, sctx, ListenerOptions {});
    let ev2 = TypedEvent.init("halt", "");
    expect(try emitter.emit(&ev2)).toBe(true);
    expect(stop_count == 10).toBe(true);
});

test("rettime: AbortSignal cancellation, emitAsIterator, and lifecycle hooks", () => {
    const alloc = std.testing.allocator;
    let emitter = Emitter.init(alloc);
    defer emitter.deinit();

    let hook_hits: i64 = 0;
    const hctx = unsafe { @intFromPtr(&hook_hits) };
    * = try emitter.onLifecycleHook(.newListener, hookCounter, hctx, ListenerOptions {});

    let sig = AbortSignal.init(alloc);
    defer sig.deinit();

    let total: i64 = 0;
    const tctx = unsafe { @intFromPtr(&total) };
    * = try emitter.on("tick", addOne, tctx, ListenerOptions { signal: &sig });
    * = try emitter.on("tick", addOne, tctx, ListenerOptions {});
    expect(hook_hits == 2).toBe(true);

    sig.abort("cancelled");
    expect(emitter.listenerCount("tick") == 1).toBe(true);

    let ev = TypedEvent.init("tick", "");
    let it = try emitter.emitAsIterator(&ev);
    defer it.deinit();
    const first = it.next().?;
    expect(first.int_val == 1).toBe(true);
    expect(it.next() == null).toBe(true);
});
