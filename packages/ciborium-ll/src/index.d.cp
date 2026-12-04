// Type definitions for CP

export class Simple {
    value: u8,
    fn new(value: u8): Simple;
    fn falseVal(): Simple;
    fn trueVal(): Simple;
    fn nullVal(): Simple;
    fn undefinedVal(): Simple;
    fn isInline(): bool;
    fn isValid(): bool;
}

export class Tag {
    number: u64,
    fn new(number: u64): Tag;
    fn bigPos(): Tag;
    fn bigNeg(): Tag;
    fn selfDescribe(): Tag;
}

export class Tiny {
    value: u8,
    fn tryNew(v: u8): Tiny?;
    fn asU8(): u8;
}

export enum CborHeaderKind {
    Positive,
    Negative,
    Bytes,
    Text,
    Array,
    Map,
    Tag,
    Bool,
    Null,
    Undefined,
    Float,
    Break,
    Invalid
}

export class CborHeader {
    kind: CborHeaderKind,
    u64_val: u64,
    i64_val: i64,
    f64_val: f64,
    bool_val: bool,
    len: i64,
    fn invalid(): CborHeader;
}

export fn cblMaxI64AsU64(): u64;
export fn cblReadBe16(data: &[]u8, pos: usize): u16;
export fn cblReadBe32(data: &[]u8, pos: usize): u32;
export fn cblReadBe64(data: &[]u8, pos: usize): u64;
export fn cblDecodeHalf(bits: u16): f64;
export fn cblEncodeHalf(val: f64): u16;
export fn cblUtf8ValidPrefix(bytes: &[]u8): usize;
export fn cblArgSize(val: u64): usize;
export fn cblWriteHead(buf: []u8, pos: usize, major: u8, val: u64): usize;
export class CborDecoder {
    data: &[]u8,
    pos: usize,
    fn new(data: &[]u8): CborDecoder;
    fn remaining(): usize;
    fn isEof(): bool;
    fn readBytes(_: auto, n: usize): (&[]u8)?;
    fn pull(_: auto): CborHeader;
}

export class CborEncoder {
    buf: []u8,
    pos: usize,
    fn new(buf: []u8): CborEncoder;
    fn written(): usize;
    fn remaining(): usize;
    fn slice(): &[]u8;
    fn pushPositive(_: auto, val: u64): bool;
    fn pushNegativeRaw(_: auto, raw: u64): bool;
    fn pushNegative(_: auto, val: i64): bool;
    fn pushBytesHeader(_: auto, len: i64): bool;
    fn pushBytes(_: auto, data: &[]u8): bool;
    fn pushTextHeader(_: auto, len: i64): bool;
    fn pushText(_: auto, text: string): bool;
    fn pushArray(_: auto, len: i64): bool;
    fn pushMap(_: auto, len: i64): bool;
    fn pushTag(_: auto, tag: u64): bool;
    fn pushBool(_: auto, val: bool): bool;
    fn pushNull(_: auto): bool;
    fn pushUndefined(_: auto): bool;
    fn pushFloat64(_: auto, val: f64): bool;
    fn pushBreak(_: auto): bool;
}

export class InvalidError {
}

export enum IoError {
    UnexpectedEof,
    WriteZero,
    InvalidUtf8,
    BufferTooSmall
}

export enum Error {
    Io,
    Syntax
}

export enum Major {
    Positive,
    Negative,
    Bytes,
    Text,
    Array,
    Map,
    Tag,
    Other
}

export fn majorCode(major: Major): u8;
export fn majorFromCode(code: u8): Major;
export enum Minor {
    This,
    Next1,
    Next2,
    Next4,
    Next8,
    More
}

export fn minorAffixLen(minor: Minor): usize;
export fn minorPrefixBits(minor: Minor): u8;
export fn minorToU64(minor: Minor): u64?;
export fn minorFromU64(val: u64): Minor;
export class Title {
    major: Major,
    minor: Minor,
    fn new(major: Major, minor: Minor): Title;
    fn prefixByte(): u8;
    fn encodedLen(): usize;
    fn fromHeader(header: Header): Title;
    fn toHeader(): Header?;
}

export enum Header {
    Positive,
    Negative,
    Float,
    Simple,
    Tag,
    Break,
    Bytes,
    Text,
    Array,
    Map
}

export fn negHeader(val: i128): Header;
export fn simpleHeader(code: u8): Header;
export fn headerIsBreak(header: Header): bool;
export trait Read {
    fn readExact(_: auto, data: []u8): IoError?;
}

export trait Write {
    fn writeAll(_: auto, data: &[]u8): IoError?;
    fn flush(_: auto): IoError?;
}

export trait Parser {
    fn saved(): usize;
    fn reset(_: auto);
}

export class SliceReader {
    data: &[]u8,
    pos: usize,
    fn new(data: &[]u8): SliceReader;
    fn remaining(): usize;
}

export class SliceWriter {
    buf: []u8,
    pos: usize,
    fn new(buf: []u8): SliceWriter;
    fn written(): usize;
    fn slice(): &[]u8;
}

export class BytesParser {
}

export enum TextParseResult {
    Ok,
    Err
}

export class TextParser {
    stored: usize,
    buffer: [3]u8,
    fn new(): TextParser;
    fn parseChunk(_: auto, bytes: []u8): TextParseResult;
}

export enum PullHeaderResult {
    Ok,
    Err
}

export enum PullTitleResult {
    Ok,
    Err
}

export enum Chunk {
    Bytes,
    Text
}

export class Decoder {
    reader: SliceReader,
    stream_offset: usize,
    buffered: Title?,
    fn fromSlice(data: &[]u8): Decoder;
    fn offset(): usize;
    fn pushTitle(_: auto, item: Title);
    fn push(_: auto, item: Header);
    fn pullTitle(_: auto): PullTitleResult;
    fn pull(_: auto): PullHeaderResult;
    fn bytes(_: auto, len: usize?): Segments;
    fn text(_: auto, len: usize?): Segments;
}

export enum SegmentKind {
    Bytes,
    Text
}

export enum PullChunkResult {
    Some,
    None,
    Err
}

export class Segment {
    decoder: &mut Decoder,
    unread: usize,
    start_offset: usize,
    kind: SegmentKind,
    text_parser: TextParser,
    fn left(): usize;
    fn pull(_: auto, buffer: []u8): PullChunkResult;
}

export enum PullSegmentResult {
    Some,
    None,
    Err
}

export class Segments {
    decoder: &mut Decoder,
    finish: bool,
    nested: usize,
    kind: SegmentKind,
    fn newBytes(decoder: &mut Decoder): Segments;
    fn newText(decoder: &mut Decoder): Segments;
    fn pull(_: auto): PullSegmentResult;
}

export class Encoder {
    writer: SliceWriter,
    fn fromSlice(buf: []u8): Encoder;
    fn written(): usize;
    fn slice(): &[]u8;
    fn push(_: auto, header: Header): IoError?;
    fn bytes(_: auto, value: &[]u8, segment: usize?): IoError?;
    fn text(_: auto, value: string, segment: usize?): IoError?;
}

