// cap/test/testPkgUnicodeId.cp — Tests for unicode-id package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    UNICODE_VERSION,
    UnicodeID,
    isIdStart,
    isIdContinue,
    isAsciiIdStart,
    isAsciiIdContinue,
    isValidIdentifier,
} from "unicode-id";

test("unicode-id: UNICODE_VERSION and upstream ID_Start / ID_Continue test vectors", () => {
    expect(UNICODE_VERSION.major).toBe(18);
    expect(UNICODE_VERSION.minor).toBe(0);
    expect(UNICODE_VERSION.patch).toBe(0);

    // Upstream test_is_id_start
    const id_starts: [6]u21 = ['A', 'Z', 'a', 'z', 0x1000d, 0x10026];
    for (ch of id_starts) {
        expect(isIdStart(ch)).toBe(true);
        expect(UnicodeID.isIdStartChar(ch)).toBe(true);
    }

    // Upstream test_is_not_id_start
    const not_starts: [11]u21 = [0x00, 0x01, '0', '9', ' ', '[', '<', '{', '(', 0x02c2, 0xffff];
    for (ch of not_starts) {
        expect(isIdStart(ch)).toBe(false);
    }

    // Upstream test_is_id_continue
    const id_conts: [9]u21 = ['0', '9', 'A', 'Z', 'a', 'z', '_', 0x1000d, 0x10026];
    for (ch of id_conts) {
        expect(isIdContinue(ch)).toBe(true);
        expect(UnicodeID.isIdContinueChar(ch)).toBe(true);
    }

    // Upstream test_is_not_id_continue
    const not_conts: [9]u21 = [0x00, 0x01, ' ', '[', '<', '{', '(', 0x02c2, 0xffff];
    for (ch of not_conts) {
        expect(isIdContinue(ch)).toBe(false);
    }
});

test("unicode-id: CJK, Greek, Unicode 18 high planes, and identifier validation", () => {
    expect(isIdStart(0x03B1)).toBe(true);   // 'α'
    expect(isIdStart(0x4E2D)).toBe(true);   // '中'
    expect(isIdStart(0x3D000)).toBe(true);  // Unicode 18.0 plane 3 range
    expect(isIdContinue(0x0300)).toBe(true); // Combining grave accent (ID_Continue, not ID_Start)
    expect(isIdStart(0x0300)).toBe(false);

    expect(isAsciiIdStart('a')).toBe(true);
    expect(isAsciiIdStart('_')).toBe(false);
    expect(isAsciiIdContinue('_')).toBe(true);
    expect(isAsciiIdContinue('9')).toBe(true);

    expect(isValidIdentifier("foo_bar123")).toBe(true);
    expect(isValidIdentifier("αβγ_1")).toBe(true);
    expect(isValidIdentifier("变量名")).toBe(true);
    expect(isValidIdentifier("")).toBe(false);
    expect(isValidIdentifier("1abc")).toBe(false);
    expect(isValidIdentifier("_leading")).toBe(false);
});
