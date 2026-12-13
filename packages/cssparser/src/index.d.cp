// Type definitions for CP

export fn csspBuildCharLut(): [256]u8;
export enum CssTokKind {
    Ident,
    AtKeyword,
    Hash,
    String,
    Number,
    Percentage,
    Dimension,
    Function,
    Colon,
    Semicolon,
    Comma,
    LBrace,
    RBrace,
    LParen,
    RParen,
    LBracket,
    RBracket,
    Delim,
    Eof
}

export class CssToken {
    kind: CssTokKind,
    text: string,
    unit: string,
    start: usize,
    end: usize,
}

export fn csspIsSpace(c: u8): bool;
export fn csspIsDigit(c: u8): bool;
export fn csspIsIdentStart(c: u8): bool;
export fn csspIsIdentChar(c: u8): bool;
export fn csspStartsIdent(s: string, pos: usize): bool;
export fn csspStartsNumber(s: string, pos: usize): bool;
export fn csspScanIdent(s: string, start: usize): usize;
export fn csspScanDigits(s: string, start: usize): usize;
export fn csspScanNumber(s: string, start: usize): usize;
export fn csspSkipWsAndComments(s: string, start: usize): usize;
export fn csspScanStringEnd(s: string, start: usize, quote: u8): usize;
export class CssLexer {
    src: string,
    pos: usize,
    fn new(src: string): CssLexer;
    fn nextToken(_: auto): CssToken;
}

import { Vec } from "cap:collections";
export enum CowRcStrKind {
    Borrowed = 0,
    Owned = 1
}

export enum CssOrdering {
    Less = -1,
    Equal = 0,
    Greater = 1
}

export class CowRcStr {
    kind: CowRcStrKind,
    borrowed: string,
    owned: []u8,
    fn empty(): CowRcStr;
    fn fromStr(s: string): CowRcStr;
    fn fromBytes(bytes: &[]u8): CowRcStr;
    fn fromOwned(owned_bytes: []u8): CowRcStr;
    fn fromCopiedStr(s: string): CowRcStr;
    fn asStr(): string;
    fn asBytes(): &[]u8;
    fn len(): usize;
    fn isEmpty(): bool;
    fn isBorrowed(): bool;
    fn isOwned(): bool;
    fn byteAt(index: usize): u8?;
    fn slice(start: usize, end: usize): string;
    fn cloneStr(): CowRcStr;
    fn eqStr(other: string): bool;
    fn equals(other: CowRcStr): bool;
    fn eqIgnoreAsciiCase(other: string): bool;
    fn startsWith(prefix: string): bool;
    fn startsWithIgnoreAsciiCase(prefix: string): bool;
    fn endsWith(suffix: string): bool;
    fn stripPrefix(prefix: string): string?;
    fn stripSuffix(suffix: string): string?;
    fn cmpStr(other: string): CssOrdering;
    fn cmp(other: CowRcStr): CssOrdering;
    fn hash64(): u64;
    fn hash64IgnoreAsciiCase(): u64;
}

export fn asciiLowerByte(b: u8): u8;
export fn asciiUpperByte(b: u8): u8;
export fn isAsciiUppercase(b: u8): bool;
export fn isAsciiLowercase(b: u8): bool;
export fn isAsciiDigit(b: u8): bool;
export fn isAsciiHexDigit(b: u8): bool;
export fn isAsciiByte(b: u8): bool;
export fn strEq(a: string, b: string): bool;
export fn strEqIgnoreAsciiCase(a: string, b: string): bool;
export fn strStartsWith(s: string, prefix: string): bool;
export fn bytesStartsWith(bytes: &[]u8, prefix: &[]u8): bool;
export fn bytesEqIgnoreAsciiCase(a: &[]u8, b: &[]u8): bool;
export class CssBuffer {
    bytes: []u8,
    fn new(): CssBuffer;
    fn withCapacity(cap: usize): CssBuffer;
    fn writeStr(_: auto, s: string): bool;
    fn writeByte(_: auto, b: u8): bool;
    fn writeChar(_: auto, cp: u32): bool;
    fn asStr(): string;
    fn len(): usize;
    fn isEmpty(): bool;
    fn clear(_: auto);
}

export fn pushUtf8CodePoint(out: &mut []u8, cp: u32);
export fn decodeUtf8CharAt(s: string, pos: usize): [u32, usize];
export fn codePointLenUtf16(cp: u32): usize;
export fn isValidUnicodeScalar(cp: u32): bool;
import { asciiLowerByte, bytesEqIgnoreAsciiCase, bytesStartsWith } from "./cow_rc_str.cp";
export enum CssEncoding {
    Utf8 = 0,
    Utf16Be = 1,
    Utf16Le = 2,
    Windows1252 = 3,
    Iso8859_2 = 4,
    Iso8859_15 = 5,
    ShiftJis = 6,
    EucJp = 7,
    Gb18030 = 8,
    Big5 = 9,
    EucKr = 10,
    Koi8R = 11,
    Windows1251 = 12
}

