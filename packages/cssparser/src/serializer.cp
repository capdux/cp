// Source: crates.io/cssparser (https://github.com/servo/rust-cssparser)
// CSS Syntax Level 3 serialization (1:1 port of serializer.rs).
// Reference: https://drafts.csswg.org/css-syntax/#serialization

import {
    CowRcStr,
    CssBuffer,
    isAsciiByte,
    strEq,
    strStartsWith,
} from "./cow_rc_str.cp";
import { Token, TokenKind } from "./tokenizer.cp";

/// Trait for types that can serialize themselves in CSS syntax.
///
/// Mirrors Rust `cssparser::ToCss`.
pub trait ToCss {
    /// Serialize this value in CSS syntax, writing to `dest`.
    fn toCss(dest: *CssBuffer): bool;

    /// Serialize this value in CSS syntax and return a `string`.
    fn toCssString(): string;
}

/// Lowercase hexadecimal digit table used by `hexEscape`.
const HEX_DIGITS: string = "0123456789abcdef";

/// Write an ASCII byte as a CSS hex escape sequence (`\xx ` or `\x `).
pub fn hexEscape(ascii_byte: u8, dest: *CssBuffer): bool {
    * = dest.writeByte('\\');
    if (ascii_byte > 0x0F) {
        const high = (ascii_byte >> 4) as usize;
        const low = (ascii_byte & 0x0F) as usize;
        * = dest.writeByte(HEX_DIGITS[high]);
        * = dest.writeByte(HEX_DIGITS[low]);
    } else {
        * = dest.writeByte(HEX_DIGITS[ascii_byte as usize]);
    }
    return dest.writeByte(' ');
}

/// Write a single ASCII character escaped with a leading backslash (`\c`).
pub fn charEscape(ascii_byte: u8, dest: *CssBuffer): bool {
    * = dest.writeByte('\\');
    return dest.writeByte(ascii_byte);
}

/// Format an unsigned 64-bit integer in decimal and append to `dest`.
pub fn writeUintU64(val: u64, dest: *CssBuffer): bool {
    if (val == 0) {
        return dest.writeByte('0');
    }
    let digits: [24]u8 = [0; 24];
    let count: usize = 0;
    let n = val;
    while (n > 0) {
        digits[count] = ('0' as u64 + (n % 10)) as u8;
        n = n / 10;
        count += 1;
    }
    let i: usize = count;
    while (i > 0) {
        i -= 1;
        * = dest.writeByte(digits[i]);
    }
    return true;
}

/// Format a signed 64-bit integer in decimal and append to `dest`.
pub fn writeIntI64(val: i64, dest: *CssBuffer): bool {
    if (val < 0) {
        * = dest.writeByte('-');
        if (val == -9223372036854775808) {
            return dest.writeStr("9223372036854775808");
        }
        return writeUintU64((-val) as u64, dest);
    }
    return writeUintU64(val as u64, dest);
}

/// Notation metadata returned by `writeFloatF64` / `writeFloatF32` (mirrors `dtoa_short::Notation`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct FloatNotation {
    /// Whether a decimal point (`.`) was written.
    pub decimal_point: bool,
    /// Whether scientific notation (`e`/`E`) was written.
    pub scientific: bool,
}

/// Write a finite `f64` in shortest CSS decimal form and return its `FloatNotation`.
pub fn writeFloatF64WithNotation(val: f64, dest: *CssBuffer): FloatNotation {
    if (std.math.isNan(val)) {
        * = dest.writeStr("NaN");
        return FloatNotation{ decimal_point: false, scientific: false };
    }
    if (std.math.isInf(val)) {
        if (val < 0.0) {
            * = dest.writeStr("-Infinity");
        } else {
            * = dest.writeStr("Infinity");
        }
        return FloatNotation{ decimal_point: false, scientific: false };
    }

    let v = val;
    if (v < 0.0) {
        * = dest.writeByte('-');
        v = -v;
    }
    if (v == 0.0) {
        * = dest.writeByte('0');
        return FloatNotation{ decimal_point: false, scientific: false };
    }

    // Use Zig std.fmt.bufPrint for exact shortest decimal formatting.
    let buf: [64]u8 = [0; 64];
    const formatted = std.fmt.bufPrint(buf[0..64], "{d}", .{v}) catch "0";
    let has_dot = false;
    let has_exp = false;
    let i: usize = 0;
    while (i < formatted.len) {
        const ch = formatted[i];
        if (ch == '.') {
            has_dot = true;
        } else if (ch == 'e' || ch == 'E') {
            has_exp = true;
        }
        * = dest.writeByte(ch);
        i += 1;
    }
    return FloatNotation{
        decimal_point: has_dot,
        scientific: has_exp,
    };
}

