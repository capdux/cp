// Tests for unic-ucd-version (crates.io/unic-ucd-version@0.9.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    UnicodeVersion,
    Ordering,
    PKG_VERSION,
    PKG_NAME,
    PKG_DESCRIPTION,
    UNICODE_VERSION,
    unicodeVersion,
    isAtLeast,
    compareVersion,
    isValidUnicodeVersion,
    matchesTuple,
} from "unic-ucd-version";

test("unic-ucd-version: package metadata matches upstream", () => {
    expect(std.mem.eql(u8, PKG_VERSION, "0.9.0")).toBe(true);
    expect(std.mem.eql(u8, PKG_NAME, "unic-ucd-version")).toBe(true);
    expect(PKG_DESCRIPTION.len > 0).toBe(true);
});

test("unic-ucd-version: UNICODE_VERSION matches tables/unicode_version.rsv (10.0.0)", () => {
    expect(UNICODE_VERSION.major == 10).toBe(true);
    expect(UNICODE_VERSION.minor == 0).toBe(true);
    expect(UNICODE_VERSION.micro == 0).toBe(true);
    expect(isValidUnicodeVersion(UNICODE_VERSION)).toBe(true);
    expect(matchesTuple(10, 0, 0)).toBe(true);
    expect(matchesTuple(11, 0, 0)).toBe(false);
});

test("unic-ucd-version: comparisons and re-exported UnicodeVersion", () => {
    const v = unicodeVersion();
    expect(v.eql(UnicodeVersion.init(10, 0, 0))).toBe(true);
    expect(isAtLeast(9, 0, 0)).toBe(true);
    expect(isAtLeast(10, 0, 0)).toBe(true);
    expect(isAtLeast(10, 0, 1)).toBe(false);
    expect(compareVersion(UnicodeVersion.init(10, 0, 0)) == Ordering.Equal).toBe(true);
    expect(compareVersion(UnicodeVersion.init(11, 0, 0)) == Ordering.Less).toBe(true);
    expect(compareVersion(UnicodeVersion.init(9, 0, 0)) == Ordering.Greater).toBe(true);
});
