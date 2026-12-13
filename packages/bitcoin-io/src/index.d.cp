// Type definitions for CP

export error IoError { NotFound, PermissionDenied, ConnectionRefused, ConnectionReset, ConnectionAborted, NotConnected, AddrInUse, AddrNotAvailable, BrokenPipe, AlreadyExists, WouldBlock, InvalidInput, InvalidData, TimedOut, WriteZero, Interrupted, UnexpectedEof, Unsupported, OutOfMemory, Other, DecodeFailed }

export enum ErrorKind {
    NotFound,
    PermissionDenied,
    ConnectionRefused,
    ConnectionReset,
    ConnectionAborted,
    NotConnected,
    AddrInUse,
    AddrNotAvailable,
    BrokenPipe,
    AlreadyExists,
    WouldBlock,
    InvalidInput,
    InvalidData,
    TimedOut,
    WriteZero,
    Interrupted,
    UnexpectedEof,
    Unsupported,
    OutOfMemory,
    Other
}

export class BitcoinIoError {
    kind_val: ErrorKind,
    message: string?,
    fn init(k: ErrorKind, message: string?): BitcoinIoError;
    fn fromKind(k: ErrorKind): BitcoinIoError;
    fn fromIoError(err: IoError): BitcoinIoError;
    fn kind(): ErrorKind;
    fn getMessage(): string?;
    fn format(buf: []u8): &[]u8;
}

export enum ReadError {
    Decode,
    Io
}

export class ReadVTable {
    readFn: &(&mut anyopaque, []u8) => usize ! IoError,
}

export class Reader {
    ptr: &mut anyopaque,
    vtable: &ReadVTable,
    fn read(_: auto, buf: []u8): usize ! IoError;
    fn readExact(_: auto, buf: []u8): void ! IoError;
    fn readToLimit(_: auto, alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), limit: u64): usize ! IoError;
    fn take(_: auto, limit: u64): Take;
}

export class BufReadVTable {
    readFn: &(&mut anyopaque, []u8) => usize ! IoError,
    fillBufFn: &(&mut anyopaque) => &[]u8 ! IoError,
    consumeFn: &(&mut anyopaque, usize) => void,
}

export class BufReader {
    ptr: &mut anyopaque,
    vtable: &BufReadVTable,
    fn read(_: auto, buf: []u8): usize ! IoError;
    fn fillBuf(_: auto): &[]u8 ! IoError;
    fn consume(_: auto, amount: usize);
    fn readExact(_: auto, buf: []u8): void ! IoError;
    fn readUntil(_: auto, alloc: std.mem.Allocator, delim: u8, out: &mut std.ArrayListUnmanaged(u8)): usize ! IoError;
}

export class WriteVTable {
    writeFn: &(&mut anyopaque, &[]u8) => usize ! IoError,
    flushFn: &(&mut anyopaque) => void ! IoError,
}

export class Writer {
    ptr: &mut anyopaque,
    vtable: &WriteVTable,
    fn write(_: auto, buf: &[]u8): usize ! IoError;
    fn flush(_: auto): void ! IoError;
    fn writeAll(_: auto, buf: &[]u8): void ! IoError;
}

export class SliceReader {
    slice: &[]u8,
    fn init(data: &[]u8): SliceReader;
    fn remaining(): &[]u8;
    fn read(_: auto, buf: []u8): usize ! IoError;
    fn fillBuf(_: auto): &[]u8 ! IoError;
    fn consume(_: auto, amount: usize);
    fn reader(_: auto): Reader;
    fn bufReader(_: auto): BufReader;
}

export class SliceWriter {
    slice: []u8,
    written: usize,
    fn init(buf: []u8): SliceWriter;
    fn bytesWritten(): &[]u8;
    fn remaining(): usize;
    fn write(_: auto, data: &[]u8): usize ! IoError;
    fn flush(_: auto): void ! IoError;
    fn writer(_: auto): Writer;
}

