// Copyright 2025-2026 the Parley Authors
// SPDX-License-Identifier: Apache-2.0 OR MIT
//
// 1:1 CP port of `parlance/src/{lib,tag,script,language,normalized_coord,synthesis,font,generic_family,font_family,bidi,text}.rs`.

/// Fundamental text property types.
///
/// This module is intended as a lightweight, allocation-free vocabulary layer that can be shared
/// across style systems, text layout engines, and font tooling. It focuses on small, typed
/// representations of common "leaf" concepts (weights, widths, OpenType tags, language tags, etc).

// ============================================================================
// Internal ASCII / string helper utilities
// ============================================================================

fn isAsciiWhitespace(b: u8): bool {
    return b == ' ' or b == '\t' or b == '\n' or b == '\r' or b == 0x0C;
}

fn isAsciiAlpha(b: u8): bool {
    return (b >= 'a' and b <= 'z') or (b >= 'A' and b <= 'Z');
}

fn isAsciiDigit(b: u8): bool {
    return b >= '0' and b <= '9';
}

fn isAsciiAlphanumeric(b: u8): bool {
    return isAsciiAlpha(b) or isAsciiDigit(b);
}

fn isAsciiGraphic(b: u8): bool {
    return b >= 0x21 and b <= 0x7E;
}

fn toAsciiLower(b: u8): u8 {
    if (b >= 'A' and b <= 'Z') {
        return b + 32;
    }
    return b;
}

fn toAsciiUpper(b: u8): u8 {
    if (b >= 'a' and b <= 'z') {
        return b - 32;
    }
    return b;
}

fn eqBytes(a: []const u8, b: []const u8): bool {
    return std.mem.eql(u8, a, b);
}

fn trimAscii(s: string): string {
    let start: usize = 0;
    let end: usize = s.len;
    while (start < end and isAsciiWhitespace(s[start])) {
        start += 1;
    }
    while (end > start and isAsciiWhitespace(s[end - 1])) {
        end -= 1;
    }
    return s[start..end];
}

fn trimAsciiBounds(bytes: []const u8, start_in: usize, end_in: usize): ParseByteSpan {
    let start: usize = start_in;
    let end: usize = end_in;
    while (start < end and isAsciiWhitespace(bytes[start])) {
        start += 1;
    }
    while (end > start and isAsciiWhitespace(bytes[end - 1])) {
        end -= 1;
    }
    return ParseByteSpan{ start: start, end: end };
}

fn startsWithBytes(s: string, prefix: string): bool {
    if (s.len < prefix.len) {
        return false;
    }
    return std.mem.eql(u8, s[0..prefix.len], prefix);
}

fn endsWithBytes(s: string, suffix: string): bool {
    if (s.len < suffix.len) {
        return false;
    }
    return std.mem.eql(u8, s[s.len - suffix.len .. s.len], suffix);
}

fn parseF32Strict(s: string): f32? {
    if (s.len == 0) {
        return null;
    }
    const v = std.fmt.parseFloat(f32, s) catch return null;
    if (std.math.isNan(v)) {
        return null;
    }
    return v;
}

// ============================================================================
// Shared byte span type for parse errors
// ============================================================================

/// A half-open byte range `(start, end)` within a parsed source string.
pub struct ParseByteSpan {
    /// Inclusive start byte offset.
    start: usize = 0;
    /// Exclusive end byte offset.
    end: usize = 0;

    /// Creates a new byte span.
    pub static fn new(start: usize, end: usize): ParseByteSpan {
        return ParseByteSpan{ start: start, end: end };
    }

    /// Returns `true` if two spans have identical bounds.
    pub fn eql(other: ParseByteSpan): bool {
        return _.start == other.start and _.end == other.end;
    }
}

// ============================================================================
// tag.rs: ParlanceTag, ParlanceFontFeature, ParlanceFontVariation
// ============================================================================

/// A 4-byte OpenType tag (for example `wght`, `liga`).
pub struct ParlanceTag {
    raw: [4]u8 = [0, 0, 0, 0];

    /// Creates a tag from a 4-byte array.
    pub static fn new(bytes: [4]u8): ParlanceTag {
        return ParlanceTag{ raw: bytes };
    }

    /// Creates a tag from 4 bytes.
    pub static fn fromBytes(bytes: [4]u8): ParlanceTag {
        return ParlanceTag{ raw: bytes };
    }

    /// Creates a tag from a big-endian 32-bit unsigned integer.
    pub static fn fromU32(value: u32): ParlanceTag {
        return ParlanceTag{
            raw: [
                @as(u8, @truncate((value >> 24) & 0xFF)),
                @as(u8, @truncate((value >> 16) & 0xFF)),
                @as(u8, @truncate((value >> 8) & 0xFF)),
                @as(u8, @truncate(value & 0xFF)),
            ],
        };
    }

    /// Returns this tag as 4 bytes.
    pub fn toBytes(): [4]u8 {
        return _.raw;
    }

    /// Returns this tag encoded as a big-endian `u32`.
    pub fn asU32(): u32 {
        return (@as(u32, _.raw[0]) << 24)
            | (@as(u32, _.raw[1]) << 16)
            | (@as(u32, _.raw[2]) << 8)
            | @as(u32, _.raw[3]);
    }

    /// Parses a tag from a 4-character ASCII string.
    pub static fn parse(s: string): ParlanceTag? {
        if (s.len != 4) {
            return null;
        }
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            const b = s[i];
            if (!isAsciiGraphic(b) and b != ' ') {
                return null;
            }
        }
        const raw: [4]u8 = [s[0], s[1], s[2], s[3]];
        return ParlanceTag.fromBytes(raw);
    }

    /// Returns `true` if two tags are equal.
    pub fn eql(other: ParlanceTag): bool {
        return _.asU32() == other.asU32();
    }

    /// Lexicographically compares two tags as big-endian 32-bit integers.
    pub fn order(other: ParlanceTag): i8 {
        const a = _.asU32();
        const b = other.asU32();
        if (a < b) return -1;
        if (a > b) return 1;
        return 0;
    }
}

/// Kinds of errors that can occur when parsing OpenType settings source strings.
pub enum ParseSettingsErrorKind: u8 {
    /// The source string does not conform to the supported syntax.
    InvalidSyntax,
    /// A quoted tag was invalid.
    InvalidTag,
    /// A numeric value was out of range for the target type.
    OutOfRange,
}

/// Error returned when parsing OpenType settings source strings.
pub struct ParseSettingsError {
    error_kind: ParseSettingsErrorKind = .InvalidSyntax;
    at: usize = 0;
    span: ParseByteSpan? = null;

    /// Creates a new settings parse error at the given byte offset.
    pub static fn new(error_kind: ParseSettingsErrorKind, at: usize): ParseSettingsError {
        return ParseSettingsError{
            error_kind: error_kind,
            at: at,
            span: null,
        };
    }

    /// Attaches a byte span to this error.
    pub fn withSpan(span: ParseByteSpan): ParseSettingsError {
        return ParseSettingsError{
            error_kind: _.error_kind,
            at: _.at,
            span: span,
        };
    }

    /// Returns the error kind.
    pub fn kind(): ParseSettingsErrorKind {
        return _.error_kind;
    }

    /// Returns the byte offset into the source where the error was detected.
    pub fn byteOffset(): usize {
        return _.at;
    }

    /// Returns the byte span `(start, end)` for the token associated with this error, if available.
    pub fn byteSpan(): ParseByteSpan? {
        return _.span;
    }

    /// Returns a human-readable description of this error kind.
    pub fn message(): string {
        return switch (_.error_kind) {
            .InvalidSyntax => "invalid settings syntax",
            .InvalidTag => "invalid OpenType tag",
            .OutOfRange => "value out of range",
        };
    }
}

/// OpenType font feature setting (tag + `u16` value).
pub struct ParlanceFontFeature {
    /// The OpenType tag for this setting.
    tag: ParlanceTag = ParlanceTag{};
    /// The feature value.
    value: u16 = 0;

    /// Creates a new feature setting.
    pub static fn new(tag: ParlanceTag, value: u16): ParlanceFontFeature {
        return ParlanceFontFeature{ tag: tag, value: value };
    }

    /// Returns `true` if two feature settings are equal.
    pub fn eql(other: ParlanceFontFeature): bool {
        return _.tag.eql(other.tag) and _.value == other.value;
    }

    /// Parses a comma-separated list of feature settings according to the CSS grammar.
    ///
    /// On success, yields a sequence of settings. On failure, yields a `ParseSettingsError`.
    ///
    /// Supported syntax is a comma-separated list of entries:
    /// - tags are required and must be quoted: `"liga" on` or `'liga' on`
    /// - values are optional:
    ///   - `on`/omitted => `1`
    ///   - `off` => `0`
    ///   - a numeric value is parsed as `u16`
    ///
    /// Grammar (simplified):
    /// `list := ws? entry (ws? ',' ws? entry)* (ws? ',')?`
    ///
    /// Whitespace is ignored and a trailing comma is permitted, but empty entries (such as `,,`)
    /// are rejected.
    pub static fn parseCssList(s: string): FontFeatureCssListParser {
        return FontFeatureCssListParser{
            inner: SettingsCssListParser.new(s),
        };
    }
}

/// Result of parsing a single `u16` feature value.
enum FeatureValueParseResult {
    Ok: u16,
    Err: ParseSettingsErrorKind,
}

fn parseU16FeatureValue(value_str: string): FeatureValueParseResult {
    if (value_str.len == 0 or eqBytes(value_str, "on")) {
        return FeatureValueParseResult{ Ok: 1 };
    }
    if (eqBytes(value_str, "off")) {
        return FeatureValueParseResult{ Ok: 0 };
    }
    let i: usize = 0;
    while (i < value_str.len) : (i += 1) {
        if (!isAsciiDigit(value_str[i])) {
            return FeatureValueParseResult{ Err: .InvalidSyntax };
        }
    }
    let value: u32 = 0;
    let j: usize = 0;
    while (j < value_str.len) : (j += 1) {
        const digit: u32 = @as(u32, value_str[j] - '0');
        if (value > 6553) {
            return FeatureValueParseResult{ Err: .OutOfRange };
        }
        value = value * 10 + digit;
        if (value > 65535) {
            return FeatureValueParseResult{ Err: .OutOfRange };
        }
    }
    return FeatureValueParseResult{ Ok: @as(u16, @truncate(value)) };
}

/// OpenType font variation setting (tag + `f32` value).
pub struct ParlanceFontVariation {
    /// The OpenType tag for this setting.
    tag: ParlanceTag = ParlanceTag{};
    /// The variation value.
    value: f32 = 0.0;

