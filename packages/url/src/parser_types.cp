// Source: crates.io/url (https://github.com/servo/rust-url)
// Core parser types, error enums, syntax violations, percent-encode sets,
// `SchemeType`, `Context`, `Pattern` trait, `Input` cursor, and WHATWG helpers.
// 1:1 parity with `url-2.5.8/src/parser.rs` (lines 1-352, 1704-1836).

import { isAlpha, isDigit, isHexDigit, toLowerByte } from "cap:ascii";
import { bytesEq } from "cap:bin";

/// Compile-time feature flag indicating `std` support (`#[cfg(feature = "std")]`).
pub const FEATURE_STD: bool = true;

/// Compile-time feature flag indicating `serde` support (`#[cfg(feature = "serde")]`).
pub const FEATURE_SERDE: bool = false;

/// Compile-time feature flag indicating `expose_internals` support (`#[cfg(feature = "expose_internals")]`).
pub const FEATURE_EXPOSE_INTERNALS: bool = true;

/// Returns whether the crate is built with `std` support.
@cfg(FEATURE_STD)
pub fn hasStdSupport(): bool {
    return true;
}

/// Returns whether the crate is built without `std` support.
@cfg(!FEATURE_STD)
pub fn hasStdSupport(): bool {
    return false;
}

/// Percent-encode set identifier matching WHATWG URL Standard encode sets.
///
/// Mirrors the `AsciiSet` constants in `url-2.5.8/src/parser.rs`:
/// - `CONTROLS`
/// - `FRAGMENT` (<https://url.spec.whatwg.org/#fragment-percent-encode-set>)
/// - `PATH` (<https://url.spec.whatwg.org/#path-percent-encode-set>)
/// - `USERINFO` (<https://url.spec.whatwg.org/#userinfo-percent-encode-set>)
/// - `PATH_SEGMENT`
/// - `SPECIAL_PATH_SEGMENT`
/// - `QUERY` (<https://url.spec.whatwg.org/#query-state>)
/// - `SPECIAL_QUERY`
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum EncodeSetKind {
    Controls,
    Fragment,
    Path,
    Userinfo,
    PathSegment,
    SpecialPathSegment,
    Query,
    SpecialQuery,
}

/// Returns `true` if byte `b` must be percent-encoded under the WHATWG `CONTROLS` set.
///
/// Matches `percent_encoding::CONTROLS`: C0 controls (`0x00..=0x1F`) and `>= 0x7F`.
pub fn isControlByte(b: u8): bool {
    return b <= 0x1F || b >= 0x7F;
}

/// Returns `true` if byte `b` must be percent-encoded under the `FRAGMENT` set.
///
/// <https://url.spec.whatwg.org/#fragment-percent-encode-set>
/// `CONTROLS.add(b' ').add(b'"').add(b'<').add(b'>').add(b'`')`
pub fn isFragmentEncodeByte(b: u8): bool {
    if (isControlByte(b)) {
        return true;
    }
    return b == 0x20 || b == 0x22 || b == 0x3C || b == 0x3E || b == 0x60;
}

/// Returns `true` if byte `b` must be percent-encoded under the `PATH` set.
///
/// <https://url.spec.whatwg.org/#path-percent-encode-set>
/// `FRAGMENT.add(b'#').add(b'?').add(b'{').add(b'}')`
pub fn isPathEncodeByte(b: u8): bool {
    if (isFragmentEncodeByte(b)) {
        return true;
    }
    return b == 0x23 || b == 0x3F || b == 0x7B || b == 0x7D;
}

/// Returns `true` if byte `b` must be percent-encoded under the `USERINFO` set.
///
/// <https://url.spec.whatwg.org/#userinfo-percent-encode-set>
/// `PATH.add(b'/').add(b':').add(b';').add(b'=').add(b'@').add(b'[').add(b'\\').add(b']').add(b'^').add(b'|')`
pub fn isUserinfoEncodeByte(b: u8): bool {
    if (isPathEncodeByte(b)) {
        return true;
    }
    return b == 0x2F || b == 0x3A || b == 0x3B || b == 0x3D || b == 0x40
        || b == 0x5B || b == 0x5C || b == 0x5D || b == 0x5E || b == 0x7C;
}

/// Returns `true` if byte `b` must be percent-encoded under `PATH_SEGMENT`.
///
/// `PATH.add(b'/').add(b'%')`
pub fn isPathSegmentEncodeByte(b: u8): bool {
    if (isPathEncodeByte(b)) {
        return true;
    }
    return b == 0x2F || b == 0x25;
}

