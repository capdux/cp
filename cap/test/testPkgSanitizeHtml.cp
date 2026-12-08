import {
    sanitizeHtml,
    SanitizeOptions,
    DisallowedTagsMode,
    TagAttrRule,
    TagClassRule,
    TagStyleRule,
    StylePropRule,
    TagTransform,
    StaticAttr,
    FrameInfo,
    simpleTransform,
    isNaughtyHref,
    extractHostname,
    matchGlob,
} from "../../packages/sanitize-html/src/index.cp";
const std = @import("std");

fn dropEmptyP(frame: FrameInfo): bool {
    return std.mem.eql(u8, frame.tag, "p") and frame.text.len == 0;
}

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Default sanitization strips scripts, onclick, javascript: hrefs, keeps safe tags
    const s1 = try sanitizeHtml(
        alloc,
        "<p>Hello <b>world</b><script>alert(1)</script><a href=\"javascript:evil()\" onclick=\"x()\">click</a></p>",
        SanitizeOptions{},
    );
    defer alloc.free(s1);
    try std.testing.expectEqualStrings("<p>Hello <b>world</b><a>click</a></p>", s1);

    // 2. Allowed safe link
    const s2 = try sanitizeHtml(
        alloc,
        "<a href=\"https://example.com/a?b=1&c=2\" target=\"_blank\">Go</a>",
        SanitizeOptions{},
    );
    defer alloc.free(s2);
    try std.testing.expectEqualStrings("<a href=\"https://example.com/a?b=1&amp;c=2\" target=\"_blank\">Go</a>", s2);

    // 3. DisallowedTagsMode.Escape
    const s3 = try sanitizeHtml(
        alloc,
        "<custom attr=\"1\">hi</custom>",
        SanitizeOptions{ .disallowed_tags_mode = DisallowedTagsMode.Escape },
    );
    defer alloc.free(s3);
    try std.testing.expectEqualStrings("&lt;custom attr=\"1\"&gt;hi&lt;/custom&gt;", s3);

    // 4. transformTags + simpleTransform
    const add_attrs: [1]StaticAttr = [StaticAttr{ .name = "class", .value = "heading" }];
    const transforms: [1]TagTransform = [simpleTransform("h1", "h2", &add_attrs, true)];
    const h2_attrs: [1][]const u8 = ["class"];
    const attr_rules: [1]TagAttrRule = [TagAttrRule{ .tag = "h2", .attrs = &h2_attrs }];
    const s4 = try sanitizeHtml(
        alloc,
        "<h1>Title</h1>",
        SanitizeOptions{
            .transform_tags = &transforms,
            .allowed_attributes = &attr_rules,
        },
    );
    defer alloc.free(s4);
    try std.testing.expectEqualStrings("<h2 class=\"heading\">Title</h2>", s4);

    // 5. allowedClasses with wildcard glob & allowedStyles
    const span_attrs: [2][]const u8 = ["class", "style"];
    const attr_rules5: [1]TagAttrRule = [TagAttrRule{ .tag = "span", .attrs = &span_attrs }];
    const ok_classes: [2][]const u8 = ["btn-*", "active"];
    const cls_rules: [1]TagClassRule = [TagClassRule{ .tag = "span", .classes = &ok_classes }];
    const color_vals: [2][]const u8 = ["red", "#*"];
    const style_props: [1]StylePropRule = [StylePropRule{ .prop = "color", .allowed_values = &color_vals }];
    const style_rules: [1]TagStyleRule = [TagStyleRule{ .tag = "span", .props = &style_props }];
    const s5 = try sanitizeHtml(
        alloc,
        "<span class=\"btn-primary evil active\" style=\"color: red; background: url(x)\">ok</span>",
        SanitizeOptions{
            .allowed_attributes = &attr_rules5,
            .allowed_classes = &cls_rules,
            .allowed_styles = &style_rules,
        },
    );
    defer alloc.free(s5);
    try std.testing.expectEqualStrings("<span class=\"btn-primary active\" style=\"color:red\">ok</span>", s5);

    // 6. exclusiveFilter drops empty <p>
    const s6 = try sanitizeHtml(
        alloc,
        "<p></p><p>Keep</p>",
        SanitizeOptions{ .exclusive_filter = dropEmptyP },
    );
    defer alloc.free(s6);
    try std.testing.expectEqualStrings("<p>Keep</p>", s6);

    // 7. Helper unit checks
    try std.testing.expect(try isNaughtyHref(alloc, "a", "  ja\tva\nscript:alert(1)", SanitizeOptions{}));
    try std.testing.expect(!(try isNaughtyHref(alloc, "a", "https://cp-lang.org", SanitizeOptions{})));
    try std.testing.expectEqualStrings("example.com", extractHostname("https://user@example.com:8443/path").?);
    try std.testing.expect(matchGlob("data-*", "data-test-id"));
    try std.testing.expect(!matchGlob("data-*", "aria-label"));
}
