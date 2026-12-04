// Source: crates.io/cssparser (https://github.com/servo/rust-cssparser)
// Migration of all 10 Rust `macro_rules!` from cssparser-0.36.0 into pure CP
// (`match_ignore_ascii_case!`, `ascii_case_insensitive_phf_map!`,
//  `_cssparser_internal_to_lowercase!`, `match_byte!`, `expect!`,
//  `impl_tocss_for_int!`, `impl_tocss_for_float!`, `size_of_test!`,
//  `JArray!`, and `define_css_keyword_enum!`).

import { Vec } from "cap:collections";
import {
    CowRcStr,
    CssBuffer,
    asciiLowerByte,
    isAsciiUppercase,
    strEq,
    strEqIgnoreAsciiCase,
} from "./cow_rc_str.cp";
import {
    ParserState,
    SourceLocation,
    SourcePosition,
    Token,
    TokenKind,
    Tokenizer,
} from "./tokenizer.cp";
import {
    BasicParseError,
    ParseError,
    Parser,
    ParserInput,
    TokenResult,
    locNewBasicUnexpectedTokenError,
} from "./parser.cp";
import {
    ToCss,
    floatF32ToCss,
    floatF64ToCss,
    intI16ToCss,
    intI32ToCss,
    intI64ToCss,
    intI8ToCss,
    intU16ToCss,
    intU32ToCss,
    intU64ToCss,
    intU8ToCss,
} from "./serializer.cp";

// ============================================================================
// Macro 1 & 3: `match_ignore_ascii_case!` & `_cssparser_internal_to_lowercase!`
// ============================================================================

/// Allocate a stack byte buffer of 64 bytes for ASCII lowercasing
/// (migrated from `_cssparser_internal_create_uninit_array`).
pub fn _cssparser_internal_create_uninit_array(): [64]u8 {
    return [0; 64];
}

/// Convert `input` to ASCII lowercase using `buffer` as temporary storage if needed.
///
/// Mirrors Rust `cssparser::_cssparser_internal_to_lowercase`.
/// If `input.len > buffer.len`, returns `null`.
/// If `input` contains no ASCII uppercase letters, returns `input` directly with zero copying.
pub fn _cssparser_internal_to_lowercase(buffer: []u8, input: string): string? {
    if (input.len > buffer.len) {
        return null;
    }
    let first_upper: usize = input.len;
    let i: usize = 0;
    while (i < input.len) {
        if (isAsciiUppercase(input[i])) {
            first_upper = i;
            break;
        }
        i += 1;
    }
    if (first_upper == input.len) {
        return input;
    }
    let j: usize = 0;
    while (j < first_upper) {
        buffer[j] = input[j];
        j += 1;
    }
    while (j < input.len) {
        buffer[j] = asciiLowerByte(input[j]);
        j += 1;
    }
    return buffer[0..input.len];
}

/// Match `input` ASCII case-insensitively against a slice of lowercase `patterns`,
/// returning the 0-based index of the first matching pattern, or `null` if none match.
///
/// Migrated from Rust `match_ignore_ascii_case!`.
pub fn matchIgnoreAsciiCase(input: string, patterns: []const string): usize? {
    let i: usize = 0;
    while (i < patterns.len) {
        if (strEqIgnoreAsciiCase(input, patterns[i])) {
            return i;
        }
        i += 1;
    }
    return null;
}

/// Compute the maximum byte length across a list of keyword patterns.
pub fn maxKeywordLen(patterns: []const string): usize {
    let max_len: usize = 0;
    let i: usize = 0;
    while (i < patterns.len) {
        if (patterns[i].len > max_len) {
            max_len = patterns[i].len;
        }
        i += 1;
    }
    return max_len;
}

// ============================================================================
// Macro 2: `ascii_case_insensitive_phf_map!`
// ============================================================================

