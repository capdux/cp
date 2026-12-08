// packages/askama-parser/src/literal.cp — Numeric, string, and character literal parsing (mirrors askama_parser::lib.rs literal parsers)
const std = @import("std");
import {
    Span,
    ParseError,
    ParseErrorKind,
    isAsciiDigit,
    isAsciiHexDigit,
} from "./span.cp";

/// Integer type suffix (mirrors `askama_parser::IntKind`).
pub enum IntKind {
    I8,
    I16,
    I32,
    I64,
    I128,
    Isize,
    U8,
    U16,
    U32,
    U64,
    U128,
    Usize,

    pub static fn fromStr(s: []const u8): IntKind? {
        if (std.mem.eql(u8, s, "i8")) return .I8;
        if (std.mem.eql(u8, s, "i16")) return .I16;
        if (std.mem.eql(u8, s, "i32")) return .I32;
        if (std.mem.eql(u8, s, "i64")) return .I64;
        if (std.mem.eql(u8, s, "i128")) return .I128;
        if (std.mem.eql(u8, s, "isize")) return .Isize;
        if (std.mem.eql(u8, s, "u8")) return .U8;
        if (std.mem.eql(u8, s, "u16")) return .U16;
        if (std.mem.eql(u8, s, "u32")) return .U32;
        if (std.mem.eql(u8, s, "u64")) return .U64;
        if (std.mem.eql(u8, s, "u128")) return .U128;
        if (std.mem.eql(u8, s, "usize")) return .Usize;
        return null;
    }

    pub fn asStr(): []const u8 {
        return switch (_) {
            .I8 => "i8",
            .I16 => "i16",
            .I32 => "i32",
            .I64 => "i64",
            .I128 => "i128",
            .Isize => "isize",
            .U8 => "u8",
            .U16 => "u16",
            .U32 => "u32",
            .U64 => "u64",
            .U128 => "u128",
            .Usize => "usize",
        };
    }

    pub fn isSigned(): bool {
        return switch (_) {
            .I8, .I16, .I32, .I64, .I128, .Isize => true,
            else => false,
        };
    }
}

/// Float type suffix (mirrors `askama_parser::FloatKind`).
pub enum FloatKind {
    F16,
    F32,
    F64,
    F128,

    pub static fn fromStr(s: []const u8): FloatKind? {
        if (std.mem.eql(u8, s, "f16")) return .F16;
        if (std.mem.eql(u8, s, "f32")) return .F32;
        if (std.mem.eql(u8, s, "f64")) return .F64;
        if (std.mem.eql(u8, s, "f128")) return .F128;
        return null;
    }

    pub fn asStr(): []const u8 {
        return switch (_) {
            .F16 => "f16",
            .F32 => "f32",
            .F64 => "f64",
            .F128 => "f128",
        };
    }
}

/// Numeric literal category (`Int` vs `Float`).
pub enum NumKind {
    Int,
    Float,
}

/// Parsed numeric literal (mirrors `askama_parser::Num<'a>`).
pub struct NumLit {
    pub kind: NumKind,
    pub raw: []const u8,
    pub intSuffix: IntKind?,
    pub floatSuffix: FloatKind?,
    pub radix: u8,
    pub span: Span,

    pub fn isFloat(): bool {
        return _.kind == .Float;
    }

    pub fn isInt(): bool {
        return _.kind == .Int;
    }

    /// Parse the integer literal value as `u64` (ignoring `_` separators and radix prefix).
    pub fn toU64(): u64? {
        if (_.kind != .Int) return null;
        let start: usize = 0;
        if (_.raw.len >= 2 and _.raw[0] == '0') {
            if (_.raw[1] == 'x' or _.raw[1] == 'X' or _.raw[1] == 'o' or _.raw[1] == 'O' or _.raw[1] == 'b' or _.raw[1] == 'B') {
                start = 2;
            }
        }
        let acc: u64 = 0;
        let hasDigits = false;
        let i = start;
        while (i < _.raw.len) {
            const c = _.raw[i];
            if (c == '_') {
                i += 1;
                continue;
            }
            const digit = digitValue(c) orelse return null;
            if (digit >= _.radix) return null;
            const mulRes = @mulWithOverflow(acc, @as(u64, _.radix));
            if (mulRes[1] != 0) return null;
            const addRes = @addWithOverflow(mulRes[0], @as(u64, digit));
            if (addRes[1] != 0) return null;
            acc = addRes[0];
            hasDigits = true;
            i += 1;
        }
        if (!hasDigits) return null;
        return acc;
    }
}

fn digitValue(c: u8): u8? {
    if (c >= '0' and c <= '9') return c - '0';
    if (c >= 'a' and c <= 'f') return c - 'a' + 10;
    if (c >= 'A' and c <= 'F') return c - 'A' + 10;
    return null;
}

