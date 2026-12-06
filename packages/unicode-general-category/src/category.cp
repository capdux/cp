// Unicode General Category enum and range record (Unicode 16.0.0)
// Ported 1:1 from `unicode-general-category@1.1.0/src/tables.rs` and `src/lib.rs`.

/// The Unicode General Category property of a character.
///
/// See [Unicode General Category Values](https://www.unicode.org/reports/tr44/tr44-30.html#General_Category_Values)
/// for the list of all general categories.
pub enum GeneralCategory: u8 {
    ClosePunctuation = 0,
    ConnectorPunctuation = 1,
    Control = 2,
    CurrencySymbol = 3,
    DashPunctuation = 4,
    DecimalNumber = 5,
    EnclosingMark = 6,
    FinalPunctuation = 7,
    Format = 8,
    InitialPunctuation = 9,
    LetterNumber = 10,
    LineSeparator = 11,
    LowercaseLetter = 12,
    MathSymbol = 13,
    ModifierLetter = 14,
    ModifierSymbol = 15,
    NonspacingMark = 16,
    OpenPunctuation = 17,
    OtherLetter = 18,
    OtherNumber = 19,
    OtherPunctuation = 20,
    OtherSymbol = 21,
    ParagraphSeparator = 22,
    PrivateUse = 23,
    SpaceSeparator = 24,
    SpacingMark = 25,
    Surrogate = 26,
    TitlecaseLetter = 27,
    Unassigned = 28,
    UppercaseLetter = 29,
}

/// A contiguous inclusive range of Unicode code points sharing the same `GeneralCategory`.
pub struct CategoryRange {
    pub start: u32,
    pub end: u32,
    pub category: GeneralCategory,
}

/// Returns the two-letter Unicode General Category abbreviation (e.g. `"Lu"`, `"Ll"`, `"Nd"`).
///
/// Mirrors `GeneralCategory::abbreviation(&self) -> &'static str` from upstream `src/lib.rs`.
pub fn categoryAbbreviation(cat: GeneralCategory): string {
    return match (cat) {
        GeneralCategory.ClosePunctuation => "Pe",
        GeneralCategory.ConnectorPunctuation => "Pc",
        GeneralCategory.Control => "Cc",
        GeneralCategory.CurrencySymbol => "Sc",
        GeneralCategory.DashPunctuation => "Pd",
        GeneralCategory.DecimalNumber => "Nd",
        GeneralCategory.EnclosingMark => "Me",
        GeneralCategory.FinalPunctuation => "Pf",
        GeneralCategory.Format => "Cf",
        GeneralCategory.InitialPunctuation => "Pi",
        GeneralCategory.LetterNumber => "Nl",
        GeneralCategory.LineSeparator => "Zl",
        GeneralCategory.LowercaseLetter => "Ll",
        GeneralCategory.MathSymbol => "Sm",
        GeneralCategory.ModifierLetter => "Lm",
        GeneralCategory.ModifierSymbol => "Sk",
        GeneralCategory.NonspacingMark => "Mn",
        GeneralCategory.OpenPunctuation => "Ps",
        GeneralCategory.OtherLetter => "Lo",
        GeneralCategory.OtherNumber => "No",
        GeneralCategory.OtherPunctuation => "Po",
        GeneralCategory.OtherSymbol => "So",
        GeneralCategory.ParagraphSeparator => "Zp",
        GeneralCategory.PrivateUse => "Co",
        GeneralCategory.SpaceSeparator => "Zs",
        GeneralCategory.SpacingMark => "Mc",
        GeneralCategory.Surrogate => "Cs",
        GeneralCategory.TitlecaseLetter => "Lt",
        GeneralCategory.Unassigned => "Cn",
        GeneralCategory.UppercaseLetter => "Lu",
    };
}

/// Alias for `categoryAbbreviation` matching upstream Rust naming.
pub fn abbreviation(cat: GeneralCategory): string {
    return categoryAbbreviation(cat);
}

