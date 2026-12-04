// Source: crates.io/cssparser (https://github.com/servo/rust-cssparser)
// CSS Syntax Level 3 streaming parser (1:1 port of parser.rs).
// Reference: https://drafts.csswg.org/css-syntax/#parsing

import { Vec } from "cap:collections";
import {
    CowRcStr,
    CssBuffer,
    strEqIgnoreAsciiCase,
} from "./cow_rc_str.cp";
import {
    BlockType,
    ParserState,
    SourceLocation,
    SourcePosition,
    Token,
    TokenKind,
    Tokenizer,
} from "./tokenizer.cp";
import { ToCss } from "./serializer.cp";

// ============================================================================
// Error Behavior & Error Types
// ============================================================================

/// Controls how `parseUntilBefore` / `parseUntilAfter` behave when the inner
/// parse callback returns an error.
///
/// Mirrors Rust `cssparser::ParseUntilErrorBehavior`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ParseUntilErrorBehavior: u8 {
    /// Consume tokens until the matching delimiter or end of stream.
    Consume = 0,
    /// Stop eagerly without scanning to the delimiter (useful for CSS nesting).
    Stop = 1,
}

/// Discriminant for `BasicParseErrorKind`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum BasicParseErrorKindTag: u8 {
    /// An unexpected token was encountered.
    UnexpectedToken = 0,
    /// The end of the input was encountered unexpectedly.
    EndOfInput = 1,
    /// An `@` rule was encountered that was invalid.
    AtRuleInvalid = 2,
    /// The body of an `@` rule was invalid.
    AtRuleBodyInvalid = 3,
    /// A qualified rule was encountered that was invalid.
    QualifiedRuleInvalid = 4,
}

/// Details about a `BasicParseError`.
///
/// Mirrors Rust `cssparser::BasicParseErrorKind<'i>`.
@[Clone, Debug]
pub struct BasicParseErrorKind {
    /// Discriminant tag.
    pub tag: BasicParseErrorKindTag,
    /// Token payload for `UnexpectedToken`.
    pub token: Token,
    /// At-rule name payload for `AtRuleInvalid`.
    pub at_rule_name: CowRcStr,

    /// Construct `BasicParseErrorKind::UnexpectedToken(tok)`.
    pub static fn unexpectedToken(tok: Token): BasicParseErrorKind {
        return BasicParseErrorKind{
            tag: BasicParseErrorKindTag.UnexpectedToken,
            token: tok,
            at_rule_name: CowRcStr.empty(),
        };
    }

    /// Construct `BasicParseErrorKind::EndOfInput`.
    pub static fn endOfInput(): BasicParseErrorKind {
        return BasicParseErrorKind{
            tag: BasicParseErrorKindTag.EndOfInput,
            token: Token.simple(TokenKind.Semicolon),
            at_rule_name: CowRcStr.empty(),
        };
    }

    /// Construct `BasicParseErrorKind::AtRuleInvalid(name)`.
    pub static fn atRuleInvalid(name: CowRcStr): BasicParseErrorKind {
        return BasicParseErrorKind{
            tag: BasicParseErrorKindTag.AtRuleInvalid,
            token: Token.simple(TokenKind.Semicolon),
            at_rule_name: name,
        };
    }

    /// Construct `BasicParseErrorKind::AtRuleBodyInvalid`.
    pub static fn atRuleBodyInvalid(): BasicParseErrorKind {
        return BasicParseErrorKind{
            tag: BasicParseErrorKindTag.AtRuleBodyInvalid,
            token: Token.simple(TokenKind.Semicolon),
            at_rule_name: CowRcStr.empty(),
        };
    }

    /// Construct `BasicParseErrorKind::QualifiedRuleInvalid`.
    pub static fn qualifiedRuleInvalid(): BasicParseErrorKind {
        return BasicParseErrorKind{
            tag: BasicParseErrorKindTag.QualifiedRuleInvalid,
            token: Token.simple(TokenKind.Semicolon),
            at_rule_name: CowRcStr.empty(),
        };
    }

    /// Format a human-readable description into `dest` (mirrors `Display` for `BasicParseErrorKind`).
    pub fn formatTo(dest: *CssBuffer): bool {
        return switch (_.tag) {
            .UnexpectedToken => {
                * = dest.writeStr("unexpected token: ");
                return _.token.toCss(dest);
            },
            .EndOfInput => dest.writeStr("unexpected end of input"),
            .AtRuleInvalid => {
                * = dest.writeStr("invalid @ rule encountered: '@");
                * = dest.writeStr(_.at_rule_name.asStr());
                return dest.writeByte('\'');
            },
            .AtRuleBodyInvalid => dest.writeStr("invalid @ rule body encountered"),
            .QualifiedRuleInvalid => dest.writeStr("invalid qualified rule encountered"),
        };
    }

    /// Return a deep clone of this `BasicParseErrorKind`.
    pub fn cloneKind(): BasicParseErrorKind {
        return BasicParseErrorKind{
            tag: _.tag,
            token: _.token.cloneToken(),
            at_rule_name: _.at_rule_name.cloneStr(),
        };
    }
}

/// The fundamental parsing errors that can be triggered by built-in parsing routines.
///
/// Mirrors Rust `cssparser::BasicParseError<'i>`.
@[Clone, Debug]
pub struct BasicParseError {
    /// Details of this error.
    pub kind: BasicParseErrorKind,
    /// Location where this error occurred.
    pub location: SourceLocation,

    /// Create a `BasicParseError` at `location` with `kind`.
    pub static fn new(kind: BasicParseErrorKind, location: SourceLocation): BasicParseError {
        return BasicParseError{
            kind: kind,
            location: location,
        };
    }

