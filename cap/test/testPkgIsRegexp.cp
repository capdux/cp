// Tests for is-regexp (npm is-regexp@3.1.0 1:1 port)

import { test, expect } from "cap:test";
import {
    REGEXP_TO_STRING_TAG,
    ValueKind,
    ValueTag,
    isRegexp,
    isRegexpTag,
    isRegexpLiteral,
} from "../../packages/is-regexp/src/index.cp";

test("isRegexp detects RegExp values and rejects non-RegExp values", () => {
    expect(isRegexp(ValueTag.regexp())).toBe(true);
    expect(isRegexp(ValueTag.fromTag("[object RegExp]"))).toBe(true);
    expect(isRegexp(ValueTag.fromTag(REGEXP_TO_STRING_TAG))).toBe(true);

    expect(isRegexp(ValueTag.of(.String))).toBe(false);
    expect(isRegexp(ValueTag.of(.Number))).toBe(false);
    expect(isRegexp(ValueTag.of(.Boolean))).toBe(false);
    expect(isRegexp(ValueTag.of(.Null))).toBe(false);
    expect(isRegexp(ValueTag.of(.Undefined))).toBe(false);
    expect(isRegexp(ValueTag.of(.Object))).toBe(false);
    expect(isRegexp(ValueTag.of(.Array))).toBe(false);
    expect(isRegexp(ValueTag.of(.Function))).toBe(false);
    expect(isRegexp(ValueTag.of(.Date))).toBe(false);
    expect(isRegexp(ValueTag.fromTag("[object String]"))).toBe(false);
});

test("isRegexpTag checks exact toString tag", () => {
    expect(isRegexpTag("[object RegExp]")).toBe(true);
    expect(isRegexpTag("[object regexp]")).toBe(false);
    expect(isRegexpTag("[object Object]")).toBe(false);
    expect(isRegexpTag("")).toBe(false);
});

test("isRegexpLiteral validates JS regex literal syntax", () => {
    expect(isRegexpLiteral("/foo/")).toBe(true);
    expect(isRegexpLiteral("/foo/gi")).toBe(true);
    expect(isRegexpLiteral("/a\\/b[c/d]+/msu")).toBe(true);
    expect(isRegexpLiteral("//")).toBe(false);
    expect(isRegexpLiteral("/foo/gg")).toBe(false);
    expect(isRegexpLiteral("/foo/z")).toBe(false);
    expect(isRegexpLiteral("/unterminated")).toBe(false);
    expect(isRegexpLiteral("/[unclosed/")).toBe(false);
    expect(isRegexpLiteral("foo")).toBe(false);
});
