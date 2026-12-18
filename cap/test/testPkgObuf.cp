// cap/test/testPkgObuf.cp — Tests for obuf package
const std = @import("std");
import { test, expect } from "cap:test";
import { OffsetBuffer, OffsetBufferError } from "obuf";

test("obuf: push, has, skip, take, copy, toChunks, toString, clone", () => {
    const alloc = std.testing.allocator;
    let b = OffsetBuffer.init(alloc);
    defer b.deinit();

    expect(b.isEmpty()).toBe(true);
    try b.push("");
    expect(b.isEmpty()).toBe(true);

    try b.push("hel");
    try b.push("lo ");
    try b.push("world");
    expect(b.size).toBe(11);
    expect(b.has(11)).toBe(true);
    expect(b.has(12)).toBe(false);

    let cloned = try b.clone(5);
    defer cloned.deinit();
    const s = try OffsetBuffer.toString(*cloned);
    defer alloc.free(s);
    expect(std.mem.eql(u8, s, "hello")).toBe(true);

    b.skip(2);
    expect(b.size).toBe(9);
    expect(b.peekUInt8()).toBe('l');

    let copy_buf: [6]u8 = undefined;
    try b.copy(&copy_buf, 0, 0, 6);
    expect(std.mem.eql(u8, &copy_buf, "llo wo")).toBe(true);
    let got_unsupported = false;
    b.copy(&copy_buf, 0, 1, 2) catch |e| {
        got_unsupported = (e == OffsetBufferError.UnsupportedOffset);
    };
    expect(got_unsupported).toBe(true);

    const taken = try b.take(4);
    defer alloc.free(taken);
    expect(std.mem.eql(u8, taken, "llo ")).toBe(true);
    expect(b.size).toBe(5);

    const rest = try OffsetBuffer.toString(*b);
    defer alloc.free(rest);
    expect(std.mem.eql(u8, rest, "world")).toBe(true);
});

test("obuf: multi-chunk LE/BE unsigned and signed integer reads", () => {
    const alloc = std.testing.allocator;
    let b = OffsetBuffer.init(alloc);
    defer b.deinit();

    // Split across 1-byte chunks to exercise cross-chunk paths
    const c1: [1]u8 = [0x01];
    const c2: [1]u8 = [0x02];
    const c3: [1]u8 = [0x03];
    const c4: [1]u8 = [0x04];
    const c5: [2]u8 = [0xfe, 0xff];
    const c6: [3]u8 = [0xff, 0xff, 0xff];
    const c7: [4]u8 = [0x12, 0x34, 0x56, 0x78];

    try b.push(&c1);
    try b.push(&c2);
    try b.push(&c3);
    try b.push(&c4);
    expect(b.readUInt32LE()).toBe(0x04030201);

    try b.push(&c1);
    try b.push(&c2);
    try b.push(&c3);
    expect(b.readUInt24BE()).toBe(0x010203);

    try b.push(&c5);
    expect(b.readInt16LE()).toBe(-2);

    try b.push(&c6);
    expect(b.readInt24LE()).toBe(-1);

    try b.push(&c7);
    expect(b.readUInt32BE()).toBe(0x12345678);
    expect(b.isEmpty()).toBe(true);
});