/// String literal prefix (`b"..."` or `c"..."`).
/// Mirrors `askama_parser::StrPrefix`.
pub enum StrPrefix {
    Binary,
    CLike,

    pub fn asChar(): u8 {
        return switch (_) {
            .Binary => 'b',
            .CLike => 'c',
        };
    }
}

/// Parsed string literal (mirrors `askama_parser::StrLit<'a>`).
pub struct StrLit {
    pub prefix: StrPrefix?,
    pub content: []const u8,
    pub rawHashes: usize,
    pub isRaw: bool,
    pub span: Span,

    pub fn isBinary(): bool {
        if (p := _.prefix) return p == .Binary;
        return false;
    }

    pub fn isCLike(): bool {
        if (p := _.prefix) return p == .CLike;
        return false;
    }
}

/// Character literal prefix (`b'...'`).
/// Mirrors `askama_parser::CharPrefix`.
pub enum CharPrefix {
    Binary,
}

/// Parsed character literal (mirrors `askama_parser::CharLit<'a>`).
pub struct CharLit {
    pub prefix: CharPrefix?,
    pub content: []const u8,
    pub span: Span,
}

/// Result of parsing a numeric literal.
pub struct NumParseResult {
    pub lit: NumLit,
    pub nextPos: usize,
    pub err: ParseError?,

    pub fn isOk(): bool {
        return _.err == null;
    }
}

/// Result of parsing a string literal.
pub struct StrParseResult {
    pub lit: StrLit,
    pub nextPos: usize,
    pub err: ParseError?,

    pub fn isOk(): bool {
        return _.err == null;
    }
}

/// Result of parsing a character literal.
pub struct CharParseResult {
    pub lit: CharLit,
    pub nextPos: usize,
    pub err: ParseError?,

    pub fn isOk(): bool {
        return _.err == null;
    }
}

/// Parse a Rust/Askama numeric literal (decimal, `0x`, `0o`, `0b`, float with exponent, optional type suffix).
pub fn parseNumLit(src: []const u8, startPos: usize): NumParseResult {
    let pos = startPos;
    if (pos >= src.len or !isAsciiDigit(src[pos])) {
        return NumParseResult {
            lit: emptyNumLit(startPos),
            nextPos: pos,
            err: ParseError.atOffset(.InvalidLiteral, "expected numeric literal", src, pos),
        };
    }

    let radix: u8 = 10;
    let isFloat = false;

    // Check radix prefix: 0x, 0o, 0b
    if (src[pos] == '0' and pos + 1 < src.len) {
        const next = src[pos + 1];
        if (next == 'x' or next == 'X') {
            radix = 16;
            pos += 2;
        } else if (next == 'o' or next == 'O') {
            radix = 8;
            pos += 2;
        } else if (next == 'b' or next == 'B') {
            radix = 2;
            pos += 2;
        }
    }

    let digitCount: usize = 0;
    while (pos < src.len) {
        const c = src[pos];
        if (c == '_') {
            pos += 1;
            continue;
        }
        const dv = digitValue(c) orelse break;
        if (dv >= radix) break;
        digitCount += 1;
        pos += 1;
    }

    if (digitCount == 0) {
        return NumParseResult {
            lit: emptyNumLit(startPos),
            nextPos: pos,
            err: ParseError.atOffset(.InvalidLiteral, "numeric literal has no digits", src, startPos),
        };
    }

    // Decimal fractional part: `.` followed by digit (not `..` range and not `.method()`)
    if (radix == 10 and pos < src.len and src[pos] == '.') {
        const afterDot = pos + 1;
        if (afterDot < src.len and isAsciiDigit(src[afterDot])) {
            isFloat = true;
            pos = afterDot;
            while (pos < src.len and (isAsciiDigit(src[pos]) or src[pos] == '_')) {
                pos += 1;
            }
        }
    }

    // Exponent part: `e` or `E`
    if (radix == 10 and pos < src.len and (src[pos] == 'e' or src[pos] == 'E')) {
        isFloat = true;
        pos += 1;
        if (pos < src.len and (src[pos] == '+' or src[pos] == '-')) {
            pos += 1;
        }
        let expDigits: usize = 0;
        while (pos < src.len and (isAsciiDigit(src[pos]) or src[pos] == '_')) {
            if (src[pos] != '_') expDigits += 1;
            pos += 1;
        }
        if (expDigits == 0) {
            return NumParseResult {
                lit: emptyNumLit(startPos),
                nextPos: pos,
                err: ParseError.atOffset(.InvalidLiteral, "expected exponent digits in float literal", src, pos),
            };
        }
    }

    const rawEnd = pos;
    let intSuffix: IntKind? = null;
    let floatSuffix: FloatKind? = null;

    // Optional type suffix (e.g. i32, usize, f64)
    if (pos < src.len and ((src[pos] >= 'a' and src[pos] <= 'z') or (src[pos] >= 'A' and src[pos] <= 'Z'))) {
        const sufStart = pos;
        while (pos < src.len and ((src[pos] >= 'a' and src[pos] <= 'z') or (src[pos] >= '0' and src[pos] <= '9'))) {
            pos += 1;
        }
        const suf = src[sufStart..pos];
        if (fk := FloatKind.fromStr(suf)) {
            if (radix != 10) {
                return NumParseResult {
                    lit: emptyNumLit(startPos),
                    nextPos: pos,
                    err: ParseError.atOffset(.InvalidLiteral, "float suffix not allowed on non-decimal literal", src, sufStart),
                };
            }
            isFloat = true;
            floatSuffix = fk;
        } else if (ik := IntKind.fromStr(suf)) {
            if (isFloat) {
                return NumParseResult {
                    lit: emptyNumLit(startPos),
                    nextPos: pos,
                    err: ParseError.atOffset(.InvalidLiteral, "integer suffix not allowed on float literal", src, sufStart),
                };
            }
            intSuffix = ik;
        } else {
            return NumParseResult {
                lit: emptyNumLit(startPos),
                nextPos: pos,
                err: ParseError.atOffset(.InvalidLiteral, "unknown numeric literal suffix", src, sufStart),
            };
        }
    }

    return NumParseResult {
        lit: NumLit {
            kind: if (isFloat) .Float else .Int,
            raw: src[startPos..rawEnd],
            intSuffix: intSuffix,
            floatSuffix: floatSuffix,
            radix: radix,
            span: Span.init(startPos, pos),
        },
        nextPos: pos,
        err: null,
    };
}

