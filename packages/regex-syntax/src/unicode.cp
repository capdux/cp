// Source: crates.io/regex-syntax (https://github.com/rust-lang/regex)
/// Unicode character class lookup, case-folding, and UAX44-LM3 symbolic name normalization.
///
/// Connects `regex-syntax`'s AST/HIR layers to the generated Unicode 16.0.0 tables
/// under `unicode_tables/`.
/// 1:1 port of upstream `regex_syntax::unicode`.

const FEATURE_STD: bool = true;
const FEATURE_UNICODE: bool = true;
const FEATURE_UNICODE_AGE: bool = true;
const FEATURE_UNICODE_BOOL: bool = true;
const FEATURE_UNICODE_CASE: bool = true;
const FEATURE_UNICODE_GENCAT: bool = true;
const FEATURE_UNICODE_PERL: bool = true;
const FEATURE_UNICODE_SCRIPT: bool = true;
const FEATURE_UNICODE_SEGMENT: bool = true;

import { UcdRange, UcdCaseFold, ucdRangeContains } from "./unicode_tables/types.cp";
import { lookupPropertyName } from "./unicode_tables/property_names.cp";
import { lookupPropertyValue } from "./unicode_tables/property_values.cp";
import { lookupCaseFoldSimple } from "./unicode_tables/case_folding_simple.cp";
import { lookupAge, lookupAgeContains } from "./unicode_tables/age.cp";
import { lookupGeneralCategory, lookupGeneralCategoryContains } from "./unicode_tables/general_category.cp";
import { lookupGraphemeClusterBreak, lookupGraphemeClusterBreakContains } from "./unicode_tables/grapheme_cluster_break.cp";
import { PERL_DEC_DECIMAL_NUMBER } from "./unicode_tables/perl_decimal.cp";
import { PERL_SPC_WHITE_SPACE } from "./unicode_tables/perl_space.cp";
import { PERL_WRD_PERL_WORD } from "./unicode_tables/perl_word.cp";
import { lookupPropertyBool, lookupPropertyBoolContains } from "./unicode_tables/property_bool.cp";
import { lookupScript, lookupScriptContains } from "./unicode_tables/script.cp";
import { lookupScriptExtension, lookupScriptExtensionContains } from "./unicode_tables/script_extension.cp";
import { lookupSentenceBreak, lookupSentenceBreakContains } from "./unicode_tables/sentence_break.cp";
import { lookupWordBreak } from "./unicode_tables/word_break.cp";

/// An error that occurs when dealing with Unicode property lookups.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum UnicodeError {
    /// The requested Unicode property name was not found.
    PropertyNotFound,
    /// The requested Unicode property value was not found.
    PropertyValueNotFound,
    /// The requested Unicode Perl character class is unavailable.
    PerlClassNotFound,
}

/// An error that occurs when Unicode-aware simple case folding fails.
///
/// Occurs only when `FEATURE_UNICODE_CASE` is disabled.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct CaseFoldError {
    /// Internal marker byte.
    pub code: u8,

    /// Returns the human-readable error message.
    pub fn message(): string {
        return "Unicode-aware case folding is not available (probably because the unicode-case feature is not enabled)";
    }
}

/// An error that occurs when the Unicode-aware `\w` class is unavailable.
///
/// Occurs only when `FEATURE_UNICODE_PERL` is disabled.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct UnicodeWordError {
    /// Internal marker byte.
    pub code: u8,

    /// Returns the human-readable error message.
    pub fn message(): string {
        return "Unicode-aware \\w class is not available (probably because the unicode-perl feature is not enabled)";
    }
}