    /// Creates a new variation setting.
    pub static fn new(tag: ParlanceTag, value: f32): ParlanceFontVariation {
        return ParlanceFontVariation{ tag: tag, value: value };
    }

    /// Returns `true` if two variation settings are equal.
    pub fn eql(other: ParlanceFontVariation): bool {
        return _.tag.eql(other.tag) and _.value == other.value;
    }

    /// Parses a comma-separated list of variation settings according to the CSS grammar.
    ///
    /// On success, yields a sequence of settings. On failure, yields a `ParseSettingsError`.
    ///
    /// Supported syntax is a comma-separated list of entries:
    /// - tags are required and must be quoted: `"wght" 700` or `'wght' 700`
    /// - values are required and are parsed as `f32`
    ///
    /// Grammar (simplified):
    /// `list := ws? entry (ws? ',' ws? entry)* (ws? ',')?`
    ///
    /// Whitespace is ignored and a trailing comma is permitted, but empty entries (such as `,,`)
    /// are rejected.
    pub static fn parseCssList(s: string): FontVariationCssListParser {
        return FontVariationCssListParser{
            inner: SettingsCssListParser.new(s),
        };
    }
}

/// A parsed `(tag, value_str, value_at)` token from a CSS OpenType settings list.
pub struct SettingsCssToken {
    /// Parsed 4-byte OpenType tag.
    tag: ParlanceTag = ParlanceTag{};
    /// Trimmed value slice.
    value_str: string = "";
    /// Byte offset of `value_str` within the original source string.
    value_at: usize = 0;
}

/// Outcome of a single step of `SettingsCssListParser`.
pub enum SettingsCssTokenResult {
    Ok: SettingsCssToken,
    Err: ParseSettingsError,
}

/// Low-level iterator over comma-separated OpenType CSS setting entries (`"tag" value`).
pub struct SettingsCssListParser {
    source: string = "";
    pos: usize = 0;
    done: bool = false;

    /// Creates a new parser for the given CSS settings string.
    pub static fn new(source: string): SettingsCssListParser {
        return SettingsCssListParser{
            source: source,
            pos: 0,
            done: false,
        };
    }

    /// Advances to the next setting entry, returning `null` when exhausted.
    pub fn next(*_): SettingsCssTokenResult? {
        if (_.done) {
            return null;
        }
        const len = _.source.len;
        let pos = _.pos;
        while (pos < len and isAsciiWhitespace(_.source[pos])) {
            pos += 1;
        }
        if (pos < len and _.source[pos] == ',') {
            _.done = true;
            return SettingsCssTokenResult{
                Err: ParseSettingsError.new(.InvalidSyntax, pos),
            };
        }
        _.pos = pos;
        if (pos >= len) {
            _.done = true;
            return null;
        }

        const first = _.source[pos];
        let start = pos;
        let quote: u8 = 0;
        if (first == '"' or first == '\'') {
            pos += 1;
            start += 1;
            quote = first;
        } else {
            _.done = true;
            return SettingsCssTokenResult{
                Err: ParseSettingsError.new(.InvalidSyntax, pos),
            };
        }

        let tag_end_opt: usize? = null;
        while (pos < len) {
            if (_.source[pos] == quote) {
                tag_end_opt = pos;
                pos += 1;
                break;
            }
            pos += 1;
        }
        const tag_end = tag_end_opt orelse {
            _.done = true;
            const err_at = if (start > 0) start - 1 else 0;
            return SettingsCssTokenResult{
                Err: ParseSettingsError.new(.InvalidSyntax, err_at),
            };
        };
        _.pos = pos;

        const tag_str = _.source[start..tag_end];
        const tag = ParlanceTag.parse(tag_str) orelse {
            _.done = true;
            return SettingsCssTokenResult{
                Err: ParseSettingsError.new(.InvalidTag, start).withSpan(ParseByteSpan.new(start, tag_end)),
            };
        };

        while (pos < len and isAsciiWhitespace(_.source[pos])) {
            pos += 1;
        }
        start = pos;
        let value_end = start;
        while (pos < len) {
            if (_.source[pos] == ',') {
                pos += 1;
                break;
            }
            pos += 1;
            value_end += 1;
        }
        _.pos = pos;

        const trimmed = trimAsciiBounds(_.source, start, value_end);
        const value_str = _.source[trimmed.start..trimmed.end];
        return SettingsCssTokenResult{
            Ok: SettingsCssToken{
                tag: tag,
                value_str: value_str,
                value_at: trimmed.start,
            },
        };
    }
}

/// Outcome of a single step of `FontFeatureCssListParser`.
pub enum FontFeatureCssResult {
    Ok: ParlanceFontFeature,
    Err: ParseSettingsError,
}

/// Iterator over comma-separated CSS `font-feature-settings` entries.
pub struct FontFeatureCssListParser {
    inner: SettingsCssListParser = SettingsCssListParser{};

    /// Returns the next parsed `ParlanceFontFeature`, a `ParseSettingsError`, or `null` at end of input.
    pub fn next(*_): FontFeatureCssResult? {
        const tok_res = _.inner.next() orelse return null;
        return switch (tok_res) {
            .Err => |e| FontFeatureCssResult{ Err: e },
            .Ok => |tok| {
                const span = ParseByteSpan.new(tok.value_at, tok.value_at + tok.value_str.len);
                const val_res = parseU16FeatureValue(tok.value_str);
                return switch (val_res) {
                    .Ok => |v| FontFeatureCssResult{ Ok: ParlanceFontFeature.new(tok.tag, v) },
                    .Err => |k| FontFeatureCssResult{
                        Err: ParseSettingsError.new(k, tok.value_at).withSpan(span),
                    },
                };
            },
        };
    }
}

/// Outcome of a single step of `FontVariationCssListParser`.
pub enum FontVariationCssResult {
    Ok: ParlanceFontVariation,
    Err: ParseSettingsError,
}

/// Iterator over comma-separated CSS `font-variation-settings` entries.
pub struct FontVariationCssListParser {
    inner: SettingsCssListParser = SettingsCssListParser{};

    /// Returns the next parsed `ParlanceFontVariation`, a `ParseSettingsError`, or `null` at end of input.
    pub fn next(*_): FontVariationCssResult? {
        const tok_res = _.inner.next() orelse return null;
        return switch (tok_res) {
            .Err => |e| FontVariationCssResult{ Err: e },
            .Ok => |tok| {
                if (tok.value_str.len == 0) {
                    return FontVariationCssResult{
                        Err: ParseSettingsError.new(.InvalidSyntax, tok.value_at),
                    };
                }
                const span = ParseByteSpan.new(tok.value_at, tok.value_at + tok.value_str.len);
                const val = parseF32Strict(tok.value_str) orelse {
                    return FontVariationCssResult{
                        Err: ParseSettingsError.new(.InvalidSyntax, tok.value_at).withSpan(span),
                    };
                };
                return FontVariationCssResult{ Ok: ParlanceFontVariation.new(tok.tag, val) };
            },
        };
    }
}

// ============================================================================
// script.rs: ParlanceScript & ParseScriptError
// ============================================================================

/// An error returned from parsing a `ParlanceScript`.
pub enum ParseScriptError: u8 {
    /// The input was not exactly four bytes.
    InvalidLength,
    /// The input contained non-ASCII alphabetic bytes.
    InvalidBytes,

    /// Returns a human-readable description of this error.
    pub fn message(): string {
        return switch (_) {
            .InvalidLength => "invalid script length",
            .InvalidBytes => "invalid script bytes",
        };
    }
}

/// Result of parsing a `ParlanceScript`.
pub enum ParseScriptResult {
    Ok: ParlanceScript,
    Err: ParseScriptError,
}

/// An ISO 15924 script identifier (four ASCII letters).
///
/// This type stores the canonical `Titlecase` form (e.g. `Latn`, `Cyrl`).
pub struct ParlanceScript {
    raw: [4]u8 = ['Z', 'z', 'z', 'z'];

    /// The "unknown" script (`Zzzz`).
    pub const UNKNOWN: ParlanceScript = ParlanceScript.fromBytes(['Z', 'z', 'z', 'z']);
    /// The "common" script (`Zyyy`).
    pub const COMMON: ParlanceScript = ParlanceScript.fromBytes(['Z', 'y', 'y', 'y']);
    /// The "inherited" script (`Zinh`).
    pub const INHERITED: ParlanceScript = ParlanceScript.fromBytes(['Z', 'i', 'n', 'h']);