/// Write a finite `f32` in shortest CSS decimal form and return its `FloatNotation`.
pub fn writeFloatF32WithNotation(val: f32, dest: *CssBuffer): FloatNotation {
    return writeFloatF64WithNotation(val as f64, dest);
}

/// Return `true` if `val` has its IEEE-754 sign bit set (including `-0.0`).
pub fn isSignNegativeF32(val: f32): bool {
    const bits: u32 = @bitCast(val);
    return (bits & 0x8000_0000) != 0;
}

/// Return `true` if `val` has a positive IEEE-754 sign bit (including `+0.0`).
pub fn isSignPositiveF32(val: f32): bool {
    return !isSignNegativeF32(val);
}

/// Write a CSS numeric token value (preserving explicit `+`, `-0`, and `.0` for non-integers).
pub fn writeNumeric(
    value: f32,
    int_value: i32?,
    has_sign: bool,
    dest: *CssBuffer,
): bool {
    if (has_sign && isSignPositiveF32(value)) {
        * = dest.writeByte('+');
    }

    let notation = FloatNotation{ decimal_point: false, scientific: false };
    if (value == 0.0 && isSignNegativeF32(value)) {
        * = dest.writeStr("-0");
    } else {
        notation = writeFloatF32WithNotation(value, dest);
    }

    const trunc_val = @trunc(value);
    const has_no_fract = (value - trunc_val) == 0.0;
    if (int_value == null && has_no_fract && !notation.decimal_point && !notation.scientific) {
        * = dest.writeStr(".0");
    }
    return true;
}

// ============================================================================
// Migrated `impl_tocss_for_int!` and `impl_tocss_for_float!` routines
// ============================================================================

/// Serialize an `i8` in CSS syntax (migrated from `impl_tocss_for_int!(i8)`).
pub fn intI8ToCss(val: i8, dest: *CssBuffer): bool {
    return writeIntI64(val as i64, dest);
}

/// Serialize a `u8` in CSS syntax (migrated from `impl_tocss_for_int!(u8)`).
pub fn intU8ToCss(val: u8, dest: *CssBuffer): bool {
    return writeUintU64(val as u64, dest);
}

/// Serialize an `i16` in CSS syntax (migrated from `impl_tocss_for_int!(i16)`).
pub fn intI16ToCss(val: i16, dest: *CssBuffer): bool {
    return writeIntI64(val as i64, dest);
}

/// Serialize a `u16` in CSS syntax (migrated from `impl_tocss_for_int!(u16)`).
pub fn intU16ToCss(val: u16, dest: *CssBuffer): bool {
    return writeUintU64(val as u64, dest);
}

/// Serialize an `i32` in CSS syntax (migrated from `impl_tocss_for_int!(i32)`).
pub fn intI32ToCss(val: i32, dest: *CssBuffer): bool {
    return writeIntI64(val as i64, dest);
}

/// Serialize a `u32` in CSS syntax (migrated from `impl_tocss_for_int!(u32)`).
pub fn intU32ToCss(val: u32, dest: *CssBuffer): bool {
    return writeUintU64(val as u64, dest);
}

/// Serialize an `i64` in CSS syntax (migrated from `impl_tocss_for_int!(i64)`).
pub fn intI64ToCss(val: i64, dest: *CssBuffer): bool {
    return writeIntI64(val, dest);
}

/// Serialize a `u64` in CSS syntax (migrated from `impl_tocss_for_int!(u64)`).
pub fn intU64ToCss(val: u64, dest: *CssBuffer): bool {
    return writeUintU64(val, dest);
}

