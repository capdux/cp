// Source: crates.io/toml (https://github.com/toml-rs/toml)
// 1:1 CP port of `toml_parser::lexer` (`TokenKind`, `Token`, `Lexer`, `TokenStream`).

const std = @import("std");
import { ManagedVec } from "cap:col";
import { Source, SourceSpan, Encoding } from "./source.cp";

/// Compile-time feature gate for `toml_parser` lexical analysis.
const FEATURE_TOML_LEXER: bool = true;

/// Lexical token kind mirroring `toml_parser::lexer::TokenKind`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum TokenKind: u8 {
    /// `.` key separator.
    Dot = 0,
    /// `=` key-value separator.
    Equals = 1,
    /// `,` array / inline-table value separator.
    Comma = 2,
    /// `[` open table header or array.
    LeftSquareBracket = 3,
    /// `]` close table header or array.
    RightSquareBracket = 4,
    /// `{` open inline table.
    LeftCurlyBracket = 5,
    /// `}` close inline table.
    RightCurlyBracket = 6,
    /// Horizontal whitespace (`' '` or `'\t'`).
    Whitespace = 7,
    /// `# ...` comment up to (not including) newline.
    Comment = 8,
    /// `\n` or `\r\n` newline.
    Newline = 9,
    /// `'...'` single-line literal string.
    LiteralString = 10,
    /// `"..."` single-line basic string.
    BasicString = 11,
    /// `'''...'''` multi-line literal string.
    MlLiteralString = 12,
    /// `"""..."""` multi-line basic string.
    MlBasicString = 13,
    /// Unquoted bare key, boolean, integer, float, or datetime atom.
    Atom = 14,
    /// End-of-input sentinel.
    Eof = 15,

    /// Returns the human-readable description of this token kind.
    pub fn description(): []const u8 {
        switch (_) {
            .Dot => return "`.`",
            .Equals => return "`=`",
            .Comma => return "`,`",
            .LeftSquareBracket => return "`[`",
            .RightSquareBracket => return "`]`",
            .LeftCurlyBracket => return "`{`",
            .RightCurlyBracket => return "`}`",
            .Whitespace => return "whitespace",
            .Comment => return "comment",
            .Newline => return "newline",
            .LiteralString => return "literal string",
            .BasicString => return "basic string",
            .MlLiteralString => return "multi-line literal string",
            .MlBasicString => return "multi-line basic string",
            .Atom => return "atom",
            .Eof => return "end of input",
        }
    }

    /// Returns the `Encoding` if this token is a quoted string, otherwise `null`.
    pub fn encoding(): Encoding? {
        switch (_) {
            .LiteralString => return Encoding.LiteralString,
            .MlLiteralString => return Encoding.MlLiteralString,
            .BasicString => return Encoding.BasicString,
            .MlBasicString => return Encoding.MlBasicString,
            else => return null,
        }
    }

    /// Returns `true` if this token is a trivia token (whitespace, comment, or newline).
    pub fn isTrivia(): bool {
        return _ == .Whitespace or _ == .Comment or _ == .Newline;
    }

    /// Returns `true` if this token is a quoted string token.
    pub fn isString(): bool {
        return _ == .LiteralString or _ == .BasicString or _ == .MlLiteralString or _ == .MlBasicString;
    }
}

/// A single lexed TOML token carrying its `TokenKind` and `SourceSpan` (`toml_parser::lexer::Token`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Token {
    /// Lexical category.
    pub kind: TokenKind = .Eof,
    /// Byte span in the source document.
    pub span: SourceSpan = SourceSpan{},

    /// Constructs a new `Token`.
    pub static fn new(kind: TokenKind, span: SourceSpan): Token {
        return Token{ kind: kind, span: span };
    }

    /// Returns the token kind.
    pub fn getKind(): TokenKind {
        return _.kind;
    }

    /// Returns the token span.
    pub fn getSpan(): SourceSpan {
        return _.span;
    }

    /// Extracts the raw slice from `source`.
    pub fn rawSlice(source: Source): []const u8 {
        if (r := source.getSpan(_.span)) {
            return r.asStr();
        }
        return "";
    }
}

/// Returns `true` if `b` is horizontal TOML whitespace (`' '` or `'\t'`).
pub fn isWsByte(b: u8): bool {
    return b == ' ' or b == '\t';
}

