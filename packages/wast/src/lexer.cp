// Full WebAssembly Text Format (WAT/WAST) Lexer.
// Ported from crates.io/wast@264.0.0 src/lexer.rs.

import { Span, LexError, WastError, ErrorKind } from "./error.cp";
import { Token, TokenKind, isIdChar, hexDigitValue } from "./token.cp";

const std = @import("std");

/// Result of classifying a numeric token (integer vs float).
pub enum NumberKind {
    Integer,
    Float,
    NotNumber,
}

/// WebAssembly Text Format (WAT/WAST) streaming lexer.
pub struct Lexer {
    pub input: []const u8,
    pub pos: usize,
    pub allow_confusing_unicode: bool,
    pub last_error: WastError?,

    pub static fn init(input: []const u8): Lexer {
        return Lexer {
            input: input,
            pos: 0,
            allow_confusing_unicode: false,
            last_error: null,
        };
    }

    pub fn allowConfusingUnicode(*_, allow: bool) {
        _.allow_confusing_unicode = allow;
    }

    pub fn cur(): usize {
        return _.pos;
    }

    pub fn remaining(): []const u8 {
        return _.input[_.pos..];
    }

    pub fn isEof(): bool {
        return _.pos >= _.input.len;
    }

    fn setLexError(*_, offset: usize, lex_err: LexError) {
        _.last_error = WastError.fromLex(Span.fromOffset(offset), _.input, lex_err);
    }

    /// Scans and returns the next token (including whitespace and comments), or `null` at EOF.
    pub fn nextToken(*_): Token?! {
        if (_.pos >= _.input.len) return null;

        const start = _.pos;
        const b = _.input[_.pos];

        // 1. Whitespace
        if (b == ' ' || b == '\t' || b == '\n' || b == '\r') {
            _.pos += 1;
            while (_.pos < _.input.len) {
                const c = _.input[_.pos];
                if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
                    _.pos += 1;
                } else {
                    break;
                }
            }
            return Token.init(TokenKind.Whitespace, start, _.pos - start);
        }

        // 2. Line comment: `;; ...`
        if (b == ';' && _.pos + 1 < _.input.len && _.input[_.pos + 1] == ';') {
            _.pos += 2;
            while (_.pos < _.input.len && _.input[_.pos] != '\n') {
                _.pos += 1;
            }
            return Token.init(TokenKind.LineComment, start, _.pos - start);
        }

        // 3. Parenthesis, block comment `(; ... ;)`, or annotation `(@...`
        if (b == '(') {
            if (_.pos + 1 < _.input.len && _.input[_.pos + 1] == ';') {
                return try _.scanBlockComment(start);
            }
            if (_.pos + 1 < _.input.len && _.input[_.pos + 1] == '@') {
                // Keep `(` as LParen; the next token will be `@...` as Annotation!
                // Wait: in upstream wast, `(` followed by `@id` is LParen then Annotation.
                _.pos += 1;
                return Token.init(TokenKind.LParen, start, 1);
            }
            _.pos += 1;
            return Token.init(TokenKind.LParen, start, 1);
        }

        if (b == ')') {
            _.pos += 1;
            return Token.init(TokenKind.RParen, start, 1);
        }

        // 4. Dangling block comment close `;)`
        if (b == ';' && _.pos + 1 < _.input.len && _.input[_.pos + 1] == ')') {
            _.setLexError(start, LexError.danglingBlockComment());
            return error.LexError;
        }

        // 5. String literal `"..."`
        if (b == '"') {
            return try _.scanString(start);
        }

        // 6. Annotation `@name` or `@"name"`
        if (b == '@') {
            return try _.scanAnnotation(start);
        }

        // 7. Identifier `$name` or `$"name"`
        if (b == '$') {
            return try _.scanId(start);
        }

        // 8. Reserved / Keyword / Integer / Float starting with an idchar
        if (isIdChar(b)) {
            return try _.scanWordOrNumber(start);
        }