/// Serialize an `f32` in CSS syntax (migrated from `impl_tocss_for_float!(f32)`).
pub fn floatF32ToCss(val: f32, dest: *CssBuffer): bool {
    * = writeFloatF32WithNotation(val, dest);
    return true;
}

/// Serialize an `f64` in CSS syntax (migrated from `impl_tocss_for_float!(f64)`).
pub fn floatF64ToCss(val: f64, dest: *CssBuffer): bool {
    * = writeFloatF64WithNotation(val, dest);
    return true;
}

// ============================================================================
// Identifier, Name, URL, and String Serializers
// ============================================================================

/// Write a CSS identifier, escaping characters as necessary.
///
/// Mirrors Rust `cssparser::serialize_identifier`.
pub fn serialize_identifier(value: string, dest: *CssBuffer): bool {
    return serializeIdentifier(value, dest);
}

/// CamelCase alias of `serialize_identifier`.
pub fn serializeIdentifier(value_in: string, dest: *CssBuffer): bool {
    if (value_in.len == 0) {
        return true;
    }
    if (strStartsWith(value_in, "--")) {
        * = dest.writeStr("--");
        return serializeName(value_in[2..value_in.len], dest);
    }
    if (strEq(value_in, "-")) {
        return dest.writeStr("\\-");
    }
    let val = value_in;
    if (val[0] == '-') {
        * = dest.writeByte('-');
        val = val[1..val.len];
    }
    if (val.len > 0 && val[0] >= '0' && val[0] <= '9') {
        * = hexEscape(val[0], dest);
        val = val[1..val.len];
    }
    return serializeName(val, dest);
}

/// Write a CSS name (such as a custom property name), escaping non-name characters.
///
/// Mirrors Rust `cssparser::serialize_name`.
pub fn serialize_name(value: string, dest: *CssBuffer): bool {
    return serializeName(value, dest);
}

/// CamelCase alias of `serialize_name`.
pub fn serializeName(value: string, dest: *CssBuffer): bool {
    let chunk_start: usize = 0;
    let i: usize = 0;
    while (i < value.len) {
        const b = value[i];
        if ((b >= '0' && b <= '9')
            || (b >= 'A' && b <= 'Z')
            || (b >= 'a' && b <= 'z')
            || b == '_'
            || b == '-'
            || !isAsciiByte(b))
        {
            i += 1;
            continue;
        }
        * = dest.writeStr(value[chunk_start..i]);
        if (b == 0) {
            * = dest.writeChar(0xFFFD);
        } else if ((b >= 0x01 && b <= 0x1F) || b == 0x7F) {
            * = hexEscape(b, dest);
        } else {
            * = charEscape(b, dest);
        }
        chunk_start = i + 1;
        i += 1;
    }
    return dest.writeStr(value[chunk_start..value.len]);
}

/// Write an unquoted CSS `url(...)` payload, escaping whitespace, controls, quotes, and parens.
pub fn serializeUnquotedUrl(value: string, dest: *CssBuffer): bool {
    let chunk_start: usize = 0;
    let i: usize = 0;
    while (i < value.len) {
        const b = value[i];
        if (b <= ' ' || b == 0x7F) {
            * = dest.writeStr(value[chunk_start..i]);
            * = hexEscape(b, dest);
            chunk_start = i + 1;
        } else if (b == '(' || b == ')' || b == '"' || b == '\'' || b == '\\') {
            * = dest.writeStr(value[chunk_start..i]);
            * = charEscape(b, dest);
            chunk_start = i + 1;
        }
        i += 1;
    }
    return dest.writeStr(value[chunk_start..value.len]);
}

/// A writer adapter that escapes text for writing as a double-quoted CSS string.
/// Quotes are not included.
///
/// Mirrors Rust `cssparser::CssStringWriter`.
pub struct CssStringWriter {
    /// Underlying output buffer.
    pub inner: *CssBuffer,

