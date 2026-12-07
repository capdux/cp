// Tests for utf8-byte-length (npm/utf8-byte-length@1.0.5)
import { test, expect } from "cap:test";
import {
    utf8ByteLength,
    utf8ByteLengthOpt,
    validatedByteLength,
    codepointByteLength,
    codepointsByteLength,
    utf16ByteLength,
    isHighSurrogate,
    isLowSurrogate,
    Utf8ByteLengthError,
} from "utf8-byte-length";

test("utf8-byte-length: UTF-8 strings and optional validation", () => {
    expect(utf8ByteLength("")).toBe(0);
    expect(utf8ByteLength("hello")).toBe(5);
    expect(utf8ByteLength("café")).toBe(5);
    expect(utf8ByteLength("你好")).toBe(6);
    expect(utf8ByteLength("😀")).toBe(4);

    expect(try utf8ByteLengthOpt("abc")).toBe(3);
    let gotExpected: bool = false;
    utf8ByteLengthOpt(null) catch |e| {
        if (e == Utf8ByteLengthError.ExpectedString) gotExpected = true;
    };
    expect(gotExpected).toBe(true);

    expect(try validatedByteLength("hello 🌍")).toBe(10);
    const bad: [2]u8 = [0xFF, 0xFE];
    let gotInvalid: bool = false;
    validatedByteLength(bad[0..2]) catch |e| {
        if (e == Utf8ByteLengthError.InvalidUtf8) gotInvalid = true;
    };
    expect(gotInvalid).toBe(true);
});

test("utf8-byte-length: codepoint and UTF-16 surrogate pair lengths", () => {
    expect(codepointByteLength(0x41)).toBe(1);
    expect(codepointByteLength(0x00E9)).toBe(2);
    expect(codepointByteLength(0x4F60)).toBe(3);
    expect(codepointByteLength(0x1F600)).toBe(4);

    const cps: [4]u32 = [0x41, 0x00E9, 0x4F60, 0x1F600];
    expect(codepointsByteLength(cps[0..4])).toBe(10);

    expect(isHighSurrogate(0xD83D)).toBe(true);
    expect(isLowSurrogate(0xDE00)).toBe(true);
    expect(isHighSurrogate(0x0041)).toBe(false);

    // "A" (1) + "é" (2) + "你" (3) + "😀" (U+D83D U+DE00 -> 4) = 10 bytes
    const u16s: [5]u16 = [0x0041, 0x00E9, 0x4F60, 0xD83D, 0xDE00];
    expect(utf16ByteLength(u16s[0..5])).toBe(10);
});
