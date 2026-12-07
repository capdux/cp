// Tests for text-segmentation (npm/text-segmentation@1.0.3)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    GraphemeClass,
    GraphemeBreaker,
    BREAK_ALLOWED,
    BREAK_NOT_ALLOWED,
    toCodePoints,
    fromCodePoint,
    codePointToClass,
    graphemeBreakAtIndex,
    splitGraphemes,
    graphemeCount,
    splitWords,
    splitSentences,
} from "text-segmentation";

test("text-segmentation: grapheme clusters, emoji ZWJ, flags, and CRLF", () => {
    const alloc = std.testing.allocator;

    // ASCII + CRLF
    const g1 = try splitGraphemes(alloc, "a\r\nb");
    defer alloc.free(g1);
    expect(g1.len).toBe(3);
    expect(std.mem.eql(u8, g1[0], "a")).toBe(true);
    expect(std.mem.eql(u8, g1[1], "\r\n")).toBe(true);
    expect(std.mem.eql(u8, g1[2], "b")).toBe(true);

    // Combining accent: e + U+0301
    const accent = "e\xcc\x81x";
    expect(graphemeCount(accent)).toBe(2);
    const g2 = try splitGraphemes(alloc, accent);
    defer alloc.free(g2);
    expect(g2.len).toBe(2);
    expect(std.mem.eql(u8, g2[0], "e\xcc\x81")).toBe(true);
    expect(std.mem.eql(u8, g2[1], "x")).toBe(true);

    // Regional indicator flag pair: US flag (U+1F1FA U+1F1F8)
    const flag = "\xf0\x9f\x87\xba\xf0\x9f\x87\xb8!";
    const g3 = try splitGraphemes(alloc, flag);
    defer alloc.free(g3);
    expect(g3.len).toBe(2);

    // Code point round-trip + graphemeBreakAtIndex
    const cps = try toCodePoints(alloc, "a\r\n");
    defer alloc.free(cps);
    expect(cps.len).toBe(3);
    expect(codePointToClass(0x0D)).toBe(GraphemeClass.CR);
    expect(codePointToClass(0x0A)).toBe(GraphemeClass.LF);
    expect(std.mem.eql(u8, graphemeBreakAtIndex(cps, 2), BREAK_NOT_ALLOWED)).toBe(true);
    expect(std.mem.eql(u8, graphemeBreakAtIndex(cps, 1), BREAK_ALLOWED)).toBe(true);

    const rt = try fromCodePoint(alloc, cps);
    defer alloc.free(rt);
    expect(std.mem.eql(u8, rt, "a\r\n")).toBe(true);
});

test("text-segmentation: GraphemeBreaker reset, words, and sentences", () => {
    const alloc = std.testing.allocator;

    let br = GraphemeBreaker.init("hi");
    expect(std.mem.eql(u8, br.next().?, "h")).toBe(true);
    expect(std.mem.eql(u8, br.next().?, "i")).toBe(true);
    expect(br.next() == null).toBe(true);
    br.reset();
    expect(std.mem.eql(u8, br.next().?, "h")).toBe(true);

    const words = try splitWords(alloc, "Hello, world! 42");
    defer alloc.free(words);
    expect(words.len).toBe(3);
    expect(std.mem.eql(u8, words[0], "Hello")).toBe(true);
    expect(std.mem.eql(u8, words[1], "world")).toBe(true);
    expect(std.mem.eql(u8, words[2], "42")).toBe(true);

    const sents = try splitSentences(alloc, "First sentence. Second one!");
    defer alloc.free(sents);
    expect(sents.len).toBe(2);
});