/// Returns `true` if byte `b` must be percent-encoded under `SPECIAL_PATH_SEGMENT`.
///
/// The backslash (`\`) character is treated as a path separator in special URLs
/// so it needs to be additionally escaped in that case.
pub fn isSpecialPathSegmentEncodeByte(b: u8): bool {
    if (isPathSegmentEncodeByte(b)) {
        return true;
    }
    return b == 0x5C;
}

/// Returns `true` if byte `b` must be percent-encoded under `QUERY`.
///
/// <https://url.spec.whatwg.org/#query-state>
/// `CONTROLS.add(b' ').add(b'"').add(b'#').add(b'<').add(b'>')`
pub fn isQueryEncodeByte(b: u8): bool {
    if (isControlByte(b)) {
        return true;
    }
    return b == 0x20 || b == 0x22 || b == 0x23 || b == 0x3C || b == 0x3E;
}

/// Returns `true` if byte `b` must be percent-encoded under `SPECIAL_QUERY`.
///
/// `QUERY.add(b'\'')`
pub fn isSpecialQueryEncodeByte(b: u8): bool {
    if (isQueryEncodeByte(b)) {
        return true;
    }
    return b == 0x27;
}

/// Returns `true` if byte `b` should be percent-encoded in the given `EncodeSetKind`.
pub fn shouldPercentEncode(b: u8, kind: EncodeSetKind): bool {
    return match (kind) {
        EncodeSetKind.Controls => isControlByte(b),
        EncodeSetKind.Fragment => isFragmentEncodeByte(b),
        EncodeSetKind.Path => isPathEncodeByte(b),
        EncodeSetKind.Userinfo => isUserinfoEncodeByte(b),
        EncodeSetKind.PathSegment => isPathSegmentEncodeByte(b),
        EncodeSetKind.SpecialPathSegment => isSpecialPathSegmentEncodeByte(b),
        EncodeSetKind.Query => isQueryEncodeByte(b),
        EncodeSetKind.SpecialQuery => isSpecialQueryEncodeByte(b),
    };
}

/// Converts a 4-bit nibble (`0..15`) to an uppercase ASCII hex digit.
pub fn hexDigitUpper(nibble: u8): u8 {
    if (nibble < 10) {
        return (48 + nibble) as u8;
    }
    return (55 + nibble) as u8;
}

/// Converts an ASCII hex digit byte to its numeric value (`0..15`), or `-1` if invalid.
pub fn hexDigitValue(b: u8): i32 {
    if (b >= 0x30 && b <= 0x39) {
        return (b - 0x30) as i32;
    }
    if (b >= 0x41 && b <= 0x46) {
        return (b - 0x41 + 10) as i32;
    }
    if (b >= 0x61 && b <= 0x66) {
        return (b - 0x61 + 10) as i32;
    }
    return -1;
}

/// Percent-decodes `input` into `out`, returning the number of decoded bytes written.
pub fn percentDecodeBytes(input: []const u8, out: []u8): usize {
    let i: usize = 0;
    let pos: usize = 0;
    while (i < input.len && pos < out.len) {
        if (input[i] == 0x25 && i + 2 < input.len) {
            const hi = hexDigitValue(input[i + 1]);
            const lo = hexDigitValue(input[i + 2]);
            if (hi >= 0 && lo >= 0) {
                out[pos] = ((hi * 16 + lo) as u8);
                pos = pos + 1;
                i = i + 3;
                continue;
            }
        }
        out[pos] = input[i];
        pos = pos + 1;
        i = i + 1;
    }
    return pos;
}

// ============================================================================
// Migrated Rust `macro_rules! simple_enum_error!` (`url-2.5.8/src/parser.rs:50`)
// ============================================================================

/// Errors that can occur during URL parsing.
///
/// Ported from Rust `macro_rules! simple_enum_error!` (`url-2.5.8/src/parser.rs:50-99`).
/// This enum may be extended in the future so exhaustive matching is discouraged.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ParseError {
    /// Empty host in a URL that requires a host.
    EmptyHost,
    /// Invalid international domain name (IDNA UTS #46 failure).
    IdnaError,
    /// Invalid port number (non-digit or > 65535).
    InvalidPort,
    /// Invalid IPv4 address syntax or range overflow.
    InvalidIpv4Address,
    /// Invalid IPv6 address syntax or compression error.
    InvalidIpv6Address,
    /// Invalid domain character in host.
    InvalidDomainCharacter,
    /// Relative URL parsed without a base URL.
    RelativeUrlWithoutBase,
    /// Relative URL parsed with a cannot-be-a-base base URL.
    RelativeUrlWithCannotBeABaseBase,
    /// Attempted to set host on a cannot-be-a-base URL.
    SetHostOnCannotBeABaseUrl,
    /// URLs longer than 4 GB (`u32::MAX`) are not supported.
    Overflow,
}