/// Returns `true` if `b` is a delimiter that terminates an unquoted `Atom` token.
pub fn isAtomTerminator(b: u8): bool {
    return b == ' ' or b == '\t' or b == '\n' or b == '\r'
        or b == '#' or b == '.' or b == '=' or b == ','
        or b == '[' or b == ']' or b == '{' or b == '}'
        or b == '"' or b == '\'';
}

/// Zero-allocation TOML 1.0/1.1 lexer mirroring `toml_parser::lexer::Lexer`.
///
/// Produces a lossless stream of tokens covering every byte of the input (including
/// whitespace, comments, and newlines) so that format-preserving CST editors can
/// round-trip documents byte-for-byte.
@[Copy, Clone, Debug]
pub struct Lexer {
    /// Input UTF-8 buffer.
    pub input: []const u8 = "",
    /// Current byte cursor.
    pub offset: usize = 0,

    /// Creates a new `Lexer` positioned at the start of `source`.
    pub static fn new(source: Source): Lexer {
        return Lexer{
            input: source.input,
            offset: 0,
        };
    }

    /// Creates a new `Lexer` from a raw byte slice.
    pub static fn fromSlice(input: []const u8): Lexer {
        return Lexer{
            input: input,
            offset: 0,
        };
    }

    /// Returns `true` if the lexer has reached the end of input.
    pub fn isEof(): bool {
        return _.offset >= _.input.len;
    }

    /// Returns the current byte offset.
    pub fn cursor(): usize {
        return _.offset;
    }

    /// Peeks the current byte without advancing, or `null` at EOF.
    pub fn peekByte(): u8? {
        if (_.offset >= _.input.len) {
            return null;
        }
        return _.input[_.offset];
    }

    /// Peeks the byte at `offset + lookahead`, or `null` if out of bounds.
    pub fn peekAt(lookahead: usize): u8? {
        let idx = _.offset + lookahead;
        if (idx >= _.input.len) {
            return null;
        }
        return _.input[idx];
    }

    /// Scans and returns the next `Token`, or `null` at EOF.
    pub fn nextToken(*_): Token? {
        if (_.offset >= _.input.len) {
            return null;
        }
        let start = _.offset;
        let b = _.input[start];

        // Single-character punctuation
        if (b == '.') {
            _.offset += 1;
            return Token.new(.Dot, SourceSpan.new(start, _.offset));
        }
        if (b == '=') {
            _.offset += 1;
            return Token.new(.Equals, SourceSpan.new(start, _.offset));
        }
        if (b == ',') {
            _.offset += 1;
            return Token.new(.Comma, SourceSpan.new(start, _.offset));
        }
        if (b == '[') {
            _.offset += 1;
            return Token.new(.LeftSquareBracket, SourceSpan.new(start, _.offset));
        }
        if (b == ']') {
            _.offset += 1;
            return Token.new(.RightSquareBracket, SourceSpan.new(start, _.offset));
        }
        if (b == '{') {
            _.offset += 1;
            return Token.new(.LeftCurlyBracket, SourceSpan.new(start, _.offset));
        }
        if (b == '}') {
            _.offset += 1;
            return Token.new(.RightCurlyBracket, SourceSpan.new(start, _.offset));
        }

        // Horizontal whitespace run
        if (isWsByte(b)) {
            return _.lexWhitespace();
        }

        // Comment `# ...`
        if (b == '#') {
            return _.lexComment();
        }

        // Newlines: `\n` or `\r\n` (standalone `\r` is consumed as Newline for recovery)
        if (b == '\n') {
            _.offset += 1;
            return Token.new(.Newline, SourceSpan.new(start, _.offset));
        }
        if (b == '\r') {
            if (_.offset + 1 < _.input.len and _.input[_.offset + 1] == '\n') {
                _.offset += 2;
            } else {
                _.offset += 1;
            }
            return Token.new(.Newline, SourceSpan.new(start, _.offset));
        }

        // Basic / multi-line basic strings (`"` or `"""`)
        if (b == '"') {
            if (_.startsWith("\"\"\"")) {
                return _.lexMlBasicString();
            }
            return _.lexBasicString();
        }

        // Literal / multi-line literal strings (`'` or `'''`)
        if (b == '\'') {
            if (_.startsWith("'''")) {
                return _.lexMlLiteralString();
            }
            return _.lexLiteralString();
        }

        // Unquoted atom (bare key, number, bool, or datetime)
        return _.lexAtom();
    }

