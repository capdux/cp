// Tests for stylehacks (npm/stylehacks@9.0.8)
const std = @import("std");
import { test, expect } from "cap:test";
import { CssNode, Stylehacks, makeRule, makeDecl, makeAtRule, detect, freeFindings } from "stylehacks";

test("stylehacks: detect all selector, property, value, and media query hacks", () => {
    const alloc = std.testing.allocator;

    // Selector hacks
    expect(try detect(alloc, makeRule("* html h1", null))).toBe(true);
    expect(try detect(alloc, makeRule("html:first-child h1", null))).toBe(true);
    expect(try detect(alloc, makeRule("body:empty h1", null))).toBe(true);
    expect(try detect(alloc, makeRule("html > body h1", "html > /* comment */ body h1"))).toBe(true);
    expect(try detect(alloc, makeRule("h1,", null))).toBe(true);
    expect(try detect(alloc, makeRule("h1", null))).toBe(false);
    expect(try detect(alloc, makeRule("--my-mixin:", null))).toBe(false);

    // Property & value hacks
    expect(try detect(alloc, makeDecl("_color", "red", null))).toBe(true);
    expect(try detect(alloc, makeDecl("*color", "red", null))).toBe(true);
    expect(try detect(alloc, makeDecl("-color", "red", null))).toBe(true);
    expect(try detect(alloc, makeDecl("--custom-var", "red", null))).toBe(false);
    expect(try detect(alloc, makeDecl("-webkit-box-flex", "1", null))).toBe(false);
    expect(try detect(alloc, makeDecl("color", "red\\9", null))).toBe(true);
    expect(try detect(alloc, makeDecl("color", "red !ie", null))).toBe(true);
    expect(try detect(alloc, makeDecl("color", "red", null))).toBe(false);

    // Media query hacks
    expect(try detect(alloc, makeAtRule("media", "\\0screen"))).toBe(true);
    expect(try detect(alloc, makeAtRule("media", "\\0screen\\,screen\\9"))).toBe(true);
    expect(try detect(alloc, makeAtRule("media", "screen\\9"))).toBe(true);
    expect(try detect(alloc, makeAtRule("media", "screen and (min-width: 600px)"))).toBe(false);
});

test("stylehacks: browser-targeted filtering preserves hacks for supported browsers", () => {
    const alloc = std.testing.allocator;
    const nodes = [
        makeRule("h1", null),
        makeRule("* html h1", null),
        makeDecl("_color", "red", null),
        makeAtRule("media", "\\0screen"),
    ];

    // Modern browsers: all 3 IE hacks are obsolete and removed
    const empty_b: [0][]const u8 = [];
    let modern = try Stylehacks.init(alloc, &empty_b);
    defer modern.deinit();
    const modern_findings = try modern.analyze(alloc, nodes);
    defer freeFindings(alloc, modern_findings);
    expect(modern_findings.len).toBe(3);

    const clean = try modern.filterCleanNodes(alloc, nodes);
    defer alloc.free(clean);
    expect(clean.len).toBe(1);
    expect(clean[0].selector).toBe("h1");

    // Targeting IE 6: * html and _color are kept, while IE 8 \0screen is removed
    const ie6_b: [1][]const u8 = ["ie 6"];
    let ie6 = try Stylehacks.init(alloc, &ie6_b);
    defer ie6.deinit();
    const ie6_clean = try ie6.filterCleanNodes(alloc, nodes);
    defer alloc.free(ie6_clean);
    expect(ie6_clean.len).toBe(3);
});
