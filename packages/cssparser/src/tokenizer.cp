// Source: crates.io/cssparser (https://github.com/servo/rust-cssparser)
// CSS Syntax Level 3 tokenizer (1:1 port of tokenizer.rs).
// Reference: https://drafts.csswg.org/css-syntax/#tokenization

import { Vec } from "cap:collections";
import {
    CowRcStr,
    asciiLowerByte,
    codePointLenUtf16,
    decodeUtf8CharAt,
    isAsciiByte,
    isAsciiDigit,
    isValidUnicodeScalar,
    pushUtf8CodePoint,
    strEq,
    strEqIgnoreAsciiCase,
    strStartsWith,
} from "./cow_rc_str.cp";

// ============================================================================
// Part 2: Full CSS Syntax Level 3 Token & Tokenizer (1:1 port of tokenizer.rs)
// ============================================================================

/// A position from the start of the input, counted in UTF-8 bytes.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SourcePosition {
    /// Byte offset from the start of the CSS input.
    pub offset: usize,

    /// Create a `SourcePosition` from a byte offset.
    pub static fn new(offset: usize): SourcePosition {
        return SourcePosition{ offset: offset };
    }

    /// Return the current byte index in the original input.
    pub fn byteIndex(): usize {
        return _.offset;
    }
}

/// The line and column number for a given position within the input.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SourceLocation {
    /// The line number, starting at 0 for the first line.
    pub line: u32,
    /// The column number within a line, starting at 1 for the first character of the line.
    /// Column numbers are counted in UTF-16 code units.
    pub column: u32,

    /// Create a `SourceLocation` at the given 0-based `line` and 1-based `column`.
    pub static fn new(line: u32, column: u32): SourceLocation {
        return SourceLocation{ line: line, column: column };
    }

    /// Return the default location (line 0, column 0).
    pub static fn defaultLoc(): SourceLocation {
        return SourceLocation{ line: 0, column: 0 };
    }
}

/// Block opening/closing classification used by `Parser` and `TokenizerState`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum BlockType: u8 {
    /// `(...)` or `func(...)` block.
    Parenthesis = 0,
    /// `[...]` square bracket block.
    SquareBracket = 1,
    /// `{...}` curly bracket block.
    CurlyBracket = 2,
}

/// A capture of the internal state of a `Parser` or `Tokenizer` (including byte position,
/// line start offset, line number, and optional pending nested block).
///
/// Can be used with `Parser.reset()` or `Tokenizer.reset()` to restore that state.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ParserState {
    /// Current byte offset into the input string.
    pub position_offset: usize,
    /// Adjusted byte offset of the start of the current line (for UTF-16 column calculation).
    pub current_line_start_position: usize,
    /// Current 0-based line number.
    pub current_line_number: u32,
    /// Pending block type if a block-opening token was just consumed.
    pub at_start_of: BlockType?,

    /// Return the position from the start of the input, counted in UTF-8 bytes.
    pub fn position(): SourcePosition {
        return SourcePosition{ offset: _.position_offset };
    }

    /// Return the line number and column number.
    pub fn sourceLocation(): SourceLocation {
        return SourceLocation{
            line: _.current_line_number,
            column: (_.position_offset -% _.current_line_start_position + 1) as u32,
        };
    }
}

/// Tag identifying which of the 29 CSS Syntax Level 3 token variants a `Token` holds.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum TokenKind: u8 {
    /// `<ident-token>`
    Ident = 0,
    /// `<at-keyword-token>` (value excludes `@`)
    AtKeyword = 1,
    /// `<hash-token>` with type flag "unrestricted" (value excludes `#`)
    Hash = 2,
    /// `<hash-token>` with type flag "id" (value excludes `#`)
    IDHash = 3,
    /// `<string-token>` (value excludes quotes)
    QuotedString = 4,
    /// `<url-token>` (value excludes `url(` and `)`)
    UnquotedUrl = 5,
    /// `<delim-token>` (single Unicode scalar value)
    Delim = 6,
    /// `<number-token>`
    Number = 7,
    /// `<percentage-token>`
    Percentage = 8,
    /// `<dimension-token>`
    Dimension = 9,
    /// `<whitespace-token>`
    WhiteSpace = 10,
    /// Comment token (value excludes `/*` and `*/`)
    Comment = 11,
    /// `:` `<colon-token>`
    Colon = 12,
    /// `;` `<semicolon-token>`
    Semicolon = 13,
    /// `,` `<comma-token>`
    Comma = 14,
    /// `~=` `<include-match-token>`
    IncludeMatch = 15,
    /// `|=` `<dash-match-token>`
    DashMatch = 16,
    /// `^=` `<prefix-match-token>`
    PrefixMatch = 17,
    /// `$=` `<suffix-match-token>`
    SuffixMatch = 18,
    /// `*=` `<substring-match-token>`
    SubstringMatch = 19,
    /// `<!--` `<CDO-token>`
    CDO = 20,
    /// `-->` `<CDC-token>`
    CDC = 21,
    /// `<function-token>` (value excludes `(`)
    Function = 22,
    /// `<(-token>`
    ParenthesisBlock = 23,
    /// `<[-token>`
    SquareBracketBlock = 24,
    /// `<{-token>`
    CurlyBracketBlock = 25,
    /// `<bad-url-token>`
    BadUrl = 26,
    /// `<bad-string-token>`
    BadString = 27,
    /// `<)-token>`
    CloseParenthesis = 28,
    /// `<]-token>`
    CloseSquareBracket = 29,
    /// `<}-token>`
    CloseCurlyBracket = 30,
}

/// One of the pieces the CSS input is broken into.
///
/// Mirrors Rust `cssparser::Token<'a>` with all 31 variants (including comments and
/// error tokens). Uses `CowRcStr` to borrow directly from input when no unescaping
/// is needed, avoiding heap allocations on the common fast path.
@[Clone, Debug]
pub struct Token {
    /// Discriminant identifying the token kind.
    pub kind: TokenKind,
    /// String payload for Ident, AtKeyword, Hash, IDHash, QuotedString, UnquotedUrl,
    /// Function, BadUrl, BadString, WhiteSpace, Comment, or Dimension unit.
    pub text: CowRcStr,
    /// Single Unicode scalar value for `TokenKind.Delim`.
    pub delim: u32,
    /// Whether a numeric token (`Number`, `Percentage`, `Dimension`) had an explicit `+` or `-` sign.
    pub has_sign: bool,
    /// Floating-point value (`value` for Number/Dimension, `unit_value` = value/100 for Percentage).
    pub value: f32,
    /// Integer value if the original numeric token had no fractional or exponent part.
    pub int_value: i32?,