export trait EncodingSupport {
    fn fromLabel(ascii_label: &[]u8): CssEncoding?;
    fn utf8(): CssEncoding;
    fn isUtf16BeOrLe(encoding: CssEncoding): bool;
}

export trait FromBytes {
    fn detectEncoding(css_bytes: &[]u8, protocol_encoding_label: (&[]u8)?, environment_encoding: CssEncoding?): CssEncoding;
    fn bomLength(css_bytes: &[]u8): usize;
}

export class DefaultEncodingSupport {
    sniff_bom: bool,
    fn new(): DefaultEncodingSupport;
}

export fn trimAsciiWhitespaceBytes(label: &[]u8): &[]u8;
export fn isEncodingWhitespace(b: u8): bool;
export fn lookupEncodingLabel(raw_label: &[]u8): CssEncoding?;
export fn detectBomEncoding(css_bytes: &[]u8): CssEncoding?;
export fn stripUtf8Bom(css_bytes: &[]u8): &[]u8;
export fn parseCharsetRuleLabel(css_bytes: &[]u8): (&[]u8)?;
export fn stylesheet_encoding(css: &[]u8, protocol_encoding_label: (&[]u8)?, environment_encoding: CssEncoding?): CssEncoding;
export fn stylesheetEncoding(css: &[]u8, protocol_encoding_label: (&[]u8)?, environment_encoding: CssEncoding?): CssEncoding;
import { Vec } from "cap:collections";
import { CowRcStr, asciiLowerByte, codePointLenUtf16, decodeUtf8CharAt, isAsciiByte, isAsciiDigit, isValidUnicodeScalar, pushUtf8CodePoint, strEq, strEqIgnoreAsciiCase, strStartsWith } from "./cow_rc_str.cp";
export class SourcePosition {
    offset: usize,
    fn new(offset: usize): SourcePosition;
    fn byteIndex(): usize;
}

export class SourceLocation {
    line: u32,
    column: u32,
    fn new(line: u32, column: u32): SourceLocation;
    fn defaultLoc(): SourceLocation;
}

export enum BlockType {
    Parenthesis = 0,
    SquareBracket = 1,
    CurlyBracket = 2
}

export class ParserState {
    position_offset: usize,
    current_line_start_position: usize,
    current_line_number: u32,
    at_start_of: BlockType?,
    fn position(): SourcePosition;
    fn sourceLocation(): SourceLocation;
}

export enum TokenKind {
    Ident = 0,
    AtKeyword = 1,
    Hash = 2,
    IDHash = 3,
    QuotedString = 4,
    UnquotedUrl = 5,
    Delim = 6,
    Number = 7,
    Percentage = 8,
    Dimension = 9,
    WhiteSpace = 10,
    Comment = 11,
    Colon = 12,
    Semicolon = 13,
    Comma = 14,
    IncludeMatch = 15,
    DashMatch = 16,
    PrefixMatch = 17,
    SuffixMatch = 18,
    SubstringMatch = 19,
    CDO = 20,
    CDC = 21,
    Function = 22,
    ParenthesisBlock = 23,
    SquareBracketBlock = 24,
    CurlyBracketBlock = 25,
    BadUrl = 26,
    BadString = 27,
    CloseParenthesis = 28,
    CloseSquareBracket = 29,
    CloseCurlyBracket = 30
}

export class Token {
    kind: TokenKind,
    text: CowRcStr,
    delim: u32,
    has_sign: bool,
    value: f32,
    int_value: i32?,
    fn ident(v: CowRcStr): Token;
    fn atKeyword(v: CowRcStr): Token;
    fn hash(v: CowRcStr): Token;
    fn idHash(v: CowRcStr): Token;
    fn quotedString(v: CowRcStr): Token;
    fn unquotedUrl(v: CowRcStr): Token;
    fn delimToken(ch: u32): Token;
    fn number(has_sign: bool, value: f32, int_value: i32?): Token;
    fn percentage(has_sign: bool, unit_value: f32, int_value: i32?): Token;
    fn dimension(has_sign: bool, value: f32, int_value: i32?, unit: CowRcStr): Token;
    fn whiteSpace(content: string): Token;
    fn comment(content: string): Token;
    fn function(name: CowRcStr): Token;
    fn badUrl(contents: CowRcStr): Token;
    fn badString(value: CowRcStr): Token;
    fn simple(kind: TokenKind): Token;
    fn isParseError(): bool;
    fn openingBlockType(): BlockType?;
    fn closingBlockType(): BlockType?;
    fn cloneToken(): Token;
    fn equals(other: Token): bool;
}

