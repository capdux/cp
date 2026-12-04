// Source: crates.io/cssparser (https://github.com/servo/rust-cssparser)
// CSS `<urange>` / `UnicodeRange` parser and serializer (1:1 port of unicode_range.rs).
// Reference: https://drafts.csswg.org/css-syntax/#urange

import { CowRcStr, CssBuffer } from "./cow_rc_str.cp";
import {
    SourceLocation,
    Token,
    TokenKind,
    byteToHexDigit,
} from "./tokenizer.cp";
import {
    BasicParseError,
    Parser,
    UnitResult,
} from "./parser.cp";
import { ToCss } from "./serializer.cp";

/// Maximum valid Unicode scalar value (`U+10FFFF`).
pub const UNICODE_MAX_CODE_POINT: u32 = 0x10FFFF;

/// One contiguous range of Unicode code points.
///
/// Mirrors Rust `cssparser::UnicodeRange`.
/// Cannot be empty; represents a single code point when `start == end`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct UnicodeRange {
    /// Inclusive start of the range, in `[0, end]`.
    pub start: u32,
    /// Inclusive end of the range, in `[0, 0x10FFFF]`.
    pub end: u32,

    /// Construct a `UnicodeRange` from inclusive `start` and `end`.
    pub static fn new(start: u32, end: u32): UnicodeRange {
        return UnicodeRange{ start: start, end: end };
    }

    /// Return `true` if `cp` lies within `[start, end]`.
    pub fn contains(cp: u32): bool {
        return cp >= _.start && cp <= _.end;
    }

    /// Return `true` if this range represents a single code point (`start == end`).
    pub fn isSingleCodePoint(): bool {
        return _.start == _.end;
    }

    /// Return the number of code points in this range.
    pub fn len(): u32 {
        if (_.end < _.start) {
            return 0;
        }
        return _.end - _.start + 1;
    }

    /// Parse a CSS `<urange>` token sequence from `input`.
    ///
    /// Reference: https://drafts.csswg.org/css-syntax/#urange-syntax
    pub static fn parse(input: *Parser): UnicodeRangeResult {
        const u_res = input.expectIdentMatching("u");
        if (!u_res.is_ok) {
            return UnicodeRangeResult.err(u_res.err_val);
        }
        const after_u = input.position();
        const tok_res = parseUnicodeRangeTokens(input);
        if (!tok_res.is_ok) {
            return UnicodeRangeResult.err(tok_res.err_val);
        }

        const concatenated = input.sliceFrom(after_u);
        if (range := parseConcatenatedUnicodeRange(concatenated)) {
            if (range.end > UNICODE_MAX_CODE_POINT || range.start > range.end) {
                return UnicodeRangeResult.err(
                    input.newBasicUnexpectedTokenError(Token.ident(CowRcStr.fromStr(concatenated))),
                );
            }
            return UnicodeRangeResult.ok(range);
        }
        return UnicodeRangeResult.err(
            input.newBasicUnexpectedTokenError(Token.ident(CowRcStr.fromStr(concatenated))),
        );
    }
}

/// Result returned by `UnicodeRange.parse`.
@[Clone, Debug]
pub struct UnicodeRangeResult {
    /// Whether parsing succeeded.
    pub is_ok: bool,
    /// Parsed `UnicodeRange` when `is_ok == true`.
    pub ok_val: UnicodeRange,
    /// Parse error details when `is_ok == false`.
    pub err_val: BasicParseError,

    pub static fn ok(range: UnicodeRange): UnicodeRangeResult {
        return UnicodeRangeResult{
            is_ok: true,
            ok_val: range,
            err_val: BasicParseError.endOfInput(SourceLocation.defaultLoc()),
        };
    }

    pub static fn err(e: BasicParseError): UnicodeRangeResult {
        return UnicodeRangeResult{
            is_ok: false,
            ok_val: UnicodeRange{ start: 0, end: 0 },
            err_val: e,
        };
    }
}

