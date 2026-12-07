// Tests for anser (npm/anser@2.3.6)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    ANSI_COLORS,
    Anser,
    AnserOptions,
    AnserJsonEntry,
    freeJsonEntries,
    escapeForHtml,
    linkify,
    ansiToHtml,
    ansiToJson,
    ansiToText,
} from "anser";

test("anser: escapeForHtml, linkify, and ansiToText", () => {
    const alloc = std.testing.allocator;

    expect(ANSI_COLORS.len == 2).toBe(true);

    const esc = try escapeForHtml(alloc, "<span class=\"a\">&</span>");
    defer alloc.free(esc);
    expect(std.mem.eql(u8, esc, "&lt;span class=&quot;a&quot;&gt;&amp;&lt;/span&gt;")).toBe(true);

    const linked = try linkify(alloc, "Visit https://example.com/a?b=1&amp;c=2 now");
    defer alloc.free(linked);
    expect(std.mem.eql(u8, linked, "Visit <a href=\"https://example.com/a?b=1&amp;c=2\">https://example.com/a?b=1&amp;c=2</a> now")).toBe(true);

    const plain = try ansiToText(alloc, "\x1b[31mHello\x1b[0m \x1b[1;32mWorld\x1b[0m");
    defer alloc.free(plain);
    expect(std.mem.eql(u8, plain, "Hello World")).toBe(true);
});

test("anser: ansiToHtml inline styles, CSS classes, 256-color, truecolor, and reverse", () => {
    const alloc = std.testing.allocator;

    const html_style = try ansiToHtml(alloc, "\x1b[31;1mErr\x1b[0m", AnserOptions {});
    defer alloc.free(html_style);
    expect(std.mem.eql(u8, html_style, "<span style=\"color:rgb(187, 0, 0);font-weight:bold\">Err</span>")).toBe(true);

    const html_class = try ansiToHtml(alloc, "\x1b[32;4mOk\x1b[0m", AnserOptions { use_classes: true });
    defer alloc.free(html_class);
    expect(std.mem.eql(u8, html_class, "<span class=\"ansi-green-fg ansi-underline\">Ok</span>")).toBe(true);

    // 256-color palette
    const html_pal = try ansiToHtml(alloc, "\x1b[38;5;196mRed256\x1b[0m", AnserOptions {});
    defer alloc.free(html_pal);
    expect(std.mem.eql(u8, html_pal, "<span style=\"color:rgb(255, 0, 0)\">Red256</span>")).toBe(true);

    // Truecolor with classes
    const html_tc = try ansiToHtml(alloc, "\x1b[38;2;10;20;30mTC\x1b[0m", AnserOptions { use_classes: true });
    defer alloc.free(html_tc);
    expect(std.mem.eql(u8, html_tc, "<span class=\"ansi-truecolor-fg\" data-ansi-truecolor-fg=\"10, 20, 30\">TC</span>")).toBe(true);

    // Reverse decoration
    const html_rev = try ansiToHtml(alloc, "\x1b[7mInv\x1b[0m", AnserOptions {});
    defer alloc.free(html_rev);
    expect(std.mem.eql(u8, html_rev, "<span style=\"color:rgb(0, 0, 0);background-color:rgb(255,255,255)\" data-ansi-is-inverted=\"true\">Inv</span>")).toBe(true);
});

test("anser: ansiToJson with remove_empty and clearLine", () => {
    const alloc = std.testing.allocator;

    const entries = try ansiToJson(alloc, "\x1b[34mBlue\x1b[0m\r", AnserOptions { remove_empty: true });
    defer freeJsonEntries(alloc, entries);

    expect(entries.len == 2).toBe(true);
    expect(std.mem.eql(u8, entries[0].content, "Blue")).toBe(true);
    expect(std.mem.eql(u8, entries[0].fg.?, "0, 0, 187")).toBe(true);
    expect(entries[0].clearLine).toBe(true);
    expect(entries[0].was_processed).toBe(true);
    expect(std.mem.eql(u8, entries[1].content, "\r")).toBe(true);
    expect(!entries[1].was_processed).toBe(true);
});
