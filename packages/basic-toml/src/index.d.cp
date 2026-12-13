// Type definitions for CP

export class Span {
    start: usize,
    end: usize,
    fn init(start: usize, end: usize): Span;
    fn empty(): Span;
    fn len(): usize;
    fn isEmpty(): bool;
    fn eq(other: Span): bool;
}

export class LineCol {
    line: usize,
    col: usize,
    valid: bool,
    fn init(line: usize, col: usize): LineCol;
    fn none(): LineCol;
    fn isSome(): bool;
}

export fn computeLineCol(input: &[]u8, pos: usize): LineCol;
export enum TokenErrorKind {
    None,
    InvalidCharInString,
    InvalidEscape,
    InvalidHexEscape,
    InvalidEscapeValue,
    NewlineInString,
    Unexpected,
    UnterminatedString,
    NewlineInTableKey,
    MultilineStringKey,
    Wanted
}

export class TokenError {
    kind: TokenErrorKind,
    at: usize,
    bad_char: u32,
    expected: string,
    found: string,
    fn none(): TokenError;
    fn invalidCharInString(at: usize, ch: u32): TokenError;
    fn invalidEscape(at: usize, ch: u32): TokenError;
    fn invalidHexEscape(at: usize, ch: u32): TokenError;
    fn invalidEscapeValue(at: usize, val: u32): TokenError;
    fn newlineInString(at: usize): TokenError;
    fn unexpected(at: usize, ch: u32): TokenError;
    fn unterminatedString(at: usize): TokenError;
    fn newlineInTableKey(at: usize): TokenError;
    fn multilineStringKey(at: usize): TokenError;
    fn wanted(at: usize, expected: string, found: string): TokenError;
    fn isErr(): bool;
}

export enum DeErrorKind {
    None,
    UnexpectedEof,
    InvalidCharInString,
    InvalidEscape,
    InvalidHexEscape,
    InvalidEscapeValue,
    NewlineInString,
    Unexpected,
    UnterminatedString,
    NewlineInTableKey,
    NumberInvalid,
    Wanted,
    DuplicateTable,
    DuplicateKey,
    RedefineAsArray,
    MultilineStringKey,
    Custom,
    ExpectedTuple,
    ExpectedTupleIndex,
    ExpectedEmptyTable,
    DottedKeyInvalidType,
    UnexpectedKeys,
    UnquotedString,
    CapacityExceeded
}

export enum SerErrorKind {
    None,
    UnsupportedType,
    KeyNotString,
    ValueAfterTable,
    UnsupportedNone,
    BufferOverflow,
    Custom
}

export enum TomlErrorKind {
    None,
    De,
    Ser
}

export class TomlError {
    outer: TomlErrorKind,
    de_kind: DeErrorKind,
    ser_kind: SerErrorKind,
    line_col: LineCol,
    bad_char: u32,
    msg_buf: [128]u8,
    msg_len: usize,
    fn none(): TomlError;
    fn fromDe(kind: DeErrorKind, lc: LineCol, detail: &[]u8): TomlError;
    fn fromSer(kind: SerErrorKind, detail: &[]u8): TomlError;
    fn fromTokenError(input: &[]u8, te: TokenError): TomlError;
    fn isErr(): bool;
    fn lineCol(): LineCol;
    fn message(): &[]u8;
}

export enum TokenKind {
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
    String
}

export class Token {
    kind: TokenKind,
    span: Span,
    multiline: bool,
    has_decoded: bool,
    val_buf: [512]u8,
    val_len: usize,
    fn init(kind: TokenKind, span: Span): Token;
    fn eof(pos: usize): Token;
    fn rawSlice(input: &[]u8): &[]u8;
    fn decodedSlice(input: &[]u8): &[]u8;
    fn describe(): string;
}

export class NextTokenResult {
    token: Token,
    err: TokenError,
    fn ok(tok: Token): NextTokenResult;
    fn fail(err: TokenError): NextTokenResult;
    fn isOk(): bool;
    fn isEof(): bool;
}

export fn isKeylikeByte(b: u8): bool;
export fn isValidBareKey(s: &[]u8): bool;
export class Tokenizer {
    input: &[]u8,
    pos: usize,
    fn init(input: &[]u8): Tokenizer;
    fn current(): usize;
    fn isEof(): bool;
    fn peekByte(): u8;
    fn nextByte(_: auto): u8;
    fn eatByte(_: auto, expected: u8): bool;
    fn next(_: auto): NextTokenResult;
    fn peek(_: auto): NextTokenResult;
    fn eat(_: auto, expected: TokenKind): bool;
    fn eatWhitespace(_: auto);
    fn eatComment(_: auto): bool;
    fn eatNewline(_: auto): bool;
    fn skipTrivia(_: auto);
    fn literalString(_: auto, start: usize): NextTokenResult;
    fn basicString(_: auto, start: usize): NextTokenResult;
}

export enum TomlValueKind {
    String,
    Integer,
    Float,
    Boolean,
    Array,
    Table
}

export class TomlNode {
    kind: TomlValueKind,
    int_val: i64,
    float_val: f64,
    bool_val: bool,
    str_off: usize,
    str_len: usize,
    first_entry: i32,
    last_entry: i32,
    entry_count: usize,
    first_elem: i32,
    last_elem: i32,
    elem_count: usize,
    is_explicit: bool,
    is_inline: bool,
    is_array_of_tables: bool,
    fn empty(kind: TomlValueKind): TomlNode;
}