    /// Tokenizes the entire remaining input into `out`.
    pub fn collectAll(*_, allocator: std.mem.Allocator, out: *ManagedVec<Token>): !void {
        * = allocator;
        while (true) {
            let tok_opt = _.nextToken();
            if (tok := tok_opt) {
                try out.push(tok);
            } else {
                break;
            }
        }
    }

    /// Returns `true` if the remaining input starts with `prefix`.
    fn startsWith(prefix: []const u8): bool {
        if (_.offset + prefix.len > _.input.len) {
            return false;
        }
        return std.mem.eql(u8, _.input[_.offset.._.offset + prefix.len], prefix);
    }

    /// Scans a contiguous run of `' '` and `'\t'`.
    fn lexWhitespace(*_): Token {
        let start = _.offset;
        while (_.offset < _.input.len and isWsByte(_.input[_.offset])) {
            _.offset += 1;
        }
        return Token.new(.Whitespace, SourceSpan.new(start, _.offset));
    }

    /// Scans a `#` comment up to (not including) `\r` or `\n`.
    fn lexComment(*_): Token {
        let start = _.offset;
        _.offset += 1;
        while (_.offset < _.input.len) {
            let c = _.input[_.offset];
            if (c == '\n' or c == '\r') {
                break;
            }
            _.offset += 1;
        }
        return Token.new(.Comment, SourceSpan.new(start, _.offset));
    }

    /// Scans a single-line basic string `"..."`, handling backslash escapes and recovering on newline/EOF.
    fn lexBasicString(*_): Token {
        let start = _.offset;
        _.offset += 1; // opening '"'
        let escaped = false;
        while (_.offset < _.input.len) {
            let c = _.input[_.offset];
            if (escaped) {
                if (c == '\n' or c == '\r') {
                    // Unterminated basic string on newline; stop before newline for recovery
                    break;
                }
                escaped = false;
                _.offset += 1;
            } else if (c == '\\') {
                escaped = true;
                _.offset += 1;
            } else if (c == '"') {
                _.offset += 1;
                break;
            } else if (c == '\n' or c == '\r') {
                // Unterminated basic string
                break;
            } else {
                _.offset += 1;
            }
        }
        return Token.new(.BasicString, SourceSpan.new(start, _.offset));
    }

    /// Scans a multi-line basic string `"""..."""` (allowing up to 2 trailing quotes before closing `"""`).
    fn lexMlBasicString(*_): Token {
        let start = _.offset;
        _.offset += 3; // opening '"""'
        let escaped = false;
        while (_.offset < _.input.len) {
            let c = _.input[_.offset];
            if (escaped) {
                escaped = false;
                _.offset += 1;
            } else if (c == '\\') {
                escaped = true;
                _.offset += 1;
            } else if (c == '"' and _.startsWith("\"\"\"")) {
                // Count consecutive quotes (up to 5 quotes: 2 content quotes + 3 closing quotes)
                let q_count: usize = 0;
                while (_.offset + q_count < _.input.len and _.input[_.offset + q_count] == '"' and q_count < 5) {
                    q_count += 1;
                }
                _.offset += q_count;
                break;
            } else {
                _.offset += 1;
            }
        }
        return Token.new(.MlBasicString, SourceSpan.new(start, _.offset));
    }

    /// Scans a single-line literal string `'...'`, recovering on newline/EOF.
    fn lexLiteralString(*_): Token {
        let start = _.offset;
        _.offset += 1; // opening '\''
        while (_.offset < _.input.len) {
            let c = _.input[_.offset];
            if (c == '\'') {
                _.offset += 1;
                break;
            }
            if (c == '\n' or c == '\r') {
                break;
            }
            _.offset += 1;
        }
        return Token.new(.LiteralString, SourceSpan.new(start, _.offset));
    }

    /// Scans a multi-line literal string `'''...'''` (allowing up to 2 trailing quotes before closing `'''`).
    fn lexMlLiteralString(*_): Token {
        let start = _.offset;
        _.offset += 3; // opening "'''"
        while (_.offset < _.input.len) {
            let c = _.input[_.offset];
            if (c == '\'' and _.startsWith("'''")) {
                let q_count: usize = 0;
                while (_.offset + q_count < _.input.len and _.input[_.offset + q_count] == '\'' and q_count < 5) {
                    q_count += 1;
                }
                _.offset += q_count;
                break;
            }
            _.offset += 1;
        }
        return Token.new(.MlLiteralString, SourceSpan.new(start, _.offset));
    }

