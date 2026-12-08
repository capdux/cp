// cap/test/testPkgScraper.cp — Comprehensive tests for scraper package
import {
    SelectorErrorKind,
    SelectorError,
    CaseSensitivity,
    NodeKind,
    Selector,
    parseAnPlusB,
    ElementRef,
    QuirksMode,
    Html,
} from "scraper";

const std = @import("std");

fn assertTrue(cond: bool) {
    if (!cond) @panic("assertion failed");
}

pub fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Parse HTML fragment & query with simple / compound / combinator selectors
    {
        const html_src =
            "<!DOCTYPE html><html><body>" ++
            "<ul id=\"menu\" class=\"nav primary\">" ++
            "<li class=\"item active\" data-idx=\"1\"><a href=\"/home\">Home &amp; Main</a></li>" ++
            "<li class=\"item\" data-idx=\"2\"><a href=\"https://example.org/docs\">Docs</a></li>" ++
            "<li class=\"item disabled\" data-idx=\"3\"><span>Disabled</span></li>" ++
            "</ul>" ++
            "<p>First<p>Second</p>" ++
            "<script>if (a < b && c > d) {}</script>" ++
            "<!-- trailing comment -->" ++
            "</body></html>";

        let doc = try Html.parseDocument(alloc, html_src);
        defer doc.deinit();
        assertTrue(doc.quirks_mode == QuirksMode.NoQuirks);

        const root = doc.rootElement() orelse @panic("no root");
        assertTrue(std.mem.eql(u8, root.name(), "html"));

        // Selector: ul#menu > li.item
        let sel_items = try Selector.parse(alloc, "ul#menu > li.item");
        defer sel_items.deinit();
        const items = try doc.selectAlloc(alloc, &sel_items);
        defer alloc.free(items);
        assertTrue(items.len == 3);
        assertTrue(items[0].hasClass("active", CaseSensitivity.CaseSensitive));
        assertTrue(std.mem.eql(u8, items[0].attr("data-idx").?, "1"));

        // Text extraction with HTML entity decoding (&amp; -> &)
        const t0 = try items[0].textAlloc(alloc);
        defer alloc.free(t0);
        assertTrue(std.mem.eql(u8, t0, "Home & Main"));

        // Attribute prefix/suffix/substring selectors
        let sel_https = try Selector.parse(alloc, "a[href^=\"https://\"][href$=\"/docs\"]");
        defer sel_https.deinit();
        const links = try doc.selectAlloc(alloc, &sel_https);
        defer alloc.free(links);
        assertTrue(links.len == 1);
        const ltxt = try links[0].textAlloc(alloc);
        defer alloc.free(ltxt);
        assertTrue(std.mem.eql(u8, ltxt, "Docs"));

        // Adjacent sibling & :nth-child & :not()
        let sel_nth = try Selector.parse(alloc, "li:nth-child(2n+1):not(.disabled)");
        defer sel_nth.deinit();
        const nth_hits = try doc.selectAlloc(alloc, &sel_nth);
        defer alloc.free(nth_hits);
        assertTrue(nth_hits.len == 1);
        assertTrue(std.mem.eql(u8, nth_hits[0].attr("data-idx").?, "1"));

        // Implicit <p> closing: <p>First<p>Second -> 2 sibling <p> elements
        let sel_p = try Selector.parse(alloc, "body > p");
        defer sel_p.deinit();
        const ps = try doc.selectAlloc(alloc, &sel_p);
        defer alloc.free(ps);
        assertTrue(ps.len == 2);
        const p0_txt = try ps[0].textAlloc(alloc);
        defer alloc.free(p0_txt);
        const p1_txt = try ps[1].textAlloc(alloc);
        defer alloc.free(p1_txt);
        assertTrue(std.mem.eql(u8, p0_txt, "First"));
        assertTrue(std.mem.eql(u8, p1_txt, "Second"));

        // Raw text element (<script>) preserves '<' and '>'
        let sel_script = try Selector.parse(alloc, "script");
        defer sel_script.deinit();
        const sc = (try doc.selectFirst(alloc, &sel_script)) orelse @panic("no script");
        const sc_txt = try sc.textAlloc(alloc);
        defer alloc.free(sc_txt);
        assertTrue(std.mem.eql(u8, sc_txt, "if (a < b && c > d) {}"));

        // Serialization (outerHTML & innerHTML)
        const p0_outer = try ps[0].htmlAlloc(alloc);
        defer alloc.free(p0_outer);
        assertTrue(std.mem.eql(u8, p0_outer, "<p>First</p>"));
        const p0_inner = try ps[0].innerHtmlAlloc(alloc);
        defer alloc.free(p0_inner);
        assertTrue(std.mem.eql(u8, p0_inner, "First"));
    }

    // 2. Fragment parsing + comma-separated selector list + specificity + An+B
    {
        let frag = try Html.parseFragment(alloc, "<div class=\"card\"><h2>Title</h2><br><span lang=\"en-US\">Hi</span></div>");
        defer frag.deinit();

        let sel_multi = try Selector.parse(alloc, "h2, span[lang|=\"en\"]");
        defer sel_multi.deinit();
        assertTrue(sel_multi.len() == 2);
        const hits = try frag.selectAlloc(alloc, &sel_multi);
        defer alloc.free(hits);
        assertTrue(hits.len == 2);
        assertTrue(std.mem.eql(u8, hits[0].name(), "h2"));
        assertTrue(std.mem.eql(u8, hits[1].name(), "span"));

        const spec = sel_multi.selectors.items[1].specificity();
        assertTrue(spec[0] == 0 and spec[1] == 1 and spec[2] == 1);

        const odd = parseAnPlusB("odd").?;
        assertTrue(odd.matchesIndex(1) and !odd.matchesIndex(2) and odd.matchesIndex(3));
        const even = parseAnPlusB("even").?;
        assertTrue(!even.matchesIndex(1) and even.matchesIndex(2));
        const neg = parseAnPlusB("-n+2").?;
        assertTrue(neg.matchesIndex(1) and neg.matchesIndex(2) and !neg.matchesIndex(3));
    }

    // 3. Selector error diagnostics
    {
        let err = SelectorError.ok();
        let failed = false;
        * = Selector.parseWithError(alloc, "div > ", &err) catch {
            failed = true;
        };
        assertTrue(failed);
        assertTrue(err.kind == SelectorErrorKind.DanglingCombinator);
        const msg = try err.formatAlloc(alloc);
        defer alloc.free(msg);
        assertTrue(msg.len > 0);
    }

    std.debug.print("PASS testPkgScraper\n", .{});
}
