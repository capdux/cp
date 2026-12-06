// Pure-CP TOML v0.5.0 tokenizer, ported 1:1 from `basic-toml/src/tokens.rs`.
// Handles UTF-8 BOM, CRLF folding, whitespace, comments, punctuation, bare keys,
// basic strings (with full escape sequences), multiline basic strings, literal strings,
// and multiline literal strings.

import { Span, TokenError, TokenErrorKind } from "./error.cp";

/// Token variants produced by `Tokenizer` (mirrors `basic_toml::tokens::Token`).
pub enum TokenKind {
    Eof,
    Whitespace,
    Newline,
    Comment,
    Equals,
    Period,
    Comma,
    Colon,
    Plus,
    LeftBrace,
    RightBrace,
    LeftBracket,
    RightBracket,
    Keylike,
    String,
}

/// A single lexical token with its source span and optional decoded string buffer.
pub struct Token {
    pub kind: TokenKind;
    pub span: Span;
    pub multiline: bool;
    /// True if `val_buf` holds an unescaped decoded string (for basic strings with escapes).
    pub has_decoded: bool;
    pub val_buf: [512]u8;
    pub val_len: usize;

    pub static fn init(kind: TokenKind, span: Span): Token {
        return Token {
            kind: kind,
            span: span,
            multiline: false,
            has_decoded: false,
            val_buf: [0; 512],
            val_len: 0,
        };
    }

    pub static fn eof(pos: usize): Token {
        return Token.init(TokenKind.Eof, Span.init(pos, pos));
    }

    /// Returns the raw slice from `input` corresponding to this token's span.
    pub fn rawSlice(input: []const u8): []const u8 {
        if (_.span.start <= _.span.end && _.span.end <= input.len) {
            return input[_.span.start.._.span.end];
        }
        return "";
    }

    /// Returns the decoded string value for a `String` token, or raw slice otherwise.
    pub fn decodedSlice(input: []const u8): []const u8 {
        if (_.has_decoded) {
            return _.val_buf[0.._.val_len];
        }
        return _.rawSlice(input);
    }

    /// Returns a human-readable description of this token kind (mirrors `Token::describe`).
    pub fn describe(): string {
        if (_.kind == TokenKind.Keylike) { return "an identifier"; }
        if (_.kind == TokenKind.Equals) { return "an equals"; }
        if (_.kind == TokenKind.Period) { return "a period"; }
        if (_.kind == TokenKind.Comment) { return "a comment"; }
        if (_.kind == TokenKind.Newline) { return "a newline"; }
        if (_.kind == TokenKind.Whitespace) { return "whitespace"; }
        if (_.kind == TokenKind.Comma) { return "a comma"; }
        if (_.kind == TokenKind.RightBrace) { return "a right brace"; }
        if (_.kind == TokenKind.LeftBrace) { return "a left brace"; }
        if (_.kind == TokenKind.RightBracket) { return "a right bracket"; }
        if (_.kind == TokenKind.LeftBracket) { return "a left bracket"; }
        if (_.kind == TokenKind.String) { return "a string"; }
        if (_.kind == TokenKind.Colon) { return "a colon"; }
        if (_.kind == TokenKind.Plus) { return "a plus"; }
        return "eof";
    }
}

/// Result of a single `Tokenizer.next()` step.
pub struct NextTokenResult {
    pub token: Token;
    pub err: TokenError;

    pub static fn ok(tok: Token): NextTokenResult {
        return NextTokenResult { token: tok, err: TokenError.none() };
    }

    pub static fn fail(err: TokenError): NextTokenResult {
        return NextTokenResult { token: Token.eof(err.at), err: err };
    }

    pub fn isOk(): bool {
        return !_.err.isErr();
    }

    pub fn isEof(): bool {
        return _.isOk() && _.token.kind == TokenKind.Eof;
    }
}

/// Returns true if byte `b` is allowed in a TOML bare key (`[A-Za-z0-9_-]`).
pub fn isKeylikeByte(b: u8): bool {
    return (b >= 'A' && b <= 'Z')
        || (b >= 'a' && b <= 'z')
        || (b >= '0' && b <= '9')
        || b == '-'
        || b == '_';
}