/// Trait for formatting `ParseError` and `SyntaxViolation` values (`core::fmt::Display` parity).
pub trait UrlErrorDisplay {
    /// Returns the human-readable error or violation message.
    pub fn display_str(): []const u8;
}

/// Ported from Rust `macro_rules! simple_enum_error!` `fmt::Display` expansion.
impl UrlErrorDisplay for ParseError {
    pub fn display_str(): []const u8 {
        return match (_) {
            ParseError.EmptyHost => "empty host",
            ParseError.IdnaError => "invalid international domain name",
            ParseError.InvalidPort => "invalid port number",
            ParseError.InvalidIpv4Address => "invalid IPv4 address",
            ParseError.InvalidIpv6Address => "invalid IPv6 address",
            ParseError.InvalidDomainCharacter => "invalid domain character",
            ParseError.RelativeUrlWithoutBase => "relative URL without a base",
            ParseError.RelativeUrlWithCannotBeABaseBase => "relative URL with a cannot-be-a-base base",
            ParseError.SetHostOnCannotBeABaseUrl => "a cannot-be-a-base URL doesn't have a host to set",
            ParseError.Overflow => "URLs more than 4 GB are not supported",
        };
    }
}

/// Converts an IDNA processing error into `ParseError.IdnaError`.
///
/// Mirrors `impl From<idna::Errors> for ParseError` in `url-2.5.8/src/parser.rs:101`.
pub fn parseErrorFromIdna(): ParseError {
    return ParseError.IdnaError;
}

/// Result helper for `ParseError` operations (`ParseResult<T>` parity).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct ParseStatus {
    pub ok: bool,
    pub err: ParseError,

    pub static fn success(): ParseStatus {
        return ParseStatus { ok: true, err: ParseError.EmptyHost };
    }

    pub static fn failure(e: ParseError): ParseStatus {
        return ParseStatus { ok: false, err: e };
    }
}

// ============================================================================
// Migrated Rust `macro_rules! ascii_tab_or_new_line_pattern!` (`parser.rs:76`)
// ============================================================================

/// Returns `true` if `b` is an ASCII tab (`\t`), LF (`\n`), or CR (`\r`).
///
/// Ported from Rust `macro_rules! ascii_tab_or_new_line_pattern!` (`url-2.5.8/src/parser.rs:76-80`).
pub fn isAsciiTabOrNewlineByte(b: u8): bool {
    return b == 0x09 || b == 0x0A || b == 0x0D;
}

/// Returns `true` if Unicode scalar `ch` is an ASCII tab or newline (`\t` | `\n` | `\r`).
///
/// Ported from `ascii_tab_or_new_line` (`url-2.5.8/src/parser.rs:1751`).
pub fn asciiTabOrNewline(ch: u32): bool {
    return ch == 0x09 || ch == 0x0A || ch == 0x0D;
}

// ============================================================================
// Migrated Rust `macro_rules! syntax_violation_enum!` (`parser.rs:107-157`)
// ============================================================================

/// Non-fatal syntax violations that can occur during URL parsing.
///
/// Ported from Rust `macro_rules! syntax_violation_enum!` (`url-2.5.8/src/parser.rs:107-157`).
/// This may be extended in the future so exhaustive matching is discouraged.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum SyntaxViolation {
    /// `backslash`
    Backslash,
    /// `leading or trailing control or space character are ignored in URLs`
    C0SpaceIgnored,
    /// `embedding authentication information (username or password) in an URL is not recommended`
    EmbeddedCredentials,
    /// `expected //`
    ExpectedDoubleSlash,
    /// `expected // after file:`
    ExpectedFileDoubleSlash,
    /// `file: with host and Windows drive letter`
    FileWithHostAndWindowsDrive,
    /// `non-URL code point`
    NonUrlCodePoint,
    /// `NULL characters are ignored in URL fragment identifiers`
    NullInFragment,
    /// `expected 2 hex digits after %`
    PercentDecode,
    /// `tabs or newlines are ignored in URLs`
    TabOrNewlineIgnored,
    /// `unencoded @ sign in username or password`
    UnencodedAtSign,
}

