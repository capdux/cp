// Comprehensive tests for packages/dom-query (crates.io/dom_query@0.30.0)
const std = @import("std");
import {
    Document,
    Matcher,
    MiniSelector,
    MdConfig,
    HeadingStyle,
    decodeHtmlEntities,
    decodeHtml5EntitiesFull,
    computeTreeStats,
    validateTreeFull,
    parseSelectorList,
    maxListSpecificity,
    selectorListToCss,
    RichMdOptions,
    serializeToMarkdownRich,
    SanitizePolicy,
    sanitizeSubtree,
    resolveUrl,
    diffSubtrees,
    nodeToJson,
    nodeCssPath,
    nodeXPath,
    extractLinks,
    extractTableData,
    normalizedCharCount,
    wordCount,
} from "../../packages/dom-query/src/index.cp";

fn assertTrue(cond: bool): !void {
    if (!cond) return error.TestAssertionFailed;
}

fn assertEqStr(actual: []const u8, expected: []const u8): !void {
    if (!std.mem.eql(u8, actual, expected)) {
        std.debug.print("ASSERT FAILED:\n  actual:   '{s}'\n  expected: '{s}'\n", .{ actual, expected });
        return error.TestAssertionFailed;
    }
}

fn testHtmlParsingAndSelectors(alloc: std.mem.Allocator): !void {
    const dec_s = try decodeHtmlEntities(alloc, "Tom &amp; Jerry &#65; &#x42; &lt;tag&gt;");
    defer alloc.free(dec_s);
    try assertEqStr(dec_s, "Tom & Jerry A B <tag>");

    const html =
        \\<!DOCTYPE html>
        \\<html>
        \\<head><title>Demo</title></head>
        \\<body>
        \\  <div id="main" class="container active">
        \\    <h1>Hello &amp; Welcome</h1>
        \\    <ul class="items">
        \\      <li data-id="1" class="item first">One</li>
        \\      <li data-id="2" class="item">Two</li>
        \\      <li data-id="3" class="item last">Three</li>
        \\    </ul>
        \\    <p>Paragraph <strong>bold</strong> and <a href="https://example.com" title="Ex">link</a>.</p>
        \\  </div>
        \\</body>
        \\</html>
    ;

    let doc = try Document.fromHtml(alloc, html);
    defer doc.deinit();
    try assertTrue(doc.validate() == null);

    // ID & class selector
    let main_sel = try doc.select("#main.container.active");
    defer main_sel.deinit();
    try assertTrue(main_sel.length() == 1);

    // Child + nth-child selector
    let second_li = try doc.select("ul.items > li:nth-child(2)");
    defer second_li.deinit();
    try assertTrue(second_li.length() == 1);
    const li_txt = try second_li.text(alloc);
    defer alloc.free(li_txt);
    try assertEqStr(li_txt, "Two");
    try assertEqStr(second_li.attr("data-id").?, "2");

    // Attribute prefix & :not selector
    let link_sel = try doc.select("a[href^=\"https://\"]");
    defer link_sel.deinit();
    try assertTrue(link_sel.length() == 1);

    let non_first = try doc.select("li.item:not(.first)");
    defer non_first.deinit();
    try assertTrue(non_first.length() == 2);

    // MiniSelector :has-text
    let mini_res = try doc.selectMini("li.item:has-text(\"Three\")");
    defer mini_res.deinit();
    try assertTrue(mini_res.length() == 1);
    try assertEqStr(mini_res.attr("data-id").?, "3");
}

fn testDomMutationAndMarkdown(alloc: std.mem.Allocator): !void {
    let doc = try Document.fragment(alloc, "<div class=\"box\"><p>Alpha</p><span>Beta</span></div>");
    defer doc.deinit();

    let box = try doc.select(".box");
    defer box.deinit();
    try box.addClass("highlight");
    try assertTrue(box.hasClass("box highlight"));
    try box.setAttr("data-role", "panel");
    try assertEqStr(box.attr("data-role").?, "panel");

    try box.appendHtml("<p>Gamma</p>");
    let ps = try doc.select("p");
    defer ps.deinit();
    try assertTrue(ps.length() == 2);

    // Strip <span> keeping its text
    const strip_list: [1][]const u8 = ["span"];
    try box.stripElements(&strip_list);
    let spans = try doc.select("span");
    defer spans.deinit();
    try assertTrue(spans.length() == 0);
    const all_txt = try box.text(alloc);
    defer alloc.free(all_txt);
    try assertEqStr(all_txt, "AlphaBetaGamma");

    // Markdown conversion
    let md_doc = try Document.fragment(
        alloc,
        "<h1>Title</h1><p>Hello <strong>world</strong> and <em>CP</em>!</p><ul><li>Item A</li><li>Item B</li></ul><pre><code class=\"language-zig\">const x = 1;</code></pre>",
    );
    defer md_doc.deinit();

    const md_out = try md_doc.md(alloc);
    defer alloc.free(md_out);
    try assertTrue(std.mem.indexOf(u8, md_out, "# Title") != null);
    try assertTrue(std.mem.indexOf(u8, md_out, "**world**") != null);
    try assertTrue(std.mem.indexOf(u8, md_out, "*CP*") != null);
    try assertTrue(std.mem.indexOf(u8, md_out, "- Item A") != null);
    try assertTrue(std.mem.indexOf(u8, md_out, "```zig\nconst x = 1;\n```") != null);

    let cfg = MdConfig.defaultConfig();
    cfg.heading_style = HeadingStyle.Setext;
    const setext = try md_doc.mdWithConfig(alloc, cfg);
    defer alloc.free(setext);
    try assertTrue(std.mem.indexOf(u8, setext, "Title\n=====") != null);
}