export enum SeenStatusKind {
    DontCare = 0,
    LookingForThem = 1,
    SeenAtLeastOne = 2
}

export class Tokenizer {
    input: string,
    position_offset: usize,
    current_line_start_position: usize,
    current_line_number: u32,
    seen_status: SeenStatusKind,
    watched_fns: &[]string,
    source_map_url: string?,
    source_url: string?,
    fn new(input: string): Tokenizer;
    fn lookForArbitrarySubstitutionFunctions(_: auto, fns: &[]string);
    fn seenArbitrarySubstitutionFunctions(_: auto): bool;
    fn seeFunction(_: auto, name: string);
    fn next(_: auto): Token?;
    fn position(): SourcePosition;
    fn currentSourceLocation(): SourceLocation;
    fn currentSourceMapUrl(): string?;
    fn currentSourceUrl(): string?;
    fn state(): ParserState;
    fn reset(_: auto, st: ParserState);
    fn sliceFrom(start_pos: SourcePosition): string;
    fn slice(start_pos: SourcePosition, end_pos: SourcePosition): string;
    fn currentSourceLine(): string;
    fn nextByte(): u8?;
    fn isEof(): bool;
    fn hasAtLeast(n: usize): bool;
    fn advance(_: auto, n: usize);
    fn nextByteUnchecked(): u8;
    fn byteAt(offset: usize): u8;
    fn consume4ByteIntro(_: auto);
    fn consumeContinuationByte(_: auto);
    fn consumeKnownByte(_: auto, byte: u8);
    fn nextChar(): u32;
    fn consumeNewline(_: auto);
    fn hasNewlineAt(offset: usize): bool;
    fn consumeChar(_: auto): u32;
    fn startsWith(needle: string): bool;
    fn skipWhitespace(_: auto);
    fn skipCdcAndCdo(_: auto);
}

export fn nextToken(tokenizer: &mut Tokenizer): Token?;
export fn consumeWhitespace(tokenizer: &mut Tokenizer, newline: bool): Token;
export fn extractDirectiveUrl(contents: string, prefix_len: usize): string;
export fn checkForSourceMap(tokenizer: &mut Tokenizer, contents: string);
export fn consumeComment(tokenizer: &mut Tokenizer): string;
export fn consumeString(tokenizer: &mut Tokenizer, single_quote: bool): Token;
export fn isIdentStart(tokenizer: Tokenizer): bool;
export fn consumeIdentLike(tokenizer: &mut Tokenizer): Token;
export fn consumeName(tokenizer: &mut Tokenizer): CowRcStr;
export fn byteToHexDigit(b: u8): u32?;
export fn byteToDecimalDigit(b: u8): u32?;
export fn pow10F64(exp: f64): f64;
export fn consumeNumeric(tokenizer: &mut Tokenizer): Token;
export fn consumeUnquotedUrl(tokenizer: &mut Tokenizer): Token?;
export fn isBadUrlByte(b: u8): bool;
export fn consumeUnquotedUrlInternal(tokenizer: &mut Tokenizer): Token;
export fn consumeUrlEnd(tokenizer: &mut Tokenizer, start_pos: SourcePosition, url_str: CowRcStr): Token;
export fn consumeBadUrl(tokenizer: &mut Tokenizer, start_pos: SourcePosition): Token;
export fn consumeHexDigits(tokenizer: &mut Tokenizer): [u32, u32];
export fn consumeEscapeAndWrite(tokenizer: &mut Tokenizer, out: &mut []u8);
export fn consumeEscape(tokenizer: &mut Tokenizer): u32;
import { CowRcStr, CssBuffer, isAsciiByte, strEq, strStartsWith } from "./cow_rc_str.cp";
import { Token, TokenKind } from "./tokenizer.cp";
export trait ToCss {
    fn toCss(dest: &mut CssBuffer): bool;
    fn toCssString(): string;
}

export fn hexEscape(ascii_byte: u8, dest: &mut CssBuffer): bool;
export fn charEscape(ascii_byte: u8, dest: &mut CssBuffer): bool;
export fn writeUintU64(val: u64, dest: &mut CssBuffer): bool;
export fn writeIntI64(val: i64, dest: &mut CssBuffer): bool;
export class FloatNotation {
    decimal_point: bool,
    scientific: bool,
}