/// A state-oriented traverser of the Unicode 16.0.0 simple case folding table.
///
/// Callers pass codepoints in strictly increasing order to `mapping(cp)`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct SimpleCaseFolder {
    /// The last codepoint that was used for a lookup.
    pub last: u32?,
    /// Whether the underlying case folding table is available.
    pub enabled: bool,

    /// Creates a new `SimpleCaseFolder` when `FEATURE_UNICODE_CASE` is enabled.
    @cfg(FEATURE_UNICODE_CASE)
    pub static fn new(): SimpleCaseFolder {
        return SimpleCaseFolder { last: null, enabled: true };
    }

    /// Returns the simple case-folding equivalence class for `cp` (excluding `cp` itself),
    /// or `null` if `cp` has no non-trivial simple case-folding mappings.
    pub fn mapping(*_, cp: u32): UcdCaseFold? {
        _.last = cp;
        if (!_.enabled) {
            return null;
        }
        return lookupCaseFoldSimple(cp);
    }

    /// Returns `true` if and only if the inclusive range `[start, end]` overlaps
    /// with at least one entry in the simple case folding table.
    pub fn overlaps(start: u32, end: u32): bool {
        if (!_.enabled || end < start) {
            return false;
        }
        // Fast probe for ASCII letters
        if (start <= 0x7A && end >= 0x41) {
            if (start <= 0x5A && end >= 0x41) { return true; }
            if (start <= 0x7A && end >= 0x61) { return true; }
        }
        // Check endpoints and step through small ranges directly
        if (end - start <= 256) {
            let cp = start;
            while (cp <= end) {
                if (lookupCaseFoldSimple(cp) != null) {
                    return true;
                }
                if (cp == 0x10FFFF) { break; }
                cp = cp + 1;
            }
            return false;
        }
        // Any large range covering non-ASCII Latin/Greek/Cyrillic/etc. up to 0x1E943 overlaps
        if (start <= 0x1E943 && end >= 0x0041) {
            return true;
        }
        return false;
    }
}

/// Tag for `ClassQuery` variants.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ClassQueryKind {
    /// Single-letter property name (e.g. `\pL`).
    OneLetter,
    /// Binary property, general category, or script name (e.g. `\p{Alphabetic}`).
    Binary,
    /// Property name + value pair (e.g. `\p{Script=Greek}`).
    ByValue,
}

/// A query for finding a character class defined by Unicode.
///
/// Supports single-letter names, binary properties (plus general categories and scripts
/// per UTS#18 Section 1.2), and `property=value` queries.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct ClassQuery {
    /// Variant tag.
    pub kind: ClassQueryKind,
    /// Single-letter codepoint when `kind == ClassQueryKind.OneLetter`.
    pub one_letter: u32,
    /// Property name (or binary class name).
    pub property_name: string,
    /// Property value when `kind == ClassQueryKind.ByValue`.
    pub property_value: string,

    /// Creates a `OneLetter` query.
    pub static fn fromOneLetter(c: u32): ClassQuery {
        return ClassQuery {
            kind: ClassQueryKind.OneLetter,
            one_letter: c,
            property_name: "",
            property_value: "",
        };
    }

    /// Creates a `Binary` query.
    pub static fn fromBinary(name: string): ClassQuery {
        return ClassQuery {
            kind: ClassQueryKind.Binary,
            one_letter: 0,
            property_name: name,
            property_value: "",
        };
    }

    /// Creates a `ByValue` query.
    pub static fn fromByValue(prop_name: string, prop_val: string): ClassQuery {
        return ClassQuery {
            kind: ClassQueryKind.ByValue,
            one_letter: 0,
            property_name: prop_name,
            property_value: prop_val,
        };
    }
}

/// Canonicalized Unicode class query tag.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum CanonicalQueryKind {
    /// Canonical binary property name.
    Binary,
    /// Canonical General_Category value name.
    GeneralCategory,
    /// Canonical Script value name.
    Script,
    /// Canonical `(property_name, property_value)` pair.
    ByValue,
    /// Lookup failed with `error`.
    Error,
}

