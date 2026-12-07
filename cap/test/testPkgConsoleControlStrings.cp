// Tests for console-control-strings (npm/console-control-strings@1.1.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    PREFIX,
    up,
    down,
    forward,
    back,
    nextLine,
    previousLine,
    horizontalAbsolute,
    eraseData,
    eraseLine,
    goto,
    gotoSOL,
    beep,
    hideCursor,
    showCursor,
    colorNameToCode,
    color,
    colorSingle,
} from "console-control-strings";

test("console-control-strings: cursor movement and screen controls", () => {
    const alloc = std.testing.allocator;

    expect(std.mem.eql(u8, PREFIX, "\x1b[")).toBe(true);

    const u1 = try up(alloc, null);
    defer alloc.free(u1);
    expect(std.mem.eql(u8, u1, "\x1b[A")).toBe(true);

    const u2 = try up(alloc, 5);
    defer alloc.free(u2);
    expect(std.mem.eql(u8, u2, "\x1b[5A")).toBe(true);

    const d1 = try down(alloc, 2);
    defer alloc.free(d1);
    expect(std.mem.eql(u8, d1, "\x1b[2B")).toBe(true);

    const f1 = try forward(alloc, 3);
    defer alloc.free(f1);
    expect(std.mem.eql(u8, f1, "\x1b[3C")).toBe(true);

    const b1 = try back(alloc, 4);
    defer alloc.free(b1);
    expect(std.mem.eql(u8, b1, "\x1b[4D")).toBe(true);

    const nl = try nextLine(alloc, 1);
    defer alloc.free(nl);
    expect(std.mem.eql(u8, nl, "\x1b[1E")).toBe(true);

    const pl = try previousLine(alloc, null);
    defer alloc.free(pl);
    expect(std.mem.eql(u8, pl, "\x1b[F")).toBe(true);

    const ha = try horizontalAbsolute(alloc, 10);
    defer alloc.free(ha);
    expect(std.mem.eql(u8, ha, "\x1b[10G")).toBe(true);

    const gt = try goto(alloc, 10, 20);
    defer alloc.free(gt);
    expect(std.mem.eql(u8, gt, "\x1b[20;10H")).toBe(true);

    expect(std.mem.eql(u8, eraseData(), "\x1b[J")).toBe(true);
    expect(std.mem.eql(u8, eraseLine(), "\x1b[K")).toBe(true);
    expect(std.mem.eql(u8, gotoSOL(), "\r")).toBe(true);
    expect(std.mem.eql(u8, beep(), "\x07")).toBe(true);
    expect(std.mem.eql(u8, hideCursor(), "\x1b[?25l")).toBe(true);
    expect(std.mem.eql(u8, showCursor(), "\x1b[?25h")).toBe(true);
});

test("console-control-strings: colors and styles", () => {
    const alloc = std.testing.allocator;

    expect(try colorNameToCode("reset")).toBe(0);
    expect(try colorNameToCode("bold")).toBe(1);
    expect(try colorNameToCode("red")).toBe(31);
    expect(try colorNameToCode("bgBrightWhite")).toBe(107);

    const c1 = try colorSingle(alloc, "green");
    defer alloc.free(c1);
    expect(std.mem.eql(u8, c1, "\x1b[32m")).toBe(true);

    const names: [3][]const u8 = ["bold", "red", "bgYellow"];
    const c2 = try color(alloc, &names);
    defer alloc.free(c2);
    expect(std.mem.eql(u8, c2, "\x1b[1;31;43m")).toBe(true);

    let got_err = false;
    * = colorNameToCode("notAColor") catch {
        got_err = true;
    };
    expect(got_err).toBe(true);
});
