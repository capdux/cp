// Tests for simple-concat (npm simple-concat@1.0.1 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    SimpleConcatError,
    ConcatOutcome,
    concatChunks,
    SimpleConcatStream,
    concat,
} from "../../packages/simple-concat/src/index.cp";

test("1. simple-concat — stream data + end concatenation", () => {
    const alloc = std.testing.allocator;
    let s = SimpleConcatStream.init();
    defer s.deinit(alloc);

    try s.onData(alloc, "abc");
    try s.onData(alloc, "123456");
    try s.onData(alloc, "!");
    try s.emitEnd(alloc);

    // Extra end/error events after settlement must be ignored (cb = null).
    try s.emitEnd(alloc);
    s.emitError("late error");

    expect(s.isSettled()).toBe(true);
    const out = s.result();
    expect(out.isOk()).toBe(true);
    expect(out.isErr()).toBe(false);
    expect(out.callback_calls).toBe(1);
    expect(std.mem.eql(u8, out.buffer.?, "abc123456!")).toBe(true);
});

test("2. simple-concat — empty stream yields empty buffer", () => {
    const alloc = std.testing.allocator;
    let s = SimpleConcatStream.init();
    defer s.deinit(alloc);

    try s.emitEnd(alloc);
    const out = s.result();
    expect(out.isOk()).toBe(true);
    expect(out.buffer.?.len).toBe(0);
    expect(out.callback_calls).toBe(1);
});

test("3. simple-concat — stream error & direct concat helpers", () => {
    const alloc = std.testing.allocator;
    let s = SimpleConcatStream.init();
    defer s.deinit(alloc);

    try s.onData(alloc, "partial");
    s.emitError("boom");
    try s.emitEnd(alloc);

    const out = s.result();
    expect(out.isErr()).toBe(true);
    expect(out.isOk()).toBe(false);
    expect(out.callback_calls).toBe(1);
    expect(std.mem.eql(u8, out.err_msg.?, "boom")).toBe(true);

    const parts: [3][]const u8 = .{ "hello", " ", "world" };
    const joined = try concat(alloc, &parts);
    defer alloc.free(joined);
    expect(std.mem.eql(u8, joined, "hello world")).toBe(true);

    const direct = try concatChunks(alloc, &parts);
    defer alloc.free(direct);
    expect(std.mem.eql(u8, direct, "hello world")).toBe(true);
});