    /// Common ISO 15924 script tag constants.
    pub const LATIN: ParlanceScript = ParlanceScript.fromBytes(['L', 'a', 't', 'n']);
    pub const ARABIC: ParlanceScript = ParlanceScript.fromBytes(['A', 'r', 'a', 'b']);
    pub const HEBREW: ParlanceScript = ParlanceScript.fromBytes(['H', 'e', 'b', 'r']);
    pub const SYRIAC: ParlanceScript = ParlanceScript.fromBytes(['S', 'y', 'r', 'c']);
    pub const THAANA: ParlanceScript = ParlanceScript.fromBytes(['T', 'h', 'a', 'a']);
    pub const NKO: ParlanceScript = ParlanceScript.fromBytes(['N', 'k', 'o', 'o']);
    pub const MANDAIC: ParlanceScript = ParlanceScript.fromBytes(['M', 'a', 'n', 'd']);
    pub const ROHINGYA: ParlanceScript = ParlanceScript.fromBytes(['R', 'o', 'h', 'g']);
    pub const ADLAM: ParlanceScript = ParlanceScript.fromBytes(['A', 'd', 'l', 'm']);
    pub const MONGOLIAN: ParlanceScript = ParlanceScript.fromBytes(['M', 'o', 'n', 'g']);
    pub const PHAGS_PA: ParlanceScript = ParlanceScript.fromBytes(['P', 'h', 'a', 'g']);
    pub const CYRILLIC: ParlanceScript = ParlanceScript.fromBytes(['C', 'y', 'r', 'l']);
    pub const GREEK: ParlanceScript = ParlanceScript.fromBytes(['G', 'r', 'e', 'k']);
    pub const HAN: ParlanceScript = ParlanceScript.fromBytes(['H', 'a', 'n', 'i']);
    pub const HAN_SIMPLIFIED: ParlanceScript = ParlanceScript.fromBytes(['H', 'a', 'n', 's']);
    pub const HAN_TRADITIONAL: ParlanceScript = ParlanceScript.fromBytes(['H', 'a', 'n', 't']);
    pub const HIRAGANA: ParlanceScript = ParlanceScript.fromBytes(['H', 'i', 'r', 'a']);
    pub const KATAKANA: ParlanceScript = ParlanceScript.fromBytes(['K', 'a', 'n', 'a']);
    pub const HANGUL: ParlanceScript = ParlanceScript.fromBytes(['H', 'a', 'n', 'g']);
    pub const BOPOMOFO: ParlanceScript = ParlanceScript.fromBytes(['B', 'o', 'p', 'o']);
    pub const DEVANAGARI: ParlanceScript = ParlanceScript.fromBytes(['D', 'e', 'v', 'a']);
    pub const BENGALI: ParlanceScript = ParlanceScript.fromBytes(['B', 'e', 'n', 'g']);
    pub const GURMUKHI: ParlanceScript = ParlanceScript.fromBytes(['G', 'u', 'r', 'u']);
    pub const GUJARATI: ParlanceScript = ParlanceScript.fromBytes(['G', 'u', 'j', 'r']);
    pub const TAMIL: ParlanceScript = ParlanceScript.fromBytes(['T', 'a', 'm', 'l']);
    pub const TELUGU: ParlanceScript = ParlanceScript.fromBytes(['T', 'e', 'l', 'u']);
    pub const KANNADA: ParlanceScript = ParlanceScript.fromBytes(['K', 'n', 'd', 'a']);
    pub const MALAYALAM: ParlanceScript = ParlanceScript.fromBytes(['M', 'l', 'y', 'm']);
    pub const SINHALA: ParlanceScript = ParlanceScript.fromBytes(['S', 'i', 'n', 'h']);
    pub const THAI: ParlanceScript = ParlanceScript.fromBytes(['T', 'h', 'a', 'i']);
    pub const LAO: ParlanceScript = ParlanceScript.fromBytes(['L', 'a', 'o', 'o']);
    pub const TIBETAN: ParlanceScript = ParlanceScript.fromBytes(['T', 'i', 'b', 't']);
    pub const MYANMAR: ParlanceScript = ParlanceScript.fromBytes(['M', 'y', 'm', 'r']);
    pub const KHMER: ParlanceScript = ParlanceScript.fromBytes(['K', 'h', 'm', 'r']);
    pub const GEORGIAN: ParlanceScript = ParlanceScript.fromBytes(['G', 'e', 'o', 'r']);
    pub const ARMENIAN: ParlanceScript = ParlanceScript.fromBytes(['A', 'r', 'm', 'n']);
    pub const ETHIOPIC: ParlanceScript = ParlanceScript.fromBytes(['E', 't', 'h', 'i']);
    pub const CHEROKEE: ParlanceScript = ParlanceScript.fromBytes(['C', 'h', 'e', 'r']);

    /// Creates a `ParlanceScript` from raw ISO 15924 bytes.
    ///
    /// The input must be four ASCII bytes in canonical form. This function does not validate.
    pub static fn fromBytes(raw: [4]u8): ParlanceScript {
        return ParlanceScript{ raw: raw };
    }

    /// Converts an OpenType `ParlanceTag` into a `ParlanceScript` (normalizing to Titlecase if ASCII letters).
    pub static fn fromTag(tag: ParlanceTag): ParseScriptResult {
        const b = tag.toBytes();
        return ParlanceScript.parse(b[0..4]);
    }

    /// Converts this `ParlanceScript` into a 4-byte OpenType `ParlanceTag`.
    pub fn toTag(): ParlanceTag {
        return ParlanceTag.fromBytes(_.raw);
    }

    /// Returns the raw ISO 15924 bytes.
    pub fn toBytes(): [4]u8 {
        return _.raw;
    }

    /// Returns the canonical string form (e.g. `Latn`).
    pub fn asStr(): string {
        return _.raw[0..4];
    }

    /// Returns `true` if two script identifiers are identical.
    pub fn eql(other: ParlanceScript): bool {
        return eqBytes(_.raw[0..4], other.raw[0..4]);
    }

    /// Parses an ISO 15924 script identifier.
    ///
    /// Parsing is case-insensitive; output is normalized to `Titlecase` (e.g. `LATN` -> `Latn`).
    pub static fn parse(s: string): ParseScriptResult {
        if (s.len != 4) {
            return ParseScriptResult{ Err: .InvalidLength };
        }
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if (!isAsciiAlpha(s[i])) {
                return ParseScriptResult{ Err: .InvalidBytes };
            }
        }
        return ParseScriptResult{
            Ok: ParlanceScript{
                raw: [
                    toAsciiUpper(s[0]),
                    toAsciiLower(s[1]),
                    toAsciiLower(s[2]),
                    toAsciiLower(s[3]),
                ],
            },
        };
    }

    /// Whether this is a cursive script according to CSS Text 3 Appendix D.
    ///
    /// As per that specification, "these scripts do not admit gaps between their letters for either
    /// justification or letter-spacing."
    ///
    /// Script identifiers from UAX #31: `Arab`, `Rohg`, `Mand`, `Mong`, `Nkoo`, `Phag`, `Syrc`.
    pub fn isCursive(): bool {
        const s = _.raw[0..4];
        return eqBytes(s, "Arab")
            or eqBytes(s, "Rohg")
            or eqBytes(s, "Mand")
            or eqBytes(s, "Mong")
            or eqBytes(s, "Nkoo")
            or eqBytes(s, "Phag")
            or eqBytes(s, "Syrc");
    }

    /// Whether this script uses cursive joining behavior (alias for `isCursive`).
    pub fn isJoined(): bool {
        return _.isCursive();
    }

    /// Whether this script is predominantly right-to-left (RTL).
    pub fn isRtl(): bool {
        const s = _.raw[0..4];
        return eqBytes(s, "Arab")
            or eqBytes(s, "Hebr")
            or eqBytes(s, "Syrc")
            or eqBytes(s, "Thaa")
            or eqBytes(s, "Nkoo")
            or eqBytes(s, "Mand")
            or eqBytes(s, "Rohg")
            or eqBytes(s, "Adlm")
            or eqBytes(s, "Samr")
            or eqBytes(s, "Mend")
            or eqBytes(s, "Yezi")
            or eqBytes(s, "Armi")
            or eqBytes(s, "Phnx")
            or eqBytes(s, "Khar")
            or eqBytes(s, "Sogd")
            or eqBytes(s, "Orkh");
    }

    /// Whether this script traditionally supports vertical writing modes.
    pub fn isVertical(): bool {
        const s = _.raw[0..4];
        return eqBytes(s, "Mong")
            or eqBytes(s, "Phag")
            or eqBytes(s, "Hani")
            or eqBytes(s, "Hans")
            or eqBytes(s, "Hant")
            or eqBytes(s, "Hira")
            or eqBytes(s, "Kana")
            or eqBytes(s, "Hang")
            or eqBytes(s, "Bopo");
    }
}

// ============================================================================
// language.rs: ParlanceLanguage & ParseLanguageError
// ============================================================================

/// An error returned when parsing a `ParlanceLanguage` fails.
pub enum ParseLanguageError: u8 {
    /// The input did not contain a valid primary language subtag.
    InvalidLanguage,
    /// The script subtag was malformed or appeared in an invalid position.
    InvalidScript,
    /// The region subtag was malformed or appeared in an invalid position.
    InvalidRegion,
    /// The tag contained an invalid or unsupported subtag sequence.
    InvalidSubtag,

    /// Returns a human-readable description of this error.
    pub fn message(): string {
        return switch (_) {
            .InvalidLanguage => "invalid primary language subtag",
            .InvalidScript => "invalid script subtag",
            .InvalidRegion => "invalid region subtag",
            .InvalidSubtag => "invalid language subtag sequence",
        };
    }
}

/// Pair of parsed `ParlanceLanguage` and unconsumed trailing remainder slice.
pub struct ParlanceLanguagePrefix {
    /// Canonicalized `language[-Script][-REGION]` prefix.
    lang: ParlanceLanguage = ParlanceLanguage.UND;
    /// Unconsumed remainder starting at the first unconsumed subtag (without leading `-`/`_`).
    rest: string = "";
}

/// Result of parsing a `ParlanceLanguage`.
pub enum ParseLanguageResult {
    Ok: ParlanceLanguage,
    Err: ParseLanguageError,
}

/// Result of parsing a `ParlanceLanguage` prefix.
pub enum ParseLanguagePrefixResult {
    Ok: ParlanceLanguagePrefix,
    Err: ParseLanguageError,
}

/// A compact, zero-allocation language tag.
///
/// Parses the `language [-script] [-region]` prefix of a BCP 47 language tag.
///
/// This type captures only the `language` + optional `script` + optional `region` subtags from a
/// BCP 47 language tag. Parsing is case-insensitive; output is normalized to:
/// - language: 2-3 lowercase letters (e.g. `EN` -> `en`)
/// - script: 4 titlecase letters (e.g. `LATN` -> `Latn`)
/// - region: 2 uppercase letters or 3 digits (e.g. `us` -> `US`, `419` -> `419`)
///
/// Trailing subtags (variants, extensions, private use) are validated for basic structural
/// conformance but discarded. Extended language subtags (`extlang`) are not supported and will
/// error.
pub struct ParlanceLanguage {
    bytes: [12]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    len: u8 = 0;
    language_len: u8 = 0;
    script_len: u8 = 0;
    region_len: u8 = 0;

    /// The maximum length of the canonical `language[-Script][-REGION]` form.
    pub const MAX_LEN: usize = 12;

    /// The "undefined" language (`und`).
    pub const UND: ParlanceLanguage = ParlanceLanguage{
        bytes: ['u', 'n', 'd', 0, 0, 0, 0, 0, 0, 0, 0, 0],
        len: 3,
        language_len: 3,
        script_len: 0,
        region_len: 0,
    };

    /// Parses a language tag, keeping only language/script/region.
    pub static fn parse(s: string): ParseLanguageResult {
        const pref = parseLanguagePrefixInternal(s);
        return switch (pref) {
            .Err => |e| ParseLanguageResult{ Err: e },
            .Ok => |p| {
                const rem_err = validateLanguageRemainder(p.rest);
                if (e := rem_err) {
                    return ParseLanguageResult{ Err: e };
                }
                return ParseLanguageResult{ Ok: p.lang };
            },
        };
    }

    /// Parses the `language[-Script][-REGION]` prefix of a tag, returning the remainder.
    ///
    /// The remainder starts at the first unconsumed subtag (without a leading `-`/`_`). This can
    /// be used to inspect or process variants, extensions, or private-use subtags without forcing
    /// this type to model them.
    pub static fn parsePrefix(s: string): ParseLanguagePrefixResult {
        const pref = parseLanguagePrefixInternal(s);
        return switch (pref) {
            .Err => |e| ParseLanguagePrefixResult{ Err: e },
            .Ok => |p| {
                let start: usize = 0;
                while (start < p.rest.len and (p.rest[start] == '-' or p.rest[start] == '_')) {
                    start += 1;
                }
                return ParseLanguagePrefixResult{
                    Ok: ParlanceLanguagePrefix{
                        lang: p.lang,
                        rest: p.rest[start..p.rest.len],
                    },
                };
            },
        };
    }