/// Returns true if `s` can be emitted as an unquoted TOML bare key.
pub fn isValidBareKey(s: []const u8): bool {
    if (s.len == 0) {
        return false;
    }
    let i: usize = 0;
    while (i < s.len) {
        if (!isKeylikeByte(s[i])) {
            return false;
        }
        i += 1;
    }
    return true;
}

fn hexDigitVal(b: u8): i32 {
    if (b >= '0' && b <= '9') {
        return (b - '0') as i32;
    }
    if (b >= 'a' && b <= 'f') {
        return (b - 'a' + 10) as i32;
    }
    if (b >= 'A' && b <= 'F') {
        return (b - 'A' + 10) as i32;
    }
    return -1;
}

/// Encodes a Unicode scalar value `cp` into `buf` at `*len_out`, returning true on success.
fn encodeUtf8Scalar(buf: *[512]u8, len_out: *usize, cp: u32): bool {
    if (cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) {
        return false;
    }
    const pos: usize = len_out + 0;
    if (cp <= 0x7F) {
        if (pos + 1 > 512) { return false; }
        buf[pos] = cp as u8;
        len_out = pos + 1;
        return true;
    }
    if (cp <= 0x7FF) {
        if (pos + 2 > 512) { return false; }
        buf[pos] = (0xC0 | (cp >> 6)) as u8;
        buf[pos + 1] = (0x80 | (cp & 0x3F)) as u8;
        len_out = pos + 2;
        return true;
    }
    if (cp <= 0xFFFF) {
        if (pos + 3 > 512) { return false; }
        buf[pos] = (0xE0 | (cp >> 12)) as u8;
        buf[pos + 1] = (0x80 | ((cp >> 6) & 0x3F)) as u8;
        buf[pos + 2] = (0x80 | (cp & 0x3F)) as u8;
        len_out = pos + 3;
        return true;
    }
    if (pos + 4 > 512) { return false; }
    buf[pos] = (0xF0 | (cp >> 18)) as u8;
    buf[pos + 1] = (0x80 | ((cp >> 12) & 0x3F)) as u8;
    buf[pos + 2] = (0x80 | ((cp >> 6) & 0x3F)) as u8;
    buf[pos + 3] = (0x80 | (cp & 0x3F)) as u8;
    len_out = pos + 4;
    return true;
}

/// Stateful TOML v0.5.0 lexer (mirrors `basic_toml::tokens::Tokenizer`).
pub struct Tokenizer {
    pub input: []const u8;
    pub pos: usize;

    pub static fn init(input: []const u8): Tokenizer {
        let start: usize = 0;
        // Skip UTF-8 BOM (0xEF 0xBB 0xBF)
        if (input.len >= 3 && input[0] == 0xEF && input[1] == 0xBB && input[2] == 0xBF) {
            start = 3;
        }
        return Tokenizer { input: input, pos: start };
    }

    /// Returns the current byte offset into `input`.
    pub fn current(): usize {
        return _.pos;
    }

    /// Returns true if all input has been consumed.
    pub fn isEof(): bool {
        return _.pos >= _.input.len;
    }

    /// Peeks the current byte (with CRLF folded to `\n`), or 0 at EOF.
    fn peekByte(): u8 {
        if (_.pos >= _.input.len) {
            return 0;
        }
        let b = _.input[_.pos];
        if (b == '\r' && _.pos + 1 < _.input.len && _.input[_.pos + 1] == '\n') {
            return '\n';
        }
        return b;
    }

    /// Consumes one byte (folding `\r\n` into a single `\n`), returning the byte.
    fn nextByte(*_): u8 {
        if (_.pos >= _.input.len) {
            return 0;
        }
        let b = _.input[_.pos];
        if (b == '\r' && _.pos + 1 < _.input.len && _.input[_.pos + 1] == '\n') {
            _.pos += 2;
            return '\n';
        }
        _.pos += 1;
        return b;
    }

