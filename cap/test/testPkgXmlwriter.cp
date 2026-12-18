// Tests for xmlwriter (crates.io/xmlwriter@0.1.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { Indent, Options, XmlWriter, XmlWriterError } from "xmlwriter";

test("xmlwriter: basic SVG document with single quotes and formatting", () => {
    const alloc = std.testing.allocator;
    let w = XmlWriter.init(alloc, Options {
        use_single_quote: true,
        indent: .{ .spaces = 4 },
        attributes_indent: .none,
    });
    defer w.deinit();

    try w.startElement("svg");
    try w.writeAttribute("xmlns", "http://www.w3.org/2000/svg");
    try w.writeAttributeFmt("viewBox", "{d} {d} {d} {d}", .{ 0, 0, 128, 128 });
    try w.startElement("text");
    try w.writeAttributeInt("x", 10);
    try w.writeAttributeInt("y", 20);
    try w.writeTextFmt("length is {d}", .{ 5 });

    const out = try w.endDocument();
    defer alloc.free(out);

    const expected =
        "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 128 128'>\n" ++
        "    <text x='10' y='20'>\n" ++
        "        length is 5\n" ++
        "    </text>\n" ++
        "</svg>\n";
    expect(std.mem.eql(u8, out, expected)).toBe(true);
});

test("xmlwriter: declaration, comment, and auto-closing elements", () => {
    const alloc = std.testing.allocator;
    let w = XmlWriter.init(alloc, Options.default());
    defer w.deinit();

    try w.writeDeclaration();
    expect(w.writeDeclaration() == XmlWriterError.DeclarationAlreadyWritten).toBe(true);

    try w.writeComment("generated");
    try w.startElement("svg");
    try w.startElement("g");
    try w.startElement("rect");
    const out = try w.endDocument();
    defer alloc.free(out);

    const expected =
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"no\"?>\n" ++
        "<!--generated-->\n" ++
        "<svg>\n" ++
        "    <g>\n" ++
        "        <rect/>\n" ++
        "    </g>\n" ++
        "</svg>\n";
    expect(std.mem.eql(u8, out, expected)).toBe(true);
});

test("xmlwriter: attribute and text escaping", () => {
    const alloc = std.testing.allocator;
    let w = XmlWriter.init(alloc, Options {
        use_single_quote: false,
        indent: .none,
        attributes_indent: .none,
    });
    defer w.deinit();

    try w.startElement("p");
    try w.writeAttribute("title", "a \"quoted\" 'value'");
    try w.writeText("1 < 2 < 3");
    const out = try w.endDocument();
    defer alloc.free(out);

    expect(std.mem.eql(u8, out, "<p title=\"a &quot;quoted&quot; 'value'\">1 &lt; 2 &lt; 3</p>")).toBe(true);
});

test("xmlwriter: preserve whitespaces and attributes_indent", () => {
    const alloc = std.testing.allocator;
    let w = XmlWriter.init(alloc, Options {
        use_single_quote: false,
        indent: .{ .spaces = 4 },
        attributes_indent: .{ .spaces = 2 },
    });
    defer w.deinit();

    try w.startElement("svg");
    try w.startElement("rect");
    try w.writeAttribute("fill", "red");
    try w.writeAttribute("stroke", "black");
    try w.endElement();
    try w.startElement("p");
    w.setPreserveWhitespaces(true);
    try w.writeText("inline");
    try w.endElement();
    w.setPreserveWhitespaces(false);

    const out = try w.endDocument();
    defer alloc.free(out);

    const expected =
        "<svg>\n" ++
        "    <rect\n" ++
        "      fill=\"red\"\n" ++
        "      stroke=\"black\"/>\n" ++
        "    <p>inline</p>\n" ++
        "</svg>\n";
    expect(std.mem.eql(u8, out, expected)).toBe(true);
});

test("xmlwriter: writeAttributeRaw and state validation", () => {
    const alloc = std.testing.allocator;
    let w = XmlWriter.init(alloc, Options { indent: .none });
    defer w.deinit();

    expect(w.writeAttribute("x", "1") == XmlWriterError.NotInAttributesState).toBe(true);
    expect(w.writeText("hi") == XmlWriterError.NotInElement).toBe(true);

    const Ctx = struct { data: []const u8 };
    const writer_fn = struct {
        static fn call(c: Ctx, a: std.mem.Allocator, buf: *std.ArrayList(u8)) !void {
            try buf.appendSlice(a, c.data);
        }
    }.call;

    try w.startElement("path");
    try w.writeAttributeRaw("d", Ctx { data: "M 10 \"20\" L 30" }, writer_fn);
    const out = try w.endDocument();
    defer alloc.free(out);
    expect(std.mem.eql(u8, out, "<path d=\"M 10 &quot;20&quot; L 30\"/>")).toBe(true);
});
