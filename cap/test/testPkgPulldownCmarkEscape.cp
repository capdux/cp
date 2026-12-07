// Tests for pulldown-cmark-escape (crates.io/pulldown-cmark-escape@0.11.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    StringWriter,
    escapeHref,
    escapeHtml,
    escapeHtmlBodyText,
    escapeHrefToString,
    escapeHtmlToString,
    escapeHtmlBodyTextToString,
    computeSpecialMask,
} from "pulldown-cmark-escape";

test("pulldown-cmark-escape: href, html attr, and html body escaping", () => {
    const alloc = std.testing.allocator;

    const href_out = try escapeHrefToString(alloc, "&^_");
    defer alloc.free(href_out);
    expect(std.mem.eql(u8, href_out, "&amp;^_")).toBe(true);

    const attr_out = try escapeHtmlToString(alloc, "&^\"'_");
    defer alloc.free(attr_out);
    expect(std.mem.eql(u8, attr_out, "&amp;^&quot;&#39;_")).toBe(true);

    const body_out = try escapeHtmlBodyTextToString(alloc, "&^\"'_");
    defer alloc.free(body_out);
    expect(std.mem.eql(u8, body_out, "&amp;^\"'_")).toBe(true);
});

test("pulldown-cmark-escape: SIMD chunked path for >= 16 bytes", () => {
    const alloc = std.testing.allocator;
    const long_input = "hello <world> & \"quoted\" 'text' 0123456789";

    const attr_out = try escapeHtmlToString(alloc, long_input);
    defer alloc.free(attr_out);
    expect(std.mem.eql(u8, attr_out, "hello &lt;world&gt; &amp; &quot;quoted&quot; &#39;text&#39; 0123456789")).toBe(true);

    const body_out = try escapeHtmlBodyTextToString(alloc, long_input);
    defer alloc.free(body_out);
    expect(std.mem.eql(u8, body_out, "hello &lt;world&gt; &amp; \"quoted\" 'text' 0123456789")).toBe(true);

    const mask = computeSpecialMask("&aXaaaa.a'aa9a<>", 0);
    expect(mask != 0).toBe(true);
});
