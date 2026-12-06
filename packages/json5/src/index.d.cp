// Type definitions for CP

export enum ErrorCode {
    EofParsingArray = 0,
    EofParsingBool = 1,
    EofParsingComment = 2,
    EofParsingEscapeSequence = 3,
    EofParsingIdentifier = 4,
    EofParsingNull = 5,
    EofParsingNumber = 6,
    EofParsingObject = 7,
    EofParsingString = 8,
    EofParsingValue = 9,
    ExpectedBool = 10,
    ExpectedClosingBrace = 11,
    ExpectedClosingBracket = 12,
    ExpectedColon = 13,
    ExpectedComma = 14,
    ExpectedComment = 15,
    ExpectedIdentifier = 16,
    ExpectedNull = 17,
    ExpectedNumber = 18,
    ExpectedOpeningBrace = 19,
    ExpectedOpeningBracket = 20,
    ExpectedString = 21,
    ExpectedStringOrObject = 22,
    ExpectedValue = 23,
    InvalidBytes = 24,
    InvalidEscapeSequence = 25,
    InvalidKey = 26,
    LeadingZero = 27,
    LineTerminatorInString = 28,
    OverflowParsingNumber = 29,
    TrailingCharacters = 30
}

export fn errorCodeMessage(code: ErrorCode): string;
export class Position {
    line: usize,
    column: usize,
    fn fromOffset(offset: usize, input: &[]u8): Position;
    fn eq(other: Position): bool;
}

export class Json5Error {
    err_code: ErrorCode?,
    custom_msg: string,
    pos: Position?,
    fn new(code: ErrorCode): Json5Error;
    fn newAt(position: Position, code: ErrorCode): Json5Error;
    fn custom(msg: string): Json5Error;
    fn customAt(position: Position, msg: string): Json5Error;
    fn code(): ErrorCode?;
    fn position(): Position?;
    fn withPosition(position: Position): Json5Error;
    fn message(): string;
}

export class DecodedChar {
    cp: u32,
    len: usize,
}

export fn decodeUtf8Char(input: &[]u8, pos: usize): DecodedChar;
export fn encodeUtf8Char(cp: u32, out: []u8): usize;
export fn rangeTableContains(table: &[][2]u32, cp: u32): bool;
export fn isJson5Whitespace(c: u32): bool;
export fn isJson5LineTerminator(c: u32): bool;
export fn isJson5IdentifierStart(c: u32): bool;
export fn isJson5Identifier(c: u32): bool;
export fn isValidUnquotedKey(s: &[]u8): bool;
export fn escapeChar(delimiter: u8, c: u32): string?;
export fn hexDigitValue(c: u32): u32?;
export fn isAsciiDigit(c: u32): bool;
export fn isF64Nan(v: f64): bool;
export fn isF64Inf(v: f64): bool;
export fn isF64Negative(v: f64): bool;
export fn f64PosInf(): f64;
export fn f64NegInf(): f64;
export fn f64PosNan(): f64;
export fn f64NegNan(): f64;
export fn f64NegZero(): f64;
export enum Json5Kind {
    Null = 0,
    Bool = 1,
    Int = 2,
    Uint = 3,
    Float = 4,
    String = 5,
    Array = 6,
    Object = 7
}

export class Json5Node {
    kind: Json5Kind,
    bool_val: bool,
    int_val: i64,
    uint_val: u64,
    float_val: f64,
    str_start: usize,
    str_len: usize,
    children_start: usize,
    children_len: usize,
}

export class Json5Entry {
    key_start: usize,
    key_len: usize,
    value_node: usize,
}

export class Json5Document {
    nodes: [JSON5_MAX_NODES]Json5Node,
    node_count: usize,
    entries: [JSON5_MAX_ENTRIES]Json5Entry,
    entry_count: usize,
    array_items: [JSON5_MAX_ARRAY_ITEMS]usize,
    array_item_count: usize,
    arena: [JSON5_STRING_ARENA_SIZE]u8,
    arena_len: usize,
    root: usize,
    fn new(): Json5Document;
    fn allocNode(_: auto, node: Json5Node): usize?;
    fn internBytes(_: auto, bytes: &[]u8): usize?;
    fn pushArenaByte(_: auto, b: u8): bool;
    fn pushArenaChar(_: auto, cp: u32): bool;
    fn kindOf(node_idx: usize): Json5Kind;
    fn isNull(node_idx: usize): bool;
    fn asBool(node_idx: usize): bool?;
    fn asInt(node_idx: usize): i64?;
    fn asUint(node_idx: usize): u64?;
    fn asFloat(node_idx: usize): f64?;
    fn asStr(node_idx: usize): (&[]u8)?;
    fn lenOf(node_idx: usize): usize;
    fn arrayGet(node_idx: usize, index: usize): usize?;
    fn objectKeyAt(node_idx: usize, entry_offset: usize): (&[]u8)?;
    fn objectValueAt(node_idx: usize, entry_offset: usize): usize?;
    fn get(node_idx: usize, key: string): usize?;
}