    /// Returns the canonical string form (`language[-Script][-REGION]`).
    pub fn asStr(): string {
        return _.bytes[0..@as(usize, _.len)];
    }

    /// Returns the primary language subtag (lowercase).
    pub fn language(): string {
        return _.bytes[0..@as(usize, _.language_len)];
    }

    /// Returns the script subtag (titlecase), if present.
    pub fn script(): string? {
        if (_.script_len == 0) {
            return null;
        }
        const start: usize = @as(usize, _.language_len) + 1;
        const end: usize = start + @as(usize, _.script_len);
        return _.bytes[start..end];
    }

    /// Returns the region subtag (uppercase or digits), if present.
    pub fn region(): string? {
        if (_.region_len == 0) {
            return null;
        }
        let start: usize = @as(usize, _.language_len);
        if (_.script_len != 0) {
            start += 1 + @as(usize, _.script_len);
        }
        start += 1;
        const end: usize = start + @as(usize, _.region_len);
        return _.bytes[start..end];
    }

    /// Infers the likely `ParlanceScript` from an explicit script subtag or common primary language/region.
    pub fn inferredScript(): ParlanceScript {
        if (sc := _.script()) {
            const parsed = ParlanceScript.parse(sc);
            switch (parsed) {
                .Ok => |s| return s,
                .Err => {},
            }
        }
        const lang = _.language();
        if (eqBytes(lang, "zh")) {
            if (reg := _.region()) {
                if (eqBytes(reg, "TW") or eqBytes(reg, "HK") or eqBytes(reg, "MO")) {
                    return ParlanceScript.HAN_TRADITIONAL;
                }
            }
            return ParlanceScript.HAN_SIMPLIFIED;
        }
        if (eqBytes(lang, "ja")) return ParlanceScript.HIRAGANA;
        if (eqBytes(lang, "ko")) return ParlanceScript.HANGUL;
        if (eqBytes(lang, "ar") or eqBytes(lang, "fa") or eqBytes(lang, "ur")) return ParlanceScript.ARABIC;
        if (eqBytes(lang, "he") or eqBytes(lang, "iw") or eqBytes(lang, "yi")) return ParlanceScript.HEBREW;
        if (eqBytes(lang, "ru") or eqBytes(lang, "uk") or eqBytes(lang, "bg") or eqBytes(lang, "be") or eqBytes(lang, "mk")) return ParlanceScript.CYRILLIC;
        if (eqBytes(lang, "el")) return ParlanceScript.GREEK;
        if (eqBytes(lang, "hi") or eqBytes(lang, "mr") or eqBytes(lang, "ne") or eqBytes(lang, "sa")) return ParlanceScript.DEVANAGARI;
        if (eqBytes(lang, "bn")) return ParlanceScript.BENGALI;
        if (eqBytes(lang, "pa")) return ParlanceScript.GURMUKHI;
        if (eqBytes(lang, "gu")) return ParlanceScript.GUJARATI;
        if (eqBytes(lang, "ta")) return ParlanceScript.TAMIL;
        if (eqBytes(lang, "te")) return ParlanceScript.TELUGU;
        if (eqBytes(lang, "kn")) return ParlanceScript.KANNADA;
        if (eqBytes(lang, "ml")) return ParlanceScript.MALAYALAM;
        if (eqBytes(lang, "si")) return ParlanceScript.SINHALA;
        if (eqBytes(lang, "th")) return ParlanceScript.THAI;
        if (eqBytes(lang, "lo")) return ParlanceScript.LAO;
        if (eqBytes(lang, "bo")) return ParlanceScript.TIBETAN;
        if (eqBytes(lang, "my")) return ParlanceScript.MYANMAR;
        if (eqBytes(lang, "km")) return ParlanceScript.KHMER;
        if (eqBytes(lang, "ka")) return ParlanceScript.GEORGIAN;
        if (eqBytes(lang, "hy")) return ParlanceScript.ARMENIAN;
        if (eqBytes(lang, "am") or eqBytes(lang, "ti")) return ParlanceScript.ETHIOPIC;
        if (eqBytes(lang, "mn")) return ParlanceScript.MONGOLIAN;
        if (eqBytes(lang, "dv")) return ParlanceScript.THAANA;
        if (eqBytes(lang, "und")) return ParlanceScript.UNKNOWN;
        return ParlanceScript.LATIN;
    }

    /// Returns `true` if two canonicalized language tags are identical.
    pub fn eql(other: ParlanceLanguage): bool {
        return _.len == other.len
            and _.language_len == other.language_len
            and _.script_len == other.script_len
            and _.region_len == other.region_len
            and eqBytes(_.asStr(), other.asStr());
    }
}

fn nextLanguagePartBounds(s: string, pos: *usize): ParseByteSpan? {
    while (pos.* < s.len and (s[pos.*] == '-' or s[pos.*] == '_')) {
        pos.* += 1;
    }
    if (pos.* >= s.len) {
        return null;
    }
    const start = pos.*;
    while (pos.* < s.len and s[pos.*] != '-' and s[pos.*] != '_') {
        pos.* += 1;
    }
    return ParseByteSpan.new(start, pos.*);
}

fn allAsciiAlpha(bytes: []const u8): bool {
    let i: usize = 0;
    while (i < bytes.len) : (i += 1) {
        if (!isAsciiAlpha(bytes[i])) return false;
    }
    return true;
}

fn allAsciiDigit(bytes: []const u8): bool {
    let i: usize = 0;
    while (i < bytes.len) : (i += 1) {
        if (!isAsciiDigit(bytes[i])) return false;
    }
    return true;
}

fn allAsciiAlnum(bytes: []const u8): bool {
    let i: usize = 0;
    while (i < bytes.len) : (i += 1) {
        if (!isAsciiAlphanumeric(bytes[i])) return false;
    }
    return true;
}

fn isBcp47Variant(bytes: []const u8): bool {
    // BCP 47 variant: 5-8 alphanum or 4 alphanum starting with a digit.
    if (bytes.len == 4) {
        return isAsciiDigit(bytes[0]) and allAsciiAlnum(bytes);
    }
    if (bytes.len >= 5 and bytes.len <= 8) {
        return allAsciiAlnum(bytes);
    }
    return false;
}