    /// Construct an `Ident` token.
    pub static fn ident(v: CowRcStr): Token {
        return Token{
            kind: TokenKind.Ident,
            text: v,
            delim: 0,
            has_sign: false,
            value: 0.0,
            int_value: null,
        };
    }

    /// Construct an `AtKeyword` token.
    pub static fn atKeyword(v: CowRcStr): Token {
        return Token{
            kind: TokenKind.AtKeyword,
            text: v,
            delim: 0,
            has_sign: false,
            value: 0.0,
            int_value: null,
        };
    }

    /// Construct an unrestricted `Hash` token.
    pub static fn hash(v: CowRcStr): Token {
        return Token{
            kind: TokenKind.Hash,
            text: v,
            delim: 0,
            has_sign: false,
            value: 0.0,
            int_value: null,
        };
    }

    /// Construct an `IDHash` token.
    pub static fn idHash(v: CowRcStr): Token {
        return Token{
            kind: TokenKind.IDHash,
            text: v,
            delim: 0,
            has_sign: false,
            value: 0.0,
            int_value: null,
        };
    }

    /// Construct a `QuotedString` token.
    pub static fn quotedString(v: CowRcStr): Token {
        return Token{
            kind: TokenKind.QuotedString,
            text: v,
            delim: 0,
            has_sign: false,
            value: 0.0,
            int_value: null,
        };
    }

    /// Construct an `UnquotedUrl` token.
    pub static fn unquotedUrl(v: CowRcStr): Token {
        return Token{
            kind: TokenKind.UnquotedUrl,
            text: v,
            delim: 0,
            has_sign: false,
            value: 0.0,
            int_value: null,
        };
    }

    /// Construct a `Delim` token from a Unicode scalar value.
    pub static fn delimToken(ch: u32): Token {
        return Token{
            kind: TokenKind.Delim,
            text: CowRcStr.empty(),
            delim: ch,
            has_sign: false,
            value: 0.0,
            int_value: null,
        };
    }

    /// Construct a `Number` token.
    pub static fn number(has_sign: bool, value: f32, int_value: i32?): Token {
        return Token{
            kind: TokenKind.Number,
            text: CowRcStr.empty(),
            delim: 0,
            has_sign: has_sign,
            value: value,
            int_value: int_value,
        };
    }

    /// Construct a `Percentage` token (`unit_value` is `value / 100.0`).
    pub static fn percentage(has_sign: bool, unit_value: f32, int_value: i32?): Token {
        return Token{
            kind: TokenKind.Percentage,
            text: CowRcStr.empty(),
            delim: 0,
            has_sign: has_sign,
            value: unit_value,
            int_value: int_value,
        };
    }

    /// Construct a `Dimension` token.
    pub static fn dimension(has_sign: bool, value: f32, int_value: i32?, unit: CowRcStr): Token {
        return Token{
            kind: TokenKind.Dimension,
            text: unit,
            delim: 0,
            has_sign: has_sign,
            value: value,
            int_value: int_value,
        };
    }

    /// Construct a `WhiteSpace` token.
    pub static fn whiteSpace(content: string): Token {
        return Token{
            kind: TokenKind.WhiteSpace,
            text: CowRcStr.fromStr(content),
            delim: 0,
            has_sign: false,
            value: 0.0,
            int_value: null,
        };
    }

    /// Construct a `Comment` token.
    pub static fn comment(content: string): Token {
        return Token{
            kind: TokenKind.Comment,
            text: CowRcStr.fromStr(content),
            delim: 0,
            has_sign: false,
            value: 0.0,
            int_value: null,
        };
    }

    /// Construct a `Function` token.
    pub static fn function(name: CowRcStr): Token {
        return Token{
            kind: TokenKind.Function,
            text: name,
            delim: 0,
            has_sign: false,
            value: 0.0,
            int_value: null,
        };
    }

    /// Construct a `BadUrl` token.
    pub static fn badUrl(contents: CowRcStr): Token {
        return Token{
            kind: TokenKind.BadUrl,
            text: contents,
            delim: 0,
            has_sign: false,
            value: 0.0,
            int_value: null,
        };
    }

    /// Construct a `BadString` token.
    pub static fn badString(value: CowRcStr): Token {
        return Token{
            kind: TokenKind.BadString,
            text: value,
            delim: 0,
            has_sign: false,
            value: 0.0,
            int_value: null,
        };
    }

    /// Construct a simple payload-less token (Colon, Semicolon, Comma, CDO, CDC, brackets, etc.).
    pub static fn simple(kind: TokenKind): Token {
        return Token{
            kind: kind,
            text: CowRcStr.empty(),
            delim: 0,
            has_sign: false,
            value: 0.0,
            int_value: null,
        };
    }

    /// Return whether this token represents a parse error.
    ///
    /// `BadUrl` and `BadString` are tokenizer-level parse errors.
    /// `CloseParenthesis`, `CloseSquareBracket`, and `CloseCurlyBracket` are unmatched
    /// and therefore parse errors when returned by one of the `Parser.next*` methods.
    pub fn isParseError(): bool {
        return _.kind == TokenKind.BadUrl
            || _.kind == TokenKind.BadString
            || _.kind == TokenKind.CloseParenthesis
            || _.kind == TokenKind.CloseSquareBracket
            || _.kind == TokenKind.CloseCurlyBracket;
    }

    /// Return the opening `BlockType` if this token starts a block or function, else `null`.
    pub fn openingBlockType(): BlockType? {
        return switch (_.kind) {
            .Function => BlockType.Parenthesis,
            .ParenthesisBlock => BlockType.Parenthesis,
            .SquareBracketBlock => BlockType.SquareBracket,
            .CurlyBracketBlock => BlockType.CurlyBracket,
            else => null,
        };
    }

    /// Return the closing `BlockType` if this token closes a block, else `null`.
    pub fn closingBlockType(): BlockType? {
        return switch (_.kind) {
            .CloseParenthesis => BlockType.Parenthesis,
            .CloseSquareBracket => BlockType.SquareBracket,
            .CloseCurlyBracket => BlockType.CurlyBracket,
            else => null,
        };
    }

    /// Return a deep clone of this `Token`.
    pub fn cloneToken(): Token {
        return Token{
            kind: _.kind,
            text: _.text.cloneStr(),
            delim: _.delim,
            has_sign: _.has_sign,
            value: _.value,
            int_value: _.int_value,
        };
    }

