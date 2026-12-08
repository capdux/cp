import { CssElement } from "../../packages/css-select/src/index.cp";
import {
    NO_LIMIT,
    isFilterName,
    hasPositionalFilter,
    getLimit,
    DomNode,
    getDocumentRoot,
    groupSelectors,
    selectElements,
    filter,
    some,
    is,
} from "../../packages/cheerio-select/src/index.cp";
const std = @import("std");

fn main(): !void {
    const gpa = std.heap.page_allocator;

    // 1. Positional helpers & getLimit
    try std.testing.expect(isFilterName("first"));
    try std.testing.expect(isFilterName("last"));
    try std.testing.expect(isFilterName("eq"));
    try std.testing.expect(isFilterName("even"));
    try std.testing.expect(isFilterName("odd"));
    try std.testing.expect(!isFilterName("hover"));
    try std.testing.expect(hasPositionalFilter("ul > li:first"));
    try std.testing.expect(hasPositionalFilter("li:not(:last)"));
    try std.testing.expect(!hasPositionalFilter("div.card > span"));
    try std.testing.expectEqual(@as(usize, 1), getLimit("first", "", NO_LIMIT));
    try std.testing.expectEqual(@as(usize, 3), getLimit("eq", "2", NO_LIMIT));
    try std.testing.expectEqual(@as(usize, 2), getLimit("lt", "2", 10));

    // 2. Build a small DOM tree
    const div_kids: [2]usize = [1, 6];
    const ul_kids: [4]usize = [2, 3, 4, 5];
    const nodes: [7]DomNode = [
        DomNode{ parent: null, children: &div_kids, el: CssElement.new("div", "", "", "", "") },
        DomNode{ parent: 0, children: &ul_kids, el: CssElement.new("ul", "list", "", "", "") },
        DomNode{ parent: 1, el: CssElement.new("li", "", "item a", "data-idx", "0") },
        DomNode{ parent: 1, el: CssElement.new("li", "", "item b", "data-idx", "1") },
        DomNode{ parent: 1, el: CssElement.new("li", "", "item c", "data-idx", "2") },
        DomNode{ parent: 1, el: CssElement.new("li", "", "item d", "data-idx", "3") },
        DomNode{ parent: 0, el: CssElement.new("p", "", "note", "", "") },
    ];

    try std.testing.expectEqual(@as(usize, 0), getDocumentRoot(&nodes, 4));

    // 3. groupSelectors
    {
        let g = try groupSelectors(gpa, "p.note, ul > li:first, li:last");
        defer g.deinit(gpa);
        try std.testing.expectEqual(@as(usize, 1), g.plain.items.len);
        try std.testing.expectEqual(@as(usize, 2), g.filtered.items.len);
    }

    // 4. Positional selectors: :first, :last, :eq, :gt, :lt, :even, :odd, :not
    {
        const r_first = try selectElements(gpa, "ul > li:first", &nodes, 0, NO_LIMIT);
        defer gpa.free(r_first);
        try std.testing.expectEqual(@as(usize, 1), r_first.len);
        try std.testing.expectEqual(@as(usize, 2), r_first[0]);

        const r_last = try selectElements(gpa, "li:last", &nodes, 0, NO_LIMIT);
        defer gpa.free(r_last);
        try std.testing.expectEqual(@as(usize, 1), r_last.len);
        try std.testing.expectEqual(@as(usize, 5), r_last[0]);

        const r_eq_neg = try selectElements(gpa, "li:eq(-2)", &nodes, 0, NO_LIMIT);
        defer gpa.free(r_eq_neg);
        try std.testing.expectEqual(@as(usize, 1), r_eq_neg.len);
        try std.testing.expectEqual(@as(usize, 4), r_eq_neg[0]);

        const r_even = try selectElements(gpa, "li:even", &nodes, 0, NO_LIMIT);
        defer gpa.free(r_even);
        try std.testing.expectEqual(@as(usize, 2), r_even.len);
        try std.testing.expectEqual(@as(usize, 2), r_even[0]);
        try std.testing.expectEqual(@as(usize, 4), r_even[1]);

        const r_odd = try selectElements(gpa, "li:odd", &nodes, 0, NO_LIMIT);
        defer gpa.free(r_odd);
        try std.testing.expectEqual(@as(usize, 2), r_odd.len);
        try std.testing.expectEqual(@as(usize, 3), r_odd[0]);
        try std.testing.expectEqual(@as(usize, 5), r_odd[1]);

        const r_gt_lt = try selectElements(gpa, "li:gt(0):lt(2)", &nodes, 0, NO_LIMIT);
        defer gpa.free(r_gt_lt);
        try std.testing.expectEqual(@as(usize, 2), r_gt_lt.len);
        try std.testing.expectEqual(@as(usize, 3), r_gt_lt[0]);
        try std.testing.expectEqual(@as(usize, 4), r_gt_lt[1]);

        const r_not = try selectElements(gpa, "li:not(:first)", &nodes, 0, NO_LIMIT);
        defer gpa.free(r_not);
        try std.testing.expectEqual(@as(usize, 3), r_not.len);
        try std.testing.expectEqual(@as(usize, 3), r_not[0]);
    }

    // 5. Combined plain + filtered selector list, filter(), some(), is()
    {
        const combined = try selectElements(gpa, "p.note, li:first", &nodes, 0, NO_LIMIT);
        defer gpa.free(combined);
        try std.testing.expectEqual(@as(usize, 2), combined.len);
        try std.testing.expectEqual(@as(usize, 2), combined[0]);
        try std.testing.expectEqual(@as(usize, 6), combined[1]);

        const list_elems: [4]usize = [2, 3, 4, 5];
        const flt = try filter(gpa, ".b, :last", &nodes, &list_elems);
        defer gpa.free(flt);
        try std.testing.expectEqual(@as(usize, 2), flt.len);
        try std.testing.expectEqual(@as(usize, 3), flt[0]);
        try std.testing.expectEqual(@as(usize, 5), flt[1]);

        try std.testing.expect(try some(gpa, &list_elems, "li.c", &nodes));
        const is_div_p = try is(gpa, 6, "div > p.note", &nodes);
        try std.testing.expect(is_div_p);
        const is_ul_p = try is(gpa, 6, "ul > p.note", &nodes);
        try std.testing.expect(!is_ul_p);
    }
}