fn emptyNumLit(pos: usize): NumLit {
    return NumLit {
        kind: .Int,
        raw: "",
        intSuffix: null,
        floatSuffix: null,
        radix: 10,
        span: Span.empty(pos),
    };
}

/// Parse a string literal: `"..."`, `b"..."`, `c"..."`, `r"..."`, `r#"..."#`, `br#"..."#`, `cr#"..."#`.
pub fn parseStrLit(src: []const u8, startPos: usize): StrParseResult {
    let pos = startPos;
    let prefix: StrPrefix? = null;
    let isRaw = false;

    if (pos < src.len and (src[pos] == 'b' or src[pos] == 'c')) {
        if (pos + 1 < src.len and (src[pos + 1] == '"' or src[pos + 1] == 'r')) {
            prefix = if (src[pos] == 'b') .Binary else .CLike;
            pos += 1;
        }
    }

    if (pos < src.len and src[pos] == 'r') {
        let probe = pos + 1;
        while (probe < src.len and src[probe] == '#') {
            probe += 1;
        }
        if (probe < src.len and src[probe] == '"') {
            isRaw = true;
            const hashes = probe - (pos + 1);
            const contentStart = probe + 1;
            let cur = contentStart;
            while (cur < src.len) {
                if (src[cur] == '"') {
                    let h: usize = 0;
                    while (h < hashes and cur + 1 + h < src.len and src[cur + 1 + h] == '#') {
                        h += 1;
                    }
                    if (h == hashes) {
                        const endPos = cur + 1 + hashes;
                        return StrParseResult {
                            lit: StrLit {
                                prefix: prefix,
                                content: src[contentStart..cur],
                                rawHashes: hashes,
                                isRaw: true,
                                span: Span.init(startPos, endPos),
                            },
                            nextPos: endPos,
                            err: null,
                        };
                    }
                }
                cur += 1;
            }
            return StrParseResult {
                lit: emptyStrLit(startPos),
                nextPos: cur,
                err: ParseError.atOffset(.InvalidLiteral, "unterminated raw string literal", src, startPos),
            };
        }
    }

    if (pos >= src.len or src[pos] != '"') {
        return StrParseResult {
            lit: emptyStrLit(startPos),
            nextPos: pos,
            err: ParseError.atOffset(.InvalidLiteral, "expected '\"' to start string literal", src, pos),
        };
    }

    pos += 1;
    const contentStart = pos;
    while (pos < src.len) {
        const c = src[pos];
        if (c == '\\') {
            if (pos + 1 >= src.len) {
                return StrParseResult {
                    lit: emptyStrLit(startPos),
                    nextPos: pos,
                    err: ParseError.atOffset(.InvalidLiteral, "unterminated escape in string literal", src, pos),
                };
            }
            pos += 2;
            continue;
        }
        if (c == '"') {
            const contentEnd = pos;
            pos += 1;
            return StrParseResult {
                lit: StrLit {
                    prefix: prefix,
                    content: src[contentStart..contentEnd],
                    rawHashes: 0,
                    isRaw: isRaw,
                    span: Span.init(startPos, pos),
                },
                nextPos: pos,
                err: null,
            };
        }
        pos += 1;
    }

    return StrParseResult {
        lit: emptyStrLit(startPos),
        nextPos: pos,
        err: ParseError.atOffset(.InvalidLiteral, "unterminated string literal", src, startPos),
    };
}