fn parseLanguagePrefixInternal(s: string): ParseLanguagePrefixResult {
    let pos: usize = 0;
    const lang_span = nextLanguagePartBounds(s, &pos) orelse {
        return ParseLanguagePrefixResult{ Err: .InvalidLanguage };
    };
    const lang_bytes = s[lang_span.start..lang_span.end];
    if (lang_bytes.len < 2 or lang_bytes.len > 3 or !allAsciiAlpha(lang_bytes)) {
        return ParseLanguagePrefixResult{ Err: .InvalidLanguage };
    }

    let out = ParlanceLanguage{
        bytes: [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
        len: 0,
        language_len: @as(u8, @truncate(lang_bytes.len)),
        script_len: 0,
        region_len: 0,
    };

    // language: lower
    let i: usize = 0;
    while (i < lang_bytes.len) : (i += 1) {
        out.bytes[i] = toAsciiLower(lang_bytes[i]);
    }
    out.len = out.language_len;

    // optional script or region
    const second_span = nextLanguagePartBounds(s, &pos) orelse {
        return ParseLanguagePrefixResult{
            Ok: ParlanceLanguagePrefix{ lang: out, rest: "" },
        };
    };
    const b2 = s[second_span.start..second_span.end];
    if (b2.len == 4) {
        if (!allAsciiAlpha(b2)) {
            if (isBcp47Variant(b2)) {
                return ParseLanguagePrefixResult{
                    Ok: ParlanceLanguagePrefix{ lang: out, rest: s[second_span.start..s.len] },
                };
            }
            return ParseLanguagePrefixResult{ Err: .InvalidScript };
        }
        out.bytes[@as(usize, out.len)] = '-';
        out.len += 1;
        out.script_len = 4;
        out.bytes[@as(usize, out.len)] = toAsciiUpper(b2[0]);
        out.bytes[@as(usize, out.len) + 1] = toAsciiLower(b2[1]);
        out.bytes[@as(usize, out.len) + 2] = toAsciiLower(b2[2]);
        out.bytes[@as(usize, out.len) + 3] = toAsciiLower(b2[3]);
        out.len += 4;
    } else if (b2.len == 2 or b2.len == 3) {
        const is_alpha2 = b2.len == 2 and allAsciiAlpha(b2);
        const is_digit3 = b2.len == 3 and allAsciiDigit(b2);
        if (!(is_alpha2 or is_digit3)) {
            return ParseLanguagePrefixResult{ Err: .InvalidRegion };
        }
        out.bytes[@as(usize, out.len)] = '-';
        out.len += 1;
        out.region_len = @as(u8, @truncate(b2.len));
        if (is_alpha2) {
            out.bytes[@as(usize, out.len)] = toAsciiUpper(b2[0]);
            out.bytes[@as(usize, out.len) + 1] = toAsciiUpper(b2[1]);
        } else {
            out.bytes[@as(usize, out.len)] = b2[0];
            out.bytes[@as(usize, out.len) + 1] = b2[1];
            out.bytes[@as(usize, out.len) + 2] = b2[2];
        }
        out.len += out.region_len;
    } else {
        return ParseLanguagePrefixResult{
            Ok: ParlanceLanguagePrefix{ lang: out, rest: s[second_span.start..s.len] },
        };
    }

    // optional region (if not already set)
    if (out.region_len != 0) {
        return ParseLanguagePrefixResult{
            Ok: ParlanceLanguagePrefix{ lang: out, rest: s[pos..s.len] },
        };
    }
    const third_span = nextLanguagePartBounds(s, &pos) orelse {
        return ParseLanguagePrefixResult{
            Ok: ParlanceLanguagePrefix{ lang: out, rest: "" },
        };
    };
    const b3 = s[third_span.start..third_span.end];
    if (b3.len == 2 or b3.len == 3) {
        const is_alpha2 = b3.len == 2 and allAsciiAlpha(b3);
        const is_digit3 = b3.len == 3 and allAsciiDigit(b3);
        if (!(is_alpha2 or is_digit3)) {
            return ParseLanguagePrefixResult{ Err: .InvalidRegion };
        }
        out.bytes[@as(usize, out.len)] = '-';
        out.len += 1;
        out.region_len = @as(u8, @truncate(b3.len));
        if (is_alpha2) {
            out.bytes[@as(usize, out.len)] = toAsciiUpper(b3[0]);
            out.bytes[@as(usize, out.len) + 1] = toAsciiUpper(b3[1]);
        } else {
            out.bytes[@as(usize, out.len)] = b3[0];
            out.bytes[@as(usize, out.len) + 1] = b3[1];
            out.bytes[@as(usize, out.len) + 2] = b3[2];
        }
        out.len += out.region_len;
        return ParseLanguagePrefixResult{
            Ok: ParlanceLanguagePrefix{ lang: out, rest: s[pos..s.len] },
        };
    }
    return ParseLanguagePrefixResult{
        Ok: ParlanceLanguagePrefix{ lang: out, rest: s[third_span.start..s.len] },
    };
}

enum RemainderState: u8 {
    Base,
    Extension,
    Private,
}

fn validateLanguageRemainder(rest: string): ParseLanguageError? {
    let state: RemainderState = .Base;
    let needs_payload = false;
    let pos: usize = 0;

    while (true) {
        const span = nextLanguagePartBounds(rest, &pos) orelse break;
        const bytes = rest[span.start..span.end];

        switch (state) {
            .Base => {
                if (isBcp47Variant(bytes)) {
                    continue;
                }
                if (bytes.len == 1 and isAsciiAlphanumeric(bytes[0])) {
                    state = if (bytes[0] == 'x' or bytes[0] == 'X') .Private else .Extension;
                    needs_payload = true;
                    continue;
                }
                if (bytes.len == 4 and allAsciiAlpha(bytes)) {
                    return .InvalidScript;
                }
                if (bytes.len == 2 and allAsciiAlpha(bytes)) {
                    return .InvalidRegion;
                }
                if (bytes.len == 3 and allAsciiDigit(bytes)) {
                    return .InvalidRegion;
                }
                return .InvalidSubtag;
            },
            .Extension => {
                if (bytes.len == 1 and isAsciiAlphanumeric(bytes[0])) {
                    if (needs_payload) {
                        return .InvalidSubtag;
                    }
                    state = if (bytes[0] == 'x' or bytes[0] == 'X') .Private else .Extension;
                    needs_payload = true;
                    continue;
                }
                if (bytes.len >= 2 and bytes.len <= 8 and allAsciiAlnum(bytes)) {
                    needs_payload = false;
                    continue;
                }
                return .InvalidSubtag;
            },
            .Private => {
                if (bytes.len >= 1 and bytes.len <= 8 and allAsciiAlnum(bytes)) {
                    needs_payload = false;
                    continue;
                }
                return .InvalidSubtag;
            },
        }
    }

    if (needs_payload) {
        return .InvalidSubtag;
    }
    return null;
}

// ============================================================================
// normalized_coord.rs: NormalizedCoord (F2Dot14)
// ============================================================================

/// A normalized font coordinate.
///
/// This is a 16-bit fixed-point number with a 14-bit fractional part (F2Dot14). For font
/// coordinates, its useful values are in the range `-1.0..=1.0`.
pub struct NormalizedCoord {
    raw: i16 = 0;

    /// Create a fixed-point value from the bit representation.
    ///
    /// The `i16` is interpreted as `bits / 16384`.
    pub static fn fromBits(bits: i16): NormalizedCoord {
        return NormalizedCoord{ raw: bits };
    }

    /// Encode a floating-point coordinate in `-2.0..2.0` into F2Dot14 fixed-point representation.
    pub static fn fromF32(value: f32): NormalizedCoord {
        const clamped = if (value < -2.0) -2.0 else if (value > 1.99993896484375) 1.99993896484375 else value;
        const scaled = clamped * 16384.0;
        const rounded = if (scaled >= 0.0) scaled + 0.5 else scaled - 0.5;
        return NormalizedCoord{ raw: @as(i16, @intFromFloat(rounded)) };
    }

    /// Returns the raw F2Dot14 bit representation (`bits / 16384`).
    pub fn toBits(): i16 {
        return _.raw;
    }

    /// The value of the normalized coordinate, represented as a floating-point number.
    ///
    /// This will usually be in the inclusive range `-1.0..=1.0`, and is guaranteed to be in the
    /// half-open range `-2.0..2.0`.
    pub fn toF32(): f32 {
        return @as(f32, @floatFromInt(_.raw)) / 16384.0;
    }

    /// Returns `true` if two normalized coordinates are equal.
    pub fn eql(other: NormalizedCoord): bool {
        return _.raw == other.raw;
    }
}

// ============================================================================
// synthesis.rs: ParlanceSynthesis
// ============================================================================

/// Iterator yielding up to three variation settings (`wdth`, `wght`, `ital`/`slnt`) from a `ParlanceSynthesis`.
pub struct SynthesisVariationsIter {
    items: [3]ParlanceFontVariation = [
        ParlanceFontVariation{},
        ParlanceFontVariation{},
        ParlanceFontVariation{},
    ];
    len: u8 = 0;
    index: u8 = 0;

    /// Returns the next variation setting, or `null` when exhausted.
    pub fn next(*_): ParlanceFontVariation? {
        if (_.index >= _.len) {
            return null;
        }
        const item = _.items[@as(usize, _.index)];
        _.index += 1;
        return item;
    }

    /// Returns the slice of all variation settings in this iterator.
    pub fn slice(): []const ParlanceFontVariation {
        return _.items[0..@as(usize, _.len)];
    }
}

/// Suggestions for synthesizing a set of font attributes for a given font.
///
/// When the font selected for some requested attributes (width, weight and style) does not match
/// those attributes exactly, this describes how to make up the difference: variation settings to
/// apply to a variable font, and whether to apply a faux bold or a faux italic/oblique skew.
///
/// This is not a general-purpose container for font variation settings. It holds at most three:
/// one each for width, weight and style.
pub struct ParlanceSynthesis {
    flags: u8 = 0;
    /// The value for the `wdth` axis, if `HAS_WIDTH` is set.
    width: f32 = 0.0;
    /// The value for the `wght` axis, if `HAS_WEIGHT` is set.
    weight: f32 = 0.0;
    /// The value for the `slnt` axis, if `HAS_SLANT` is set.
    slant: f32 = 0.0;
    /// Skew angle in degrees for a faux italic/oblique.
    skew_deg: i8 = 0;

    const HAS_WIDTH: u8 = 1 << 0;
    const HAS_WEIGHT: u8 = 1 << 1;
    /// The `ital` axis is set to `1`. Mutually exclusive with `HAS_SLANT`.
    const HAS_ITALIC: u8 = 1 << 2;
    const HAS_SLANT: u8 = 1 << 3;
    const EMBOLDEN: u8 = 1 << 4;
    /// The flags of all variation settings.
    const VARIATIONS: u8 = HAS_WIDTH | HAS_WEIGHT | HAS_ITALIC | HAS_SLANT;

    /// Returns an empty `ParlanceSynthesis` with no variations, embolden, or skew.
    pub static fn default(): ParlanceSynthesis {
        return ParlanceSynthesis{};
    }

    fn has(flag: u8): bool {
        return (_.flags & flag) != 0;
    }

    /// Sets the value to apply to the font's width (`wdth`) variation axis.
    pub fn withWidth(width: f32): ParlanceSynthesis {
        let out = ParlanceSynthesis{
            flags: _.flags,
            skew_deg: _.skew_deg,
            width: _.width,
            weight: _.weight,
            slant: _.slant,
        };
        out.width = width;
        out.flags |= HAS_WIDTH;
        return out;
    }

    /// Sets the value to apply to the font's weight (`wght`) variation axis.
    pub fn withWeight(weight: f32): ParlanceSynthesis {
        let out = ParlanceSynthesis{
            flags: _.flags,
            skew_deg: _.skew_deg,
            width: _.width,
            weight: _.weight,
            slant: _.slant,
        };
        out.weight = weight;
        out.flags |= HAS_WEIGHT;
        return out;
    }

    /// Sets the font's italic (`ital`) variation axis to `1`.
    ///
    /// Italic and slant are alternative ways to synthesize a style, so this replaces a setting
    /// made by `withSlant`.
    pub fn withItalic(): ParlanceSynthesis {
        let out = ParlanceSynthesis{
            flags: _.flags,
            skew_deg: _.skew_deg,
            width: _.width,
            weight: _.weight,
            slant: _.slant,
        };
        out.slant = 0.0;
        out.flags = (out.flags & ~HAS_SLANT) | HAS_ITALIC;
        return out;
    }

    /// Sets the value to apply to the font's slant (`slnt`) variation axis.
    ///
    /// Italic and slant are alternative ways to synthesize a style, so this replaces a setting
    /// made by `withItalic`.
    pub fn withSlant(slant: f32): ParlanceSynthesis {
        let out = ParlanceSynthesis{
            flags: _.flags,
            skew_deg: _.skew_deg,
            width: _.width,
            weight: _.weight,
            slant: _.slant,
        };
        out.slant = slant;
        out.flags = (out.flags & ~HAS_ITALIC) | HAS_SLANT;
        return out;
    }

    /// Sets whether faux bold should be applied when rendering.
    pub fn withEmbolden(embolden_flag: bool): ParlanceSynthesis {
        let out = ParlanceSynthesis{
            flags: _.flags,
            skew_deg: _.skew_deg,
            width: _.width,
            weight: _.weight,
            slant: _.slant,
        };
        if (embolden_flag) {
            out.flags |= EMBOLDEN;
        } else {
            out.flags &= ~EMBOLDEN;
        }
        return out;
    }

    /// Sets the skew angle in degrees for a faux italic/oblique.
    ///
    /// Positive angles skew glyphs clockwise from upright, keeping the baseline fixed.
    /// An angle of `0` means no skew. This is applied in addition to the variation axes.
    pub fn withSkew(degrees: i8): ParlanceSynthesis {
        let out = ParlanceSynthesis{
            flags: _.flags,
            skew_deg: _.skew_deg,
            width: _.width,
            weight: _.weight,
            slant: _.slant,
        };
        out.skew_deg = degrees;
        return out;
    }

    /// Returns `true` if any synthesis suggestions are available.
    pub fn any(): bool {
        return _.flags != 0 or _.skew_deg != 0;
    }

    /// Returns `true` if there are any variation settings to apply.
    pub fn hasVariations(): bool {
        return _.has(VARIATIONS);
    }

    /// Returns the variation settings that should be applied to match the requested attributes.
    ///
    /// These are yielded in the order width (`wdth`), weight (`wght`), style (`ital` or `slnt`).
    pub fn variationSettings(): SynthesisVariationsIter {
        let iter = SynthesisVariationsIter{};
        if (_.has(HAS_WIDTH)) {
            iter.items[@as(usize, iter.len)] = ParlanceFontVariation.new(
                ParlanceTag.fromBytes("wdth".*),
                _.width,
            );
            iter.len += 1;
        }
        if (_.has(HAS_WEIGHT)) {
            iter.items[@as(usize, iter.len)] = ParlanceFontVariation.new(
                ParlanceTag.fromBytes("wght".*),
                _.weight,
            );
            iter.len += 1;
        }
        if (_.has(HAS_ITALIC)) {
            iter.items[@as(usize, iter.len)] = ParlanceFontVariation.new(
                ParlanceTag.fromBytes("ital".*),
                1.0,
            );
            iter.len += 1;
        } else if (_.has(HAS_SLANT)) {
            iter.items[@as(usize, iter.len)] = ParlanceFontVariation.new(
                ParlanceTag.fromBytes("slnt".*),
                _.slant,
            );
            iter.len += 1;
        }
        return iter;
    }

    /// Returns `true` if faux bold should be applied when rendering.
    pub fn embolden(): bool {
        return _.has(EMBOLDEN);
    }

    /// Returns a skew angle in degrees for faux italic/oblique, if requested.
    ///
    /// Positive angles skew glyphs clockwise from upright, keeping the baseline fixed.
    /// This is applied in addition to the variation axes.
    pub fn skew(): f32? {
        if (_.skew_deg != 0) {
            return @as(f32, @floatFromInt(_.skew_deg));
        }
        return null;
    }

    /// Returns `true` if two synthesis descriptions are equal.
    pub fn eql(other: ParlanceSynthesis): bool {
        return _.flags == other.flags
            and _.width == other.width
            and _.weight == other.weight
            and _.slant == other.slant
            and _.skew_deg == other.skew_deg;
    }
}

// ============================================================================
// font.rs: ParlanceFontWeight, ParlanceFontWidth, ParlanceFontStyle
// ============================================================================

/// Visual weight class of a font, typically on a scale from 1.0 to 1000.0.
///
/// The default value is `ParlanceFontWeight.NORMAL` or `400.0`.
///
/// In variable fonts, this can be controlled with the `wght` axis. This uses an `f32` so that it
/// can represent the full range of values possible with variable fonts.
///
/// In CSS, this corresponds to the `font-weight` property.
pub struct ParlanceFontWeight {
    raw: f32 = 400.0;

    /// Weight value of 100.
    pub const THIN: ParlanceFontWeight = ParlanceFontWeight{ raw: 100.0 };
    /// Weight value of 200.
    pub const EXTRA_LIGHT: ParlanceFontWeight = ParlanceFontWeight{ raw: 200.0 };
    /// Weight value of 300.
    pub const LIGHT: ParlanceFontWeight = ParlanceFontWeight{ raw: 300.0 };
    /// Weight value of 350.
    pub const SEMI_LIGHT: ParlanceFontWeight = ParlanceFontWeight{ raw: 350.0 };
    /// Weight value of 400. This is the default value.
    pub const NORMAL: ParlanceFontWeight = ParlanceFontWeight{ raw: 400.0 };
    /// Weight value of 500.
    pub const MEDIUM: ParlanceFontWeight = ParlanceFontWeight{ raw: 500.0 };
    /// Weight value of 600.
    pub const SEMI_BOLD: ParlanceFontWeight = ParlanceFontWeight{ raw: 600.0 };
    /// Weight value of 700.
    pub const BOLD: ParlanceFontWeight = ParlanceFontWeight{ raw: 700.0 };
    /// Weight value of 800.
    pub const EXTRA_BOLD: ParlanceFontWeight = ParlanceFontWeight{ raw: 800.0 };
    /// Weight value of 900.
    pub const BLACK: ParlanceFontWeight = ParlanceFontWeight{ raw: 900.0 };
    /// Weight value of 950.
    pub const EXTRA_BLACK: ParlanceFontWeight = ParlanceFontWeight{ raw: 950.0 };

    /// Creates a new weight value.
    pub static fn new(weight: f32): ParlanceFontWeight {
        return ParlanceFontWeight{ raw: weight };
    }

    /// Returns the default font weight (`400.0`).
    pub static fn default(): ParlanceFontWeight {
        return NORMAL;
    }

    /// Returns the underlying weight value.
    pub fn value(): f32 {
        return _.raw;
    }

    /// Returns `true` if two weights are equal.
    pub fn eql(other: ParlanceFontWeight): bool {
        return _.raw == other.raw;
    }

    /// Parses a CSS `font-weight` value.
    ///
    /// Supported syntax (after trimming ASCII whitespace):
    /// - `normal` -> `ParlanceFontWeight.NORMAL`
    /// - `bold` -> `ParlanceFontWeight.BOLD`
    /// - a number -> `ParlanceFontWeight.new(value)`
    ///
    /// This parser is case-sensitive and does not clamp the numeric range.
    pub static fn parseCss(s_in: string): ParlanceFontWeight? {
        const s = trimAscii(s_in);
        if (eqBytes(s, "normal")) return NORMAL;
        if (eqBytes(s, "bold")) return BOLD;
        const v = parseF32Strict(s) orelse return null;
        return ParlanceFontWeight{ raw: v };
    }
}

/// Visual width of a font — a relative change from the normal aspect ratio, typically in the
/// range `0.5` to `2.0`.
///
/// The default value is `ParlanceFontWidth.NORMAL` or `1.0`.
///
/// In variable fonts, this can be controlled with the `wdth` axis. This uses an `f32` so that it
/// can represent the same range of values as the `wdth` axis.
///
/// In CSS, this corresponds to the `font-width` property.
pub struct ParlanceFontWidth {
    raw: f32 = 1.0;

    /// Width that is 50% of normal.
    pub const ULTRA_CONDENSED: ParlanceFontWidth = ParlanceFontWidth{ raw: 0.5 };
    /// Width that is 62.5% of normal.
    pub const EXTRA_CONDENSED: ParlanceFontWidth = ParlanceFontWidth{ raw: 0.625 };
    /// Width that is 75% of normal.
    pub const CONDENSED: ParlanceFontWidth = ParlanceFontWidth{ raw: 0.75 };
    /// Width that is 87.5% of normal.
    pub const SEMI_CONDENSED: ParlanceFontWidth = ParlanceFontWidth{ raw: 0.875 };
    /// Width that is 100% of normal. This is the default value.
    pub const NORMAL: ParlanceFontWidth = ParlanceFontWidth{ raw: 1.0 };
    /// Width that is 112.5% of normal.
    pub const SEMI_EXPANDED: ParlanceFontWidth = ParlanceFontWidth{ raw: 1.125 };
    /// Width that is 125% of normal.
    pub const EXPANDED: ParlanceFontWidth = ParlanceFontWidth{ raw: 1.25 };
    /// Width that is 150% of normal.
    pub const EXTRA_EXPANDED: ParlanceFontWidth = ParlanceFontWidth{ raw: 1.5 };
    /// Width that is 200% of normal.
    pub const ULTRA_EXPANDED: ParlanceFontWidth = ParlanceFontWidth{ raw: 2.0 };

    /// Creates a new width value with the given ratio.
    pub static fn fromRatio(r: f32): ParlanceFontWidth {
        return ParlanceFontWidth{ raw: r };
    }

    /// Creates a width value from a percentage.
    pub static fn fromPercentage(p: f32): ParlanceFontWidth {
        return ParlanceFontWidth{ raw: p / 100.0 };
    }

    /// Returns the default font width (`1.0`).
    pub static fn default(): ParlanceFontWidth {
        return NORMAL;
    }

    /// Returns the width value as a ratio, with `1.0` being normal width.
    pub fn ratio(): f32 {
        return _.raw;
    }

    /// Returns the width value as a percentage.
    pub fn percentage(): f32 {
        return _.raw * 100.0;
    }

    /// Returns `true` if the width is normal.
    pub fn isNormal(): bool {
        return _.raw == NORMAL.raw;
    }

    /// Returns `true` if the width is condensed (less than normal).
    pub fn isCondensed(): bool {
        return _.raw < NORMAL.raw;
    }

    /// Returns `true` if the width is expanded (greater than normal).
    pub fn isExpanded(): bool {
        return _.raw > NORMAL.raw;
    }

    /// Returns `true` if two widths are equal.
    pub fn eql(other: ParlanceFontWidth): bool {
        return _.raw == other.raw;
    }

    /// Parses a CSS `font-width` / `font-stretch` value.
    ///
    /// Supported syntax (after trimming ASCII whitespace):
    /// - keywords: `ultra-condensed`, `extra-condensed`, `condensed`, `semi-condensed`, `normal`,
    ///   `semi-expanded`, `expanded`, `extra-expanded`, `ultra-expanded`
    /// - a percentage: e.g. `87.5%` -> `ParlanceFontWidth.fromPercentage(87.5)`
    ///
    /// This parser is case-sensitive.
    pub static fn parseCss(s_in: string): ParlanceFontWidth? {
        const s = trimAscii(s_in);
        if (eqBytes(s, "ultra-condensed")) return ULTRA_CONDENSED;
        if (eqBytes(s, "extra-condensed")) return EXTRA_CONDENSED;
        if (eqBytes(s, "condensed")) return CONDENSED;
        if (eqBytes(s, "semi-condensed")) return SEMI_CONDENSED;
        if (eqBytes(s, "normal")) return NORMAL;
        if (eqBytes(s, "semi-expanded")) return SEMI_EXPANDED;
        if (eqBytes(s, "expanded")) return EXPANDED;
        if (eqBytes(s, "extra-expanded")) return EXTRA_EXPANDED;
        if (eqBytes(s, "ultra-expanded")) return ULTRA_EXPANDED;
        if (s.len >= 2 and s[s.len - 1] == '%') {
            const p = parseF32Strict(s[0 .. s.len - 1]) orelse return null;
            return ParlanceFontWidth.fromPercentage(p);
        }
        return null;
    }
}

/// Visual style or "slope" of a font.
///
/// In variable fonts, this can be controlled with the `ital` and `slnt` axes for italic and
/// oblique styles, respectively.
///
/// In CSS, this corresponds to the `font-style` property.
pub enum ParlanceFontStyle {
    /// An upright or "roman" style.
    Normal,
    /// Generally a slanted style, originally based on semi-cursive forms.
    ///
    /// This often has a different structure from the normal style.
    Italic,
    /// `oblique` with an optional angle in degrees.
    ///
    /// If `null`, the engine-specific default oblique angle is used.
    Oblique: f32?,

    /// Returns the default font style (`Normal`).
    pub static fn default(): ParlanceFontStyle {
        return ParlanceFontStyle{ Normal: {} };
    }

    /// Parses a CSS `font-style` value.
    ///
    /// Supported syntax (after trimming ASCII whitespace):
    /// - `normal` -> `ParlanceFontStyle.Normal`
    /// - `italic` -> `ParlanceFontStyle.Italic`
    /// - `oblique` -> `ParlanceFontStyle.Oblique(14.0)`
    /// - `oblique <angle>` where `<angle>` is one of:
    ///   - `<number>deg`
    ///   - `<number>grad` (gradians, converted to degrees)
    ///   - `<number>rad` (radians, converted to degrees)
    ///   - `<number>turn` (turns, converted to degrees)
    ///
    /// If an `oblique <angle>` form is present but the angle cannot be parsed, this returns
    /// `ParlanceFontStyle.Oblique(null)`.
    ///
    /// This parser is case-sensitive.
    pub static fn parseCss(s_in: string): ParlanceFontStyle? {
        const s = trimAscii(s_in);
        if (eqBytes(s, "normal")) return ParlanceFontStyle{ Normal: {} };
        if (eqBytes(s, "italic")) return ParlanceFontStyle{ Italic: {} };
        if (eqBytes(s, "oblique")) return ParlanceFontStyle{ Oblique: 14.0 };
        if (startsWithBytes(s, "oblique ")) {
            const arg = s[8..s.len];
            if (endsWithBytes(arg, "deg")) {
                const num_s = trimAscii(arg[0 .. arg.len - 3]);
                if (degrees := parseF32Strict(num_s)) {
                    return ParlanceFontStyle{ Oblique: degrees };
                }
            } else if (endsWithBytes(arg, "grad")) {
                const num_s = trimAscii(arg[0 .. arg.len - 4]);
                if (gradians := parseF32Strict(num_s)) {
                    return ParlanceFontStyle{ Oblique: gradians / 400.0 * 360.0 };
                }
            } else if (endsWithBytes(arg, "rad")) {
                const num_s = trimAscii(arg[0 .. arg.len - 3]);
                if (radians := parseF32Strict(num_s)) {
                    return ParlanceFontStyle{ Oblique: std.math.radiansToDegrees(radians) };
                }
            } else if (endsWithBytes(arg, "turn")) {
                const num_s = trimAscii(arg[0 .. arg.len - 4]);
                if (turns := parseF32Strict(num_s)) {
                    return ParlanceFontStyle{ Oblique: turns * 360.0 };
                }
            }
            return ParlanceFontStyle{ Oblique: null };
        }
        return null;
    }
}

// ============================================================================
// generic_family.rs: ParlanceGenericFamily
// ============================================================================

/// Generic font families, named after CSS.
pub enum ParlanceGenericFamily: u8 {
    /// Glyphs have finishing strokes, flared or tapering ends, or have actual serifed endings.
    Serif = 0,
    /// Glyphs have stroke endings that are plain.
    SansSerif = 1,
    /// All glyphs have the same fixed width.
    Monospace = 2,
    /// Glyphs in cursive fonts generally have either joining strokes or other
    /// cursive characteristics beyond those of italic typefaces. The glyphs
    /// are partially or completely connected, and the result looks more like
    /// handwritten pen or brush writing than printed letter work.
    Cursive = 3,
    /// Decorative fonts with playful representations of characters.
    Fantasy = 4,
    /// Glyphs are taken from the default user interface font on a given platform.
    SystemUi = 5,
    /// The default user interface serif font.
    UiSerif = 6,
    /// The default user interface sans-serif font.
    UiSansSerif = 7,
    /// The default user interface monospace font.
    UiMonospace = 8,
    /// The default user interface font that has rounded features.
    UiRounded = 9,
    /// Fonts that are specifically designed to render emoji.
    Emoji = 10,
    /// This is for the particular stylistic concerns of representing
    /// mathematics: superscript and subscript, brackets that cross several
    /// lines, nesting expressions, and double struck glyphs with distinct
    /// meanings.
    Math = 11,
    /// A particular style of Chinese characters that are between serif-style
    /// Song and cursive-style Kai forms. This style is often used for
    /// government documents.
    FangSong = 12,

    /// Returns the maximum numeric value for known variants.
    ///
    /// This is primarily intended for use in fixed-size maps keyed by `ParlanceGenericFamily`.
    pub const MAX_VALUE: u8 = 12;

    /// Parses a generic family from a CSS generic family name (ASCII case-insensitive).
    pub static fn parse(s_in: string): ParlanceGenericFamily? {
        const s = trimAscii(s_in);
        // The longest generic family name is `ui-sans-serif` (13 bytes).
        if (s.len == 0 or s.len > 13) {
            return null;
        }
        let buf: [13]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            buf[i] = toAsciiLower(s[i]);
        }
        const lower = buf[0..s.len];
        if (eqBytes(lower, "serif")) return .Serif;
        if (eqBytes(lower, "sans-serif")) return .SansSerif;
        if (eqBytes(lower, "monospace")) return .Monospace;
        if (eqBytes(lower, "cursive")) return .Cursive;
        if (eqBytes(lower, "fantasy")) return .Fantasy;
        if (eqBytes(lower, "system-ui")) return .SystemUi;
        if (eqBytes(lower, "ui-serif")) return .UiSerif;
        if (eqBytes(lower, "ui-sans-serif")) return .UiSansSerif;
        if (eqBytes(lower, "ui-monospace")) return .UiMonospace;
        if (eqBytes(lower, "ui-rounded")) return .UiRounded;
        if (eqBytes(lower, "emoji")) return .Emoji;
        if (eqBytes(lower, "math")) return .Math;
        if (eqBytes(lower, "fangsong")) return .FangSong;
        return null;
    }

    /// Returns a slice containing all generic family variants.
    pub static fn all(): [13]ParlanceGenericFamily {
        const out: [13]ParlanceGenericFamily = [
            ParlanceGenericFamily.SansSerif,
            ParlanceGenericFamily.Serif,
            ParlanceGenericFamily.Monospace,
            ParlanceGenericFamily.Cursive,
            ParlanceGenericFamily.Fantasy,
            ParlanceGenericFamily.SystemUi,
            ParlanceGenericFamily.UiSerif,
            ParlanceGenericFamily.UiSansSerif,
            ParlanceGenericFamily.UiMonospace,
            ParlanceGenericFamily.UiRounded,
            ParlanceGenericFamily.Emoji,
            ParlanceGenericFamily.Math,
            ParlanceGenericFamily.FangSong,
        ];
        return out;
    }

    /// Returns the CSS keyword name for this generic family.
    pub fn asStr(): string {
        return switch (_) {
            .Serif => "serif",
            .SansSerif => "sans-serif",
            .Monospace => "monospace",
            .Cursive => "cursive",
            .Fantasy => "fantasy",
            .SystemUi => "system-ui",
            .UiSerif => "ui-serif",
            .UiSansSerif => "ui-sans-serif",
            .UiMonospace => "ui-monospace",
            .UiRounded => "ui-rounded",
            .Emoji => "emoji",
            .Math => "math",
            .FangSong => "fangsong",
        };
    }
}

