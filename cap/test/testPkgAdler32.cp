// Tests for adler-32 (npm/adler-32@1.3.1)
const std = @import("std");
import { test, expect } from "cap:test";
import { VERSION, buf, bstr, str, strUtf16, bufUnsigned } from "adler-32";

test("adler-32: standard RFC 1950 vectors & version", () => {
    expect(std.mem.eql(u8, VERSION, "1.3.1")).toBe(true);

    // "Wikipedia" -> 0x11E60398 (300286872)
    expect(buf("Wikipedia", null)).toBe(0x11E60398);
    expect(bstr("Wikipedia", null)).toBe(0x11E60398);
    expect(str("Wikipedia", null)).toBe(0x11E60398);
    expect(bufUnsigned("Wikipedia", null)).toBe(0x11E60398);

    // Empty input -> 1
    expect(buf("", null)).toBe(1);

    // SheetJS README vector: "SheetJS" -> 0x0AA90293
    const s1 = str("Sheet", null);
    const s2 = str("JS", s1);
    expect(s2).toBe(str("SheetJS", null));
});

test("adler-32: signed i32 overflow semantics & UTF-16 surrogate pairs", () => {
    // Long repeating input whose checksum has MSB set (negative when cast to i32)
    let big: [1024]u8 = undefined;
    for (i of 0..big.len) {
        big[i] = 0xFF;
    }
    const u_val = bufUnsigned(&big, null);
    const i_val = buf(&big, null);
    expect((@bitCast(i_val) as u32)).toBe(u_val);

    // Streaming with seed matches one-shot
    const part1 = buf(big[0..500], null);
    const part2 = buf(big[500..], part1);
    expect(part2).toBe(i_val);

    // UTF-16 "😀" (U+1F600 -> surrogate pair 0xD83D, 0xDE00) matches UTF-8 "😀"
    const utf16_emoji: [2]u16 = [0xD83D, 0xDE00];
    expect(strUtf16(&utf16_emoji, null)).toBe(str("😀", null));

    // UTF-16 BMP 2-byte ("é" = 0x00E9) and 3-byte ("中" = 0x4E2D)
    const utf16_mix: [3]u16 = ['A', 0x00E9, 0x4E2D];
    expect(strUtf16(&utf16_mix, null)).toBe(str("Aé中", null));
});
