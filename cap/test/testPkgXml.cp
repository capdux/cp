// Tests for xml (npm/xml@1.0.1)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Attr,
    DeclarationOptions,
    XmlElement,
    XmlNode,
    XmlOptions,
    escapeForXml,
    xml,
    xmlOne,
} from "../../packages/xml/src/index.cp";

test("xml: entity escaping and CDATA splitting", () => {
    const alloc = std.testing.allocator;
    const esc = try escapeForXml(alloc, "a & b < c > d \"e\" 'f'");
    defer alloc.free(esc);
    expect(std.mem.eql(u8, esc, "a &amp; b &lt; c &gt; d &quot;e&quot; &apos;f&apos;")).toBe(true);

    const cdata_children: [1]XmlNode = [XmlNode.cdata("hello ]]> world")];
    const doc = try xmlOne(alloc, XmlNode.el("note", &.{}, &cdata_children), XmlOptions {});
    defer alloc.free(doc);
    expect(std.mem.eql(u8, doc, "<note><![CDATA[hello ]]]]><![CDATA[> world]]></note>")).toBe(true);
});

test("xml: declaration, attributes, self-closing tags, and indentation", () => {
    const alloc = std.testing.allocator;
    const item_attrs: [1]Attr = [Attr.new("id", "1&2")];
    const items: [2]XmlNode = [
        XmlNode.elText("title", &item_attrs, "CP <Lang>"),
        XmlNode.empty("br", &.{}),
    ];
    const root = XmlNode.el("feed", &.{}, &items);
    const out = try xmlOne(alloc, root, XmlOptions {
        indent: "  ",
        declaration: DeclarationOptions { encoding: "UTF-8", standalone: "yes" },
    });
    defer alloc.free(out);
    const expected =
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n" ++
        "<feed>\n" ++
        "  <title id=\"1&amp;2\">CP &lt;Lang&gt;</title>\n" ++
        "  <br/>\n" ++
        "</feed>";
    expect(std.mem.eql(u8, out, expected)).toBe(true);
});

test("xml: XmlElement builder push and close", () => {
    const alloc = std.testing.allocator;
    let el = XmlElement.init("items");
    defer el.deinit(alloc);
    try el.pushAttr(alloc, "count", "2");
    try el.push(alloc, XmlNode.elText("item", &.{}, "first"));
    try el.close(alloc, XmlNode.elText("item", &.{}, "second"));
    const rendered = try el.render(alloc, XmlOptions {});
    defer alloc.free(rendered);
    expect(std.mem.eql(u8, rendered, "<items count=\"2\"><item>first</item><item>second</item></items>")).toBe(true);
});