    fn eatByte(*_, expected: u8): bool {
        if (!_.isEof() && _.peekByte() == expected) {
            * = _.nextByte();
            return true;
        }
        return false;
    }

    /// Scans the next token from `input`.
    pub fn next(*_): NextTokenResult {
        if (_.isEof()) {
            return NextTokenResult.ok(Token.eof(_.pos));
        }
        let start = _.pos;
        let b = _.nextByte();
        if (b == '\n') {
            return NextTokenResult.ok(Token.init(TokenKind.Newline, Span.init(start, _.pos)));
        }
        if (b == ' ' || b == '\t') {
            while (!_.isEof()) {
                let nb = _.peekByte();
                if (nb == ' ' || nb == '\t') {
                    * = _.nextByte();
                } else {
                    break;
                }
            }
            return NextTokenResult.ok(Token.init(TokenKind.Whitespace, Span.init(start, _.pos)));
        }
        if (b == '#') {
            while (!_.isEof()) {
                let nb = _.peekByte();
                if (nb == '\n') {
                    break;
                }
                * = _.nextByte();
            }
            return NextTokenResult.ok(Token.init(TokenKind.Comment, Span.init(start, _.pos)));
        }
        if (b == '=') {
            return NextTokenResult.ok(Token.init(TokenKind.Equals, Span.init(start, _.pos)));
        }
        if (b == '.') {
            return NextTokenResult.ok(Token.init(TokenKind.Period, Span.init(start, _.pos)));
        }
        if (b == ',') {
            return NextTokenResult.ok(Token.init(TokenKind.Comma, Span.init(start, _.pos)));
        }
        if (b == ':') {
            return NextTokenResult.ok(Token.init(TokenKind.Colon, Span.init(start, _.pos)));
        }
        if (b == '+') {
            return NextTokenResult.ok(Token.init(TokenKind.Plus, Span.init(start, _.pos)));
        }
        if (b == '{') {
            return NextTokenResult.ok(Token.init(TokenKind.LeftBrace, Span.init(start, _.pos)));
        }
        if (b == '}') {
            return NextTokenResult.ok(Token.init(TokenKind.RightBrace, Span.init(start, _.pos)));
        }
        if (b == '[') {
            return NextTokenResult.ok(Token.init(TokenKind.LeftBracket, Span.init(start, _.pos)));
        }
        if (b == ']') {
            return NextTokenResult.ok(Token.init(TokenKind.RightBracket, Span.init(start, _.pos)));
        }
        if (b == '\'') {
            return _.literalString(start);
        }
        if (b == '"') {
            return _.basicString(start);
        }
        if (isKeylikeByte(b)) {
            while (!_.isEof() && isKeylikeByte(_.peekByte())) {
                * = _.nextByte();
            }
            return NextTokenResult.ok(Token.init(TokenKind.Keylike, Span.init(start, _.pos)));
        }
        return NextTokenResult.fail(TokenError.unexpected(start, b as u32));
    }

    /// Peeks the next token without advancing `pos`.
    pub fn peek(*_): NextTokenResult {
        let saved = _.pos;
        let res = _.next();
        _.pos = saved;
        return res;
    }

    /// Consumes the next token if its kind matches `expected`.
    pub fn eat(*_, expected: TokenKind): bool {
        let saved = _.pos;
        let res = _.next();
        if (res.isOk() && res.token.kind == expected) {
            return true;
        }
        _.pos = saved;
        return false;
    }

    /// Consumes optional horizontal whitespace (`' '` and `'\t'`).
    pub fn eatWhitespace(*_) {
        while (!_.isEof()) {
            let b = _.peekByte();
            if (b == ' ' || b == '\t') {
                * = _.nextByte();
            } else {
                break;
            }
        }
    }

    /// Consumes optional `# ...` comment up to (but not including) newline/EOF.
    pub fn eatComment(*_): bool {
        if (!_.isEof() && _.peekByte() == '#') {
            while (!_.isEof() && _.peekByte() != '\n') {
                * = _.nextByte();
            }
            return true;
        }
        return false;
    }

