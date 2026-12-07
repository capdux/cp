// Tests for dom-converter (npm/dom-converter@0.2.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { JsonParser } from "cap:json";
import { parseTag, sanitize, objectToDom, domToMarkup, object2markup } from "dom-converter";

test("dom-converter: parseTag extracts tag name, id, and multiple classes", () => {
    let arena = std.heap.ArenaAllocator.init(std.testing.allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    const parsed = try parseTag(alloc, "div#hero.card.primary");
    expect(std.mem.eql(u8, parsed.name, "div")).toBe(true);
    expect(std.mem.eql(u8, parsed.attribs.id.?, "hero")).toBe(true);
    expect(std.mem.eql(u8, parsed.attribs.class_name.?, "card primary")).toBe(true);
});

test("dom-converter: objectToDom builds parent/sibling links and serializes markup", () => {
    let arena = std.heap.ArenaAllocator.init(std.testing.allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    const raw = "{\"div#app.main\":[{\"h1.title\":\"Hello\"},{\"p\":42},\"tail\"]}";
    let parser = JsonParser.init(alloc, raw);
    const input = try parser.parse();

    const sane = try sanitize(alloc, input);
    expect(sane.isArray()).toBe(true);

    const dom = try objectToDom(alloc, input);
    expect(dom.len).toBe(1);
    const root = dom[0];
    expect(root.node_type == .Tag).toBe(true);
    expect(std.mem.eql(u8, root.name, "div")).toBe(true);
    expect(root.children.len).toBe(3);

    const h1 = root.children[0];
    const p = root.children[1];
    const text = root.children[2];
    expect(h1.parent.? == root).toBe(true);
    expect(h1.next.? == p).toBe(true);
    expect(p.prev.? == h1).toBe(true);
    expect(text.node_type == .Text).toBe(true);
    expect(std.mem.eql(u8, text.data, "tail")).toBe(true);

    const html = try domToMarkup(alloc, dom);
    expect(std.mem.eql(u8, html, "<div id=\"app\" class=\"main\"><h1 class=\"title\">Hello</h1><p>42</p>tail</div>")).toBe(true);

    const direct = try object2markup(alloc, input);
    expect(std.mem.eql(u8, direct, html)).toBe(true);
});
