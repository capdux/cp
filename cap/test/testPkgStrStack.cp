// cap/test/testPkgStrStack.cp — Tests for str-stack package
const std = @import("std");
import { test, expect } from "cap:test";
import { StrStack, Iter, Writer } from "str-stack";

test("str-stack: basic push, index, pop, truncate, clear", () => {
    const alloc = std.testing.allocator;
    let stack = try StrStack.new(alloc);
    defer stack.deinit();

    expect(stack.isEmpty()).toBe(true);
    const first = try stack.push("one");
    const second = try stack.push("two");
    const third = try stack.push("three");

    expect(std.mem.eql(u8, stack.index(first), "one")).toBe(true);
    expect(std.mem.eql(u8, stack.index(second), "two")).toBe(true);
    expect(std.mem.eql(u8, stack.index(third), "three")).toBe(true);
    expect(stack.len()).toBe(3);

    expect(stack.pop()).toBe(true);
    expect(stack.len()).toBe(2);
    expect(std.mem.eql(u8, stack.index(first), "one")).toBe(true);
    expect(std.mem.eql(u8, stack.index(second), "two")).toBe(true);

    stack.truncate(1);
    expect(stack.len()).toBe(1);
    expect(std.mem.eql(u8, stack.index(0), "one")).toBe(true);

    stack.clear();
    expect(stack.len()).toBe(0);
    expect(stack.isEmpty()).toBe(true);
    expect(stack.pop()).toBe(false);
});

test("str-stack: consume, writer, and writeFmt", () => {
    const alloc = std.testing.allocator;
    let stack = try StrStack.withCapacity(alloc, 64, 4);
    defer stack.deinit();

    const idx_c = try stack.consume("testing");
    expect(std.mem.eql(u8, stack.index(idx_c), "testing")).toBe(true);

    let w = stack.writer();
    try w.writeStr("Hello");
    try w.writeChar(' ');
    try w.writeStr("World");
    try w.writeChar('!');
    const idx_w = try w.finish();
    expect(std.mem.eql(u8, stack.index(idx_w), "Hello World!")).toBe(true);

    const idx_f = try stack.writeFmt("num={d}", .{42});
    expect(std.mem.eql(u8, stack.index(idx_f), "num=42")).toBe(true);
});

test("str-stack: forward and reverse iteration, fromSlice, formatDebug", () => {
    const alloc = std.testing.allocator;
    const init_items: [3][]const u8 = ["one", "two", "three"];
    let stack = try StrStack.fromSlice(alloc, &init_items);
    defer stack.deinit();

    let fwd = stack.iter();
    expect(fwd.len()).toBe(3);
    expect(std.mem.eql(u8, fwd.next().?, "one")).toBe(true);
    expect(std.mem.eql(u8, fwd.next().?, "two")).toBe(true);
    expect(std.mem.eql(u8, fwd.next().?, "three")).toBe(true);
    expect(fwd.next() == null).toBe(true);

    let rev = stack.iter();
    expect(std.mem.eql(u8, rev.nextBack().?, "three")).toBe(true);
    expect(std.mem.eql(u8, rev.nextBack().?, "two")).toBe(true);
    expect(std.mem.eql(u8, rev.nextBack().?, "one")).toBe(true);
    expect(rev.nextBack() == null).toBe(true);

    const dbg = try stack.formatDebug(alloc);
    defer alloc.free(dbg);
    expect(std.mem.eql(u8, dbg, "[\"one\", \"two\", \"three\"]")).toBe(true);
});