export fn writeFloatF64WithNotation(val: f64, dest: &mut CssBuffer): FloatNotation;
export fn writeFloatF32WithNotation(val: f32, dest: &mut CssBuffer): FloatNotation;
export fn isSignNegativeF32(val: f32): bool;
export fn isSignPositiveF32(val: f32): bool;
export fn writeNumeric(value: f32, int_value: i32?, has_sign: bool, dest: &mut CssBuffer): bool;
export fn intI8ToCss(val: i8, dest: &mut CssBuffer): bool;
export fn intU8ToCss(val: u8, dest: &mut CssBuffer): bool;
export fn intI16ToCss(val: i16, dest: &mut CssBuffer): bool;
export fn intU16ToCss(val: u16, dest: &mut CssBuffer): bool;
export fn intI32ToCss(val: i32, dest: &mut CssBuffer): bool;
export fn intU32ToCss(val: u32, dest: &mut CssBuffer): bool;
export fn intI64ToCss(val: i64, dest: &mut CssBuffer): bool;
export fn intU64ToCss(val: u64, dest: &mut CssBuffer): bool;
export fn floatF32ToCss(val: f32, dest: &mut CssBuffer): bool;
export fn floatF64ToCss(val: f64, dest: &mut CssBuffer): bool;
export fn serialize_identifier(value: string, dest: &mut CssBuffer): bool;
export fn serializeIdentifier(value_in: string, dest: &mut CssBuffer): bool;
export fn serialize_name(value: string, dest: &mut CssBuffer): bool;
export fn serializeName(value: string, dest: &mut CssBuffer): bool;
export fn serializeUnquotedUrl(value: string, dest: &mut CssBuffer): bool;
export class CssStringWriter {
    inner: &mut CssBuffer,
    fn new(inner: &mut CssBuffer): CssStringWriter;
    fn writeStr(_: auto, s: string): bool;
}

export fn serialize_string(value: string, dest: &mut CssBuffer): bool;
export fn serializeString(value: string, dest: &mut CssBuffer): bool;
export enum TokenSerializationType {
    Nothing = 0,
    WhiteSpace = 1,
    AtKeywordOrHash = 2,
    Number = 3,
    Dimension = 4,
    Percentage = 5,
    UrlOrBadUrl = 6,
    Function = 7,
    Ident = 8,
    CDC = 9,
    DashMatch = 10,
    SubstringMatch = 11,
    OpenParen = 12,
    DelimHash = 13,
    DelimAt = 14,
    DelimDotOrPlus = 15,
    DelimMinus = 16,
    DelimQuestion = 17,
    DelimAssorted = 18,
    DelimEquals = 19,
    DelimBar = 20,
    DelimSlash = 21,
    DelimAsterisk = 22,
    DelimPercent = 23,
    Other = 24
}

export fn tokenSerializationType(token: Token): TokenSerializationType;
import { Vec } from "cap:collections";
import { CowRcStr, CssBuffer, strEqIgnoreAsciiCase } from "./cow_rc_str.cp";
import { BlockType, ParserState, SourceLocation, SourcePosition, Token, TokenKind, Tokenizer } from "./tokenizer.cp";
import { ToCss } from "./serializer.cp";
export enum ParseUntilErrorBehavior {
    Consume = 0,
    Stop = 1
}

export enum BasicParseErrorKindTag {
    UnexpectedToken = 0,
    EndOfInput = 1,
    AtRuleInvalid = 2,
    AtRuleBodyInvalid = 3,
    QualifiedRuleInvalid = 4
}

export class BasicParseErrorKind {
    tag: BasicParseErrorKindTag,
    token: Token,
    at_rule_name: CowRcStr,
    fn unexpectedToken(tok: Token): BasicParseErrorKind;
    fn endOfInput(): BasicParseErrorKind;
    fn atRuleInvalid(name: CowRcStr): BasicParseErrorKind;
    fn atRuleBodyInvalid(): BasicParseErrorKind;
    fn qualifiedRuleInvalid(): BasicParseErrorKind;
    fn formatTo(dest: &mut CssBuffer): bool;
    fn cloneKind(): BasicParseErrorKind;
}

export class BasicParseError {
    kind: BasicParseErrorKind,
    location: SourceLocation,
    fn new(kind: BasicParseErrorKind, location: SourceLocation): BasicParseError;
    fn unexpectedToken(tok: Token, location: SourceLocation): BasicParseError;
    fn endOfInput(location: SourceLocation): BasicParseError;
    fn formatTo(dest: &mut CssBuffer): bool;
    fn cloneErr(): BasicParseError;
}

export enum ParseErrorKindTag {
    Basic = 0,
    Custom = 1
}

export class ParseErrorKind {
    tag: ParseErrorKindTag,
    basic: BasicParseErrorKind,
    custom_code: i32,
    custom_msg: string,
    fn fromBasic(basic: BasicParseErrorKind): ParseErrorKind;
    fn fromCustom(code: i32, msg: string): ParseErrorKind;
    fn formatTo(dest: &mut CssBuffer): bool;
}

