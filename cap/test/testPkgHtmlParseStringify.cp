// cap/test/testPkgHtmlParseStringify.cp — Tests for html-parse-stringify package
const std = @import("std");
import { test, expect } from "cap:test";
import { parse, stringify, parseTag, isVoidElement, ParseOptions, HTML } from "html-parse-stringify";

test("html-parse-stringify: parse and stringify roundtrip with attrs and void elements", () => {
    const alloc = std.testing.allocator;
    const html = "<div class=\"hero\" data-x=a=b disabled>Hello <b>world</b><br/></div>";

    let doc = try parse(alloc, html, ParseOptions{});
    defer doc.deinit();

    expect(doc.count()).toBe(1);
    const root = doc.slice()[0];
    expect(root.node_type == .tag).toBe(true);
    expect(std.mem.eql(u8, root.name, "div")).toBe(true);
    expect(std.mem.eql(u8, root.getAttr("class").?, "hero")).toBe(true);
    expect(std.mem.eql(u8, root.getAttr("data-x").?, "a=b")).toBe(true);
    expect(root.hasAttr("disabled")).toBe(true);
    expect(root.getAttr("disabled") == null).toBe(true);

    const out = try stringify(alloc, doc.slice());
    defer alloc.free(out);
    expect(std.mem.eql(u8, out, "<div class=\"hero\" data-x=\"a=b\" disabled>Hello <b>world</b><br/></div>")).toBe(true);
});

test("html-parse-stringify: doctype, comments, script raw-text, and case-sensitive void elements", () => {
    const alloc = std.testing.allocator;

    expect(isVoidElement("br")).toBe(true);
    expect(isVoidElement("Br")).toBe(false);
    expect(isVoidElement("!DOCTYPE")).toBe(true);

    const html = "<!DOCTYPE html><!-- note --><script>if (a < b) {}</script>";
    let doc = try HTML.parseHtml(alloc, html, ParseOptions{});
    defer doc.deinit();

    expect(doc.count()).toBe(3);
    expect(doc.slice()[0].void_element).toBe(true);
    expect(doc.slice()[1].node_type == .comment).toBe(true);
    expect(std.mem.eql(u8, doc.slice()[1].comment, " note ")).toBe(true);
    expect(doc.slice()[2].children.items.len).toBe(1);
    expect(std.mem.eql(u8, doc.slice()[2].children.items[0].content, "if (a < b) {}")).toBe(true);

    const out = try HTML.stringifyHtml(alloc, doc.slice());
    defer alloc.free(out);
    expect(std.mem.eql(u8, out, html)).toBe(true);
});

test("html-parse-stringify: allowedTags option and parseTag", () => {
    const alloc = std.testing.allocator;
    const allowed: [1][]const u8 = ["b"];
    let doc = try parse(alloc, "Use <10 and <b>bold</b>", ParseOptions{ .allowed_tags = &allowed });
    defer doc.deinit();

    const out = try stringify(alloc, doc.slice());
    defer alloc.free(out);
    expect(std.mem.eql(u8, out, "Use <10 and <b>bold</b>")).toBe(true);

    const tag_node = try parseTag(alloc, "<input type=\"text\" disabled/>");
    defer {
        tag_node.deinit(alloc);
        alloc.destroy(tag_node);
    }
    expect(tag_node.void_element).toBe(true);
    expect(std.mem.eql(u8, tag_node.name, "input")).toBe(true);
});
