// Tests for component-emitter (npm component-emitter@2.0.0 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    Emitter,
    ListenerEntry,
    ListenerFn,
} from "../../packages/component-emitter/src/index.cp";

struct Counter {
    pub count: usize = 0,
    pub last_len: usize = 0,
}

fn incCounter(ctx: *anyopaque?, payload: []const u8) {
    if (ctx != null) {
        unsafe {
            const c: *Counter = @ptrCast(@alignCast(ctx.?));
            c.count += 1;
            c.last_len = payload.len;
        }
    }
}

fn addTwoCounter(ctx: *anyopaque?, payload: []const u8) {
    * = payload;
    if (ctx != null) {
        unsafe {
            const c: *Counter = @ptrCast(@alignCast(ctx.?));
            c.count += 2;
        }
    }
}

test("1. component-emitter — on, emit, chaining, listeners, listenerCount, hasListeners", () => {
    const alloc = std.testing.allocator;
    let emitter = Emitter.init(alloc);
    defer emitter.deinit();

    expect(emitter.hasListeners(null)).toBe(false);
    expect(emitter.hasListeners("ping")).toBe(false);
    expect(emitter.listenerCount(null)).toBe(0);

    let ctr = Counter{};
    * = try emitter.on("ping", incCounter, &ctr);
    * = try emitter.addEventListener("ping", addTwoCounter, &ctr);

    expect(emitter.hasListeners("ping")).toBe(true);
    expect(emitter.hasListeners(null)).toBe(true);
    expect(emitter.listenerCount("ping")).toBe(2);
    expect(emitter.listenerCount(null)).toBe(2);
    expect(emitter.listeners("ping").len).toBe(2);

    * = try emitter.emit("ping", "hello");
    expect(ctr.count).toBe(3);
    expect(ctr.last_len).toBe(5);

    * = try emitter.emit("ping", "world!");
    expect(ctr.count).toBe(6);
    expect(ctr.last_len).toBe(6);
});

test("2. component-emitter — once auto-removes and can be cancelled with off", () => {
    const alloc = std.testing.allocator;
    let emitter = Emitter.init(alloc);
    defer emitter.deinit();

    let ctr = Counter{};
    * = try emitter.once("boot", incCounter, &ctr);
    expect(emitter.listenerCount("boot")).toBe(1);

    * = try emitter.emit("boot", "v1");
    expect(ctr.count).toBe(1);
    expect(emitter.listenerCount("boot")).toBe(0);
    expect(emitter.hasListeners("boot")).toBe(false);

    * = try emitter.emit("boot", "v2");
    expect(ctr.count).toBe(1);

    // Cancel a `once` listener before it fires
    * = try emitter.once("cancel", incCounter, &ctr);
    * = emitter.off("cancel", incCounter);
    expect(emitter.hasListeners("cancel")).toBe(false);
    * = try emitter.emit("cancel", "never");
    expect(ctr.count).toBe(1);
});

test("3. component-emitter — off specific listener, off event, off all, aliases", () => {
    const alloc = std.testing.allocator;
    let emitter = Emitter.mixin(alloc);
    defer emitter.deinit();

    let ctr = Counter{};
    * = try emitter.on("a", incCounter, &ctr);
    * = try emitter.on("a", addTwoCounter, &ctr);
    * = try emitter.on("b", incCounter, &ctr);

    expect(emitter.listenerCount(null)).toBe(3);

    * = emitter.removeListener("a", incCounter);
    expect(emitter.listenerCount("a")).toBe(1);

    * = emitter.removeAllListeners("a");
    expect(emitter.listenerCount("a")).toBe(0);
    expect(emitter.listenerCount("b")).toBe(1);

    * = emitter.off(null, null);
    expect(emitter.listenerCount(null)).toBe(0);
    expect(emitter.hasListeners(null)).toBe(false);
});