    /// Return `true` if two tokens are equal.
    pub fn equals(other: Token): bool {
        if (_.kind != other.kind) {
            return false;
        }
        return switch (_.kind) {
            .Ident, .AtKeyword, .Hash, .IDHash, .QuotedString, .UnquotedUrl,
            .WhiteSpace, .Comment, .Function, .BadUrl, .BadString => _.text.equals(other.text),
            .Delim => _.delim == other.delim,
            .Number, .Percentage => _.has_sign == other.has_sign
                && _.value == other.value
                && _.int_value == other.int_value,
            .Dimension => _.has_sign == other.has_sign
                && _.value == other.value
                && _.int_value == other.int_value
                && _.text.equals(other.text),
            else => true,
        };
    }
}

/// Tracking status for arbitrary substitution functions (e.g. `var()`, `env()`).
/// See https://drafts.csswg.org/css-values-5/#arbitrary-substitution
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum SeenStatusKind: u8 {
    /// Not tracking substitution functions.
    DontCare = 0,
    /// Actively watching for any function name in the configured list.
    LookingForThem = 1,
    /// At least one matching substitution function has been tokenized.
    SeenAtLeastOne = 2,
}

/// Full CSS Syntax Level 3 streaming tokenizer.
///
/// Mirrors Rust `cssparser::Tokenizer<'a>` including UTF-16 column tracking,
/// `sourceMappingURL` / `sourceURL` extraction, escape sequence decoding,
/// and arbitrary substitution function tracking.
@[Clone, Debug]
pub struct Tokenizer {
    /// Full CSS source input string.
    pub input: string,
    /// Current byte offset into `input` (from 0).
    pub position_offset: usize,
    /// Adjusted byte offset of the start of the current line so that
    /// `position_offset - current_line_start_position + 1` gives the 1-based UTF-16 column.
    pub current_line_start_position: usize,
    /// Current 0-based line number.
    pub current_line_number: u32,
    /// Current status of arbitrary substitution function tracking.
    pub seen_status: SeenStatusKind,
    /// Slice of lowercase ASCII substitution function names being watched.
    pub watched_fns: []const string,
    /// Most recently encountered `/*# sourceMappingURL=... */` value, if any.
    pub source_map_url: string?,
    /// Most recently encountered `/*# sourceURL=... */` value, if any.
    pub source_url: string?,

    /// Create a new `Tokenizer` at the beginning of `input`.
    pub static fn new(input: string): Tokenizer {
        const empty_fns: [0]string = [];
        return Tokenizer{
            input: input,
            position_offset: 0,
            current_line_start_position: 0,
            current_line_number: 0,
            seen_status: SeenStatusKind.DontCare,
            watched_fns: empty_fns[0..0],
            source_map_url: null,
            source_url: null,
        };
    }

    /// Start watching for any arbitrary substitution function in `fns` (lowercase ASCII names).
    pub fn lookForArbitrarySubstitutionFunctions(*_, fns: []const string) {
        _.seen_status = SeenStatusKind.LookingForThem;
        _.watched_fns = fns;
    }

    /// Return whether a watched substitution function was seen since
    /// `lookForArbitrarySubstitutionFunctions` was called, and stop watching.
    pub fn seenArbitrarySubstitutionFunctions(*_): bool {
        const seen = _.seen_status == SeenStatusKind.SeenAtLeastOne;
        _.seen_status = SeenStatusKind.DontCare;
        return seen;
    }

    /// Notify the tokenizer that a function token with `name` was encountered.
    pub fn seeFunction(*_, name: string) {
        if (_.seen_status == SeenStatusKind.LookingForThem) {
            let i: usize = 0;
            while (i < _.watched_fns.len) {
                if (strEqIgnoreAsciiCase(name, _.watched_fns[i])) {
                    _.seen_status = SeenStatusKind.SeenAtLeastOne;
                    return;
                }
                i += 1;
            }
        }
    }

    /// Tokenize and return the next `Token`, or `null` at end-of-input.
    pub fn next(*_): Token? {
        return nextToken(_);
    }

    /// Return the current byte position within the input.
    pub fn position(): SourcePosition {
        return SourcePosition{ offset: _.position_offset };
    }

    /// Return the current 0-based line and 1-based UTF-16 column location.
    pub fn currentSourceLocation(): SourceLocation {
        return SourceLocation{
            line: _.current_line_number,
            column: (_.position_offset -% _.current_line_start_position + 1) as u32,
        };
    }

    /// Return the most recent `sourceMappingURL`, if any.
    pub fn currentSourceMapUrl(): string? {
        return _.source_map_url;
    }

    /// Return the most recent `sourceURL`, if any.
    pub fn currentSourceUrl(): string? {
        return _.source_url;
    }

    /// Capture the current tokenizer state so it can later be restored with `reset`.
    pub fn state(): ParserState {
        return ParserState{
            position_offset: _.position_offset,
            current_line_start_position: _.current_line_start_position,
            current_line_number: _.current_line_number,
            at_start_of: null,
        };
    }

    /// Restore the tokenizer position and line/column tracking to `st`.
    pub fn reset(*_, st: ParserState) {
        _.position_offset = st.position_offset;
        _.current_line_start_position = st.current_line_start_position;
        _.current_line_number = st.current_line_number;
    }

    /// Return a slice of the input from `start_pos` up to the current position.
    pub fn sliceFrom(start_pos: SourcePosition): string {
        return _.slice(start_pos, _.position());
    }

    /// Return a slice of the input between `start_pos` and `end_pos`.
    pub fn slice(start_pos: SourcePosition, end_pos: SourcePosition): string {
        const s = if (start_pos.offset > _.input.len) _.input.len else start_pos.offset;
        const e = if (end_pos.offset > _.input.len) _.input.len else end_pos.offset;
        if (s > e) {
            return "";
        }
        return _.input[s..e];
    }

    /// Return the full line of source text containing the current tokenizer position.
    pub fn currentSourceLine(): string {
        const current = _.position_offset;
        let start: usize = current;
        while (start > 0) {
            const b = _.input[start - 1];
            if (b == '\r' || b == '\n' || b == 0x0C) {
                break;
            }
            start -= 1;
        }
        let end: usize = current;
        while (end < _.input.len) {
            const b = _.input[end];
            if (b == '\r' || b == '\n' || b == 0x0C) {
                break;
            }
            end += 1;
        }
        return _.input[start..end];
    }

    /// Peek at the next byte without advancing, or `null` at EOF.
    pub fn nextByte(): u8? {
        if (_.isEof()) {
            return null;
        }
        return _.input[_.position_offset];
    }

    /// Return `true` if the tokenizer has reached the end of input.
    pub fn isEof(): bool {
        return _.position_offset >= _.input.len;
    }

    /// Return `true` if at least `n` bytes remain after the current byte.
    pub fn hasAtLeast(n: usize): bool {
        return _.position_offset + n < _.input.len;
    }