/// Returns the static description string of a `SyntaxViolation`.
///
/// Ported from Rust `SyntaxViolation::description` generated by `syntax_violation_enum!`.
pub fn syntaxViolationDescription(v: SyntaxViolation): []const u8 {
    return match (v) {
        SyntaxViolation.Backslash => "backslash",
        SyntaxViolation.C0SpaceIgnored => "leading or trailing control or space character are ignored in URLs",
        SyntaxViolation.EmbeddedCredentials => "embedding authentication information (username or password) in an URL is not recommended",
        SyntaxViolation.ExpectedDoubleSlash => "expected //",
        SyntaxViolation.ExpectedFileDoubleSlash => "expected // after file:",
        SyntaxViolation.FileWithHostAndWindowsDrive => "file: with host and Windows drive letter",
        SyntaxViolation.NonUrlCodePoint => "non-URL code point",
        SyntaxViolation.NullInFragment => "NULL characters are ignored in URL fragment identifiers",
        SyntaxViolation.PercentDecode => "expected 2 hex digits after %",
        SyntaxViolation.TabOrNewlineIgnored => "tabs or newlines are ignored in URLs",
        SyntaxViolation.UnencodedAtSign => "unencoded @ sign in username or password",
    };
}

/// `Display` trait implementation for `SyntaxViolation`.
impl UrlErrorDisplay for SyntaxViolation {
    pub fn display_str(): []const u8 {
        return syntaxViolationDescription(_);
    }
}

/// Callback collector for non-fatal `SyntaxViolation` events during parsing.
///
/// Stores up to 64 recorded syntax violations without heap allocation.
@[Copy, Clone, Debug]
pub struct ViolationCollector {
    pub items: [64]SyntaxViolation,
    pub len: usize,
    pub overflowed: bool,

    pub static fn new(): ViolationCollector {
        return ViolationCollector {
            items: undefined,
            len: 0,
            overflowed: false,
        };
    }

    /// Records a syntax violation.
    pub fn record(*_, v: SyntaxViolation) {
        if (_.len < 64) {
            _.items[_.len] = v;
            _.len = _.len + 1;
        } else {
            _.overflowed = true;
        }
    }

    /// Returns the recorded violations slice.
    pub fn asSlice(): []const SyntaxViolation {
        return _.items[0.._.len];
    }

    /// Clears all recorded violations.
    pub fn clear(*_) {
        _.len = 0;
        _.overflowed = false;
    }

    /// Returns `true` if no violations were recorded.
    pub fn isEmpty(): bool {
        return _.len == 0;
    }
}

// ============================================================================
// SchemeType & default_port (`url-2.5.8/src/parser.rs:159-193`)
// ============================================================================

/// Classification of a URL scheme per the WHATWG URL Standard.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum SchemeType {
    /// The `"file"` scheme.
    File,
    /// A special scheme other than `"file"`: `"http"`, `"https"`, `"ws"`, `"wss"`, `"ftp"`.
    SpecialNotFile,
    /// Any non-special scheme (e.g., `"mailto"`, `"data"`, `"about"`, `"blob"`).
    NotSpecial,
}

/// Returns `true` if `st` is a WHATWG special scheme (`File` or `SpecialNotFile`).
pub fn schemeTypeIsSpecial(st: SchemeType): bool {
    return match (st) {
        SchemeType.NotSpecial => false,
        _ => true,
    };
}

/// Returns `true` if `st` is `SchemeType.File`.
pub fn schemeTypeIsFile(st: SchemeType): bool {
    return match (st) {
        SchemeType.File => true,
        _ => false,
    };
}

/// Classifies an ASCII lowercase scheme string into a `SchemeType`.
///
/// Mirrors `impl<T: AsRef<str>> From<T> for SchemeType`.
pub fn schemeTypeFrom(s: []const u8): SchemeType {
    if (bytesEq(s, "http") || bytesEq(s, "https") || bytesEq(s, "ws")
        || bytesEq(s, "wss") || bytesEq(s, "ftp")) {
        return SchemeType.SpecialNotFile;
    }
    if (bytesEq(s, "file")) {
        return SchemeType.File;
    }
    return SchemeType.NotSpecial;
}

/// Returns the default port for a known special scheme, or `null` if none.
///
/// Mirrors `url::parser::default_port`.
pub fn default_port(scheme: []const u8): u16? {
    if (bytesEq(scheme, "http") || bytesEq(scheme, "ws")) {
        return 80;
    }
    if (bytesEq(scheme, "https") || bytesEq(scheme, "wss")) {
        return 443;
    }
    if (bytesEq(scheme, "ftp")) {
        return 21;
    }
    return null;
}

// ============================================================================
// Parser Context (`url-2.5.8/src/parser.rs:346-351`)
// ============================================================================

/// Parsing context distinguishing full URL parsing from component setters.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum Context {
    UrlParser,
    Setter,
    PathSegmentSetter,
}

// ============================================================================
// Pattern trait & Input cursor (`url-2.5.8/src/parser.rs:195-336`)
// ============================================================================

