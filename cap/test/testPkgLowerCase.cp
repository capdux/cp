// Tests for lower-case (npm lower-case@3.0.0 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    SupportedLocale,
    resolveLocale,
    isSupportedLocale,
    lowerCase,
    lowerCaseBuf,
    localeLowerCase,
} from "../../packages/lower-case/src/index.cp";

test("1. lower-case — ASCII & Unicode lowerCase", () => {
    const alloc = std.testing.allocator;

    const s1 = try lowerCase(alloc, "HELLO WORLD");
    defer alloc.free(s1);
    expect(std.mem.eql(u8, s1, "hello world")).toBe(true);

    const s2 = try lowerCase(alloc, "test123_ABC");
    defer alloc.free(s2);
    expect(std.mem.eql(u8, s2, "test123_abc")).toBe(true);

    // Latin-1 Supplement: É (U+00C9) -> é (U+00E9)
    const s3 = try lowerCase(alloc, "CAF\xC3\x89");
    defer alloc.free(s3);
    expect(std.mem.eql(u8, s3, "caf\xC3\xA9")).toBe(true);

    // Zero-alloc ASCII buffer helper
    let buf: [16]u8 = std.mem.zeroes([16]u8);
    const n = lowerCaseBuf("CP-LANG", &buf);
    expect(n).toBe(7);
    expect(std.mem.eql(u8, buf[0..n], "cp-lang")).toBe(true);
});

test("2. lower-case — localeLowerCase for tr, az, lt & fallback locales", () => {
    const alloc = std.testing.allocator;

    expect(isSupportedLocale("tr")).toBe(true);
    expect(isSupportedLocale("TR")).toBe(true);
    expect(isSupportedLocale("az")).toBe(true);
    expect(isSupportedLocale("lt")).toBe(true);
    expect(isSupportedLocale("en")).toBe(false);
    expect(resolveLocale("tr") == SupportedLocale.tr).toBe(true);

    // Turkish (`tr`): I -> ı (U+0131), İ (U+0130) -> i
    const tr_res = try localeLowerCase(alloc, "STRING \xC4\xB0STANBUL", "tr");
    defer alloc.free(tr_res);
    expect(std.mem.eql(u8, tr_res, "str\xC4\xB1ng istanbul")).toBe(true);

    // Azerbaijani (`az`): İ (U+0130) -> i
    const az_res = try localeLowerCase(alloc, "\xC4\xB0ZMIR", "az");
    defer alloc.free(az_res);
    expect(std.mem.eql(u8, az_res, "izmir")).toBe(true);

    // Lithuanian (`lt`): I -> i + U+0307 (0xCC 0x87), J -> j + U+0307
    const lt_res = try localeLowerCase(alloc, "IJ", "lt");
    defer alloc.free(lt_res);
    expect(std.mem.eql(u8, lt_res, "i\xCC\x87j\xCC\x87")).toBe(true);

    // Unsupported locale falls back to standard lowerCase
    const en_res = try localeLowerCase(alloc, "STRING", "en");
    defer alloc.free(en_res);
    expect(std.mem.eql(u8, en_res, "string")).toBe(true);
});
