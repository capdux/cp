// Tests for css-color-keywords (npm/css-color-keywords@1.0.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { get, getIgnoreCase, has, count, CSS_COLOR_KEYWORDS } from "css-color-keywords";

test("css-color-keywords: lookup known colors", () => {
    expect(count()).toBe(146);
    expect(CSS_COLOR_KEYWORDS.len).toBe(146);

    expect(std.mem.eql(u8, get("black").?, "#000000")).toBe(true);
    expect(std.mem.eql(u8, get("white").?, "#ffffff")).toBe(true);
    expect(std.mem.eql(u8, get("red").?, "#ff0000")).toBe(true);
    expect(std.mem.eql(u8, get("rebeccapurple").?, "#663399")).toBe(true);
    expect(std.mem.eql(u8, get("cornflowerblue").?, "#6495ed")).toBe(true);
    expect(std.mem.eql(u8, get("lightgoldenrodyellow").?, "#fafad2")).toBe(true);
    expect(has("tomato")).toBe(true);
    expect(has("notacolor")).toBe(false);
    expect(get("notacolor") == null).toBe(true);
});

test("css-color-keywords: case-insensitive lookup", () => {
    expect(std.mem.eql(u8, getIgnoreCase("RebeccaPurple").?, "#663399")).toBe(true);
    expect(std.mem.eql(u8, getIgnoreCase("DARKSLATEGREY").?, "#2f4f4f")).toBe(true);
    expect(getIgnoreCase("UNKNOWN") == null).toBe(true);
});