    /// Create an `UnexpectedToken` `BasicParseError` at `location`.
    pub static fn unexpectedToken(tok: Token, location: SourceLocation): BasicParseError {
        return BasicParseError{
            kind: BasicParseErrorKind.unexpectedToken(tok),
            location: location,
        };
    }

    /// Create an `EndOfInput` `BasicParseError` at `location`.
    pub static fn endOfInput(location: SourceLocation): BasicParseError {
        return BasicParseError{
            kind: BasicParseErrorKind.endOfInput(),
            location: location,
        };
    }

    /// Format this error message into `dest`.
    pub fn formatTo(dest: *CssBuffer): bool {
        return _.kind.formatTo(dest);
    }

    /// Return a deep clone of this `BasicParseError`.
    pub fn cloneErr(): BasicParseError {
        return BasicParseError{
            kind: _.kind.cloneKind(),
            location: _.location,
        };
    }
}

/// Discriminant for `ParseErrorKind`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ParseErrorKindTag: u8 {
    /// A fundamental parse error from a built-in parsing routine.
    Basic = 0,
    /// A custom parse error reported by downstream consumer code.
    Custom = 1,
}

/// Extensible parse error kind carrying either a `BasicParseErrorKind` or a custom error code/message.
///
/// Mirrors Rust `cssparser::ParseErrorKind<'i, E>`.
@[Clone, Debug]
pub struct ParseErrorKind {
    /// Whether this is a basic or custom error.
    pub tag: ParseErrorKindTag,
    /// Basic error details when `tag == ParseErrorKindTag.Basic`.
    pub basic: BasicParseErrorKind,
    /// Custom error code when `tag == ParseErrorKindTag.Custom`.
    pub custom_code: i32,
    /// Custom error message when `tag == ParseErrorKindTag.Custom`.
    pub custom_msg: string,

    /// Construct a `ParseErrorKind::Basic` variant.
    pub static fn fromBasic(basic: BasicParseErrorKind): ParseErrorKind {
        return ParseErrorKind{
            tag: ParseErrorKindTag.Basic,
            basic: basic,
            custom_code: 0,
            custom_msg: "",
        };
    }

    /// Construct a `ParseErrorKind::Custom` variant.
    pub static fn fromCustom(code: i32, msg: string): ParseErrorKind {
        return ParseErrorKind{
            tag: ParseErrorKindTag.Custom,
            basic: BasicParseErrorKind.endOfInput(),
            custom_code: code,
            custom_msg: msg,
        };
    }

    /// Format this error kind into `dest`.
    pub fn formatTo(dest: *CssBuffer): bool {
        if (_.tag == ParseErrorKindTag.Basic) {
            return _.basic.formatTo(dest);
        }
        return dest.writeStr(_.custom_msg);
    }
}

/// Extensible parse errors that can be encountered by client parsing implementations.
///
/// Mirrors Rust `cssparser::ParseError<'i, E>`.
@[Clone, Debug]
pub struct ParseError {
    /// Details of this error.
    pub kind: ParseErrorKind,
    /// Location where this error occurred.
    pub location: SourceLocation,

    /// Convert a `BasicParseError` into a `ParseError`.
    pub static fn fromBasic(err: BasicParseError): ParseError {
        return ParseError{
            kind: ParseErrorKind.fromBasic(err.kind),
            location: err.location,
        };
    }

    /// Create a `ParseError` from a `BasicParseErrorKind` and `SourceLocation`.
    pub static fn fromBasicKind(kind: BasicParseErrorKind, location: SourceLocation): ParseError {
        return ParseError{
            kind: ParseErrorKind.fromBasic(kind),
            location: location,
        };
    }

    /// Create a custom `ParseError` at `location`.
    pub static fn custom(code: i32, msg: string, location: SourceLocation): ParseError {
        return ParseError{
            kind: ParseErrorKind.fromCustom(code, msg),
            location: location,
        };
    }

    /// Extract the fundamental `BasicParseError` if `kind.tag == Basic`, otherwise `null`.
    pub fn basic(): BasicParseError? {
        if (_.kind.tag == ParseErrorKindTag.Basic) {
            return BasicParseError{
                kind: _.kind.basic.cloneKind(),
                location: _.location,
            };
        }
        return null;
    }

    /// Return `true` if this is a basic parse error.
    pub fn isBasic(): bool {
        return _.kind.tag == ParseErrorKindTag.Basic;
    }

    /// Return `true` if this is a custom parse error.
    pub fn isCustom(): bool {
        return _.kind.tag == ParseErrorKindTag.Custom;
    }

    /// Format this error into `dest`.
    pub fn formatTo(dest: *CssBuffer): bool {
        return _.kind.formatTo(dest);
    }
}

/// Create a `BasicParseError` at `loc` for an unexpected token.
pub fn locNewBasicUnexpectedTokenError(loc: SourceLocation, token: Token): BasicParseError {
    return BasicParseError.unexpectedToken(token, loc);
}

/// Create a `BasicParseError` at `loc` with `kind`.
pub fn locNewBasicError(loc: SourceLocation, kind: BasicParseErrorKind): BasicParseError {
    return BasicParseError.new(kind, loc);
}

/// Create a `ParseError` at `loc` for an unexpected token.
pub fn locNewUnexpectedTokenError(loc: SourceLocation, token: Token): ParseError {
    return ParseError.fromBasicKind(BasicParseErrorKind.unexpectedToken(token), loc);
}

/// Create a basic `ParseError` at `loc`.
pub fn locNewError(loc: SourceLocation, kind: BasicParseErrorKind): ParseError {
    return ParseError.fromBasicKind(kind, loc);
}

/// Create a custom `ParseError` at `loc`.
pub fn locNewCustomError(loc: SourceLocation, code: i32, msg: string): ParseError {
    return ParseError.custom(code, msg, loc);
}

