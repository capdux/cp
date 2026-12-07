// Tests for hyphenate-style-name (npm/hyphenate-style-name@1.1.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { hyphenateStyleName } from "hyphenate-style-name";

test("hyphenate-style-name: standard, vendor prefixes, and ms prefix", () => {
    const alloc = std.testing.allocator;

    const a = try hyphenateStyleName(alloc, "backgroundColor");
    defer alloc.free(a);
    expect(std.mem.eql(u8, a, "background-color")).toBe(true);

    const b = try hyphenateStyleName(alloc, "MozTransition");
    defer alloc.free(b);
    expect(std.mem.eql(u8, b, "-moz-transition")).toBe(true);

    const c = try hyphenateStyleName(alloc, "msTransition");
    defer alloc.free(c);
    expect(std.mem.eql(u8, c, "-ms-transition")).toBe(true);

    const d = try hyphenateStyleName(alloc, "MsTransition");
    defer alloc.free(d);
    expect(std.mem.eql(u8, d, "-ms-transition")).toBe(true);

    const e = try hyphenateStyleName(alloc, "WebkitTransform");
    defer alloc.free(e);
    expect(std.mem.eql(u8, e, "-webkit-transform")).toBe(true);

    const f = try hyphenateStyleName(alloc, "color");
    defer alloc.free(f);
    expect(std.mem.eql(u8, f, "color")).toBe(true);
});