        _.setLexError(start, LexError.unexpectedChar(@as(u32, b)));
        return error.LexError;
    }

    /// Scans a possibly-nested block comment `(; ... ;)`.
    fn scanBlockComment(*_, start: usize): Token! {
        _.pos += 2; // consume `(;`
        let depth: usize = 1;
        while (_.pos < _.input.len && depth > 0) {
            if (_.pos + 1 < _.input.len && _.input[_.pos] == '(' && _.input[_.pos + 1] == ';') {
                depth += 1;
                _.pos += 2;
            } else if (_.pos + 1 < _.input.len && _.input[_.pos] == ';' && _.input[_.pos + 1] == ')') {
                depth -= 1;
                _.pos += 2;
            } else {
                _.pos += 1;
            }
        }
        if (depth > 0) {
            _.setLexError(start, LexError.danglingBlockComment());
            return error.UnterminatedComment;
        }
        return Token.init(TokenKind.BlockComment, start, _.pos - start);
    }

    /// Scans a WAT string literal `"..."` with escape validation.
    fn scanString(*_, start: usize): Token! {
        _.pos += 1; // consume opening `"`
        while (_.pos < _.input.len) {
            const c = _.input[_.pos];
            if (c == '"') {
                _.pos += 1;
                // Check token boundary: next char must be whitespace, paren, comment, or EOF
                try _.checkTokenBoundary(_.pos);
                return Token.init(TokenKind.String, start, _.pos - start);
            }
            if (c == '\\') {
                _.pos += 1;
                if (_.pos >= _.input.len) {
                    _.setLexError(start, LexError.unterminatedString());
                    return error.UnterminatedString;
                }
                const esc = _.input[_.pos];
                _.pos += 1;
                switch (esc) {
                    't', 'n', 'r', '"', '\'', '\\' => {},
                    'u' => {
                        if (_.pos >= _.input.len || _.input[_.pos] != '{') {
                            _.setLexError(_.pos, LexError.invalidUnicodeEscape(@as(u32, esc)));
                            return error.InvalidUnicode;
                        }
                        _.pos += 1;
                        let digits: usize = 0;
                        let val: u32 = 0;
                        while (_.pos < _.input.len && _.input[_.pos] != '}') {
                            const ch = _.input[_.pos];
                            _.pos += 1;
                            if (ch == '_') continue;
                            const hd_opt = hexDigitValue(ch);
                            if (hd_opt == null) {
                                _.setLexError(_.pos - 1, LexError.invalidUnicodeEscape(@as(u32, ch)));
                                return error.InvalidUnicode;
                            }
                            const hd = hd_opt.?;
                            digits += 1;
                            if (digits <= 8) {
                                val = (val << 4) | @as(u32, hd);
                            }
                        }
                        if (_.pos >= _.input.len || _.input[_.pos] != '}' || digits == 0) {
                            _.setLexError(_.pos, LexError.invalidUnicodeEscape(0));
                            return error.InvalidUnicode;
                        }
                        _.pos += 1;
                        if (digits > 8 || val > 0x10FFFF || (val >= 0xD800 && val <= 0xDFFF)) {
                            _.setLexError(start, LexError.invalidUnicodeValue(val));
                            return error.InvalidUnicode;
                        }
                    },
                    else => {
                        if (hexDigitValue(esc) == null) {
                            _.setLexError(_.pos - 1, LexError.invalidHexEscape(@as(u32, esc)));
                            return error.InvalidEscape;
                        }
                        if (_.pos >= _.input.len || hexDigitValue(_.input[_.pos]) == null) {
                            _.setLexError(_.pos, LexError.invalidHexEscape(0));
                            return error.InvalidEscape;
                        }
                        _.pos += 1;
                    },
                }
            } else if (c < 0x20 || c == 0x7F) {
                _.setLexError(_.pos, LexError.invalidStringElement(@as(u32, c)));
                return error.InvalidString;
            } else {
                _.pos += 1;
            }
        }
        _.setLexError(start, LexError.unterminatedString());
        return error.UnterminatedString;
    }

    /// Scans an annotation `@id` or `@"name"`.
    fn scanAnnotation(*_, start: usize): Token! {
        _.pos += 1; // consume `@`
        if (_.pos < _.input.len && _.input[_.pos] == '"') {
            * = try _.scanString(_.pos);
            return Token.init(TokenKind.Annotation, start, _.pos - start);
        }
        const id_start = _.pos;
        while (_.pos < _.input.len && isIdChar(_.input[_.pos])) {
            _.pos += 1;
        }
        if (_.pos == id_start) {
            // Bare `@` is a Reserved token
            try _.checkTokenBoundary(_.pos);
            return Token.init(TokenKind.Reserved, start, _.pos - start);
        }
        try _.checkTokenBoundary(_.pos);
        return Token.init(TokenKind.Annotation, start, _.pos - start);
    }

    /// Scans a WAT identifier `$idchar+` or `$"..."`.
    fn scanId(*_, start: usize): Token! {
        _.pos += 1; // consume `$`
        if (_.pos < _.input.len && _.input[_.pos] == '"') {
            * = try _.scanString(_.pos);
            return Token.init(TokenKind.Id, start, _.pos - start);
        }
        const name_start = _.pos;
        while (_.pos < _.input.len && isIdChar(_.input[_.pos])) {
            _.pos += 1;
        }
        if (_.pos == name_start) {
            // Bare `$` is Reserved in WAT spec
            try _.checkTokenBoundary(_.pos);
            return Token.init(TokenKind.Reserved, start, 1);
        }
        try _.checkTokenBoundary(_.pos);
        return Token.init(TokenKind.Id, start, _.pos - start);
    }

    /// Scans a keyword, integer, float, or reserved token.
    fn scanWordOrNumber(*_, start: usize): Token! {
        while (_.pos < _.input.len && isIdChar(_.input[_.pos])) {
            _.pos += 1;
        }
        const slice = _.input[start.._.pos];
        try _.checkTokenBoundary(_.pos);

        // Classify number first (integers and floats)
        const num_kind = classifyNumber(slice);
        switch (num_kind) {
            NumberKind.Integer => return Token.init(TokenKind.Integer, start, slice.len),
            NumberKind.Float => return Token.init(TokenKind.Float, start, slice.len),
            NumberKind.NotNumber => {},
        }

        // Keywords in WAT start with a lowercase ASCII letter `a`..`z`
        if (slice.len > 0 && slice[0] >= 'a' && slice[0] <= 'z') {
            return Token.init(TokenKind.Keyword, start, slice.len);
        }

        return Token.init(TokenKind.Reserved, start, slice.len);
    }

    /// Verifies that a token is followed by EOF, whitespace, `(`, `)`, `;;`, or `(;`.
    fn checkTokenBoundary(*_, pos: usize): void! {
        if (pos >= _.input.len) return;
        const c = _.input[pos];
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '(' || c == ')') return;
        if (c == ';' && pos + 1 < _.input.len && _.input[pos + 1] == ';') return;
        if (c == '"') {
            // Adjacent string without whitespace is a lex error in WAT
            _.setLexError(pos, LexError.needWhitespace());
            return error.LexError;
        }
        _.setLexError(pos, LexError.needWhitespace());
        return error.LexError;
    }

    /// Tokenizes the entire input, collecting all non-trivia tokens into `out`.
    pub fn tokenizeNonTrivia(*_, alloc: std.mem.Allocator): std.ArrayListUnmanaged(Token)! {
        let out = std.ArrayListUnmanaged(Token).empty;
        errdefer out.deinit(alloc);

        while (true) {
            const tok_opt = try _.nextToken();
            if (tok := tok_opt) {
                if (!tok.isTrivia()) {
                    try out.append(alloc, tok);
                }
            } else {
                break;
            }
        }
        return out;
    }

    /// Tokenizes the entire input including trivia tokens (whitespace & comments).
    pub fn tokenizeAll(*_, alloc: std.mem.Allocator): std.ArrayListUnmanaged(Token)! {
        let out = std.ArrayListUnmanaged(Token).empty;
        errdefer out.deinit(alloc);

        while (true) {
            const tok_opt = try _.nextToken();
            if (tok := tok_opt) {
                try out.append(alloc, tok);
            } else {
                break;
            }
        }
        return out;
    }
}

