// Source: crates.io/cssparser (https://github.com/servo/rust-cssparser)
// An+B microsyntax parser for `:nth-child()` / `:nth-of-type()` (1:1 port of nth.rs).
// Reference: https://drafts.csswg.org/css-syntax/#anb-microsyntax

import {
    CowRcStr,
    CssBuffer,
    asciiLowerByte,
    isAsciiDigit,
    strEqIgnoreAsciiCase,
} from "./cow_rc_str.cp";
import {
    SourceLocation,
    Token,
    TokenKind,
} from "./tokenizer.cp";
import {
    BasicParseError,
    Parser,
    ParserInput,
} from "./parser.cp";
import { ToCss, writeIntI64 } from "./serializer.cp";

/// Parsed `An+B` formula pair `(a, b)` from `:nth-child()` / `:nth-of-type()`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct NthValue {
    /// Step coefficient `A` in `An+B`.
    pub a: i32,
    /// Offset constant `B` in `An+B`.
    pub b: i32,

    /// Construct an `NthValue` from `(a, b)`.
    pub static fn new(a: i32, b: i32): NthValue {
        return NthValue{ a: a, b: b };
    }

    /// Return `true` if the 1-based element index `index` matches `An+B` for some integer `n >= 0`.
    pub fn matchesIndex(index: i32): bool {
        if (index <= 0) {
            return false;
        }
        if (_.a == 0) {
            return index == _.b;
        }
        const diff = index - _.b;
        if (_.a > 0) {
            return diff >= 0 && (diff % _.a) == 0;
        }
        return diff <= 0 && (diff % (-_.a)) == 0;
    }
}

impl ToCss for NthValue {
    pub fn toCss(dest: *CssBuffer): bool {
        if (_.a == 0) {
            return writeIntI64(_.b as i64, dest);
        }
        if (_.a == 1) {
            * = dest.writeByte('n');
        } else if (_.a == -1) {
            * = dest.writeStr("-n");
        } else {
            * = writeIntI64(_.a as i64, dest);
            * = dest.writeByte('n');
        }
        if (_.b > 0) {
            * = dest.writeByte('+');
            return writeIntI64(_.b as i64, dest);
        }
        if (_.b < 0) {
            return writeIntI64(_.b as i64, dest);
        }
        return true;
    }

    pub fn toCssString(): string {
        let buf = CssBuffer.new();
        * = _.toCss(*buf);
        return buf.asStr();
    }
}

/// Result returned by `parse_nth` / `parseNth`.
@[Clone, Debug]
pub struct NthResult {
    /// Whether parsing succeeded.
    pub is_ok: bool,
    /// Parsed `An+B` value when `is_ok == true`.
    pub ok_val: NthValue,
    /// Parse error details when `is_ok == false`.
    pub err_val: BasicParseError,

    pub static fn ok(a: i32, b: i32): NthResult {
        return NthResult{
            is_ok: true,
            ok_val: NthValue{ a: a, b: b },
            err_val: BasicParseError.endOfInput(SourceLocation.defaultLoc()),
        };
    }

    pub static fn err(e: BasicParseError): NthResult {
        return NthResult{
            is_ok: false,
            ok_val: NthValue{ a: 0, b: 0 },
            err_val: e,
        };
    }
}

/// Parse the *An+B* notation, as found in the `:nth-child()` selector.
///
/// Mirrors Rust `cssparser::parse_nth`.
/// Returns `NthResult.ok(a, b)` on success, or `NthResult.err(...)` on syntax error.
pub fn parse_nth(input: *Parser): NthResult {
    return parseNth(input);
}

