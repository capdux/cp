// Type definitions for CP

export class Span {
    start: usize,
    end: usize,
    line: u32,
    column: u32,
    fn callSite(): Span;
    fn init(start: usize, end: usize, line: u32, column: u32): Span;
    fn join(other: Span): Span;
    fn len(): usize;
    fn eql(other: Span): bool;
    fn format(allocator: std.mem.Allocator): ![]u8;
}

export class SpannedError {
    kind: ErrorKind,
    span: Span,
    message: []u8,
    secondary: std.ArrayList(SecondaryError),
    fn init(allocator: std.mem.Allocator, kind: ErrorKind, span: Span, msg: &[]u8): !SpannedError;
    fn syntax(allocator: std.mem.Allocator, span: Span, msg: &[]u8): !SpannedError;
    fn custom(allocator: std.mem.Allocator, span: Span, msg: &[]u8): !SpannedError;
    fn combine(_: auto, allocator: std.mem.Allocator, other_span: Span, other_msg: &[]u8): !void;
    fn errorCount(): usize;
    fn format(allocator: std.mem.Allocator): ![]u8;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class SecondaryError {
    span: Span,
    message: []u8,
}

export class InternalErrorState {
    last_error: SpannedError?,
    fn empty(): InternalErrorState;
    fn record(_: auto, allocator: std.mem.Allocator, kind: ErrorKind, span: Span, msg: &[]u8): !void;
    fn hasError(): bool;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

import { SerdeTokenStreamError, Span } from "./error.cp";
export class Ident {
    name: []u8,
    is_raw: bool,
    span: Span,
    fn init(allocator: std.mem.Allocator, name: &[]u8, span: Span): !Ident;
    fn asStr(): &[]u8;
    fn clone(allocator: std.mem.Allocator): !Ident;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class Punct {
    ch: u8,
    spacing: Spacing,
    span: Span,
    fn init(ch: u8, spacing: Spacing, span: Span): Punct;
}

export class Literal {
    kind: LiteralKind,
    raw: []u8,
    span: Span,
    fn init(allocator: std.mem.Allocator, kind: LiteralKind, raw: &[]u8, span: Span): !Literal;
    fn clone(allocator: std.mem.Allocator): !Literal;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class Group {
    delimiter: Delimiter,
    stream: TokenStream,
    span: Span,
    fn clone(allocator: std.mem.Allocator): !Group;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class TokenStream {
    trees: std.ArrayList(TokenTree),
    fn empty(): TokenStream;
    fn push(_: auto, allocator: std.mem.Allocator, tree: TokenTree): !void;
    fn len(): usize;
    fn isEmpty(): bool;
    fn clone(allocator: std.mem.Allocator): !TokenStream;
    fn toString(allocator: std.mem.Allocator): ![]u8;
    fn writeToBuffer(allocator: std.mem.Allocator, buf: &mut std.ArrayList(u8)): !void;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn isIdentStart(c: u8): bool;
export fn isIdentContinue(c: u8): bool;
export fn isPunctChar(c: u8): bool;
export class Lexer {
    src: &[]u8,
    pos: usize,
    line: u32,
    col: u32,
    fn init(src: &[]u8): Lexer;
    fn peek(): u8?;
    fn peekAt(offset: usize): u8?;
    fn advance(_: auto): u8?;
    fn skipWhitespaceAndComments(_: auto);
    fn lexStream(_: auto, allocator: std.mem.Allocator, stop_char: u8?): !TokenStream;
    fn lexQuoted(_: auto, allocator: std.mem.Allocator, quote: u8, kind: LiteralKind, start_pos: usize, start_line: u32, start_col: u32): !Literal;
    fn lexRawString(_: auto, allocator: std.mem.Allocator, start_pos: usize, start_line: u32, start_col: u32): !Literal;
    fn lexNumber(_: auto, allocator: std.mem.Allocator, start_pos: usize, start_line: u32, start_col: u32): !Literal;
}

export fn tokenize(allocator: std.mem.Allocator, input: &[]u8): !TokenStream;
import { SerdeTokenStreamError } from "./error.cp";
import { Literal, LiteralKind, TokenStream } from "./token.cp";
export class MapEntry {
    key: []u8,
    value: Value,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class OrderedMap {
    entries: std.ArrayList(MapEntry),
    allow_duplicates: bool,
    fn init(): OrderedMap;
    fn initAllowDuplicates(): OrderedMap;
    fn insert(_: auto, allocator: std.mem.Allocator, key: &[]u8, value: Value): !void;
    fn containsKey(key: &[]u8): bool;
    fn get(_: auto, key: &[]u8): (&Value)?;
    fn getMut(_: auto, key: &[]u8): (&mut Value)?;
    fn len(): usize;
    fn isEmpty(): bool;
    fn keys(allocator: std.mem.Allocator): ![]&[]u8;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn stripNumericSuffixAndUnderscores(allocator: std.mem.Allocator, raw: &[]u8): ![]u8;
export fn decodeIntLiteral(allocator: std.mem.Allocator, raw: &[]u8, negative: bool): !i64;
export fn decodeFloatLiteral(allocator: std.mem.Allocator, raw: &[]u8, negative: bool): !f64;
export fn decodeStringLiteral(allocator: std.mem.Allocator, lit: Literal): ![]u8;
export fn decodeCharLiteral(lit: Literal): !u21;
import { ErrorKind, InternalErrorState, SerdeTokenStreamError, Span } from "./error.cp";
import { Delimiter, Group, Ident, Literal, LiteralKind, Punct, TokenStream, TokenTree, tokenize } from "./token.cp";
import { OrderedMap, Value, decodeCharLiteral, decodeFloatLiteral, decodeIntLiteral, decodeStringLiteral } from "./value.cp";
export class DeserializeOptions {
    allow_duplicate_keys: bool,
    allow_bare_flags: bool,
    require_exhausted: bool,
    default_span: Span,
    fn defaults(): DeserializeOptions;
    fn spanned(sp: Span): DeserializeOptions;
}

export class TokenDe {
    trees: &[]TokenTree,
    pos: usize,
    opts: DeserializeOptions,
    errors: InternalErrorState,
    fn init(stream: &TokenStream, opts: DeserializeOptions): TokenDe;
    fn isAtEnd(): bool;
    fn remaining(): usize;
    fn peek(): TokenTree?;
    fn peekAt(offset: usize): TokenTree?;
    fn next(_: auto): TokenTree?;
    fn currentSpan(): Span;
    fn isPunct(tt: TokenTree, ch: u8): bool;
    fn eatPunct(_: auto, ch: u8): bool;
    fn deserializeMap(_: auto, allocator: std.mem.Allocator): !OrderedMap;
    fn deserializeGroupValue(_: auto, allocator: std.mem.Allocator, group: Group): !Value;
    fn looksLikeMap(): bool;
    fn deserializeSeq(_: auto, allocator: std.mem.Allocator): !std.ArrayList(Value);
    fn deserializeValue(_: auto, allocator: std.mem.Allocator): !Value;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn fromTokenStream(allocator: std.mem.Allocator, stream: &TokenStream): !OrderedMap;
export fn fromTokenStreamSpanned(allocator: std.mem.Allocator, stream: &TokenStream, span: Span): !OrderedMap;
export fn fromStr(allocator: std.mem.Allocator, input: &[]u8): !OrderedMap;
export fn validateSchema(map: &OrderedMap, required: &[]&[]u8, allowed: &[]&[]u8): !void;
import { SerdeTokenStreamError, Span } from "./error.cp";
import { Delimiter, Ident, TokenStream, TokenTree, tokenize } from "./token.cp";
export class TokenStreamWrapper {
    inner: TokenStream,
    fn init(stream: TokenStream): TokenStreamWrapper;
    fn fromStr(allocator: std.mem.Allocator, src: &[]u8): !TokenStreamWrapper;
    fn intoInner(_: auto): TokenStream;
    fn len(): usize;
    fn isEmpty(): bool;
    fn toString(allocator: std.mem.Allocator): ![]u8;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class ParsedPath {
    leading_colon: bool,
    segments: std.ArrayList([]u8),
    span: Span,
    fn parse(allocator: std.mem.Allocator, stream: &TokenStream): !ParsedPath;
    fn format(allocator: std.mem.Allocator): ![]u8;
    fn segmentCount(): usize;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn ParseWrapper(comptime T: type): type;
export fn parsePathWrapper(allocator: std.mem.Allocator, stream: &TokenStream): !ParseWrapper(ParsedPath);
export fn parseSingleIdent(allocator: std.mem.Allocator, stream: &TokenStream): !Ident;
export class WrapperBridge {
    staged_tokens: TokenStream?,
    last_error_msg: ([]u8)?,
    fn init(): WrapperBridge;
    fn stageTokens(_: auto, allocator: std.mem.Allocator, ts: TokenStream);
    fn takeTokens(_: auto): TokenStream?;
    fn setParseError(_: auto, allocator: std.mem.Allocator, msg: &[]u8): !void;
    fn takeParseError(_: auto): ([]u8)?;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

import { SerdeTokenStreamError } from "./error.cp";
import { MapEntry, OrderedMap, Value } from "./value.cp";
export class SeqAccess {
    items: &[]Value,
    index: usize,
    fn init(items: &[]Value): SeqAccess;
    fn nextElement(_: auto): (&Value)?;
    fn sizeHint(): usize;
    fn isEmpty(): bool;
}

export class MapAccess {
    entries: &[]MapEntry,
    index: usize,
    fn init(map: &OrderedMap): MapAccess;
    fn nextEntry(_: auto): (&MapEntry)?;
    fn sizeHint(): usize;
    fn isEmpty(): bool;
}

export class VariantView {
    tag: &[]u8,
    payload: (&Value)?,
    fn isUnit(): bool;
    fn payloadAsStr(): (&[]u8)?;
    fn payloadAsInt(): i64?;
}

export fn extractVariant(val: &Value): !VariantView;
export class StructReader {
    map: &OrderedMap,
    fn init(map: &OrderedMap): StructReader;
    fn findRaw(key: &[]u8): (&Value)?;
    fn getRequiredStr(key: &[]u8): !&[]u8;
    fn getOptionalStr(key: &[]u8): !(&[]u8)?;
    fn getStrOrDefault(key: &[]u8, fallback: &[]u8): !&[]u8;
    fn getRequiredInt(key: &[]u8): !i64;
    fn getOptionalInt(key: &[]u8): !i64?;
    fn getIntOrDefault(key: &[]u8, fallback: i64): !i64;
    fn getRequiredFloat(key: &[]u8): !f64;
    fn getBoolOrDefault(key: &[]u8, fallback: bool): !bool;
    fn getStringList(allocator: std.mem.Allocator, key: &[]u8): ![]&[]u8;
    fn getIntList(allocator: std.mem.Allocator, key: &[]u8): ![]i64;
    fn getSubMap(key: &[]u8): !&OrderedMap;
    fn hasField(key: &[]u8): bool;
    fn fieldCount(): usize;
}