/// A key-value entry in an `AsciiCaseInsensitiveMap`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct AsciiKeywordEntry {
    /// Lowercase ASCII keyword.
    pub key: string,
    /// Associated integer/enum tag value.
    pub value: i32,
}

/// ASCII case-insensitive static keyword lookup table.
///
/// Migrated from Rust `ascii_case_insensitive_phf_map!`.
/// Supports `get(input)`, `containsKey(input)`, `entries()`, and `len()`.
@[Copy, Clone, Debug]
pub struct AsciiCaseInsensitiveMap {
    /// Backing slice of lowercase ASCII entries.
    pub items: []const AsciiKeywordEntry,
    /// Maximum key length cached for fast length-rejection.
    pub max_key_len: usize,

    /// Construct a lookup map from a static slice of `AsciiKeywordEntry`.
    pub static fn new(items: []const AsciiKeywordEntry): AsciiCaseInsensitiveMap {
        let max_len: usize = 0;
        let i: usize = 0;
        while (i < items.len) {
            if (items[i].key.len > max_len) {
                max_len = items[i].key.len;
            }
            i += 1;
        }
        return AsciiCaseInsensitiveMap{
            items: items,
            max_key_len: max_len,
        };
    }

    /// Look up `input` ASCII case-insensitively and return its associated `i32` value, or `null`.
    pub fn get(input: string): i32? {
        if (input.len > _.max_key_len) {
            return null;
        }
        let i: usize = 0;
        while (i < _.items.len) {
            if (strEqIgnoreAsciiCase(input, _.items[i].key)) {
                return _.items[i].value;
            }
            i += 1;
        }
        return null;
    }

    /// Return `true` if `input` matches any key in the map (ASCII case-insensitive).
    pub fn containsKey(input: string): bool {
        return _.get(input) != null;
    }

    /// Return the underlying slice of all map entries.
    pub fn entries(): []const AsciiKeywordEntry {
        return _.items;
    }

    /// Return the number of entries in the map.
    pub fn len(): usize {
        return _.items.len;
    }
}

// ============================================================================
// Macro 4: `match_byte!` (256-entry comptime CSS byte classification LUT)
// ============================================================================

/// High-speed byte category used to replace `match_byte!` jump tables.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum CssByteClass: u8 {
    /// Other ASCII delimiter or punctuation byte.
    OtherAscii = 0,
    /// Horizontal whitespace: `' '` or `'\t'`.
    SpaceOrTab = 1,
    /// CSS newline byte: `'\n'`, `'\r'`, or `'\x0C'`.
    Newline = 2,
    /// ASCII decimal digit: `'0'..'9'`.
    Digit = 3,
    /// ASCII identifier letter or underscore: `'a'..'z'`, `'A'..'Z'`, `'_'`.
    IdentLetter = 4,
    /// ASCII NUL byte `'\0'`.
    Nul = 5,
    /// UTF-8 continuation byte `0x80..=0xBF`.
    Utf8Continuation = 6,
    /// UTF-8 2- or 3-byte sequence leader `0xC0..=0xEF`.
    Utf8Lead2Or3 = 7,
    /// UTF-8 4-byte sequence leader `0xF0..=0xFF`.
    Utf8Lead4 = 8,
}

fn buildCssByteClassLut(): [256]CssByteClass {
    @setEvalBranchQuota(20000);
    let lut: [256]CssByteClass = [CssByteClass.OtherAscii; 256];
    lut[0] = CssByteClass.Nul;
    lut[' ' as usize] = CssByteClass.SpaceOrTab;
    lut['\t' as usize] = CssByteClass.SpaceOrTab;
    lut['\n' as usize] = CssByteClass.Newline;
    lut['\r' as usize] = CssByteClass.Newline;
    lut[0x0C] = CssByteClass.Newline;

    let c: usize = '0' as usize;
    while (c <= '9' as usize) {
        lut[c] = CssByteClass.Digit;
        c += 1;
    }
    c = 'A' as usize;
    while (c <= 'Z' as usize) {
        lut[c] = CssByteClass.IdentLetter;
        c += 1;
    }
    c = 'a' as usize;
    while (c <= 'z' as usize) {
        lut[c] = CssByteClass.IdentLetter;
        c += 1;
    }
    lut['_' as usize] = CssByteClass.IdentLetter;

    c = 0x80;
    while (c <= 0xBF) {
        lut[c] = CssByteClass.Utf8Continuation;
        c += 1;
    }
    c = 0xC0;
    while (c <= 0xEF) {
        lut[c] = CssByteClass.Utf8Lead2Or3;
        c += 1;
    }
    c = 0xF0;
    while (c <= 0xFF) {
        lut[c] = CssByteClass.Utf8Lead4;
        c += 1;
    }
    return lut;
}