/// CamelCase alias of `parse_nth`.
pub fn parseNth(input: *Parser): NthResult {
    const res = input.next();
    if (!res.is_ok) {
        return NthResult.err(res.err_val);
    }
    const tok = res.ok_val;

    if (tok.kind == TokenKind.Number) {
        if (b := tok.int_value) {
            return NthResult.ok(0, b);
        }
        return NthResult.err(input.newBasicUnexpectedTokenError(tok));
    }

    if (tok.kind == TokenKind.Dimension) {
        if (a := tok.int_value) {
            const unit = tok.text.asStr();
            if (strEqIgnoreAsciiCase(unit, "n")) {
                return parseB(input, a);
            }
            if (strEqIgnoreAsciiCase(unit, "n-")) {
                return parseSignlessB(input, a, -1);
            }
            if (b := parseNDashDigits(unit)) {
                return NthResult.ok(a, b);
            }
            return NthResult.err(input.newBasicUnexpectedTokenError(Token.ident(tok.text)));
        }
        return NthResult.err(input.newBasicUnexpectedTokenError(tok));
    }

    if (tok.kind == TokenKind.Ident) {
        const value = tok.text.asStr();
        if (strEqIgnoreAsciiCase(value, "even")) {
            return NthResult.ok(2, 0);
        }
        if (strEqIgnoreAsciiCase(value, "odd")) {
            return NthResult.ok(2, 1);
        }
        if (strEqIgnoreAsciiCase(value, "n")) {
            return parseB(input, 1);
        }
        if (strEqIgnoreAsciiCase(value, "-n")) {
            return parseB(input, -1);
        }
        if (strEqIgnoreAsciiCase(value, "n-")) {
            return parseSignlessB(input, 1, -1);
        }
        if (strEqIgnoreAsciiCase(value, "-n-")) {
            return parseSignlessB(input, -1, -1);
        }
        let slice = value;
        let a: i32 = 1;
        if (value.len > 0 && value[0] == '-') {
            slice = value[1..value.len];
            a = -1;
        }
        if (b := parseNDashDigits(slice)) {
            return NthResult.ok(a, b);
        }
        return NthResult.err(input.newBasicUnexpectedTokenError(Token.ident(tok.text)));
    }

    if (tok.kind == TokenKind.Delim && tok.delim == '+') {
        const res2 = input.nextIncludingWhitespace();
        if (!res2.is_ok) {
            return NthResult.err(res2.err_val);
        }
        const tok2 = res2.ok_val;
        if (tok2.kind == TokenKind.Ident) {
            const value = tok2.text.asStr();
            if (strEqIgnoreAsciiCase(value, "n")) {
                return parseB(input, 1);
            }
            if (strEqIgnoreAsciiCase(value, "n-")) {
                return parseSignlessB(input, 1, -1);
            }
            if (b := parseNDashDigits(value)) {
                return NthResult.ok(1, b);
            }
            return NthResult.err(input.newBasicUnexpectedTokenError(Token.ident(tok2.text)));
        }
        return NthResult.err(input.newBasicUnexpectedTokenError(tok2));
    }

    return NthResult.err(input.newBasicUnexpectedTokenError(tok));
}

fn parseB(input: *Parser, a: i32): NthResult {
    const start = input.state();
    const res = input.next();
    if (res.is_ok) {
        const tok = res.ok_val;
        if (tok.kind == TokenKind.Delim && tok.delim == '+') {
            return parseSignlessB(input, a, 1);
        }
        if (tok.kind == TokenKind.Delim && tok.delim == '-') {
            return parseSignlessB(input, a, -1);
        }
        if (tok.kind == TokenKind.Number && tok.has_sign) {
            if (b := tok.int_value) {
                return NthResult.ok(a, b);
            }
        }
    }
    input.reset(start);
    return NthResult.ok(a, 0);
}

fn parseSignlessB(input: *Parser, a: i32, b_sign: i32): NthResult {
    const res = input.next();
    if (!res.is_ok) {
        return NthResult.err(res.err_val);
    }
    const tok = res.ok_val;
    if (tok.kind == TokenKind.Number && !tok.has_sign) {
        if (b := tok.int_value) {
            return NthResult.ok(a, b_sign * b);
        }
    }
    return NthResult.err(input.newBasicUnexpectedTokenError(tok));
}

fn parseNDashDigits(s: string): i32? {
    if (s.len < 3) {
        return null;
    }
    if (asciiLowerByte(s[0]) != 'n' || s[1] != '-') {
        return null;
    }
    let i: usize = 2;
    while (i < s.len) {
        if (!isAsciiDigit(s[i])) {
            return null;
        }
        i += 1;
    }
    return parseNumberSaturate(s[1..s.len]);
}

fn parseNumberSaturate(s: string): i32? {
    let pi = ParserInput.new(s);
    let parser = Parser.new(*pi);
    const res = parser.nextIncludingWhitespaceAndComments();
    if (!res.is_ok) {
        return null;
    }
    const tok = res.ok_val;
    if (tok.kind != TokenKind.Number) {
        return null;
    }
    if (iv := tok.int_value) {
        if (!parser.isExhausted()) {
            return null;
        }
        return iv;
    }
    return null;
}
