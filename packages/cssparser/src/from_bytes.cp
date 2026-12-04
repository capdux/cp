// Source: crates.io/cssparser (https://github.com/servo/rust-cssparser)
// Stylesheet character encoding detection from raw byte streams (CSS Syntax Level 3 §3.2).

import {
    asciiLowerByte,
    bytesEqIgnoreAsciiCase,
    bytesStartsWith,
} from "./cow_rc_str.cp";

/// Standard WHATWG / CSS character encodings supported by `DefaultEncodingSupport`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum CssEncoding: u8 {
    /// UTF-8 encoding (default fallback per CSS Syntax Level 3).
    Utf8 = 0,
    /// UTF-16 Big-Endian encoding.
    Utf16Be = 1,
    /// UTF-16 Little-Endian encoding.
    Utf16Le = 2,
    /// Windows-1252 / Latin-1 superset encoding.
    Windows1252 = 3,
    /// ISO-8859-2 (Central European) encoding.
    Iso8859_2 = 4,
    /// ISO-8859-15 (Western European with Euro sign) encoding.
    Iso8859_15 = 5,
    /// Shift_JIS Japanese encoding.
    ShiftJis = 6,
    /// EUC-JP Japanese encoding.
    EucJp = 7,
    /// GB18030 / GBK Simplified Chinese encoding.
    Gb18030 = 8,
    /// Big5 Traditional Chinese encoding.
    Big5 = 9,
    /// EUC-KR Korean encoding.
    EucKr = 10,
    /// KOI8-R Cyrillic encoding.
    Koi8R = 11,
    /// Windows-1251 Cyrillic encoding.
    Windows1251 = 12,

    /// Return the canonical WHATWG encoding name.
    pub fn name(): string {
        return switch (_) {
            .Utf8 => "utf-8",
            .Utf16Be => "utf-16be",
            .Utf16Le => "utf-16le",
            .Windows1252 => "windows-1252",
            .Iso8859_2 => "iso-8859-2",
            .Iso8859_15 => "iso-8859-15",
            .ShiftJis => "shift_jis",
            .EucJp => "euc-jp",
            .Gb18030 => "gb18030",
            .Big5 => "big5",
            .EucKr => "euc-kr",
            .Koi8R => "koi8-r",
            .Windows1251 => "windows-1251",
        };
    }

    /// Return `true` if this encoding is UTF-16BE or UTF-16LE.
    pub fn isUtf16(): bool {
        return _ == CssEncoding.Utf16Be || _ == CssEncoding.Utf16Le;
    }

    /// Return `true` if this encoding is UTF-8.
    pub fn isUtf8(): bool {
        return _ == CssEncoding.Utf8;
    }
}

/// Abstraction for avoiding a hard dependency from `cssparser` to an encoding library.
///
/// Mirrors Rust `cssparser::EncodingSupport`.
pub trait EncodingSupport {
    /// Resolve an ASCII encoding label (per WHATWG Encoding Standard) to a `CssEncoding`.
    fn fromLabel(ascii_label: []const u8): CssEncoding?;

    /// Return the UTF-8 encoding.
    fn utf8(): CssEncoding;

    /// Return `true` if `encoding` is UTF-16BE or UTF-16LE.
    fn isUtf16BeOrLe(encoding: CssEncoding): bool;
}

/// Trait for types that can determine or decode CSS stylesheet byte streams.
///
/// Provides a high-level interface on top of `EncodingSupport` for BOM sniffing,
/// `@charset` extraction, and stylesheet encoding resolution.
pub trait FromBytes {
    /// Determine the character encoding of a raw CSS byte stream.
    fn detectEncoding(
        css_bytes: []const u8,
        protocol_encoding_label: ([]const u8)?,
        environment_encoding: CssEncoding?,
    ): CssEncoding;

    /// Return the byte length of any leading Byte Order Mark (BOM) in `css_bytes`.
    fn bomLength(css_bytes: []const u8): usize;
}

/// Built-in WHATWG encoding label resolver implementing `EncodingSupport` and `FromBytes`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct DefaultEncodingSupport {
    /// Whether BOM sniffing is enabled before checking protocol/charset headers.
    pub sniff_bom: bool,

    /// Create a default encoding support instance with BOM sniffing enabled.
    pub static fn new(): DefaultEncodingSupport {
        return DefaultEncodingSupport{ sniff_bom: true };
    }
}

