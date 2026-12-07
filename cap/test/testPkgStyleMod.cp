// Tests for style-mod (npm/style-mod@4.1.5)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    StyleEntry,
    StyleModError,
    StyleModule,
    StyleOptions,
    StyleSet,
    splitSelector,
} from "style-mod";

test("style-mod: camelCase, custom props, underscore fallback, & nesting, and prefixing", () => {
    const alloc = std.testing.allocator;
    const hover_decls: [1]StyleEntry = [StyleEntry.decl("color", "blue")];
    const btn_children: [4]StyleEntry = [
        StyleEntry.decl("fontWeight", "bold"),
        StyleEntry.decl("display_1", "flex"),
        StyleEntry.decl("--accentColor", "red"),
        StyleEntry.block("&:hover", &hover_decls),
    ];
    const spec: [1]StyleEntry = [StyleEntry.block(".btn, .link", &btn_children)];
    let mod = try StyleModule.init(alloc, &spec, StyleOptions { prefix: ".cm-scope " });
    defer mod.deinit(alloc);

    const css = try mod.getRules(alloc);
    defer alloc.free(css);
    const expected =
        ".cm-scope .btn:hover, .cm-scope .link:hover {color: blue;}\n" ++
        ".cm-scope .btn, .cm-scope .link {font-weight: bold; display: flex; --accentColor: red;}";
    expect(std.mem.eql(u8, css, expected)).toBe(true);
});

test("style-mod: @media, @keyframes, bodyless @import, and splitSelector", () => {
    const alloc = std.testing.allocator;
    const parts = try splitSelector(alloc, "a[title=\"x,y\"], .b:not(.c, .d)");
    defer {
        for (p of parts) alloc.free(p);
        alloc.free(parts);
    }
    expect(parts.len).toBe(2);
    expect(std.mem.eql(u8, parts[0], "a[title=\"x,y\"]")).toBe(true);
    expect(std.mem.eql(u8, parts[1], ".b:not(.c, .d)")).toBe(true);

    const from_decls: [1]StyleEntry = [StyleEntry.decl("opacity", "0")];
    const to_decls: [1]StyleEntry = [StyleEntry.decl("opacity", "1")];
    const kf_children: [2]StyleEntry = [
        StyleEntry.block("from", &from_decls),
        StyleEntry.block("to", &to_decls),
    ];
    const media_inner: [1]StyleEntry = [StyleEntry.decl("padding", "4px")];
    const media_children: [1]StyleEntry = [StyleEntry.block(".box", &media_inner)];
    const spec: [3]StyleEntry = [
        StyleEntry.atEmpty("@import \"base.css\""),
        StyleEntry.block("@keyframes fade", &kf_children),
        StyleEntry.block("@media (min-width: 400px)", &media_children),
    ];
    let mod = try StyleModule.init(alloc, &spec, StyleOptions { prefix: ".p " });
    defer mod.deinit(alloc);
    const css = try mod.getRules(alloc);
    defer alloc.free(css);
    const expected =
        "@import \"base.css\";\n" ++
        "@keyframes fade {from {opacity: 0;} to {opacity: 1;}}\n" ++
        "@media (min-width: 400px) {.p .box {padding: 4px;}}";
    expect(std.mem.eql(u8, css, expected)).toBe(true);
});

test("style-mod: newName uniqueness and StyleSet mount ordering", () => {
    const alloc = std.testing.allocator;
    const n1 = try StyleModule.newName(alloc);
    defer alloc.free(n1);
    const n2 = try StyleModule.newName(alloc);
    defer alloc.free(n2);
    expect(!std.mem.eql(u8, n1, n2)).toBe(true);

    const d1: [1]StyleEntry = [StyleEntry.decl("color", "red")];
    const d2: [1]StyleEntry = [StyleEntry.decl("color", "green")];
    const s1: [1]StyleEntry = [StyleEntry.block(".a", &d1)];
    const s2: [1]StyleEntry = [StyleEntry.block(".b", &d2)];
    let m1 = try StyleModule.init(alloc, &s1, StyleOptions {});
    defer m1.deinit(alloc);
    let m2 = try StyleModule.init(alloc, &s2, StyleOptions {});
    defer m2.deinit(alloc);

    let set = StyleSet.init();
    defer set.deinit(alloc);
    try set.setNonce(alloc, "abc123");
    const first_batch: [2]*const StyleModule = [&m1, &m2];
    expect(try set.mount(alloc, &first_batch)).toBe(true);
    expect(try set.mount(alloc, &first_batch)).toBe(false);

    // Reorder m2 before m1
    const reversed: [2]*const StyleModule = [&m2, &m1];
    expect(try set.mount(alloc, &reversed)).toBe(true);
    const rendered = try set.renderText(alloc);
    defer alloc.free(rendered);
    expect(std.mem.eql(u8, rendered, ".b {color: green;}\n.a {color: red;}\n")).toBe(true);
});
