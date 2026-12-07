// Tests for svg-parser (npm/svg-parser@2.1.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    parse,
    locate,
    cropLine,
    getSnippet,
    LocateOptions,
    SvgParseError,
} from "svg-parser";

test("svg-parser: parses basic svg with attributes, numbers, booleans, and children", () => {
    const alloc = std.testing.allocator;
    const svg =
        "<?xml version=\"1.0\"?>\n" ++
        "<svg width=\"100\" height=\"200\" viewBox=\"0 0 100 200\" focusable>\n" ++
        "  <!-- comment -->\n" ++
        "  <rect x=10 y=20 width=\"30\" height=\"40\" fill=\"red\" />\n" ++
        "  <text>Hello SVG</text>\n" ++
        "</svg>";

    let root = try parse(alloc, svg);
    defer root.destroy(alloc);

    expect(root.kind == .root).toBe(true);
    expect(root.children.items.len == 1).toBe(true);

    const svg_el = root.children.items[0];
    expect(svg_el.kind == .element).toBe(true);
    expect(std.mem.eql(u8, svg_el.tag_name.?, "svg")).toBe(true);
    expect(svg_el.metadata != null).toBe(true);

    expect(svg_el.getProperty("width").?.number == 100.0).toBe(true);
    expect(std.mem.eql(u8, svg_el.getProperty("viewBox").?.text, "0 0 100 200")).toBe(true);
    expect(svg_el.getProperty("focusable").?.boolean == true).toBe(true);

    expect(svg_el.children.items.len == 2).toBe(true);
    const rect = svg_el.children.items[0];
    expect(std.mem.eql(u8, rect.tag_name.?, "rect")).toBe(true);
    expect(rect.getProperty("x").?.number == 10.0).toBe(true);
    expect(std.mem.eql(u8, rect.getProperty("fill").?.text, "red")).toBe(true);

    const text_el = svg_el.children.items[1];
    expect(std.mem.eql(u8, text_el.tag_name.?, "text")).toBe(true);
    expect(std.mem.eql(u8, text_el.children.items[0].value.?, "Hello SVG")).toBe(true);
});

test("svg-parser: cdata, locate, cropLine, getSnippet, and parse errors", () => {
    const alloc = std.testing.allocator;

    let root = try parse(alloc, "<svg><style><![CDATA[.a{fill:blue}]]></style></svg>");
    defer root.destroy(alloc);
    const style = root.children.items[0].children.items[0];
    expect(style.children.items[0].kind == .cdata).toBe(true);
    expect(std.mem.eql(u8, style.children.items[0].value.?, ".a{fill:blue}")).toBe(true);

    const loc = locate("abc\ndef\nghi", 5, LocateOptions {}).?;
    expect(loc.line == 1).toBe(true);
    expect(loc.column == 1).toBe(true);

    const cropped = try cropLine(alloc, "\tabc", 2);
    defer alloc.free(cropped.line);
    expect(std.mem.eql(u8, cropped.line, "  abc")).toBe(true);
    expect(cropped.column == 3).toBe(true);

    const snip = try getSnippet(alloc, "line0\nline1\nline2", 1, 2);
    defer alloc.free(snip);
    expect(std.mem.indexOf(u8, snip, "  ^") != null).toBe(true);

    expect(parse(alloc, "<svg><rect></svg>") == SvgParseError.MismatchedClosingTag).toBe(true);
    expect(parse(alloc, "   \n\t  ") == SvgParseError.EmptyInput).toBe(true);
});