// ============================================================================
// Delimiters Bitset & 256-entry Comptime LUT
// ============================================================================

/// A set of delimiter characters used with `Parser.parseUntil*` methods.
///
/// Mirrors Rust `cssparser::Delimiters`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Delimiters {
    /// Bitmask of active delimiters.
    pub bits: u8,

    /// Create an empty delimiter set.
    pub static fn none(): Delimiters {
        return Delimiters{ bits: 0 };
    }

    /// Return the union of two delimiter sets (`self | other`).
    pub fn bitor(other: Delimiters): Delimiters {
        return Delimiters{ bits: _.bits | other.bits };
    }

    /// Return `true` if any bit in `other` is set in `self`.
    pub fn contains(other: Delimiters): bool {
        return (_.bits & other.bits) != 0;
    }

    /// Map an optional byte to its `Delimiters` bit using a 256-entry comptime lookup table.
    pub static fn fromByte(byte: u8?): Delimiters {
        if (b := byte) {
            return DELIM_BYTE_TABLE[b as usize];
        }
        return DELIM_NONE;
    }
}

/// Empty delimiter set (`Delimiter::None`).
pub const DELIM_NONE: Delimiters = Delimiters{ bits: 0 };
/// Opening curly bracket `{` (`Delimiter::CurlyBracketBlock`).
pub const DELIM_CURLY_BRACKET_BLOCK: Delimiters = Delimiters{ bits: 1 << 1 };
/// Semicolon `;` (`Delimiter::Semicolon`).
pub const DELIM_SEMICOLON: Delimiters = Delimiters{ bits: 1 << 2 };
/// Exclamation point `!` (`Delimiter::Bang`).
pub const DELIM_BANG: Delimiters = Delimiters{ bits: 1 << 3 };
/// Comma `,` (`Delimiter::Comma`).
pub const DELIM_COMMA: Delimiters = Delimiters{ bits: 1 << 4 };

/// Closing curly bracket `}` (`ClosingDelimiter::CloseCurlyBracket`).
pub const CLOSING_CURLY_BRACKET: Delimiters = Delimiters{ bits: 1 << 5 };
/// Closing square bracket `]` (`ClosingDelimiter::CloseSquareBracket`).
pub const CLOSING_SQUARE_BRACKET: Delimiters = Delimiters{ bits: 1 << 6 };
/// Closing parenthesis `)` (`ClosingDelimiter::CloseParenthesis`).
pub const CLOSING_PARENTHESIS: Delimiters = Delimiters{ bits: 1 << 7 };

fn buildDelimByteTable(): [256]Delimiters {
    @setEvalBranchQuota(10000);
    let table: [256]Delimiters = [DELIM_NONE; 256];
    table[';' as usize] = DELIM_SEMICOLON;
    table['!' as usize] = DELIM_BANG;
    table[',' as usize] = DELIM_COMMA;
    table['{' as usize] = DELIM_CURLY_BRACKET_BLOCK;
    table['}' as usize] = CLOSING_CURLY_BRACKET;
    table[']' as usize] = CLOSING_SQUARE_BRACKET;
    table[')' as usize] = CLOSING_PARENTHESIS;
    return table;
}

const DELIM_BYTE_TABLE: [256]Delimiters = buildDelimByteTable();

/// Namespace constants matching Rust `cssparser::Delimiter::*`.
pub struct Delimiter {
    /// The empty delimiter set.
    pub static fn none(): Delimiters { return DELIM_NONE; }
    /// The delimiter set with only `{`.
    pub static fn curlyBracketBlock(): Delimiters { return DELIM_CURLY_BRACKET_BLOCK; }
    /// The delimiter set with only `;`.
    pub static fn semicolon(): Delimiters { return DELIM_SEMICOLON; }
    /// The delimiter set with only `!`.
    pub static fn bang(): Delimiters { return DELIM_BANG; }
    /// The delimiter set with only `,`.
    pub static fn comma(): Delimiters { return DELIM_COMMA; }
}

// ============================================================================
// Typed Result Wrappers for Parser Methods
// ============================================================================

/// Result returning either a `Token` or a `BasicParseError`.
@[Clone, Debug]
pub struct TokenResult {
    pub is_ok: bool,
    pub ok_val: Token,
    pub err_val: BasicParseError,

    pub static fn ok(tok: Token): TokenResult {
        return TokenResult{
            is_ok: true,
            ok_val: tok,
            err_val: BasicParseError.endOfInput(SourceLocation.defaultLoc()),
        };
    }

    pub static fn err(e: BasicParseError): TokenResult {
        return TokenResult{
            is_ok: false,
            ok_val: Token.simple(TokenKind.Semicolon),
            err_val: e,
        };
    }
}

/// Result returning either unit (`ok`) or a `BasicParseError`.
@[Clone, Debug]
pub struct UnitResult {
    pub is_ok: bool,
    pub err_val: BasicParseError,

    pub static fn ok(): UnitResult {
        return UnitResult{
            is_ok: true,
            err_val: BasicParseError.endOfInput(SourceLocation.defaultLoc()),
        };
    }

    pub static fn err(e: BasicParseError): UnitResult {
        return UnitResult{
            is_ok: false,
            err_val: e,
        };
    }
}

/// Result returning either a `string` slice or a `BasicParseError`.
@[Clone, Debug]
pub struct StrResult {
    pub is_ok: bool,
    pub ok_val: string,
    pub err_val: BasicParseError,

    pub static fn ok(s: string): StrResult {
        return StrResult{
            is_ok: true,
            ok_val: s,
            err_val: BasicParseError.endOfInput(SourceLocation.defaultLoc()),
        };
    }