// ============================================================================
// font_family.rs: ParlanceFontFamilyName, ParlanceFontFamily, ParlanceFontStack
// ============================================================================

/// Kinds of errors that can occur when parsing CSS `font-family` strings.
pub enum ParseFontFamilyErrorKind: u8 {
    /// The source string does not conform to the supported syntax.
    InvalidSyntax,
    /// A quoted family name was missing a closing quote.
    UnterminatedString,
}

/// Error returned when parsing CSS `font-family` strings.
pub struct ParseFontFamilyError {
    error_kind: ParseFontFamilyErrorKind = .InvalidSyntax;
    at: usize = 0;
    span: ParseByteSpan? = null;

    /// Creates a new font-family parse error at the given byte offset.
    pub static fn new(error_kind: ParseFontFamilyErrorKind, at: usize): ParseFontFamilyError {
        return ParseFontFamilyError{
            error_kind: error_kind,
            at: at,
            span: null,
        };
    }

    /// Attaches a byte span to this error.
    pub fn withSpan(span: ParseByteSpan): ParseFontFamilyError {
        return ParseFontFamilyError{
            error_kind: _.error_kind,
            at: _.at,
            span: span,
        };
    }

    /// Returns the error kind.
    pub fn kind(): ParseFontFamilyErrorKind {
        return _.error_kind;
    }