    /// Scans an unquoted atom (including date/time with space separator `YYYY-MM-DD HH:MM...` when applicable).
    fn lexAtom(*_): Token {
        let start = _.offset;
        while (_.offset < _.input.len) {
            let c = _.input[_.offset];
            if (isAtomTerminator(c)) {
                // TOML allows a single space between date and time: `1979-05-27 07:32:00Z`
                if (c == ' ' and (_.offset - start) == 10 and _.looksLikeDatePrefix(start) and _.looksLikeTimeAt(_.offset + 1)) {
                    _.offset += 1;
                    continue;
                }
                break;
            }
            _.offset += 1;
        }
        if (_.offset == start and _.offset < _.input.len) {
            _.offset += 1;
        }
        return Token.new(.Atom, SourceSpan.new(start, _.offset));
    }

    /// Checks whether `input[start..start+10]` matches `DDDD-DD-DD`.
    fn looksLikeDatePrefix(start: usize): bool {
        if (start + 10 > _.input.len) {
            return false;
        }
        return isAsciiDigit(_.input[start])
            and isAsciiDigit(_.input[start + 1])
            and isAsciiDigit(_.input[start + 2])
            and isAsciiDigit(_.input[start + 3])
            and _.input[start + 4] == '-'
            and isAsciiDigit(_.input[start + 5])
            and isAsciiDigit(_.input[start + 6])
            and _.input[start + 7] == '-'
            and isAsciiDigit(_.input[start + 8])
            and isAsciiDigit(_.input[start + 9]);
    }

    /// Checks whether `input[pos..pos+5]` matches `DD:DD`.
    fn looksLikeTimeAt(pos: usize): bool {
        if (pos + 5 > _.input.len) {
            return false;
        }
        return isAsciiDigit(_.input[pos])
            and isAsciiDigit(_.input[pos + 1])
            and _.input[pos + 2] == ':'
            and isAsciiDigit(_.input[pos + 3])
            and isAsciiDigit(_.input[pos + 4]);
    }
}

/// Returns `true` if `b` is an ASCII decimal digit `'0'..'9'`.
fn isAsciiDigit(b: u8): bool {
    return b >= '0' and b <= '9';
}

/// Buffered lookahead token stream over a slice of `Token`s (`toml_parser::lexer::Stream`).
@[Copy, Clone, Debug]
pub struct TokenStream {
    /// Lexed tokens.
    pub tokens: []const Token = [],
    /// Current index in `tokens`.
    pub pos: usize = 0,

    /// Creates a `TokenStream` over `tokens`.
    pub static fn new(tokens: []const Token): TokenStream {
        return TokenStream{ tokens: tokens, pos: 0 };
    }

    /// Returns `true` if no more tokens remain.
    pub fn isEmpty(): bool {
        return _.pos >= _.tokens.len;
    }

    /// Returns the number of remaining tokens.
    pub fn remaining(): usize {
        if (_.pos >= _.tokens.len) {
            return 0;
        }
        return _.tokens.len - _.pos;
    }

    /// Peeks the next token without advancing.
    pub fn peek(): Token? {
        if (_.pos >= _.tokens.len) {
            return null;
        }
        return _.tokens[_.pos];
    }

    /// Peeks the token at `pos + offset` without advancing.
    pub fn peekN(offset: usize): Token? {
        let idx = _.pos + offset;
        if (idx >= _.tokens.len) {
            return null;
        }
        return _.tokens[idx];
    }

    /// Consumes and returns the next token, or `null` at end of stream.
    pub fn nextToken(*_): Token? {
        if (_.pos >= _.tokens.len) {
            return null;
        }
        let tok = _.tokens[_.pos];
        _.pos += 1;
        return tok;
    }

    /// Advances the stream by one token if not at end.
    pub fn bump(*_) {
        if (_.pos < _.tokens.len) {
            _.pos += 1;
        }
    }

    /// Saves the current cursor position for backtracking.
    pub fn checkpoint(): usize {
        return _.pos;
    }

    /// Restores the cursor to a previously saved checkpoint.
    pub fn reset(*_, saved: usize) {
        if (saved <= _.tokens.len) {
            _.pos = saved;
        }
    }
}