/// 256-entry comptime lookup table for O(1) CSS byte classification (migrated from `match_byte!`).
pub const CSS_BYTE_CLASS_LUT: [256]CssByteClass = buildCssByteClassLut();

/// Classify a single byte in O(1) using `CSS_BYTE_CLASS_LUT`.
pub fn classifyCssByte(b: u8): CssByteClass {
    return CSS_BYTE_CLASS_LUT[b as usize];
}

// ============================================================================
// Macro 5: `expect!` (Token expectation helper)
// ============================================================================

/// Consume the next non-whitespace token from `parser` and verify it has `expected_kind`.
///
/// Migrated from Rust `expect!` macro in `parser.rs`.
pub fn expectTokenKind(parser: *Parser, expected_kind: TokenKind): TokenResult {
    const start_loc = parser.currentSourceLocation();
    const res = parser.next();
    if (!res.is_ok) {
        return res;
    }
    if (res.ok_val.kind == expected_kind) {
        return res;
    }
    return TokenResult.err(locNewBasicUnexpectedTokenError(start_loc, res.ok_val));
}

// ============================================================================
// Macro 6 & 7: `impl_tocss_for_int!` & `impl_tocss_for_float!` wrappers
// ============================================================================

/// Serialize any signed 64-bit integer to a CSS string (migrated from `impl_tocss_for_int!`).
pub fn formatCssInt(val: i64): string {
    let buf = CssBuffer.new();
    * = intI64ToCss(val, *buf);
    return buf.asStr();
}

/// Serialize any unsigned 64-bit integer to a CSS string (migrated from `impl_tocss_for_int!`).
pub fn formatCssUint(val: u64): string {
    let buf = CssBuffer.new();
    * = intU64ToCss(val, *buf);
    return buf.asStr();
}

/// Serialize an `f32` to a CSS string (migrated from `impl_tocss_for_float!`).
pub fn formatCssF32(val: f32): string {
    let buf = CssBuffer.new();
    * = floatF32ToCss(val, *buf);
    return buf.asStr();
}

/// Serialize an `f64` to a CSS string (migrated from `impl_tocss_for_float!`).
pub fn formatCssF64(val: f64): string {
    let buf = CssBuffer.new();
    * = floatF64ToCss(val, *buf);
    return buf.asStr();
}

// ============================================================================
// Macro 8: `size_of_test!` (with @cfg platform guards)
// ============================================================================

/// Report entry describing the byte size of a core `cssparser` type.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct TypeSizeReport {
    /// Human-readable type name.
    pub type_name: string,
    /// Actual `@sizeOf(T)` in bytes.
    pub actual_size: usize,
    /// Expected maximum size budget in bytes.
    pub max_budget: usize,
    /// Whether `actual_size <= max_budget`.
    pub within_budget: bool,
}

/// Check whether `actual_size` is within `[expected_min, expected_max]`
/// (migrated from Rust `size_of_test!`).
pub fn checkSizeOf(
    type_name: string,
    actual_size: usize,
    expected_min: usize,
    expected_max: usize,
): TypeSizeReport {
    return TypeSizeReport{
        type_name: type_name,
        actual_size: actual_size,
        max_budget: expected_max,
        within_budget: actual_size >= expected_min && actual_size <= expected_max,
    };
}

