// Tests for minipass-collect (npm/minipass-collect@2.0.1)
const std = @import("std");
import { test, expect } from "cap:test";
import { Collect, CollectPassThrough } from "minipass-collect";

let g_collected_len: usize = 0;

fn onCollectCb(buf: []const u8) {
    g_collected_len = buf.len;
}

test("minipass-collect: Collect buffers chunks and emits single combined chunk on end", () => {
    const alloc = std.testing.allocator;
    let c = Collect.init(alloc);
    defer c.deinit();

    expect(try c.write("hello ")).toBe(true);
    expect(try c.write("world")).toBe(true);

    let pre: [32]u8 = undefined;
    expect(c.read(&pre)).toBe(0);
    expect(c.length).toBe(11);

    try c.end("!");
    expect(c.isEnded()).toBe(true);
    expect(c.data()).toBe("hello world!");

    let out: [32]u8 = undefined;
    const n = c.read(&out);
    expect(n).toBe(12);
    expect(out[0..n]).toBe("hello world!");
});

test("minipass-collect: CollectPassThrough streams immediately and collects on end", () => {
    const alloc = std.testing.allocator;
    g_collected_len = 0;
    let pt = CollectPassThrough.init(alloc, &onCollectCb);
    defer pt.deinit();

    expect(try pt.write("foo")).toBe(true);
    let buf: [16]u8 = undefined;
    const n1 = pt.read(&buf);
    expect(n1).toBe(3);
    expect(buf[0..n1]).toBe("foo");

    const all = try pt.end("bar");
    expect(all).toBe("foobar");
    expect(g_collected_len).toBe(6);

    const n2 = pt.read(&buf);
    expect(n2).toBe(3);
    expect(buf[0..n2]).toBe("bar");
});
