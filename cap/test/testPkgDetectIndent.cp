// cap/test/testPkgDetectIndent.cp — Comprehensive tests for detect-indent package
import { test, expect } from "cap:test";
import {
    Indent,
    IndentType,
    INDENT_TYPE_SPACE,
    INDENT_TYPE_TAB,
    detectIndent,
    encodeIndentsKey,
    decodeIndentsKey,
    makeIndentString,
    shouldIgnoreSingleSpace,
} from "detect-indent";

const std = @import("std");

test("detect-indent: detects 2-space and 4-space indentation", () => {
    const alloc = std.heap.page_allocator;

    const twoSpaces = "{\n  \"a\": 1,\n  \"b\": {\n    \"c\": 2\n  }\n}\n";
    let r2 = try detectIndent(alloc, twoSpaces);
    defer r2.deinit(alloc);
    expect(r2.amount == 2).toBe(true);
    expect(r2.kind != null && r2.kind.? == .space).toBe(true);
    expect(r2.kindName != null && std.mem.eql(u8, r2.kindName.?, INDENT_TYPE_SPACE)).toBe(true);
    expect(std.mem.eql(u8, r2.indent, "  ")).toBe(true);

    const fourSpaces = "fn main() {\n    let x = 1;\n    if (x > 0) {\n        return;\n    }\n}\n";
    let r4 = try detectIndent(alloc, fourSpaces);
    defer r4.deinit(alloc);
    expect(r4.amount == 4).toBe(true);
    expect(r4.kind != null && r4.kind.? == .space).toBe(true);
    expect(std.mem.eql(u8, r4.indent, "    ")).toBe(true);
});

test("detect-indent: detects tab indentation and ignores aligned space comments", () => {
    const alloc = std.heap.page_allocator;

    const tabbed = "/**\n * Comment line 1\n * Comment line 2\n */\nfunction foo() {\n\treturn 1;\n}\n";
    let rt = try detectIndent(alloc, tabbed);
    defer rt.deinit(alloc);
    expect(rt.amount == 1).toBe(true);
    expect(rt.kind != null && rt.kind.? == .tab).toBe(true);
    expect(rt.kindName != null && std.mem.eql(u8, rt.kindName.?, INDENT_TYPE_TAB)).toBe(true);
    expect(std.mem.eql(u8, rt.indent, "\t")).toBe(true);
});

test("detect-indent: fallback to single space and empty/no-indent handling", () => {
    const alloc = std.heap.page_allocator;

    const singleSpace = "a\n b\n  c\n";
    let r1 = try detectIndent(alloc, singleSpace);
    defer r1.deinit(alloc);
    expect(r1.amount == 1).toBe(true);
    expect(r1.kind != null && r1.kind.? == .space).toBe(true);
    expect(std.mem.eql(u8, r1.indent, " ")).toBe(true);

    const none = "foo\nbar\nbaz\n";
    let r0 = try detectIndent(alloc, none);
    defer r0.deinit(alloc);
    expect(r0.amount == 0).toBe(true);
    expect(r0.kind == null).toBe(true);
    expect(r0.kindName == null).toBe(true);
    expect(r0.indent.len == 0).toBe(true);
});

test("detect-indent: helper encode/decode/makeIndentString/shouldIgnoreSingleSpace", () => {
    const alloc = std.heap.page_allocator;

    expect(shouldIgnoreSingleSpace(true, .space, 1)).toBe(true);
    expect(shouldIgnoreSingleSpace(false, .space, 1)).toBe(false);
    expect(shouldIgnoreSingleSpace(true, .tab, 1)).toBe(false);
    expect(shouldIgnoreSingleSpace(true, .space, 2)).toBe(false);

    const key = try encodeIndentsKey(alloc, .space, 4);
    defer alloc.free(key);
    expect(std.mem.eql(u8, key, "s4")).toBe(true);

    const decoded = try decodeIndentsKey(key);
    expect(decoded.kind == .space).toBe(true);
    expect(decoded.amount == 4).toBe(true);

    const s = try makeIndentString(alloc, .tab, 2);
    defer alloc.free(s);
    expect(std.mem.eql(u8, s, "\t\t")).toBe(true);
});