    pub static fn err(e: BasicParseError): StrResult {
        return StrResult{
            is_ok: false,
            ok_val: "",
            err_val: e,
        };
    }
}

/// Result returning either a `CowRcStr` or a `BasicParseError`.
@[Clone, Debug]
pub struct CowStrResult {
    pub is_ok: bool,
    pub ok_val: CowRcStr,
    pub err_val: BasicParseError,

    pub static fn ok(s: CowRcStr): CowStrResult {
        return CowStrResult{
            is_ok: true,
            ok_val: s,
            err_val: BasicParseError.endOfInput(SourceLocation.defaultLoc()),
        };
    }

    pub static fn err(e: BasicParseError): CowStrResult {
        return CowStrResult{
            is_ok: false,
            ok_val: CowRcStr.empty(),
            err_val: e,
        };
    }
}

/// Result returning either an `f32` or a `BasicParseError`.
@[Clone, Debug]
pub struct F32Result {
    pub is_ok: bool,
    pub ok_val: f32,
    pub err_val: BasicParseError,

    pub static fn ok(v: f32): F32Result {
        return F32Result{
            is_ok: true,
            ok_val: v,
            err_val: BasicParseError.endOfInput(SourceLocation.defaultLoc()),
        };
    }

    pub static fn err(e: BasicParseError): F32Result {
        return F32Result{
            is_ok: false,
            ok_val: 0.0,
            err_val: e,
        };
    }
}

/// Result returning either an `i32` or a `BasicParseError`.
@[Clone, Debug]
pub struct I32Result {
    pub is_ok: bool,
    pub ok_val: i32,
    pub err_val: BasicParseError,

    pub static fn ok(v: i32): I32Result {
        return I32Result{
            is_ok: true,
            ok_val: v,
            err_val: BasicParseError.endOfInput(SourceLocation.defaultLoc()),
        };
    }

    pub static fn err(e: BasicParseError): I32Result {
        return I32Result{
            is_ok: false,
            ok_val: 0,
            err_val: e,
        };
    }
}

// ============================================================================
// ParserInput & CachedToken
// ============================================================================

/// Single-element lookahead token cache stored inside `ParserInput`.
@[Clone, Debug]
pub struct CachedToken {
    /// Cached token value.
    pub token: Token,
    /// Byte position where this token started.
    pub start_position: SourcePosition,
    /// Tokenizer state immediately after this token was consumed.
    pub end_state: ParserState,
}

/// The owned input for a `Parser`.
///
/// Mirrors Rust `cssparser::ParserInput<'i>`.
@[Clone, Debug]
pub struct ParserInput {
    /// Underlying CSS Syntax Level 3 tokenizer.
    pub tokenizer: Tokenizer,
    /// Whether `cached_token` currently holds a valid cached token.
    pub has_cached_token: bool,
    /// Last tokenized token cached for zero-cost rewind/re-read.
    pub cached_token: CachedToken,

    /// Create a new `ParserInput` for the given CSS source string.
    pub static fn new(input: string): ParserInput {
        return ParserInput{
            tokenizer: Tokenizer.new(input),
            has_cached_token: false,
            cached_token: CachedToken{
                token: Token.simple(TokenKind.Semicolon),
                start_position: SourcePosition.new(0),
                end_state: ParserState{
                    position_offset: 0,
                    current_line_start_position: 0,
                    current_line_number: 0,
                    at_start_of: null,
                },
            },
        };
    }
}

// ============================================================================
// Parser (1:1 port of cssparser::Parser<'i, 't>)
// ============================================================================

/// A CSS parser that borrows its `ParserInput`, yields `Token`s,
/// and keeps track of nested blocks, functions, and delimiters.
///
/// Mirrors Rust `cssparser::Parser<'i, 't>`.
pub struct Parser {
    /// Mutable borrow of the underlying `ParserInput`.
    pub input: *ParserInput,
    /// If non-null, `parseNestedBlock` can be called to enter this block/function.
    pub at_start_of: BlockType?,
    /// Active delimiter set for delimited parsers (`parseUntil*` / `parseNestedBlock`).
    pub stop_before: Delimiters,

    /// Create a new `Parser` over `input`.
    pub static fn new(input: *ParserInput): Parser {
        return Parser{
            input: input,
            at_start_of: null,
            stop_before: DELIM_NONE,
        };
    }

    /// Return the current source line being parsed.
    pub fn currentLine(): string {
        return _.input.tokenizer.currentSourceLine();
    }

    /// Check whether the input is exhausted (ignoring whitespace and comments).
    pub fn isExhausted(*_): bool {
        return _.expectExhausted().is_ok;
    }

    /// Check whether the input is exhausted (ignoring whitespace and comments).
    /// Returns `UnitResult.ok()` if exhausted, or `UnexpectedToken` otherwise.
    pub fn expectExhausted(*_): UnitResult {
        const start = _.state();
        const res = _.next();
        let out = UnitResult.ok();
        if (!res.is_ok) {
            if (res.err_val.kind.tag == BasicParseErrorKindTag.EndOfInput) {
                out = UnitResult.ok();
            } else {
                out = UnitResult.err(res.err_val);
            }
        } else {
            out = UnitResult.err(
                locNewBasicUnexpectedTokenError(start.sourceLocation(), res.ok_val.cloneToken()),
            );
        }
        _.reset(start);
        return out;
    }

    /// Return the current byte position within the input.
    pub fn position(): SourcePosition {
        return _.input.tokenizer.position();
    }

    /// Return the current 0-based line and 1-based UTF-16 column location.
    pub fn currentSourceLocation(): SourceLocation {
        return _.input.tokenizer.currentSourceLocation();
    }

