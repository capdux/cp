// UAX #14 Line Breaking Classes and trie property flags (linebreak@2.2.0)
pub const UNICODE_VERSION: string = "18.0.0";

pub const OP: u8 = 0;   // Opening punctuation
pub const CL: u8 = 1;   // Closing punctuation
pub const CP: u8 = 2;   // Closing parenthesis
pub const QU: u8 = 3;   // Ambiguous quotation
pub const GL: u8 = 4;   // Glue
pub const NS: u8 = 5;   // Non-starters
pub const EX: u8 = 6;   // Exclamation/Interrogation
pub const SY: u8 = 7;   // Symbols allowing break after
pub const IS: u8 = 8;   // Infix separator
pub const PR: u8 = 9;   // Prefix
pub const PO: u8 = 10;  // Postfix
pub const NU: u8 = 11;  // Numeric
pub const AL: u8 = 12;  // Alphabetic
pub const HL: u8 = 13;  // Hebrew Letter
pub const ID: u8 = 14;  // Ideographic
pub const IN: u8 = 15;  // Inseparable characters
pub const HY: u8 = 16;  // Hyphen
pub const BA: u8 = 17;  // Break after
pub const BB: u8 = 18;  // Break before
pub const B2: u8 = 19;  // Break on either side (but not pair)
pub const ZW: u8 = 20;  // Zero-width space
pub const CM: u8 = 21;  // Combining marks
pub const WJ: u8 = 22;  // Word joiner
pub const H2: u8 = 23;  // Hangul LV
pub const H3: u8 = 24;  // Hangul LVT
pub const JL: u8 = 25;  // Hangul L Jamo
pub const JV: u8 = 26;  // Hangul V Jamo
pub const JT: u8 = 27;  // Hangul T Jamo
pub const RI: u8 = 28;  // Regional Indicator
pub const EB: u8 = 29;  // Emoji Base
pub const EM: u8 = 30;  // Emoji Modifier
pub const ZWJ: u8 = 31; // Zero Width Joiner
pub const CB: u8 = 32;  // Contingent break
pub const AK: u8 = 33;  // Aksara
pub const AP: u8 = 34;  // Aksara pre-base
pub const AS: u8 = 35;  // Aksara start
pub const VF: u8 = 36;  // Virama final
pub const VI: u8 = 37;  // Virama
pub const AI: u8 = 38;  // Ambiguous
pub const BK: u8 = 39;  // Break (mandatory)
pub const CJ: u8 = 40;  // Conditional Japanese Starter
pub const CR: u8 = 41;  // Carriage return
pub const LF: u8 = 42;  // Line feed
pub const NL: u8 = 43;  // Next line
pub const SA: u8 = 44;  // South-East Asian
pub const SG: u8 = 45;  // Surrogates
pub const SP: u8 = 46;  // Space
pub const HH: u8 = 47;  // Unambiguous Hyphen
pub const XX: u8 = 48;  // Unknown

pub const CLASS_COUNT: usize = 49;

pub const CLASS_MASK: u16 = 0x00ff;
pub const INITIAL_PUNCTUATION: u16 = 0x0100;
pub const FINAL_PUNCTUATION: u16 = 0x0200;
pub const EAST_ASIAN: u16 = 0x0400;
pub const UNASSIGNED_EXTENDED_PICTOGRAPHIC: u16 = 0x0800;

pub fn makeClassSet(classes: []const u8): [CLASS_COUNT]u8 {
    let table: [CLASS_COUNT]u8 = undefined;
    for (i of 0..CLASS_COUNT) table[i] = 0;
    for (c of classes) {
        if ((c as usize) < CLASS_COUNT) table[c as usize] = 1;
    }
    return table;
}

pub fn isAlphabetic(c: u8): bool {
    return c == AL || c == HL;
}
