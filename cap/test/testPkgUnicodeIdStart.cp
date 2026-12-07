// cap/test/testPkgUnicodeIdStart.cp — Tests for unicode-id-start package
import { test, expect } from "cap:test";
import {
    isIdStart,
    isIdStartUnicode,
    isIdContinue,
    isIdContinueUnicode,
    is_id_start,
    is_id_continue,
    isValidIdent,
    scanIdentPrefix,
    isJsIdStart,
    isJsIdContinue,
} from "unicode-id-start";

test("unicode-id-start: ASCII ID_Start and ID_Continue", () => {
    expect(isIdStart('a')).toBe(true);
    expect(isIdStart('Z')).toBe(true);
    expect(isIdStart('_')).toBe(false);
    expect(isIdStart('0')).toBe(false);
    expect(isIdStart(' ')).toBe(false);

    expect(isIdContinue('a')).toBe(true);
    expect(isIdContinue('Z')).toBe(true);
    expect(isIdContinue('_')).toBe(true);
    expect(isIdContinue('0')).toBe(true);
    expect(isIdContinue('9')).toBe(true);
    expect(isIdContinue('-')).toBe(false);
    expect(is_id_start('x')).toBe(true);
    expect(is_id_continue('7')).toBe(true);
});

test("unicode-id-start: non-ASCII Unicode UAX #31 codepoints", () => {
    // Latin-1 / Greek / Cyrillic / CJK letters
    expect(isIdStart(0x00E9)).toBe(true);   // 'é'
    expect(isIdStart(0x03B1)).toBe(true);   // 'α'
    expect(isIdStart(0x0416)).toBe(true);   // 'Ж'
    expect(isIdStart(0x4E2D)).toBe(true);   // '中'
    expect(isIdStart(0x00B5)).toBe(true);   // 'µ'

    // Combining diacritical mark U+0301: ID_Continue but NOT ID_Start
    expect(isIdStartUnicode(0x0301)).toBe(false);
    expect(isIdContinueUnicode(0x0301)).toBe(true);

    // Variation selector supplement U+E0100: ID_Continue but NOT ID_Start
    expect(isIdStartUnicode(0xE0100)).toBe(false);
    expect(isIdContinueUnicode(0xE0100)).toBe(true);

    // Emoji U+1F600: neither ID_Start nor ID_Continue
    expect(isIdStart(0x1F600)).toBe(false);
    expect(isIdContinue(0x1F600)).toBe(false);

    // Beyond table range (U+10FFFF)
    expect(isIdStartUnicode(0x10FFFF)).toBe(false);
    expect(isIdContinueUnicode(0x10FFFF)).toBe(false);
});

test("unicode-id-start: UTF-8 identifier validation and scanning", () => {
    expect(isValidIdent("hello_world123")).toBe(true);
    expect(isValidIdent("变量_αβ")).toBe(true);
    expect(isValidIdent("_leading_underscore")).toBe(false);
    expect(isValidIdent("123abc")).toBe(false);
    expect(isValidIdent("")).toBe(false);

    expect(scanIdentPrefix("foo_bar + 1")).toBe(7);
    expect(scanIdentPrefix("αβ123;")).toBe(7);
    expect(scanIdentPrefix("99bottles")).toBe(0);

    expect(isJsIdStart('$')).toBe(true);
    expect(isJsIdStart('_')).toBe(true);
    expect(isJsIdContinue(0x200C)).toBe(true);
    expect(isJsIdContinue(0x200D)).toBe(true);
});