    /// Return the source map URL extracted from `/*# sourceMappingURL=... */`, if any.
    pub fn currentSourceMapUrl(): string? {
        return _.input.tokenizer.currentSourceMapUrl();
    }

    /// Return the source URL extracted from `/*# sourceURL=... */`, if any.
    pub fn currentSourceUrl(): string? {
        return _.input.tokenizer.currentSourceUrl();
    }

    /// Create a new `BasicParseError` at the current location.
    pub fn newBasicError(kind: BasicParseErrorKind): BasicParseError {
        return locNewBasicError(_.currentSourceLocation(), kind);
    }

    /// Create a new basic `ParseError` at the current location.
    pub fn newError(kind: BasicParseErrorKind): ParseError {
        return locNewError(_.currentSourceLocation(), kind);
    }

    /// Create a new custom `ParseError` at the current location.
    pub fn newCustomError(code: i32, msg: string): ParseError {
        return locNewCustomError(_.currentSourceLocation(), code, msg);
    }

    /// Create a new unexpected-token `BasicParseError` at the current location.
    pub fn newBasicUnexpectedTokenError(token: Token): BasicParseError {
        return _.newBasicError(BasicParseErrorKind.unexpectedToken(token));
    }

    /// Create a new unexpected-token `ParseError` at the current location.
    pub fn newUnexpectedTokenError(token: Token): ParseError {
        return _.newError(BasicParseErrorKind.unexpectedToken(token));
    }

    /// Create a new unexpected-token or EOF `ParseError` for the next token.
    pub fn newErrorForNextToken(*_): ParseError {
        const res = _.next();
        if (!res.is_ok) {
            return ParseError.fromBasic(res.err_val);
        }
        return _.newError(BasicParseErrorKind.unexpectedToken(res.ok_val));
    }

    /// Capture the current internal state of the parser.
    pub fn state(): ParserState {
        let st = _.input.tokenizer.state();
        st.at_start_of = _.at_start_of;
        return st;
    }

    /// Advance the input until the next token that is neither whitespace nor a comment.
    pub fn skipWhitespace(*_) {
        if (bt := _.at_start_of) {
            _.at_start_of = null;
            consumeUntilEndOfBlock(bt, *_.input.tokenizer);
        }
        _.input.tokenizer.skipWhitespace();
    }

    /// Advance the input past whitespace, comments, CDO (`<!--`), and CDC (`-->`).
    pub fn skipCdcAndCdo(*_) {
        if (bt := _.at_start_of) {
            _.at_start_of = null;
            consumeUntilEndOfBlock(bt, *_.input.tokenizer);
        }
        _.input.tokenizer.skipCdcAndCdo();
    }

    /// Peek at the next byte unless it is a delimiter in `stop_before`.
    pub fn nextByte(): u8? {
        const byte = _.input.tokenizer.nextByte();
        if (_.stop_before.contains(Delimiters.fromByte(byte))) {
            return null;
        }
        return byte;
    }

    /// Restore the parser to a previously captured `ParserState`.
    pub fn reset(*_, st: ParserState) {
        _.input.tokenizer.reset(st);
        _.at_start_of = st.at_start_of;
    }

    /// Start looking for arbitrary substitution functions like `var()` / `env()`.
    pub fn lookForArbitrarySubstitutionFunctions(*_, fns: []const string) {
        _.input.tokenizer.lookForArbitrarySubstitutionFunctions(fns);
    }

    /// Return whether a watched substitution function was seen, and stop looking.
    pub fn seenArbitrarySubstitutionFunctions(*_): bool {
        return _.input.tokenizer.seenArbitrarySubstitutionFunctions();
    }

    /// Return a slice of the CSS input between `start_pos` and `end_pos`.
    pub fn slice(start_pos: SourcePosition, end_pos: SourcePosition): string {
        return _.input.tokenizer.slice(start_pos, end_pos);
    }

    /// Return a slice of the CSS input from `start_pos` to the current position.
    pub fn sliceFrom(start_pos: SourcePosition): string {
        return _.input.tokenizer.sliceFrom(start_pos);
    }

    /// Return the next token that is neither whitespace nor a comment.
    pub fn next(*_): TokenResult {
        _.skipWhitespace();
        return _.nextIncludingWhitespaceAndComments();
    }

    /// Same as `next`, but preserves whitespace tokens (only skipping comments).
    pub fn nextIncludingWhitespace(*_): TokenResult {
        while (true) {
            const res = _.nextIncludingWhitespaceAndComments();
            if (!res.is_ok) {
                return res;
            }
            if (res.ok_val.kind != TokenKind.Comment) {
                return res;
            }
        }
        return TokenResult.err(_.newBasicError(BasicParseErrorKind.endOfInput()));
    }

    /// Same as `next`, but preserves both whitespace and comment tokens.
    pub fn nextIncludingWhitespaceAndComments(*_): TokenResult {
        if (bt := _.at_start_of) {
            _.at_start_of = null;
            consumeUntilEndOfBlock(bt, *_.input.tokenizer);
        }

        const byte = _.input.tokenizer.nextByte();
        if (_.stop_before.contains(Delimiters.fromByte(byte))) {
            return TokenResult.err(_.newBasicError(BasicParseErrorKind.endOfInput()));
        }

        const token_start_position = _.input.tokenizer.position();
        let tok = Token.simple(TokenKind.Semicolon);

        if (_.input.has_cached_token
            && _.input.cached_token.start_position.offset == token_start_position.offset)
        {
            _.input.tokenizer.reset(_.input.cached_token.end_state);
            if (_.input.cached_token.token.kind == TokenKind.Function) {
                _.input.tokenizer.seeFunction(_.input.cached_token.token.text.asStr());
            }
            tok = _.input.cached_token.token.cloneToken();
        } else {
            if (new_tok := _.input.tokenizer.next()) {
                _.input.cached_token = CachedToken{
                    token: new_tok.cloneToken(),
                    start_position: token_start_position,
                    end_state: _.input.tokenizer.state(),
                };
                _.input.has_cached_token = true;
                tok = new_tok;
            } else {
                return TokenResult.err(_.newBasicError(BasicParseErrorKind.endOfInput()));
            }
        }

        if (opening := tok.openingBlockType()) {
            _.at_start_of = opening;
        }
        return TokenResult.ok(tok);
    }

