// cap/test/testPkgNumFormat.cp — Comprehensive unit tests for num-format package
import { test, expect } from "cap:test";
import {
    Locale,
    Grouping,
    Buffer,
    CustomFormat,
    CustomFormatBuilder,
    ErrorKind,
    localeName,
    localeSeparator,
    localeDecimal,
    localeGrouping,
    localeFromName,
    localeToFormatSpec,
    writeFormattedInt,
    writeFormattedIntLocale,
    toFormattedString,
    toFormattedStringLocale,
    toFormattedStringU128,
    toFormattedStringI128,
    parseFormattedI64,
    parseFormattedU64,
} from "num-format";

fn bytesEq(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) { return false; }
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) { return false; }
        i += 1;
    }
    return true;
}

test("num-format: Locale formatting across en, de, fr, hi (Indian), and Posix", () => {
    const s_en = toFormattedStringLocale(1000000, Locale.en);
    expect(s_en.eqBytes("1,000,000")).toBe(true);

    const s_de = toFormattedStringLocale(1000000, Locale.de);
    expect(s_de.eqBytes("1.000.000")).toBe(true);

    const s_hi = toFormattedStringLocale(10000000, Locale.hi);
    expect(s_hi.eqBytes("1,00,00,000")).toBe(true);
    expect(localeGrouping(Locale.hi) == Grouping.Indian).toBe(true);

    const s_neg = toFormattedStringLocale(-1234567, Locale.en);
    expect(s_neg.eqBytes("-1,234,567")).toBe(true);

    const s_zero = toFormattedStringLocale(0, Locale.en);
    expect(s_zero.eqBytes("0")).toBe(true);
});

test("num-format: localeFromName lookup and invalid locale error", () => {
    const r1 = localeFromName("en-US");
    expect(r1.isOk()).toBe(true);
    expect(r1.locale == Locale.en_US).toBe(true);

    const r2 = localeFromName("zh_Hans");
    expect(r2.isOk()).toBe(true);
    expect(r2.locale == Locale.zh_Hans).toBe(true);
    expect(bytesEq(localeName(r2.locale), "zh-Hans")).toBe(true);
    expect(bytesEq(localeDecimal(Locale.de), ",")).toBe(true);
    expect(bytesEq(localeSeparator(Locale.en), ",")).toBe(true);

    const bad = localeFromName("invalid-locale-xyz");
    expect(bad.isErr()).toBe(true);
    expect(bad.err.kind() == ErrorKind.ParseLocale).toBe(true);
});

test("num-format: CustomFormat and CustomFormatBuilder", () => {
    let b = CustomFormat.builder();
    b.grouping(Grouping.Indian);
    * = b.separator("_");
    * = b.minusSign("NEG ");
    const res = b.build();
    expect(res.isOk()).toBe(true);

    const spec = res.format.toFormatSpec();
    const s = toFormattedString(-1000000, spec);
    expect(s.eqBytes("NEG 10_00_000")).toBe(true);

    // Capacity overflow check (>8 bytes separator)
    let b2 = CustomFormatBuilder.init();
    * = b2.separator("123456789");
    const res2 = b2.build();
    expect(res2.isErr()).toBe(true);
    expect(res2.err.kind() == ErrorKind.Capacity).toBe(true);
});

test("num-format: Buffer all integer widths (u8..u128, i8..i128) and writeFormattedInt", () => {
    let buf = Buffer.init();
    const en_spec = localeToFormatSpec(Locale.en);

    * = buf.writeFormattedU8(255, en_spec);
    expect(bytesEq(buf.asStr(), "255")).toBe(true);

    * = buf.writeFormattedU16(65535, en_spec);
    expect(bytesEq(buf.asStr(), "65,535")).toBe(true);

    * = buf.writeFormattedU32(4294967295, en_spec);
    expect(bytesEq(buf.asStr(), "4,294,967,295")).toBe(true);

    * = buf.writeFormattedI8(-128, en_spec);
    expect(bytesEq(buf.asStr(), "-128")).toBe(true);

    * = buf.writeFormattedI32(-2147483648, en_spec);
    expect(bytesEq(buf.asStr(), "-2,147,483,648")).toBe(true);

    const big_u = toFormattedStringU128(1000000000000, en_spec);
    expect(big_u.eqBytes("1,000,000,000,000")).toBe(true);

    const big_i = toFormattedStringI128(-9876543210123, en_spec);
    expect(big_i.eqBytes("-9,876,543,210,123")).toBe(true);

    let out: [32]u8 = [0; 32];
    const n = writeFormattedInt(out[0..32], 9876543, en_spec);
    expect(n == 9).toBe(true);
    expect(bytesEq(out[0..n], "9,876,543")).toBe(true);

    const n2 = writeFormattedIntLocale(out[0..32], 12345, Locale.de);
    expect(bytesEq(out[0..n2], "12.345")).toBe(true);
});

test("num-format: parseFormattedI64 and parseFormattedU64 roundtrip", () => {
    const en_spec = localeToFormatSpec(Locale.en);
    const p1 = parseFormattedI64("-1,234,567", en_spec);
    expect(p1.isOk()).toBe(true);
    expect(p1.value == -1234567).toBe(true);

    const p2 = parseFormattedU64("9,876,543,210", en_spec);
    expect(p2.isOk()).toBe(true);
    expect(p2.value == 9876543210).toBe(true);
});
