// cap/test/testPkgCommonTags.cp — Tests for common-tags package
import { test, expect } from "cap:test";
import {
    TemplateTag,
    Substitution,
    InlineArrayOptions,
    trimResultTransformer,
    stripIndentTransformer,
    replaceResultTransformer,
    replaceSubstitutionTransformer,
    replaceStringTransformer,
    inlineArrayTransformer,
    splitStringTransformer,
    removeNonPrintingValuesTransformer,
    commaLists,
    commaListsAnd,
    commaListsOr,
    html,
    codeBlock,
    source,
    safeHtml,
    oneLine,
    oneLineTrim,
    oneLineCommaLists,
    oneLineCommaListsAnd,
    oneLineCommaListsOr,
    inlineLists,
    oneLineInlineLists,
    stripIndent,
    stripIndents,
    oneLineTag,
    stripIndentTag,
} from "common-tags";

const std = @import("std");

test("common-tags: stripIndent and stripIndents", () => {
    const alloc = std.testing.allocator;
    const strings: [1][]const u8 = ["\n    line 1\n      line 2\n    line 3\n  "];
    const no_subs: [0]Substitution = [];

    const s1 = try stripIndent(alloc, strings[0..1], no_subs[0..0]);
    defer alloc.free(s1);
    expect(std.mem.eql(u8, s1, "line 1\n  line 2\nline 3")).toBe(true);

    const s2 = try stripIndents(alloc, strings[0..1], no_subs[0..0]);
    defer alloc.free(s2);
    expect(std.mem.eql(u8, s2, "line 1\nline 2\nline 3")).toBe(true);
});

test("common-tags: oneLine and oneLineTrim", () => {
    const alloc = std.testing.allocator;
    const strings: [2][]const u8 = ["\n    foo\n    bar ", "\n    baz\n  "];
    const subs: [1]Substitution = [Substitution.fromStr("qux")];

    const out1 = try oneLine(alloc, strings[0..2], subs[0..1]);
    defer alloc.free(out1);
    expect(std.mem.eql(u8, out1, "foo bar qux baz")).toBe(true);

    const trim_strings: [1][]const u8 = ["\n    https://example.com\n    /api\n    /v1\n  "];
    const no_subs: [0]Substitution = [];
    const out2 = try oneLineTrim(alloc, trim_strings[0..1], no_subs[0..0]);
    defer alloc.free(out2);
    expect(std.mem.eql(u8, out2, "https://example.com/api/v1")).toBe(true);
});

test("common-tags: commaLists, commaListsAnd, commaListsOr, and oneLine variants", () => {
    const alloc = std.testing.allocator;
    const items: [3][]const u8 = ["apples", "bananas", "cherries"];
    const strings: [2][]const u8 = ["I like ", "."];
    const subs: [1]Substitution = [Substitution.fromList(items[0..3])];

    const c1 = try commaLists(alloc, strings[0..2], subs[0..1]);
    defer alloc.free(c1);
    expect(std.mem.eql(u8, c1, "I like apples, bananas, cherries.")).toBe(true);

    const c2 = try commaListsAnd(alloc, strings[0..2], subs[0..1]);
    defer alloc.free(c2);
    expect(std.mem.eql(u8, c2, "I like apples, bananas and cherries.")).toBe(true);

    const c3 = try commaListsOr(alloc, strings[0..2], subs[0..1]);
    defer alloc.free(c3);
    expect(std.mem.eql(u8, c3, "I like apples, bananas or cherries.")).toBe(true);

    const ml_strings: [2][]const u8 = ["\n  Items:\n  ", "\n  done\n"];
    const ol1 = try oneLineCommaLists(alloc, ml_strings[0..2], subs[0..1]);
    defer alloc.free(ol1);
    expect(std.mem.eql(u8, ol1, "Items: apples, bananas, cherries done")).toBe(true);

    const ol2 = try oneLineCommaListsAnd(alloc, ml_strings[0..2], subs[0..1]);
    defer alloc.free(ol2);
    expect(std.mem.eql(u8, ol2, "Items: apples, bananas and cherries done")).toBe(true);

    const ol3 = try oneLineCommaListsOr(alloc, ml_strings[0..2], subs[0..1]);
    defer alloc.free(ol3);
    expect(std.mem.eql(u8, ol3, "Items: apples, bananas or cherries done")).toBe(true);

    const il = try inlineLists(alloc, strings[0..2], subs[0..1]);
    defer alloc.free(il);
    expect(std.mem.eql(u8, il, "I like apples bananas cherries.")).toBe(true);

    const olil = try oneLineInlineLists(alloc, ml_strings[0..2], subs[0..1]);
    defer alloc.free(olil);
    expect(std.mem.eql(u8, olil, "Items: apples bananas cherries done")).toBe(true);
});