    /// Returns the byte offset into the source where the error was detected.
    pub fn byteOffset(): usize {
        return _.at;
    }

    /// Returns the byte span `(start, end)` for the token associated with this error, if available.
    pub fn byteSpan(): ParseByteSpan? {
        return _.span;
    }

    /// Returns a human-readable description of this error kind.
    pub fn message(): string {
        return switch (_.error_kind) {
            .InvalidSyntax => "invalid font-family syntax",
            .UnterminatedString => "unterminated string in font-family",
        };
    }
}

/// A single named or generic font family.
///
/// This corresponds to one entry in a CSS `font-family` list.
pub enum ParlanceFontFamilyName {
    /// A named font family.
    Named: string,
    /// A generic font family.
    Generic: ParlanceGenericFamily,

    /// Creates a named font family from a borrowed string.
    pub static fn named(family_name: string): ParlanceFontFamilyName {
        return ParlanceFontFamilyName{ Named: family_name };
    }

    /// Creates a generic font family entry.
    pub static fn generic(g: ParlanceGenericFamily): ParlanceFontFamilyName {
        return ParlanceFontFamilyName{ Generic: g };
    }

    /// Parses a font family containing a name or a generic family.
    ///
    /// Note that quoting a generic family (e.g. `'monospace'`) captures it as a named family.
    pub static fn parse(s: string): ParlanceFontFamilyName? {
        let parser = ParlanceFontFamilyName.parseCssList(s);
        const first = parser.next() orelse return null;
        return switch (first) {
            .Ok => |fam| fam,
            .Err => null,
        };
    }

    /// Parses a comma separated list of font families.
    ///
    /// Whitespace is ignored and a trailing comma is permitted, but empty entries (such as `,,`)
    /// are rejected.
    pub static fn parseCssList(s: string): FontFamilyCssListParser {
        return FontFamilyCssListParser{
            source: s,
            pos: 0,
            done: false,
        };
    }

    /// Returns `true` if two font family names are equal.
    pub fn eql(other: ParlanceFontFamilyName): bool {
        return switch (_) {
            .Named => |a| switch (other) {
                .Named => |b| eqBytes(a, b),
                .Generic => false,
            },
            .Generic => |a| switch (other) {
                .Named => false,
                .Generic => |b| a == b,
            },
        };
    }
}

/// Outcome of a single step of `FontFamilyCssListParser`.
pub enum FontFamilyCssResult {
    Ok: ParlanceFontFamilyName,
    Err: ParseFontFamilyError,
}

/// Iterator over comma-separated CSS `font-family` entries, supporting single/double quotes and backslash escapes.
pub struct FontFamilyCssListParser {
    source: string = "";
    pos: usize = 0;
    done: bool = false;