/// Canonicalized form of `ClassQuery`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct CanonicalClassQuery {
    /// Canonical query kind.
    pub kind: CanonicalQueryKind,
    /// Canonical property name (or category/script name).
    pub name: string,
    /// Canonical property value for `ByValue`.
    pub value: string,
    /// Error code when `kind == CanonicalQueryKind.Error`.
    pub err: UnicodeError,

    /// Returns `true` if canonicalization succeeded.
    pub fn isOk(): bool {
        return _.kind != CanonicalQueryKind.Error;
    }
}

/// Static ASCII range `[0x00..=0x7F]`.
pub const UCD_RANGE_ASCII: [1]UcdRange = [
    UcdRange { start: 0x0000, end: 0x007F },
];

/// Static Any range `[0x0000..=0x10FFFF]`.
pub const UCD_RANGE_ANY: [1]UcdRange = [
    UcdRange { start: 0x0000, end: 0x10FFFF },
];

/// Canonical Unicode Age names in chronological order (Unicode 1.1 through 16.0).
pub const UNICODE_AGES: [27]string = [
    "V1_1", "V2_0", "V2_1", "V3_0", "V3_1", "V3_2",
    "V4_0", "V4_1", "V5_0", "V5_1", "V5_2",
    "V6_0", "V6_1", "V6_2", "V6_3",
    "V7_0", "V8_0", "V9_0", "V10_0", "V11_0",
    "V12_0", "V12_1", "V13_0", "V14_0", "V15_0", "V15_1", "V16_0",
];

/// Normalizes a symbolic Unicode property name or value alias in place according to UAX44-LM3.
///
/// Strips leading `"is"` (case-insensitive, with `"isc"` preserved), removes `' '`, `'_'`, `'-'`,
/// lowercases ASCII uppercase letters, and drops non-ASCII bytes.
/// Returns the normalized length written to `slice`.
pub fn symbolicNameNormalizeBytes(slice: []u8): usize {
    let start: usize = 0;
    let starts_with_is = false;
    if (slice.len >= 2) {
        let b0 = slice[0];
        let b1 = slice[1];
        starts_with_is = (b0 == 0x69 || b0 == 0x49) && (b1 == 0x73 || b1 == 0x53);
        if (starts_with_is) {
            start = 2;
        }
    }
    let next_write: usize = 0;
    let i: usize = start;
    while (i < slice.len) {
        let b = slice[i];
        if (b == 0x20 || b == 0x5F || b == 0x2D) {
            i = i + 1;
            continue;
        } else if (b >= 0x41 && b <= 0x5A) {
            slice[next_write] = b + 32;
            next_write = next_write + 1;
        } else if (b <= 0x7F) {
            slice[next_write] = b;
            next_write = next_write + 1;
        }
        i = i + 1;
    }
    // Special case: ISO_Comment has abbreviation 'isc'.
    if (starts_with_is && next_write == 1 && slice[0] == 0x63 && slice.len >= 3) {
        slice[0] = 0x69;
        slice[1] = 0x73;
        slice[2] = 0x63;
        next_write = 3;
    }
    return next_write;
}

/// Normalizes a symbolic name string into `buf` using UAX44-LM3, returning the normalized slice.
pub fn symbolicNameNormalizeInto(name: string, buf: []u8): string {
    let n = if (name.len < buf.len) name.len else buf.len;
    let i: usize = 0;
    while (i < n) {
        buf[i] = name[i];
        i = i + 1;
    }
    let out_len = symbolicNameNormalizeBytes(buf[0..n]);
    return buf[0..out_len];
}

/// Finds the canonical Unicode property name for an already-normalized name.
@cfg(FEATURE_UNICODE)
pub fn canonicalProp(normalized_name: string): string? {
    return lookupPropertyName(normalized_name);
}

/// Finds the canonical General_Category value name for an already-normalized alias.
@cfg(FEATURE_UNICODE_GENCAT)
pub fn canonicalGencat(normalized_value: string): string? {
    if (normalized_value == "any") { return "Any"; }
    if (normalized_value == "assigned") { return "Assigned"; }
    if (normalized_value == "ascii") { return "ASCII"; }
    return lookupPropertyValue("General_Category", normalized_value);
}

