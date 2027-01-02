// Source: crates.io/trust-dns-proto@0.23.2 (src/serialize/txt/zone_lex.rs)
// RFC 1035 §5.1 DNS Master Zone File & Presentation Format Lexer.
// Handles multiline parentheses, comments, quoted strings, \DDD and \X escapes,
// $ORIGIN/$TTL/$INCLUDE directives, @ origin token, leading-blank owner inheritance, and BIND TTL durations.

import { ProtoErr, LexerError, LexerErrorKind, fmtU64Into } from "./error.cp";
import { toAsciiUpper } from "./rr_domain.cp";

const std = @import("std");

import { OwnedBytes, ManagedVec } from "cap:col";

/// Maximum allowed token length in presentation format.
pub const MAX_TOKEN_LEN: usize = 8192;

/// Token kind produced by the zone file lexer.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum TokenKind: u8 {
    /// Leading horizontal whitespace at the start of a line (inherits previous owner name).
    Blank = 0,
    /// Unquoted or quoted character data token (unescaped payload).
    CharData = 1,
    /// Quoted string token (preserves empty string `""` and internal whitespace).
    QuotedString = 2,
    /// `$INCLUDE` directive.
    Include = 3,
    /// `$ORIGIN` directive.
    Origin = 4,
    /// `$TTL` directive.
    Ttl = 5,
    /// Standalone `@` representing the current `$ORIGIN`.
    At = 6,
    /// End of logical record line (not emitted inside parenthesized groups).
    Eol = 7,
    /// End of input stream.
    Eof = 8,
}

/// A single lexical token with its 1-based source position and owned unescaped text.
pub struct Token {
    kind: TokenKind = TokenKind.Eof;
    text: []u8 = "";
    line: usize = 1;
    col: usize = 1;
    owned: bool = false;

    pub static fn simple(kind: TokenKind, line: usize, col: usize): Token {
        return Token {
            kind: kind,
            text: "",
            line: line,
            col: col,
            owned: false,
        };
    }

    pub static fn withText(alloc: std.mem.Allocator, kind: TokenKind, data: []const u8, line: usize, col: usize): ProtoErr!Token {
        let copy = unsafe { alloc.alloc(u8, data.len) } catch return error.OutOfMemory;
        let i: usize = 0;
        while (i < data.len) {
            copy[i] = data[i];
            i += 1;
        }
        return Token {
            kind: kind,
            text: copy,
            line: line,
            col: col,
            owned: true,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owned && _.text.len > 0) {
            unsafe { alloc.free(_.text); }
        }
        _.text = "";
        _.owned = false;
    }

    pub fn asStr(): []const u8 { return _.text; }
    pub fn getKind(): TokenKind { return _.kind; }
    pub fn getLine(): usize { return _.line; }
    pub fn getCol(): usize { return _.col; }

    pub fn isData(): bool {
        return _.kind == TokenKind.CharData || _.kind == TokenKind.QuotedString || _.kind == TokenKind.At;
    }

    pub fn isEolOrEof(): bool {
        return _.kind == TokenKind.Eol || _.kind == TokenKind.Eof;
    }
}

/// Internal lexer state machine states.
@[Copy, Clone, PartialEq, Eq, Debug]
enum LexState: u8 {
    StartLine = 0,
    RestOfLine = 1,
    InComment = 2,
    InQuote = 3,
    InCharData = 4,
    InDirective = 5,
    InEscape = 6,
}

fn eqCiAscii(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) { return false; }
    let i: usize = 0;
    while (i < a.len) {
        if (toAsciiUpper(a[i]) != toAsciiUpper(b[i])) { return false; }
        i += 1;
    }
    return true;
}

fn isHorizSpace(ch: u8): bool {
    return ch == ' ' || ch == '\t';
}

fn isDigit(ch: u8): bool {
    return ch >= '0' && ch <= '9';
}