    /// Create a nested block sub-parser for the block/function token just consumed.
    /// Returns `null` if the last token was not a block/function opener.
    pub fn enterNestedBlock(*_): Parser? {
        if (bt := _.at_start_of) {
            _.at_start_of = null;
            const closing = switch (bt) {
                .CurlyBracket => CLOSING_CURLY_BRACKET,
                .SquareBracket => CLOSING_SQUARE_BRACKET,
                .Parenthesis => CLOSING_PARENTHESIS,
            };
            return Parser{
                input: _.input,
                at_start_of: null,
                stop_before: closing,
            };
        }
        return null;
    }

    /// Create a delimited sub-parser that stops before any delimiter in `delimiters`.
    pub fn enterDelimited(*_, delimiters: Delimiters): Parser {
        const combined = _.stop_before.bitor(delimiters);
        const start_block = _.at_start_of;
        _.at_start_of = null;
        return Parser{
            input: _.input,
            at_start_of: start_block,
            stop_before: combined,
        };
    }

    /// Finish a delimited sub-parser by skipping any remaining tokens up to `delimiters`.
    pub fn finishDelimited(*_, delimiters: Delimiters, sub_at_start_of: BlockType?) {
        const combined = _.stop_before.bitor(delimiters);
        if (bt := sub_at_start_of) {
            consumeUntilEndOfBlock(bt, *_.input.tokenizer);
        }
        while (true) {
            if (combined.contains(Delimiters.fromByte(_.input.tokenizer.nextByte()))) {
                break;
            }
            if (tok := _.input.tokenizer.next()) {
                if (bt := tok.openingBlockType()) {
                    consumeUntilEndOfBlock(bt, *_.input.tokenizer);
                }
            } else {
                break;
            }
        }
    }

    /// Consume the delimiter token after `finishDelimited` (if not stopped by parent `stop_before`).
    pub fn consumeDelimiterAfter(*_, delimiters: Delimiters) {
        const nb = _.input.tokenizer.nextByte();
        if (b := nb) {
            if (!_.stop_before.contains(Delimiters.fromByte(nb))) {
                _.input.tokenizer.advance(1);
                if (b == '{') {
                    consumeUntilEndOfBlock(BlockType.CurlyBracket, *_.input.tokenizer);
                }
            }
        }
    }

    // ========================================================================
    // expect_* methods (1:1 port of parser.rs lines 829..1051)
    // ========================================================================

    /// Parse a `<whitespace-token>` and return its value.
    pub fn expectWhitespace(*_): StrResult {
        const start_loc = _.currentSourceLocation();
        const res = _.nextIncludingWhitespace();
        if (!res.is_ok) {
            return StrResult.err(res.err_val);
        }
        if (res.ok_val.kind == TokenKind.WhiteSpace) {
            return StrResult.ok(res.ok_val.text.asStr());
        }
        return StrResult.err(locNewBasicUnexpectedTokenError(start_loc, res.ok_val));
    }

    /// Parse an `<ident-token>` and return its unescaped value.
    pub fn expectIdent(*_): CowStrResult {
        const start_loc = _.currentSourceLocation();
        const res = _.next();
        if (!res.is_ok) {
            return CowStrResult.err(res.err_val);
        }
        if (res.ok_val.kind == TokenKind.Ident) {
            return CowStrResult.ok(res.ok_val.text);
        }
        return CowStrResult.err(locNewBasicUnexpectedTokenError(start_loc, res.ok_val));
    }

    /// Same as `expectIdent`, returning a cloned `CowRcStr`.
    pub fn expectIdentCloned(*_): CowStrResult {
        return _.expectIdent();
    }

    /// Parse an `<ident-token>` whose value ASCII case-insensitively matches `expected_value`.
    pub fn expectIdentMatching(*_, expected_value: string): UnitResult {
        const start_loc = _.currentSourceLocation();
        const res = _.next();
        if (!res.is_ok) {
            return UnitResult.err(res.err_val);
        }
        if (res.ok_val.kind == TokenKind.Ident && res.ok_val.text.eqIgnoreAsciiCase(expected_value)) {
            return UnitResult.ok();
        }
        return UnitResult.err(locNewBasicUnexpectedTokenError(start_loc, res.ok_val));
    }

    /// Parse a `<string-token>` and return its unescaped value.
    pub fn expectString(*_): CowStrResult {
        const start_loc = _.currentSourceLocation();
        const res = _.next();
        if (!res.is_ok) {
            return CowStrResult.err(res.err_val);
        }
        if (res.ok_val.kind == TokenKind.QuotedString) {
            return CowStrResult.ok(res.ok_val.text);
        }
        return CowStrResult.err(locNewBasicUnexpectedTokenError(start_loc, res.ok_val));
    }

    /// Same as `expectString`, returning a cloned `CowRcStr`.
    pub fn expectStringCloned(*_): CowStrResult {
        return _.expectString();
    }

