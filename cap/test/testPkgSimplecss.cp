// Tests for simplecss (crates.io/simplecss@0.2.2)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    StyleSheet,
    Selector,
    SelectorTokenizer,
    SelectorToken,
    DeclarationTokenizer,
    Declaration,
    AttributeOperator,
    AttributeSelectorData,
    PseudoClass,
    CssError,
    TextPos,
} from "simplecss";

struct MockNode {
    tag: []const u8,
    id: ([]const u8)?,
    css_class: ([]const u8)?,
    lang: ([]const u8)?,
    is_first_child: bool,
    parent: (*const MockNode)?,
    prev: (*const MockNode)?,

    pub fn parentElement(): (*const MockNode)? {
        return _.parent;
    }

    pub fn prevSiblingElement(): (*const MockNode)? {
        return _.prev;
    }

    pub fn hasLocalName(name: []const u8): bool {
        return std.mem.eql(u8, _.tag, name);
    }

    pub fn attributeMatches(local_name: []const u8, op: AttributeOperator): bool {
        if (std.mem.eql(u8, local_name, "id")) {
            if (v := _.id) return op.matches(v);
            return false;
        }
        if (std.mem.eql(u8, local_name, "class")) {
            if (v := _.css_class) return op.matches(v);
            return false;
        }
        if (std.mem.eql(u8, local_name, "lang")) {
            if (v := _.lang) return op.matches(v);
            return false;
        }
        return false;
    }

    pub fn pseudoClassMatches(pclass: PseudoClass): bool {
        return switch (pclass) {
            .FirstChild => _.is_first_child,
            .Lang => |l| if (v := _.lang) AttributeOperator { .StartsWith = l }.matches(v) else false,
            else => false,
        };
    }
}

test("simplecss: DeclarationTokenizer parses declarations and !important", () => {
    let t = DeclarationTokenizer.from("background: url(\"img.png\"); /* comment */ color: red !important; margin: 10px 5%");
    const d1 = t.next().?;
    expect(d1.eql(Declaration { name: "background", value: "url(\"img.png\")", important: false })).toBe(true);

    const d2 = t.next().?;
    expect(d2.eql(Declaration { name: "color", value: "red", important: true })).toBe(true);

    const d3 = t.next().?;
    expect(d3.eql(Declaration { name: "margin", value: "10px 5%", important: false })).toBe(true);

    expect(t.next() == null).toBe(true);
});

test("simplecss: SelectorTokenizer tokenizes combinators, attributes, and pseudo-classes", () => {
    let t = SelectorTokenizer.from("div > p.lead#intro[lang|='en']:first-child:lang(en-US) + span");

    expect(t.next().?.ok.eql(SelectorToken { .TypeSelector = "div" })).toBe(true);
    expect(t.next().?.ok.eql(SelectorToken { .ChildCombinator = {} })).toBe(true);
    expect(t.next().?.ok.eql(SelectorToken { .TypeSelector = "p" })).toBe(true);
    expect(t.next().?.ok.eql(SelectorToken { .ClassSelector = "lead" })).toBe(true);
    expect(t.next().?.ok.eql(SelectorToken { .IdSelector = "intro" })).toBe(true);
    expect(t.next().?.ok.eql(SelectorToken {
        .AttributeSelector = AttributeSelectorData {
            name: "lang",
            op: AttributeOperator { .StartsWith = "en" },
        },
    })).toBe(true);
    expect(t.next().?.ok.eql(SelectorToken { .PseudoClass = "first-child" })).toBe(true);
    expect(t.next().?.ok.eql(SelectorToken { .LangPseudoClass = "en-US" })).toBe(true);
    expect(t.next().?.ok.eql(SelectorToken { .AdjacentCombinator = {} })).toBe(true);
    expect(t.next().?.ok.eql(SelectorToken { .TypeSelector = "span" })).toBe(true);
    expect(t.next() == null).toBe(true);
});

test("simplecss: Selector specificity, formatting, and DOM matching", () => {
    const allocator = std.heap.page_allocator;
    let sel = Selector.parse(allocator, "div#main > p.note:first-child").?;
    defer sel.deinit(allocator);

    const spec = sel.specificity();
    expect(spec[0]).toBe(1); // #main
    expect(spec[1]).toBe(2); // .note + :first-child
    expect(spec[2]).toBe(2); // div + p

    const formatted = try sel.toString(allocator);
    defer allocator.free(formatted);
    expect(std.mem.eql(u8, formatted, "div[id='main'] > p[class~='note']:first-child")).toBe(true);

    const root = MockNode {
        tag: "div",
        id: "main",
        css_class: null,
        lang: "en-US",
        is_first_child: true,
        parent: null,
        prev: null,
    };
    const p1 = MockNode {
        tag: "p",
        id: null,
        css_class: "hero note",
        lang: "en-US",
        is_first_child: true,
        parent: &root,
        prev: null,
    };
    const p2 = MockNode {
        tag: "p",
        id: null,
        css_class: "note",
        lang: "fr",
        is_first_child: false,
        parent: &root,
        prev: &p1,
    };

    expect(sel.matches(&p1)).toBe(true);
    expect(sel.matches(&p2)).toBe(false);

    let adj = Selector.parse(allocator, "p.hero + p").?;
    defer adj.deinit(allocator);
    expect(adj.matches(&p2)).toBe(true);
    expect(adj.matches(&p1)).toBe(false);
});

test("simplecss: StyleSheet parses rules, skips at-rules, sorts by specificity", () => {
    const allocator = std.heap.page_allocator;
    let sheet = StyleSheet.parse(
        allocator,
        "@media screen { body { color: black; } } #app { color: blue; } .btn, a { color: red; } * { margin: 0; } div {}",
    );
    defer sheet.deinit();

    // Empty `div {}` removed; `@media` skipped; 4 rules sorted by specificity:
    // `*` [0,0,0], `a` [0,0,1], `.btn` [0,1,0], `#app` [1,0,0]
    expect(sheet.rules.items.len).toBe(4);
    expect(sheet.rules.items[0].selector.specificity()[2]).toBe(0);
    expect(sheet.rules.items[1].selector.specificity()[2]).toBe(1);
    expect(sheet.rules.items[2].selector.specificity()[1]).toBe(1);
    expect(sheet.rules.items[3].selector.specificity()[0]).toBe(1);

    const rendered = try sheet.toString(allocator);
    defer allocator.free(rendered);
    expect(std.mem.indexOf(u8, rendered, "* { margin:0; }") != null).toBe(true);
    expect(std.mem.indexOf(u8, rendered, "*[id='app'] { color:blue; }") != null).toBe(true);
});

test("simplecss: AttributeOperator and CssError formatting", () => {
    const op_sw = AttributeOperator { .StartsWith = "en" };
    expect(op_sw.matches("en")).toBe(true);
    expect(op_sw.matches("en-US")).toBe(true);
    expect(op_sw.matches("english")).toBe(false);

    const op_c = AttributeOperator { .Contains = "btn" };
    expect(op_c.matches("primary btn lg")).toBe(true);
    expect(op_c.matches("btn-lg")).toBe(false);

    let buf: [64]u8 = undefined;
    const e = CssError { .InvalidIdent = TextPos.init(2, 5) };
    expect(std.mem.eql(u8, e.formatBuf(&buf), "invalid ident at 2:5")).toBe(true);
});
