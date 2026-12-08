import {
    QuoteCharacter,
    MinifyOptions,
    isEmptyElement,
    isBooleanAttribute,
    canRemoveAttributeQuotes,
    TokenChain,
    decodeHtmlEntities,
    parseHtml,
    minifyInlineCss,
    minifyInlineJs,
    minify,
} from "../../packages/html-minifier-terser/src/index.cp";
const std = @import("std");

fn main(): !void {
    const allocator = std.heap.page_allocator;

    // 1. Tag & attribute predicates + HTML entity decoding
    try std.testing.expect(isEmptyElement("img"));
    try std.testing.expect(!isEmptyElement("div"));
    try std.testing.expect(isBooleanAttribute("disabled"));
    try std.testing.expect(canRemoveAttributeQuotes("btn-primary"));
    try std.testing.expect(!canRemoveAttributeQuotes("a b"));

    const decoded_str = try decodeHtmlEntities(allocator, "A &amp; B &lt;3&gt; &#65; &#x42; &quot;hi&quot;");
    defer allocator.free(decoded_str);
    try std.testing.expectEqualStrings("A & B <3> A B \"hi\"", decoded_str);

    // 2. TokenChain frequency-based sorting
    let chain = TokenChain{};
    defer chain.deinit(allocator);
    try chain.addClassString(allocator, "btn btn-primary active");
    try chain.addClassString(allocator, "btn active");
    try chain.addClassString(allocator, "btn");
    let sorter = try chain.createSorter(allocator);
    defer sorter.deinit(allocator);
    const sorted_cls = try sorter.sortClassList(allocator, "btn-primary active btn");
    defer allocator.free(sorted_cls);
    try std.testing.expectEqualStrings("btn active btn-primary", sorted_cls);

    // 3. Inline CSS & JS minifiers
    const css = try minifyInlineCss(allocator, "/* hdr */ color: red ;  margin: 0px 10px ; ");
    defer allocator.free(css);
    try std.testing.expectEqualStrings("color:red;margin:0px 10px", css);

    const js = try minifyInlineJs(allocator, "/* c */ const x = 1 + 2; // end\nreturn x;");
    defer allocator.free(js);
    try std.testing.expectEqualStrings("const x=1+2;return x;", js);

    // 4. Full HTML5 minification: doctype, comments, whitespace, boolean/redundant/script-type/style-link-type attrs, quotes
    const src_html = "<!DOCTYPE HTML PUBLIC \"-//W3C//DTD HTML 4.01//EN\">\n<html>\n  <head>\n    <!-- remove me -->\n    <!--! keep license -->\n    <link rel=\"stylesheet\" type=\"text/css\" href=\" /app.css \">\n    <style type=\"text/css\"> body { color: #333 ; } </style>\n  </head>\n  <body>\n    <div id=\"main\" class=\"  b   a  \" title=\"\">\n      <input type=\"text\" disabled=\"disabled\" value=\"\">\n      <p>  Hello   world  </p>\n      <pre>  keep   spaces  </pre>\n      <span></span>\n    </div>\n    <script type=\"text/javascript\"> const a = 1; /* hi */ </script>\n  </body>\n</html>";

    let opts = MinifyOptions.aggressive();
    opts.remove_empty_elements = true;
    const min_html = try minify(allocator, src_html, opts);
    defer allocator.free(min_html);

    try std.testing.expect(std.mem.startsWith(u8, min_html, "<!doctype html>"));
    try std.testing.expect(std.mem.indexOf(u8, min_html, "remove me") == null);
    try std.testing.expect(std.mem.indexOf(u8, min_html, "<!--! keep license -->") != null);
    try std.testing.expect(std.mem.indexOf(u8, min_html, "text/css") == null);
    try std.testing.expect(std.mem.indexOf(u8, min_html, "text/javascript") == null);
    try std.testing.expect(std.mem.indexOf(u8, min_html, "disabled=") == null);
    try std.testing.expect(std.mem.indexOf(u8, min_html, "<input disabled>") != null);
    try std.testing.expect(std.mem.indexOf(u8, min_html, "<pre>  keep   spaces  </pre>") != null);
    try std.testing.expect(std.mem.indexOf(u8, min_html, "<span></span>") == null);
    try std.testing.expect(std.mem.indexOf(u8, min_html, "body{color:#333}") != null);
    try std.testing.expect(std.mem.indexOf(u8, min_html, "const a=1;") != null);

    // 5. htmlmin:ignore preservation
    const ign_html = "<p>  a   b  </p><!-- htmlmin:ignore --><p>  x   y  </p><!-- htmlmin:ignore --><p>  c   d  </p>";
    const ign_res = try minify(allocator, ign_html, MinifyOptions{ collapse_whitespace: true });
    defer allocator.free(ign_res);
    try std.testing.expectEqualStrings("<p>a b</p><p>  x   y  </p><p>c d</p>", ign_res);

    // 6. QuoteCharacter & max_line_length
    const q_res = try minify(allocator, "<a href=\"/x\" data-s=\"a'b\">hi</a>", MinifyOptions{
        quote_character: QuoteCharacter.Single,
    });
    defer allocator.free(q_res);
    try std.testing.expect(std.mem.indexOf(u8, q_res, "href='/x'") != null);

    let toks = try parseHtml(allocator, "<div a=1>ok</div>", false, false);
    defer {
        let i: usize = 0;
        while (i < toks.items.len) {
            toks.items[i].deinit(allocator);
            i += 1;
        }
        toks.deinit(allocator);
    }
    try std.testing.expectEqual(@as(usize, 3), toks.items.len);

    std.debug.print("PASS testPkgHtmlMinifierTerser\n", .{});
}