    /// Consumes a single newline (`\n` or `\r\n`), returning true if consumed.
    pub fn eatNewline(*_): bool {
        if (!_.isEof() && _.peekByte() == '\n') {
            * = _.nextByte();
            return true;
        }
        return false;
    }

    /// Consumes whitespace, comments, and newlines (used between top-level items and in arrays).
    pub fn skipTrivia(*_) {
        while (!_.isEof()) {
            let b = _.peekByte();
            if (b == ' ' || b == '\t' || b == '\n') {
                * = _.nextByte();
            } else if (b == '#') {
                * = _.eatComment();
            } else {
                break;
            }
        }
    }

    /// Parses a literal string (`'...'`) or multi-line literal string (`'''...'''`).
    fn literalString(*_, start: usize): NextTokenResult {
        let multiline = false;
        let tok = Token.init(TokenKind.String, Span.init(start, start));
        tok.has_decoded = true;

        // Check for '''
        if (_.eatByte('\'')) {
            if (_.eatByte('\'')) {
                multiline = true;
                tok.multiline = true;
                // Trim immediate newline after opening '''
                * = _.eatByte('\n');
            } else {
                // Empty literal string ''
                tok.span = Span.init(start, _.pos);
                tok.val_len = 0;
                return NextTokenResult.ok(tok);
            }
        }

        while (!_.isEof()) {
            let ch_pos = _.pos;
            let b = _.nextByte();
            if (b == '\'') {
                if (!multiline) {
                    tok.span = Span.init(start, _.pos);
                    return NextTokenResult.ok(tok);
                }
                // Check for closing ''' (up to 2 extra quotes allowed before closing ''')
                if (_.peekByte() == '\'' && _.pos + 1 < _.input.len && _.input[_.pos + 1] == '\'') {
                    * = _.nextByte();
                    * = _.nextByte();
                    // Handle 4 or 5 consecutive quotes: extra quotes belong to content
                    while (!_.isEof() && _.peekByte() == '\'' && tok.val_len < 512) {
                        * = _.nextByte();
                        tok.val_buf[tok.val_len] = '\'';
                        tok.val_len += 1;
                    }
                    tok.span = Span.init(start, _.pos);
                    return NextTokenResult.ok(tok);
                }
                if (tok.val_len < 512) {
                    tok.val_buf[tok.val_len] = '\'';
                    tok.val_len += 1;
                }
            } else if (b == '\n') {
                if (!multiline) {
                    return NextTokenResult.fail(TokenError.newlineInString(ch_pos));
                }
                if (tok.val_len < 512) {
                    tok.val_buf[tok.val_len] = '\n';
                    tok.val_len += 1;
                }
            } else if ((b < 0x20 && b != '\t') || b == 0x7F) {
                return NextTokenResult.fail(TokenError.invalidCharInString(ch_pos, b as u32));
            } else {
                if (tok.val_len < 512) {
                    tok.val_buf[tok.val_len] = b;
                    tok.val_len += 1;
                }
            }
        }

        return NextTokenResult.fail(TokenError.unterminatedString(start));
    }

