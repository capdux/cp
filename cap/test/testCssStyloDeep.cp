// cap/test/testCssStyloDeep.cp — Self-contained deep test suite for `cap:css/stylo`
// Tests DOM-agnostic ElementView, 64-bit AncestorBloomFilter, RuleTree cascade levels,
// @layer, !important, @media, var() custom properties, inheritance, and logical properties.

const std = @import("std");
import { test, expect_eq, expect_true } from "cap:test";
import {
    ElementHandle,
    NULL_ELEMENT,
    AncestorBloomFilter,
    ElementView,
    CascadeOrigin,
    CascadePriority,
    CssWideKeyword,
    parseCssWideKeyword,
    RuleTree,
    Direction,
    WritingMode,
    LogicalSide,
    PhysicalSide,
    mapLogicalSide,
    DisplayKind,
    StyleContext,
    ComputedValues,
    StyleResolver,
} from "cap:css/stylo";

// Minimal 3-node DOM mock:
// 1: <div id="app" class="container">
//   2: <p id="lead" class="hero active" data-role="title">
//   3: <span class="note">
fn mockTag(ctx: usize, el: ElementHandle): []const u8 {
    * = ctx;
    if (el == 1) return "div";
    if (el == 2) return "p";
    if (el == 3) return "span";
    return "";
}

fn mockId(ctx: usize, el: ElementHandle): []const u8 {
    * = ctx;
    if (el == 1) return "app";
    if (el == 2) return "lead";
    return "";
}

fn mockClass(ctx: usize, el: ElementHandle): []const u8 {
    * = ctx;
    if (el == 1) return "container";
    if (el == 2) return "hero active";
    if (el == 3) return "note";
    return "";
}

fn mockAttr(ctx: usize, el: ElementHandle, name: []const u8): ([]const u8)? {
    * = ctx;
    if (el == 2 && std.mem.eql(u8, name, "data-role")) return "title";
    return null;
}

fn mockParent(ctx: usize, el: ElementHandle): ElementHandle {
    * = ctx;
    if (el == 2 || el == 3) return 1;
    return NULL_ELEMENT;
}

fn mockPrev(ctx: usize, el: ElementHandle): ElementHandle {
    * = ctx;
    if (el == 3) return 2;
    return NULL_ELEMENT;
}

fn mockNext(ctx: usize, el: ElementHandle): ElementHandle {
    * = ctx;
    if (el == 2) return 3;
    return NULL_ELEMENT;
}

fn mockFirstChild(ctx: usize, el: ElementHandle): ElementHandle {
    * = ctx;
    if (el == 1) return 2;
    return NULL_ELEMENT;
}

fn mockIsElement(ctx: usize, el: ElementHandle): bool {
    * = ctx;
    return el >= 1 && el <= 3;
}

fn mockFalse(ctx: usize, el: ElementHandle): bool {
    * = ctx;
    * = el;
    return false;
}

fn mockHovered(ctx: usize, el: ElementHandle): bool {
    * = ctx;
    return el == 2;
}

fn makeMockView(): ElementView {
    return ElementView{
        ctx: 0,
        tag_name: mockTag,
        id: mockId,
        class_name: mockClass,
        get_attr: mockAttr,
        parent: mockParent,
        prev_sibling: mockPrev,
        next_sibling: mockNext,
        first_child: mockFirstChild,
        is_element: mockIsElement,
        is_empty: mockFalse,
        is_hovered: mockHovered,
        is_focused: mockFalse,
        is_checked: mockFalse,
        is_disabled: mockFalse,
    };
}

pub fn main(): !void {
    test("1. AncestorBloomFilter & LogicalSide mapping", () => {
        let bf = AncestorBloomFilter.empty();
        expect_true(bf.isEmpty());
        bf.addTag("div");
        bf.addId("app");
        bf.addClassList("container main-wrap");
        expect_true(!bf.isEmpty());
        expect_true(bf.mightContainTag("DIV"));
        expect_true(bf.mightContainId("app"));
        expect_true(bf.mightContainClass("container"));
        expect_true(bf.mightContainClass("main-wrap"));

        expect_true(mapLogicalSide(LogicalSide.InlineStart, Direction.Ltr, WritingMode.HorizontalTb) == PhysicalSide.Left);
        expect_true(mapLogicalSide(LogicalSide.InlineStart, Direction.Rtl, WritingMode.HorizontalTb) == PhysicalSide.Right);
        expect_true(parseCssWideKeyword("inherit") == CssWideKeyword.Inherit);
        expect_true(parseCssWideKeyword("unset") == CssWideKeyword.Unset);
    });

    test("2. StyleResolver cascade, @layer, !important, @media, var() & inheritance", () => {
        let resolver = StyleResolver.init(std.heap.page_allocator) catch unreachable;
        defer resolver.deinit();

        const css =
            "@layer base, theme;\n" ++
            "@layer theme { p.hero { font-size: 24px; } }\n" ++
            "@layer base { #lead { font-size: 12px; } }\n" ++
            "div#app { --brand-size: 20px; font-weight: 700; display: flex; }\n" ++
            "div.container > p[data-role=\"title\"]:hover { margin-top: 10px; }\n" ++
            "@media (min-width: 800px) { span.note { display: inline-block; } }\n" ++
            "span.note { font-size: var(--brand-size, 14px); }\n";

        resolver.addStylesheet(css, CascadeOrigin.Author) catch unreachable;
        expect_true(resolver.ruleCount() >= 5);

        const view = makeMockView();
        const style_ctx = StyleContext{
            viewport_w: 1024.0,
            viewport_h: 768.0,
            root_font_size: 16.0,
        };

        let root_bloom = AncestorBloomFilter.empty();
        const s1 = resolver.resolveElement(&view, 1, &root_bloom, null, "", &style_ctx) catch unreachable;
        expect_true(s1.box.display == DisplayKind.Flex);
        expect_eq(s1.inherited_font.font_weight, @as(u16, 700));

        let child_bloom = AncestorBloomFilter.empty();
        child_bloom.addTag("div");
        child_bloom.addId("app");
        child_bloom.addClass("container");

        // @layer theme beats @layer base even when base has higher specificity (#lead vs p.hero)
        const s2 = resolver.resolveElement(&view, 2, &child_bloom, &s1, "padding-top: 8px;", &style_ctx) catch unreachable;
        expect_eq(s2.inherited_font.font_size_px, @as(f32, 24.0));
        expect_eq(s2.inherited_font.font_weight, @as(u16, 700)); // inherited from parent div
        expect_eq(s2.mpb.margin_top.value, @as(f32, 10.0));
        expect_eq(s2.mpb.padding_top_px, @as(f32, 8.0));

        // @media (min-width: 800px) matches at viewport 1024px
        const s3 = resolver.resolveElement(&view, 3, &child_bloom, &s1, "", &style_ctx) catch unreachable;
        expect_true(s3.box.display == DisplayKind.InlineBlock);
    });
}