/// Parses a two-letter Unicode General Category abbreviation into a `GeneralCategory`.
pub fn categoryFromAbbreviation(abbr: string): GeneralCategory? {
    if (abbr.len != 2) {
        return null;
    }
    const b0 = abbr[0];
    const b1 = abbr[1];
    if (b0 == 'L') {
        if (b1 == 'u') { return GeneralCategory.UppercaseLetter; }
        if (b1 == 'l') { return GeneralCategory.LowercaseLetter; }
        if (b1 == 't') { return GeneralCategory.TitlecaseLetter; }
        if (b1 == 'm') { return GeneralCategory.ModifierLetter; }
        if (b1 == 'o') { return GeneralCategory.OtherLetter; }
        return null;
    }
    if (b0 == 'M') {
        if (b1 == 'n') { return GeneralCategory.NonspacingMark; }
        if (b1 == 'c') { return GeneralCategory.SpacingMark; }
        if (b1 == 'e') { return GeneralCategory.EnclosingMark; }
        return null;
    }
    if (b0 == 'N') {
        if (b1 == 'd') { return GeneralCategory.DecimalNumber; }
        if (b1 == 'l') { return GeneralCategory.LetterNumber; }
        if (b1 == 'o') { return GeneralCategory.OtherNumber; }
        return null;
    }
    if (b0 == 'P') {
        if (b1 == 'c') { return GeneralCategory.ConnectorPunctuation; }
        if (b1 == 'd') { return GeneralCategory.DashPunctuation; }
        if (b1 == 's') { return GeneralCategory.OpenPunctuation; }
        if (b1 == 'e') { return GeneralCategory.ClosePunctuation; }
        if (b1 == 'i') { return GeneralCategory.InitialPunctuation; }
        if (b1 == 'f') { return GeneralCategory.FinalPunctuation; }
        if (b1 == 'o') { return GeneralCategory.OtherPunctuation; }
        return null;
    }
    if (b0 == 'S') {
        if (b1 == 'm') { return GeneralCategory.MathSymbol; }
        if (b1 == 'c') { return GeneralCategory.CurrencySymbol; }
        if (b1 == 'k') { return GeneralCategory.ModifierSymbol; }
        if (b1 == 'o') { return GeneralCategory.OtherSymbol; }
        return null;
    }
    if (b0 == 'Z') {
        if (b1 == 's') { return GeneralCategory.SpaceSeparator; }
        if (b1 == 'l') { return GeneralCategory.LineSeparator; }
        if (b1 == 'p') { return GeneralCategory.ParagraphSeparator; }
        return null;
    }
    if (b0 == 'C') {
        if (b1 == 'c') { return GeneralCategory.Control; }
        if (b1 == 'f') { return GeneralCategory.Format; }
        if (b1 == 's') { return GeneralCategory.Surrogate; }
        if (b1 == 'o') { return GeneralCategory.PrivateUse; }
        if (b1 == 'n') { return GeneralCategory.Unassigned; }
        return null;
    }
    return null;
}

/// Returns `true` if `cat` is a Letter category (`Lu`, `Ll`, `Lt`, `Lm`, `Lo`).
pub fn isLetter(cat: GeneralCategory): bool {
    return cat == GeneralCategory.UppercaseLetter
        || cat == GeneralCategory.LowercaseLetter
        || cat == GeneralCategory.TitlecaseLetter
        || cat == GeneralCategory.ModifierLetter
        || cat == GeneralCategory.OtherLetter;
}

/// Returns `true` if `cat` is a Mark category (`Mn`, `Mc`, `Me`).
pub fn isMark(cat: GeneralCategory): bool {
    return cat == GeneralCategory.NonspacingMark
        || cat == GeneralCategory.SpacingMark
        || cat == GeneralCategory.EnclosingMark;
}

/// Returns `true` if `cat` is a Number category (`Nd`, `Nl`, `No`).
pub fn isNumber(cat: GeneralCategory): bool {
    return cat == GeneralCategory.DecimalNumber
        || cat == GeneralCategory.LetterNumber
        || cat == GeneralCategory.OtherNumber;
}

/// Returns `true` if `cat` is a Punctuation category (`Pc`, `Pd`, `Ps`, `Pe`, `Pi`, `Pf`, `Po`).
pub fn isPunctuation(cat: GeneralCategory): bool {
    return cat == GeneralCategory.ConnectorPunctuation
        || cat == GeneralCategory.DashPunctuation
        || cat == GeneralCategory.OpenPunctuation
        || cat == GeneralCategory.ClosePunctuation
        || cat == GeneralCategory.InitialPunctuation
        || cat == GeneralCategory.FinalPunctuation
        || cat == GeneralCategory.OtherPunctuation;
}

/// Returns `true` if `cat` is a Symbol category (`Sm`, `Sc`, `Sk`, `So`).
pub fn isSymbol(cat: GeneralCategory): bool {
    return cat == GeneralCategory.MathSymbol
        || cat == GeneralCategory.CurrencySymbol
        || cat == GeneralCategory.ModifierSymbol
        || cat == GeneralCategory.OtherSymbol;
}

/// Returns `true` if `cat` is a Separator category (`Zs`, `Zl`, `Zp`).
pub fn isSeparator(cat: GeneralCategory): bool {
    return cat == GeneralCategory.SpaceSeparator
        || cat == GeneralCategory.LineSeparator
        || cat == GeneralCategory.ParagraphSeparator;
}

/// Returns `true` if `cat` is an Other category (`Cc`, `Cf`, `Cs`, `Co`, `Cn`).
pub fn isOther(cat: GeneralCategory): bool {
    return cat == GeneralCategory.Control
        || cat == GeneralCategory.Format
        || cat == GeneralCategory.Surrogate
        || cat == GeneralCategory.PrivateUse
        || cat == GeneralCategory.Unassigned;
}
