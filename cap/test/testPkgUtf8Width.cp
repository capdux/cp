// cap/test/testPkgUtf8Width.cp — Unit tests for utf8-width package
// Covers:
//   1. Boundary constants (MIN_0_1..MAX_4)
//   2. Exhaustive verification of isWidth0..isWidth4 and getWidth across all 256 byte values
//   3. Real UTF-8 characters (1-byte ASCII, 2-byte Latin, 3-byte CJK, 4-byte Emoji)
//   4. getWidthAssumeValid for all valid leading bytes

import { test, expect } from "cap:test";
import {
    MIN_0_1,
    MAX_0_1,
    MIN_0_2,
    MAX_0_2,
    MIN_1,
    MAX_1,
    MIN_2,
    MAX_2,
    MIN_3,
    MAX_3,
    MIN_4,
    MAX_4,
    isWidth0,
    isWidth1,
    isWidth2,
    isWidth3,
    isWidth4,
    getWidth,
    getWidthAssumeValid,
} from "utf8-width";

test("utf8-width: RFC 3629 range constants", () => {
    expect(MIN_1).toBe(0x00 as u8);
    expect(MAX_1).toBe(0x7F as u8);
    expect(MIN_0_1).toBe(0x80 as u8);
    expect(MAX_0_1).toBe(0xC1 as u8);
    expect(MIN_2).toBe(0xC2 as u8);
    expect(MAX_2).toBe(0xDF as u8);
    expect(MIN_3).toBe(0xE0 as u8);
    expect(MAX_3).toBe(0xEF as u8);
    expect(MIN_4).toBe(0xF0 as u8);
    expect(MAX_4).toBe(0xF4 as u8);
    expect(MIN_0_2).toBe(0xF5 as u8);
    expect(MAX_0_2).toBe(0xFF as u8);
});

test("utf8-width: exhaustive 0x00..=0xFF width classification", () => {
    let v: u32 = 0;
    while (v <= 255) {
        const b: u8 = v as u8;
        const w = getWidth(b);
        if (b <= 0x7F) {
            expect(w).toBe(1 as usize);
            expect(isWidth1(b)).toBe(true);
            expect(isWidth0(b)).toBe(false);
            expect(getWidthAssumeValid(b)).toBe(1 as usize);
        } else if (b <= 0xC1) {
            expect(w).toBe(0 as usize);
            expect(isWidth0(b)).toBe(true);
        } else if (b <= 0xDF) {
            expect(w).toBe(2 as usize);
            expect(isWidth2(b)).toBe(true);
            expect(isWidth0(b)).toBe(false);
            expect(getWidthAssumeValid(b)).toBe(2 as usize);
        } else if (b <= 0xEF) {
            expect(w).toBe(3 as usize);
            expect(isWidth3(b)).toBe(true);
            expect(isWidth0(b)).toBe(false);
            expect(getWidthAssumeValid(b)).toBe(3 as usize);
        } else if (b <= 0xF4) {
            expect(w).toBe(4 as usize);
            expect(isWidth4(b)).toBe(true);
            expect(isWidth0(b)).toBe(false);
            expect(getWidthAssumeValid(b)).toBe(4 as usize);
        } else {
            expect(w).toBe(0 as usize);
            expect(isWidth0(b)).toBe(true);
        }
        v += 1;
    }
});

test("utf8-width: real UTF-8 strings (ASCII, Latin, CJK, Emoji)", () => {
    const s1 = "1";
    const s2 = "é";
    const s3 = "中";
    const s4 = "🌍";

    expect(getWidth(s1[0])).toBe(1 as usize);
    expect(getWidth(s2[0])).toBe(2 as usize);
    expect(getWidth(s3[0])).toBe(3 as usize);
    expect(getWidth(s4[0])).toBe(4 as usize);

    expect(getWidthAssumeValid(s1[0])).toBe(1 as usize);
    expect(getWidthAssumeValid(s2[0])).toBe(2 as usize);
    expect(getWidthAssumeValid(s3[0])).toBe(3 as usize);
    expect(getWidthAssumeValid(s4[0])).toBe(4 as usize);
});