    /// Wrap a `CssBuffer` to create a `CssStringWriter`.
    pub static fn new(inner: *CssBuffer): CssStringWriter {
        return CssStringWriter{ inner: inner };
    }

    /// Write `s` into the underlying buffer with CSS string escaping applied.
    pub fn writeStr(*_, s: string): bool {
        let chunk_start: usize = 0;
        let i: usize = 0;
        while (i < s.len) {
            const b = s[i];
            if (b == '"') {
                * = _.inner.writeStr(s[chunk_start..i]);
                * = _.inner.writeStr("\\\"");
                chunk_start = i + 1;
            } else if (b == '\\') {
                * = _.inner.writeStr(s[chunk_start..i]);
                * = _.inner.writeStr("\\\\");
                chunk_start = i + 1;
            } else if (b == 0) {
                * = _.inner.writeStr(s[chunk_start..i]);
                * = _.inner.writeChar(0xFFFD);
                chunk_start = i + 1;
            } else if ((b >= 0x01 && b <= 0x1F) || b == 0x7F) {
                * = _.inner.writeStr(s[chunk_start..i]);
                * = hexEscape(b, _.inner);
                chunk_start = i + 1;
            }
            i += 1;
        }
        return _.inner.writeStr(s[chunk_start..s.len]);
    }
}

/// Write a double-quoted CSS string token, escaping content as necessary.
///
/// Mirrors Rust `cssparser::serialize_string`.
pub fn serialize_string(value: string, dest: *CssBuffer): bool {
    return serializeString(value, dest);
}

/// CamelCase alias of `serialize_string`.
pub fn serializeString(value: string, dest: *CssBuffer): bool {
    * = dest.writeByte('"');
    let writer = CssStringWriter.new(dest);
    * = writer.writeStr(value);
    return dest.writeByte('"');
}

// ============================================================================
// impl ToCss for Token
// ============================================================================

impl ToCss for Token {
    pub fn toCss(dest: *CssBuffer): bool {
        return switch (_.kind) {
            .Ident => serializeIdentifier(_.text.asStr(), dest),
            .AtKeyword => {
                * = dest.writeByte('@');
                return serializeIdentifier(_.text.asStr(), dest);
            },
            .Hash => {
                * = dest.writeByte('#');
                return serializeName(_.text.asStr(), dest);
            },
            .IDHash => {
                * = dest.writeByte('#');
                return serializeIdentifier(_.text.asStr(), dest);
            },
            .QuotedString => serializeString(_.text.asStr(), dest),
            .UnquotedUrl => {
                * = dest.writeStr("url(");
                * = serializeUnquotedUrl(_.text.asStr(), dest);
                return dest.writeByte(')');
            },
            .Delim => dest.writeChar(_.delim),
            .Number => writeNumeric(_.value, _.int_value, _.has_sign, dest),
            .Percentage => {
                * = writeNumeric(_.value * 100.0, _.int_value, _.has_sign, dest);
                return dest.writeByte('%');
            },
            .Dimension => {
                * = writeNumeric(_.value, _.int_value, _.has_sign, dest);
                const unit = _.text.asStr();
                if (strEq(unit, "e")
                    || strEq(unit, "E")
                    || strStartsWith(unit, "e-")
                    || strStartsWith(unit, "E-"))
                {
                    * = dest.writeStr("\\65 ");
                    return serializeName(unit[1..unit.len], dest);
                }
                return serializeIdentifier(unit, dest);
            },
            .WhiteSpace => dest.writeStr(_.text.asStr()),
            .Comment => {
                * = dest.writeStr("/*");
                * = dest.writeStr(_.text.asStr());
                return dest.writeStr("*/");
            },
            .Colon => dest.writeByte(':'),
            .Semicolon => dest.writeByte(';'),
            .Comma => dest.writeByte(','),
            .IncludeMatch => dest.writeStr("~="),
            .DashMatch => dest.writeStr("|="),
            .PrefixMatch => dest.writeStr("^="),
            .SuffixMatch => dest.writeStr("$="),
            .SubstringMatch => dest.writeStr("*="),
            .CDO => dest.writeStr("<!--"),
            .CDC => dest.writeStr("-->"),
            .Function => {
                * = serializeIdentifier(_.text.asStr(), dest);
                return dest.writeByte('(');
            },
            .ParenthesisBlock => dest.writeByte('('),
            .SquareBracketBlock => dest.writeByte('['),
            .CurlyBracketBlock => dest.writeByte('{'),
            .BadUrl => {
                * = dest.writeStr("url(");
                * = dest.writeStr(_.text.asStr());
                return dest.writeByte(')');
            },
            .BadString => {
                * = dest.writeByte('"');
                let writer = CssStringWriter.new(dest);
                return writer.writeStr(_.text.asStr());
            },
            .CloseParenthesis => dest.writeByte(')'),
            .CloseSquareBracket => dest.writeByte(']'),
            .CloseCurlyBracket => dest.writeByte('}'),
        };
    }