export class ParseResult {
    ok: bool,
    doc: Json5Document,
    err: Json5Error?,
    fn isOk(): bool;
    fn isErr(): bool;
}

export class SpanSlice {
    start: usize,
    len: usize,
}

export class Deserializer {
    input: &[]u8,
    pos: usize,
    doc: Json5Document,
    last_err: Json5Error?,
    depth: usize,
    fn fromStr(input: string): Deserializer;
    fn fromBytes(input: &[]u8): Deserializer;
    fn setErr(_: auto, code: ErrorCode): bool;
    fn setErrAt(_: auto, offset: usize, code: ErrorCode): bool;
    fn setCustomErrAt(_: auto, offset: usize, msg: string): bool;
    fn isEof(): bool;
    fn peekChar(): u32?;
    fn nextChar(_: auto): u32?;
    fn expectChar(_: auto, expected: u32, eof: ErrorCode, unexpected: ErrorCode): bool;
    fn expectStr(_: auto, expected: string, eof: ErrorCode, unexpected: ErrorCode): bool;
    fn skipWhitespace(_: auto): bool;
    fn skipComment(_: auto): bool;
    fn parseEscapeSequence(_: auto, esc_offset: usize): bool;
    fn parseEscapeHexDigits(_: auto, esc_offset: usize, count: usize): u32?;
    fn parseUnicodeEscapeValue(_: auto, esc_offset: usize): u32?;
    fn parseStringSpan(_: auto): SpanSlice?;
    fn parseIdentifierSpan(_: auto): SpanSlice?;
    fn parseKeySpan(_: auto): SpanSlice?;
    fn parseNumberNode(_: auto): Json5Node?;
    fn parseHexNumberNode(_: auto, neg: bool, start: usize): Json5Node?;
    fn parseDecimalNumberNode(_: auto, neg: bool, start: usize, first_digit_offset: usize): Json5Node?;
    fn parseValue(_: auto): usize?;
    fn parseArray(_: auto): usize?;
    fn parseObject(_: auto): usize?;
}

export fn fromStr(input: string): ParseResult;
export fn decodeHexBytes(s: &[]u8, out: []u8): usize?;
export class SerializeOptions {
    pretty: bool,
    strict_json: bool,
}

export class SerializeResult {
    ok: bool,
    written: usize,
    err: Json5Error?,
    fn isOk(): bool;
    fn isErr(): bool;
}

export class Serializer {
    buf: []u8,
    pos: usize,
    depth: usize,
    options: SerializeOptions,
    overflow: bool,
    fn new(out: []u8): Serializer;
    fn withOptions(out: []u8, opts: SerializeOptions): Serializer;
    fn writeByte(_: auto, b: u8): bool;
    fn writeBytes(_: auto, s: &[]u8): bool;
    fn writeStr(_: auto, s: string): bool;
    fn writeIndent(_: auto): bool;
    fn serializeNull(_: auto): bool;
    fn serializeBool(_: auto, v: bool): bool;
    fn serializeU64(_: auto, v: u64): bool;
    fn serializeI64(_: auto, v: i64): bool;
    fn serializeF64(_: auto, v: f64): bool;
    fn serializeStr(_: auto, s: &[]u8): bool;
    fn serializeBytes(_: auto, data: &[]u8): bool;
    fn serializeKey(_: auto, key: &[]u8): bool;
    fn serializeNode(_: auto, doc: Json5Document, node_idx: usize): bool;
    fn serializeArray(_: auto, doc: Json5Document, node: Json5Node): bool;
    fn serializeObject(_: auto, doc: Json5Document, node: Json5Node): bool;
}

export fn toString(doc: Json5Document, out: []u8): SerializeResult;
export fn toJsonString(doc: Json5Document, out: []u8, pretty: bool): SerializeResult;