/// RFC 1035 §5.1 DNS Zone File Lexer.
pub struct Lexer {
    input: []const u8 = "";
    pos: usize = 0;
    line: usize = 1;
    col: usize = 1;
    at_line_start: bool = true;
    paren_depth: usize = 0;
    last_error: LexerError? = null;

    pub static fn init(input: []const u8): Lexer {
        return Lexer {
            input: input,
            pos: 0,
            line: 1,
            col: 1,
            at_line_start: true,
            paren_depth: 0,
            last_error: null,
        };
    }

    pub fn getLine(): usize { return _.line; }
    pub fn getCol(): usize { return _.col; }
    pub fn getPosition(): usize { return _.pos; }
    pub fn isAtEnd(): bool { return _.pos >= _.input.len; }
    pub fn getLastError(): LexerError? { return _.last_error; }

    fn peek(): u8? {
        if (_.pos >= _.input.len) { return null; }
        return _.input[_.pos];
    }

    fn peekAt(offset: usize): u8? {
        if (_.pos + offset >= _.input.len) { return null; }
        return _.input[_.pos + offset];
    }

    fn advance(*_): u8? {
        if (_.pos >= _.input.len) { return null; }
        const ch = _.input[_.pos];
        _.pos += 1;
        if (ch == '\n') {
            _.line += 1;
            _.col = 1;
        } else {
            _.col += 1;
        }
        return ch;
    }

    fn setError(*_, kind: LexerErrorKind, ch: u8): ProtoErr {
        _.last_error = LexerError.withChar(kind, _.line, _.col, ch);
        return _.last_error.?.toProtoErr();
    }

    /// Parse an escape sequence immediately following `\`.
    /// Supports `\DDD` (000..255 decimal octet) and `\X` (literal character).
    fn readEscapeByte(*_): ProtoErr!u8 {
        const first = _.advance() ?? return _.setError(LexerErrorKind.EscapeSequenceTooShort, 0);
        if (isDigit(first)) {
            const second = _.advance() ?? return _.setError(LexerErrorKind.EscapeSequenceTooShort, first);
            const third = _.advance() ?? return _.setError(LexerErrorKind.EscapeSequenceTooShort, second);
            if (!isDigit(second) || !isDigit(third)) {
                return _.setError(LexerErrorKind.UnrecognizedOctet, second);
            }
            const val: u16 = ((first - '0') as u16) * 100
                + ((second - '0') as u16) * 10
                + ((third - '0') as u16);
            if (val > 255) {
                return _.setError(LexerErrorKind.InvalidDecimalEscape, first);
            }
            return val as u8;
        }
        return first;
    }

    /// Skip comment from `;` until end of line (does not consume `\n`).
    fn skipComment(*_) {
        while (ch := _.peek()) {
            if (ch == '\n' || ch == '\r') {
                break;
            }
            * = _.advance();
        }
    }

    /// Read a quoted string starting immediately after the opening `"`.
    fn readQuotedString(*_, alloc: std.mem.Allocator, start_line: usize, start_col: usize): ProtoErr!Token {
        let buf = OwnedBytes.init(alloc);

        while (true) {
            const ch = _.advance() ?? return _.setError(LexerErrorKind.UnclosedQuotedString, '"');
            if (ch == '"') {
                return Token.withText(alloc, TokenKind.QuotedString, buf.items, start_line, start_col);
            }
            if (ch == '\\') {
                const escaped = _.readEscapeByte()?;
                buf.appendByte(escaped) catch return error.OutOfMemory;
            } else {
                if (buf.items.len >= MAX_TOKEN_LEN) {
                    return _.setError(LexerErrorKind.TokenTooLong, ch);
                }
                buf.appendByte(ch) catch return error.OutOfMemory;
            }
        }
    }