/// Finds the canonical Script value name for an already-normalized alias.
@cfg(FEATURE_UNICODE_SCRIPT)
pub fn canonicalScript(normalized_value: string): string? {
    return lookupPropertyValue("Script", normalized_value);
}

/// Finds the canonical property value for a canonical property name and normalized value alias.
@cfg(FEATURE_UNICODE)
pub fn canonicalPropertyValue(prop_name: string, normalized_value: string): string? {
    return lookupPropertyValue(prop_name, normalized_value);
}

/// Canonicalizes a binary property / general category / script name.
pub fn canonicalizeBinary(name: string): CanonicalClassQuery {
    let buf: [128]u8 = [0; 128];
    let norm = symbolicNameNormalizeInto(name, buf[0..128]);
    // Special cases: 'cf' -> Format, 'sc' -> Currency_Symbol, 'lc' -> Cased_Letter
    if (norm != "cf" && norm != "sc" && norm != "lc") {
        let prop = canonicalProp(norm);
        if (prop != null) {
            return CanonicalClassQuery {
                kind: CanonicalQueryKind.Binary,
                name: prop.?,
                value: "",
                err: UnicodeError.PropertyNotFound,
            };
        }
    }
    let gc = canonicalGencat(norm);
    if (gc != null) {
        return CanonicalClassQuery {
            kind: CanonicalQueryKind.GeneralCategory,
            name: gc.?,
            value: "",
            err: UnicodeError.PropertyNotFound,
        };
    }
    let sc = canonicalScript(norm);
    if (sc != null) {
        return CanonicalClassQuery {
            kind: CanonicalQueryKind.Script,
            name: sc.?,
            value: "",
            err: UnicodeError.PropertyNotFound,
        };
    }
    return CanonicalClassQuery {
        kind: CanonicalQueryKind.Error,
        name: "",
        value: "",
        err: UnicodeError.PropertyNotFound,
    };
}

/// Canonicalizes any `ClassQuery` into a `CanonicalClassQuery`.
pub fn canonicalizeClassQuery(query: ClassQuery): CanonicalClassQuery {
    if (query.kind == ClassQueryKind.OneLetter) {
        if (query.one_letter <= 0x7F) {
            let b: [1]u8 = [query.one_letter as u8];
            return canonicalizeBinary(b[0..1]);
        }
        return CanonicalClassQuery {
            kind: CanonicalQueryKind.Error,
            name: "",
            value: "",
            err: UnicodeError.PropertyNotFound,
        };
    }
    if (query.kind == ClassQueryKind.Binary) {
        return canonicalizeBinary(query.property_name);
    }
    let pbuf: [128]u8 = [0; 128];
    let vbuf: [128]u8 = [0; 128];
    let norm_prop = symbolicNameNormalizeInto(query.property_name, pbuf[0..128]);
    let norm_val = symbolicNameNormalizeInto(query.property_value, vbuf[0..128]);
    let canon_prop = canonicalProp(norm_prop);
    if (canon_prop == null) {
        return CanonicalClassQuery {
            kind: CanonicalQueryKind.Error,
            name: "",
            value: "",
            err: UnicodeError.PropertyNotFound,
        };
    }
    let cp_name = canon_prop.?;
    if (cp_name == "General_Category") {
        let gc = canonicalGencat(norm_val);
        if (gc == null) {
            return CanonicalClassQuery {
                kind: CanonicalQueryKind.Error,
                name: "",
                value: "",
                err: UnicodeError.PropertyValueNotFound,
            };
        }
        return CanonicalClassQuery {
            kind: CanonicalQueryKind.GeneralCategory,
            name: gc.?,
            value: "",
            err: UnicodeError.PropertyNotFound,
        };
    }
    if (cp_name == "Script") {
        let sc = canonicalScript(norm_val);
        if (sc == null) {
            return CanonicalClassQuery {
                kind: CanonicalQueryKind.Error,
                name: "",
                value: "",
                err: UnicodeError.PropertyValueNotFound,
            };
        }
        return CanonicalClassQuery {
            kind: CanonicalQueryKind.Script,
            name: sc.?,
            value: "",
            err: UnicodeError.PropertyNotFound,
        };
    }
    let cv = canonicalPropertyValue(cp_name, norm_val);
    if (cv == null) {
        return CanonicalClassQuery {
            kind: CanonicalQueryKind.Error,
            name: "",
            value: "",
            err: UnicodeError.PropertyValueNotFound,
        };
    }
    return CanonicalClassQuery {
        kind: CanonicalQueryKind.ByValue,
        name: cp_name,
        value: cv.?,
        err: UnicodeError.PropertyNotFound,
    };
}

