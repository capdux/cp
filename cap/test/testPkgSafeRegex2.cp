// Tests for safe-regex2 (npm/safe-regex2@5.1.2)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    DEFAULT_LIMIT,
    SafeRegexOptions,
    RegExpLike,
    isRegExpLiteral,
    extractRegExpSource,
    inspectRegex,
    safeRegex,
    safeRegexWithOptions,
    safeRegexFromRegExp,
} from "../../packages/safe-regex2/src/index.cp";

test("safe-regex2: good regexes are safe", () => {
    expect(DEFAULT_LIMIT).toBe(25);
    expect(safeRegex("\\bOakland\\b")).toBe(true);
    expect(safeRegex("\\b(Oakland|San Francisco)\\b")).toBe(true);
    expect(safeRegex("^\\d+1337\\d+$")).toBe(true);
    expect(safeRegex("^\\d+(1337|404)\\d+$")).toBe(true);
    expect(safeRegex("^\\d+(1337|404)*\\d+$")).toBe(true);

    // 25 repetitions of a? followed by 25 a's -> 25 <= default limit 25 -> safe
    const re25 = "a?a?a?a?a?a?a?a?a?a?a?a?a?a?a?a?a?a?a?a?a?a?a?a?a?aaaaaaaaaaaaaaaaaaaaaaaaa";
    expect(safeRegex(re25)).toBe(true);
});

test("safe-regex2: bad / exponential regexes are unsafe", () => {
    expect(safeRegex("^(a?){25}(a){25}$")).toBe(false);
    // 26 repetitions of a? -> exceeds default limit 25
    const re26 = "a?a?a?a?a?a?a?a?a?a?a?a?a?a?a?a?a?a?a?a?a?a?a?a?a?a?aaaaaaaaaaaaaaaaaaaaaaaaaa";
    expect(safeRegex(re26)).toBe(false);
    expect(safeRegex("(x+x+)+y")).toBe(false);
    expect(safeRegex("foo|(x+x+)+y")).toBe(false);
    expect(safeRegex("(a+){10}y")).toBe(false);
    expect(safeRegex("(a+){2}y")).toBe(false);
    expect(safeRegex("(.*){1,32000}[bc]")).toBe(false);
    expect(safeRegex("(a+|b+)+")).toBe(false);
});

test("safe-regex2: limit option and RegExpLike", () => {
    const re26 = "a?a?a?a?a?a?a?a?a?a?a?a?a?a?a?a?a?a?a?a?a?a?a?a?a?a?aaaaaaaaaaaaaaaaaaaaaaaaaa";
    expect(safeRegexWithOptions(re26, SafeRegexOptions.withLimit(50))).toBe(true);
    expect(safeRegexWithOptions(re26, SafeRegexOptions.withLimit(24))).toBe(false);

    const reObj = RegExpLike.init("^\\d+(1337|404)*\\d+$", "i");
    expect(safeRegexFromRegExp(reObj, null)).toBe(true);
    expect(safeRegexFromRegExp(RegExpLike.init("(a+)+", ""), null)).toBe(false);
});

test("safe-regex2: invalid regexes and literal helper", () => {
    expect(safeRegex("*Oakland*")).toBe(false);
    expect(safeRegex("hey(yoo))")).toBe(false);
    expect(safeRegex("abcde(?>hellow)")).toBe(false);
    expect(safeRegex("[abc")).toBe(false);

    expect(isRegExpLiteral("/^\\d+$/i")).toBe(true);
    expect(isRegExpLiteral("plain")).toBe(false);
    expect(std.mem.eql(u8, extractRegExpSource("/^\\d+$/i"), "^\\d+$")).toBe(true);

    const m = inspectRegex("(a+)+");
    expect(m.valid).toBe(true);
    expect(m.star_height).toBe(2);
});
