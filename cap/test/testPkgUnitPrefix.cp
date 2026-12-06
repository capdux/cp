// cap/test/testPkgUnitPrefix.cp — Comprehensive unit tests for unit-prefix package
// Covers:
//   1. NumberPrefix.decimal() for Standalone, Kilo..Yotta, negative numbers, and overflow beyond Yotta
//   2. NumberPrefix.binary() for Standalone, Kibi..Yobi, negative numbers, and overflow beyond Yobi
//   3. NumberPrefixF32.decimal() and NumberPrefixF32.binary()
//   4. Prefix formatting: symbol(), lower(), caps(), upper(), isBinary(), isDecimal(), multiplier()
//   5. parseNumberPrefix() / NumberPrefix.fromStr() for valid inputs, whitespace, units (b/B/m), and errors

import { test, expect } from "cap:test";
import {
    Prefix,
    NumberPrefixKind,
    NumberPrefix,
    NumberPrefixF32,
    NumberPrefixParseError,
    NumberPrefixParseResult,
    prefixUpper,
    prefixCaps,
    prefixLower,
    prefixSymbol,
    prefixIsBinary,
    prefixIsDecimal,
    prefixMultiplier,
    parseNumberPrefix,
} from "unit-prefix";

fn strEq(a: string, b: string): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) return false;
        i += 1;
    }
    return true;
}

fn approxEq(a: f64, b: f64, eps: f64): bool {
    const diff = if (a > b) a - b else b - a;
    return diff <= eps;
}

test("unit-prefix: decimal standalone and SI prefixes", () => {
    const r0 = NumberPrefix.decimal(0.0);
    expect(r0.isStandalone()).toBe(true);
    expect(r0.value == 0.0).toBe(true);

    const r1 = NumberPrefix.decimal(999.0);
    expect(r1.isStandalone()).toBe(true);
    expect(r1.value == 999.0).toBe(true);

    const r2 = NumberPrefix.decimal(1000.0);
    expect(r2.isPrefixed()).toBe(true);
    expect((r2.prefix ?? Prefix.Yobi) == Prefix.Kilo).toBe(true);
    expect(approxEq(r2.value, 1.0, 1e-9)).toBe(true);

    const r3 = NumberPrefix.decimal(1030.0);
    expect((r3.prefix ?? Prefix.Yobi) == Prefix.Kilo).toBe(true);
    expect(approxEq(r3.value, 1.03, 1e-9)).toBe(true);

    const r4 = NumberPrefix.decimal(1000000.0);
    expect((r4.prefix ?? Prefix.Yobi) == Prefix.Mega).toBe(true);
    expect(approxEq(r4.value, 1.0, 1e-9)).toBe(true);

    const r5 = NumberPrefix.decimal(1000000000.0);
    expect((r5.prefix ?? Prefix.Yobi) == Prefix.Giga).toBe(true);
    expect(approxEq(r5.value, 1.0, 1e-9)).toBe(true);

    const r6 = NumberPrefix.decimal(1e24);
    expect((r6.prefix ?? Prefix.Yobi) == Prefix.Yotta).toBe(true);
    expect(approxEq(r6.value, 1.0, 1e-9)).toBe(true);

    // Beyond Yotta stays Yotta
    const r7 = NumberPrefix.decimal(1e27);
    expect((r7.prefix ?? Prefix.Yobi) == Prefix.Yotta).toBe(true);
    expect(approxEq(r7.value, 1000.0, 1e-6)).toBe(true);
});

test("unit-prefix: binary standalone and IEC prefixes", () => {
    const r0 = NumberPrefix.binary(1023.0);
    expect(r0.isStandalone()).toBe(true);
    expect(r0.value == 1023.0).toBe(true);

    const r1 = NumberPrefix.binary(1024.0);
    expect(r1.isPrefixed()).toBe(true);
    expect((r1.prefix ?? Prefix.Kilo) == Prefix.Kibi).toBe(true);
    expect(approxEq(r1.value, 1.0, 1e-9)).toBe(true);

    const r2 = NumberPrefix.binary(1073741824.0);
    expect((r2.prefix ?? Prefix.Kilo) == Prefix.Gibi).toBe(true);
    expect(approxEq(r2.value, 1.0, 1e-9)).toBe(true);

    const r3 = NumberPrefix.binary(8542.0);
    expect((r3.prefix ?? Prefix.Kilo) == Prefix.Kibi).toBe(true);
    expect(approxEq(r3.value, 8542.0 / 1024.0, 1e-9)).toBe(true);
});

