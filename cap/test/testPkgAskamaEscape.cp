// cap/test/testPkgAskamaEscape.cp — End-to-end test suite for packages/askama_escape (crates.io/askama_escape@0.16.1)

const std = @import("std");
import {
    AsciiChar,
    AsciiStr,
    isAsciiStr,
    newSized8,
    EscaperKind,
    Html,
    Text,
    Escaped,
    escape,
    escapeHtml,
    escapeHtmlToString,
    escapeHtmlChar,
    getEscaped,
    escapedHtmlLen,
    needsHtmlEscape,
} from "../../packages/askama_escape/src/index.cp";

fn assertTrue(cond: bool, msg: []const u8) {
    if (!cond) {
        std.debug.print("ASSERT FAILED: {s}\n", .{msg});
        std.process.exit(1);
    }
}

fn main() !void {
    const alloc = std.heap.page_allocator;

    // 1. AsciiChar & AsciiStr checks
    const nul = AsciiChar.NULL;
    assertTrue(nul.isNull(), "NULL.isNull");
    assertTrue(AsciiChar.new(65).asByte() == 65, "AsciiChar 'A'");
    assertTrue(AsciiChar.tryNew(0x80) == null, "non-ASCII returns null");
    const d2 = AsciiChar.twoDigits(60);
    assertTrue(d2[0].asByte() == '6' and d2[1].asByte() == '0', "twoDigits(60)");
    const h2 = AsciiChar.twoHexDigits(0x2f);
    assertTrue(h2[0].asByte() == '2' and h2[1].asByte() == 'f', "twoHexDigits(0x2f)");
    assertTrue(isAsciiStr("hello world"), "isAsciiStr true");
    assertTrue(!isAsciiStr("hello 🦀"), "isAsciiStr false");
    const astr = AsciiStr.fromBytes("&#__;");
    assertTrue(astr.len() == 5 and !astr.isEmpty(), "AsciiStr len");
    const reg8 = newSized8("&#__;");
    assertTrue(reg8[0].asByte() == '&' and reg8[7].isNull(), "newSized8");

    // 2. HTML escaping matches upstream askama_escape tests 1:1
    const s0 = try escape("", EscaperKind.Html).toString(alloc);
    assertTrue(std.mem.eql(u8, s0, ""), "escape empty");

    const s1 = try escape("<&>", EscaperKind.Html).toString(alloc);
    assertTrue(std.mem.eql(u8, s1, "&#60;&#38;&#62;"), "escape <&>");

    const s2 = try escape("bla&", EscaperKind.Html).toString(alloc);
    assertTrue(std.mem.eql(u8, s2, "bla&#38;"), "escape bla&");

    const s3 = try escape("<foo", EscaperKind.Html).toString(alloc);
    assertTrue(std.mem.eql(u8, s3, "&#60;foo"), "escape <foo");

    const s4 = try escape("bla&h", EscaperKind.Html).toString(alloc);
    assertTrue(std.mem.eql(u8, s4, "bla&#38;h"), "escape bla&h");

    const s5 = try escape("<script>alert('Hello & bye!')</script>", EscaperKind.Html).toString(alloc);
    assertTrue(
        std.mem.eql(u8, s5, "&#60;script&#62;alert(&#39;Hello &#38; bye!&#39;)&#60;/script&#62;"),
        "escape script tag"
    );

    const s6 = try escapeHtmlToString(alloc, "a\"b'c&d<e>f");
    assertTrue(std.mem.eql(u8, s6, "a&#34;b&#39;c&#38;d&#60;e&#62;f"), "all 5 HTML entities");

    // 3. Text escaper passes through unchanged
    const t1 = try escape("<b>raw & text</b>", EscaperKind.Text).toString(alloc);
    assertTrue(std.mem.eql(u8, t1, "<b>raw & text</b>"), "Text escaper passthrough");

    // 4. Single character escaping (ASCII & non-ASCII Unicode)
    let cbuf = std.ArrayListUnmanaged(u8).empty;
    try escapeHtmlChar(&cbuf, alloc, '&');
    try escapeHtmlChar(&cbuf, alloc, 'A');
    try escapeHtmlChar(&cbuf, alloc, 0x1F980); // crab emoji
    assertTrue(std.mem.eql(u8, cbuf.items, "&#38;A🦀"), "escapeHtmlChar ASCII + Unicode");

    // 5. Length & predicate helpers
    assertTrue(escapedHtmlLen("<script>") == 16, "escapedHtmlLen");
    assertTrue(needsHtmlEscape("a<b"), "needsHtmlEscape true");
    assertTrue(!needsHtmlEscape("hello world 123"), "needsHtmlEscape false");
    assertTrue(getEscaped('"') != null, "getEscaped quote");
    assertTrue(getEscaped('a') == null, "getEscaped 'a'");

    std.debug.print("PASS testPkgAskamaEscape (all assertions passed)\n", .{});
}