/// Classifies a WAT token slice as Integer, Float, or NotNumber per the WebAssembly text spec.
pub fn classifyNumber(raw: []const u8): NumberKind {
    if (raw.len == 0) return NumberKind.NotNumber;
    let s = raw;
    if (s[0] == '+' || s[0] == '-') {
        s = s[1..];
        if (s.len == 0) return NumberKind.NotNumber;
    }

    // Special float literals: `inf`, `nan`, `nan:0x...`
    if (std.mem.eql(u8, s, "inf") || std.mem.eql(u8, s, "nan")) {
        return NumberKind.Float;
    }
    if (std.mem.startsWith(u8, s, "nan:0x")) {
        if (isValidHexDigits(s[6..])) return NumberKind.Float;
        return NumberKind.NotNumber;
    }

    // Hexadecimal integer or hex float (`0x...`)
    if (s.len >= 2 && s[0] == '0' && s[1] == 'x') {
        return classifyHexNumber(s[2..]);
    }

    // Decimal integer or decimal float
    return classifyDecNumber(s);
}

fn isValidHexDigits(s: []const u8): bool {
    if (s.len == 0) return false;
    let prev_underscore: bool = true;
    for (c of s) {
        if (c == '_') {
            if (prev_underscore) return false;
            prev_underscore = true;
        } else if (hexDigitValue(c) != null) {
            prev_underscore = false;
        } else {
            return false;
        }
    }
    return !prev_underscore;
}

