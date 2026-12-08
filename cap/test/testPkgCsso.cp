import {
    minify,
    minifyBlock,
    MinifyOptions,
    CssCommentsMode,
    CssUsageData,
    syntaxParse,
    version,
} from "../../packages/csso/src/index.cp";
const std = @import("std");

fn main(): !void {
    const alloc: std.mem.Allocator = std.heap.page_allocator;
    try std.testing.expectEqualStrings("5.0.5", version);

    // 1. Color, number, dimension, font-weight, url, border, keyframes compression
    const css1 =
        "/* regular comment */ /*! keep me */ " ++
        ".a { color: #ff0000; background-color: white; margin: 10px 20px 10px 20px; " ++
        "padding: 0px 0.50em; font-weight: bold; border: none; background-image: url(\"img/a.png\"); } " ++
        "@keyframes fade { from { opacity: 0.0; } 100% { opacity: 1.00; } }";
    const r1 = try minify(alloc, css1, MinifyOptions{});
    try std.testing.expect(std.mem.indexOf(u8, r1.css, "/*! keep me */") != null);
    try std.testing.expect(std.mem.indexOf(u8, r1.css, "regular comment") == null);
    try std.testing.expect(std.mem.indexOf(u8, r1.css, "color:red") != null);
    try std.testing.expect(std.mem.indexOf(u8, r1.css, "background-color:#fff") != null);
    try std.testing.expect(std.mem.indexOf(u8, r1.css, "margin:10px 20px") != null);
    try std.testing.expect(std.mem.indexOf(u8, r1.css, "padding:0 .5em") != null);
    try std.testing.expect(std.mem.indexOf(u8, r1.css, "font-weight:700") != null);
    try std.testing.expect(std.mem.indexOf(u8, r1.css, "border:0") != null);
    try std.testing.expect(std.mem.indexOf(u8, r1.css, "url(img/a.png)") != null);
    try std.testing.expect(std.mem.indexOf(u8, r1.css, "0%{opacity:0}to{opacity:1}") != null);

    // 2. Structural optimization: merge identical selectors, deduplicate overridden props, collapse shorthands
    const css2 =
        ".btn { color: #000000; margin-top: 4px; margin-right: 4px; margin-bottom: 4px; margin-left: 4px; } " ++
        ".btn { color: #ffffff; } " ++
        ".empty { } " ++
        ".x { display: flex; } .y { display: flex; }";
    const r2 = try minify(alloc, css2, MinifyOptions{ .restructure = true });
    try std.testing.expectEqualStrings(".btn{margin:4px;color:#fff}.x,.y{display:flex}", r2.css);

    // 3. RGB / HSL color compression & media query merging
    const css3 =
        "@media (min-width: 600px) { .a { color: rgb(255, 0, 0); } } " ++
        "@media (min-width: 600px) { .b { color: hsl(120, 100%, 50%); } }";
    const r3 = try minify(alloc, css3, MinifyOptions{ .restructure = true });
    try std.testing.expectEqualStrings("@media(min-width:600px){.a{color:red}.b{color:#0f0}}", r3.css);

    // 4. Usage filtering (whitelist classes) & comments: none
    const allow_cls: [1][]const u8 = .{ "used" };
    const r4 = try minify(alloc, "/*! banner */ .used { color: #000000; } .unused { color: red; }", MinifyOptions{
        .comments = CssCommentsMode.none,
        .usage = CssUsageData{ .classes = &allow_cls, .has_whitelist = true },
    });
    try std.testing.expectEqualStrings(".used{color:#000}", r4.css);

    // 5. minifyBlock (inline style attribute)
    const r5 = try minifyBlock(alloc, "color: #ffffff; color: #000000; padding: 0px 0px 0px 0px;", MinifyOptions{});
    try std.testing.expectEqualStrings("color:#000;padding:0", r5.css);

    // 6. AST parse check
    const ast = try syntaxParse(alloc, ".foo[type=\"text\"] { gap: 8px; }");
    try std.testing.expectEqual(@as(usize, 1), ast.nodes.len);
}
