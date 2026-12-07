// Tests for simple-concat (npm simple-concat@1.0.1 1:1 port)
const std = @import("std");
import { test, expect } from "cap:test";
import { SimpleConcatStream, concat } from "../../packages/simple-concat/src/index.cp";

test("1. simple-concat — stream data + end concatenation", () => {
    const alloc = std.testing.allocator;
    let s = SimpleConcatStream{};
    defer s.deinit(alloc);

    try s.onData(alloc, "abc");
    try s.onData(alloc, "123456");
    try s.onData(alloc, "!");
    try s.emitEnd(alloc);
    try s.emitEnd(alloc);
    s.emitError("late error");

    expect(s.done).toBe(true);
    expect(s.err_msg == null).toBe(true);
    expect(s.calls).toBe(1);
    expect(std.mem.eql(u8, s.buffer.?, "abc123456!")).toBe(true);
});

test("2. simple-concat — empty stream yields empty buffer", () => {
    const alloc = std.testing.allocator;
    let s = SimpleConcatStream{};
    defer s.deinit(alloc);

    try s.emitEnd(alloc);
    expect(s.err_msg == null).toBe(true);
    expect(s.buffer.?.len).toBe(0);
    expect(s.calls).toBe(1);
});

test("3. simple-concat — stream error & direct concat helper", () => {
    const alloc = std.testing.allocator;
    let s = SimpleConcatStream{};
    defer s.deinit(alloc);

    try s.onData(alloc, "partial");
    s.emitError("boom");
    try s.emitEnd(alloc);

    expect(s.buffer == null).toBe(true);
    expect(s.calls).toBe(1);
    expect(std.mem.eql(u8, s.err_msg.?, "boom")).toBe(true);

    const parts: [3][]const u8 = .{ "hello", " ", "world" };
    const joined = try concat(alloc, &parts);
    defer alloc.free(joined);
    expect(std.mem.eql(u8, joined, "hello world")).toBe(true);
});