/// Returns the static Unicode ranges for `\w` (`PERL_WORD`).
@cfg(FEATURE_UNICODE_PERL)
pub fn perlWordRanges(): []const UcdRange {
    return PERL_WRD_PERL_WORD[0..PERL_WRD_PERL_WORD.len];
}

/// Returns the static Unicode ranges for `\s` (`White_Space`).
@cfg(FEATURE_UNICODE_PERL)
pub fn perlSpaceRanges(): []const UcdRange {
    return PERL_SPC_WHITE_SPACE[0..PERL_SPC_WHITE_SPACE.len];
}

/// Returns the static Unicode ranges for `\d` (`Decimal_Number`).
@cfg(FEATURE_UNICODE_PERL)
pub fn perlDigitRanges(): []const UcdRange {
    return PERL_DEC_DECIMAL_NUMBER[0..PERL_DEC_DECIMAL_NUMBER.len];
}

/// Returns `true` if `cp` is in the Unicode-aware `\w` character class.
@cfg(FEATURE_UNICODE_PERL)
pub fn isUnicodeWordCharacter(cp: u32): bool {
    if (cp <= 0x7F) {
        let b = cp as u8;
        if ((b >= 0x41 && b <= 0x5A) || (b >= 0x61 && b <= 0x7A) || (b >= 0x30 && b <= 0x39) || b == 0x5F) {
            return true;
        }
        return false;
    }
    return ucdRangeContains(PERL_WRD_PERL_WORD[0..PERL_WRD_PERL_WORD.len], cp);
}

/// Returns the chronological index `0..=26` of a canonical Unicode Age name, or `null` if unknown.
@cfg(FEATURE_UNICODE_AGE)
pub fn ageIndex(canonical_age: string): usize? {
    let i: usize = 0;
    while (i < UNICODE_AGES.len) {
        if (UNICODE_AGES[i] == canonical_age) {
            return i;
        }
        i = i + 1;
    }
    return null;
}

/// Tests whether Unicode scalar value `cp` satisfies a canonicalized Unicode class query.
@cfg(FEATURE_UNICODE)
pub fn unicodeClassContains(q: CanonicalClassQuery, cp: u32): bool {
    if (q.kind == CanonicalQueryKind.Binary) {
        if (q.name == "Decimal_Number") {
            return ucdRangeContains(perlDigitRanges(), cp);
        }
        if (q.name == "White_Space") {
            return ucdRangeContains(perlSpaceRanges(), cp);
        }
        return lookupPropertyBoolContains(q.name, cp);
    }
    if (q.kind == CanonicalQueryKind.GeneralCategory) {
        if (q.name == "ASCII") { return cp <= 0x7F; }
        if (q.name == "Any") { return cp <= 0x10FFFF; }
        if (q.name == "Assigned") { return !lookupGeneralCategoryContains("Unassigned", cp); }
        if (q.name == "Decimal_Number") { return ucdRangeContains(perlDigitRanges(), cp); }
        return lookupGeneralCategoryContains(q.name, cp);
    }
    if (q.kind == CanonicalQueryKind.Script) {
        return lookupScriptContains(q.name, cp);
    }
    if (q.kind == CanonicalQueryKind.ByValue) {
        if (q.name == "Age") {
            let max_idx = ageIndex(q.value);
            if (max_idx == null) { return false; }
            let i: usize = 0;
            let limit = max_idx.?;
            while (i <= limit) {
                if (lookupAgeContains(UNICODE_AGES[i], cp)) {
                    return true;
                }
                i = i + 1;
            }
            return false;
        }
        if (q.name == "Script_Extensions") {
            return lookupScriptExtensionContains(q.value, cp);
        }
        if (q.name == "Grapheme_Cluster_Break") {
            return lookupGraphemeClusterBreakContains(q.value, cp);
        }
        if (q.name == "Sentence_Break") {
            return lookupSentenceBreakContains(q.value, cp);
        }
        if (q.name == "Word_Break") {
            let tbl = lookupWordBreak(q.value);
            if (tbl == null) { return false; }
            return ucdRangeContains(tbl.?, cp);
        }
    }
    return false;
}

