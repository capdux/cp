// cap/test/testPkgBuffers.cp — Tests for buffers package
import { test, expect } from "cap:test";
import {
    Buffers,
    BuffersError,
    BufferPos,
    createBuffers,
} from "buffers";

const std = @import("std");

test("buffers: push, unshift, slice, copy, toBuffer, toString", () => {
    const alloc = std.heap.page_allocator;
    let bufs = Buffers.init(alloc);
    defer bufs.deinit();

    expect((try bufs.push("hello")) == 5).toBe(true);
    expect((try bufs.push(" ")) == 6).toBe(true);
    expect((try bufs.push("world")) == 11).toBe(true);
    expect(bufs.totalLength() == 11).toBe(true);
    expect(bufs.bufferCount() == 3).toBe(true);

    const full = try bufs.toBuffer();
    defer alloc.free(full);
    expect(std.mem.eql(u8, full, "hello world")).toBe(true);

    const sub = try bufs.slice(3, 8);
    defer alloc.free(sub);
    expect(std.mem.eql(u8, sub, "lo wo")).toBe(true);

    let dst: [6]u8 = [0, 0, 0, 0, 0, 0];
    const copied = try bufs.copy(&dst, 1, 6, 11);
    expect(copied == 5).toBe(true);
    expect(std.mem.eql(u8, dst[1..6], "world")).toBe(true);

    expect((try bufs.unshift("say: ")) == 16).toBe(true);
    const as_str = try bufs.toString("utf8", 0, 10);
    defer alloc.free(as_str);
    expect(std.mem.eql(u8, as_str, "say: hello")).toBe(true);

    const hex_str = try bufs.toString("hex", 0, 2);
    defer alloc.free(hex_str);
    expect(std.mem.eql(u8, hex_str, "7361")).toBe(true);
});

test("buffers: pos, get, set, indexOf across chunk boundaries", () => {
    const alloc = std.heap.page_allocator;
    const chunks: [3][]const u8 = ["abc", "defg", "hij"];
    let bufs = try createBuffers(alloc, &chunks);
    defer bufs.deinit();

    const p = try bufs.pos(4);
    expect(p.buf == 1).toBe(true);
    expect(p.offset == 1).toBe(true);
    expect((try bufs.get(4)) == 'e').toBe(true);

    * = try bufs.set(4, 'E');
    expect((try bufs.get(4)) == 'E').toBe(true);

    expect((try bufs.indexOf("cdEf", null)) == 2).toBe(true);
    expect((try bufs.indexOf("ghi", null)) == 6).toBe(true);
    expect((try bufs.indexOf("xyz", null)) == -1).toBe(true);
    expect((try bufs.indexOf("", null)) == 0).toBe(true);
    expect((try bufs.indexOf("hi", 5)) == 7).toBe(true);
});

test("buffers: splice removal and replacement", () => {
    const alloc = std.heap.page_allocator;
    const chunks: [4][]const u8 = ["0123", "45", "678", "9"];
    let bufs = try Buffers.fromSlices(alloc, &chunks);
    defer bufs.deinit();

    const reps: [2][]const u8 = ["AB", "C"];
    let removed = try bufs.splice(2, 5, &reps);
    defer removed.deinit();

    const rem_bytes = try removed.toBuffer();
    defer alloc.free(rem_bytes);
    expect(std.mem.eql(u8, rem_bytes, "23456")).toBe(true);

    const after = try bufs.toBuffer();
    defer alloc.free(after);
    expect(std.mem.eql(u8, after, "01ABC789")).toBe(true);
    expect(bufs.totalLength() == 8).toBe(true);
});