fn isValidDecDigits(s: []const u8): bool {
    if (s.len == 0) return false;
    let prev_underscore: bool = true;
    for (c of s) {
        if (c == '_') {
            if (prev_underscore) return false;
            prev_underscore = true;
        } else if (c >= '0' && c <= '9') {
            prev_underscore = false;
        } else {
            return false;
        }
    }
    return !prev_underscore;
}

fn classifyHexNumber(s: []const u8): NumberKind {
    if (s.len == 0) return NumberKind.NotNumber;
    // Scan integer part
    let i: usize = 0;
    let prev_under: bool = true;
    while (i < s.len) {
        const c = s[i];
        if (c == '_') {
            if (prev_under) return NumberKind.NotNumber;
            prev_under = true;
            i += 1;
        } else if (hexDigitValue(c) != null) {
            prev_under = false;
            i += 1;
        } else {
            break;
        }
    }
    if (prev_under) return NumberKind.NotNumber;
    if (i == s.len) return NumberKind.Integer;

    let is_float: bool = false;
    if (s[i] == '.') {
        is_float = true;
        i += 1;
        if (i < s.len && s[i] != 'p' && s[i] != 'P') {
            let fp_under: bool = true;
            while (i < s.len) {
                const c = s[i];
                if (c == '_') {
                    if (fp_under) return NumberKind.NotNumber;
                    fp_under = true;
                    i += 1;
                } else if (hexDigitValue(c) != null) {
                    fp_under = false;
                    i += 1;
                } else {
                    break;
                }
            }
            if (fp_under) return NumberKind.NotNumber;
        }
    }

    if (i < s.len && (s[i] == 'p' || s[i] == 'P')) {
        is_float = true;
        i += 1;
        if (i < s.len && (s[i] == '+' || s[i] == '-')) {
            i += 1;
        }
        if (!isValidDecDigits(s[i..])) return NumberKind.NotNumber;
        i = s.len;
    }

    if (i == s.len && is_float) return NumberKind.Float;
    return NumberKind.NotNumber;
}

fn classifyDecNumber(s: []const u8): NumberKind {
    if (s.len == 0) return NumberKind.NotNumber;
    let i: usize = 0;
    let prev_under: bool = true;
    while (i < s.len) {
        const c = s[i];
        if (c == '_') {
            if (prev_under) return NumberKind.NotNumber;
            prev_under = true;
            i += 1;
        } else if (c >= '0' && c <= '9') {
            prev_under = false;
            i += 1;
        } else {
            break;
        }
    }
    if (prev_under) return NumberKind.NotNumber;
    if (i == s.len) return NumberKind.Integer;

    let is_float: bool = false;
    if (s[i] == '.') {
        is_float = true;
        i += 1;
        if (i < s.len && s[i] != 'e' && s[i] != 'E') {
            let fp_under: bool = true;
            while (i < s.len) {
                const c = s[i];
                if (c == '_') {
                    if (fp_under) return NumberKind.NotNumber;
                    fp_under = true;
                    i += 1;
                } else if (c >= '0' && c <= '9') {
                    fp_under = false;
                    i += 1;
                } else {
                    break;
                }
            }
            if (fp_under) return NumberKind.NotNumber;
        }
    }

    if (i < s.len && (s[i] == 'e' || s[i] == 'E')) {
        is_float = true;
        i += 1;
        if (i < s.len && (s[i] == '+' || s[i] == '-')) {
            i += 1;
        }
        if (!isValidDecDigits(s[i..])) return NumberKind.NotNumber;
        i = s.len;
    }

    if (i == s.len && is_float) return NumberKind.Float;
    return NumberKind.NotNumber;
}
