// Tests for lowlight (npm/lowlight@3.3.0)
const std = @import("std");
import {
    ALL_LANGUAGES,
    COMMON_LANGUAGES,
    createLowlight,
    HighlightOptions,
    AutoOptions,
    HastEmitter,
} from "../../packages/lowlight/src/index.cp";

pub fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Language catalogs
    try std.testing.expectEqual(@as(usize, 37), COMMON_LANGUAGES.len);
    try std.testing.expectEqual(@as(usize, 155), ALL_LANGUAGES.len);

    // 2. Create instance with common grammars
    let low = try createLowlight(alloc, &COMMON_LANGUAGES);
    defer low.deinit();

    try std.testing.expectEqual(@as(usize, 37), low.listLanguages().len);
    try std.testing.expect(low.registered("javascript"));
    try std.testing.expect(low.registered("js"));
    try std.testing.expect(low.registered("html"));
    try std.testing.expect(!low.registered("funkyscript"));

    // 3. Register custom alias
    try low.registerAlias("javascript", "funkyscript");
    try std.testing.expect(low.registered("funkyscript"));

    // 4. Highlight CSS
    const css_tree = try low.highlight("css", "em { color: red }", HighlightOptions{});
    defer {
        css_tree.deinit(alloc);
        alloc.destroy(css_tree);
    }
    try std.testing.expect(css_tree.node_type == .Root);
    try std.testing.expectEqualStrings("css", css_tree.data.language.?);
    try std.testing.expect(css_tree.data.relevance >= 3);
    const css_html = try css_tree.toHtml(alloc);
    defer alloc.free(css_html);
    try std.testing.expect(std.mem.indexOf(u8, css_html, "hljs-selector-tag") != null);
    try std.testing.expect(std.mem.indexOf(u8, css_html, "hljs-attribute") != null);

    // 5. Highlight HTML via alias for XML
    const html_tree = try low.highlight("html", "<em>Emphasis</em>", HighlightOptions{});
    defer {
        html_tree.deinit(alloc);
        alloc.destroy(html_tree);
    }
    const html_text = try html_tree.toText(alloc);
    defer alloc.free(html_text);
    try std.testing.expectEqualStrings("<em>Emphasis</em>", html_text);

    // 6. Highlight JavaScript via custom alias + custom prefix
    const js_tree = try low.highlight("funkyscript", "const x = 42;", HighlightOptions{ prefix: "code-" });
    defer {
        js_tree.deinit(alloc);
        alloc.destroy(js_tree);
    }
    const js_html = try js_tree.toHtml(alloc);
    defer alloc.free(js_html);
    try std.testing.expect(std.mem.indexOf(u8, js_html, "code-keyword") != null);

    // 7. Unknown language returns error.UnknownLanguage
    const err_res = low.highlight("does-not-exist", "foo", HighlightOptions{});
    try std.testing.expectError(error.UnknownLanguage, err_res);

    // 8. highlightAuto detects language
    const subset: [3][]const u8 = [ "diff", "css", "xml" ];
    const auto_tree = try low.highlightAuto("@@ -1,2 +1,2 @@\n-old\n+new", AutoOptions{ subset: &subset });
    defer {
        auto_tree.deinit(alloc);
        alloc.destroy(auto_tree);
    }
    try std.testing.expectEqualStrings("diff", auto_tree.data.language.?);
    try std.testing.expect(auto_tree.data.relevance >= 5);

    // 9. HastEmitter dot-separated scope splitting (hljs-title + function_)
    let emitter = try HastEmitter.init(alloc, "hljs-");
    defer emitter.deinit();
    defer {
        emitter.root.deinit(alloc);
        alloc.destroy(emitter.root);
    }
    try emitter.openNode("title.function");
    try emitter.addText("greet");
    emitter.closeNode();
    const span = emitter.root.children.items[0];
    try std.testing.expect(span.hasClass("hljs-title"));
    try std.testing.expect(span.hasClass("function_"));
}
