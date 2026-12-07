// Tests for stable-hash-x (npm/stable-hash-x@0.2.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { JSON } from "cap:json";
import { stableHash, hash, stableHashJson } from "stable-hash-x";

test("stable-hash-x: deterministic object key order (descending)", () => {
    const alloc = std.testing.allocator;

    const h1 = try stableHashJson(alloc, "{\"a\":1,\"b\":2}");
    defer alloc.free(h1);
    const h2 = try stableHashJson(alloc, "{\"b\":2,\"a\":1}");
    defer alloc.free(h2);

    expect(std.mem.eql(u8, h1, h2)).toBe(true);
    expect(std.mem.eql(u8, h1, "#b:2,a:1,")).toBe(true);
});

test("stable-hash-x: arrays, strings, primitives, and nested structures", () => {
    const alloc = std.testing.allocator;

    const ha = try stableHashJson(alloc, "[1,\"x\",true,null]");
    defer alloc.free(ha);
    expect(std.mem.eql(u8, ha, "@1,\"x\",true,null,")).toBe(true);

    const hs = try stableHashJson(alloc, "\"hello\\nworld\"");
    defer alloc.free(hs);
    expect(std.mem.eql(u8, hs, "\"hello\\nworld\"")).toBe(true);

    const hn = try stableHashJson(alloc, "{\"z\":[{\"a\":1,\"b\":2}]}");
    defer alloc.free(hn);
    expect(std.mem.eql(u8, hn, "#z:@#b:2,a:1,,")).toBe(true);
});

test("stable-hash-x: hash alias matches stableHash", () => {
    const alloc = std.testing.allocator;
    const val = try JSON.parse(alloc, "{\"k\":\"v\"}");
    defer val.deinit(alloc);

    const r1 = try stableHash(alloc, val);
    defer alloc.free(r1);
    const r2 = try hash(alloc, val);
    defer alloc.free(r2);
    expect(std.mem.eql(u8, r1, r2)).toBe(true);
    expect(std.mem.eql(u8, r1, "#k:\"v\",")).toBe(true);
});