/// Return the platform name string using `@cfg(...)` conditional compilation.
@cfg(os("linux"))
pub fn cssparserTargetPlatform(): string {
    return "linux";
}

/// Return the platform name string on macOS.
@cfg(os("macos"))
pub fn cssparserTargetPlatform(): string {
    return "macos";
}

/// Return the platform name string on Windows.
@cfg(os("windows"))
pub fn cssparserTargetPlatform(): string {
    return "windows";
}

/// Verify stack sizes of core `cssparser` structs (migrated from `size_of_tests.rs`).
pub fn verifyCssparserTypeSizes(): bool {
    const sp_ok = checkSizeOf("SourcePosition", @sizeOf(SourcePosition), 1, 16).within_budget;
    const sl_ok = checkSizeOf("SourceLocation", @sizeOf(SourceLocation), 1, 16).within_budget;
    const ps_ok = checkSizeOf("ParserState", @sizeOf(ParserState), 1, 64).within_budget;
    const p_ok = checkSizeOf("Parser", @sizeOf(Parser), 1, 64).within_budget;
    return sp_ok && sl_ok && ps_ok && p_ok;
}

// ============================================================================
// Macro 9: `JArray!` (JSON value representation for CSS token test suites)
// ============================================================================

/// Discriminant for `CssJsonValue` (migrated from `serde_json::Value` usage in `tests.rs`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum CssJsonKind: u8 {
    /// JSON `null`.
    Null = 0,
    /// JSON boolean (`true` / `false`).
    Bool = 1,
    /// JSON number (`f64`).
    Number = 2,
    /// JSON string.
    String = 3,
    /// JSON array of child `CssJsonValue` items.
    Array = 4,
}

/// Lightweight JSON value representation used by `JArray!` / token test serialization.
@[Clone, Debug]
pub struct CssJsonValue {
    /// JSON value kind.
    pub kind: CssJsonKind,
    /// Boolean payload when `kind == CssJsonKind.Bool`.
    pub bool_val: bool,
    /// Numeric payload when `kind == CssJsonKind.Number`.
    pub num_val: f64,
    /// String payload when `kind == CssJsonKind.String`.
    pub str_val: string,
    /// Array element payloads when `kind == CssJsonKind.Array`.
    pub arr_val: Vec<CssJsonValue>,

    /// Construct a JSON `null` value.
    pub static fn jsonNull(): CssJsonValue {
        return CssJsonValue{
            kind: CssJsonKind.Null,
            bool_val: false,
            num_val: 0.0,
            str_val: "",
            arr_val: Vec<CssJsonValue>.new(),
        };
    }

    /// Construct a JSON boolean value.
    pub static fn jsonBool(b: bool): CssJsonValue {
        return CssJsonValue{
            kind: CssJsonKind.Bool,
            bool_val: b,
            num_val: 0.0,
            str_val: "",
            arr_val: Vec<CssJsonValue>.new(),
        };
    }

    /// Construct a JSON numeric value.
    pub static fn jsonNumber(n: f64): CssJsonValue {
        return CssJsonValue{
            kind: CssJsonKind.Number,
            bool_val: false,
            num_val: n,
            str_val: "",
            arr_val: Vec<CssJsonValue>.new(),
        };
    }

    /// Construct a JSON string value.
    pub static fn jsonString(s: string): CssJsonValue {
        return CssJsonValue{
            kind: CssJsonKind.String,
            bool_val: false,
            num_val: 0.0,
            str_val: s,
            arr_val: Vec<CssJsonValue>.new(),
        };
    }

    /// Construct an empty JSON array (migrated from `JArray![]`).
    pub static fn jArrayEmpty(): CssJsonValue {
        return CssJsonValue{
            kind: CssJsonKind.Array,
            bool_val: false,
            num_val: 0.0,
            str_val: "",
            arr_val: Vec<CssJsonValue>.new(),
        };
    }