fn emptyStrLit(pos: usize): StrLit {
    return StrLit {
        prefix: null,
        content: "",
        rawHashes: 0,
        isRaw: false,
        span: Span.empty(pos),
    };
}

/// Parse a character literal (`'a'`, `'\n'`, `'\x41'`, `'\u{1F600}'`, `b'x'`).
pub fn parseCharLit(src: []const u8, startPos: usize): CharParseResult {
    let pos = startPos;
    let prefix: CharPrefix? = null;
    if (pos + 1 < src.len and src[pos] == 'b' and src[pos + 1] == '\'') {
        prefix = .Binary;
        pos += 1;
    }
    if (pos >= src.len or src[pos] != '\'') {
        return CharParseResult {
            lit: CharLit { prefix: null, content: "", span: Span.empty(startPos) },
            nextPos: pos,
            err: ParseError.atOffset(.InvalidLiteral, "expected '\'' to start char literal", src, pos),
        };
    }
    pos += 1;
    const contentStart = pos;
    if (pos >= src.len) {
        return CharParseResult {
            lit: CharLit { prefix: null, content: "", span: Span.empty(startPos) },
            nextPos: pos,
            err: ParseError.atOffset(.InvalidLiteral, "unterminated char literal", src, startPos),
        };
    }
    if (src[pos] == '\\') {
        pos += 1;
        if (pos >= src.len) {
            return CharParseResult {
                lit: CharLit { prefix: null, content: "", span: Span.empty(startPos) },
                nextPos: pos,
                err: ParseError.atOffset(.InvalidLiteral, "unterminated escape in char literal", src, startPos),
            };
        }
        const esc = src[pos];
        pos += 1;
        if (esc == 'x') {
            if (pos + 2 > src.len or !isAsciiHexDigit(src[pos]) or !isAsciiHexDigit(src[pos + 1])) {
                return CharParseResult {
                    lit: CharLit { prefix: null, content: "", span: Span.empty(startPos) },
                    nextPos: pos,
                    err: ParseError.atOffset(.InvalidLiteral, "invalid \\x escape in char literal", src, pos),
                };
            }
            pos += 2;
        } else if (esc == 'u') {
            if (pos >= src.len or src[pos] != '{') {
                return CharParseResult {
                    lit: CharLit { prefix: null, content: "", span: Span.empty(startPos) },
                    nextPos: pos,
                    err: ParseError.atOffset(.InvalidLiteral, "expected '{' after \\u", src, pos),
                };
            }
            pos += 1;
            while (pos < src.len and src[pos] != '}') {
                pos += 1;
            }
            if (pos >= src.len or src[pos] != '}') {
                return CharParseResult {
                    lit: CharLit { prefix: null, content: "", span: Span.empty(startPos) },
                    nextPos: pos,
                    err: ParseError.atOffset(.InvalidLiteral, "unterminated \\u{...} escape", src, pos),
                };
            }
            pos += 1;
        }
    } else {
        // Consume one UTF-8 scalar
        const b0 = src[pos];
        const seqLen: usize = if (b0 < 0x80) 1 else if ((b0 & 0xE0) == 0xC0) 2 else if ((b0 & 0xF0) == 0xE0) 3 else 4;
        if (pos + seqLen > src.len) {
            return CharParseResult {
                lit: CharLit { prefix: null, content: "", span: Span.empty(startPos) },
                nextPos: pos,
                err: ParseError.atOffset(.InvalidLiteral, "truncated UTF-8 in char literal", src, pos),
            };
        }
        pos += seqLen;
    }

    if (pos >= src.len or src[pos] != '\'') {
        return CharParseResult {
            lit: CharLit { prefix: null, content: "", span: Span.empty(startPos) },
            nextPos: pos,
            err: ParseError.atOffset(.InvalidLiteral, "expected closing '\'' for char literal", src, pos),
        };
    }
    const contentEnd = pos;
    pos += 1;

    return CharParseResult {
        lit: CharLit {
            prefix: prefix,
            content: src[contentStart..contentEnd],
            span: Span.init(startPos, pos),
        },
        nextPos: pos,
        err: null,
    };
}
