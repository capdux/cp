// Tests for node-html-parser (npm/node-html-parser@9.0.15)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    parse,
    valid,
    ParseOptions,
    Node,
    NodeType,
    matches,
    closest,
    querySelector,
    querySelectorAll,
} from "node-html-parser";

test("node-html-parser: basic parse, text, entity decoding, and valid()", () => {
    const alloc = std.testing.allocator;
    const html = "<ul id=\"list\" class=\"menu main\"><li>Hello &amp; World</li><li class=\"active\">Item 2</li></ul>";

    expect(try valid(alloc, html, ParseOptions.default())).toBe(true);
    expect(try valid(alloc, "<div><p>unclosed", ParseOptions.default())).toBe(false);

    let doc = try parse(alloc, html, ParseOptions.default());
    defer doc.deinit();

    const ul = doc.getElementById("list").?;
    expect(ul.class_list.contains("menu")).toBe(true);
    expect(ul.class_list.contains("main")).toBe(true);

    const first_li = (try doc.querySelector(alloc, "ul#list > li:first-child")).?;
    const txt = try first_li.text(alloc);
    defer alloc.free(txt);
    expect(std.mem.eql(u8, txt, "Hello & World")).toBe(true);

    const active = (try doc.querySelector(alloc, "li.active")).?;
    const active_txt = try active.text(alloc);
    defer alloc.free(active_txt);
    expect(std.mem.eql(u8, active_txt, "Item 2")).toBe(true);
});

test("node-html-parser: CSS selectors (attributes, combinators, pseudos, closest)", () => {
    const alloc = std.testing.allocator;
    const html =
        "<div id=\"app\" data-role=\"container\">" ++
        "  <a href=\"https://example.com/docs\" class=\"nav link\">Docs</a>" ++
        "  <span class=\"badge\">New</span>" ++
        "  <p class=\"note\">First</p>" ++
        "  <p class=\"note\">Second</p>" ++
        "</div>";

    let doc = try parse(alloc, html, ParseOptions.default());
    defer doc.deinit();

    const links = try doc.querySelectorAll(alloc, "a[href^=\"https://\"][class~=\"nav\"]");
    defer alloc.free(links);
    expect(links.len).toBe(1);

    const adj = (try doc.querySelector(alloc, "a + span.badge")).?;
    const adj_txt = try adj.text(alloc);
    defer alloc.free(adj_txt);
    expect(std.mem.eql(u8, adj_txt, "New")).toBe(true);

    const sibs = try doc.querySelectorAll(alloc, "a ~ p.note");
    defer alloc.free(sibs);
    expect(sibs.len).toBe(2);

    const anc = (try closest(alloc, sibs[0], "[data-role=\"container\"]")).?;
    expect(std.mem.eql(u8, anc.id_val, "app")).toBe(true);

    const not_badge = try doc.querySelectorAll(alloc, "#app > :not(.badge)");
    defer alloc.free(not_badge);
    expect(not_badge.len).toBe(3);
});

test("node-html-parser: implicit closing, void tags, comments, script raw text, structuredText", () => {
    const alloc = std.testing.allocator;
    const html =
        "<!-- header -->" ++
        "<DIV><p>Para 1<p>Para 2<br><img src=\"a.png\">" ++
        "<script>const x = 1 < 2 && 3 > 1;</script></DIV>";

    let doc = try parse(alloc, html, ParseOptions {
        lower_case_tag_name: true,
        comment: true,
        void_tag_closing_slash: true,
    });
    defer doc.deinit();

    expect(doc.root.firstChild().?.node_type == .COMMENT_NODE).toBe(true);

    const ps = try doc.getElementsByTagName(alloc, "p");
    defer alloc.free(ps);
    expect(ps.len).toBe(2);

    const img = (try doc.querySelector(alloc, "img")).?;
    const img_html = try img.outerHTML(alloc);
    defer alloc.free(img_html);
    expect(std.mem.eql(u8, img_html, "<img src=\"a.png\" />")).toBe(true);

    const script = (try doc.querySelector(alloc, "script")).?;
    const sc_txt = try script.text(alloc);
    defer alloc.free(sc_txt);
    expect(std.mem.eql(u8, sc_txt, "const x = 1 < 2 && 3 > 1;")).toBe(true);

    const st = try doc.structuredText(alloc);
    defer alloc.free(st);
    expect(std.mem.indexOf(u8, st, "Para 1\nPara 2") != null).toBe(true);
});

test("node-html-parser: DOM mutations (setAttribute, classList, setTextContent, clone)", () => {
    const alloc = std.testing.allocator;
    let doc = try parse(alloc, "<div id=\"box\" class=\"a\">old</div>", ParseOptions.default());
    defer doc.deinit();

    const a = doc.allocator();
    let box = doc.getElementById("box").?;
    * = try box.setAttribute(a, "data-x", "42");
    try box.setTextContent(a, "1 < 2 & 3");
    try box.class_list.add(a, "b");
    expect(box.class_list.contains("b")).toBe(true);
    expect(std.mem.eql(u8, box.getAttribute("data-x").?, "42")).toBe(true);

    const html_out = try box.innerHTML(alloc);
    defer alloc.free(html_out);
    expect(std.mem.eql(u8, html_out, "1 &lt; 2 &amp; 3")).toBe(true);

    const cloned = try box.clone(a);
    const cloned_txt = try cloned.text(alloc);
    defer alloc.free(cloned_txt);
    expect(std.mem.eql(u8, cloned_txt, "1 < 2 & 3")).toBe(true);
});
