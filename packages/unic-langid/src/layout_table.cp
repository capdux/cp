// Character direction layout tables for unic-langid (crates.io/unic-langid@0.9.6)
// Mirrors upstream `unic-langid-impl/src/layout_table.rs`.

/// Enum representing available character direction orientations.
pub enum CharacterDirection: u8 {
    /// Right To Left (Arabic, Hebrew, Fula, Kurdish, Persian, Urdu, etc.)
    RTL,
    /// Left To Right (English, French, Spanish, German, Chinese, etc.)
    LTR,
    /// Top To Bottom (Traditional Mongolian)
    TTB,
}

/// Little-endian u32 representations of explicitly LTR script subtags.
pub const SCRIPTS_CHARACTER_DIRECTION_LTR: [16]u32 = [
    1635149124, 1635349071, 1735288130, 1735288404,
    1768256589, 1768513878, 1801677903, 1819441475,
    1853120844, 1886285128, 1936613704, 1953390920,
    1953657668, 1970038100, 1970435399, 2002872403,
];

/// Little-endian u32 representations of explicitly RTL script subtags
/// ("Arab", "Hebr", "Adlm", "Nkoo").
pub const SCRIPTS_CHARACTER_DIRECTION_RTL: [4]u32 = [
    1650553409, 1734897490, 1835820097, 1869572942,
];

/// Little-endian u32 representation of explicitly TTB script subtags ("Mong").
pub const SCRIPTS_CHARACTER_DIRECTION_TTB: [1]u32 = [
    1735290701,
];

/// Little-endian u64 representations of predominantly RTL language subtags.
pub const LANGS_CHARACTER_DIRECTION_RTL: [29]u64 = [
    24934, 24936, 24944, 25715, 25960, 26214, 26485, 27001, 28002, 29281,
    29301, 29547, 29549, 29552, 30308, 31329, 31349, 6450019, 6516833, 6517356,
    6776946, 6841459, 7102818, 7235426, 7240301, 7303534, 7498611, 7502195, 7828084,
];

/// Checks if a raw little-endian u32 script code is in `SCRIPTS_CHARACTER_DIRECTION_LTR`.
pub fn isLtrScript(raw: u32): bool {
    for (i of 0..SCRIPTS_CHARACTER_DIRECTION_LTR.len) {
        if (SCRIPTS_CHARACTER_DIRECTION_LTR[i] == raw) return true;
    }
    return false;
}

/// Checks if a raw little-endian u32 script code is in `SCRIPTS_CHARACTER_DIRECTION_RTL`.
pub fn isRtlScript(raw: u32): bool {
    for (i of 0..SCRIPTS_CHARACTER_DIRECTION_RTL.len) {
        if (SCRIPTS_CHARACTER_DIRECTION_RTL[i] == raw) return true;
    }
    return false;
}

/// Checks if a raw little-endian u32 script code is in `SCRIPTS_CHARACTER_DIRECTION_TTB`.
pub fn isTtbScript(raw: u32): bool {
    for (i of 0..SCRIPTS_CHARACTER_DIRECTION_TTB.len) {
        if (SCRIPTS_CHARACTER_DIRECTION_TTB[i] == raw) return true;
    }
    return false;
}

/// Checks if a raw little-endian u64 language code is in `LANGS_CHARACTER_DIRECTION_RTL`.
pub fn isRtlLanguage(raw: u64): bool {
    for (i of 0..LANGS_CHARACTER_DIRECTION_RTL.len) {
        if (LANGS_CHARACTER_DIRECTION_RTL[i] == raw) return true;
    }
    return false;
}