export class VecWriter {
    alloc: std.mem.Allocator,
    buf: std.ArrayListUnmanaged(u8),
    fn init(alloc: std.mem.Allocator): VecWriter;
    fn items(): &[]u8;
    fn len(): usize;
    fn clear(_: auto);
    fn write(_: auto, data: &[]u8): usize ! IoError;
    fn flush(_: auto): void ! IoError;
    fn writer(_: auto): Writer;
    fn deinit(_: auto);
}

export class Cursor {
    inner: &[]u8,
    pos: u64,
    fn init(inner: &[]u8): Cursor;
    fn intoInner(): &[]u8;
    fn getRef(): &[]u8;
    fn position(): u64;
    fn setPosition(_: auto, pos: u64);
    fn remainingSlice(): &[]u8;
    fn fillBuf(_: auto): &[]u8 ! IoError;
    fn consume(_: auto, amt: usize);
    fn read(_: auto, buf: []u8): usize ! IoError;
    fn readExact(_: auto, buf: []u8): void ! IoError;
    fn reader(_: auto): Reader;
    fn bufReader(_: auto): BufReader;
}

export class Take {
    inner: Reader,
    limit_val: u64,
    fn init(inner: Reader, max_limit: u64): Take;
    fn limit(): u64;
    fn setLimit(_: auto, max_limit: u64);
    fn intoInner(): Reader;
    fn getRef(_: auto): &Reader;
    fn read(_: auto, buf: []u8): usize ! IoError;
    fn reader(_: auto): Reader;
}

export class Sink {
    bytes_discarded: u64,
    fn init(): Sink;
    fn write(_: auto, buf: &[]u8): usize ! IoError;
    fn flush(_: auto): void ! IoError;
    fn writer(_: auto): Writer;
}

export fn sink(): Sink;
export class Chain {
    first: Reader,
    second: Reader,
    done_first: bool,
    fn init(first: Reader, second: Reader): Chain;
    fn read(_: auto, buf: []u8): usize ! IoError;
    fn reader(_: auto): Reader;
}

export fn copy(src: &mut Reader, dst: &mut Writer): u64 ! IoError;
export class BufferedReader {
    inner: Reader,
    buf: [4096]u8,
    pos: usize,
    filled: usize,
    fn init(inner: Reader): BufferedReader;
    fn getRef(_: auto): &Reader;
    fn intoInner(): Reader;
    fn buffer(_: auto): &[]u8;
    fn fillBuf(_: auto): &[]u8 ! IoError;
    fn consume(_: auto, amt: usize);
    fn read(_: auto, out: []u8): usize ! IoError;
    fn reader(_: auto): Reader;
    fn bufReader(_: auto): BufReader;
}

export class BufferedWriter {
    inner: Writer,
    buf: [4096]u8,
    pos: usize,
    fn init(inner: Writer): BufferedWriter;
    fn buffered(_: auto): &[]u8;
    fn flushBuf(_: auto): void ! IoError;
    fn write(_: auto, data: &[]u8): usize ! IoError;
    fn flush(_: auto): void ! IoError;
    fn writer(_: auto): Writer;
}

export class FromStdReader {
    inner: Reader,
    fn init(inner: Reader): FromStdReader;
    fn intoInner(): Reader;
    fn getRef(_: auto): &Reader;
    fn read(_: auto, buf: []u8): usize ! IoError;
    fn readExact(_: auto, buf: []u8): void ! IoError;
}

export class ToStdWriter {
    inner: Writer,
    fn init(inner: Writer): ToStdWriter;
    fn intoInner(): Writer;
    fn getRef(_: auto): &Writer;
    fn write(_: auto, data: &[]u8): usize ! IoError;
    fn writeAll(_: auto, data: &[]u8): void ! IoError;
    fn flush(_: auto): void ! IoError;
}

