// Tests for ascii-utils (crates.io/ascii_utils@0.9.3)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    NUL,
    HT,
    LF,
    CR,
    ESC,
    DELETE,
    SPACE,
    SPACE_AS_CHAR,
    AsciiError,
    Check,
    checkAsciiPrintable,
    isAscii,
    trim,
    trimStart,
    trimEnd,
    toLower,
    toUpper,
    eqIgnoreCase,
} from "ascii-utils";

test("ascii-utils: table constants", () => {
    expect(NUL == 0x00).toBe(true);
    expect(HT == 0x09).toBe(true);
    expect(LF == 0x0A).toBe(true);
    expect(CR == 0x0D).toBe(true);
    expect(ESC == 0x1B).toBe(true);
    expect(DELETE == 0x7F).toBe(true);
    expect(SPACE == 0x20).toBe(true);
    expect(SPACE_AS_CHAR == 0x20).toBe(true);
});

test("ascii-utils: Check byte classification", () => {
    expect(Check.isLetter('a')).toBe(true);
    expect(Check.isLetter('Z')).toBe(true);
    expect(Check.isLetter('5')).toBe(false);

    expect(Check.isLower('m')).toBe(true);
    expect(Check.isLower('M')).toBe(false);
    expect(Check.isUpper('M')).toBe(true);
    expect(Check.isUpper('m')).toBe(false);

    expect(Check.isDigit('0')).toBe(true);
    expect(Check.isDigit('9')).toBe(true);
    expect(Check.isDigit('a')).toBe(false);

    expect(Check.isSpace(' ')).toBe(true);
    expect(Check.isSpace('\t')).toBe(true);
    expect(Check.isSpace('\n')).toBe(true);
    expect(Check.isSpace('x')).toBe(false);

    expect(Check.isControl(0x00)).toBe(true);
    expect(Check.isControl(0x1F)).toBe(true);
    expect(Check.isControl(0x7F)).toBe(true);
    expect(Check.isControl(' ')).toBe(false);

    expect(Check.isPrintable(' ')).toBe(true);
    expect(Check.isPrintable('~')).toBe(true);
    expect(Check.isPrintable(0x1F)).toBe(false);
    expect(Check.isPrintable(0x7F)).toBe(false);

    expect(Check.isUsAscii(0x7F)).toBe(true);
    expect(Check.isUsAscii(0x80)).toBe(false);
    expect(Check.isExtended(0x80)).toBe(true);
    expect(Check.isExtended(0xFF)).toBe(true);
    expect(Check.isExtended(0x7F)).toBe(false);
});

test("ascii-utils: Check codepoint classification", () => {
    expect(Check.isLetterChar('A')).toBe(true);
    expect(Check.isLetterChar(0x00E9)).toBe(false);
    expect(Check.isDigitChar('7')).toBe(true);
    expect(Check.isPrintableChar('!')).toBe(true);
    expect(Check.isUsAsciiChar(0x7E)).toBe(true);
    expect(Check.isUsAsciiChar(0x80)).toBe(false);
    expect(Check.isExtendedChar(0xE9)).toBe(true);
    expect(Check.isExtendedChar(0x100)).toBe(false);
});

test("ascii-utils: checkAsciiPrintable valid, control, non-ASCII", () => {
    expect(checkAsciiPrintable("hello world! ~123") == null).toBe(true);

    const ctrl_err = checkAsciiPrintable("ab\ncd");
    expect(ctrl_err != null).toBe(true);
    expect(ctrl_err.?.eql(AsciiError.ControlChar(3))).toBe(true);

    const del_err = checkAsciiPrintable("x\x7Fy");
    expect(del_err != null).toBe(true);
    expect(del_err.?.eql(AsciiError.ControlChar(2))).toBe(true);

    // UTF-8 'é' = U+00E9 (0xC3 0xA9)
    const non_ascii = checkAsciiPrintable("caf\xC3\xA9");
    expect(non_ascii != null).toBe(true);
    expect(non_ascii.?.eql(AsciiError.NonAscii(0x00E9))).toBe(true);

    const alloc = std.testing.allocator;
    const msg = try ctrl_err.?.format(alloc);
    defer alloc.free(msg);
    expect(std.mem.eql(u8, msg, "contain ASCII control character at position 3")).toBe(true);
});

test("ascii-utils: cap:ascii delegated trim and case helpers", () => {
    expect(isAscii("Hello 123")).toBe(true);
    expect(isAscii("caf\xC3\xA9")).toBe(false);
    expect(std.mem.eql(u8, trim("  \t hello \r\n "), "hello")).toBe(true);
    expect(std.mem.eql(u8, trimStart("  hi"), "hi")).toBe(true);
    expect(std.mem.eql(u8, trimEnd("hi  "), "hi")).toBe(true);
    expect(eqIgnoreCase("HelloWorld", "helloworld")).toBe(true);

    let buf: [5]u8 = undefined;
    const n1 = toLower("HeLLo", &buf);
    expect(n1 == 5).toBe(true);
    expect(std.mem.eql(u8, buf[0..5], "hello")).toBe(true);
    const n2 = toUpper("HeLLo", &buf);
    expect(n2 == 5).toBe(true);
    expect(std.mem.eql(u8, buf[0..5], "HELLO")).toBe(true);
});