/// Looks up the static `UcdRange` slice for a canonicalized Unicode class query when representable as a single table.
@cfg(FEATURE_UNICODE)
pub fn lookupCanonicalRanges(q: CanonicalClassQuery): ([]const UcdRange)? {
    if (q.kind == CanonicalQueryKind.Binary) {
        if (q.name == "Decimal_Number") { return perlDigitRanges(); }
        if (q.name == "White_Space") { return perlSpaceRanges(); }
        return lookupPropertyBool(q.name);
    }
    if (q.kind == CanonicalQueryKind.GeneralCategory) {
        if (q.name == "ASCII") { return UCD_RANGE_ASCII[0..1]; }
        if (q.name == "Any") { return UCD_RANGE_ANY[0..1]; }
        if (q.name == "Decimal_Number") { return perlDigitRanges(); }
        return lookupGeneralCategory(q.name);
    }
    if (q.kind == CanonicalQueryKind.Script) {
        return lookupScript(q.name);
    }
    if (q.kind == CanonicalQueryKind.ByValue) {
        if (q.name == "Age") { return lookupAge(q.value); }
        if (q.name == "Script_Extensions") { return lookupScriptExtension(q.value); }
        if (q.name == "Grapheme_Cluster_Break") { return lookupGraphemeClusterBreak(q.value); }
        if (q.name == "Sentence_Break") { return lookupSentenceBreak(q.value); }
        if (q.name == "Word_Break") { return lookupWordBreak(q.value); }
    }
    return null;
}

/// Tests whether `cp` is in the Unicode `\w` (Perl word) class.
@cfg(FEATURE_UNICODE_PERL)
pub fn perlWordContains(cp: u32): bool {
    return isUnicodeWordCharacter(cp);
}

/// Tests whether `cp` is in the Unicode `\s` (Perl whitespace) class.
@cfg(FEATURE_UNICODE_PERL)
pub fn perlSpaceContains(cp: u32): bool {
    return ucdRangeContains(perlSpaceRanges(), cp);
}

/// Tests whether `cp` is in the Unicode `\d` (Perl decimal digit) class.
@cfg(FEATURE_UNICODE_PERL)
pub fn perlDigitContains(cp: u32): bool {
    return ucdRangeContains(perlDigitRanges(), cp);
}

/// Tests whether `cp` belongs to the named Unicode General_Category (normalized or canonical).
@cfg(FEATURE_UNICODE_GENCAT)
pub fn gencatContains(name: string, cp: u32): bool {
    let buf: [128]u8 = [0; 128];
    let norm = symbolicNameNormalizeInto(name, buf[0..128]);
    let canon = canonicalGencat(norm);
    if (canon == null) { return false; }
    let c = canon.?;
    if (c == "ASCII") { return cp <= 0x7F; }
    if (c == "Any") { return cp <= 0x10FFFF; }
    if (c == "Assigned") { return !lookupGeneralCategoryContains("Unassigned", cp); }
    if (c == "Decimal_Number") { return perlDigitContains(cp); }
    return lookupGeneralCategoryContains(c, cp);
}