    /// Read an unquoted character data token (may contain escapes `\X` or `\DDD`).
    fn readCharData(*_, alloc: std.mem.Allocator, start_line: usize, start_col: usize): ProtoErr!Token {
        let buf = OwnedBytes.init(alloc);
        defer buf.deinit();

        while (ch := _.peek()) {
            if (isHorizSpace(ch) || ch == '\n' || ch == '\r' || ch == ';' || ch == '(' || ch == ')' || ch == '"') {
                break;
            }
            * = _.advance();
            if (ch == '\\') {
                const escaped = _.readEscapeByte()?;
                buf.appendByte(escaped) catch return error.OutOfMemory;
            } else {
                if (buf.items.len >= MAX_TOKEN_LEN) {
                    return _.setError(LexerErrorKind.TokenTooLong, ch);
                }
                buf.appendByte(ch) catch return error.OutOfMemory;
            }
        }

        // Check standalone `@` token
        if (buf.items.len == 1 && buf.items[0] == '@') {
            return Token.withText(alloc, TokenKind.At, "@", start_line, start_col);
        }
        return Token.withText(alloc, TokenKind.CharData, buf.items, start_line, start_col);
    }

    /// Read a `$DIRECTIVE` token (`$ORIGIN`, `$TTL`, `$INCLUDE`) starting immediately after `$`.
    fn readDirective(*_, alloc: std.mem.Allocator, start_line: usize, start_col: usize): ProtoErr!Token {
        let buf: [32]u8 = [0; 32];
        let len: usize = 0;
        while (ch := _.peek()) {
            if (isHorizSpace(ch) || ch == '\n' || ch == '\r' || ch == ';') {
                break;
            }
            * = _.advance();
            if (len < 32) {
                buf[len] = ch;
                len += 1;
            }
        }
        const word = buf[0..len];
        if (eqCiAscii(word, "ORIGIN")) {
            return Token.withText(alloc, TokenKind.Origin, "$ORIGIN", start_line, start_col);
        }
        if (eqCiAscii(word, "TTL")) {
            return Token.withText(alloc, TokenKind.Ttl, "$TTL", start_line, start_col);
        }
        if (eqCiAscii(word, "INCLUDE")) {
            return Token.withText(alloc, TokenKind.Include, "$INCLUDE", start_line, start_col);
        }
        return _.setError(LexerErrorKind.UnrecognizedDollar, '$');
    }

    /// Produce the next token from the zone file input stream.
    pub fn nextToken(*_, alloc: std.mem.Allocator): ProtoErr!Token {
        while (true) {
            const ch_opt = _.peek();
            if (ch_opt == null) {
                if (_.paren_depth > 0) {
                    return _.setError(LexerErrorKind.UnclosedList, '(');
                }
                return Token.simple(TokenKind.Eof, _.line, _.col);
            }
            const ch = ch_opt.?;
            const start_line = _.line;
            const start_col = _.col;

            // Handle line breaks
            if (ch == '\r' || ch == '\n') {
                * = _.advance();
                if (ch == '\r') {
                    if (next_ch := _.peek()) {
                        if (next_ch == '\n') { * = _.advance(); }
                    }
                }
                if (_.paren_depth > 0) {
                    // Inside parenthesized multiline group, newlines act as whitespace.
                    continue;
                }
                _.at_line_start = true;
                return Token.simple(TokenKind.Eol, start_line, start_col);
            }

            // Handle comments
            if (ch == ';') {
                _.skipComment();
                continue;
            }

            // Handle horizontal whitespace
            if (isHorizSpace(ch)) {
                const was_line_start = _.at_line_start;
                while (w := _.peek()) {
                    if (!isHorizSpace(w)) { break; }
                    * = _.advance();
                }
                _.at_line_start = false;
                // Only emit Blank if at line start, not inside parens, and followed by real content (not comment/EOL/EOF)
                if (was_line_start && _.paren_depth == 0) {
                    if (next_ch := _.peek()) {
                        if (next_ch != '\n' && next_ch != '\r' && next_ch != ';') {
                            return Token.simple(TokenKind.Blank, start_line, start_col);
                        }
                    }
                }
                continue;
            }

            // Handle multiline parentheses
            if (ch == '(') {
                if (_.paren_depth > 0) {
                    return _.setError(LexerErrorKind.NestingTooDeep, '(');
                }
                * = _.advance();
                _.paren_depth += 1;
                _.at_line_start = false;
                continue;
            }
            if (ch == ')') {
                if (_.paren_depth == 0) {
                    return _.setError(LexerErrorKind.UnmatchedClosingParen, ')');
                }
                * = _.advance();
                _.paren_depth -= 1;
                _.at_line_start = false;
                continue;
            }

            // Handle `$DIRECTIVE` at start of line
            if (ch == '$' && _.at_line_start && _.paren_depth == 0) {
                * = _.advance();
                _.at_line_start = false;
                return _.readDirective(alloc, start_line, start_col);
            }

            // Handle quoted string
            if (ch == '"') {
                * = _.advance();
                _.at_line_start = false;
                return _.readQuotedString(alloc, start_line, start_col);
            }

            // Otherwise, unquoted character data
            _.at_line_start = false;
            return _.readCharData(alloc, start_line, start_col);
        }
    }