/// Trim leading and trailing ASCII whitespace (`\t`, `\n`, `\x0C`, `\r`, `' '`) from a byte slice.
pub fn trimAsciiWhitespaceBytes(label: []const u8): []const u8 {
    let start: usize = 0;
    let end: usize = label.len;
    while (start < end && isEncodingWhitespace(label[start])) {
        start += 1;
    }
    while (end > start && isEncodingWhitespace(label[end - 1])) {
        end -= 1;
    }
    return label[start..end];
}

fn isEncodingWhitespace(b: u8): bool {
    return b == 0x09 || b == 0x0A || b == 0x0C || b == 0x0D || b == 0x20;
}

/// Resolve a WHATWG encoding label (ASCII case-insensitive, trimmed) to a `CssEncoding`.
///
/// Reference: https://encoding.spec.whatwg.org/#concept-encoding-get
pub fn lookupEncodingLabel(raw_label: []const u8): CssEncoding? {
    const label = trimAsciiWhitespaceBytes(raw_label);
    if (label.len == 0) {
        return null;
    }
    if (bytesEqIgnoreAsciiCase(label, "utf-8")
        || bytesEqIgnoreAsciiCase(label, "utf8")
        || bytesEqIgnoreAsciiCase(label, "unicode-1-1-utf-8")
        || bytesEqIgnoreAsciiCase(label, "unicode11utf8")
        || bytesEqIgnoreAsciiCase(label, "unicode20utf8")
        || bytesEqIgnoreAsciiCase(label, "x-unicode20utf8"))
    {
        return CssEncoding.Utf8;
    }
    if (bytesEqIgnoreAsciiCase(label, "utf-16be")
        || bytesEqIgnoreAsciiCase(label, "unicodefffe"))
    {
        return CssEncoding.Utf16Be;
    }
    if (bytesEqIgnoreAsciiCase(label, "utf-16le")
        || bytesEqIgnoreAsciiCase(label, "utf-16")
        || bytesEqIgnoreAsciiCase(label, "ucs-2")
        || bytesEqIgnoreAsciiCase(label, "iso-10646-ucs-2")
        || bytesEqIgnoreAsciiCase(label, "csunicode")
        || bytesEqIgnoreAsciiCase(label, "unicode")
        || bytesEqIgnoreAsciiCase(label, "unicodefeff"))
    {
        return CssEncoding.Utf16Le;
    }
    if (bytesEqIgnoreAsciiCase(label, "windows-1252")
        || bytesEqIgnoreAsciiCase(label, "cp1252")
        || bytesEqIgnoreAsciiCase(label, "x-cp1252")
        || bytesEqIgnoreAsciiCase(label, "ascii")
        || bytesEqIgnoreAsciiCase(label, "us-ascii")
        || bytesEqIgnoreAsciiCase(label, "ansi_x3.4-1968")
        || bytesEqIgnoreAsciiCase(label, "latin1")
        || bytesEqIgnoreAsciiCase(label, "iso-8859-1")
        || bytesEqIgnoreAsciiCase(label, "iso8859-1")
        || bytesEqIgnoreAsciiCase(label, "iso88591")
        || bytesEqIgnoreAsciiCase(label, "iso_8859-1")
        || bytesEqIgnoreAsciiCase(label, "iso_8859-1:1987")
        || bytesEqIgnoreAsciiCase(label, "l1")
        || bytesEqIgnoreAsciiCase(label, "cp819")
        || bytesEqIgnoreAsciiCase(label, "ibm819"))
    {
        return CssEncoding.Windows1252;
    }
    if (bytesEqIgnoreAsciiCase(label, "iso-8859-2")
        || bytesEqIgnoreAsciiCase(label, "iso8859-2")
        || bytesEqIgnoreAsciiCase(label, "iso88592")
        || bytesEqIgnoreAsciiCase(label, "latin2")
        || bytesEqIgnoreAsciiCase(label, "l2"))
    {
        return CssEncoding.Iso8859_2;
    }
    if (bytesEqIgnoreAsciiCase(label, "iso-8859-15")
        || bytesEqIgnoreAsciiCase(label, "iso8859-15")
        || bytesEqIgnoreAsciiCase(label, "iso885915")
        || bytesEqIgnoreAsciiCase(label, "latin9")
        || bytesEqIgnoreAsciiCase(label, "l9"))
    {
        return CssEncoding.Iso8859_15;
    }
    if (bytesEqIgnoreAsciiCase(label, "shift_jis")
        || bytesEqIgnoreAsciiCase(label, "shift-jis")
        || bytesEqIgnoreAsciiCase(label, "sjis")
        || bytesEqIgnoreAsciiCase(label, "csshiftjis")
        || bytesEqIgnoreAsciiCase(label, "ms932")
        || bytesEqIgnoreAsciiCase(label, "ms_kanji")
        || bytesEqIgnoreAsciiCase(label, "x-sjis"))
    {
        return CssEncoding.ShiftJis;
    }
    if (bytesEqIgnoreAsciiCase(label, "euc-jp")
        || bytesEqIgnoreAsciiCase(label, "cseucpkdfmtjapanese")
        || bytesEqIgnoreAsciiCase(label, "x-euc-jp"))
    {
        return CssEncoding.EucJp;
    }
    if (bytesEqIgnoreAsciiCase(label, "gb18030")
        || bytesEqIgnoreAsciiCase(label, "gbk")
        || bytesEqIgnoreAsciiCase(label, "gb2312")
        || bytesEqIgnoreAsciiCase(label, "gb_2312")
        || bytesEqIgnoreAsciiCase(label, "gb_2312-80")
        || bytesEqIgnoreAsciiCase(label, "chinese")
        || bytesEqIgnoreAsciiCase(label, "csgb2312")
        || bytesEqIgnoreAsciiCase(label, "x-gbk"))
    {
        return CssEncoding.Gb18030;
    }
    if (bytesEqIgnoreAsciiCase(label, "big5")
        || bytesEqIgnoreAsciiCase(label, "big5-hkscs")
        || bytesEqIgnoreAsciiCase(label, "cn-big5")
        || bytesEqIgnoreAsciiCase(label, "csbig5")
        || bytesEqIgnoreAsciiCase(label, "x-x-big5"))
    {
        return CssEncoding.Big5;
    }
    if (bytesEqIgnoreAsciiCase(label, "euc-kr")
        || bytesEqIgnoreAsciiCase(label, "cseuckr")
        || bytesEqIgnoreAsciiCase(label, "csksc56011987")
        || bytesEqIgnoreAsciiCase(label, "korean")
        || bytesEqIgnoreAsciiCase(label, "ks_c_5601-1987")
        || bytesEqIgnoreAsciiCase(label, "ks_c_5601-1989")
        || bytesEqIgnoreAsciiCase(label, "ksc5601")
        || bytesEqIgnoreAsciiCase(label, "ksc_5601")
        || bytesEqIgnoreAsciiCase(label, "windows-949"))
    {
        return CssEncoding.EucKr;
    }
    if (bytesEqIgnoreAsciiCase(label, "koi8-r")
        || bytesEqIgnoreAsciiCase(label, "koi")
        || bytesEqIgnoreAsciiCase(label, "koi8")
        || bytesEqIgnoreAsciiCase(label, "koi8_r")
        || bytesEqIgnoreAsciiCase(label, "cskoi8r"))
    {
        return CssEncoding.Koi8R;
    }
    if (bytesEqIgnoreAsciiCase(label, "windows-1251")
        || bytesEqIgnoreAsciiCase(label, "cp1251")
        || bytesEqIgnoreAsciiCase(label, "x-cp1251"))
    {
        return CssEncoding.Windows1251;
    }
    return null;
}