export class ParseError {
    kind: ParseErrorKind,
    location: SourceLocation,
    fn fromBasic(err: BasicParseError): ParseError;
    fn fromBasicKind(kind: BasicParseErrorKind, location: SourceLocation): ParseError;
    fn custom(code: i32, msg: string, location: SourceLocation): ParseError;
    fn basic(): BasicParseError?;
    fn isBasic(): bool;
    fn isCustom(): bool;
    fn formatTo(dest: &mut CssBuffer): bool;
}

export fn locNewBasicUnexpectedTokenError(loc: SourceLocation, token: Token): BasicParseError;
export fn locNewBasicError(loc: SourceLocation, kind: BasicParseErrorKind): BasicParseError;
export fn locNewUnexpectedTokenError(loc: SourceLocation, token: Token): ParseError;
export fn locNewError(loc: SourceLocation, kind: BasicParseErrorKind): ParseError;
export fn locNewCustomError(loc: SourceLocation, code: i32, msg: string): ParseError;
export class Delimiters {
    bits: u8,
    fn none(): Delimiters;
    fn bitor(other: Delimiters): Delimiters;
    fn contains(other: Delimiters): bool;
    fn fromByte(byte: u8?): Delimiters;
}

export fn buildDelimByteTable(): [256]Delimiters;
export class Delimiter {
    fn none(): Delimiters;
    fn curlyBracketBlock(): Delimiters;
    fn semicolon(): Delimiters;
    fn bang(): Delimiters;
    fn comma(): Delimiters;
}

export class TokenResult {
    is_ok: bool,
    ok_val: Token,
    err_val: BasicParseError,
    fn ok(tok: Token): TokenResult;
    fn err(e: BasicParseError): TokenResult;
}

export class UnitResult {
    is_ok: bool,
    err_val: BasicParseError,
    fn ok(): UnitResult;
    fn err(e: BasicParseError): UnitResult;
}

export class StrResult {
    is_ok: bool,
    ok_val: string,
    err_val: BasicParseError,
    fn ok(s: string): StrResult;
    fn err(e: BasicParseError): StrResult;
}

export class CowStrResult {
    is_ok: bool,
    ok_val: CowRcStr,
    err_val: BasicParseError,
    fn ok(s: CowRcStr): CowStrResult;
    fn err(e: BasicParseError): CowStrResult;
}

export class F32Result {
    is_ok: bool,
    ok_val: f32,
    err_val: BasicParseError,
    fn ok(v: f32): F32Result;
    fn err(e: BasicParseError): F32Result;
}

export class I32Result {
    is_ok: bool,
    ok_val: i32,
    err_val: BasicParseError,
    fn ok(v: i32): I32Result;
    fn err(e: BasicParseError): I32Result;
}

export class CachedToken {
    token: Token,
    start_position: SourcePosition,
    end_state: ParserState,
}

export class ParserInput {
    tokenizer: Tokenizer,
    has_cached_token: bool,
    cached_token: CachedToken,
    fn new(input: string): ParserInput;
}

export class Parser {
    input: &mut ParserInput,
    at_start_of: BlockType?,
    stop_before: Delimiters,
    fn new(input: &mut ParserInput): Parser;
    fn currentLine(): string;
    fn isExhausted(_: auto): bool;
    fn expectExhausted(_: auto): UnitResult;
    fn position(): SourcePosition;
    fn currentSourceLocation(): SourceLocation;
    fn currentSourceMapUrl(): string?;
    fn currentSourceUrl(): string?;
    fn newBasicError(kind: BasicParseErrorKind): BasicParseError;
    fn newError(kind: BasicParseErrorKind): ParseError;
    fn newCustomError(code: i32, msg: string): ParseError;
    fn newBasicUnexpectedTokenError(token: Token): BasicParseError;
    fn newUnexpectedTokenError(token: Token): ParseError;
    fn newErrorForNextToken(_: auto): ParseError;
    fn state(): ParserState;
    fn skipWhitespace(_: auto);
    fn skipCdcAndCdo(_: auto);
    fn nextByte(): u8?;
    fn reset(_: auto, st: ParserState);
    fn lookForArbitrarySubstitutionFunctions(_: auto, fns: &[]string);
    fn seenArbitrarySubstitutionFunctions(_: auto): bool;
    fn slice(start_pos: SourcePosition, end_pos: SourcePosition): string;
    fn sliceFrom(start_pos: SourcePosition): string;
    fn next(_: auto): TokenResult;
    fn nextIncludingWhitespace(_: auto): TokenResult;
    fn nextIncludingWhitespaceAndComments(_: auto): TokenResult;
    fn enterNestedBlock(_: auto): Parser?;
    fn enterDelimited(_: auto, delimiters: Delimiters): Parser;
    fn finishDelimited(_: auto, delimiters: Delimiters, sub_at_start_of: BlockType?);
    fn consumeDelimiterAfter(_: auto, delimiters: Delimiters);
    fn expectWhitespace(_: auto): StrResult;
    fn expectIdent(_: auto): CowStrResult;
    fn expectIdentCloned(_: auto): CowStrResult;
    fn expectIdentMatching(_: auto, expected_value: string): UnitResult;
    fn expectString(_: auto): CowStrResult;
    fn expectStringCloned(_: auto): CowStrResult;
    fn expectIdentOrString(_: auto): CowStrResult;
    fn expectUrl(_: auto): CowStrResult;
    fn expectUrlOrString(_: auto): CowStrResult;
    fn expectNumber(_: auto): F32Result;
    fn expectInteger(_: auto): I32Result;
    fn expectPercentage(_: auto): F32Result;
    fn expectColon(_: auto): UnitResult;
    fn expectSemicolon(_: auto): UnitResult;
    fn expectComma(_: auto): UnitResult;
    fn expectDelim(_: auto, expected_value: u32): UnitResult;
    fn expectCurlyBracketBlock(_: auto): UnitResult;
    fn expectSquareBracketBlock(_: auto): UnitResult;
    fn expectParenthesisBlock(_: auto): UnitResult;
    fn expectFunction(_: auto): CowStrResult;
    fn expectFunctionMatching(_: auto, expected_name: string): UnitResult;
    fn expectNoErrorToken(_: auto): UnitResult;
}

