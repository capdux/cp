// Tests for minimalistic-crypto-utils (npm/minimalistic-crypto-utils@1.0.1)
const std = @import("std");
import { test, expect } from "cap:test";
import { toArray, toArrayBytes, zero2, toHex, encode } from "minimalistic-crypto-utils";

test("minimalistic-crypto-utils: toArray hex and utf8 and unicode", () => {
    const alloc = std.testing.allocator;

    const a1 = try toArray(alloc, "1234", "hex");
    defer alloc.free(a1);
    const exp1: [2]u8 = [0x12, 0x34];
    expect(std.mem.eql(u8, a1, &exp1)).toBe(true);

    const a_odd = try toArray(alloc, "abc", "hex");
    defer alloc.free(a_odd);
    const exp_odd: [2]u8 = [0x0a, 0xbc];
    expect(std.mem.eql(u8, a_odd, &exp_odd)).toBe(true);

    const a2 = try toArray(alloc, "1234", null);
    defer alloc.free(a2);
    const exp2: [4]u8 = [49, 50, 51, 52];
    expect(std.mem.eql(u8, a2, &exp2)).toBe(true);

    const a3 = try toArray(alloc, "1234", "utf8");
    defer alloc.free(a3);
    expect(std.mem.eql(u8, a3, &exp2)).toBe(true);

    // U+1234 is UTF-8 bytes 0xE1, 0x88, 0xB4 -> hi=0x12 (18), lo=0x34 (52)
    const a4 = try toArray(alloc, "\xe1\x88\xb4234", null);
    defer alloc.free(a4);
    const exp4: [5]u8 = [18, 52, 50, 51, 52];
    expect(std.mem.eql(u8, a4, &exp4)).toBe(true);

    const src_raw: [4]u8 = [1, 2, 3, 4];
    const raw = try toArrayBytes(alloc, &src_raw);
    defer alloc.free(raw);
    expect(std.mem.eql(u8, raw, &src_raw)).toBe(true);
});

test("minimalistic-crypto-utils: zero2 pads single-char hex", () => {
    const alloc = std.testing.allocator;
    const z1 = try zero2(alloc, "0");
    defer alloc.free(z1);
    expect(std.mem.eql(u8, z1, "00")).toBe(true);

    const z2 = try zero2(alloc, "01");
    defer alloc.free(z2);
    expect(std.mem.eql(u8, z2, "01")).toBe(true);
});

test("minimalistic-crypto-utils: toHex and encode", () => {
    const alloc = std.testing.allocator;
    const bytes: [4]u8 = [0, 1, 2, 3];

    const h = try toHex(alloc, &bytes);
    defer alloc.free(h);
    expect(std.mem.eql(u8, h, "00010203")).toBe(true);

    const e_raw = try encode(alloc, &bytes, null);
    defer alloc.free(e_raw);
    expect(std.mem.eql(u8, e_raw, &bytes)).toBe(true);

    const e_hex = try encode(alloc, &bytes, "hex");
    defer alloc.free(e_hex);
    expect(std.mem.eql(u8, e_hex, "00010203")).toBe(true);
});
