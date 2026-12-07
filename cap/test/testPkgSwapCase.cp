// Tests for swap-case (npm/swap-case@3.0.3)
const std = @import("std");
import { test, expect } from "cap:test";
import { swapCase, swapCaseCodepoint } from "swap-case";

test("swap-case: swaps ASCII lower and upper case", () => {
    const alloc = std.testing.allocator;

    const r1 = try swapCase(alloc, "Hello World!");
    defer alloc.free(r1);
    expect(std.mem.eql(u8, r1, "hELLO wORLD!")).toBe(true);

    const r2 = try swapCase(alloc, "test");
    defer alloc.free(r2);
    expect(std.mem.eql(u8, r2, "TEST")).toBe(true);

    const r3 = try swapCase(alloc, "TEST");
    defer alloc.free(r3);
    expect(std.mem.eql(u8, r3, "test")).toBe(true);

    const r4 = try swapCase(alloc, "PascalCase123");
    defer alloc.free(r4);
    expect(std.mem.eql(u8, r4, "pASCALcASE123")).toBe(true);

    const r5 = try swapCase(alloc, "");
    defer alloc.free(r5);
    expect(r5.len).toBe(0);
});

test("swap-case: swaps Unicode Latin accented characters", () => {
    const alloc = std.testing.allocator;
    const r = try swapCase(alloc, "Café Ümlaut");
    defer alloc.free(r);
    expect(std.mem.eql(u8, r, "cAFÉ üMLAUT")).toBe(true);

    expect(swapCaseCodepoint('a')).toBe(u32('A'));
    expect(swapCaseCodepoint('Z')).toBe(u32('z'));
    expect(swapCaseCodepoint('5')).toBe(u32('5'));
});