    /// Parse either an `<ident-token>` or a `<string-token>` and return its unescaped value.
    pub fn expectIdentOrString(*_): CowStrResult {
        const start_loc = _.currentSourceLocation();
        const res = _.next();
        if (!res.is_ok) {
            return CowStrResult.err(res.err_val);
        }
        if (res.ok_val.kind == TokenKind.Ident || res.ok_val.kind == TokenKind.QuotedString) {
            return CowStrResult.ok(res.ok_val.text);
        }
        return CowStrResult.err(locNewBasicUnexpectedTokenError(start_loc, res.ok_val));
    }

    /// Parse a `<url-token>` or `url("<string>")` function and return its unescaped value.
    pub fn expectUrl(*_): CowStrResult {
        const start_loc = _.currentSourceLocation();
        const res = _.next();
        if (!res.is_ok) {
            return CowStrResult.err(res.err_val);
        }
        if (res.ok_val.kind == TokenKind.UnquotedUrl) {
            return CowStrResult.ok(res.ok_val.text);
        }
        if (res.ok_val.kind == TokenKind.Function && res.ok_val.text.eqIgnoreAsciiCase("url")) {
            if (nested_opt := _.enterNestedBlock()) {
                let nested = nested_opt;
                const str_res = nested.expectString();
                let exhausted_ok = true;
                let exhausted_err = BasicParseError.endOfInput(start_loc);
                if (str_res.is_ok) {
                    const ex = nested.expectExhausted();
                    exhausted_ok = ex.is_ok;
                    exhausted_err = ex.err_val;
                }
                if (bt := nested.at_start_of) {
                    consumeUntilEndOfBlock(bt, *nested.input.tokenizer);
                }
                consumeUntilEndOfBlock(BlockType.Parenthesis, *_.input.tokenizer);
                if (!str_res.is_ok) {
                    return str_res;
                }
                if (!exhausted_ok) {
                    return CowStrResult.err(exhausted_err);
                }
                return str_res;
            }
        }
        return CowStrResult.err(locNewBasicUnexpectedTokenError(start_loc, res.ok_val));
    }

    /// Parse either a `<url-token>`, `url("<string>")`, or a `<string-token>`.
    pub fn expectUrlOrString(*_): CowStrResult {
        const start_loc = _.currentSourceLocation();
        const res = _.next();
        if (!res.is_ok) {
            return CowStrResult.err(res.err_val);
        }
        if (res.ok_val.kind == TokenKind.UnquotedUrl || res.ok_val.kind == TokenKind.QuotedString) {
            return CowStrResult.ok(res.ok_val.text);
        }
        if (res.ok_val.kind == TokenKind.Function && res.ok_val.text.eqIgnoreAsciiCase("url")) {
            if (nested_opt := _.enterNestedBlock()) {
                let nested = nested_opt;
                const str_res = nested.expectString();
                let exhausted_ok = true;
                let exhausted_err = BasicParseError.endOfInput(start_loc);
                if (str_res.is_ok) {
                    const ex = nested.expectExhausted();
                    exhausted_ok = ex.is_ok;
                    exhausted_err = ex.err_val;
                }
                if (bt := nested.at_start_of) {
                    consumeUntilEndOfBlock(bt, *nested.input.tokenizer);
                }
                consumeUntilEndOfBlock(BlockType.Parenthesis, *_.input.tokenizer);
                if (!str_res.is_ok) {
                    return str_res;
                }
                if (!exhausted_ok) {
                    return CowStrResult.err(exhausted_err);
                }
                return str_res;
            }
        }
        return CowStrResult.err(locNewBasicUnexpectedTokenError(start_loc, res.ok_val));
    }

    /// Parse a `<number-token>` and return its `f32` value.
    pub fn expectNumber(*_): F32Result {
        const start_loc = _.currentSourceLocation();
        const res = _.next();
        if (!res.is_ok) {
            return F32Result.err(res.err_val);
        }
        if (res.ok_val.kind == TokenKind.Number) {
            return F32Result.ok(res.ok_val.value);
        }
        return F32Result.err(locNewBasicUnexpectedTokenError(start_loc, res.ok_val));
    }

    /// Parse a `<number-token>` with no fractional part and return its `i32` value.
    pub fn expectInteger(*_): I32Result {
        const start_loc = _.currentSourceLocation();
        const res = _.next();
        if (!res.is_ok) {
            return I32Result.err(res.err_val);
        }
        if (res.ok_val.kind == TokenKind.Number) {
            if (iv := res.ok_val.int_value) {
                return I32Result.ok(iv);
            }
        }
        return I32Result.err(locNewBasicUnexpectedTokenError(start_loc, res.ok_val));
    }

    /// Parse a `<percentage-token>` and return its `unit_value` (`0%` -> `0.0`, `100%` -> `1.0`).
    pub fn expectPercentage(*_): F32Result {
        const start_loc = _.currentSourceLocation();
        const res = _.next();
        if (!res.is_ok) {
            return F32Result.err(res.err_val);
        }
        if (res.ok_val.kind == TokenKind.Percentage) {
            return F32Result.ok(res.ok_val.value);
        }
        return F32Result.err(locNewBasicUnexpectedTokenError(start_loc, res.ok_val));
    }

    /// Parse a `:` `<colon-token>`.
    pub fn expectColon(*_): UnitResult {
        const start_loc = _.currentSourceLocation();
        const res = _.next();
        if (!res.is_ok) {
            return UnitResult.err(res.err_val);
        }
        if (res.ok_val.kind == TokenKind.Colon) {
            return UnitResult.ok();
        }
        return UnitResult.err(locNewBasicUnexpectedTokenError(start_loc, res.ok_val));
    }

    /// Parse a `;` `<semicolon-token>`.
    pub fn expectSemicolon(*_): UnitResult {
        const start_loc = _.currentSourceLocation();
        const res = _.next();
        if (!res.is_ok) {
            return UnitResult.err(res.err_val);
        }
        if (res.ok_val.kind == TokenKind.Semicolon) {
            return UnitResult.ok();
        }
        return UnitResult.err(locNewBasicUnexpectedTokenError(start_loc, res.ok_val));
    }

