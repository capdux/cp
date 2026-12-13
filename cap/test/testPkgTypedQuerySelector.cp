// Unit tests for packages/typed-query-selector (npm/typed-query-selector@2.12.4)
const std = @import("std");
import { ElementInterface, parseSelector, parseSelectorList, tagNameToInterface } from "../../packages/typed-query-selector/src/index.cp";

pub fn main(): !void {
    try std.testing.expectEqual(ElementInterface.html_anchor, tagNameToInterface("a"));
    try std.testing.expectEqual(ElementInterface.html_input, tagNameToInterface("input"));
    try std.testing.expectEqual(ElementInterface.svg_path, tagNameToInterface("path"));

    const p1 = parseSelector("div.card > form#login input[type=\"email\"]:focus");
    try std.testing.expectEqualStrings("input", p1.subject_tag);
    try std.testing.expectEqual(ElementInterface.html_input, p1.element_type);
    try std.testing.expect(p1.has_attr and p1.has_pseudo);
    try std.testing.expectEqual(@as(usize, 2), p1.combinator_count);

    try std.testing.expectEqual(ElementInterface.html_button, parseSelectorList("nav > button.primary, footer button.secondary"));
    try std.testing.expectEqual(ElementInterface.generic_element, parseSelectorList("a.link, button.cta"));

    std.debug.print("testPkgTypedQuerySelector: PASS\n", .{});
}
