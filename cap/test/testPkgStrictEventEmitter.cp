// Tests for strict-event-emitter (npm/strict-event-emitter@0.5.1)
const std = @import("std");
import { test, expect } from "cap:test";
import { Emitter, MemoryLeakError } from "strict-event-emitter";

struct LogBox {
    pub order: [8]u8 = undefined,
    pub len: usize = 0,
    pub last_payload: []const u8 = "",
}

fn pushTag(ctx: usize, tag: u8, payload: []const u8) {
    let box: *LogBox = unsafe { @ptrFromInt(ctx) };
    box.order[box.len] = tag;
    box.len += 1;
    box.last_payload = payload;
}

fn onA(ctx: usize, payload: []const u8) { pushTag(ctx, 'A', payload); }
fn onB(ctx: usize, payload: []const u8) { pushTag(ctx, 'B', payload); }
fn onC(ctx: usize, payload: []const u8) { pushTag(ctx, 'C', payload); }
fn onMeta(ctx: usize, payload: []const u8) { pushTag(ctx, 'M', payload); }

test("strict-event-emitter: on, once, prepend, off, emit ordering", () => {
    const alloc = std.testing.allocator;
    let emitter = Emitter.init(alloc);
    defer emitter.deinit();

    let box = LogBox {};
    const ctx = unsafe { @intFromPtr(&box) };

    * = try emitter.on("hello", onA, ctx);
    * = try emitter.prependListener("hello", onB, ctx);
    * = try emitter.once("hello", onC, ctx);

    expect(emitter.listenerCount("hello")).toBe(3);
    expect(Emitter.staticListenerCount(&emitter, "hello")).toBe(3);

    expect(emitter.emit("hello", "world")).toBe(true);
    expect(box.len).toBe(3);
    expect(std.mem.eql(u8, box.order[0..box.len], "BAC")).toBe(true);
    expect(std.mem.eql(u8, box.last_payload, "world")).toBe(true);

    // 'once' listener C was automatically removed
    expect(emitter.listenerCount("hello")).toBe(2);
    * = emitter.off("hello", onB, ctx);
    expect(emitter.listenerCount("hello")).toBe(1);
    expect(emitter.emit("missing", "")).toBe(false);
});

test("strict-event-emitter: maxListeners warning, internal events, removeAllListeners", () => {
    const alloc = std.testing.allocator;
    let emitter = Emitter.init(alloc);
    defer emitter.deinit();

    let box = LogBox {};
    const ctx = unsafe { @intFromPtr(&box) };

    * = try emitter.on("newListener", onMeta, ctx);
    * = emitter.setMaxListeners(2);
    expect(emitter.getMaxListeners()).toBe(2);

    * = try emitter.on("ping", onA, ctx);
    * = try emitter.on("ping", onB, ctx);
    expect(emitter.has_warned_about_potential_memory_leak).toBe(false);
    * = try emitter.on("ping", onC, ctx);
    expect(emitter.has_warned_about_potential_memory_leak).toBe(true);
    expect(emitter.last_leak_warning != null).toBe(true);
    expect(emitter.last_leak_warning.?.count).toBe(3);

    let msg_buf: [256]u8 = undefined;
    const msg = emitter.last_leak_warning.?.formatMessage(&msg_buf);
    expect(std.mem.indexOf(u8, msg, "3 ping listeners") != null).toBe(true);

    const names = try emitter.eventNames(alloc);
    defer alloc.free(names);
    expect(names.len).toBe(2);

    * = emitter.removeAllListeners("ping");
    expect(emitter.listenerCount("ping")).toBe(0);
    * = emitter.removeAllListeners(null);
    expect(emitter.listenerCount("newListener")).toBe(0);
});