export fn consumeUntilEndOfBlock(block_type: BlockType, tokenizer: &mut Tokenizer);
import { Vec } from "cap:collections";
import { CowRcStr, CssBuffer, strStartsWith } from "./cow_rc_str.cp";
import { BlockType, ParserState, SourceLocation, Token, TokenKind } from "./tokenizer.cp";
import { BasicParseError, BasicParseErrorKind, DELIM_CURLY_BRACKET_BLOCK, DELIM_SEMICOLON, Delimiters, ParseError, ParseUntilErrorBehavior, Parser, UnitResult, consumeUntilEndOfBlock, locNewError, locNewUnexpectedTokenError } from "./parser.cp";
export fn parse_important(input: &mut Parser): UnitResult;
export fn parseImportant(input: &mut Parser): UnitResult;
export class CssDeclaration {
    name: CowRcStr,
    value: string,
    important: bool,
    location: SourceLocation,
}

export class RulePrelude {
    name: CowRcStr,
    prelude_slice: string,
    location: SourceLocation,
}

export enum CssRuleItemKind {
    Declaration = 0,
    AtRule = 1,
    QualifiedRule = 2
}

export class CssRuleItem {
    kind: CssRuleItemKind,
    name: CowRcStr,
    prelude_or_value: string,
    block_slice: string,
    has_block: bool,
    important: bool,
    location: SourceLocation,
    fn declaration(decl: CssDeclaration): CssRuleItem;
    fn atRule(name: CowRcStr, prelude_slice: string, block_slice: string, has_block: bool, location: SourceLocation): CssRuleItem;
    fn qualifiedRule(prelude_slice: string, block_slice: string, location: SourceLocation): CssRuleItem;
}

export class RuleItemResult {
    is_ok: bool,
    ok_val: CssRuleItem,
    err_val: ParseError,
    err_slice: string,
    fn ok(item: CssRuleItem): RuleItemResult;
    fn err(e: ParseError, slice: string): RuleItemResult;
}

export class PreludeResult {
    is_ok: bool,
    ok_val: RulePrelude,
    err_val: ParseError,
    fn ok(p: RulePrelude): PreludeResult;
    fn err(e: ParseError): PreludeResult;
}

export trait DeclarationParser {
    fn parseValue(_: auto, name: CowRcStr, input: &mut Parser, declaration_start: ParserState): RuleItemResult;
}

export trait AtRuleParser {
    fn parsePrelude(_: auto, name: CowRcStr, input: &mut Parser): PreludeResult;
    fn ruleWithoutBlock(_: auto, prelude: RulePrelude, start: ParserState): CssRuleItem?;
    fn parseBlock(_: auto, prelude: RulePrelude, start: ParserState, input: &mut Parser): RuleItemResult;
}

export trait QualifiedRuleParser {
    fn parseQualifiedPrelude(_: auto, input: &mut Parser): PreludeResult;
    fn parseQualifiedBlock(_: auto, prelude: RulePrelude, start: ParserState, input: &mut Parser): RuleItemResult;
}

export trait RuleBodyItemParser {
    fn parseDeclarations(): bool;
    fn parseQualified(): bool;
}

export class RawCssParser {
    allow_declarations: bool,
    allow_qualified: bool,
    allow_at_rules: bool,
    fn new(): RawCssParser;
    fn declarationsOnly(): RawCssParser;
    fn stylesheetRules(): RawCssParser;
}

