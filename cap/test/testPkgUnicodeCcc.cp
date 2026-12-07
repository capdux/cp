// Tests for unicode-ccc (crates.io/unicode-ccc@0.4.0)
import { test, expect } from "cap:test";
import {
    UNICODE_VERSION,
    CanonicalCombiningClass,
    get_canonical_combining_class,
    getCanonicalCombiningClass,
    to_u8,
} from "unicode-ccc";

test("unicode-ccc: version and doc examples", () => {
    expect(UNICODE_VERSION.major == 16);
    expect(UNICODE_VERSION.minor == 0);
    expect(UNICODE_VERSION.patch == 0);

    expect(get_canonical_combining_class('A') == CanonicalCombiningClass.NotReordered);
    expect(get_canonical_combining_class(0x0A3C) == CanonicalCombiningClass.Nukta);
    expect(get_canonical_combining_class(0x18A9) == CanonicalCombiningClass.AboveLeft);
    expect(getCanonicalCombiningClass(0x0345) == CanonicalCombiningClass.IotaSubscript);
});

test("unicode-ccc: representative combining classes across ranges", () => {
    // Overlay (1)
    expect(get_canonical_combining_class(0x0334) == CanonicalCombiningClass.Overlay);
    expect(get_canonical_combining_class(0x0338) == CanonicalCombiningClass.Overlay);
    expect(get_canonical_combining_class(0x1D168) == CanonicalCombiningClass.Overlay);
    expect(to_u8(CanonicalCombiningClass.Overlay) == 1);

    // HanReading (6), Nukta (7), KanaVoicing (8), Virama (9)
    expect(get_canonical_combining_class(0x16FF0) == CanonicalCombiningClass.HanReading);
    expect(get_canonical_combining_class(0x093C) == CanonicalCombiningClass.Nukta);
    expect(get_canonical_combining_class(0x3099) == CanonicalCombiningClass.KanaVoicing);
    expect(get_canonical_combining_class(0x094D) == CanonicalCombiningClass.Virama);

    // Hebrew / Arabic / Syriac / Thai / Tibetan numeric classes
    expect(to_u8(get_canonical_combining_class(0x05B0)) == 10);
    expect(to_u8(get_canonical_combining_class(0x064E)) == 30);
    expect(to_u8(get_canonical_combining_class(0x0E38)) == 103);
    expect(to_u8(get_canonical_combining_class(0x0F71)) == 129);

    // Attached / Below / Above / Double / IotaSubscript
    expect(get_canonical_combining_class(0x0327) == CanonicalCombiningClass.AttachedBelow);
    expect(get_canonical_combining_class(0x0323) == CanonicalCombiningClass.Below);
    expect(get_canonical_combining_class(0x0301) == CanonicalCombiningClass.Above);
    expect(get_canonical_combining_class(0x0315) == CanonicalCombiningClass.AboveRight);
    expect(get_canonical_combining_class(0x035C) == CanonicalCombiningClass.DoubleBelow);
    expect(get_canonical_combining_class(0x035D) == CanonicalCombiningClass.DoubleAbove);
    expect(to_u8(get_canonical_combining_class(0x0345)) == 240);

    // Non-combining ASCII & CJK
    expect(get_canonical_combining_class(0x0020) == CanonicalCombiningClass.NotReordered);
    expect(get_canonical_combining_class(0x4E2D) == CanonicalCombiningClass.NotReordered);
    expect(to_u8(CanonicalCombiningClass.NotReordered) == 0);
});