export class TomlEntry {
    key_off: usize,
    key_len: usize,
    val_node: i32,
    next_entry: i32,
    fn empty(): TomlEntry;
}

export class TomlElem {
    val_node: i32,
    next_elem: i32,
    fn empty(): TomlElem;
}

export fn bytesEqual(a: &[]u8, b: &[]u8): bool;
export class TomlDoc {
    nodes: [512]TomlNode,
    node_count: usize,
    entries: [512]TomlEntry,
    entry_count: usize,
    elems: [512]TomlElem,
    elem_count: usize,
    str_pool: [8192]u8,
    str_len: usize,
    fn init(): TomlDoc;
    fn root(): i32;
    fn internBytes(_: auto, s: &[]u8): i32;
    fn allocNode(_: auto, kind: TomlValueKind): i32;
    fn newString(_: auto, s: &[]u8): i32;
    fn newInt(_: auto, v: i64): i32;
    fn newFloat(_: auto, v: f64): i32;
    fn newBool(_: auto, v: bool): i32;
    fn newArray(_: auto, is_aot: bool): i32;
    fn newTable(_: auto, is_explicit: bool, is_inline: bool): i32;
    fn tableGet(table_node: i32, key: &[]u8): i32;
    fn tableInsert(_: auto, table_node: i32, key: &[]u8, val_node: i32): bool;
    fn arrayPush(_: auto, arr_node: i32, val_node: i32): bool;
    fn arrayLen(arr_node: i32): usize;
    fn arrayGet(arr_node: i32, index: usize): i32;
    fn arrayLast(arr_node: i32): i32;
    fn getPath(path: &[]u8): i32;
    fn asString(node: i32): &[]u8;
    fn asInt(node: i32): i64;
    fn asFloat(node: i32): f64;
    fn asBool(node: i32): bool;
    fn entryKey(entry_idx: i32): &[]u8;
    fn setString(_: auto, table_node: i32, key: &[]u8, val: &[]u8): bool;
    fn setInt(_: auto, table_node: i32, key: &[]u8, val: i64): bool;
    fn setFloat(_: auto, table_node: i32, key: &[]u8, val: f64): bool;
    fn setBool(_: auto, table_node: i32, key: &[]u8, val: bool): bool;
    fn addTable(_: auto, table_node: i32, key: &[]u8): i32;
    fn addArray(_: auto, table_node: i32, key: &[]u8): i32;
}

export class ParseResult {
    doc: TomlDoc,
    err: TomlError,
    fn ok(doc: TomlDoc): ParseResult;
    fn fail(err: TomlError): ParseResult;
    fn isOk(): bool;
    fn isErr(): bool;
}

export fn parseTomlNumber(raw: &[]u8): ParsedNum;
export class Deserializer {
    input: &[]u8,
    tokens: Tokenizer,
    doc: TomlDoc,
    err: TomlError,
    current_table: i32,
    fn init(input: &[]u8): Deserializer;
    fn setDeErr(_: auto, kind: DeErrorKind, at: usize, detail: &[]u8);
    fn parse(_: auto): bool;
    fn parseDottedKey(_: auto, path: &mut KeyPath): bool;
    fn parseTableHeader(_: auto): bool;
    fn parseKeyVal(_: auto, target_table: i32): bool;
    fn parseValue(_: auto): i32;
    fn parseNumberOrBool(_: auto, start: usize): i32;
    fn parseArray(_: auto): i32;
    fn parseInlineTable(_: auto): i32;
}

export fn fromStr(s: string): ParseResult;
export fn fromSlice(bytes: &[]u8): ParseResult;
export class SerializeResult {
    buf: [8192]u8,
    len: usize,
    err: TomlError,
    fn init(): SerializeResult;
    fn fail(err: TomlError): SerializeResult;
    fn isOk(): bool;
    fn isErr(): bool;
    fn asSlice(): &[]u8;
}

export class Serializer {
    out: SerializeResult,
    fn init(): Serializer;
    fn pushByte(_: auto, b: u8): bool;
    fn pushBytes(_: auto, s: &[]u8): bool;
    fn pushHexDigit(_: auto, nibble: u8): bool;
    fn writeKey(_: auto, key: &[]u8): bool;
    fn writeString(_: auto, s: &[]u8): bool;
    fn writeInt(_: auto, v: i64): bool;
    fn writeFloat(_: auto, v: f64): bool;
    fn writeBool(_: auto, v: bool): bool;
    fn writeValue(_: auto, doc: TomlDoc, node: i32): bool;
    fn writeArray(_: auto, doc: TomlDoc, arr_node: i32): bool;
    fn writeInlineTable(_: auto, doc: TomlDoc, tbl_node: i32): bool;
    fn buildChildPrefix(prefix: HeaderPrefix, key: &[]u8): HeaderPrefix;
    fn isSectionEntry(doc: TomlDoc, val_node: i32): bool;
    fn writeTable(_: auto, doc: TomlDoc, tbl_node: i32, prefix: HeaderPrefix): bool;
}

export fn toString(doc: TomlDoc): SerializeResult;
