// Tests for escape-goat (npm/escape-goat@4.0.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { strEq } from "cap:ascii";
import { htmlEscape, htmlUnescape, htmlEscapeTemplate, htmlUnescapeTemplate } from "escape-goat";

test("escape-goat: htmlEscape basic entities", () => {
    const alloc = std.testing.allocator;
    const out = try htmlEscape(alloc, "🦄 & 🐐 <script>\"alert('hi')\"</script>");
    defer alloc.free(out);
    expect(strEq(out, "🦄 &amp; 🐐 &lt;script&gt;&quot;alert(&#39;hi&#39;)&quot;&lt;/script&gt;")).toBe(true);
});

test("escape-goat: htmlUnescape basic and &#039; entities", () => {
    const alloc = std.testing.allocator;
    const out = try htmlUnescape(alloc, "&lt;div title=&quot;a &amp; b&quot;&gt;&#39;x&#039;&lt;/div&gt;");
    defer alloc.free(out);
    expect(strEq(out, "<div title=\"a & b\">'x'</div>")).toBe(true);
});

test("escape-goat: htmlUnescape does not double-unescape &amp;lt;", () => {
    const alloc = std.testing.allocator;
    const out = try htmlUnescape(alloc, "&amp;lt;");
    defer alloc.free(out);
    expect(strEq(out, "&lt;")).toBe(true);
});

test("escape-goat: template escape and unescape", () => {
    const alloc = std.testing.allocator;
    const parts: [3]string = ["<a href=\"", "\">", "</a>"];
    const vals: [2]string = ["https://x.test?a=1&b=2", "<click>"];
    const escaped = try htmlEscapeTemplate(alloc, &parts, &vals);
    defer alloc.free(escaped);
    expect(strEq(escaped, "<a href=\"https://x.test?a=1&amp;b=2\">&lt;click&gt;</a>")).toBe(true);

    const uparts: [2]string = ["<span>", "</span>"];
    const uvals: [1]string = ["&lt;ok&gt; &amp; &#039;yes&#39;"];
    const unescaped = try htmlUnescapeTemplate(alloc, &uparts, &uvals);
    defer alloc.free(unescaped);
    expect(strEq(unescaped, "<span><ok> & 'yes'</span>")).toBe(true);
});