/// Trait for prefix patterns matched against an `Input` stream (`url::parser::Pattern` parity).
pub trait Pattern {
    /// Consumes the pattern from the front of `input`, returning `true` on match.
    pub fn split_prefix(input: *Input): bool;
}

/// A single-byte ASCII pattern implementing `Pattern`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct BytePattern {
    pub ch: u8,

    pub static fn new(ch: u8): BytePattern {
        return BytePattern { ch: ch };
    }
}

impl Pattern for BytePattern {
    pub fn split_prefix(input: *Input): bool {
        if (val := input.*.nextByte()) {
            return val == _.ch;
        }
        return false;
    }
}

/// A multi-byte string prefix pattern implementing `Pattern`.
@[Copy, Clone, Debug]
pub struct StrPattern {
    pub prefix: []const u8,

    pub static fn new(prefix: []const u8): StrPattern {
        return StrPattern { prefix: prefix };
    }
}

impl Pattern for StrPattern {
    pub fn split_prefix(input: *Input): bool {
        let i: usize = 0;
        while (i < _.prefix.len) {
            if (val := input.*.nextByte()) {
                if (val != _.prefix[i]) {
                    return false;
                }
            } else {
                return false;
            }
            i = i + 1;
        }
        return true;
    }
}

/// Result of splitting the first byte from an `Input` cursor.
@[Copy, Clone, Debug]
pub struct SplitFirstResult {
    pub first: u8?,
    pub remaining: Input,
}

/// Result of counting matching leading bytes in an `Input` cursor.
@[Copy, Clone, Debug]
pub struct CountMatchingResult {
    pub count: u32,
    pub remaining: Input,
}

/// Result of decoding the next UTF-8 code point and its raw slice from `Input`.
@[Copy, Clone, Debug]
pub struct NextUtf8Result {
    pub codepoint: u32,
    pub bytes: []const u8,
    pub ok: bool,
}

/// Streaming cursor over a URL input string that automatically skips ASCII tabs and newlines.
///
/// Mirrors `url::parser::Input<'i>` (`url-2.5.8/src/parser.rs:195-298`).
@[Copy, Clone, Debug]
pub struct Input {
    pub data: []const u8,
    pub pos: usize,

    /// Creates an `Input` without trimming leading/trailing whitespace or controls.
    pub static fn new_no_trim(input: []const u8): Input {
        return Input { data: input, pos: 0 };
    }

    /// Creates an `Input`, trimming leading and trailing ASCII tabs and newlines,
    /// and optionally logging syntax violations to `collector`.
    pub static fn new_trim_tab_and_newlines(
        original_input: []const u8,
        collector: *ViolationCollector?,
    ): Input {
        let start: usize = 0;
        let end: usize = original_input.len;
        while (start < end && isAsciiTabOrNewlineByte(original_input[start])) {
            start = start + 1;
        }
        while (end > start && isAsciiTabOrNewlineByte(original_input[end - 1])) {
            end = end - 1;
        }
        const trimmed = original_input[start..end];
        if (col := collector) {
            if (trimmed.len < original_input.len) {
                col.*.record(SyntaxViolation.C0SpaceIgnored);
            }
            let i: usize = 0;
            while (i < trimmed.len) {
                if (isAsciiTabOrNewlineByte(trimmed[i])) {
                    col.*.record(SyntaxViolation.TabOrNewlineIgnored);
                    break;
                }
                i = i + 1;
            }
        }
        return Input { data: trimmed, pos: 0 };
    }

    /// Creates an `Input`, trimming leading and trailing C0 controls and spaces (`<= 0x20`),
    /// and optionally logging syntax violations to `collector`.
    pub static fn new_trim_c0_control_and_space(
        original_input: []const u8,
        collector: *ViolationCollector?,
    ): Input {
        let start: usize = 0;
        let end: usize = original_input.len;
        while (start < end && original_input[start] <= 0x20) {
            start = start + 1;
        }
        while (end > start && original_input[end - 1] <= 0x20) {
            end = end - 1;
        }
        const trimmed = original_input[start..end];
        if (col := collector) {
            if (trimmed.len < original_input.len) {
                col.*.record(SyntaxViolation.C0SpaceIgnored);
            }
            let i: usize = 0;
            while (i < trimmed.len) {
                if (isAsciiTabOrNewlineByte(trimmed[i])) {
                    col.*.record(SyntaxViolation.TabOrNewlineIgnored);
                    break;
                }
                i = i + 1;
            }
        }
        return Input { data: trimmed, pos: 0 };
    }

    /// Returns the remaining raw unconsumed byte slice.
    pub fn asStr(): []const u8 {
        if (_.pos >= _.data.len) {
            return _.data[_.data.len.._.data.len];
        }
        return _.data[_.pos.._.data.len];
    }

