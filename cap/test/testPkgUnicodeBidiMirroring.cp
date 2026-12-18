// Tests for unicode-bidi-mirroring (crates.io/unicode-bidi-mirroring@0.4.0)
import { test, expect } from "cap:test";
import {
    UNICODE_VERSION,
    getMirrored,
    isMirroring,
    get_mirrored,
    is_mirroring,
} from "unicode-bidi-mirroring";

test("unicode-bidi-mirroring: version and basic mirrored pairs", () => {
    expect(UNICODE_VERSION.major).toBe(@as(u8, 16));
    expect(UNICODE_VERSION.minor).toBe(@as(u8, 0));
    expect(UNICODE_VERSION.patch).toBe(@as(u8, 0));

    expect(getMirrored('A')).toBe(@as(u21?, null));
    expect(getMirrored('(')).toBe(@as(u21?, ')'));
    expect(getMirrored(')')).toBe(@as(u21?, '('));
    expect(getMirrored('<')).toBe(@as(u21?, '>'));
    expect(getMirrored('>')).toBe(@as(u21?, '<'));
    expect(getMirrored('[')).toBe(@as(u21?, ']'));
    expect(getMirrored('{')).toBe(@as(u21?, '}'));

    expect(get_mirrored(0x2039)).toBe(@as(u21?, 0x203A));
    expect(get_mirrored(0x203A)).toBe(@as(u21?, 0x2039));
    expect(getMirrored(0xFF62)).toBe(@as(u21?, 0xFF63));
    expect(getMirrored(0xFF63)).toBe(@as(u21?, 0xFF62));
});

test("unicode-bidi-mirroring: isMirroring on paired, unpaired OTHER, and non-mirroring", () => {
    expect(isMirroring('A')).toBe(false);
    expect(isMirroring('(')).toBe(true);
    expect(isMirroring(')')).toBe(true);
    expect(is_mirroring(0x29C4)).toBe(true);
    expect(is_mirroring(0x29C5)).toBe(true);
    // Unpaired Bidi_Mirrored characters (in OTHER)
    expect(isMirroring(0x2140)).toBe(true);
    expect(getMirrored(0x2140)).toBe(@as(u21?, null));
    expect(isMirroring(0x22FF)).toBe(true);
    expect(getMirrored(0x22FF)).toBe(@as(u21?, null));
    expect(isMirroring(0x1D7C3)).toBe(true);
    expect(getMirrored(0x1D7C3)).toBe(@as(u21?, null));
    expect(isMirroring(0x1F600)).toBe(false);
});