export fn fromStd(inner: Reader): FromStdReader;
export fn toStd(inner: Writer): ToStdWriter;
export class Sha256Writer {
    alloc: std.mem.Allocator,
    buf: std.ArrayListUnmanaged(u8),
    fn init(alloc: std.mem.Allocator): Sha256Writer;
    fn write(_: auto, data: &[]u8): usize ! IoError;
    fn flush(_: auto): void ! IoError;
    fn finalize(): [32]u8;
    fn writer(_: auto): Writer;
    fn deinit(_: auto);
}

export class Sha256dWriter {
    alloc: std.mem.Allocator,
    buf: std.ArrayListUnmanaged(u8),
    fn init(alloc: std.mem.Allocator): Sha256dWriter;
    fn write(_: auto, data: &[]u8): usize ! IoError;
    fn flush(_: auto): void ! IoError;
    fn finalize(): [32]u8;
    fn writer(_: auto): Writer;
    fn deinit(_: auto);
}

export class Sha512Writer {
    alloc: std.mem.Allocator,
    buf: std.ArrayListUnmanaged(u8),
    fn init(alloc: std.mem.Allocator): Sha512Writer;
    fn write(_: auto, data: &[]u8): usize ! IoError;
    fn flush(_: auto): void ! IoError;
    fn finalize(): [64]u8;
    fn writer(_: auto): Writer;
    fn deinit(_: auto);
}

export class Sha1Writer {
    alloc: std.mem.Allocator,
    buf: std.ArrayListUnmanaged(u8),
    fn init(alloc: std.mem.Allocator): Sha1Writer;
    fn write(_: auto, data: &[]u8): usize ! IoError;
    fn flush(_: auto): void ! IoError;
    fn finalize(): [20]u8;
    fn writer(_: auto): Writer;
    fn deinit(_: auto);
}

export fn hashReaderSha256(alloc: std.mem.Allocator, reader: &mut BufReader): [32]u8 ! IoError;
export fn hashReaderSha256d(alloc: std.mem.Allocator, reader: &mut BufReader): [32]u8 ! IoError;
export fn hashReaderSha512(alloc: std.mem.Allocator, reader: &mut BufReader): [64]u8 ! IoError;
export fn hashReaderSha384(alloc: std.mem.Allocator, reader: &mut BufReader): [48]u8 ! IoError;
export class EncoderVTable {
    currentChunkFn: &(&anyopaque) => &[]u8,
    advanceFn: &(&mut anyopaque) => bool,
}

export class Encoder {
    ptr: &mut anyopaque,
    vtable: &EncoderVTable,
    fn currentChunk(): &[]u8;
    fn advance(_: auto): bool;
}

export fn drainToWriter(enc: &mut Encoder, dst: &mut Writer): void ! IoError;
export class DecoderVTable {
    pushBytesFn: &(&mut anyopaque, &mut &[]u8) => bool ! IoError,
}

export class Decoder {
    ptr: &mut anyopaque,
    vtable: &DecoderVTable,
    fn pushBytes(_: auto, slice: &mut &[]u8): bool ! IoError;
}

export fn decodeFromBufRead(dec_inst: &mut Decoder, reader: &mut BufReader): void ! IoError;
export fn decodeFromReadUnbuffered(dec_inst: &mut Decoder, reader: &mut Reader): void ! IoError;
export fn readU8(r: &mut Reader): u8 ! IoError;
export fn readLeU16(r: &mut Reader): u16 ! IoError;
export fn readLeU32(r: &mut Reader): u32 ! IoError;
export fn readLeU64(r: &mut Reader): u64 ! IoError;
export fn writeU8(w: &mut Writer, v: u8): void ! IoError;
export fn writeLeU16(w: &mut Writer, v: u16): void ! IoError;
export fn writeLeU32(w: &mut Writer, v: u32): void ! IoError;
export fn writeLeU64(w: &mut Writer, v: u64): void ! IoError;
export fn readCompactSize(r: &mut Reader): u64 ! IoError;
export fn writeCompactSize(w: &mut Writer, v: u64): void ! IoError;