fn parseUnicodeRangeTokens(input: *Parser): UnitResult {
    const res = input.nextIncludingWhitespace();
    if (!res.is_ok) {
        return UnitResult.err(res.err_val);
    }
    const tok = res.ok_val;
    if (tok.kind == TokenKind.Delim && tok.delim == '+') {
        const res2 = input.nextIncludingWhitespace();
        if (!res2.is_ok) {
            return UnitResult.err(res2.err_val);
        }
        const tok2 = res2.ok_val;
        if (tok2.kind == TokenKind.Ident || (tok2.kind == TokenKind.Delim && tok2.delim == '?')) {
            parseQuestionMarks(input);
            return UnitResult.ok();
        }
        return UnitResult.err(input.newBasicUnexpectedTokenError(tok2));
    }
    if (tok.kind == TokenKind.Dimension) {
        parseQuestionMarks(input);
        return UnitResult.ok();
    }
    if (tok.kind == TokenKind.Number) {
        const after_number = input.state();
        const res2 = input.nextIncludingWhitespace();
        if (res2.is_ok) {
            const tok2 = res2.ok_val;
            if (tok2.kind == TokenKind.Delim && tok2.delim == '?') {
                parseQuestionMarks(input);
            } else if (tok2.kind == TokenKind.Dimension || tok2.kind == TokenKind.Number) {
                // consumed valid second token
            } else {
                input.reset(after_number);
            }
        } else {
            input.reset(after_number);
        }
        return UnitResult.ok();
    }
    return UnitResult.err(input.newBasicUnexpectedTokenError(tok));
}

fn parseQuestionMarks(input: *Parser) {
    while (true) {
        const start = input.state();
        const res = input.nextIncludingWhitespace();
        if (res.is_ok && res.ok_val.kind == TokenKind.Delim && res.ok_val.delim == '?') {
            continue;
        }
        input.reset(start);
        return;
    }
}

fn parseConcatenatedUnicodeRange(text: string): UnicodeRange? {
    if (text.len == 0 || text[0] != '+') {
        return null;
    }
    let pos: usize = 1;
    let first_hex: u32 = 0;
    let hex_digits: usize = 0;

    while (pos < text.len) {
        if (d := byteToHexDigit(text[pos])) {
            if (hex_digits == 6) {
                return null;
            }
            first_hex = first_hex * 16 + d;
            hex_digits += 1;
            pos += 1;
        } else {
            break;
        }
    }

    let q_marks: usize = 0;
    while (pos < text.len && text[pos] == '?') {
        q_marks += 1;
        pos += 1;
    }

    const consumed = hex_digits + q_marks;
    if (consumed == 0 || consumed > 6) {
        return null;
    }

    if (q_marks > 0) {
        if (pos == text.len) {
            const shift: u5 = (q_marks * 4) as u5;
            return UnicodeRange{
                start: first_hex << shift,
                end: ((first_hex + 1) << shift) - 1,
            };
        }
        return null;
    }

    if (pos == text.len) {
        return UnicodeRange{
            start: first_hex,
            end: first_hex,
        };
    }

    if (text[pos] == '-') {
        pos += 1;
        let second_hex: u32 = 0;
        let second_digits: usize = 0;
        while (pos < text.len) {
            if (d := byteToHexDigit(text[pos])) {
                if (second_digits == 6) {
                    return null;
                }
                second_hex = second_hex * 16 + d;
                second_digits += 1;
                pos += 1;
            } else {
                break;
            }
        }
        if (second_digits > 0 && second_digits <= 6 && pos == text.len) {
            return UnicodeRange{
                start: first_hex,
                end: second_hex,
            };
        }
    }
    return null;
}

const UPPER_HEX: string = "0123456789ABCDEF";

fn writeUpperHexU32(val: u32, dest: *CssBuffer): bool {
    if (val == 0) {
        return dest.writeByte('0');
    }
    let digits: [8]u8 = [0; 8];
    let count: usize = 0;
    let n = val;
    while (n > 0) {
        digits[count] = UPPER_HEX[(n & 0x0F) as usize];
        n = n >> 4;
        count += 1;
    }
    let i: usize = count;
    while (i > 0) {
        i -= 1;
        * = dest.writeByte(digits[i]);
    }
    return true;
}

impl ToCss for UnicodeRange {
    pub fn toCss(dest: *CssBuffer): bool {
        * = dest.writeStr("U+");
        * = writeUpperHexU32(_.start, dest);
        if (_.end != _.start) {
            * = dest.writeByte('-');
            * = writeUpperHexU32(_.end, dest);
        }
        return true;
    }

    pub fn toCssString(): string {
        let buf = CssBuffer.new();
        * = _.toCss(*buf);
        return buf.asStr();
    }
}
