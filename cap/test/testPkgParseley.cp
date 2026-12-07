// cap/test/testPkgParseley.cp — Tests for parseley package
import { test, expect } from "cap:test";
import {
    ParseleyError,
    Specificity,
    AttrMatcher,
    AttrModifier,
    CombinatorKind,
    SimpleSelector,
    CompoundSelector,
    ListSelector,
    Selector,
    NormalizeMode,
    NormalizeOptions,
    parse,
    parse1,
    serialize,
    serializeList,
    serializeCompound,
    normalize,
    compareSpecificity,
    compareCompoundSelectors,
    unescapeCss,
    prettyPrintPosition,
} from "parseley";

const std = @import("std");

test("parseley: parse, parse1, specificity, and serialize roundtrip", () => {
    let arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    const list_ast = try parse(alloc, "div#main.active[data-id=\"42\" i] > span:hover, a[href^=https]");
    expect(list_ast.list.len == 2).toBe(true);

    // First complex selector: div#main.active[data-id="42" i] > span:hover
    // Specificity: id=1, class/attr/pc=3 (.active, [data-id], :hover), tag=2 (div, span)
    const first = list_ast.list[0];
    expect(first.specificity[0] == 1).toBe(true);
    expect(first.specificity[1] == 3).toBe(true);
    expect(first.specificity[2] == 2).toBe(true);

    const ser = try serializeList(alloc, list_ast);
    expect(std.mem.eql(u8, ser, "div#main.active[data-id=\"42\"i]>span:hover,a[href^=\"https\"]")).toBe(true);

    const single = try parse1(alloc, "svg|rect.box");
    expect(single.specificity[0] == 0).toBe(true);
    expect(single.specificity[1] == 1).toBe(true);
    expect(single.specificity[2] == 1).toBe(true);
    const single_ser = try serializeCompound(alloc, single);
    expect(std.mem.eql(u8, single_ser, "svg|rect.box")).toBe(true);
});

test("parseley: functional pseudo-classes :is(), :where(), :not()", () => {
    let arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    const is_ast = try parse1(alloc, ":is(div, #hero, .btn)");
    // :is() takes max specificity of its arguments -> #hero = [1, 0, 0]
    expect(is_ast.specificity[0] == 1).toBe(true);
    expect(is_ast.specificity[1] == 0).toBe(true);
    expect(is_ast.specificity[2] == 0).toBe(true);

    const where_ast = try parse1(alloc, ":where(#hero, .btn)");
    // :where() always has specificity [0, 0, 0]
    expect(where_ast.specificity[0] == 0).toBe(true);
    expect(where_ast.specificity[1] == 0).toBe(true);
    expect(where_ast.specificity[2] == 0).toBe(true);

    const not_ast = try parse1(alloc, "li:not(.disabled, #first)");
    // li [0,0,1] + :not max([0,1,0], [1,0,0]) = [1,0,1]
    expect(not_ast.specificity[0] == 1).toBe(true);
    expect(not_ast.specificity[1] == 0).toBe(true);
    expect(not_ast.specificity[2] == 1).toBe(true);

    expect(compareCompoundSelectors(where_ast, is_ast) == -1).toBe(true);
    expect(compareSpecificity([1, 0, 1], [1, 0, 0]) == 1).toBe(true);
});

test("parseley: normalize in html and xml modes, unescapeCss, and prettyPrintPosition", () => {
    let arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    let sel = Selector{
        list: try parse(alloc, ".b.a#id DIV[TYPE=Text], SPAN"),
    };
    const norm_attrs: [1][]const u8 = ["type"];
    * = try normalize(alloc, &sel, NormalizeOptions{
        mode: NormalizeMode.html,
        attributes_with_normalized_values: &norm_attrs,
    });
    const out_html = try serialize(alloc, sel);
    expect(std.mem.eql(u8, out_html, "#id.a.b div[type=\"text\"i],span")).toBe(true);

    let xml_sel = Selector{
        compound: try parse1(alloc, "MyTag[Attr=\"Val\"]"),
    };
    * = try normalize(alloc, &xml_sel, NormalizeOptions{
        mode: NormalizeMode.xml,
        allow_unspecified_case_sensitivity_for_attributes: true,
    });
    const out_xml = try serialize(alloc, xml_sel);
    expect(std.mem.eql(u8, out_xml, "MyTag[Attr=\"Val\"]")).toBe(true);

    const unesc = try unescapeCss(alloc, "foo\\31 \\:bar");
    expect(std.mem.eql(u8, unesc, "foo1:bar")).toBe(true);

    const pp = try prettyPrintPosition(alloc, "div > ?", 6, 1);
    expect(std.mem.endsWith(u8, pp, "      ^")).toBe(true);
});
