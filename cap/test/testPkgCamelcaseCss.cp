// Tests for camelcase-css (npm camelcase-css@2.0.1 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    camelCaseCss,
    camelCaseCSS,
    camelCaseCssBuf,
} from "../../packages/camelcase-css/src/index.cp";

test("1. camelcase-css — standard properties, vendor prefixes & float special case", () => {
    const alloc = std.testing.allocator;

    const r1 = try camelCaseCss(alloc, "border-radius");
    defer alloc.free(r1);
    expect(std.mem.eql(u8, r1, "borderRadius")).toBe(true);

    const r2 = try camelCaseCSS(alloc, "background-color");
    defer alloc.free(r2);
    expect(std.mem.eql(u8, r2, "backgroundColor")).toBe(true);

    const r3 = try camelCaseCss(alloc, "-webkit-border-radius");
    defer alloc.free(r3);
    expect(std.mem.eql(u8, r3, "WebkitBorderRadius")).toBe(true);

    const r4 = try camelCaseCss(alloc, "-moz-border-radius");
    defer alloc.free(r4);
    expect(std.mem.eql(u8, r4, "MozBorderRadius")).toBe(true);

    const r5 = try camelCaseCss(alloc, "-ms-border-radius");
    defer alloc.free(r5);
    expect(std.mem.eql(u8, r5, "msBorderRadius")).toBe(true);

    const r6 = try camelCaseCss(alloc, "float");
    defer alloc.free(r6);
    expect(std.mem.eql(u8, r6, "cssFloat")).toBe(true);

    const r7 = try camelCaseCss(alloc, "FLOAT");
    defer alloc.free(r7);
    expect(std.mem.eql(u8, r7, "cssFloat")).toBe(true);
});

test("2. camelcase-css — custom properties (--*), trailing dashes & zero-alloc buf API", () => {
    let buf: [64]u8 = undefined;

    // Preserves CSS custom properties verbatim
    expect(std.mem.eql(u8, camelCaseCssBuf("--custom-prop", buf[0..64]), "--custom-prop")).toBe(true);
    expect(std.mem.eql(u8, camelCaseCssBuf("--My-Color-Var", buf[0..64]), "--My-Color-Var")).toBe(true);

    // Case normalization + vendor prefix
    expect(std.mem.eql(u8, camelCaseCssBuf("-MS-GRID-ROW", buf[0..64]), "msGridRow")).toBe(true);
    expect(std.mem.eql(u8, camelCaseCssBuf("FONT-SIZE", buf[0..64]), "fontSize")).toBe(true);

    // Trailing dash stripped (matches /-(\w|$)/g)
    expect(std.mem.eql(u8, camelCaseCssBuf("foo-", buf[0..64]), "foo")).toBe(true);
    expect(std.mem.eql(u8, camelCaseCssBuf("", buf[0..64]), "")).toBe(true);
});