fn testExtendedModules(alloc: std.mem.Allocator): !void {
    // HTML5 entities
    const greek = try decodeHtml5EntitiesFull(alloc, "&alpha; + &beta; &le; &infin;");
    defer alloc.free(greek);
    try assertEqStr(greek, "\u{03b1} + \u{03b2} \u{2264} \u{221e}");

    // Selector specificity & ToCss
    let sl = try parseSelectorList(alloc, "div#app > ul.nav li.active[data-x=\"1\"]");
    defer sl.deinit(alloc);
    const sp = maxListSpecificity(&sl);
    try assertTrue(sp.ids == 1 && sp.classes == 3 && sp.types == 3);
    const css_out = try selectorListToCss(alloc, &sl);
    defer alloc.free(css_out);
    try assertEqStr(css_out, "div#app > ul.nav li.active[data-x=\"1\"]");

    // Rich Markdown (task list, aligned table, reference links)
    let rich_doc = try Document.fragment(
        alloc,
        "<ul><li><input type=\"checkbox\" checked>Done</li><li><input type=\"checkbox\">Todo</li></ul><table><tr><th align=\"left\">Key</th><th align=\"right\">Val</th></tr><tr><td>A</td><td>100</td></tr></table><p>See <a href=\"https://cp.dev\">CP</a></p>",
    );
    defer rich_doc.deinit();
    let ropts = RichMdOptions.defaultOptions();
    ropts.reference_links = true;
    const rmd = try serializeToMarkdownRich(alloc, &rich_doc.tree, rich_doc.tree.rootId(), ropts);
    defer alloc.free(rmd);
    try assertTrue(std.mem.indexOf(u8, rmd, "- [x] Done") != null);
    try assertTrue(std.mem.indexOf(u8, rmd, "- [ ] Todo") != null);
    try assertTrue(std.mem.indexOf(u8, rmd, "[CP][1]") != null);
    try assertTrue(std.mem.indexOf(u8, rmd, "[1]: https://cp.dev") != null);

    // Table extractor + Link extractor
    let tbl_sel = try rich_doc.select("table");
    defer tbl_sel.deinit();
    let tbl_rows = try extractTableData(alloc, &rich_doc.tree, tbl_sel.get(0).?.id);
    defer {
        for (*r of tbl_rows.items) r.deinit(alloc);
        tbl_rows.deinit(alloc);
    }
    try assertTrue(tbl_rows.items.len == 2 && tbl_rows.items[0].is_header);
    try assertEqStr(tbl_rows.items[1].cells.items[1], "100");

    let links = try extractLinks(alloc, &rich_doc.tree, rich_doc.tree.rootId());
    defer {
        for (*l of links.items) l.deinit(alloc);
        links.deinit(alloc);
    }
    try assertTrue(links.items.len == 1);
    try assertEqStr(links.items[0].href, "https://cp.dev");

    // Sanitizer, URL resolver, ValidationReport, TreeStats, JSON AST, Diff, CSS/XPath path
    let dirty = try Document.fragment(alloc, "<div id=\"root\" onclick=\"bad()\"><script>evil()</script><a href=\"javascript:alert(1)\">x</a><p>Hello world</p></div>");
    defer dirty.deinit();
    const srep = try sanitizeSubtree(alloc, &dirty.tree, dirty.tree.rootId(), SanitizePolicy.defaultPolicy());
    try assertTrue(srep.removed_elements == 1 && srep.removed_attrs >= 2);

    const vrep = try validateTreeFull(alloc, &dirty.tree);
    try assertTrue(vrep.ok);
    const stats = try computeTreeStats(alloc, &dirty.tree, dirty.tree.rootId());
    try assertTrue(stats.element_count >= 3);
    try assertTrue((try wordCount(alloc, &dirty.tree, dirty.tree.rootId())) >= 2);
    try assertTrue((try normalizedCharCount(alloc, &dirty.tree, dirty.tree.rootId())) >= 10);

    const abs_url = try resolveUrl(alloc, "https://example.com/docs/a.html", "../img/logo.png");
    defer alloc.free(abs_url);
    try assertEqStr(abs_url, "https://example.com/docs/../img/logo.png");

    let p_sel = try dirty.select("p");
    defer p_sel.deinit();
    const css_p = try nodeCssPath(alloc, &dirty.tree, p_sel.get(0).?.id);
    defer alloc.free(css_p);
    try assertEqStr(css_p, "div#root > p");
    const xp = try nodeXPath(alloc, &dirty.tree, p_sel.get(0).?.id);
    defer alloc.free(xp);
    try assertEqStr(xp, "/div[1]/p[1]");

    const j = try nodeToJson(alloc, &dirty.tree, dirty.tree.rootId());
    defer alloc.free(j);
    try assertTrue(std.mem.indexOf(u8, j, "\"tag\":\"p\"") != null);

    let diff_same = try diffSubtrees(alloc, &dirty.tree, dirty.tree.rootId(), &dirty.tree, dirty.tree.rootId());
    defer diff_same.deinit(alloc);
    try assertTrue(diff_same.isEqual());
}

fn main(): !void {
    const alloc = std.heap.page_allocator;
    try testHtmlParsingAndSelectors(alloc);
    try testDomMutationAndMarkdown(alloc);
    try testExtendedModules(alloc);
    std.debug.print("PASS: testPkgDomQuery\n", .{});
}