impl EncodingSupport for DefaultEncodingSupport {
    pub fn fromLabel(ascii_label: []const u8): CssEncoding? {
        return lookupEncodingLabel(ascii_label);
    }

    pub fn utf8(): CssEncoding {
        return CssEncoding.Utf8;
    }

    pub fn isUtf16BeOrLe(encoding: CssEncoding): bool {
        return encoding == CssEncoding.Utf16Be || encoding == CssEncoding.Utf16Le;
    }
}

impl FromBytes for DefaultEncodingSupport {
    pub fn detectEncoding(
        css_bytes: []const u8,
        protocol_encoding_label: ([]const u8)?,
        environment_encoding: CssEncoding?,
    ): CssEncoding {
        if (_.sniff_bom) {
            if (bom_enc := detectBomEncoding(css_bytes)) {
                return bom_enc;
            }
        }
        return stylesheetEncoding(css_bytes, protocol_encoding_label, environment_encoding);
    }

    pub fn bomLength(css_bytes: []const u8): usize {
        if (css_bytes.len >= 3 && css_bytes[0] == 0xEF && css_bytes[1] == 0xBB && css_bytes[2] == 0xBF) {
            return 3;
        }
        if (css_bytes.len >= 2) {
            if ((css_bytes[0] == 0xFE && css_bytes[1] == 0xFF)
                || (css_bytes[0] == 0xFF && css_bytes[1] == 0xFE))
            {
                return 2;
            }
        }
        return 0;
    }
}