    pub fn toCssString(): string {
        let buf = CssBuffer.new();
        * = _.toCss(*buf);
        return buf.asStr();
    }
}

// ============================================================================
// TokenSerializationType (CSS Syntax Level 3 §9 Serialization Separator Table)
// ============================================================================

/// A category of CSS token used to determine when an empty comment `/**/` must
/// be inserted between two adjacent tokens during serialization so that they do
/// not re-parse as a single token.
///
/// Mirrors Rust `cssparser::TokenSerializationType`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum TokenSerializationType: u8 {
    /// No token serialization type (e.g. before the start of input).
    Nothing = 0,
    /// `<whitespace-token>`
    WhiteSpace = 1,
    /// `<at-keyword-token>` or `<hash-token>` (unrestricted or ID)
    AtKeywordOrHash = 2,
    /// `<number-token>`
    Number = 3,
    /// `<dimension-token>`
    Dimension = 4,
    /// `<percentage-token>`
    Percentage = 5,
    /// `<url-token>` or `<bad-url-token>`
    UrlOrBadUrl = 6,
    /// `<function-token>`
    Function = 7,
    /// `<ident-token>`
    Ident = 8,
    /// `-->` `<CDC-token>`
    CDC = 9,
    /// `|=` `<dash-match-token>`
    DashMatch = 10,
    /// `*=` `<substring-match-token>`
    SubstringMatch = 11,
    /// `<(-token>`
    OpenParen = 12,
    /// `#` `<delim-token>`
    DelimHash = 13,
    /// `@` `<delim-token>`
    DelimAt = 14,
    /// `.` or `+` `<delim-token>`
    DelimDotOrPlus = 15,
    /// `-` `<delim-token>`
    DelimMinus = 16,
    /// `?` `<delim-token>`
    DelimQuestion = 17,
    /// `$`, `^`, or `~` `<delim-token>`
    DelimAssorted = 18,
    /// `=` `<delim-token>`
    DelimEquals = 19,
    /// `|` `<delim-token>`
    DelimBar = 20,
    /// `/` `<delim-token>`
    DelimSlash = 21,
    /// `*` `<delim-token>`
    DelimAsterisk = 22,
    /// `%` `<delim-token>`
    DelimPercent = 23,
    /// Any other token.
    Other = 24,

    /// Return the default `TokenSerializationType.Nothing`.
    pub static fn nothing(): TokenSerializationType {
        return TokenSerializationType.Nothing;
    }

    /// If this value is `TokenSerializationType.Nothing`, set it to `new_value`.
    pub fn setIfNothing(*_, new_value: TokenSerializationType) {
        if (_.* == TokenSerializationType.Nothing) {
            _.* = new_value;
        }
    }

    /// Return `true` if, when a token of category `self` is serialized directly
    /// before a token of category `other` with no whitespace in between, an empty
    /// comment `/**/` needs to be inserted between them.
    ///
    /// See https://drafts.csswg.org/css-syntax/#serialization
    /// and https://github.com/w3c/csswg-drafts/issues/4088.
    pub fn needsSeparatorWhenBefore(other: TokenSerializationType): bool {
        return switch (_) {
            .Ident => other == TokenSerializationType.Ident
                || other == TokenSerializationType.Function
                || other == TokenSerializationType.UrlOrBadUrl
                || other == TokenSerializationType.DelimMinus
                || other == TokenSerializationType.Number
                || other == TokenSerializationType.Percentage
                || other == TokenSerializationType.Dimension
                || other == TokenSerializationType.CDC
                || other == TokenSerializationType.OpenParen,
            .AtKeywordOrHash, .Dimension => other == TokenSerializationType.Ident
                || other == TokenSerializationType.Function
                || other == TokenSerializationType.UrlOrBadUrl
                || other == TokenSerializationType.DelimMinus
                || other == TokenSerializationType.Number
                || other == TokenSerializationType.Percentage
                || other == TokenSerializationType.Dimension
                || other == TokenSerializationType.CDC,
            .DelimHash, .DelimMinus => other == TokenSerializationType.Ident
                || other == TokenSerializationType.Function
                || other == TokenSerializationType.UrlOrBadUrl
                || other == TokenSerializationType.DelimMinus
                || other == TokenSerializationType.Number
                || other == TokenSerializationType.Percentage
                || other == TokenSerializationType.Dimension,
            .Number => other == TokenSerializationType.Ident
                || other == TokenSerializationType.Function
                || other == TokenSerializationType.UrlOrBadUrl
                || other == TokenSerializationType.DelimMinus
                || other == TokenSerializationType.Number
                || other == TokenSerializationType.Percentage
                || other == TokenSerializationType.DelimPercent
                || other == TokenSerializationType.Dimension,
            .DelimAt => other == TokenSerializationType.Ident
                || other == TokenSerializationType.Function
                || other == TokenSerializationType.UrlOrBadUrl
                || other == TokenSerializationType.DelimMinus,
            .DelimDotOrPlus => other == TokenSerializationType.Number
                || other == TokenSerializationType.Percentage
                || other == TokenSerializationType.Dimension,
            .DelimAssorted, .DelimAsterisk => other == TokenSerializationType.DelimEquals,
            .DelimBar => other == TokenSerializationType.DelimEquals
                || other == TokenSerializationType.DelimBar
                || other == TokenSerializationType.DashMatch,
            .DelimSlash => other == TokenSerializationType.DelimAsterisk
                || other == TokenSerializationType.SubstringMatch,
            else => false,
        };
    }
}