    /// Tokenize the entire input into a `TokenStream`.
    pub fn tokenizeAll(*_, alloc: std.mem.Allocator): ProtoErr!TokenStream {
        let stream = TokenStream.empty();
        errdefer stream.deinit(alloc);
        while (true) {
            const tok = _.nextToken(alloc)?;
            const is_eof = tok.kind == TokenKind.Eof;
            stream.pushToken(alloc, tok) catch {
                let tmp = tok;
                tmp.deinit(alloc);
                return error.OutOfMemory;
            };
            if (is_eof) { break; }
        }
        return stream;
    }
}

/// Owned sequence of tokens with cursor, peek, and line-slicing helpers for `ZoneParser`.
pub struct TokenStream {
    tokens: ManagedVec<Token>? = null;
    cursor: usize = 0;

    pub static fn empty(): TokenStream {
        return TokenStream {};
    }

    pub fn pushToken(*_, alloc: std.mem.Allocator, tok: Token): ProtoErr!void {
        if (_.tokens == null) {
            _.tokens = ManagedVec<Token>.init(alloc);
        }
        _.tokens.?.push(tok) catch return error.OutOfMemory;
    }

    pub fn tokensSlice(): []const Token {
        if (_.tokens == null) { return &.{}; }
        return _.tokens.?.items;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.tokens != null) {
            let i: usize = 0;
            while (i < _.tokens.?.items.len) {
                _.tokens.?.items[i].deinit(alloc);
                i += 1;
            }
            _.tokens.?.deinit();
            _.tokens = null;
        }
    }

    pub fn len(): usize {
        if (_.tokens == null) { return 0; }
        return _.tokens.?.items.len;
    }
    pub fn getCursor(): usize { return _.cursor; }
    pub fn setCursor(*_, idx: usize) { _.cursor = idx; }
    pub fn remaining(): usize {
        const sl = _.tokensSlice();
        if (_.cursor >= sl.len) { return 0; }
        return sl.len - _.cursor;
    }

    pub fn peek(): Token? {
        const sl = _.tokensSlice();
        if (_.cursor >= sl.len) { return null; }
        return sl[_.cursor];
    }

    pub fn peekAt(offset: usize): Token? {
        const sl = _.tokensSlice();
        if (_.cursor + offset >= sl.len) { return null; }
        return sl[_.cursor + offset];
    }

    pub fn next(*_): Token? {
        const sl = _.tokensSlice();
        if (_.cursor >= sl.len) { return null; }
        const tok = sl[_.cursor];
        _.cursor += 1;
        return tok;
    }

    /// Skip any consecutive `Eol` tokens.
    pub fn skipEols(*_) {
        while (tok := _.peek()) {
            if (tok.kind != TokenKind.Eol) { break; }
            _.cursor += 1;
        }
    }

    /// Collect all remaining tokens on the current logical line (up to `Eol` or `Eof`) as a slice.
    pub fn consumeLineRest(*_): []const Token {
        const sl = _.tokensSlice();
        const start = _.cursor;
        while (_.cursor < sl.len) {
            const k = sl[_.cursor].kind;
            if (k == TokenKind.Eol || k == TokenKind.Eof) {
                break;
            }
            _.cursor += 1;
        }
        const end = _.cursor;
        if (_.cursor < sl.len && sl[_.cursor].kind == TokenKind.Eol) {
            _.cursor += 1;
        }
        return sl[start..end];
    }
}

