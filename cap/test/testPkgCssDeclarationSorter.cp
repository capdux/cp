// Tests for css-declaration-sorter (npm/css-declaration-sorter@7.4.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Order,
    CssNode,
    SorterOptions,
    parseOrder,
    removeVendorPrefix,
    isShorthandOverride,
    sortDeclarations,
    sortCssBlock,
} from "css-declaration-sorter";

test("css-declaration-sorter: alphabetical order sorting", () => {
    const alloc = std.testing.allocator;
    const sorted = try sortCssBlock(alloc, "z-index: 1; display: block; color: red;", SorterOptions{ order: Order.Alphabetical });
    defer alloc.free(sorted);
    expect(sorted).toBe("color: red; display: block; z-index: 1;");
});

test("css-declaration-sorter: smacss and concentric-css orders", () => {
    const alloc = std.testing.allocator;
    const smacss = try sortCssBlock(alloc, "color: red; position: absolute; display: flex;", SorterOptions{ order: Order.Smacss });
    defer alloc.free(smacss);
    expect(smacss).toBe("display: flex; position: absolute; color: red;");

    const concentric = try sortCssBlock(alloc, "color: blue; display: block; width: 10px;", SorterOptions{ order: Order.ConcentricCss });
    defer alloc.free(concentric);
    expect(concentric).toBe("display: block; width: 10px; color: blue;");
});

test("css-declaration-sorter: keep_overrides preserves shorthand-longhand order", () => {
    expect(removeVendorPrefix("-webkit-border-radius")).toBe("border-radius");
    expect(isShorthandOverride("border", "border-top")).toBe(true);
    expect(isShorthandOverride("border-top", "border")).toBe(true);
    expect(isShorthandOverride("color", "display")).toBe(false);

    const alloc = std.testing.allocator;
    const kept = try sortCssBlock(alloc, "border-top: 1px solid; border: 2px solid;", SorterOptions{ order: Order.Alphabetical, keep_overrides: true });
    defer alloc.free(kept);
    expect(kept).toBe("border-top: 1px solid; border: 2px solid;");
});

test("css-declaration-sorter: parseOrder and mixed node types", () => {
    expect(parseOrder("smacss").? == Order.Smacss).toBe(true);
    expect(parseOrder("concentric-css").? == Order.ConcentricCss).toBe(true);
    expect(parseOrder("frakto").? == Order.Frakto).toBe(true);
    expect(parseOrder("unknown") == null).toBe(true);

    let nodes: [3]CssNode = [
        CssNode.rule(".child"),
        CssNode.decl("z-index", "2"),
        CssNode.decl("color", "green"),
    ];
    sortDeclarations(nodes[0..], SorterOptions{ order: Order.Alphabetical });
    expect(nodes[0].prop).toBe("color");
    expect(nodes[1].prop).toBe("z-index");
    expect(nodes[2].prop).toBe(".child");
});
