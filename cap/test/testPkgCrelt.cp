// Tests for crelt (npm/crelt@1.0.7)
const std = @import("std");
import { test, expect } from "cap:test";
import { Attr, Element, Child, crelt, add } from "crelt";

test("crelt: creates element with attributes, text, nested elements, and child lists", () => {
    const alloc = std.testing.allocator;
    const span_children: [1]Child = [Child { text: "world" }];
    const span = try crelt(alloc, "span", &[], &span_children);
    const nested: [2]Child = [
        Child { text: "!" },
        Child {},
    ];
    const attrs: [2]Attr = [
        Attr { name: "id", value: "greeting" },
        Attr { name: "class", value: "hero" },
    ];
    const children: [3]Child = [
        Child { text: "Hello " },
        Child { element: span },
        Child { list: &nested },
    ];
    const div = try crelt(alloc, "div", &attrs, &children);
    defer {
        div.deinit(alloc);
        alloc.destroy(div);
    }

    expect(std.mem.eql(u8, div.tag, "div")).toBe(true);
    expect(div.is_text).toBe(false);
    expect(std.mem.eql(u8, div.getAttribute("id").?, "greeting")).toBe(true);
    expect(std.mem.eql(u8, div.getAttribute("class").?, "hero")).toBe(true);
    expect(div.getAttribute("missing") == null).toBe(true);

    expect(div.children.items.len).toBe(3);
    expect(div.children.items[0].is_text).toBe(true);
    expect(std.mem.eql(u8, div.children.items[0].text, "Hello ")).toBe(true);
    expect(std.mem.eql(u8, div.children.items[1].tag, "span")).toBe(true);
    expect(div.children.items[1].children.items.len).toBe(1);
    expect(std.mem.eql(u8, div.children.items[1].children.items[0].text, "world")).toBe(true);
    expect(std.mem.eql(u8, div.children.items[2].text, "!")).toBe(true);

    try add(alloc, div, Child { text: " end" });
    expect(div.children.items.len).toBe(4);
});
