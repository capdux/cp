// cap/test/testPkgUnicodeVo.cp — Tests for unicode-vo package
import { test, expect } from "cap:test";
import { Orientation, char_orientation, charOrientation } from "unicode-vo";

test("unicode-vo: ASCII and Latin characters are Rotated", () => {
    expect(char_orientation('A') == Orientation.Rotated).toBe(true);
    expect(char_orientation('z') == Orientation.Rotated).toBe(true);
    expect(char_orientation('0') == Orientation.Rotated).toBe(true);
    expect(char_orientation(' ') == Orientation.Rotated).toBe(true);
    expect(char_orientation('A').shortName()).toBe("R");
    expect(char_orientation('A').isRotated()).toBe(true);
    expect(char_orientation('A').isUpright()).toBe(false);
});

test("unicode-vo: CJK, symbols, and emoji are Upright", () => {
    // '本' U+672C
    expect(char_orientation(0x672C) == Orientation.Upright).toBe(true);
    expect(charOrientation(0x672C) == Orientation.Upright).toBe(true);
    expect(char_orientation(0x00A9) == Orientation.Upright).toBe(true); // ©
    expect(char_orientation(0x00BC) == Orientation.Upright).toBe(true); // ¼
    expect(char_orientation(0x00BE) == Orientation.Upright).toBe(true); // ¾
    expect(char_orientation(0x1F600) == Orientation.Upright).toBe(true); // 😀
    expect(char_orientation(0x100000) == Orientation.Upright).toBe(true);
    expect(char_orientation(0x10FFFD) == Orientation.Upright).toBe(true);
    expect(char_orientation(0x10FFFE) == Orientation.Rotated).toBe(true);
    expect(char_orientation(0x672C).shortName()).toBe("U");
    expect(char_orientation(0x672C).isUpright()).toBe(true);
});

test("unicode-vo: TransformedOrUpright (Tu) and TransformedOrRotated (Tr)", () => {
    // Ideographic comma U+3001, full stop U+3002 -> Tu
    expect(char_orientation(0x3001) == Orientation.TransformedOrUpright).toBe(true);
    expect(char_orientation(0x3002) == Orientation.TransformedOrUpright).toBe(true);
    expect(char_orientation(0x3041) == Orientation.TransformedOrUpright).toBe(true); // ぁ
    expect(char_orientation(0x3042) == Orientation.Upright).toBe(true); // あ
    expect(char_orientation(0x3063) == Orientation.TransformedOrUpright).toBe(true); // っ
    expect(char_orientation(0x1F200) == Orientation.TransformedOrUpright).toBe(true);
    expect(char_orientation(0x3001).shortName()).toBe("Tu");
    expect(char_orientation(0x3001).isUpright()).toBe(true);

    // Brackets U+3008..U+3011, wave dash U+3030, prolonged sound mark U+30FC -> Tr
    expect(char_orientation(0x2329) == Orientation.TransformedOrRotated).toBe(true);
    expect(char_orientation(0x3008) == Orientation.TransformedOrRotated).toBe(true);
    expect(char_orientation(0x3011) == Orientation.TransformedOrRotated).toBe(true);
    expect(char_orientation(0x3030) == Orientation.TransformedOrRotated).toBe(true);
    expect(char_orientation(0x30FC) == Orientation.TransformedOrRotated).toBe(true);
    expect(char_orientation(0xFF08) == Orientation.TransformedOrRotated).toBe(true);
    expect(char_orientation(0xFFE3) == Orientation.TransformedOrRotated).toBe(true);
    expect(char_orientation(0x30FC).shortName()).toBe("Tr");
    expect(char_orientation(0x30FC).isRotated()).toBe(true);
});
