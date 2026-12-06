// Type definitions for CP

export class Utf8Error {
    valid_up_to: usize,
    error_len: usize?,
    fn validUpTo(): usize;
    fn errorLen(): usize?;
}

export fn validateUtf8(input: &[]u8): Utf8Error?;
export enum CompleteOffsetStatus {
    NeedMore,
    Valid,
    Invalid
}

export class CompleteOffsets {
    consumed: usize,
    status: CompleteOffsetStatus,
}

export class CompleteResult {
    is_ok: bool,
    valid_str: string,
    invalid_bytes: &[]u8,
    remaining_input: &[]u8,
}

export class Incomplete {
    buffer: [4]u8,
    buffer_len: u8,
    fn empty(): Incomplete;
    fn isEmpty(): bool;
    fn new(bytes: &[]u8): Incomplete;
    fn asBytes(): &[]u8;
    fn takeBuffer(_: auto): &[]u8;
    fn tryComplete(_: auto, input: &[]u8): CompleteResult?;
    fn tryCompleteOffsets(_: auto, input: &[]u8): CompleteOffsets;
}

export enum DecodeErrorKind {
    Invalid,
    Incomplete
}

export class DecodeError {
    kind: DecodeErrorKind,
    valid_prefix: string,
    invalid_sequence: &[]u8,
    remaining_input: &[]u8,
    incomplete_suffix: Incomplete,
    fn isInvalid(): bool;
    fn isIncomplete(): bool;
    fn formatDisplay(out: []u8): string;
}

export class DecodeResult {
    is_ok: bool,
    valid: string,
    err_info: DecodeError,
    fn isOk(): bool;
    fn isErr(): bool;
    fn unwrapOr(fallback: string): string;
}

export fn decode(input: &[]u8): DecodeResult;
export fn decodeStr(input: string): DecodeResult;
export trait LossySink {
    fn pushStr(_: auto, s: string);
}

export class BufLossySink {
    buf: []u8,
    len: usize,
    truncated: bool,
    fn new(buf: []u8): BufLossySink;
    fn pushStr(_: auto, s: string);
    fn asStr(): string;
    fn reset(_: auto);
}

export class LossyDecoder {
    incomplete: Incomplete,
    fn new(): LossyDecoder;
    fn hasIncomplete(): bool;
    fn feed(_: auto, input_chunk: &[]u8, sink: &mut BufLossySink);
    fn finish(_: auto, sink: &mut BufLossySink);
}

export fn decodeLossy(input: &[]u8, out: []u8): string;
export enum BufReadIoError {
    None,
    UnexpectedEof,
    Interrupted,
    Other
}

export enum BufReadDecoderErrorKind {
    InvalidByteSequence,
    Io
}

export class BufReadDecoderError {
    kind: BufReadDecoderErrorKind,
    invalid_bytes: &[]u8,
    io_error: BufReadIoError,
    fn lossy(): string?;
    fn isInvalidByteSequence(): bool;
    fn isIo(): bool;
    fn formatDisplay(out: []u8): string;
}

export trait BufRead {
    fn fillBuf(_: auto): (&[]u8)?;
    fn consume(_: auto, amt: usize);
}

export class SliceBufReader {
    data: &[]u8,
    pos: usize,
    chunk_size: usize,
    fail_at: usize?,
    fail_error: BufReadIoError,
    fn new(data: &[]u8, chunk_size: usize): SliceBufReader;
    fn withFailAt(_: auto, offset: usize, err_kind: BufReadIoError);
    fn fillBuf(_: auto): (&[]u8)?;
    fn consume(_: auto, amt: usize);
}

export class BufReadStrictItem {
    is_ok: bool,
    text: string,
    err_info: BufReadDecoderError,
}

export class BufReadLossyItem {
    is_ok: bool,
    text: string,
    io_error: BufReadIoError,
}

export class ReadLossyResult {
    is_ok: bool,
    text: string,
    io_error: BufReadIoError,
}

export enum BytesSource {
    BufRead,
    Incomplete
}

export class BufReadDecoder {
    buf_read: SliceBufReader,
    bytes_consumed: usize,
    incomplete: Incomplete,
    fn new(buf_read: SliceBufReader): BufReadDecoder;
    fn fromSlice(data: &[]u8, chunk_size: usize): BufReadDecoder;
    fn nextStrict(_: auto): BufReadStrictItem?;
    fn nextLossy(_: auto): BufReadLossyItem?;
    fn readToBufLossy(reader: SliceBufReader, out: []u8): ReadLossyResult;
}

export fn appendStr(out: []u8, start: usize, s: string): usize;
export fn appendUsize(out: []u8, start: usize, val: usize): usize;
export fn appendHexSlice(out: []u8, start: usize, bytes: &[]u8): usize;