    /// Returns the upper bound on remaining bytes (`Iterator::size_hint` parity).
    pub fn sizeHintMax(): usize {
        if (_.pos >= _.data.len) {
            return 0;
        }
        return _.data.len - _.pos;
    }

    /// Advances past any ASCII tab/newline bytes and returns the next byte, or `null`.
    pub fn nextByte(*_): u8? {
        while (_.pos < _.data.len) {
            const b = _.data[_.pos];
            _.pos = _.pos + 1;
            if (!isAsciiTabOrNewlineByte(b)) {
                return b;
            }
        }
        return null;
    }

    /// Decodes the next non-tab/newline UTF-8 code point and its raw byte slice.
    pub fn nextUtf8(*_): NextUtf8Result {
        while (_.pos < _.data.len) {
            const start = _.pos;
            const b0 = _.data[_.pos];
            if (b0 < 0x80) {
                _.pos = _.pos + 1;
                if (!isAsciiTabOrNewlineByte(b0)) {
                    return NextUtf8Result {
                        codepoint: b0 as u32,
                        bytes: _.data[start..(start + 1)],
                        ok: true,
                    };
                }
                continue;
            }
            let seq_len: usize = 1;
            let cp: u32 = b0 as u32;
            if ((b0 & 0xE0) == 0xC0 && _.pos + 1 < _.data.len) {
                seq_len = 2;
                cp = (((b0 & 0x1F) as u32) << 6) | ((_.data[_.pos + 1] & 0x3F) as u32);
            } else if ((b0 & 0xF0) == 0xE0 && _.pos + 2 < _.data.len) {
                seq_len = 3;
                cp = (((b0 & 0x0F) as u32) << 12)
                    | (((_.data[_.pos + 1] & 0x3F) as u32) << 6)
                    | ((_.data[_.pos + 2] & 0x3F) as u32);
            } else if ((b0 & 0xF8) == 0xF0 && _.pos + 3 < _.data.len) {
                seq_len = 4;
                cp = (((b0 & 0x07) as u32) << 18)
                    | (((_.data[_.pos + 1] & 0x3F) as u32) << 12)
                    | (((_.data[_.pos + 2] & 0x3F) as u32) << 6)
                    | ((_.data[_.pos + 3] & 0x3F) as u32);
            }
            _.pos = _.pos + seq_len;
            return NextUtf8Result {
                codepoint: cp,
                bytes: _.data[start..(start + seq_len)],
                ok: true,
            };
        }
        return NextUtf8Result {
            codepoint: 0,
            bytes: _.data[_.data.len.._.data.len],
            ok: false,
        };
    }

    /// Returns `true` if no non-tab/newline bytes remain.
    pub fn is_empty(): bool {
        let p = _.pos;
        while (p < _.data.len) {
            if (!isAsciiTabOrNewlineByte(_.data[p])) {
                return false;
            }
            p = p + 1;
        }
        return true;
    }

    /// Returns `true` if the next non-tab/newline byte equals `ch`.
    pub fn startsWithByte(ch: u8): bool {
        let p = _.pos;
        while (p < _.data.len) {
            const b = _.data[p];
            p = p + 1;
            if (!isAsciiTabOrNewlineByte(b)) {
                return b == ch;
            }
        }
        return false;
    }

    /// Returns `true` if the remaining input starts with `prefix` (skipping tabs/newlines).
    pub fn startsWithStr(prefix: []const u8): bool {
        let p = _.pos;
        let i: usize = 0;
        while (i < prefix.len) {
            let found = false;
            while (p < _.data.len) {
                const b = _.data[p];
                p = p + 1;
                if (!isAsciiTabOrNewlineByte(b)) {
                    if (b != prefix[i]) {
                        return false;
                    }
                    found = true;
                    break;
                }
            }
            if (!found) {
                return false;
            }
            i = i + 1;
        }
        return true;
    }

    /// Splits a leading byte `ch` if present, returning the remaining `Input` or `null`.
    pub fn splitPrefixByte(ch: u8): Input? {
        let rem = Input { data: _.data, pos: _.pos };
        if (val := rem.nextByte()) {
            if (val == ch) {
                return rem;
            }
        }
        return null;
    }

    /// Splits a leading string `prefix` if present, returning the remaining `Input` or `null`.
    pub fn splitPrefixStr(prefix: []const u8): Input? {
        let rem = Input { data: _.data, pos: _.pos };
        let i: usize = 0;
        while (i < prefix.len) {
            if (val := rem.nextByte()) {
                if (val != prefix[i]) {
                    return null;
                }
            } else {
                return null;
            }
            i = i + 1;
        }
        return rem;
    }

