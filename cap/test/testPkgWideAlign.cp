// Tests for wide-align (npm/wide-align@1.1.5)
const std = @import("std");
import { test, expect } from "cap:test";
import { left, right, center, createPadding } from "wide-align";

test("wide-align: left alignment with ASCII and CJK", () => {
    const alloc = std.testing.allocator;
    const a = try left(alloc, "abc", 6);
    defer alloc.free(a);
    expect(std.mem.eql(u8, a, "abc   ")).toBe(true);

    // "中文" has display width 4, so width 6 adds 2 spaces
    const cjk = try left(alloc, "中文  ", 6);
    defer alloc.free(cjk);
    expect(std.mem.eql(u8, cjk, "中文  ")).toBe(true);

    const wider = try left(alloc, "abcdef", 3);
    defer alloc.free(wider);
    expect(std.mem.eql(u8, wider, "abcdef")).toBe(true);
});

test("wide-align: right alignment with ASCII and CJK", () => {
    const alloc = std.testing.allocator;
    const a = try right(alloc, "abc", 6);
    defer alloc.free(a);
    expect(std.mem.eql(u8, a, "   abc")).toBe(true);

    // "中文" has display width 4 -> 2 leading spaces for width 6
    const cjk = try right(alloc, "  中文", 6);
    defer alloc.free(cjk);
    expect(std.mem.eql(u8, cjk, "  中文")).toBe(true);
});

test("wide-align: center alignment and whitespace-only preservation", () => {
    const alloc = std.testing.allocator;
    const even = try center(alloc, "ab", 6);
    defer alloc.free(even);
    expect(std.mem.eql(u8, even, "  ab  ")).toBe(true);

    const odd = try center(alloc, "ab", 5);
    defer alloc.free(odd);
    expect(std.mem.eql(u8, odd, " ab  ")).toBe(true);

    const cjk = try center(alloc, " 中 ", 6);
    defer alloc.free(cjk);
    expect(std.mem.eql(u8, cjk, "  中  ")).toBe(true);

    const blanks = try center(alloc, "     ", 4);
    defer alloc.free(blanks);
    expect(std.mem.eql(u8, blanks, "     ")).toBe(true);

    const pad = try createPadding(alloc, 4);
    defer alloc.free(pad);
    expect(std.mem.eql(u8, pad, "    ")).toBe(true);
});
