// Tests for comment-parser (npm/comment-parser@1.4.11)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    DEFAULT_MARKERS,
    Spacing,
    ProblemCode,
    ParseOptions,
    parse,
    freeBlocks,
    stringify,
    inspect,
    transformIndent,
    transformCrlf,
    transformAlign,
} from "comment-parser";

test("comment-parser: parse JSDoc block with description, tags, types, optional defaults", () => {
    const alloc = std.testing.allocator;
    const src =
        \\/**
        \\ * Compute a greeting message.
        \\ * Supports multi-line descriptions.
        \\ *
        \\ * @param {string} name The user name
        \\ * @param {number} [retries=3] Retry attempts
        \\ * @param {{host: string, port: number}} [opts] Connection options
        \\ * @returns {string} Formatted greeting
        \\ */
    ;

    const blocks = try parse(alloc, src, ParseOptions {});
    defer freeBlocks(alloc, blocks);

    expect(blocks.len).toBe(1);
    expect(std.mem.eql(u8, blocks[0].description, "Compute a greeting message. Supports multi-line descriptions.")).toBe(true);
    expect(blocks[0].tags.items.len).toBe(4);

    const t0 = blocks[0].tags.items[0];
    expect(std.mem.eql(u8, t0.tag, "param")).toBe(true);
    expect(std.mem.eql(u8, t0.type_str, "string")).toBe(true);
    expect(std.mem.eql(u8, t0.name, "name")).toBe(true);
    expect(t0.optional).toBe(false);
    expect(t0.default_val == null).toBe(true);
    expect(std.mem.eql(u8, t0.description, "The user name")).toBe(true);

    const t1 = blocks[0].tags.items[1];
    expect(std.mem.eql(u8, t1.tag, "param")).toBe(true);
    expect(std.mem.eql(u8, t1.type_str, "number")).toBe(true);
    expect(std.mem.eql(u8, t1.name, "retries")).toBe(true);
    expect(t1.optional).toBe(true);
    expect(std.mem.eql(u8, t1.default_val.?, "3")).toBe(true);
    expect(std.mem.eql(u8, t1.description, "Retry attempts")).toBe(true);

    const t2 = blocks[0].tags.items[2];
    expect(std.mem.eql(u8, t2.type_str, "{host: string, port: number}")).toBe(true);
    expect(std.mem.eql(u8, t2.name, "opts")).toBe(true);
    expect(t2.optional).toBe(true);
    expect(t2.default_val == null).toBe(true);

    const t3 = blocks[0].tags.items[3];
    expect(std.mem.eql(u8, t3.tag, "returns")).toBe(true);
    expect(std.mem.eql(u8, t3.type_str, "string")).toBe(true);

    const roundtrip = try stringify(alloc, blocks[0]);
    defer alloc.free(roundtrip);
    expect(std.mem.eql(u8, roundtrip, src)).toBe(true);
});

test("comment-parser: ignores /***/ and /**/ and respects fenced code blocks", () => {
    const alloc = std.testing.allocator;
    const src =
        \\/**/
        \\/*** ignored block */
        \\/**
        \\ * Real block
        \\ * ```
        \\ * @notATag inside fence
        \\ * ```
        \\ * @since 1.0.0
        \\ */
    ;

    const blocks = try parse(alloc, src, ParseOptions {});
    defer freeBlocks(alloc, blocks);

    expect(blocks.len).toBe(1);
    expect(blocks[0].tags.items.len).toBe(1);
    expect(std.mem.eql(u8, blocks[0].tags.items[0].tag, "since")).toBe(true);
    expect(std.mem.eql(u8, blocks[0].tags.items[0].name, "1.0.0")).toBe(true);
});

test("comment-parser: detects unpaired curlies and unpaired brackets problems", () => {
    const alloc = std.testing.allocator;
    const bad_type = "/** @param {string name */";
    const b1 = try parse(alloc, bad_type, ParseOptions {});
    defer freeBlocks(alloc, b1);
    expect(b1.len).toBe(1);
    expect(b1[0].problems.items.len).toBe(1);
    expect(b1[0].problems.items[0].code == ProblemCode.spec_type_unpaired_curlies).toBe(true);

    const bad_name = "/** @param {string} [unclosed */";
    const b2 = try parse(alloc, bad_name, ParseOptions {});
    defer freeBlocks(alloc, b2);
    expect(b2.len).toBe(1);
    expect(b2[0].problems.items.len).toBe(1);
    expect(b2[0].problems.items[0].code == ProblemCode.spec_name_unpaired_brackets).toBe(true);
});

test("comment-parser: inspect and transforms (align, indent, crlf)", () => {
    const alloc = std.testing.allocator;
    const src =
        \\/**
        \\ * @param {string} a Short
        \\ * @returns {number} Result
        \\ */
    ;
    let blocks = try parse(alloc, src, ParseOptions { spacing: Spacing.compact });
    defer freeBlocks(alloc, blocks);

    const table = try inspect(alloc, blocks[0]);
    defer alloc.free(table);
    expect(std.mem.indexOf(u8, table, "|line|start|delimiter|") != null).toBe(true);

    try transformAlign(alloc, &blocks[0], DEFAULT_MARKERS);
    try transformIndent(alloc, &blocks[0], 2);
    transformCrlf(&blocks[0], true);

    const out = try stringify(alloc, blocks[0]);
    defer alloc.free(out);
    expect(std.mem.startsWith(u8, out, "  /**\r\n")).toBe(true);
    expect(std.mem.indexOf(u8, out, "@param   {string} a      Short") != null).toBe(true);
});
