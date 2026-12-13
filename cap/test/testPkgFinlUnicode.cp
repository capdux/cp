// cap/test/testPkgFinlUnicode.cp — Comprehensive unit tests for finl-unicode package
import { test, expect } from "cap:test";
import {
    MajorCategory,
    MinorCategory,
    getMajorCategory,
    getMinorCategory,
    isLetter,
    isLetterCased,
    isLetterUppercase,
    isLetterLowercase,
    isLetterTitlecase,
    isLetterOther,
    isMark,
    isMarkNonspacing,
    isNumber,
    isNumberDecimal,
    isPunctuation,
    isSymbol,
    isSymbolCurrency,
    isSeparatorSpace,
    isOtherControl,
    Graphemes,
    countGraphemes,
    collectGraphemes,
} from "finl-unicode";

fn bytesEq(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) { return false; }
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) { return false; }
        i += 1;
    }
    return true;
}

test("finl-unicode: O(1) Unicode General Categories across BMP and SMP", () => {
    // Uppercase & lowercase Latin
    expect(isLetter('A')).toBe(true);
    expect(isLetterUppercase('A')).toBe(true);
    expect(isLetterCased('A')).toBe(true);
    expect(getMajorCategory('A') == MajorCategory.L).toBe(true);
    expect(getMinorCategory('A') == MinorCategory.Lu).toBe(true);

    expect(isLetterLowercase('z')).toBe(true);
    expect(getMinorCategory('z') == MinorCategory.Ll).toBe(true);

    // Titlecase digraph U+01C5 (ǅ)
    expect(isLetterTitlecase(0x01C5)).toBe(true);
    expect(isLetterCased(0x01C5)).toBe(true);

    // CJK Ideograph U+4E2D (中) -> Lo
    expect(isLetter(0x4E2D)).toBe(true);
    expect(isLetterOther(0x4E2D)).toBe(true);
    expect(isLetterCased(0x4E2D)).toBe(false);

    // Combining acute accent U+0301 -> Mn
    expect(isMark(0x0301)).toBe(true);
    expect(isMarkNonspacing(0x0301)).toBe(true);

    // Digits, punctuation, currency symbol, space, control
    expect(isNumber('7') && isNumberDecimal('7')).toBe(true);
    expect(isPunctuation('!')).toBe(true);
    expect(isSymbol('$') && isSymbolCurrency('$')).toBe(true);
    expect(isSeparatorSpace(' ')).toBe(true);
    expect(isOtherControl('\n')).toBe(true);
});

test("finl-unicode: UAX #29 Extended Grapheme Cluster segmentation", () => {
    // Combining mark + emoji skin tone + regional indicator flag + punctuation
    const sample = "A\u{0301}\u{270B}\u{1F3FD}\u{1F1E6}\u{1F1F9}!";
    const clusters = collectGraphemes(sample);
    expect(clusters.len == 4).toBe(true);
    expect(bytesEq(clusters.get(0), "A\u{0301}")).toBe(true);
    expect(bytesEq(clusters.get(1), "\u{270B}\u{1F3FD}")).toBe(true);
    expect(bytesEq(clusters.get(2), "\u{1F1E6}\u{1F1F9}")).toBe(true);
    expect(bytesEq(clusters.get(3), "!")).toBe(true);

    // CRLF stays together as a single cluster
    expect(countGraphemes("a\r\nb") == 3).toBe(true);

    // Emoji ZWJ family/sequence stays a single grapheme cluster
    const zwj_emoji = "\u{1F468}\u{200D}\u{1F4BB}";
    expect(countGraphemes(zwj_emoji) == 1).toBe(true);

    // Hangul Jamo L + V + T combines into 1 grapheme cluster
    const hangul = "\u{1100}\u{1161}\u{11A8}";
    expect(countGraphemes(hangul) == 1).toBe(true);
});
