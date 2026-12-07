// Tests for ansi-html-community (npm/ansi-html-community@0.0.8)
const std = @import("std");
import { test, expect } from "cap:test";
import { AnsiHtml, ColorOverrides, ansiHtml } from "ansi-html-community";

test("ansi-html-community: plain text and basic SGR tags", () => {
    const alloc = std.testing.allocator;

    const plain = try ansiHtml(alloc, "hello world");
    defer alloc.free(plain);
    expect(std.mem.eql(u8, plain, "hello world")).toBe(true);

    const red = try ansiHtml(alloc, "\x1b[31merror\x1b[39m");
    defer alloc.free(red);
    expect(std.mem.eql(u8, red, "<span style=\"color:#ff0000;\">error</span>")).toBe(true);

    const bold_italic = try ansiHtml(alloc, "\x1b[1m\x1b[3mhi\x1b[23m\x1b[22m");
    defer alloc.free(bold_italic);
    expect(std.mem.eql(u8, bold_italic, "<span style=\"font-weight:bold;\"><i>hi</i></span>")).toBe(true);

    const unclosed = try ansiHtml(alloc, "\x1b[32munclosed");
    defer alloc.free(unclosed);
    expect(std.mem.eql(u8, unclosed, "<span style=\"color:#209805;\">unclosed</span>")).toBe(true);
});

test("ansi-html-community: custom colors and reset", () => {
    const alloc = std.testing.allocator;
    let conv = AnsiHtml.init();
    conv.setColors(ColorOverrides{ red: "aa0000", darkgrey: "444" });

    const r1 = try conv.convert(alloc, "\x1b[31mhi\x1b[39m \x1b[90mdim\x1b[39m");
    defer alloc.free(r1);
    expect(std.mem.eql(u8, r1, "<span style=\"color:#aa0000;\">hi</span> <span style=\"color:#444;\">dim</span>")).toBe(true);

    conv.reset();
    const r2 = try conv.convert(alloc, "\x1b[31mhi\x1b[39m");
    defer alloc.free(r2);
    expect(std.mem.eql(u8, r2, "<span style=\"color:#ff0000;\">hi</span>")).toBe(true);
});
