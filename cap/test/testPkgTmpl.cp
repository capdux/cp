// Tests for tmpl (npm/tmpl@1.0.5)
const std = @import("std");
import { test, expect } from "cap:test";
import { Entry, tmpl, compile } from "tmpl";

test("tmpl: basic interpolation", () => {
    const alloc = std.testing.allocator;
    const data: [2]Entry = [
        Entry { key: "name", value: "World" },
        Entry { key: "greeting", value: "Hello" },
    ];
    const r1 = try tmpl(alloc, "{greeting}, {name}!", &data);
    defer alloc.free(r1);
    expect(std.mem.eql(u8, r1, "Hello, World!")).toBe(true);

    const r2 = try tmpl(alloc, "plain text without braces", &data);
    defer alloc.free(r2);
    expect(std.mem.eql(u8, r2, "plain text without braces")).toBe(true);
});

test("tmpl: compiled template and edge cases", () => {
    const alloc = std.testing.allocator;
    const data: [1]Entry = [
        Entry { key: "x", value: "42" },
    ];
    const t = compile("val={ x }, missing={y}, nested={{x}}, open={unclosed");
    const out = try t.render(alloc, &data);
    defer alloc.free(out);
    expect(std.mem.eql(u8, out, "val=42, missing=, nested={42}, open={unclosed")).toBe(true);
});