    /// Advance over `n` ASCII (non-newline) or 2/3-byte UTF-8 leader bytes.
    pub fn advance(*_, n: usize) {
        _.position_offset += n;
    }

    /// Peek at the current byte assuming non-EOF.
    pub fn nextByteUnchecked(): u8 {
        return _.input[_.position_offset];
    }

    /// Peek at the byte at `position_offset + offset`.
    pub fn byteAt(offset: usize): u8 {
        return _.input[_.position_offset + offset];
    }

    /// Advance over a 4-byte UTF-8 sequence leader (`0xF0..=0xF7`), adjusting UTF-16 column tracking.
    pub fn consume4ByteIntro(*_) {
        _.current_line_start_position = _.current_line_start_position -% 1;
        _.position_offset += 1;
    }

    /// Advance over a UTF-8 continuation byte (`0x80..=0xBF`), adjusting UTF-16 column tracking.
    pub fn consumeContinuationByte(*_) {
        _.current_line_start_position = _.current_line_start_position +% 1;
        _.position_offset += 1;
    }

    /// Advance over any non-newline byte, updating UTF-16 column tracking as needed.
    pub fn consumeKnownByte(*_, byte: u8) {
        _.position_offset += 1;
        if ((byte & 0xF0) == 0xF0) {
            _.current_line_start_position = _.current_line_start_position -% 1;
        } else if ((byte & 0xC0) == 0x80) {
            _.current_line_start_position = _.current_line_start_position +% 1;
        }
    }

    /// Decode and return the next Unicode scalar value without advancing.
    pub fn nextChar(): u32 {
        const res = decodeUtf8CharAt(_.input, _.position_offset);
        return res[0];
    }

    /// Consume a newline (`\n`, `\x0C`, `\r`, or `\r\n`) and update line/column state.
    pub fn consumeNewline(*_) {
        const byte = _.nextByteUnchecked();
        _.position_offset += 1;
        if (byte == '\r' && !_.isEof() && _.input[_.position_offset] == '\n') {
            _.position_offset += 1;
        }
        _.current_line_start_position = _.position_offset;
        _.current_line_number += 1;
    }

    /// Return `true` if the byte at `offset` exists and is a CSS newline (`\n`, `\r`, `\x0C`).
    pub fn hasNewlineAt(offset: usize): bool {
        if (_.position_offset + offset >= _.input.len) {
            return false;
        }
        const b = _.input[_.position_offset + offset];
        return b == '\n' || b == '\r' || b == 0x0C;
    }

    /// Consume one UTF-8 character, updating UTF-16 column tracking, and return its scalar value.
    pub fn consumeChar(*_): u32 {
        const decoded = decodeUtf8CharAt(_.input, _.position_offset);
        const cp = decoded[0];
        const len_utf8 = decoded[1];
        _.position_offset += len_utf8;
        const len_utf16 = codePointLenUtf16(cp);
        if (len_utf8 >= len_utf16) {
            _.current_line_start_position = _.current_line_start_position +% (len_utf8 - len_utf16);
        } else {
            _.current_line_start_position = _.current_line_start_position -% (len_utf16 - len_utf8);
        }
        return cp;
    }

    /// Return `true` if the remaining input starts with `needle`.
    pub fn startsWith(needle: string): bool {
        if (_.position_offset + needle.len > _.input.len) {
            return false;
        }
        let i: usize = 0;
        while (i < needle.len) {
            if (_.input[_.position_offset + i] != needle[i]) {
                return false;
            }
            i += 1;
        }
        return true;
    }

    /// Skip all leading whitespace and CSS comments.
    pub fn skipWhitespace(*_) {
        while (!_.isEof()) {
            const b = _.nextByteUnchecked();
            if (b == ' ' || b == '\t') {
                _.advance(1);
            } else if (b == '\n' || b == 0x0C || b == '\r') {
                _.consumeNewline();
            } else if (b == '/') {
                if (_.startsWith("/*")) {
                    * = consumeComment(_);
                } else {
                    return;
                }
            } else {
                return;
            }
        }
    }

    /// Skip all leading whitespace, CSS comments, CDO (`<!--`), and CDC (`-->`).
    pub fn skipCdcAndCdo(*_) {
        while (!_.isEof()) {
            const b = _.nextByteUnchecked();
            if (b == ' ' || b == '\t') {
                _.advance(1);
            } else if (b == '\n' || b == 0x0C || b == '\r') {
                _.consumeNewline();
            } else if (b == '/') {
                if (_.startsWith("/*")) {
                    * = consumeComment(_);
                } else {
                    return;
                }
            } else if (b == '<') {
                if (_.startsWith("<!--")) {
                    _.advance(4);
                } else {
                    return;
                }
            } else if (b == '-') {
                if (_.startsWith("-->")) {
                    _.advance(3);
                } else {
                    return;
                }
            } else {
                return;
            }
        }
    }
}