    /// Parses a basic string (`"..."`) or multi-line basic string (`"""..."""`).
    fn basicString(*_, start: usize): NextTokenResult {
        let multiline = false;
        let tok = Token.init(TokenKind.String, Span.init(start, start));
        tok.has_decoded = true;

        // Check for """
        if (_.eatByte('"')) {
            if (_.eatByte('"')) {
                multiline = true;
                tok.multiline = true;
                // Trim immediate newline after opening """
                * = _.eatByte('\n');
            } else {
                // Empty basic string ""
                tok.span = Span.init(start, _.pos);
                tok.val_len = 0;
                return NextTokenResult.ok(tok);
            }
        }

        while (!_.isEof()) {
            let ch_pos = _.pos;
            let b = _.nextByte();
            if (b == '"') {
                if (!multiline) {
                    tok.span = Span.init(start, _.pos);
                    return NextTokenResult.ok(tok);
                }
                if (_.peekByte() == '"' && _.pos + 1 < _.input.len && _.input[_.pos + 1] == '"') {
                    * = _.nextByte();
                    * = _.nextByte();
                    while (!_.isEof() && _.peekByte() == '"' && tok.val_len < 512) {
                        * = _.nextByte();
                        tok.val_buf[tok.val_len] = '"';
                        tok.val_len += 1;
                    }
                    tok.span = Span.init(start, _.pos);
                    return NextTokenResult.ok(tok);
                }
                if (tok.val_len < 512) {
                    tok.val_buf[tok.val_len] = '"';
                    tok.val_len += 1;
                }
            } else if (b == '\\') {
                if (_.isEof()) {
                    return NextTokenResult.fail(TokenError.unterminatedString(start));
                }
                let esc_pos = _.pos;
                let esc = _.nextByte();
                if (esc == 'b') {
                    if (tok.val_len < 512) { tok.val_buf[tok.val_len] = 0x08; tok.val_len += 1; }
                } else if (esc == 't') {
                    if (tok.val_len < 512) { tok.val_buf[tok.val_len] = '\t'; tok.val_len += 1; }
                } else if (esc == 'n') {
                    if (tok.val_len < 512) { tok.val_buf[tok.val_len] = '\n'; tok.val_len += 1; }
                } else if (esc == 'f') {
                    if (tok.val_len < 512) { tok.val_buf[tok.val_len] = 0x0C; tok.val_len += 1; }
                } else if (esc == 'r') {
                    if (tok.val_len < 512) { tok.val_buf[tok.val_len] = '\r'; tok.val_len += 1; }
                } else if (esc == '"') {
                    if (tok.val_len < 512) { tok.val_buf[tok.val_len] = '"'; tok.val_len += 1; }
                } else if (esc == '\\') {
                    if (tok.val_len < 512) { tok.val_buf[tok.val_len] = '\\'; tok.val_len += 1; }
                } else if (esc == 'u' || esc == 'U') {
                    let digits: usize = 4;
                    if (esc == 'U') {
                        digits = 8;
                    }
                    let cp: u32 = 0;
                    let d: usize = 0;
                    while (d < digits) {
                        if (_.isEof()) {
                            return NextTokenResult.fail(TokenError.unterminatedString(start));
                        }
                        let hp = _.pos;
                        let hb = _.nextByte();
                        let hv = hexDigitVal(hb);
                        if (hv < 0) {
                            return NextTokenResult.fail(TokenError.invalidHexEscape(hp, hb as u32));
                        }
                        cp = (cp << 4) | (hv as u32);
                        d += 1;
                    }
                    if (!encodeUtf8Scalar(*tok.val_buf, *tok.val_len, cp)) {
                        return NextTokenResult.fail(TokenError.invalidEscapeValue(esc_pos, cp));
                    }
                } else if (multiline && (esc == ' ' || esc == '\t' || esc == '\n')) {
                    // Line-ending backslash in multiline basic string trims whitespace & newlines
                    let saw_nl = esc == '\n';
                    while (!_.isEof()) {
                        let nb = _.peekByte();
                        if (nb == ' ' || nb == '\t') {
                            * = _.nextByte();
                        } else if (nb == '\n') {
                            * = _.nextByte();
                            saw_nl = true;
                        } else {
                            break;
                        }
                    }
                    if (!saw_nl) {
                        return NextTokenResult.fail(TokenError.invalidEscape(esc_pos, esc as u32));
                    }
                } else {
                    return NextTokenResult.fail(TokenError.invalidEscape(esc_pos, esc as u32));
                }
            } else if (b == '\n') {
                if (!multiline) {
                    return NextTokenResult.fail(TokenError.newlineInString(ch_pos));
                }
                if (tok.val_len < 512) {
                    tok.val_buf[tok.val_len] = '\n';
                    tok.val_len += 1;
                }
            } else if ((b < 0x20 && b != '\t') || b == 0x7F) {
                return NextTokenResult.fail(TokenError.invalidCharInString(ch_pos, b as u32));
            } else {
                if (tok.val_len < 512) {
                    tok.val_buf[tok.val_len] = b;
                    tok.val_len += 1;
                }
            }
        }

        return NextTokenResult.fail(TokenError.unterminatedString(start));
    }
}