    /// Construct a 2-element JSON array `[a, b]` (migrated from `JArray![a, b]`).
    pub static fn jArray2(a: CssJsonValue, b: CssJsonValue): CssJsonValue {
        let arr = Vec<CssJsonValue>.withCapacity(2);
        arr.push(a);
        arr.push(b);
        return CssJsonValue{
            kind: CssJsonKind.Array,
            bool_val: false,
            num_val: 0.0,
            str_val: "",
            arr_val: arr,
        };
    }

    /// Construct a 3-element JSON array `[a, b, c]` (migrated from `JArray![a, b, c]`).
    pub static fn jArray3(a: CssJsonValue, b: CssJsonValue, c: CssJsonValue): CssJsonValue {
        let arr = Vec<CssJsonValue>.withCapacity(3);
        arr.push(a);
        arr.push(b);
        arr.push(c);
        return CssJsonValue{
            kind: CssJsonKind.Array,
            bool_val: false,
            num_val: 0.0,
            str_val: "",
            arr_val: arr,
        };
    }
}

/// Compare two `CssJsonValue` instances with 1e-6 relative tolerance on numbers
/// (1:1 port of `almost_equals` from `tests.rs`).
pub fn almostEqualsJson(a: CssJsonValue, b: CssJsonValue): bool {
    if (a.kind != b.kind) {
        return false;
    }
    return switch (a.kind) {
        .Null => true,
        .Bool => a.bool_val == b.bool_val,
        .String => strEq(a.str_val, b.str_val),
        .Number => {
            const diff = @abs(a.num_val - b.num_val);
            const tol = @abs(a.num_val) * 1e-6;
            return diff <= tol;
        },
        .Array => {
            if (a.arr_val.len != b.arr_val.len) {
                return false;
            }
            let i: usize = 0;
            while (i < a.arr_val.len) {
                if (!almostEqualsJson(a.arr_val.get(i), b.arr_val.get(i))) {
                    return false;
                }
                i += 1;
            }
            return true;
        },
    };
}

// ============================================================================
// Macro 10: `define_css_keyword_enum!`
// ============================================================================

/// Reference CSS keyword enum migrated from `define_css_keyword_enum!` in `tests.rs`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum UserZoom: u8 {
    /// `zoom`
    Zoom = 0,
    /// `fixed`
    Fixed = 1,

    /// Parse a `UserZoom` keyword from an identifier string (ASCII case-insensitive).
    pub static fn fromIdent(ident: string): UserZoom? {
        if (strEqIgnoreAsciiCase(ident, "zoom")) {
            return UserZoom.Zoom;
        }
        if (strEqIgnoreAsciiCase(ident, "fixed")) {
            return UserZoom.Fixed;
        }
        return null;
    }
}

/// Declarative CSS keyword entry pairing a lowercase CSS keyword with its enum discriminant
/// (CP migration of Rust `define_css_keyword_enum!`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct CssKeywordVariant {
    /// Lowercase ASCII CSS keyword string.
    pub keyword: string,
    /// Numeric enum discriminant value.
    pub tag: u32,
}

/// Match `ident` ASCII case-insensitively against a `CssKeywordVariant` table,
/// returning the matched enum discriminant tag or `null`.
pub fn parseCssKeywordEnum(ident: string, variants: []const CssKeywordVariant): u32? {
    let i: usize = 0;
    while (i < variants.len) {
        if (strEqIgnoreAsciiCase(ident, variants[i].keyword)) {
            return variants[i].tag;
        }
        i += 1;
    }
    return null;
}

/// Convert an enum discriminant tag back to its canonical lowercase CSS keyword string.
pub fn formatCssKeywordEnum(tag: u32, variants: []const CssKeywordVariant): string? {
    let i: usize = 0;
    while (i < variants.len) {
        if (variants[i].tag == tag) {
            return variants[i].keyword;
        }
        i += 1;
    }
    return null;
}
