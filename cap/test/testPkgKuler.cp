// cap/test/testPkgKuler.cp — Tests for kuler package
import { test, expect } from "cap:test";
import {
    Kuler,
    PREFIX,
    SUFFIX,
    RESET,
    parseHex,
    rgbToAnsi,
    ansiCode,
    kuler,
    kulerStyle,
} from "kuler";

const std = @import("std");

test("kuler: parseHex handles 3-digit and 6-digit hex with and without #", () => {
    const c1 = parseHex("#F60");
    expect(c1[0] == 255).toBe(true);
    expect(c1[1] == 102).toBe(true);
    expect(c1[2] == 0).toBe(true);

    const c2 = parseHex("F00");
    expect(c2[0] == 255).toBe(true);
    expect(c2[1] == 0).toBe(true);
    expect(c2[2] == 0).toBe(true);

    const c3 = parseHex("#008000");
    expect(c3[0] == 0).toBe(true);
    expect(c3[1] == 128).toBe(true);
    expect(c3[2] == 0).toBe(true);

    const c4 = parseHex("AAFF5B");
    expect(c4[0] == 170).toBe(true);
    expect(c4[1] == 255).toBe(true);
    expect(c4[2] == 91).toBe(true);
});

test("kuler: rgbToAnsi and ansiCode compute 256-color ANSI codes", () => {
    expect(rgbToAnsi(0, 0, 0) == 16).toBe(true);
    expect(rgbToAnsi(255, 255, 255) == 231).toBe(true);
    expect(rgbToAnsi(255, 0, 0) == 196).toBe(true);
    expect(ansiCode(5.0, 0.0, 0.0) == 196).toBe(true);
});

test("kuler: style and kulerStyle wrap text with ANSI escape sequences", () => {
    const alloc = std.testing.allocator;
    const red = try kuler("red").style(alloc, "F00");
    defer alloc.free(red);
    expect(std.mem.eql(u8, red, "\x1b[38;5;196mred\x1b[39;49m")).toBe(true);

    const black = try Kuler.init("black").style(alloc, "#000");
    defer alloc.free(black);
    expect(std.mem.eql(u8, black, "\x1b[38;5;16mblack\x1b[39;49m")).toBe(true);

    const white = try kulerStyle(alloc, "white", "#FFFFFF");
    defer alloc.free(white);
    expect(std.mem.eql(u8, white, "\x1b[38;5;231mwhite\x1b[39;49m")).toBe(true);

    const reset_seq = try kuler("x").reset(alloc);
    defer alloc.free(reset_seq);
    expect(std.mem.eql(u8, reset_seq, RESET)).toBe(true);
    expect(std.mem.eql(u8, PREFIX, "\x1b[")).toBe(true);
    expect(std.mem.eql(u8, SUFFIX, "m")).toBe(true);
});