export fn consumeAllRemainingSlice(input: &mut Parser): string;
export fn trimAsciiSpaces(s: string): string;
export class RuleBodyParser {
    input: &mut Parser,
    parser: &mut RawCssParser,
    fn new(input: &mut Parser, parser: &mut RawCssParser): RuleBodyParser;
    fn next(_: auto): RuleItemResult?;
}

export class StyleSheetParser {
    input: &mut Parser,
    parser: &mut RawCssParser,
    any_rule_so_far: bool,
    fn new(input: &mut Parser, parser: &mut RawCssParser): StyleSheetParser;
    fn next(_: auto): RuleItemResult?;
}

export fn parse_one_declaration(input: &mut Parser, parser: &mut RawCssParser): RuleItemResult;
export fn parseOneDeclaration(input: &mut Parser, parser: &mut RawCssParser): RuleItemResult;
export fn parse_one_rule(input: &mut Parser, parser: &mut RawCssParser): RuleItemResult;
export fn parseOneRule(input: &mut Parser, parser: &mut RawCssParser): RuleItemResult;
export fn parseAtRule(start: ParserState, name: CowRcStr, input: &mut Parser, parser: &mut RawCssParser): RuleItemResult;
export fn looksLikeACustomProperty(input: &mut Parser): bool;
export fn parseQualifiedRule(start: ParserState, input: &mut Parser, parser: &mut RawCssParser, nested: bool): RuleItemResult;
import { CowRcStr, CssBuffer, asciiLowerByte, isAsciiDigit, strEqIgnoreAsciiCase } from "./cow_rc_str.cp";
import { SourceLocation, Token, TokenKind } from "./tokenizer.cp";
import { BasicParseError, Parser, ParserInput } from "./parser.cp";
import { ToCss, writeIntI64 } from "./serializer.cp";
export class NthValue {
    a: i32,
    b: i32,
    fn new(a: i32, b: i32): NthValue;
    fn matchesIndex(index: i32): bool;
}

export class NthResult {
    is_ok: bool,
    ok_val: NthValue,
    err_val: BasicParseError,
    fn ok(a: i32, b: i32): NthResult;
    fn err(e: BasicParseError): NthResult;
}

export fn parse_nth(input: &mut Parser): NthResult;
export fn parseNth(input: &mut Parser): NthResult;
export fn parseB(input: &mut Parser, a: i32): NthResult;
export fn parseSignlessB(input: &mut Parser, a: i32, b_sign: i32): NthResult;
export fn parseNDashDigits(s: string): i32?;
export fn parseNumberSaturate(s: string): i32?;
import { CowRcStr, CssBuffer } from "./cow_rc_str.cp";
import { SourceLocation, Token, TokenKind, byteToHexDigit } from "./tokenizer.cp";
import { BasicParseError, Parser, UnitResult } from "./parser.cp";
import { ToCss } from "./serializer.cp";
export class UnicodeRange {
    start: u32,
    end: u32,
    fn new(start: u32, end: u32): UnicodeRange;
    fn contains(cp: u32): bool;
    fn isSingleCodePoint(): bool;
    fn len(): u32;
    fn parse(input: &mut Parser): UnicodeRangeResult;
}

export class UnicodeRangeResult {
    is_ok: bool,
    ok_val: UnicodeRange,
    err_val: BasicParseError,
    fn ok(range: UnicodeRange): UnicodeRangeResult;
    fn err(e: BasicParseError): UnicodeRangeResult;
}

export fn parseUnicodeRangeTokens(input: &mut Parser): UnitResult;
export fn parseQuestionMarks(input: &mut Parser);
export fn parseConcatenatedUnicodeRange(text: string): UnicodeRange?;
export fn writeUpperHexU32(val: u32, dest: &mut CssBuffer): bool;
import { CssBuffer, strEqIgnoreAsciiCase } from "./cow_rc_str.cp";
import { SourceLocation, Token } from "./tokenizer.cp";
import { BasicParseError, Parser, locNewBasicUnexpectedTokenError } from "./parser.cp";
import { ToCss, floatF32ToCss } from "./serializer.cp";
export class RgbColor {
    r: u8,
    g: u8,
    b: u8,
}

export class RgbaColor {
    r: u8,
    g: u8,
    b: u8,
    alpha: f32,
}

export class NamedColorEntry {
    name: string,
    rgb: RgbColor,
}