test("common-tags: html, codeBlock, source, and safeHtml", () => {
    const alloc = std.testing.allocator;
    const list_items: [2][]const u8 = ["<li>one</li>", "<li>two</li>"];
    const html_strings: [3][]const u8 = ["\n    <ul>\n      ", "\n      ", "\n    </ul>\n  "];
    const html_subs: [2]Substitution = [
        Substitution.fromList(list_items[0..2]),
        Substitution.fromBool(false),
    ];

    const h = try html(alloc, html_strings[0..3], html_subs[0..2]);
    defer alloc.free(h);
    expect(std.mem.eql(u8, h, "<ul>\n  <li>one</li>\n  <li>two</li>\n  \n</ul>")).toBe(true);

    const cb = try codeBlock(alloc, html_strings[0..3], html_subs[0..2]);
    defer alloc.free(cb);
    expect(std.mem.eql(u8, cb, h)).toBe(true);

    const src = try source(alloc, html_strings[0..3], html_subs[0..2]);
    defer alloc.free(src);
    expect(std.mem.eql(u8, src, h)).toBe(true);

    const safe_strings: [2][]const u8 = ["<p>", "</p>"];
    const safe_subs: [1]Substitution = [Substitution.fromStr("<script>alert(\"x\" & 'y' `z`)</script>")];
    const sh = try safeHtml(alloc, safe_strings[0..2], safe_subs[0..1]);
    defer alloc.free(sh);
    expect(std.mem.eql(u8, sh, "<p>&lt;script&gt;alert(&quot;x&quot; &amp; &#x27;y&#x27; &#x60;z&#x60;)&lt;/script&gt;</p>")).toBe(true);
});

test("common-tags: custom TemplateTag pipeline, transformers, and interimTag", () => {
    const alloc = std.testing.allocator;
    const pipe = [
        splitStringTransformer(","),
        removeNonPrintingValuesTransformer(),
        inlineArrayTransformer(InlineArrayOptions{ separator: ",", conjunction: "and", serial: true }),
        replaceStringTransformer("OLD", "NEW"),
        replaceSubstitutionTransformer("bad", "good"),
        replaceResultTransformer("!", "."),
        stripIndentTransformer("initial"),
        trimResultTransformer(""),
    ];
    const custom_tag = TemplateTag.init(pipe[0..8]);
    const strings: [2][]const u8 = ["  OLD: ", "!  "];
    const subs: [1]Substitution = [Substitution.fromStr("a,b,bad")];
    const res = try custom_tag.tag(alloc, strings[0..2], subs[0..1]);
    defer alloc.free(res);
    expect(std.mem.eql(u8, res, "NEW: a, b, and good.")).toBe(true);

    // tagString overload & interimTag composition
    const direct = try oneLineTag().tagString(alloc, "  hello\n   world  ");
    defer alloc.free(direct);
    expect(std.mem.eql(u8, direct, "hello world")).toBe(true);

    const comp_strings: [1][]const u8 = ["\n    alpha\n    beta\n  "];
    const no_subs: [0]Substitution = [];
    const composed = try oneLineTag().interimTag(alloc, stripIndentTag(), comp_strings[0..1], no_subs[0..0]);
    defer alloc.free(composed);
    expect(std.mem.eql(u8, composed, "alpha beta")).toBe(true);
});