/// Categorize a `Token` into its `TokenSerializationType`.
///
/// Mirrors Rust `Token::serialization_type(&self)`.
pub fn tokenSerializationType(token: Token): TokenSerializationType {
    return switch (token.kind) {
        .Ident => TokenSerializationType.Ident,
        .AtKeyword, .Hash, .IDHash => TokenSerializationType.AtKeywordOrHash,
        .UnquotedUrl, .BadUrl => TokenSerializationType.UrlOrBadUrl,
        .Delim => switch (token.delim) {
            '#' => TokenSerializationType.DelimHash,
            '@' => TokenSerializationType.DelimAt,
            '.', '+' => TokenSerializationType.DelimDotOrPlus,
            '-' => TokenSerializationType.DelimMinus,
            '?' => TokenSerializationType.DelimQuestion,
            '$', '^', '~' => TokenSerializationType.DelimAssorted,
            '%' => TokenSerializationType.DelimPercent,
            '=' => TokenSerializationType.DelimEquals,
            '|' => TokenSerializationType.DelimBar,
            '/' => TokenSerializationType.DelimSlash,
            '*' => TokenSerializationType.DelimAsterisk,
            else => TokenSerializationType.Other,
        },
        .Number => TokenSerializationType.Number,
        .Percentage => TokenSerializationType.Percentage,
        .Dimension => TokenSerializationType.Dimension,
        .WhiteSpace => TokenSerializationType.WhiteSpace,
        .Comment => TokenSerializationType.DelimSlash,
        .DashMatch => TokenSerializationType.DashMatch,
        .SubstringMatch => TokenSerializationType.SubstringMatch,
        .CDC => TokenSerializationType.CDC,
        .Function => TokenSerializationType.Function,
        .ParenthesisBlock => TokenSerializationType.OpenParen,
        else => TokenSerializationType.Other,
    };
}
