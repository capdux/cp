// Tests for astral-regex (npm astral-regex@2.0.0 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    ASTRAL_PATTERN,
    ASTRAL_EXACT_PATTERN,
    isSurrogatePair,
    isAstralUtf8At,
    isExactAstral,
    hasAstral,
} from "../../packages/astral-regex/src/index.cp";

test("1. astral-regex — patterns & UTF-16 surrogate pairs", () => {
    expect(std.mem.eql(u8, ASTRAL_PATTERN, "[\\uD800-\\uDBFF][\\uDC00-\\uDFFF]")).toBe(true);
    expect(std.mem.eql(u8, ASTRAL_EXACT_PATTERN, "^[\\uD800-\\uDBFF][\\uDC00-\\uDFFF]$")).toBe(true);
    expect(isSurrogatePair(0xD83E, 0xDD84)).toBe(true);
    expect(isSurrogatePair(0xDD84, 0xD83E)).toBe(false);
    expect(isSurrogatePair(0x0041, 0x0042)).toBe(false);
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
    expect(isExactAstral("\xE4\xB8\xAD")).toBe(false);

    expect(hasAstral(unicorn)).toBe(true);
    expect(hasAstral(mixed)).toBe(true);
    expect(isAstralUtf8At(mixed, 4)).toBe(true);
    expect(hasAstral("hello world")).toBe(false);
    expect(hasAstral("\xC3\xA9\xE4\xB8\xAD")).toBe(false);
    expect(hasAstral("\xF0\x80\x80\x80")).toBe(false);
    expect(hasAstral("\xF4\x90\x80\x80")).toBe(false);
});
