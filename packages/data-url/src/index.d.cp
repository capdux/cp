// Type definitions for CP

export fn sliceEq(a: &[]u8, b: &[]u8): bool;
export fn toAsciiLowerByte(b: u8): u8;
export fn eqIgnoreAsciiCaseByte(a: u8, b: u8): bool;
export fn toAsciiLowerAlloc(allocator: std.mem.Allocator, s: &[]u8): ![]u8;
export fn hexDigitValue(b: u8): u8?;
export fn percentEncodeByte(allocator: std.mem.Allocator, byte: u8, out: &mut std.ArrayListUnmanaged(u8)): !void;
export enum InvalidBase64Kind {
    UnexpectedSymbol,
    AlphabetSymbolAfterPadding,
    LoneAlphabetSymbol,
    Padding
}

export class InvalidBase64 {
    kind: InvalidBase64Kind,
    code_point: u8,
    fn unexpectedSymbol(cp: u8): InvalidBase64;
    fn alphabetSymbolAfterPadding(): InvalidBase64;
    fn loneAlphabetSymbol(): InvalidBase64;
    fn padding(): InvalidBase64;
    fn toString(allocator: std.mem.Allocator): ![]u8;
}

export class Base64Decoder {
    allocator: std.mem.Allocator,
    out: std.ArrayListUnmanaged(u8),
    bit_buffer: u32,
    buffer_bit_length: u8,
    padding_symbols: u8,
    last_err: InvalidBase64?,
    fn new(allocator: std.mem.Allocator): Base64Decoder;
    fn deinit(_: auto);
    fn lastError(): InvalidBase64?;
    fn feed(_: auto, input: &[]u8): void ! Base64Error;
    fn finish(_: auto): void ! Base64Error;
    fn toOwnedSlice(_: auto): ![]u8;
}

export fn forgivingBase64DecodeToVec(allocator: std.mem.Allocator, input: &[]u8): []u8 ! Base64Error;
export fn isHttpWhitespace(b: u8): bool;
export fn onlyHttpTokenCodePoints(s: &[]u8): bool;
export fn validMimeValue(s: &[]u8): bool;
export fn trimStartHttpWhitespace(s: &[]u8): &[]u8;
export fn trimEndHttpWhitespace(s: &[]u8): &[]u8;
export fn trimHttpWhitespace(s: &[]u8): &[]u8;
export class Split2Result {
    first: &[]u8,
    rest: (&[]u8)?,
}

export fn split2(s: &[]u8, sep: u8): Split2Result;
export class MimeParam {
    name: []u8,
    value: []u8,
}

export class Mime {
    allocator: std.mem.Allocator,
    type_: []u8,
    subtype: []u8,
    parameters: std.ArrayListUnmanaged(MimeParam),
    fn new(allocator: std.mem.Allocator, type_name: &[]u8, sub_name: &[]u8): !Mime;
    fn fromStr(allocator: std.mem.Allocator, s: &[]u8): Mime ! MimeParsingError;
    fn deinit(_: auto);
    fn clone(allocator: std.mem.Allocator): !Mime;
    fn matches(type_name: &[]u8, sub_name: &[]u8): bool;
    fn getParameter(param_name: &[]u8): (&[]u8)?;
    fn eq(other: Mime): bool;
    fn toString(allocator: std.mem.Allocator): ![]u8;
}

export fn containsParam(params: &[]MimeParam, name_lower: &[]u8): bool;
export fn parseMimeParameters(allocator: std.mem.Allocator, input: &[]u8, params: &mut std.ArrayListUnmanaged(MimeParam)): !void;
export enum DataUrlErrorKind {
    NotADataUrl,
    NoComma
}

export fn dataUrlErrorMessage(kind: DataUrlErrorKind): &[]u8;
export class FragmentIdentifier {
    raw: &[]u8,
    fn new(raw_fragment: &[]u8): FragmentIdentifier;
    fn asRaw(): &[]u8;
    fn toPercentEncoded(allocator: std.mem.Allocator): ![]u8;
}

export class DecodedDataUrl {
    body: []u8,
    fragment: FragmentIdentifier?,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class DataUrl {
    mime_type: Mime,
    base64: bool,
    encoded_body_plus_fragment: &[]u8,
    fn process(allocator: std.mem.Allocator, input: &[]u8): DataUrl ! DataUrlError;
    fn deinit(_: auto);
    fn mimeType(_: auto): &Mime;
    fn isBase64(): bool;
    fn decodeToVec(allocator: std.mem.Allocator): DecodedDataUrl ! Base64Error;
}

export fn pretendParseDataUrl(input: &[]u8): (&[]u8)?;
export class SlicePair {
    first: &[]u8,
    second: &[]u8,
}

export fn findCommaBeforeFragment(after_colon: &[]u8): SlicePair?;
export fn removeBase64Suffix(s: &[]u8): (&[]u8)?;
export class ParsedHeader {
    mime_type: Mime,
    base64: bool,
}

export fn parseHeader(allocator: std.mem.Allocator, from_colon_to_comma: &[]u8): !ParsedHeader;
export fn decodeWithoutBase64(allocator: std.mem.Allocator, encoded_body_plus_fragment: &[]u8): !DecodedDataUrl;
export fn decodeWithBase64(allocator: std.mem.Allocator, encoded_body_plus_fragment: &[]u8): DecodedDataUrl ! Base64Error;
