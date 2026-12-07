// Tests for cssom (npm/cssom@0.5.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    parse,
    insertRule,
    clone,
    CSSStyleRule,
    CSSStyleDeclaration,
    CSSValueExpression,
    MediaList,
    MatcherList,
    STYLE_RULE,
    IMPORT_RULE,
    MEDIA_RULE,
    FONT_FACE_RULE,
    KEYFRAMES_RULE,
    SUPPORTS_RULE,
    DOCUMENT_RULE,
    HOST_RULE,
} from "cssom";

test("cssom: parse style rules, !important, comments, strings, and serialization", () => {
    const alloc = std.testing.allocator;
    const css =
        "/* header */\n" ++
        "body { margin: 0; color: #333 !important; content: \"a:b;c\"; }\n" ++
        "@import url(print.css) print, screen;\n" ++
        "@font-face { font-family: 'Inter'; src: url(inter.woff2); }\n";

    let sheet = try parse(alloc, css);
    defer sheet.deinit();

    expect(sheet.css_rules.items.len == 3).toBe(true);
    expect(sheet.css_rules.items[0].ruleType() == STYLE_RULE).toBe(true);
    expect(sheet.css_rules.items[1].ruleType() == IMPORT_RULE).toBe(true);
    expect(sheet.css_rules.items[2].ruleType() == FONT_FACE_RULE).toBe(true);

    const sr = sheet.css_rules.items[0].style_rule.?;
    expect(std.mem.eql(u8, sr.selector_text, "body")).toBe(true);
    expect(std.mem.eql(u8, sr.style.getPropertyValue("margin"), "0")).toBe(true);
    expect(std.mem.eql(u8, sr.style.getPropertyValue("color"), "#333")).toBe(true);
    expect(std.mem.eql(u8, sr.style.getPropertyPriority("color"), "important")).toBe(true);
    expect(std.mem.eql(u8, sr.style.getPropertyValue("content"), "\"a:b;c\"")).toBe(true);

    const imp = sheet.css_rules.items[1].import_rule.?;
    expect(std.mem.eql(u8, imp.href, "print.css")).toBe(true);
    expect(imp.media.len() == 2).toBe(true);

    const serialized = try sheet.css_rules.items[0].cssText(alloc);
    defer alloc.free(serialized);
    expect(std.mem.eql(u8, serialized, "body {margin: 0; color: #333 !important; content: \"a:b;c\";}")).toBe(true);
});

test("cssom: @media, nested @supports, @keyframes, @-moz-document, @host, insertRule, deleteRule, clone", () => {
    const alloc = std.testing.allocator;
    const css =
        "@media screen and (min-width: 600px) { @supports (display: grid) { .grid { display: grid; } } }\n" ++
        "@-webkit-keyframes fade { from { opacity: 0; } to { opacity: 1; } }\n" ++
        "@-moz-document domain(example.com) { a { color: blue; } }\n" ++
        "@host { div { padding: 4px; } }\n";

    let sheet = try parse(alloc, css);
    defer sheet.deinit();

    expect(sheet.css_rules.items.len == 4).toBe(true);
    expect(sheet.css_rules.items[0].ruleType() == MEDIA_RULE).toBe(true);
    expect(sheet.css_rules.items[1].ruleType() == KEYFRAMES_RULE).toBe(true);
    expect(sheet.css_rules.items[2].ruleType() == DOCUMENT_RULE).toBe(true);
    expect(sheet.css_rules.items[3].ruleType() == HOST_RULE).toBe(true);

    const media = sheet.css_rules.items[0].media_rule.?;
    expect(media.css_rules.items.len == 1).toBe(true);
    expect(media.css_rules.items[0].ruleType() == SUPPORTS_RULE).toBe(true);

    const kf = sheet.css_rules.items[1].keyframes_rule.?;
    expect(std.mem.eql(u8, kf.vendor_prefix, "-webkit-")).toBe(true);
    expect(std.mem.eql(u8, kf.name, "fade")).toBe(true);
    expect(kf.css_rules.items.len == 2).toBe(true);

    // insertRule, deleteRule, and deep clone
    * = try insertRule(&sheet, "h1 { font-size: 2rem; }", 0);
    expect(sheet.css_rules.items.len == 5).toBe(true);

    let cloned = try clone(alloc, &sheet);
    defer cloned.deinit();
    expect(cloned.css_rules.items.len == 5).toBe(true);

    try sheet.deleteRule(0);
    expect(sheet.css_rules.items.len == 4).toBe(true);
    expect(cloned.css_rules.items.len == 5).toBe(true);

    // CSSStyleRule.parse + CSSValueExpression
    let sr = try CSSStyleRule.parse(alloc, "p { line-height: 1.5; }");
    defer sr.deinit();
    expect(std.mem.eql(u8, sr.style.getPropertyValue("line-height"), "1.5")).toBe(true);

    const expr_src = "expression(a > 1 ? '10px' : 'auto')";
    const expr = CSSValueExpression.init(expr_src, 10);
    const res = try expr.parse(alloc);
    defer alloc.free(res.expression);
    expect(std.mem.eql(u8, res.expression, "(a > 1 ? '10px' : 'auto')")).toBe(true);
});
