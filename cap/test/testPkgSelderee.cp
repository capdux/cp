// cap/test/testPkgSelderee.cp — Tests for selderee package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    SelectorEntry,
    DecisionTreeOptions,
    DecisionTree,
    treeify,
    DomAttr,
    DomElement,
    Picker,
    compareSpecificity,
} from "selderee";

fn strEq(a: []const u8, b: []const u8): bool {
    return std.mem.eql(u8, a, b);
}

test("selderee: DecisionTree + Picker matches tag, class, id, and specificity tie-breaking", () => {
    const alloc = std.heap.page_allocator;
    const entries: [4]SelectorEntry = .{
        SelectorEntry{ .selector = "a", .value = "tag-a" },
        SelectorEntry{ .selector = "a.btn", .value = "class-btn" },
        SelectorEntry{ .selector = "a.primary", .value = "class-primary" },
        SelectorEntry{ .selector = "a#hero", .value = "id-hero" },
    };

    let dt = try DecisionTree.init(alloc, &entries, DecisionTreeOptions{});
    defer dt.deinit();

    const picker = Picker.init(dt.branches);

    const attrs1: [1]DomAttr = .{
        DomAttr{ .name = "class", .value = "btn primary" },
    };
    const el1 = DomElement{ .tagName = "a", .attrs = &attrs1 };

    // Equal specificity (a.btn vs a.primary): prefer_first=false picks later, prefer_first=true picks earlier
    const p_last = (try picker.pick1(alloc, &el1, false)).?;
    expect(strEq(p_last, "class-primary")).toBe(true);
    const p_first = (try picker.pick1(alloc, &el1, true)).?;
    expect(strEq(p_first, "class-btn")).toBe(true);

    // Higher specificity (#hero) wins over class selectors
    const attrs2: [2]DomAttr = .{
        DomAttr{ .name = "class", .value = "btn" },
        DomAttr{ .name = "id", .value = "hero" },
    };
    const el2 = DomElement{ .tagName = "a", .attrs = &attrs2 };
    const p_id = (try picker.pick1(alloc, &el2, true)).?;
    expect(strEq(p_id, "id-hero")).toBe(true);

    // Non-matching element returns null
    const el3 = DomElement{ .tagName = "span" };
    expect((try picker.pick1(alloc, &el3, false)) == null).toBe(true);
});

test("selderee: combinators (> and +), attribute matchers, pseudo-classes, and treeify", () => {
    const alloc = std.heap.page_allocator;
    const entries: [3]SelectorEntry = .{
        SelectorEntry{ .selector = "div.card > a[href^=\"https\" i]:any-link", .value = "secure-card-link" },
        SelectorEntry{ .selector = "h1 + p:empty", .value = "empty-after-h1" },
        SelectorEntry{ .selector = "[data-role]", .value = "has-role" },
    };

    let dt = try DecisionTree.init(alloc, &entries, DecisionTreeOptions{});
    defer dt.deinit();

    const vis = try treeify(alloc, dt.branches);
    defer alloc.free(vis);
    expect(std.mem.startsWith(u8, vis, "▽\n")).toBe(true);
    expect(std.mem.indexOf(u8, vis, "secure-card-link") != null).toBe(true);

    const picker = Picker.init(dt.branches);

    const parent_attrs: [1]DomAttr = .{ DomAttr{ .name = "class", .value = "card" } };
    const parent = DomElement{ .tagName = "div", .attrs = &parent_attrs };

    const link_attrs: [1]DomAttr = .{ DomAttr{ .name = "href", .value = "HTTPS://example.com" } };
    const link = DomElement{ .tagName = "a", .attrs = &link_attrs, .parent = &parent };

    const m1 = (try picker.pick1(alloc, &link, false)).?;
    expect(strEq(m1, "secure-card-link")).toBe(true);

    const h1 = DomElement{ .tagName = "h1" };
    const p = DomElement{ .tagName = "p", .prevSibling = &h1, .hasChildren = false };
    const m2 = (try picker.pick1(alloc, &p, false)).?;
    expect(strEq(m2, "empty-after-h1")).toBe(true);

    expect(compareSpecificity(.{ 1, 0, 0 }, .{ 0, 5, 5 }) > 0).toBe(true);
});