test("unit-prefix: negative values and f32 support", () => {
    const n1 = NumberPrefix.decimal(-500.0);
    expect(n1.isStandalone()).toBe(true);
    expect(n1.value == -500.0).toBe(true);

    const n2 = NumberPrefix.decimal(-1000000.0);
    expect(n2.isPrefixed()).toBe(true);
    expect((n2.prefix ?? Prefix.Yobi) == Prefix.Mega).toBe(true);
    expect(approxEq(n2.value, -1.0, 1e-9)).toBe(true);

    const f1 = NumberPrefixF32.decimal(1000000000.0);
    expect(f1.isPrefixed()).toBe(true);
    expect((f1.prefix ?? Prefix.Yobi) == Prefix.Giga).toBe(true);
    expect(f1.value == 1.0).toBe(true);

    const f2 = NumberPrefixF32.binary(-2048.0);
    expect(f2.isPrefixed()).toBe(true);
    expect((f2.prefix ?? Prefix.Kilo) == Prefix.Kibi).toBe(true);
    expect(f2.value == -2.0).toBe(true);
});

test("unit-prefix: prefix names, symbols, and metadata", () => {
    expect(strEq(prefixSymbol(Prefix.Kilo), "k")).toBe(true);
    expect(strEq(prefixSymbol(Prefix.Giga), "G")).toBe(true);
    expect(strEq(prefixSymbol(Prefix.Gibi), "Gi")).toBe(true);
    expect(strEq(prefixLower(Prefix.Giga), "giga")).toBe(true);
    expect(strEq(prefixCaps(Prefix.Gibi), "Gibi")).toBe(true);
    expect(strEq(prefixUpper(Prefix.Yobi), "YOBI")).toBe(true);
    expect(prefixIsDecimal(Prefix.Tera)).toBe(true);
    expect(prefixIsBinary(Prefix.Tebi)).toBe(true);
    expect(approxEq(prefixMultiplier(Prefix.Kibi), 1024.0, 1e-9)).toBe(true);
});

test("unit-prefix: parseNumberPrefix FromStr parity", () => {
    const p1 = parseNumberPrefix("7.05E");
    expect(p1.isOk()).toBe(true);
    expect(p1.value.isPrefixed()).toBe(true);
    expect((p1.value.prefix ?? Prefix.Kilo) == Prefix.Exa).toBe(true);
    expect(approxEq(p1.value.value, 7.05, 1e-9)).toBe(true);

    const p2 = parseNumberPrefix("7.05");
    expect(p2.isOk()).toBe(true);
    expect(p2.value.isStandalone()).toBe(true);
    expect(approxEq(p2.value.value, 7.05, 1e-9)).toBe(true);

    const p3 = NumberPrefix.fromStr("7.05 GiB");
    expect(p3.isOk()).toBe(true);
    expect((p3.value.prefix ?? Prefix.Kilo) == Prefix.Gibi).toBe(true);
    expect(approxEq(p3.value.value, 7.05, 1e-9)).toBe(true);

    const p4 = parseNumberPrefix("100 km");
    expect(p4.isOk()).toBe(true);
    expect((p4.value.prefix ?? Prefix.Yobi) == Prefix.Kilo).toBe(true);
    expect(approxEq(p4.value.value, 100.0, 1e-9)).toBe(true);

    const bad = parseNumberPrefix("abc");
    expect(bad.isErr()).toBe(true);
    const bad_err: NumberPrefixParseError = bad.err ?? NumberPrefixParseError {};
    expect(strEq(bad_err.message(), "invalid prefix syntax")).toBe(true);

    const bad2 = parseNumberPrefix("10 Xib");
    expect(bad2.isErr()).toBe(true);
});
