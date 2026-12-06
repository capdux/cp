// cap/test/testPkgUuidSimd.cp — Comprehensive unit tests for uuid-simd package
import { test, expect } from "cap:test";
import {
    AsciiCase,
    UuidErrorKind,
    parse,
    parseSimple,
    parseHyphenated,
    formatSimple,
    formatHyphenated,
    parseSimpleFallback,
    parseHyphenatedFallback,
    formatSimpleFallback,
    formatHyphenatedFallback,
    Uuid,
    bytesMatchStr,
} from "uuid-simd";

test("uuid-simd: parse all 4 formats (simple, hyphenated, braced GUID, URN)", () => {
    const simple_str = "67e5504410b1426f9247bb680e5fe0c8";
    const hyph_str = "67e55044-10b1-426f-9247-bb680e5fe0c8";
    const braced_str = "{67e55044-10b1-426f-9247-bb680e5fe0c8}";
    const urn_str = "urn:uuid:67e55044-10b1-426f-9247-bb680e5fe0c8";

    const r1 = parse(simple_str);
    const r2 = parse(hyph_str);
    const r3 = parse(braced_str);
    const r4 = parse(urn_str);

    expect(r1.isOk()).toBe(true);
    expect(r2.isOk()).toBe(true);
    expect(r3.isOk()).toBe(true);
    expect(r4.isOk()).toBe(true);

    expect(r1.bytes[0] == 0x67).toBe(true);
    expect(r1.bytes[15] == 0xc8).toBe(true);

    const u1 = Uuid.fromBytes(r1.bytes);
    const u2 = Uuid.fromBytes(r2.bytes);
    const u3 = Uuid.fromBytes(r3.bytes);
    const u4 = Uuid.fromBytes(r4.bytes);
    expect(u1.equals(u2)).toBe(true);
    expect(u1.equals(u3)).toBe(true);
    expect(u1.equals(u4)).toBe(true);
});

test("uuid-simd: format simple and hyphenated (lower/upper) + SIMD vs fallback parity", () => {
    const simple_lower = "67e5504410b1426f9247bb680e5fe0c8";
    const simple_upper = "67E5504410B1426F9247BB680E5FE0C8";
    const hyph_lower = "67e55044-10b1-426f-9247-bb680e5fe0c8";
    const hyph_upper = "67E55044-10B1-426F-9247-BB680E5FE0C8";

    const parsed = Uuid.parse(simple_lower);
    expect(parsed.isOk()).toBe(true);
    const u = parsed.value;

    const s_lo = u.formatSimple().toLowerBytes();
    const s_hi = u.formatSimple().toUpperBytes();
    const h_lo = u.formatHyphenated().toLowerBytes();
    const h_hi = u.formatHyphenated().toUpperBytes();

    expect(bytesMatchStr(s_lo[0..32], simple_lower)).toBe(true);
    expect(bytesMatchStr(s_hi[0..32], simple_upper)).toBe(true);
    expect(bytesMatchStr(h_lo[0..36], hyph_lower)).toBe(true);
    expect(bytesMatchStr(h_hi[0..36], hyph_upper)).toBe(true);

    // Verify fallback matches SIMD
    const fb_s = formatSimpleFallback(u.asBytes(), AsciiCase.Lower);
    const fb_h = formatHyphenatedFallback(u.asBytes(), AsciiCase.Upper);
    expect(bytesMatchStr(fb_s[0..32], simple_lower)).toBe(true);
    expect(bytesMatchStr(fb_h[0..36], hyph_upper)).toBe(true);

    const fb_p1 = parseSimpleFallback(simple_upper, 0);
    const fb_p2 = parseHyphenatedFallback(hyph_upper, 0);
    expect(fb_p1.isOk()).toBe(true);
    expect(fb_p2.isOk()).toBe(true);
    expect(Uuid.fromBytes(fb_p1.bytes).equals(u)).toBe(true);
    expect(Uuid.fromBytes(fb_p2.bytes).equals(u)).toBe(true);
});

test("uuid-simd: invalid inputs and error reporting", () => {
    const bad_len = parse("1234");
    expect(bad_len.isErr()).toBe(true);
    expect(bad_len.err.kind == UuidErrorKind.InvalidLength).toBe(true);

    const bad_hex = parseSimple("zzzz504410b1426f9247bb680e5fe0c8");
    expect(bad_hex.isErr()).toBe(true);
    expect(bad_hex.err.kind == UuidErrorKind.InvalidHexChar).toBe(true);

    const bad_sep = parseHyphenated("67e55044_10b1-426f-9247-bb680e5fe0c8");
    expect(bad_sep.isErr()).toBe(true);
    expect(bad_sep.err.kind == UuidErrorKind.InvalidSeparator).toBe(true);

    expect(Uuid.nil().isNil()).toBe(true);
    expect(Uuid.max().isMax()).toBe(true);
    expect(Uuid.nil().isMax()).toBe(false);
});