/// Tokenize the next CSS Syntax Level 3 token from `tokenizer`, or return `null` at EOF.
pub fn nextToken(tokenizer: *Tokenizer): Token? {
    if (tokenizer.isEof()) {
        return null;
    }
    const b = tokenizer.nextByteUnchecked();
    if (b == ' ' || b == '\t') {
        return consumeWhitespace(tokenizer, false);
    }
    if (b == '\n' || b == 0x0C || b == '\r') {
        return consumeWhitespace(tokenizer, true);
    }
    if (b == '"') {
        return consumeString(tokenizer, false);
    }
    if (b == '#') {
        tokenizer.advance(1);
        if (isIdentStart(tokenizer)) {
            return Token.idHash(consumeName(tokenizer));
        }
        if (!tokenizer.isEof()) {
            const nb = tokenizer.nextByteUnchecked();
            if ((nb >= '0' && nb <= '9') || nb == '-') {
                return Token.hash(consumeName(tokenizer));
            }
        }
        return Token.delimToken('#');
    }
    if (b == '$') {
        if (tokenizer.startsWith("$=")) {
            tokenizer.advance(2);
            return Token.simple(TokenKind.SuffixMatch);
        }
        tokenizer.advance(1);
        return Token.delimToken('$');
    }
    if (b == '\'') {
        return consumeString(tokenizer, true);
    }
    if (b == '(') {
        tokenizer.advance(1);
        return Token.simple(TokenKind.ParenthesisBlock);
    }
    if (b == ')') {
        tokenizer.advance(1);
        return Token.simple(TokenKind.CloseParenthesis);
    }
    if (b == '*') {
        if (tokenizer.startsWith("*=")) {
            tokenizer.advance(2);
            return Token.simple(TokenKind.SubstringMatch);
        }
        tokenizer.advance(1);
        return Token.delimToken('*');
    }
    if (b == '+') {
        if ((tokenizer.hasAtLeast(1) && isAsciiDigit(tokenizer.byteAt(1)))
            || (tokenizer.hasAtLeast(2) && tokenizer.byteAt(1) == '.' && isAsciiDigit(tokenizer.byteAt(2))))
        {
            return consumeNumeric(tokenizer);
        }
        tokenizer.advance(1);
        return Token.delimToken('+');
    }
    if (b == ',') {
        tokenizer.advance(1);
        return Token.simple(TokenKind.Comma);
    }
    if (b == '-') {
        if ((tokenizer.hasAtLeast(1) && isAsciiDigit(tokenizer.byteAt(1)))
            || (tokenizer.hasAtLeast(2) && tokenizer.byteAt(1) == '.' && isAsciiDigit(tokenizer.byteAt(2))))
        {
            return consumeNumeric(tokenizer);
        }
        if (tokenizer.startsWith("-->")) {
            tokenizer.advance(3);
            return Token.simple(TokenKind.CDC);
        }
        if (isIdentStart(tokenizer)) {
            return consumeIdentLike(tokenizer);
        }
        tokenizer.advance(1);
        return Token.delimToken('-');
    }
    if (b == '.') {
        if (tokenizer.hasAtLeast(1) && isAsciiDigit(tokenizer.byteAt(1))) {
            return consumeNumeric(tokenizer);
        }
        tokenizer.advance(1);
        return Token.delimToken('.');
    }
    if (b == '/') {
        if (tokenizer.startsWith("/*")) {
            return Token.comment(consumeComment(tokenizer));
        }
        tokenizer.advance(1);
        return Token.delimToken('/');
    }
    if (b >= '0' && b <= '9') {
        return consumeNumeric(tokenizer);
    }
    if (b == ':') {
        tokenizer.advance(1);
        return Token.simple(TokenKind.Colon);
    }
    if (b == ';') {
        tokenizer.advance(1);
        return Token.simple(TokenKind.Semicolon);
    }
    if (b == '<') {
        if (tokenizer.startsWith("<!--")) {
            tokenizer.advance(4);
            return Token.simple(TokenKind.CDO);
        }
        tokenizer.advance(1);
        return Token.delimToken('<');
    }
    if (b == '@') {
        tokenizer.advance(1);
        if (isIdentStart(tokenizer)) {
            return Token.atKeyword(consumeName(tokenizer));
        }
        return Token.delimToken('@');
    }
    if ((b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z') || b == '_' || b == 0) {
        return consumeIdentLike(tokenizer);
    }
    if (b == '[') {
        tokenizer.advance(1);
        return Token.simple(TokenKind.SquareBracketBlock);
    }
    if (b == '\\') {
        if (!tokenizer.hasNewlineAt(1)) {
            return consumeIdentLike(tokenizer);
        }
        tokenizer.advance(1);
        return Token.delimToken('\\');
    }
    if (b == ']') {
        tokenizer.advance(1);
        return Token.simple(TokenKind.CloseSquareBracket);
    }
    if (b == '^') {
        if (tokenizer.startsWith("^=")) {
            tokenizer.advance(2);
            return Token.simple(TokenKind.PrefixMatch);
        }
        tokenizer.advance(1);
        return Token.delimToken('^');
    }
    if (b == '{') {
        tokenizer.advance(1);
        return Token.simple(TokenKind.CurlyBracketBlock);
    }
    if (b == '|') {
        if (tokenizer.startsWith("|=")) {
            tokenizer.advance(2);
            return Token.simple(TokenKind.DashMatch);
        }
        tokenizer.advance(1);
        return Token.delimToken('|');
    }
    if (b == '}') {
        tokenizer.advance(1);
        return Token.simple(TokenKind.CloseCurlyBracket);
    }
    if (b == '~') {
        if (tokenizer.startsWith("~=")) {
            tokenizer.advance(2);
            return Token.simple(TokenKind.IncludeMatch);
        }
        tokenizer.advance(1);
        return Token.delimToken('~');
    }
    if (!isAsciiByte(b)) {
        return consumeIdentLike(tokenizer);
    }
    tokenizer.advance(1);
    return Token.delimToken(b as u32);
}

fn consumeWhitespace(tokenizer: *Tokenizer, newline: bool): Token {
    const start_position = tokenizer.position();
    if (newline) {
        tokenizer.consumeNewline();
    } else {
        tokenizer.advance(1);
    }
    while (!tokenizer.isEof()) {
        const b = tokenizer.nextByteUnchecked();
        if (b == ' ' || b == '\t') {
            tokenizer.advance(1);
        } else if (b == '\n' || b == 0x0C || b == '\r') {
            tokenizer.consumeNewline();
        } else {
            break;
        }
    }
    return Token.whiteSpace(tokenizer.sliceFrom(start_position));
}

fn extractDirectiveUrl(contents: string, prefix_len: usize): string {
    const rest = contents[prefix_len..contents.len];
    let i: usize = 0;
    while (i < rest.len) {
        const b = rest[i];
        if (b == ' ' || b == '\t' || b == 0x0C || b == '\r' || b == '\n') {
            break;
        }
        i += 1;
    }
    return rest[0..i];
}

fn checkForSourceMap(tokenizer: *Tokenizer, contents: string) {
    const sm_dir = "# sourceMappingURL=";
    const sm_old = "@ sourceMappingURL=";
    if (strStartsWith(contents, sm_dir) || strStartsWith(contents, sm_old)) {
        tokenizer.source_map_url = extractDirectiveUrl(contents, sm_dir.len);
    }

    const su_dir = "# sourceURL=";
    const su_old = "@ sourceURL=";
    if (strStartsWith(contents, su_dir) || strStartsWith(contents, su_old)) {
        tokenizer.source_url = extractDirectiveUrl(contents, su_dir.len);
    }
}

fn consumeComment(tokenizer: *Tokenizer): string {
    tokenizer.advance(2); // consume "/*"
    const start_position = tokenizer.position();
    while (!tokenizer.isEof()) {
        const b = tokenizer.nextByteUnchecked();
        if (b == '*') {
            const end_position = tokenizer.position();
            tokenizer.advance(1);
            if (!tokenizer.isEof() && tokenizer.nextByteUnchecked() == '/') {
                tokenizer.advance(1);
                const contents = tokenizer.slice(start_position, end_position);
                checkForSourceMap(tokenizer, contents);
                return contents;
            }
        } else if (b == '\n' || b == 0x0C || b == '\r') {
            tokenizer.consumeNewline();
        } else if (b >= 0x80 && b <= 0xBF) {
            tokenizer.consumeContinuationByte();
        } else if (b >= 0xF0) {
            tokenizer.consume4ByteIntro();
        } else {
            tokenizer.advance(1);
        }
    }
    const contents = tokenizer.sliceFrom(start_position);
    checkForSourceMap(tokenizer, contents);
    return contents;
}

fn consumeString(tokenizer: *Tokenizer, single_quote: bool): Token {
    tokenizer.advance(1); // Skip the initial quote
    const start_pos = tokenizer.position();
    let string_bytes = Vec<u8>.new();
    let has_owned = false;

    while (true) {
        if (tokenizer.isEof()) {
            return Token.quotedString(CowRcStr.fromStr(tokenizer.sliceFrom(start_pos)));
        }
        const b = tokenizer.nextByteUnchecked();
        if (b == '"') {
            if (!single_quote) {
                const value = tokenizer.sliceFrom(start_pos);
                tokenizer.advance(1);
                return Token.quotedString(CowRcStr.fromStr(value));
            }
            tokenizer.advance(1);
        } else if (b == '\'') {
            if (single_quote) {
                const value = tokenizer.sliceFrom(start_pos);
                tokenizer.advance(1);
                return Token.quotedString(CowRcStr.fromStr(value));
            }
            tokenizer.advance(1);
        } else if (b == '\\' || b == 0) {
            const prefix = tokenizer.sliceFrom(start_pos);
            let i: usize = 0;
            while (i < prefix.len) {
                string_bytes.push(prefix[i]);
                i += 1;
            }
            has_owned = true;
            break;
        } else if (b == '\n' || b == '\r' || b == 0x0C) {
            return Token.badString(CowRcStr.fromStr(tokenizer.sliceFrom(start_pos)));
        } else if (b >= 0x80 && b <= 0xBF) {
            tokenizer.consumeContinuationByte();
        } else if (b >= 0xF0) {
            tokenizer.consume4ByteIntro();
        } else {
            tokenizer.advance(1);
        }
    }

    if (!has_owned) {
        return Token.quotedString(CowRcStr.fromStr(tokenizer.sliceFrom(start_pos)));
    }

    while (!tokenizer.isEof()) {
        const b = tokenizer.nextByteUnchecked();
        if (b == '\n' || b == '\r' || b == 0x0C) {
            return Token.badString(CowRcStr.fromOwned(string_bytes));
        } else if (b == '"') {
            tokenizer.advance(1);
            if (!single_quote) {
                break;
            }
            string_bytes.push(b);
        } else if (b == '\'') {
            tokenizer.advance(1);
            if (single_quote) {
                break;
            }
            string_bytes.push(b);
        } else if (b == '\\') {
            tokenizer.advance(1);
            if (!tokenizer.isEof()) {
                const esc_b = tokenizer.nextByteUnchecked();
                if (esc_b == '\n' || esc_b == 0x0C || esc_b == '\r') {
                    tokenizer.consumeNewline();
                } else {
                    consumeEscapeAndWrite(tokenizer, *string_bytes);
                }
            }
        } else if (b == 0) {
            tokenizer.advance(1);
            pushUtf8CodePoint(*string_bytes, 0xFFFD);
        } else if (b >= 0x80 && b <= 0xBF) {
            tokenizer.consumeContinuationByte();
            string_bytes.push(b);
        } else if (b >= 0xF0) {
            tokenizer.consume4ByteIntro();
            string_bytes.push(b);
        } else {
            tokenizer.advance(1);
            string_bytes.push(b);
        }
    }

    return Token.quotedString(CowRcStr.fromOwned(string_bytes));
}

/// Return `true` if the upcoming bytes in `tokenizer` start a CSS identifier.
pub fn isIdentStart(tokenizer: Tokenizer): bool {
    if (tokenizer.isEof()) {
        return false;
    }
    const b = tokenizer.nextByteUnchecked();
    if ((b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z') || b == '_' || b == 0) {
        return true;
    }
    if (b == '-') {
        if (!tokenizer.hasAtLeast(1)) {
            return false;
        }
        const b1 = tokenizer.byteAt(1);
        if ((b1 >= 'a' && b1 <= 'z') || (b1 >= 'A' && b1 <= 'Z') || b1 == '-' || b1 == '_' || b1 == 0) {
            return true;
        }
        if (b1 == '\\') {
            return !tokenizer.hasNewlineAt(2);
        }
        return !isAsciiByte(b1);
    }
    if (b == '\\') {
        return !tokenizer.hasNewlineAt(1);
    }
    return !isAsciiByte(b);
}

fn consumeIdentLike(tokenizer: *Tokenizer): Token {
    const value = consumeName(tokenizer);
    if (!tokenizer.isEof() && tokenizer.nextByteUnchecked() == '(') {
        tokenizer.advance(1);
        if (value.eqIgnoreAsciiCase("url")) {
            if (url_tok := consumeUnquotedUrl(tokenizer)) {
                return url_tok;
            }
            return Token.function(value);
        }
        tokenizer.seeFunction(value.asStr());
        return Token.function(value);
    }
    return Token.ident(value);
}

fn consumeName(tokenizer: *Tokenizer): CowRcStr {
    const start_pos = tokenizer.position();
    let value_bytes = Vec<u8>.new();
    let has_owned = false;

    while (true) {
        if (tokenizer.isEof()) {
            return CowRcStr.fromStr(tokenizer.sliceFrom(start_pos));
        }
        const b = tokenizer.nextByteUnchecked();
        if ((b >= 'a' && b <= 'z')
            || (b >= 'A' && b <= 'Z')
            || (b >= '0' && b <= '9')
            || b == '_'
            || b == '-')
        {
            tokenizer.advance(1);
        } else if (b == '\\' || b == 0) {
            const prefix = tokenizer.sliceFrom(start_pos);
            let i: usize = 0;
            while (i < prefix.len) {
                value_bytes.push(prefix[i]);
                i += 1;
            }
            has_owned = true;
            break;
        } else if (b >= 0x80 && b <= 0xBF) {
            tokenizer.consumeContinuationByte();
        } else if (b >= 0xC0 && b <= 0xEF) {
            tokenizer.advance(1);
        } else if (b >= 0xF0) {
            tokenizer.consume4ByteIntro();
        } else {
            return CowRcStr.fromStr(tokenizer.sliceFrom(start_pos));
        }
    }

    if (!has_owned) {
        return CowRcStr.fromStr(tokenizer.sliceFrom(start_pos));
    }

    while (!tokenizer.isEof()) {
        const b = tokenizer.nextByteUnchecked();
        if ((b >= 'a' && b <= 'z')
            || (b >= 'A' && b <= 'Z')
            || (b >= '0' && b <= '9')
            || b == '_'
            || b == '-')
        {
            tokenizer.advance(1);
            value_bytes.push(b);
        } else if (b == '\\') {
            if (tokenizer.hasNewlineAt(1)) {
                break;
            }
            tokenizer.advance(1);
            consumeEscapeAndWrite(tokenizer, *value_bytes);
        } else if (b == 0) {
            tokenizer.advance(1);
            pushUtf8CodePoint(*value_bytes, 0xFFFD);
        } else if (b >= 0x80 && b <= 0xBF) {
            tokenizer.consumeContinuationByte();
            value_bytes.push(b);
        } else if (b >= 0xC0 && b <= 0xEF) {
            tokenizer.advance(1);
            value_bytes.push(b);
        } else if (b >= 0xF0) {
            tokenizer.consume4ByteIntro();
            value_bytes.push(b);
        } else {
            break;
        }
    }

    return CowRcStr.fromOwned(value_bytes);
}

/// Convert an ASCII hex digit byte to `0..=15`, or `null`.
pub fn byteToHexDigit(b: u8): u32? {
    if (b >= '0' && b <= '9') {
        return (b - '0') as u32;
    }
    if (b >= 'a' && b <= 'f') {
        return (b - 'a' + 10) as u32;
    }
    if (b >= 'A' && b <= 'F') {
        return (b - 'A' + 10) as u32;
    }
    return null;
}

/// Convert an ASCII decimal digit byte to `0..=9`, or `null`.
pub fn byteToDecimalDigit(b: u8): u32? {
    if (isAsciiDigit(b)) {
        return (b - '0') as u32;
    }
    return null;
}

fn pow10F64(exp: f64): f64 {
    return std.math.pow(f64, 10.0, exp);
}

fn consumeNumeric(tokenizer: *Tokenizer): Token {
    let has_sign = false;
    let sign: f64 = 1.0;
    const first_b = tokenizer.nextByteUnchecked();
    if (first_b == '-') {
        has_sign = true;
        sign = -1.0;
        tokenizer.advance(1);
    } else if (first_b == '+') {
        has_sign = true;
        sign = 1.0;
        tokenizer.advance(1);
    }

    let integral_part: f64 = 0.0;
    while (!tokenizer.isEof()) {
        if (digit := byteToDecimalDigit(tokenizer.nextByteUnchecked())) {
            integral_part = integral_part * 10.0 + (digit as f64);
            tokenizer.advance(1);
        } else {
            break;
        }
    }

    let is_integer = true;
    let fractional_part: f64 = 0.0;
    if (tokenizer.hasAtLeast(1)
        && tokenizer.nextByteUnchecked() == '.'
        && isAsciiDigit(tokenizer.byteAt(1)))
    {
        is_integer = false;
        tokenizer.advance(1); // consume '.'
        let factor: f64 = 0.1;
        while (!tokenizer.isEof()) {
            if (digit := byteToDecimalDigit(tokenizer.nextByteUnchecked())) {
                fractional_part += (digit as f64) * factor;
                factor *= 0.1;
                tokenizer.advance(1);
            } else {
                break;
            }
        }
    }

    let value: f64 = sign * (integral_part + fractional_part);

    if (tokenizer.hasAtLeast(1)
        && (tokenizer.nextByteUnchecked() == 'e' || tokenizer.nextByteUnchecked() == 'E')
        && (isAsciiDigit(tokenizer.byteAt(1))
            || (tokenizer.hasAtLeast(2)
                && (tokenizer.byteAt(1) == '+' || tokenizer.byteAt(1) == '-')
                && isAsciiDigit(tokenizer.byteAt(2)))))
    {
        is_integer = false;
        tokenizer.advance(1);
        let exp_sign: f64 = 1.0;
        const eb = tokenizer.nextByteUnchecked();
        if (eb == '-') {
            exp_sign = -1.0;
            tokenizer.advance(1);
        } else if (eb == '+') {
            tokenizer.advance(1);
        }
        let exponent: f64 = 0.0;
        while (!tokenizer.isEof()) {
            if (digit := byteToDecimalDigit(tokenizer.nextByteUnchecked())) {
                exponent = exponent * 10.0 + (digit as f64);
                tokenizer.advance(1);
            } else {
                break;
            }
        }
        value *= pow10F64(exp_sign * exponent);
    }

    let int_value: i32? = null;
    if (is_integer) {
        if (value >= 2147483647.0) {
            int_value = 2147483647;
        } else if (value <= -2147483648.0) {
            int_value = -2147483648;
        } else {
            int_value = value as i32;
        }
    }

    if (!tokenizer.isEof() && tokenizer.nextByteUnchecked() == '%') {
        tokenizer.advance(1);
        return Token.percentage(has_sign, (value / 100.0) as f32, int_value);
    }

    const fval: f32 = value as f32;
    if (isIdentStart(tokenizer)) {
        const unit = consumeName(tokenizer);
        return Token.dimension(has_sign, fval, int_value, unit);
    }
    return Token.number(has_sign, fval, int_value);
}

fn consumeUnquotedUrl(tokenizer: *Tokenizer): Token? {
    const start_position = tokenizer.position_offset;
    const from_start = tokenizer.input[start_position..tokenizer.input.len];
    let newlines: u32 = 0;
    let last_newline: usize = 0;
    let found_printable_char = false;

    let offset: usize = 0;
    while (offset < from_start.len) {
        const b = from_start[offset];
        if (b == ' ' || b == '\t') {
            offset += 1;
            continue;
        }
        if (b == '\n' || b == 0x0C) {
            newlines += 1;
            last_newline = offset;
            offset += 1;
            continue;
        }
        if (b == '\r') {
            if (offset + 1 >= from_start.len || from_start[offset + 1] != '\n') {
                newlines += 1;
                last_newline = offset;
            }
            offset += 1;
            continue;
        }
        if (b == '"' || b == '\'') {
            return null; // Do not advance; caller emits Function("url")
        }
        if (b == ')') {
            tokenizer.position_offset += offset + 1;
            break;
        }
        tokenizer.position_offset += offset;
        found_printable_char = true;
        break;
    }

    if (offset >= from_start.len) {
        tokenizer.position_offset = tokenizer.input.len;
    }

    if (newlines > 0) {
        tokenizer.current_line_number += newlines;
        tokenizer.current_line_start_position = start_position + last_newline + 1;
    }

    if (found_printable_char) {
        return consumeUnquotedUrlInternal(tokenizer);
    }
    return Token.unquotedUrl(CowRcStr.empty());
}

fn isBadUrlByte(b: u8): bool {
    return (b >= 0x01 && b <= 0x08)
        || b == 0x0B
        || (b >= 0x0E && b <= 0x1F)
        || b == 0x7F
        || b == '"'
        || b == '\''
        || b == '(';
}

fn consumeUnquotedUrlInternal(tokenizer: *Tokenizer): Token {
    const start_pos = tokenizer.position();
    let string_bytes = Vec<u8>.new();
    let has_owned = false;

    while (true) {
        if (tokenizer.isEof()) {
            return Token.unquotedUrl(CowRcStr.fromStr(tokenizer.sliceFrom(start_pos)));
        }
        const b = tokenizer.nextByteUnchecked();
        if (b == ' ' || b == '\t' || b == '\n' || b == '\r' || b == 0x0C) {
            const val = CowRcStr.fromStr(tokenizer.sliceFrom(start_pos));
            return consumeUrlEnd(tokenizer, start_pos, val);
        }
        if (b == ')') {
            const val = tokenizer.sliceFrom(start_pos);
            tokenizer.advance(1);
            return Token.unquotedUrl(CowRcStr.fromStr(val));
        }
        if (isBadUrlByte(b)) {
            tokenizer.advance(1);
            return consumeBadUrl(tokenizer, start_pos);
        }
        if (b == '\\' || b == 0) {
            const prefix = tokenizer.sliceFrom(start_pos);
            let i: usize = 0;
            while (i < prefix.len) {
                string_bytes.push(prefix[i]);
                i += 1;
            }
            has_owned = true;
            break;
        }
        if (b >= 0x80 && b <= 0xBF) {
            tokenizer.consumeContinuationByte();
        } else if (b >= 0xF0) {
            tokenizer.consume4ByteIntro();
        } else {
            tokenizer.advance(1);
        }
    }

    if (!has_owned) {
        return Token.unquotedUrl(CowRcStr.fromStr(tokenizer.sliceFrom(start_pos)));
    }

    while (!tokenizer.isEof()) {
        const b = tokenizer.nextByteUnchecked();
        if (b == ' ' || b == '\t' || b == '\n' || b == '\r' || b == 0x0C) {
            const owned_str = CowRcStr.fromOwned(string_bytes);
            return consumeUrlEnd(tokenizer, start_pos, owned_str);
        }
        if (b == ')') {
            tokenizer.advance(1);
            break;
        }
        if (isBadUrlByte(b)) {
            tokenizer.advance(1);
            return consumeBadUrl(tokenizer, start_pos);
        }
        if (b == '\\') {
            tokenizer.advance(1);
            if (tokenizer.hasNewlineAt(0)) {
                return consumeBadUrl(tokenizer, start_pos);
            }
            consumeEscapeAndWrite(tokenizer, *string_bytes);
        } else if (b == 0) {
            tokenizer.advance(1);
            pushUtf8CodePoint(*string_bytes, 0xFFFD);
        } else if (b >= 0x80 && b <= 0xBF) {
            tokenizer.consumeContinuationByte();
            string_bytes.push(b);
        } else if (b >= 0xF0) {
            tokenizer.consume4ByteIntro();
            string_bytes.push(b);
        } else {
            tokenizer.advance(1);
            string_bytes.push(b);
        }
    }

    return Token.unquotedUrl(CowRcStr.fromOwned(string_bytes));
}

fn consumeUrlEnd(tokenizer: *Tokenizer, start_pos: SourcePosition, url_str: CowRcStr): Token {
    while (!tokenizer.isEof()) {
        const b = tokenizer.nextByteUnchecked();
        if (b == ')') {
            tokenizer.advance(1);
            break;
        }
        if (b == ' ' || b == '\t') {
            tokenizer.advance(1);
        } else if (b == '\n' || b == 0x0C || b == '\r') {
            tokenizer.consumeNewline();
        } else {
            tokenizer.consumeKnownByte(b);
            return consumeBadUrl(tokenizer, start_pos);
        }
    }
    return Token.unquotedUrl(url_str);
}

fn consumeBadUrl(tokenizer: *Tokenizer, start_pos: SourcePosition): Token {
    while (!tokenizer.isEof()) {
        const b = tokenizer.nextByteUnchecked();
        if (b == ')') {
            const contents = CowRcStr.fromStr(tokenizer.sliceFrom(start_pos));
            tokenizer.advance(1);
            return Token.badUrl(contents);
        }
        if (b == '\\') {
            tokenizer.advance(1);
            if (!tokenizer.isEof()) {
                const nb = tokenizer.nextByteUnchecked();
                if (nb == ')' || nb == '\\') {
                    tokenizer.advance(1);
                }
            }
        } else if (b == '\n' || b == 0x0C || b == '\r') {
            tokenizer.consumeNewline();
        } else {
            tokenizer.consumeKnownByte(b);
        }
    }
    return Token.badUrl(CowRcStr.fromStr(tokenizer.sliceFrom(start_pos)));
}

/// Consume up to 6 hexadecimal digits, returning `(value, digit_count)`.
pub fn consumeHexDigits(tokenizer: *Tokenizer): [u32, u32] {
    let value: u32 = 0;
    let digits: u32 = 0;
    while (digits < 6 && !tokenizer.isEof()) {
        if (digit := byteToHexDigit(tokenizer.nextByteUnchecked())) {
            value = value * 16 + digit;
            digits += 1;
            tokenizer.advance(1);
        } else {
            break;
        }
    }
    return [value, digits];
}

fn consumeEscapeAndWrite(tokenizer: *Tokenizer, out: *Vec<u8>) {
    const cp = consumeEscape(tokenizer);
    pushUtf8CodePoint(out, cp);
}

/// Consume an escaped code point (assuming `\` was already consumed and next byte is not newline).
pub fn consumeEscape(tokenizer: *Tokenizer): u32 {
    if (tokenizer.isEof()) {
        return 0xFFFD;
    }
    const b = tokenizer.nextByteUnchecked();
    if ((b >= '0' && b <= '9') || (b >= 'A' && b <= 'F') || (b >= 'a' && b <= 'f')) {
        const res = consumeHexDigits(tokenizer);
        const c = res[0];
        if (!tokenizer.isEof()) {
            const ws = tokenizer.nextByteUnchecked();
            if (ws == ' ' || ws == '\t') {
                tokenizer.advance(1);
            } else if (ws == '\n' || ws == 0x0C || ws == '\r') {
                tokenizer.consumeNewline();
            }
        }
        if (c != 0 && isValidUnicodeScalar(c)) {
            return c;
        }
        return 0xFFFD;
    }
    if (b == 0) {
        tokenizer.advance(1);
        return 0xFFFD;
    }
    return tokenizer.consumeChar();
}
