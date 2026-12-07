// Tests for parse-srcset (npm/parse-srcset@1.0.2)
const std = @import("std");
import { test, expect } from "cap:test";
import { parseSrcset, SrcsetCandidate } from "parse-srcset";

test("parse-srcset: basic width, density, height, and bare urls", () => {
    const alloc = std.testing.allocator;

    const r1 = try parseSrcset(alloc, "img-1x.png 1x, img-2x.png 2x, img-300.png 300w");
    defer alloc.free(r1);
    expect(r1.len).toBe(3);
    expect(std.mem.eql(u8, r1[0].url, "img-1x.png")).toBe(true);
    expect(r1[0].d.?).toBe(1.0);
    expect(r1[0].w == null).toBe(true);
    expect(std.mem.eql(u8, r1[1].url, "img-2x.png")).toBe(true);
    expect(r1[1].d.?).toBe(2.0);
    expect(std.mem.eql(u8, r1[2].url, "img-300.png")).toBe(true);
    expect(r1[2].w.?).toBe(300);

    // Width + future-compat height together
    const r2 = try parseSrcset(alloc, "hero.jpg 800w 600h, fallback.jpg");
    defer alloc.free(r2);
    expect(r2.len).toBe(2);
    expect(r2[0].w.?).toBe(800);
    expect(r2[0].h.?).toBe(600);
    expect(std.mem.eql(u8, r2[1].url, "fallback.jpg")).toBe(true);
    expect(r2[1].w == null && r2[1].d == null && r2[1].h == null).toBe(true);
});

test("parse-srcset: WHATWG spec edge cases (commas, parens, scientific floats, invalid descriptors)", () => {
    const alloc = std.testing.allocator;

    // Leading/trailing commas & whitespace + data URL containing comma
    const r1 = try parseSrcset(alloc, " , , data:,a 1e0x , data:,b 1.5x , ");
    defer alloc.free(r1);
    expect(r1.len).toBe(2);
    expect(std.mem.eql(u8, r1[0].url, "data:,a")).toBe(true);
    expect(r1[0].d.?).toBe(1.0);
    expect(std.mem.eql(u8, r1[1].url, "data:,b")).toBe(true);
    expect(r1[1].d.?).toBe(1.5);

    // Zero density and -0x are valid; 0w, 0h, negative density, duplicate/conflicting descriptors are invalid
    const r2 = try parseSrcset(alloc, "a.png 0x, b.png 0w, c.png -1x, d.png 1w 2x, e.png 1w 2w, f.png +1x, g.png 1.x");
    defer alloc.free(r2);
    expect(r2.len).toBe(1);
    expect(std.mem.eql(u8, r2[0].url, "a.png")).toBe(true);
    expect(r2[0].d.?).toBe(0.0);

    // Parenthesized unknown descriptor consumes comma inside parens (WHATWG tokenizer)
    const r3 = try parseSrcset(alloc, "bad.png (1, 2), good.png 2x");
    defer alloc.free(r3);
    expect(r3.len).toBe(1);
    expect(std.mem.eql(u8, r3[0].url, "good.png")).toBe(true);
    expect(r3[0].d.?).toBe(2.0);

    // Empty input
    const r4 = try parseSrcset(alloc, "   , , \t\n ");
    defer alloc.free(r4);
    expect(r4.len).toBe(0);
});
