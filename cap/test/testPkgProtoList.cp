// Tests for proto-list (npm/proto-list@1.2.4)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Layer,
    emptyLayer,
    ProtoList,
} from "../../packages/proto-list/src/index.cp";

fn makeLayer1(alloc: std.mem.Allocator, k1: string, v1: string): !Layer {
    let m = emptyLayer();
    try m.put(alloc, k1, v1);
    return m;
}

fn makeLayer2(alloc: std.mem.Allocator, k1: string, v1: string, k2: string, v2: string): !Layer {
    let m = emptyLayer();
    try m.put(alloc, k1, v1);
    try m.put(alloc, k2, v2);
    return m;
}

test("proto-list: push, pop, shift, unshift, set, get", () => {
    const alloc = std.testing.allocator;
    let p = ProtoList.init(alloc);
    defer p.deinit();

    * = try p.push(try makeLayer1(alloc, "foo", "bar"));
    try p.set("foo", "baz", false);
    expect(std.mem.eql(u8, p.get("foo").?, "baz")).toBe(true);
    expect(p.length()).toBe(1);

    let popped = p.pop().?;
    popped.deinit(alloc);
    expect(p.length()).toBe(0);

    try p.set("foo", "asdf", false);
    expect(p.length()).toBe(1);
    expect(std.mem.eql(u8, p.get("foo").?, "asdf")).toBe(true);

    * = try p.push(try makeLayer1(alloc, "bar", "baz"));
    expect(p.length()).toBe(2);
    expect(std.mem.eql(u8, p.get("foo").?, "asdf")).toBe(true);
    expect(std.mem.eql(u8, p.get("bar").?, "baz")).toBe(true);

    let shifted = p.shift().?;
    shifted.deinit(alloc);
    expect(p.length()).toBe(1);
    expect(p.get("foo") == null).toBe(true);

    * = try p.unshift(try makeLayer2(alloc, "foo", "blo", "bar", "rab"));
    * = try p.unshift(try makeLayer1(alloc, "foo", "boo"));
    expect(p.length()).toBe(3);
    expect(std.mem.eql(u8, p.get("foo").?, "boo")).toBe(true);
    expect(std.mem.eql(u8, p.get("bar").?, "rab")).toBe(true);
});

test("proto-list: splice, root fallback, keys, snapshot", () => {
    const alloc = std.testing.allocator;
    let p = ProtoList.init(alloc);
    defer p.deinit();

    * = try p.push(try makeLayer1(alloc, "foo", "boo"));
    * = try p.push(try makeLayer2(alloc, "foo", "blo", "bar", "rab"));
    * = try p.push(try makeLayer1(alloc, "baz", "qux"));

    const repl = [try makeLayer1(alloc, "bar", "bar")];
    const removed = try p.splice(alloc, 1, 1, &repl);
    defer {
        for (i of 0..removed.len) {
            let m = removed[i];
            m.deinit(alloc);
        }
        alloc.free(removed);
    }
    expect(removed.len).toBe(1);
    expect(std.mem.eql(u8, p.get("bar").?, "bar")).toBe(true);

    expect(p.get("default") == null).toBe(true);
    p.setRoot(try makeLayer1(alloc, "default", "monkey"));
    expect(std.mem.eql(u8, p.get("default").?, "monkey")).toBe(true);

    const ks = try p.keys(alloc);
    defer alloc.free(ks);
    expect(ks.len).toBe(4);

    let snap = try p.snapshot(alloc);
    defer snap.deinit(alloc);
    expect(std.mem.eql(u8, snap.get("foo").?, "boo")).toBe(true);
    expect(std.mem.eql(u8, snap.get("bar").?, "bar")).toBe(true);
    expect(std.mem.eql(u8, snap.get("baz").?, "qux")).toBe(true);
    expect(std.mem.eql(u8, snap.get("default").?, "monkey")).toBe(true);

    expect(p.slice(0, 2).len).toBe(2);
    while (p.length() > 0) {
        expect(std.mem.eql(u8, p.get("default").?, "monkey")).toBe(true);
        let s = p.shift().?;
        s.deinit(alloc);
    }
});