    /// Peeks and splits the first non-tab/newline byte without mutating `self`.
    pub fn splitFirst(): SplitFirstResult {
        let rem = Input { data: _.data, pos: _.pos };
        const first = rem.nextByte();
        return SplitFirstResult { first: first, remaining: rem };
    }

    /// Counts consecutive leading `/` or `\` bytes (or only `/` if `allow_backslash` is `false`).
    pub fn countMatchingSlashes(allow_backslash: bool): CountMatchingResult {
        let count: u32 = 0;
        let rem = Input { data: _.data, pos: _.pos };
        while (true) {
            let probe = Input { data: rem.data, pos: rem.pos };
            if (val := probe.nextByte()) {
                const is_match = val == 0x2F || (allow_backslash && val == 0x5C);
                if (is_match) {
                    rem = probe;
                    count = count + 1;
                    continue;
                }
            }
            return CountMatchingResult { count: count, remaining: rem };
        }
    }
}

// ============================================================================
// WHATWG URL Code Point & Windows Drive Letter Utilities (`parser.rs:1704-1836`)
// ============================================================================

/// Returns `true` if `c` is a WHATWG URL code point.
///
/// <https://url.spec.whatwg.org/#url-code-points>
pub fn is_url_code_point(c: u32): bool {
    if (c >= 0x61 && c <= 0x7A) { return true; } // a..=z
    if (c >= 0x41 && c <= 0x5A) { return true; } // A..=Z
    if (c >= 0x30 && c <= 0x39) { return true; } // 0..=9
    if (c == 0x21 || c == 0x24 || c == 0x26 || c == 0x27 || c == 0x28 || c == 0x29
        || c == 0x2A || c == 0x2B || c == 0x2C || c == 0x2D || c == 0x2E || c == 0x2F
        || c == 0x3A || c == 0x3B || c == 0x3D || c == 0x3F || c == 0x40 || c == 0x5F
        || c == 0x7E) {
        return true;
    }
    if (c >= 0x00A0 && c <= 0xD7FF) { return true; }
    if (c >= 0xE000 && c <= 0xFDCF) { return true; }
    if (c >= 0xFDF0 && c <= 0xFFFD) { return true; }
    if (c >= 0x10000 && c <= 0x1FFFD) { return true; }
    if (c >= 0x20000 && c <= 0x2FFFD) { return true; }
    if (c >= 0x30000 && c <= 0x3FFFD) { return true; }
    if (c >= 0x40000 && c <= 0x4FFFD) { return true; }
    if (c >= 0x50000 && c <= 0x5FFFD) { return true; }
    if (c >= 0x60000 && c <= 0x6FFFD) { return true; }
    if (c >= 0x70000 && c <= 0x7FFFD) { return true; }
    if (c >= 0x80000 && c <= 0x8FFFD) { return true; }
    if (c >= 0x90000 && c <= 0x9FFFD) { return true; }
    if (c >= 0xA0000 && c <= 0xAFFFD) { return true; }
    if (c >= 0xB0000 && c <= 0xBFFFD) { return true; }
    if (c >= 0xC0000 && c <= 0xCFFFD) { return true; }
    if (c >= 0xD0000 && c <= 0xDFFFD) { return true; }
    if (c >= 0xE0000 && c <= 0xEFFFD) { return true; }
    if (c >= 0xF0000 && c <= 0xFFFFD) { return true; }
    if (c >= 0x100000 && c <= 0x10FFFD) { return true; }
    return false;
}

/// Checks whether code point `c` is a valid URL code point or valid `%XX` escape,
/// recording `SyntaxViolation.PercentDecode` or `SyntaxViolation.NonUrlCodePoint` if not.
pub fn check_url_code_point(col: *ViolationCollector, c: u32, input: Input) {
    if (c == 0x25) {
        let probe = Input { data: input.data, pos: input.pos };
        let valid_hex = false;
        if (v1 := probe.nextByte()) {
            if (v2 := probe.nextByte()) {
                if (isHexDigit(v1) && isHexDigit(v2)) {
                    valid_hex = true;
                }
            }
        }
        if (!valid_hex) {
            col.*.record(SyntaxViolation.PercentDecode);
        }
    } else if (!is_url_code_point(c)) {
        col.*.record(SyntaxViolation.NonUrlCodePoint);
    }
}

/// Returns `true` if `ch` is a C0 control or ASCII space (`<= 0x20`).
pub fn c0_control_or_space(ch: u32): bool {
    return ch <= 0x20;
}

/// Returns `true` if `ch` is an ASCII alphabetic character (`A-Z` or `a-z`).
pub fn ascii_alpha(ch: u8): bool {
    return isAlpha(ch);
}