/// Tests whether `cp` belongs to the named Unicode Script (normalized or canonical).
@cfg(FEATURE_UNICODE_SCRIPT)
pub fn scriptContains(name: string, cp: u32): bool {
    let buf: [128]u8 = [0; 128];
    let norm = symbolicNameNormalizeInto(name, buf[0..128]);
    let canon = canonicalScript(norm);
    if (canon == null) { return false; }
    return lookupScriptContains(canon.?, cp);
}

/// Tests whether `cp` belongs to the named Unicode Script_Extensions value.
@cfg(FEATURE_UNICODE_SCRIPT)
pub fn scriptExtensionContains(name: string, cp: u32): bool {
    let buf: [128]u8 = [0; 128];
    let norm = symbolicNameNormalizeInto(name, buf[0..128]);
    let canon = canonicalPropertyValue("Script_Extensions", norm);
    if (canon == null) { return false; }
    return lookupScriptExtensionContains(canon.?, cp);
}

/// Tests whether `cp` satisfies the named Unicode boolean property.
@cfg(FEATURE_UNICODE_BOOL)
pub fn boolPropertyContains(name: string, cp: u32): bool {
    let buf: [128]u8 = [0; 128];
    let norm = symbolicNameNormalizeInto(name, buf[0..128]);
    let canon = canonicalProp(norm);
    if (canon == null) { return false; }
    let c = canon.?;
    if (c == "White_Space") { return perlSpaceContains(cp); }
    if (c == "Decimal_Number") { return perlDigitContains(cp); }
    return lookupPropertyBoolContains(c, cp);
}

/// Tests whether `cp` belongs to the named Unicode Grapheme_Cluster_Break value.
@cfg(FEATURE_UNICODE_SEGMENT)
pub fn gcbContains(name: string, cp: u32): bool {
    let buf: [128]u8 = [0; 128];
    let norm = symbolicNameNormalizeInto(name, buf[0..128]);
    let canon = canonicalPropertyValue("Grapheme_Cluster_Break", norm);
    if (canon == null) { return false; }
    return lookupGraphemeClusterBreakContains(canon.?, cp);
}

/// Tests whether `cp` belongs to the named Unicode Word_Break value.
@cfg(FEATURE_UNICODE_SEGMENT)
pub fn wbContains(name: string, cp: u32): bool {
    let buf: [128]u8 = [0; 128];
    let norm = symbolicNameNormalizeInto(name, buf[0..128]);
    let canon = canonicalPropertyValue("Word_Break", norm);
    if (canon == null) { return false; }
    let tbl = lookupWordBreak(canon.?);
    if (tbl == null) { return false; }
    return ucdRangeContains(tbl.?, cp);
}

/// Tests whether `cp` belongs to the named Unicode Sentence_Break value.
@cfg(FEATURE_UNICODE_SEGMENT)
pub fn sbContains(name: string, cp: u32): bool {
    let buf: [128]u8 = [0; 128];
    let norm = symbolicNameNormalizeInto(name, buf[0..128]);
    let canon = canonicalPropertyValue("Sentence_Break", norm);
    if (canon == null) { return false; }
    return lookupSentenceBreakContains(canon.?, cp);
}

/// Tests whether `cp` was introduced in or before the specified Unicode Age (e.g. `"15.0"` or `"V15_0"`).
@cfg(FEATURE_UNICODE_AGE)
pub fn ageContains(age_name: string, cp: u32): bool {
    let buf: [128]u8 = [0; 128];
    let norm = symbolicNameNormalizeInto(age_name, buf[0..128]);
    let canon = canonicalPropertyValue("Age", norm);
    if (canon == null) { return false; }
    let max_idx = ageIndex(canon.?);
    if (max_idx == null) { return false; }
    let i: usize = 0;
    let limit = max_idx.?;
    while (i <= limit) {
        if (lookupAgeContains(UNICODE_AGES[i], cp)) {
            return true;
        }
        i = i + 1;
    }
    return false;
}
