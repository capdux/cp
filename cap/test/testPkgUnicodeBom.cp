// cap/test/testPkgUnicodeBom.cp — Comprehensive tests for unicode-bom package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Bom,
    detectBom,
    stripBom,
    compareTail,
    compareTailFrom,
    compareTailWithLen,
} from "unicode-bom";

test("unicode-bom: detect all 12 BOM variants from byte slices", () => {
    const empty: [0]u8 = [];
    expect(Bom.fromSlice(&empty) == Bom.Null).toBe(true);
    expect(Bom.defaultVal() == Bom.Null).toBe(true);
    expect(Bom.Null.len() == 0).toBe(true);
    expect(std.mem.eql(u8, Bom.Null.asStr(), "[not set]")).toBe(true);

    const ascii = "Hello, world!";
    expect(detectBom(ascii) == Bom.Null).toBe(true);

    const utf8_bytes: [6]u8 = [0xef, 0xbb, 0xbf, 'a', 'b', 'c'];
    expect(Bom.fromSlice(&utf8_bytes) == Bom.Utf8).toBe(true);
    expect(Bom.Utf8.len() == 3).toBe(true);
    expect(std.mem.eql(u8, Bom.Utf8.asStr(), "UTF-8")).toBe(true);
    expect(std.mem.eql(u8, Bom.Utf8.display(), "UTF-8")).toBe(true);
    expect(Bom.Utf8.asBytes().len == 3).toBe(true);

    const utf16be: [4]u8 = [0xfe, 0xff, 0x00, 0x41];
    expect(Bom.fromSlice(&utf16be) == Bom.Utf16Be).toBe(true);
    expect(Bom.Utf16Be.len() == 2).toBe(true);
    expect(std.mem.eql(u8, Bom.Utf16Be.asStr(), "UTF-16 (big-endian)")).toBe(true);

    const utf16le: [4]u8 = [0xff, 0xfe, 0x41, 0x00];
    expect(Bom.fromSlice(&utf16le) == Bom.Utf16Le).toBe(true);
    expect(Bom.Utf16Le.len() == 2).toBe(true);

    const utf32be: [4]u8 = [0x00, 0x00, 0xfe, 0xff];
    expect(Bom.fromSlice(&utf32be) == Bom.Utf32Be).toBe(true);
    expect(Bom.Utf32Be.len() == 4).toBe(true);

    const utf32le: [4]u8 = [0xff, 0xfe, 0x00, 0x00];
    expect(Bom.fromSlice(&utf32le) == Bom.Utf32Le).toBe(true);
    expect(Bom.Utf32Le.len() == 4).toBe(true);

    const bocu1: [3]u8 = [0xfb, 0xee, 0x28];
    expect(Bom.fromSlice(&bocu1) == Bom.Bocu1).toBe(true);
    expect(Bom.Bocu1.len() == 3).toBe(true);

    const gb18030: [4]u8 = [0x84, 0x31, 0x95, 0x33];
    expect(Bom.fromSlice(&gb18030) == Bom.Gb18030).toBe(true);
    expect(Bom.Gb18030.len() == 4).toBe(true);

    const scsu: [3]u8 = [0x0e, 0xfe, 0xff];
    expect(Bom.fromSlice(&scsu) == Bom.Scsu).toBe(true);
    expect(Bom.Scsu.len() == 3).toBe(true);

    const ebcdic: [4]u8 = [0xdd, 0x73, 0x66, 0x73];
    expect(Bom.fromSlice(&ebcdic) == Bom.UtfEbcdic).toBe(true);
    expect(Bom.UtfEbcdic.len() == 4).toBe(true);

    const utf1: [3]u8 = [0xf7, 0x64, 0x4c];
    expect(Bom.fromSlice(&utf1) == Bom.Utf1).toBe(true);
    expect(Bom.Utf1.len() == 3).toBe(true);
});

test("unicode-bom: UTF-7 fourth byte validation and stripBom", () => {
    const utf7_38: [4]u8 = [0x2b, 0x2f, 0x76, 0x38];
    const utf7_39: [4]u8 = [0x2b, 0x2f, 0x76, 0x39];
    const utf7_2b: [4]u8 = [0x2b, 0x2f, 0x76, 0x2b];
    const utf7_2f: [4]u8 = [0x2b, 0x2f, 0x76, 0x2f];
    const utf7_bad: [4]u8 = [0x2b, 0x2f, 0x76, 0x40];
    const utf7_short: [3]u8 = [0x2b, 0x2f, 0x76];

    expect(Bom.fromSlice(&utf7_38) == Bom.Utf7).toBe(true);
    expect(Bom.fromSlice(&utf7_39) == Bom.Utf7).toBe(true);
    expect(Bom.fromSlice(&utf7_2b) == Bom.Utf7).toBe(true);
    expect(Bom.fromSlice(&utf7_2f) == Bom.Utf7).toBe(true);
    expect(Bom.fromSlice(&utf7_bad) == Bom.Null).toBe(true);
    expect(Bom.fromSlice(&utf7_short) == Bom.Null).toBe(true);
    expect(Bom.Utf7.len() == 4).toBe(true);
    expect(Bom.Utf7.asBytes().len == 3).toBe(true);

    // Strip BOM
    const with_utf8: [5]u8 = [0xef, 0xbb, 0xbf, 'h', 'i'];
    const stripped = stripBom(&with_utf8);
    expect(std.mem.eql(u8, stripped, "hi")).toBe(true);

    // Short buffers via fromFileBytes
    const two_le: [2]u8 = [0xff, 0xfe];
    expect(Bom.fromFileBytes(&two_le) == Bom.Utf16Le).toBe(true);
    const one_byte: [1]u8 = [0xff];
    expect(Bom.fromFileBytes(&one_byte) == Bom.Null).toBe(true);

    // compareTail helpers
    const t2: [2]u8 = [0xbb, 0xbf];
    expect(compareTail(&with_utf8, &t2)).toBe(true);
    expect(compareTailFrom(&with_utf8, &t2, 1)).toBe(true);
    expect(compareTailWithLen(&with_utf8, 5, &t2, 1)).toBe(true);
});
