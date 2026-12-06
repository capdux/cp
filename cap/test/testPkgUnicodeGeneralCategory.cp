// cap/test/testPkgUnicodeGeneralCategory.cp — Comprehensive unit tests for unicode-general-category package
import { test, expect } from "cap:test";
import {
    GeneralCategory,
    CategoryRange,
    UNICODE_VERSION,
    UNICODE_VERSION_MAJOR,
    UNICODE_VERSION_MINOR,
    UNICODE_VERSION_PATCH,
    LAST_CODEPOINT,
    getGeneralCategory,
    get_general_category,
    categoryAbbreviation,
    abbreviation,
    categoryFromAbbreviation,
    getGeneralCategoryAbbreviation,
    lookupCategoryRange,
    isLetter,
    isMark,
    isNumber,
    isPunctuation,
    isSymbol,
    isSeparator,
    isOther,
} from "unicode-general-category";

test("unicode-general-category: upstream test cases (ASCII, Katakana, Emoji)", () => {
    expect(getGeneralCategory('a') == GeneralCategory.LowercaseLetter).toBe(true);
    expect(get_general_category('A') == GeneralCategory.UppercaseLetter).toBe(true);
    expect(getGeneralCategory('.') == GeneralCategory.OtherPunctuation).toBe(true);
    // 'カ' = U+30AB (Katakana Letter Ka)
    expect(getGeneralCategory(0x30AB) == GeneralCategory.OtherLetter).toBe(true);
    // '🦳' = U+1F9B3 (White Hair)
    expect(getGeneralCategory(0x1F9B3) == GeneralCategory.OtherSymbol).toBe(true);
});

test("unicode-general-category: abbreviations and roundtrip parsing", () => {
    expect(categoryAbbreviation(getGeneralCategory('a')) == "Ll").toBe(true);
    expect(abbreviation(getGeneralCategory('A')) == "Lu").toBe(true);
    expect(getGeneralCategoryAbbreviation('5') == "Nd").toBe(true);
    expect(getGeneralCategoryAbbreviation(' ') == "Zs").toBe(true);
    expect(getGeneralCategoryAbbreviation('$') == "Sc").toBe(true);
    expect(getGeneralCategoryAbbreviation('+') == "Sm").toBe(true);
    expect(getGeneralCategoryAbbreviation('(') == "Ps").toBe(true);
    expect(getGeneralCategoryAbbreviation(')') == "Pe").toBe(true);
    expect(getGeneralCategoryAbbreviation('-') == "Pd").toBe(true);
    expect(getGeneralCategoryAbbreviation('_') == "Pc").toBe(true);

    const parsed_lu = categoryFromAbbreviation("Lu");
    expect(parsed_lu != null).toBe(true);
    if (cat := parsed_lu) {
        expect(cat == GeneralCategory.UppercaseLetter).toBe(true);
    }
    expect(categoryFromAbbreviation("XX") == null).toBe(true);
});

test("unicode-general-category: high codepoints, surrogates, private use, unassigned, metadata", () => {
    expect(UNICODE_VERSION_MAJOR == 16).toBe(true);
    expect(UNICODE_VERSION_MINOR == 0).toBe(true);
    expect(UNICODE_VERSION_PATCH == 0).toBe(true);
    expect(UNICODE_VERSION[0] == 16).toBe(true);
    expect(LAST_CODEPOINT == 0x10FFFF).toBe(true);

    // Control characters
    expect(getGeneralCategory(0x0000) == GeneralCategory.Control).toBe(true);
    expect(getGeneralCategory(0x001F) == GeneralCategory.Control).toBe(true);
    // Surrogates
    expect(getGeneralCategory(0xD800) == GeneralCategory.Surrogate).toBe(true);
    // Private Use Plane 15 & 16
    expect(getGeneralCategory(0xF0000) == GeneralCategory.PrivateUse).toBe(true);
    expect(getGeneralCategory(0x10FFFD) == GeneralCategory.PrivateUse).toBe(true);
    // Noncharacters at end of Unicode
    expect(getGeneralCategory(0x10FFFF) == GeneralCategory.Unassigned).toBe(true);

    // Range lookup
    const range_a = lookupCategoryRange('a');
    expect(range_a != null).toBe(true);
    if (r := range_a) {
        expect(r.start == 97).toBe(true);
        expect(r.end == 122).toBe(true);
        expect(r.category == GeneralCategory.LowercaseLetter).toBe(true);
    }

    // Major category predicates
    expect(isLetter(getGeneralCategory('Z'))).toBe(true);
    expect(isNumber(getGeneralCategory('9'))).toBe(true);
    expect(isPunctuation(getGeneralCategory('!'))).toBe(true);
    expect(isSymbol(getGeneralCategory('$'))).toBe(true);
    expect(isSeparator(getGeneralCategory(' '))).toBe(true);
    expect(isOther(getGeneralCategory(0x0000))).toBe(true);
    expect(isMark(getGeneralCategory(0x0301))).toBe(true); // Combining Acute Accent
});
