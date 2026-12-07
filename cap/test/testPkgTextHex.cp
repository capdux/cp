// cap/test/testPkgTextHex.cp — Tests for text-hex package
import { test, expect } from "cap:test";
import { hex, hexBuf, textHex, hashText, colorValue } from "text-hex";

const std = @import("std");

test("text-hex: produces 7-byte #rrggbb hex strings deterministically", () => {
    const alloc = std.testing.allocator;

    const c1 = try hex(alloc, "a");
    defer alloc.free(c1);
    expect(c1.len == 7).toBe(true);
    expect(c1[0] == '#').toBe(true);

    const c2 = try textHex(alloc, "a244fdafadfa4 adfau8fa a u adf8a0");
    defer alloc.free(c2);
    expect(c2.len == 7).toBe(true);
    expect(c2[0] == '#').toBe(true);

    // Deterministic output for identical inputs
    const buf1 = hexBuf("hello world");
    const buf2 = hexBuf("hello world");
    expect(std.mem.eql(u8, buf1[0..7], buf2[0..7])).toBe(true);

    // Hash and colorValue invariants
    expect(hashText("") == 0.0).toBe(true);
    expect(colorValue("") == 0).toBe(true);
    const empty_hex = hexBuf("");
    expect(std.mem.eql(u8, empty_hex[0..7], "#000000")).toBe(true);
});