export fn clamp_unit_f32(val: f32): u8;
export fn clamp_floor_256_f32(val: f32): u8;
export fn serialize_color_alpha(dest: &mut CssBuffer, alpha_opt: f32?, legacy_syntax: bool): bool;
export enum PredefinedColorSpace {
    Srgb = 0,
    SrgbLinear = 1,
    DisplayP3 = 2,
    DisplayP3Linear = 3,
    A98Rgb = 4,
    ProphotoRgb = 5,
    Rec2020 = 6,
    XyzD50 = 7,
    XyzD65 = 8
}

export class ColorSpaceResult {
    is_ok: bool,
    ok_val: PredefinedColorSpace,
    err_val: BasicParseError,
    fn ok(cs: PredefinedColorSpace): ColorSpaceResult;
    fn err(e: BasicParseError): ColorSpaceResult;
}

export fn fromHex(c: u8): u8?;
export fn parse_hash_color(value: &[]u8): RgbaColor?;
export fn parse_named_color(ident: string): RgbColor?;
export fn all_named_colors(): &[]NamedColorEntry;
import { Vec } from "cap:collections";
import { CowRcStr, CssBuffer, asciiLowerByte, isAsciiUppercase, strEq, strEqIgnoreAsciiCase } from "./cow_rc_str.cp";
import { ParserState, SourceLocation, SourcePosition, Token, TokenKind, Tokenizer } from "./tokenizer.cp";
import { BasicParseError, ParseError, Parser, ParserInput, TokenResult, locNewBasicUnexpectedTokenError } from "./parser.cp";
import { ToCss, floatF32ToCss, floatF64ToCss, intI16ToCss, intI32ToCss, intI64ToCss, intI8ToCss, intU16ToCss, intU32ToCss, intU64ToCss, intU8ToCss } from "./serializer.cp";
export fn _cssparser_internal_create_uninit_array(): [64]u8;
export fn _cssparser_internal_to_lowercase(buffer: []u8, input: string): string?;
export fn matchIgnoreAsciiCase(input: string, patterns: &[]string): usize?;
export fn maxKeywordLen(patterns: &[]string): usize;
export class AsciiKeywordEntry {
    key: string,
    value: i32,
}

export class AsciiCaseInsensitiveMap {
    items: &[]AsciiKeywordEntry,
    max_key_len: usize,
    fn new(items: &[]AsciiKeywordEntry): AsciiCaseInsensitiveMap;
    fn get(input: string): i32?;
    fn containsKey(input: string): bool;
    fn entries(): &[]AsciiKeywordEntry;
    fn len(): usize;
}

export enum CssByteClass {
    OtherAscii = 0,
    SpaceOrTab = 1,
    Newline = 2,
    Digit = 3,
    IdentLetter = 4,
    Nul = 5,
    Utf8Continuation = 6,
    Utf8Lead2Or3 = 7,
    Utf8Lead4 = 8
}

export fn buildCssByteClassLut(): [256]CssByteClass;
export fn classifyCssByte(b: u8): CssByteClass;
export fn expectTokenKind(parser: &mut Parser, expected_kind: TokenKind): TokenResult;
export fn formatCssInt(val: i64): string;
export fn formatCssUint(val: u64): string;
export fn formatCssF32(val: f32): string;
export fn formatCssF64(val: f64): string;
export class TypeSizeReport {
    type_name: string,
    actual_size: usize,
    max_budget: usize,
    within_budget: bool,
}

export fn checkSizeOf(type_name: string, actual_size: usize, expected_min: usize, expected_max: usize): TypeSizeReport;
export fn cssparserTargetPlatform(): string;
export fn cssparserTargetPlatform(): string;
export fn cssparserTargetPlatform(): string;
export fn verifyCssparserTypeSizes(): bool;
export enum CssJsonKind {
    Null = 0,
    Bool = 1,
    Number = 2,
    String = 3,
    Array = 4
}

export class CssJsonValue {
    kind: CssJsonKind,
    bool_val: bool,
    num_val: f64,
    str_val: string,
    arr_val: []CssJsonValue,
    fn jsonNull(): CssJsonValue;
    fn jsonBool(b: bool): CssJsonValue;
    fn jsonNumber(n: f64): CssJsonValue;
    fn jsonString(s: string): CssJsonValue;
    fn jArrayEmpty(): CssJsonValue;
    fn jArray2(a: CssJsonValue, b: CssJsonValue): CssJsonValue;
    fn jArray3(a: CssJsonValue, b: CssJsonValue, c: CssJsonValue): CssJsonValue;
}

export fn almostEqualsJson(a: CssJsonValue, b: CssJsonValue): bool;
export enum UserZoom {
    Zoom = 0,
    Fixed = 1
}

export class CssKeywordVariant {
    keyword: string,
    tag: u32,
}

export fn parseCssKeywordEnum(ident: string, variants: &[]CssKeywordVariant): u32?;
export fn formatCssKeywordEnum(tag: u32, variants: &[]CssKeywordVariant): string?;