/// Converts a `usize` index to `u32`, returning `null` on overflow (`> u32::MAX`).
pub fn to_u32(i: usize): u32? {
    if (i <= 0xFFFFFFFF) {
        return i as u32;
    }
    return null;
}

/// Returns `true` if `segment` is a normalized Windows drive letter (e.g. `"C:"`).
///
/// <https://url.spec.whatwg.org/#normalized-windows-drive-letter>
pub fn is_normalized_windows_drive_letter(segment: []const u8): bool {
    return is_windows_drive_letter(segment) && segment[1] == 0x3A;
}

/// Returns `true` if `segment` is a Windows drive letter (e.g. `"C:"` or `"C|"`).
///
/// <https://url.spec.whatwg.org/#windows-drive-letter>
pub fn is_windows_drive_letter(segment: []const u8): bool {
    return segment.len == 2 && starts_with_windows_drive_letter(segment);
}

/// Returns `true` if path `s` starts with a Windows drive letter (e.g. `"/C:"` or `"/C|/"`).
pub fn path_starts_with_windows_drive_letter(s: []const u8): bool {
    if (s.len >= 3 && s[0] == 0x2F && starts_with_windows_drive_letter(s[1..s.len])) {
        if (s.len == 3) {
            return true;
        }
        const c = s[3];
        return c == 0x2F || c == 0x5C || c == 0x3F || c == 0x23;
    }
    return false;
}

/// Returns `true` if `s` starts with an ASCII letter followed by `:` or `|`.
pub fn starts_with_windows_drive_letter(s: []const u8): bool {
    return s.len >= 2 && isAlpha(s[0]) && (s[1] == 0x3A || s[1] == 0x7C);
}

/// Returns `true` if `input` starts with a Windows drive letter segment
/// (`<alpha> (':' | '|') (EOF | '/' | '\\' | '?' | '#')`).
pub fn starts_with_windows_drive_letter_segment(input: Input): bool {
    let probe = Input { data: input.data, pos: input.pos };
    if (c0 := probe.nextByte()) {
        if (c1 := probe.nextByte()) {
            if (isAlpha(c0) && (c1 == 0x3A || c1 == 0x7C)) {
                if (c2 := probe.nextByte()) {
                    return c2 == 0x2F || c2 == 0x5C || c2 == 0x3F || c2 == 0x23;
                }
                return true;
            }
        }
    }
    return false;
}

/// Fast decimal formatting of a `u16` value into a 5-byte stack buffer,
/// returning the starting index in `buf` (slice is `buf[idx..5]`).
///
/// Mirrors `fast_u16_to_str` (`url-2.5.8/src/parser.rs:1817-1836`).
pub fn fast_u16_to_str(buf: *[5]u8, value: u16): usize {
    let v = value;
    let idx: usize = 5;
    if (v == 0) {
        buf.*[4] = 48;
        return 4;
    }
    while (v > 0 && idx > 0) {
        idx = idx - 1;
        buf.*[idx] = (48 + (v % 10)) as u8;
        v = v / 10;
    }
    return idx;
}

/// Returns `true` if `seg` is a WHATWG single-dot path segment (`"."` or `"%2e"` / `"%2E"`).
pub fn isSingleDotSegment(seg: []const u8): bool {
    if (seg.len == 1 && seg[0] == 0x2E) {
        return true;
    }
    if (seg.len == 3 && seg[0] == 0x25 && seg[1] == 0x32
        && (seg[2] == 0x65 || seg[2] == 0x45)) {
        return true;
    }
    return false;
}

/// Returns `true` if `seg` is a WHATWG double-dot path segment (`".."`, `".%2e"`, `"%2e."`, `"%2e%2e"`).
pub fn isDoubleDotSegment(seg: []const u8): bool {
    if (seg.len == 2 && seg[0] == 0x2E && seg[1] == 0x2E) {
        return true;
    }
    if (seg.len == 4) {
        if (seg[0] == 0x2E && seg[1] == 0x25 && seg[2] == 0x32
            && (seg[3] == 0x65 || seg[3] == 0x45)) {
            return true;
        }
        if (seg[0] == 0x25 && seg[1] == 0x32 && (seg[2] == 0x65 || seg[2] == 0x45)
            && seg[3] == 0x2E) {
            return true;
        }
    }
    if (seg.len == 6 && seg[0] == 0x25 && seg[1] == 0x32
        && (seg[2] == 0x65 || seg[2] == 0x45) && seg[3] == 0x25
        && seg[4] == 0x32 && (seg[5] == 0x65 || seg[5] == 0x45)) {
        return true;
    }
    return false;
}