// ============================================================================
// BIND TTL Duration Parser (RFC 1035 / BIND 8+ `1w2d3h4m5s` & plain seconds)
// ============================================================================

/// Parse a BIND/RFC 1035 TTL duration string (e.g., `"3600"`, `"1h30m"`, `"1w2d"`, `"24H"`).
pub fn parseTtlDuration(s: []const u8): ProtoErr!u32 {
    if (s.len == 0) {
        return error.ParseInt;
    }
    let total: u64 = 0;
    let cur: u64 = 0;
    let has_digit = false;
    let i: usize = 0;
    while (i < s.len) {
        const ch = s[i];
        if (isDigit(ch)) {
            has_digit = true;
            cur = cur * 10 + ((ch - '0') as u64);
            if (cur > 0xFFFFFFFF) { return error.Overflow; }
        } else {
            if (!has_digit) { return error.ParseInt; }
            const mult: u64 = switch (toAsciiUpper(ch)) {
                'S' => 1,
                'M' => 60,
                'H' => 3600,
                'D' => 86400,
                'W' => 604800,
                else => return error.ParseInt,
            };
            const term = cur * mult;
            if (total + term > 0xFFFFFFFF) { return error.Overflow; }
            total += term;
            cur = 0;
            has_digit = false;
        }
        i += 1;
    }
    if (has_digit) {
        if (total + cur > 0xFFFFFFFF) { return error.Overflow; }
        total += cur;
    }
    return total as u32;
}

/// Parse an unsigned 32-bit decimal integer strictly.
pub fn parseU32Strict(s: []const u8): ProtoErr!u32 {
    if (s.len == 0 || s.len > 10) { return error.ParseInt; }
    let acc: u64 = 0;
    let i: usize = 0;
    while (i < s.len) {
        if (!isDigit(s[i])) { return error.ParseInt; }
        acc = acc * 10 + ((s[i] - '0') as u64);
        if (acc > 0xFFFFFFFF) { return error.Overflow; }
        i += 1;
    }
    return acc as u32;
}

/// Parse an unsigned 16-bit decimal integer strictly.
pub fn parseU16Strict(s: []const u8): ProtoErr!u16 {
    const v = parseU32Strict(s)?;
    if (v > 65535) { return error.Overflow; }
    return v as u16;
}

/// Parse an unsigned 8-bit decimal integer strictly.
pub fn parseU8Strict(s: []const u8): ProtoErr!u8 {
    const v = parseU32Strict(s)?;
    if (v > 255) { return error.Overflow; }
    return v as u8;
}

/// Parse a signed 32-bit integer (also accepting BIND TTL duration suffixes for SOA timers).
pub fn parseI32Duration(s: []const u8): ProtoErr!i32 {
    if (s.len == 0) { return error.ParseInt; }
    if (s[0] == '-') {
        const mag = parseU32Strict(s[1..s.len])?;
        if (mag > 0x80000000) { return error.Overflow; }
        return -((mag as i64) as i32);
    }
    const val = parseTtlDuration(s)?;
    if (val > 0x7FFFFFFF) { return error.Overflow; }
    return val as i32;
}

/// Format a TTL in seconds as a human-readable BIND duration string (or plain decimal).
pub fn formatTtlInto(dst: []u8, ttl: u32): ProtoErr![]const u8 {
    const pos = fmtU64Into(dst, 0, ttl as u64);
    if (pos == 0) { return error.BufferTooSmall; }
    return dst[0..pos];
}

// ============================================================================
// Presentation Format Escaping, Unescaping & Human-Readable Duration Formatter
// ============================================================================

