// Type definitions for CP

export error ParseError { UnexpectedEndOfInput, UnexpectedCharacter, TrailingComma, TrailingCharacters, InvalidInteger, InvalidDecimal, IntegerOverflow, DecimalOverflow, InvalidString, InvalidEscape, InvalidDisplayString, InvalidUtf8, InvalidToken, InvalidByteSequence, InvalidBoolean, InvalidDate, InvalidKey, UnterminatedInnerList, ExpectedInnerListSeparator }

export error SerializeError { IntegerOutOfRange, DecimalOutOfRange, NonAsciiString, InvalidToken, InvalidKey }

export union BareItem {
    integer: i64,
    decimal: f64,
    string: []u8,
    token: []u8,
    bytes: []u8,
    boolean: bool,
    date: i64,
    display_string: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !BareItem;
}

export class Param {
    key: []u8,
    value: BareItem,
}

export class Parameters {
    entries: std.ArrayList(Param),
    fn init(): Parameters;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn set(_: auto, alloc: std.mem.Allocator, key: &[]u8, value: BareItem): !void;
    fn get(key: &[]u8): BareItem?;
    fn len(): usize;
}

export class Item {
    value: BareItem,
    params: Parameters,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class InnerList {
    items: std.ArrayList(Item),
    params: Parameters,
    fn init(): InnerList;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export union Member {
    item: Item,
    inner_list: InnerList,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn isInnerList(): bool;
}

export class List {
    members: std.ArrayList(Member),
    fn init(): List;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn len(): usize;
}

export class DictEntry {
    key: []u8,
    member: Member,
}

export class Dictionary {
    entries: std.ArrayList(DictEntry),
    fn init(): Dictionary;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn set(_: auto, alloc: std.mem.Allocator, key: &[]u8, member: Member): !void;
    fn get(key: &[]u8): Member?;
    fn len(): usize;
}

export fn isAscii(str: &[]u8): bool;
export fn isDigit(c: u8): bool;
export fn isTokenFirst(c: u8): bool;
export fn isTokenChar(c: u8): bool;
export fn isValidTokenStr(str: &[]u8): bool;
export fn isKeyFirst(c: u8): bool;
export fn isKeyChar(c: u8): bool;
export fn isValidKeyStr(str: &[]u8): bool;
export fn isBase64Char(c: u8): bool;
export fn lowerHexVal(c: u8): u8?;
export fn encodeBase64(alloc: std.mem.Allocator, bytes: &[]u8): ![]u8;
export fn decodeBase64(alloc: std.mem.Allocator, b64: &[]u8): ![]u8;
export class Parser {
    alloc: std.mem.Allocator,
    input: &[]u8,
    pos: usize,
    fn init(alloc: std.mem.Allocator, input: &[]u8): Parser;
    fn eof(): bool;
    fn lookChar(): u8?;
    fn getChar(_: auto): !u8;
    fn expectChar(expected: u8): !void;
    fn skipWS(_: auto);
    fn skipOWS(_: auto);
    fn checkTrail(_: auto): !void;
    fn parseDictionary(_: auto): !Dictionary;
    fn parseList(_: auto): !List;
    fn parseItem(_: auto, standalone: bool): !Item;
    fn parseItemOrInnerList(_: auto): !Member;
    fn parseInnerList(_: auto): !InnerList;
    fn parseBareItem(_: auto): !BareItem;
    fn parseParameters(_: auto): !Parameters;
    fn parseIntegerOrDecimal(_: auto): !BareItem;
    fn parseString(_: auto): ![]u8;
    fn parseDisplayString(_: auto): ![]u8;
    fn parseToken(_: auto): ![]u8;
    fn parseByteSequence(_: auto): ![]u8;
    fn parseBoolean(_: auto): !bool;
    fn parseDate(_: auto): !i64;
    fn parseKey(_: auto): !&[]u8;
}

export fn parseDictionary(alloc: std.mem.Allocator, input: &[]u8): !Dictionary;
export fn parseList(alloc: std.mem.Allocator, input: &[]u8): !List;
export fn parseItem(alloc: std.mem.Allocator, input: &[]u8): !Item;
export fn serializeKey(alloc: std.mem.Allocator, key: &[]u8): ![]u8;
export fn serializeInteger(alloc: std.mem.Allocator, val: i64): ![]u8;
export fn serializeDecimal(alloc: std.mem.Allocator, val: f64): ![]u8;
export fn serializeString(alloc: std.mem.Allocator, s: &[]u8): ![]u8;
export fn serializeDisplayString(alloc: std.mem.Allocator, s: &[]u8): ![]u8;
export fn serializeBoolean(alloc: std.mem.Allocator, v: bool): ![]u8;
export fn serializeByteSequence(alloc: std.mem.Allocator, bytes: &[]u8): ![]u8;
export fn serializeToken(alloc: std.mem.Allocator, tok: &[]u8): ![]u8;
export fn serializeDate(alloc: std.mem.Allocator, secs: i64): ![]u8;
export fn serializeBareItem(alloc: std.mem.Allocator, item: BareItem): ![]u8;
export fn serializeParameters(alloc: std.mem.Allocator, params: Parameters): ![]u8;
export fn serializeItem(alloc: std.mem.Allocator, item: Item): ![]u8;
export fn serializeInnerList(alloc: std.mem.Allocator, inner: InnerList): ![]u8;
export fn serializeList(alloc: std.mem.Allocator, list: List): ![]u8;
export fn serializeDictionary(alloc: std.mem.Allocator, dict: Dictionary): ![]u8;