/// Detect a UTF-8, UTF-16BE, or UTF-16LE Byte Order Mark at the start of `css_bytes`.
pub fn detectBomEncoding(css_bytes: []const u8): CssEncoding? {
    if (css_bytes.len >= 3 && css_bytes[0] == 0xEF && css_bytes[1] == 0xBB && css_bytes[2] == 0xBF) {
        return CssEncoding.Utf8;
    }
    if (css_bytes.len >= 2) {
        if (css_bytes[0] == 0xFE && css_bytes[1] == 0xFF) {
            return CssEncoding.Utf16Be;
        }
        if (css_bytes[0] == 0xFF && css_bytes[1] == 0xFE) {
            return CssEncoding.Utf16Le;
        }
    }
    return null;
}

/// Strip a leading UTF-8 BOM (`EF BB BF`) if present, returning the remaining slice.
pub fn stripUtf8Bom(css_bytes: []const u8): []const u8 {
    if (css_bytes.len >= 3 && css_bytes[0] == 0xEF && css_bytes[1] == 0xBB && css_bytes[2] == 0xBF) {
        return css_bytes[3..css_bytes.len];
    }
    return css_bytes;
}

/// Extract the raw encoding label bytes from an exact leading `@charset "...";` rule, if present.
///
/// Per CSS Syntax Level 3 §3.2, the rule must begin at byte 0 with the exact ASCII bytes
/// `@charset "` followed by the label and immediately closed by `";` within the first 1024 bytes.
pub fn parseCharsetRuleLabel(css_bytes: []const u8): ([]const u8)? {
    const prefix = "@charset \"";
    if (!bytesStartsWith(css_bytes, prefix)) {
        return null;
    }
    const max_scan = if (css_bytes.len < 1024) css_bytes.len else 1024;
    let i: usize = prefix.len;
    while (i < max_scan) {
        if (css_bytes[i] == '"') {
            if (i + 1 < css_bytes.len && css_bytes[i + 1] == ';') {
                return css_bytes[prefix.len..i];
            }
            return null;
        }
        i += 1;
    }
    return null;
}

/// Determine the character encoding of a CSS stylesheet.
///
/// Mirrors Rust `cssparser::stylesheet_encoding`.
///
/// Follows https://drafts.csswg.org/css-syntax/#the-input-byte-stream:
/// 1. If `protocol_encoding_label` resolves to a known encoding, return it.
/// 2. If `css` begins with `@charset "<label>";` and `<label>` resolves to a known encoding,
///    return UTF-8 if it is UTF-16BE/LE, otherwise return that encoding.
/// 3. Otherwise, return `environment_encoding` if provided, or UTF-8 as fallback.
pub fn stylesheet_encoding(
    css: []const u8,
    protocol_encoding_label: ([]const u8)?,
    environment_encoding: CssEncoding?,
): CssEncoding {
    return stylesheetEncoding(css, protocol_encoding_label, environment_encoding);
}

/// CamelCase alias of `stylesheet_encoding`.
pub fn stylesheetEncoding(
    css: []const u8,
    protocol_encoding_label: ([]const u8)?,
    environment_encoding: CssEncoding?,
): CssEncoding {
    if (proto_label := protocol_encoding_label) {
        if (proto_enc := lookupEncodingLabel(proto_label)) {
            return proto_enc;
        }
    }

    if (charset_label := parseCharsetRuleLabel(css)) {
        if (charset_enc := lookupEncodingLabel(charset_label)) {
            if (charset_enc == CssEncoding.Utf16Be || charset_enc == CssEncoding.Utf16Le) {
                return CssEncoding.Utf8;
            }
            return charset_enc;
        }
    }

    if (env_enc := environment_encoding) {
        return env_enc;
    }
    return CssEncoding.Utf8;
}