/// Returns true if a string requires double-quoting in BIND zone presentation format.
pub fn needsZoneQuoting(s: []const u8): bool {
    if (s.len == 0) { return true; }
    let i: usize = 0;
    while (i < s.len) {
        const ch = s[i];
        if (ch <= 0x20 || ch > 0x7E || ch == '"' || ch == ';' || ch == '(' || ch == ')' || ch == '\\') {
            return true;
        }
        i += 1;
    }
    return false;
}

/// Escape raw bytes into a presentation-format string (escaping `\`, `"`, `;`, `(`, `)`, and non-printable bytes as `\DDD`).
pub fn escapeZoneTextInto(dst: []u8, src: []const u8): ProtoErr![]const u8 {
    let pos: usize = 0;
    let i: usize = 0;
    while (i < src.len) {
        const b = src[i];
        if (b == '"' || b == '\\' || b == ';' || b == '(' || b == ')') {
            if (pos + 2 > dst.len) { return error.BufferTooSmall; }
            dst[pos] = '\\';
            dst[pos + 1] = b;
            pos += 2;
        } else if (b >= 0x20 && b <= 0x7E) {
            if (pos >= dst.len) { return error.BufferTooSmall; }
            dst[pos] = b;
            pos += 1;
        } else {
            if (pos + 4 > dst.len) { return error.BufferTooSmall; }
            dst[pos] = '\\';
            dst[pos + 1] = ('0' as u8) + (b / 100);
            dst[pos + 2] = ('0' as u8) + ((b / 10) % 10);
            dst[pos + 3] = ('0' as u8) + (b % 10);
            pos += 4;
        }
        i += 1;
    }
    return dst[0..pos];
}

/// Unescape a DNS presentation-format string containing `\DDD` or `\X` escape sequences.
pub fn unescapeZoneTextInto(dst: []u8, src: []const u8): ProtoErr![]const u8 {
    let pos: usize = 0;
    let i: usize = 0;
    while (i < src.len) {
        if (pos >= dst.len) { return error.BufferTooSmall; }
        if (src[i] == '\\') {
            if (i + 1 >= src.len) { return error.InvalidEscape; }
            const next = src[i + 1];
            if (isDigit(next)) {
                if (i + 3 >= src.len) { return error.InvalidEscape; }
                const d1 = src[i + 2];
                const d2 = src[i + 3];
                if (!isDigit(d1) || !isDigit(d2)) { return error.InvalidEscape; }
                const val: u16 = ((next - '0') as u16) * 100 + ((d1 - '0') as u16) * 10 + ((d2 - '0') as u16);
                if (val > 255) { return error.InvalidEscape; }
                dst[pos] = val as u8;
                pos += 1;
                i += 4;
            } else {
                dst[pos] = next;
                pos += 1;
                i += 2;
            }
        } else {
            dst[pos] = src[i];
            pos += 1;
            i += 1;
        }
    }
    return dst[0..pos];
}

/// Format a TTL in seconds into compact human-readable BIND duration syntax (e.g., `1w2d3h4m5s`).
pub fn formatHumanDurationInto(dst: []u8, ttl_secs: u32): ProtoErr![]const u8 {
    if (ttl_secs == 0) {
        if (dst.len < 2) { return error.BufferTooSmall; }
        dst[0] = '0';
        dst[1] = 's';
        return dst[0..2];
    }
    let rem = ttl_secs;
    let pos: usize = 0;
    const units: [5]u32 = [604800, 86400, 3600, 60, 1];
    const suffixes: [5]u8 = ['w', 'd', 'h', 'm', 's'];
    let i: usize = 0;
    while (i < 5) {
        const q = rem / units[i];
        if (q > 0) {
            pos = fmtU64Into(dst, pos, q as u64);
            if (pos >= dst.len) { return error.BufferTooSmall; }
            dst[pos] = suffixes[i];
            pos += 1;
            rem = rem % units[i];
        }
        i += 1;
    }
    return dst[0..pos];
}