    /// Returns the next parsed `ParlanceFontFamilyName`, a `ParseFontFamilyError`, or `null` at end of input.
    pub fn next(*_): FontFamilyCssResult? {
        if (_.done) {
            return null;
        }
        const len = _.source.len;
        let pos = _.pos;
        while (pos < len and isAsciiWhitespace(_.source[pos])) {
            pos += 1;
        }
        _.pos = pos;
        if (pos >= len) {
            _.done = true;
            return null;
        }
        if (_.source[pos] == ',') {
            _.done = true;
            return FontFamilyCssResult{
                Err: ParseFontFamilyError.new(.InvalidSyntax, pos),
            };
        }

        const first = _.source[pos];
        let start = pos;
        if (first == '"' or first == '\'') {
            const quote = first;
            const opening_quote = pos;
            pos += 1;
            start += 1;
            while (pos < len) {
                if (_.source[pos] == '\\' and pos + 1 < len) {
                    // Skip escaped character inside quoted font family name.
                    pos += 2;
                    continue;
                }
                if (_.source[pos] == quote) {
                    const name = _.source[start..pos];
                    pos += 1;
                    while (pos < len and isAsciiWhitespace(_.source[pos])) {
                        pos += 1;
                    }
                    if (pos < len) {
                        if (_.source[pos] != ',') {
                            _.done = true;
                            return FontFamilyCssResult{
                                Err: ParseFontFamilyError.new(.InvalidSyntax, pos),
                            };
                        }
                        pos += 1;
                    }
                    _.pos = pos;
                    return FontFamilyCssResult{
                        Ok: ParlanceFontFamilyName{ Named: name },
                    };
                }
                pos += 1;
            }
            _.done = true;
            return FontFamilyCssResult{
                Err: ParseFontFamilyError.new(.UnterminatedString, opening_quote).withSpan(
                    ParseByteSpan.new(opening_quote, len),
                ),
            };
        }

        let end = start;
        while (pos < len) {
            if (_.source[pos] == ',') {
                pos += 1;
                break;
            }
            pos += 1;
            end += 1;
        }
        _.pos = pos;
        const name = trimAscii(_.source[start..end]);
        if (family := ParlanceGenericFamily.parse(name)) {
            return FontFamilyCssResult{
                Ok: ParlanceFontFamilyName{ Generic: family },
            };
        }
        return FontFamilyCssResult{
            Ok: ParlanceFontFamilyName{ Named: name },
        };
    }
}

/// CSS `font-family` property value.
pub enum ParlanceFontFamily {
    /// Font family list in CSS format.
    Source: string,
    /// Single font family.
    Single: ParlanceFontFamilyName,
    /// Ordered list of font families.
    List: []const ParlanceFontFamilyName,

    /// Creates a `font-family` value consisting of a single named family.
    pub static fn named(family_name: string): ParlanceFontFamily {
        return ParlanceFontFamily{ Single: ParlanceFontFamilyName.named(family_name) };
    }

    /// Creates a `font-family` value consisting of a single generic family.
    pub static fn fromGeneric(g: ParlanceGenericFamily): ParlanceFontFamily {
        return ParlanceFontFamily{ Single: ParlanceFontFamilyName.generic(g) };
    }

    /// Creates a `font-family` value from a CSS source string.
    pub static fn fromSource(src: string): ParlanceFontFamily {
        return ParlanceFontFamily{ Source: src };
    }

    /// Creates a `font-family` value from a slice of family names.
    pub static fn fromSlice(items: []const ParlanceFontFamilyName): ParlanceFontFamily {
        return ParlanceFontFamily{ List: items };
    }
}

/// Maximum number of families stored inline in a `ParlanceFontStack`.
pub const PARLANCE_MAX_FONT_STACK: usize = 16;

/// Result of parsing a CSS `font-family` list into a `ParlanceFontStack`.
pub enum ParseFontStackResult {
    Ok: ParlanceFontStack,
    Err: ParseFontFamilyError,
}

/// Fixed-capacity ordered font family fallback stack parsed from CSS `font-family` syntax.
pub struct ParlanceFontStack {
    families: [PARLANCE_MAX_FONT_STACK]ParlanceFontFamilyName = [
        ParlanceFontFamilyName{ Generic: .SansSerif },
        ParlanceFontFamilyName{ Generic: .SansSerif },
        ParlanceFontFamilyName{ Generic: .SansSerif },
        ParlanceFontFamilyName{ Generic: .SansSerif },
        ParlanceFontFamilyName{ Generic: .SansSerif },
        ParlanceFontFamilyName{ Generic: .SansSerif },
        ParlanceFontFamilyName{ Generic: .SansSerif },
        ParlanceFontFamilyName{ Generic: .SansSerif },
        ParlanceFontFamilyName{ Generic: .SansSerif },
        ParlanceFontFamilyName{ Generic: .SansSerif },
        ParlanceFontFamilyName{ Generic: .SansSerif },
        ParlanceFontFamilyName{ Generic: .SansSerif },
        ParlanceFontFamilyName{ Generic: .SansSerif },
        ParlanceFontFamilyName{ Generic: .SansSerif },
        ParlanceFontFamilyName{ Generic: .SansSerif },
        ParlanceFontFamilyName{ Generic: .SansSerif },
    ];
    len: usize = 0;

    /// Parses a CSS `font-family` comma-separated list into a `ParlanceFontStack`.
    pub static fn parseCss(s: string): ParseFontStackResult {
        let stack = ParlanceFontStack{};
        let parser = ParlanceFontFamilyName.parseCssList(s);
        while (item := parser.next()) {
            switch (item) {
                .Err => |e| return ParseFontStackResult{ Err: e },
                .Ok => |fam| {
                    if (stack.len < PARLANCE_MAX_FONT_STACK) {
                        stack.families[stack.len] = fam;
                        stack.len += 1;
                    }
                },
            }
        }
        return ParseFontStackResult{ Ok: stack };
    }

    /// Returns the slice of parsed font family entries.
    pub fn slice(): []const ParlanceFontFamilyName {
        return _.families[0.._.len];
    }
}

// ============================================================================
// bidi.rs: BidiControl, BidiDirection, BidiOverride, BidiLevel
// ============================================================================

/// Direction choice used by bidi controls.
pub enum BidiDirection: u8 {
    /// Choose direction automatically.
    Auto,
    /// Left-to-right.
    Ltr,
    /// Right-to-left.
    Rtl,
}

/// Direction choice used by bidi overrides.
pub enum BidiOverride: u8 {
    /// Force left-to-right.
    Ltr,
    /// Force right-to-left.
    Rtl,
}

/// An inline bidirectional text control.
///
/// These map conceptually to Unicode bidi isolate/override controls. They are expressed as style
/// properties rather than literal control characters.
///
/// For background on bidi behavior see UAX #9.
pub enum BidiControl {
    /// No explicit control.
    None,
    /// Isolate this span with the given direction.
    Isolate: BidiDirection,
    /// Override directional resolution within this span.
    Override: BidiOverride,

    /// Returns the default `BidiControl` (`None`).
    pub static fn default(): BidiControl {
        return BidiControl{ None: {} };
    }
}

/// Bidirectional text embedding level.
///
/// These are numbers indicating how deeply bidirectional embeddings are nested in the text, and the
/// default direction of text on that level. Even levels are left-to-right, odd levels are
/// right-to-left. Normally, the minimum level is 0 (left-to-right), and the maximum level,
/// according to UAX #9 § 3.1.1 BD2, is 125.
pub struct BidiLevel {
    raw: u8 = 0;

    /// The maximum bidirectional text embedding level, according to UAX #9 § 3.1.1 BD2.
    pub const MAX: BidiLevel = BidiLevel{ raw: 125 };

    /// Construct a new bidi level.
    pub static fn new(level: u8): BidiLevel {
        return BidiLevel{ raw: level };
    }

    /// Get the numeric bidi level.
    pub fn toU8(): u8 {
        return _.raw;
    }

    /// Whether this level is left-to-right.
    pub fn isLtr(): bool {
        return (_.raw & 1) == 0;
    }

    /// Whether this level is right-to-left.
    pub fn isRtl(): bool {
        return !_.isLtr();
    }

    /// Get the next odd bidi level.
    pub fn nextOdd(): BidiLevel {
        return BidiLevel.new((_.raw +% 1) | 1);
    }

    /// Get the next even bidi level.
    pub fn nextEven(): BidiLevel {
        return BidiLevel.new((_.raw +% 2) & ~@as(u8, 1));
    }
}

// ============================================================================
// text.rs: ParlanceBaseDirection, ParlanceWordBreak, ParlanceLineBreak,
//          ParlanceOverflowWrap, ParlanceTextWrapMode
// ============================================================================

/// The paragraph's base direction.
pub enum ParlanceBaseDirection: u8 {
    /// Choose direction automatically (commonly "first-strong").
    Auto,
    /// Left-to-right.
    Ltr,
    /// Right-to-left.
    Rtl,
}

/// Control over word breaking, named for the CSS property (`word-break`).
pub enum ParlanceWordBreak: u8 {
    /// Customary rules.
    Normal,
    /// Breaking is allowed within "words".
    BreakAll,
    /// Breaking is forbidden within "words".
    KeepAll,
}

/// Strictness of line-breaking rules, named for the CSS property (`line-break`).
pub enum ParlanceLineBreak: u8 {
    /// The least restrictive set of line-breaking rules.
    Loose,
    /// The most common set of line-breaking rules.
    Normal,
    /// The most stringent set of line-breaking rules. This is the default.
    Strict,
    /// A soft wrap opportunity around every typographic character unit (grapheme cluster).
    ///
    /// This disregards the prohibitions of the Unicode line breaking algorithm (such as around
    /// U+00A0 NO-BREAK SPACE, U+2060 WORD JOINER and punctuation) and of `ParlanceWordBreak.KeepAll`.
    /// There is still no opportunity directly before a mandatory break, soft wrapping must be
    /// enabled by `ParlanceTextWrapMode`, and a line break override can still suppress opportunities.
    Anywhere,
}

/// Control over "emergency" line-breaking (`overflow-wrap`).
pub enum ParlanceOverflowWrap: u8 {
    /// Even with extremely long words, lines can only break at places specified in `ParlanceWordBreak`.
    Normal,
    /// Words may be broken at an arbitrary point if needed.
    Anywhere,
    /// Like `Anywhere`, but treated differently for min-content sizing in some engines.
    BreakWord,
}

/// Control over non-"emergency" line-breaking (`text-wrap-mode`).
pub enum ParlanceTextWrapMode: u8 {
    /// Wrap as needed to prevent overflow.
    Wrap,
    /// Do not wrap at soft-wrap opportunities.
    NoWrap,
}
