// Tests for html-to-text (npm/html-to-text@10.0.1)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    convert,
    htmlToText,
    compile,
    Options,
    SelectorDef,
    SelectorFormat,
    FormatOptions,
} from "html-to-text";

test("html-to-text: headings, paragraphs, entities, script/style skipping", () => {
    const alloc = std.testing.allocator;
    const html = "<html><head><style>.x{color:red}</style><script>alert(1)</script></head><body><h1>Hello &amp; Welcome</h1><p>First   paragraph   here.</p><p>Second paragraph.</p></body></html>";
    const text = try convert(alloc, html, Options {});
    defer alloc.free(text);
    expect(std.mem.indexOf(u8, text, "HELLO & WELCOME") != null).toBe(true);
    expect(std.mem.indexOf(u8, text, "First paragraph here.") != null).toBe(true);
    expect(std.mem.indexOf(u8, text, "Second paragraph.") != null).toBe(true);
    expect(std.mem.indexOf(u8, text, "alert") == null).toBe(true);
    expect(std.mem.indexOf(u8, text, "color:red") == null).toBe(true);
});

test("html-to-text: anchors, images, blockquotes, pre, hr, br", () => {
    const alloc = std.testing.allocator;
    const html = "<p>Visit <a href=\"https://example.com\">Example</a><br>Line 2</p><img alt=\"Logo\" src=\"/logo.png\"><blockquote>Quoted line</blockquote><pre>  a  b\n  c</pre><hr>";
    const sels: [1]SelectorDef = .{
        SelectorDef {
            selector: "img",
            format: SelectorFormat.image_fmt,
            options: FormatOptions { base_url: "https://cdn.example.com" },
        },
    };
    const text = try htmlToText(alloc, html, Options { selectors: &sels, wordwrap: 40 });
    defer alloc.free(text);
    expect(std.mem.indexOf(u8, text, "Visit Example [https://example.com]") != null).toBe(true);
    expect(std.mem.indexOf(u8, text, "Logo [https://cdn.example.com/logo.png]") != null).toBe(true);
    expect(std.mem.indexOf(u8, text, "> Quoted line") != null).toBe(true);
    expect(std.mem.indexOf(u8, text, "  a  b") != null).toBe(true);
    expect(std.mem.indexOf(u8, text, "----------") != null).toBe(true);
});

test("html-to-text: unordered lists, ordered lists (numeric, alpha, roman), and wordwrap", () => {
    const alloc = std.testing.allocator;
    const html = "<ul><li>One</li><li>Two</li></ul><ol type=\"I\"><li>First</li><li>Second</li><li>Third</li><li>Fourth</li></ol><p>alpha beta gamma delta epsilon</p>";
    const text = try convert(alloc, html, Options { wordwrap: 15 });
    defer alloc.free(text);
    expect(std.mem.indexOf(u8, text, " * One") != null).toBe(true);
    expect(std.mem.indexOf(u8, text, " * Two") != null).toBe(true);
    expect(std.mem.indexOf(u8, text, " I.   First") != null).toBe(true);
    expect(std.mem.indexOf(u8, text, " IV.  Fourth") != null).toBe(true);
    expect(std.mem.indexOf(u8, text, "alpha beta\ngamma delta\nepsilon") != null).toBe(true);
});

test("html-to-text: dataTable formatter with colspan and compiled converter", () => {
    const alloc = std.testing.allocator;
    const sels: [1]SelectorDef = .{
        SelectorDef {
            selector: "table",
            format: SelectorFormat.data_table_fmt,
            options: FormatOptions { col_spacing: 2, row_spacing: 0, uppercase_header_cells: true, max_column_width: 40 },
        },
    };
    let conv = try compile(alloc, Options { selectors: &sels });
    defer conv.deinit();

    const html = "<table><thead><tr><th>Name</th><th>Role</th></tr></thead><tbody><tr><td>Alice</td><td>Admin</td></tr><tr><td colspan=\"2\">All Users</td></tr></tbody></table>";
    const text = try conv.convert(alloc, html);
    defer alloc.free(text);
    expect(std.mem.indexOf(u8, text, "NAME") != null).toBe(true);
    expect(std.mem.indexOf(u8, text, "ROLE") != null).toBe(true);
    expect(std.mem.indexOf(u8, text, "Alice") != null).toBe(true);
    expect(std.mem.indexOf(u8, text, "All Users") != null).toBe(true);
});
