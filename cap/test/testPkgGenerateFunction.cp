// Tests for generate-function (npm/generate-function@2.3.1)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    RESERVED,
    isReserved,
    isProperty,
    isVariable,
    FormatArg,
    GenFun,
    genfun,
    genfunWithLine,
} from "generate-function";

test("generate-function: generate indented add function", () => {
    const alloc = std.testing.allocator;
    let g = genfun(alloc);
    defer g.deinit();

    try g.line("function add(n) {");
    const args: [1]FormatArg = [FormatArg { Int: 42 }];
    try g.lineFmt("return n + %d", args[0..]);
    try g.line("}");

    const src = try g.toString();
    defer alloc.free(src);
    expect(std.mem.eql(u8, src, "function add(n) {\n  return n + 42\n}")).toBe(true);
});

test("generate-function: property formatting and unique sym generation", () => {
    const alloc = std.testing.allocator;
    let g = genfun(alloc);
    defer g.deinit();

    expect(RESERVED.len == 50).toBe(true);
    expect(isReserved("const")).toBe(true);
    expect(isProperty("foo_1")).toBe(true);
    expect(isProperty("42")).toBe(false);
    expect(isVariable("const")).toBe(false);
    expect(isVariable("myVar")).toBe(true);

    const p1 = try g.propertyOnly("a");
    defer alloc.free(p1);
    expect(std.mem.eql(u8, p1, "a")).toBe(true);

    const p2 = try g.propertyOnly("42");
    defer alloc.free(p2);
    expect(std.mem.eql(u8, p2, "\"42\"")).toBe(true);

    const p3 = try g.property("b", "a");
    defer alloc.free(p3);
    expect(std.mem.eql(u8, p3, "b.a")).toBe(true);

    const p4 = try g.property("b", "42");
    defer alloc.free(p4);
    expect(std.mem.eql(u8, p4, "b[\"42\"]")).toBe(true);

    const s1 = try g.sym("42");
    defer alloc.free(s1);
    expect(std.mem.eql(u8, s1, "tmp")).toBe(true);

    const s2 = try g.sym("a");
    defer alloc.free(s2);
    expect(std.mem.eql(u8, s2, "a")).toBe(true);

    const s3 = try g.sym("a");
    defer alloc.free(s3);
    expect(std.mem.eql(u8, s3, "a1")).toBe(true);

    const s4 = try g.sym("42");
    defer alloc.free(s4);
    expect(std.mem.eql(u8, s4, "tmp1")).toBe(true);

    const s5 = try g.sym("const");
    defer alloc.free(s5);
    expect(std.mem.eql(u8, s5, "tmp2")).toBe(true);
});

test("generate-function: multiline indentation and toFunctionSource with scope", () => {
    const alloc = std.testing.allocator;
    let g = try genfunWithLine(alloc, "function check(x) {\n  if (x) {\n    return 1\n  } else {\n    return 0\n  }\n}");
    defer g.deinit();

    try g.setScope("number", "10");
    const empty_keys: [0]string = [];
    const wrapped = try g.toFunctionSource(empty_keys[0..]);
    defer alloc.free(wrapped);
    expect(std.mem.startsWith(u8, wrapped, "(function(number) { return (function check(x) {")).toBe(true);
});
