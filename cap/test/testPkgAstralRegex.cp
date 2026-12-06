// Tests for astral-regex (npm astral-regex@2.0.0 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    ASTRAL_PATTERN,
    ASTRAL_EXACT_PATTERN,
    Options,
    AstralRegex,
    astralRegex,
    isAstralCodePoint,
    isHighSurrogate,
    isLowSurrogate,
    isSurrogatePair,
    decodeSurrogatePair,
    encodeSurrogatePair,
    hasAstral,
    isExactAstral,
} from "../../packages/astral-regex/src/index.cp";

test("1. astral-regex — pattern, flags, and Unicode surrogate pair helpers", () => {
    const re_any = astralRegex(Options {});
    const re_exact = astralRegex(Options { exact: true });

    expect(std.mem.eql(u8, re_any.pattern(), ASTRAL_PATTERN)).toBe(true);
    expect(std.mem.eql(u8, re_any.flags(), "g")).toBe(true);
    expect(std.mem.eql(u8, re_exact.pattern(), ASTRAL_EXACT_PATTERN)).toBe(true);
    expect(std.mem.eql(u8, re_exact.flags(), "")).toBe(true);

    expect(isAstralCodePoint(0xFFFF)).toBe(false);
    expect(isAstralCodePoint(0x10000)).toBe(true);
    expect(isAstralCodePoint(0x1F984)).toBe(true);
    expect(isAstralCodePoint(0x10FFFF)).toBe(true);
    expect(isAstralCodePoint(0x110000)).toBe(false);

    // U+1F984 (🦄) -> 0xD83E, 0xDD84
    expect(isHighSurrogate(0xD83E)).toBe(true);
    expect(isLowSurrogate(0xDD84)).toBe(true);
    expect(isSurrogatePair(0xD83E, 0xDD84)).toBe(true);
    expect(isSurrogatePair(0xDD84, 0xD83E)).toBe(false);

    const decoded = decodeSurrogatePair(0xD83E, 0xDD84);
    expect(decoded != null).toBe(true);
    expect(decoded.? == 0x1F984).toBe(true);
    expect(decodeSurrogatePair(0x0041, 0x0042) == null).toBe(true);

    const encoded = encodeSurrogatePair(0x1F984);
    expect(encoded != null).toBe(true);
    expect(encoded.?[0] == 0xD83E).toBe(true);
    expect(encoded.?[1] == 0xDD84).toBe(true);
    expect(encodeSurrogatePair(0x0041) == null).toBe(true);
});

test("2. astral-regex — UTF-8 exact and global matching", () => {
    const unicorn = "\xF0\x9F\xA6\x84"; // U+1F984 🦄
    const pile = "\xF0\x9F\x92\xA9"; // U+1F4A9 💩
    const mixed = "foo \xF0\x9F\xA6\x84 \xF0\x9F\x92\xA9 bar";

    expect(isExactAstral(unicorn)).toBe(true);
    expect(isExactAstral(pile)).toBe(true);
    expect(isExactAstral(mixed)).toBe(false);
    expect(isExactAstral("a")).toBe(false);
    expect(isExactAstral("")).toBe(false);
    expect(isExactAstral("\xE4\xB8\xAD")).toBe(false); // U+4E2D BMP char

    expect(hasAstral(unicorn)).toBe(true);
    expect(hasAstral(mixed)).toBe(true);
    expect(hasAstral("hello world")).toBe(false);
    expect(hasAstral("\xC3\xA9\xE4\xB8\xAD")).toBe(false);
    // Reject overlong 4-byte UTF-8
    expect(hasAstral("\xF0\x80\x80\x80")).toBe(false);
});

test("3. astral-regex — matchAll, count, replaceAll, and UTF-16 surrogate pairs", () => {
    const allocator = std.testing.allocator;
    const mixed = "foo \xF0\x9F\xA6\x84 \xF0\x9F\x92\xA9 bar";
    const re_any = astralRegex(Options {});

    expect(re_any.count(mixed) == 2).toBe(true);
    expect(re_any.count("plain ascii") == 0).toBe(true);

    const matches = try re_any.matchAll(allocator, mixed);
    defer allocator.free(matches);
    expect(matches.len == 2).toBe(true);
    expect(matches[0].codepoint == 0x1F984).toBe(true);
    expect(matches[0].start == 4).toBe(true);
    expect(matches[0].end == 8).toBe(true);
    expect(matches[1].codepoint == 0x1F4A9).toBe(true);
    expect(matches[1].start == 9).toBe(true);
    expect(matches[1].end == 13).toBe(true);

    const replaced = try re_any.replaceAll(allocator, mixed, "*");
    defer allocator.free(replaced);
    expect(std.mem.eql(u8, replaced, "foo * * bar")).toBe(true);

    // UTF-16 surrogate pair detection & extraction
    const units_exact: [2]u16 = [0xD83E, 0xDD84];
    const units_mixed: [6]u16 = [0x0041, 0xD83E, 0xDD84, 0xD800, 0xD83D, 0xDCA9];
    const re_exact = astralRegex(Options { exact: true });

    expect(re_exact.testUtf16(&units_exact)).toBe(true);
    expect(re_exact.testUtf16(&units_mixed)).toBe(false);
    expect(re_any.testUtf16(&units_mixed)).toBe(true);

    const utf16_idx = try re_any.matchUtf16(allocator, &units_mixed);
    defer allocator.free(utf16_idx);
    expect(utf16_idx.len == 2).toBe(true);
    expect(utf16_idx[0] == 1).toBe(true);
    expect(utf16_idx[1] == 4).toBe(true);
});