    /// Parse a `,` `<comma-token>`.
    pub fn expectComma(*_): UnitResult {
        const start_loc = _.currentSourceLocation();
        const res = _.next();
        if (!res.is_ok) {
            return UnitResult.err(res.err_val);
        }
        if (res.ok_val.kind == TokenKind.Comma) {
            return UnitResult.ok();
        }
        return UnitResult.err(locNewBasicUnexpectedTokenError(start_loc, res.ok_val));
    }

    /// Parse a `<delim-token>` matching `expected_value`.
    pub fn expectDelim(*_, expected_value: u32): UnitResult {
        const start_loc = _.currentSourceLocation();
        const res = _.next();
        if (!res.is_ok) {
            return UnitResult.err(res.err_val);
        }
        if (res.ok_val.kind == TokenKind.Delim && res.ok_val.delim == expected_value) {
            return UnitResult.ok();
        }
        return UnitResult.err(locNewBasicUnexpectedTokenError(start_loc, res.ok_val));
    }

    /// Parse a `{` `<{-token>` curly bracket block opener.
    pub fn expectCurlyBracketBlock(*_): UnitResult {
        const start_loc = _.currentSourceLocation();
        const res = _.next();
        if (!res.is_ok) {
            return UnitResult.err(res.err_val);
        }
        if (res.ok_val.kind == TokenKind.CurlyBracketBlock) {
            return UnitResult.ok();
        }
        return UnitResult.err(locNewBasicUnexpectedTokenError(start_loc, res.ok_val));
    }

    /// Parse a `[` `<[-token>` square bracket block opener.
    pub fn expectSquareBracketBlock(*_): UnitResult {
        const start_loc = _.currentSourceLocation();
        const res = _.next();
        if (!res.is_ok) {
            return UnitResult.err(res.err_val);
        }
        if (res.ok_val.kind == TokenKind.SquareBracketBlock) {
            return UnitResult.ok();
        }
        return UnitResult.err(locNewBasicUnexpectedTokenError(start_loc, res.ok_val));
    }

    /// Parse a `(` `<(-token>` parenthesis block opener.
    pub fn expectParenthesisBlock(*_): UnitResult {
        const start_loc = _.currentSourceLocation();
        const res = _.next();
        if (!res.is_ok) {
            return UnitResult.err(res.err_val);
        }
        if (res.ok_val.kind == TokenKind.ParenthesisBlock) {
            return UnitResult.ok();
        }
        return UnitResult.err(locNewBasicUnexpectedTokenError(start_loc, res.ok_val));
    }

    /// Parse a `<function-token>` and return its name.
    pub fn expectFunction(*_): CowStrResult {
        const start_loc = _.currentSourceLocation();
        const res = _.next();
        if (!res.is_ok) {
            return CowStrResult.err(res.err_val);
        }
        if (res.ok_val.kind == TokenKind.Function) {
            return CowStrResult.ok(res.ok_val.text);
        }
        return CowStrResult.err(locNewBasicUnexpectedTokenError(start_loc, res.ok_val));
    }

    /// Parse a `<function-token>` whose name ASCII case-insensitively matches `expected_name`.
    pub fn expectFunctionMatching(*_, expected_name: string): UnitResult {
        const start_loc = _.currentSourceLocation();
        const res = _.next();
        if (!res.is_ok) {
            return UnitResult.err(res.err_val);
        }
        if (res.ok_val.kind == TokenKind.Function && res.ok_val.text.eqIgnoreAsciiCase(expected_name)) {
            return UnitResult.ok();
        }
        return UnitResult.err(locNewBasicUnexpectedTokenError(start_loc, res.ok_val));
    }

    /// Parse the input until exhaustion and verify that it contains no parse-error token
    /// (`BadUrl`, `BadString`, or unmatched closing brackets), recursively checking nested blocks.
    pub fn expectNoErrorToken(*_): UnitResult {
        while (true) {
            const res = _.nextIncludingWhitespaceAndComments();
            if (!res.is_ok) {
                return UnitResult.ok();
            }
            const tok = res.ok_val;
            if (tok.openingBlockType() != null) {
                if (nested_opt := _.enterNestedBlock()) {
                    let nested = nested_opt;
                    const inner_res = nested.expectNoErrorToken();
                    if (bt := nested.at_start_of) {
                        consumeUntilEndOfBlock(bt, *nested.input.tokenizer);
                    }
                    const bt_parent = tok.openingBlockType() ?? BlockType.Parenthesis;
                    consumeUntilEndOfBlock(bt_parent, *_.input.tokenizer);
                    if (!inner_res.is_ok) {
                        return inner_res;
                    }
                }
            } else if (tok.isParseError()) {
                return UnitResult.err(_.newBasicUnexpectedTokenError(tok));
            }
        }
        return UnitResult.ok();
    }
}

/// Consume tokens from `tokenizer` until the matching closing delimiter of `block_type`
/// (handling arbitrarily nested blocks) or end-of-input.
pub fn consumeUntilEndOfBlock(block_type: BlockType, tokenizer: *Tokenizer) {
    let stack = Vec<BlockType>.withCapacity(16);
    stack.push(block_type);

    while (tok := tokenizer.next()) {
        if (closing := tok.closingBlockType()) {
            if (stack.len > 0) {
                const top = stack.get(stack.len - 1);
                if (top == closing) {
                    * = stack.pop();
                    if (stack.len == 0) {
                        return;
                    }
                }
            }
        }
        if (opening := tok.openingBlockType()) {
            stack.push(opening);
        }
    }
}
