// Type definitions for CP

export enum FlateErrorKind {
    None,
    InvalidData,
    UnexpectedEof,
    WouldBlock,
    WriteZero,
    OutOfMemory
}

export class FlateError {
    kind: FlateErrorKind,
    message: &[]u8,
    fn ok(): FlateError;
    fn invalidData(msg: &[]u8): FlateError;
    fn unexpectedEof(msg: &[]u8): FlateError;
    fn wouldBlock(): FlateError;
    fn outOfMemory(): FlateError;
    fn isOk(): bool;
    fn isErr(): bool;
    fn isWouldBlock(): bool;
    fn isUnexpectedEof(): bool;
    fn isInvalidData(): bool;
}

export class ReadResult {
    n: usize,
    err: FlateError,
    fn ok(n: usize): ReadResult;
    fn fail(err: FlateError): ReadResult;
    fn isOk(): bool;
    fn isErr(): bool;
}

export class ByteReader {
    alloc: std.mem.Allocator,
    owned: bool,
    slice: &[]u8,
    buf: std.ArrayListUnmanaged(u8),
    pos: usize,
    eof_reached: bool,
    fn fromSlice(alloc: std.mem.Allocator, data: &[]u8): ByteReader;
    fn streaming(alloc: std.mem.Allocator): ByteReader;
    fn deinit(_: auto);
    fn feed(_: auto, chunk: &[]u8);
    fn setEof(_: auto);
    fn currentSlice(): &[]u8;
    fn remaining(): usize;
    fn read(_: auto, out: []u8): ReadResult;
    fn readExact(_: auto, out: []u8): FlateError;
    fn readByte(_: auto, out_byte: &mut u8): FlateError;
}

export class ByteWriter {
    alloc: std.mem.Allocator,
    buf: std.ArrayListUnmanaged(u8),
    fn init(alloc: std.mem.Allocator): ByteWriter;
    fn deinit(_: auto);
    fn writeAll(_: auto, data: &[]u8): FlateError;
    fn writeByte(_: auto, b: u8): FlateError;
    fn flush(_: auto): FlateError;
    fn asSlice(): &[]u8;
    fn len(): usize;
    fn clear(_: auto);
}

export class Finish {
    value: ByteWriter,
    err: FlateError,
    fn new(value: ByteWriter, err: FlateError): Finish;
    fn ok(value: ByteWriter): Finish;
    fn fail(value: ByteWriter, err: FlateError): Finish;
    fn deinit(_: auto);
    fn isOk(): bool;
    fn isErr(): bool;
    fn getError(): FlateError;
    fn asSlice(): &[]u8;
    fn intoResult(_: auto): ByteWriter;
}

export enum AutoFinishMode {
    Checked,
    Unchecked
}

export class CompleteResult {
    err: FlateError,
    fn ok(): CompleteResult;
    fn fail(err: FlateError): CompleteResult;
    fn isOk(): bool;
    fn isErr(): bool;
    fn applyMode(mode: AutoFinishMode);
}

export class Adler32 {
    s1: u32,
    s2: u32,
    fn new(): Adler32;
    fn reset(_: auto);
    fn value(): u32;
    fn update(_: auto, buf: &[]u8);
}

export class Crc32 {
    crc: u32,
    fn new(): Crc32;
    fn reset(_: auto);
    fn value(): u32;
    fn value16(): u16;
    fn update(_: auto, buf: &[]u8);
}

export fn calcAdler32(data: &[]u8): u32;
export fn calcCrc32(data: &[]u8): u32;
export class BitWriter {
    inner: ByteWriter,
    buf: u32,
    end: u8,
    fn new(inner: ByteWriter): BitWriter;
    fn deinit(_: auto);
    fn writeBit(_: auto, bit: bool): FlateError;
    fn writeBits(_: auto, bitwidth: u8, bits: u16): FlateError;
    fn flush(_: auto): FlateError;
    fn flushIfNeeded(_: auto): FlateError;
    fn writeRawBytes(_: auto, data: &[]u8): FlateError;
    fn asSlice(): &[]u8;
    fn asInnerMut(_: auto): &mut ByteWriter;
    fn intoInner(): ByteWriter;
}

export class BitReaderState {
    last_read: u32,
    offset: u8,
}

export class ReadBitsResult {
    value: u16,
    err: FlateError,
    fn ok(v: u16): ReadBitsResult;
    fn fail(err: FlateError): ReadBitsResult;
    fn isOk(): bool;
    fn isErr(): bool;
}

export class BitReader {
    inner: ByteReader,
    last_read: u32,
    offset: u8,
    last_err: FlateError,
    fn new(inner: ByteReader): BitReader;
    fn deinit(_: auto);
    fn setLastError(_: auto, err: FlateError);
    fn checkLastError(_: auto): FlateError;
    fn readBit(_: auto): ReadBitsResult;
    fn readBits(_: auto, bitwidth: u8): ReadBitsResult;
    fn readBitsUnchecked(_: auto, bitwidth: u8): u16;
    fn peekBitsUnchecked(_: auto, bitwidth: u8): u16;
    fn skipBits(_: auto, bitwidth: u8);
    fn fillNextU8(_: auto): FlateError;
    fn reset(_: auto);
    fn state(): BitReaderState;
    fn restoreState(_: auto, st: BitReaderState);
    fn asInnerMut(_: auto): &mut ByteReader;
}

export enum Lz77CompressionLevel {
    None,
    Fast,
    Balance,
    Best
}

export class Lz77Code {
    is_pointer: bool,
    literal: u8,
    length: u16,
    backward_distance: u16,
    fn lit(b: u8): Lz77Code;
    fn ptr(length: u16, backward_distance: u16): Lz77Code;
    fn eql(other: Lz77Code): bool;
}

export enum Lz77EncoderMode {
    Default,
    NoCompression
}

export class Lz77Encoder {
    alloc: std.mem.Allocator,
    mode: Lz77EncoderMode,
    window_size: u16,
    level: Lz77CompressionLevel,
    history: std.ArrayListUnmanaged(u8),
    head: std.ArrayListUnmanaged(u32),
    prev: std.ArrayListUnmanaged(u32),
    fn defaultNew(alloc: std.mem.Allocator): Lz77Encoder;
    fn withWindowSize(alloc: std.mem.Allocator, win_size: u16): Lz77Encoder;
    fn noCompressionNew(alloc: std.mem.Allocator): Lz77Encoder;
    fn deinit(_: auto);
    fn windowSize(): u16;
    fn compressionLevel(): Lz77CompressionLevel;
    fn hash3(b0: u8, b1: u8, b2: u8): usize;
    fn encode(_: auto, buf: &[]u8, sink: &mut std.ArrayListUnmanaged(Lz77Code));
    fn flush(_: auto, sink: &mut std.ArrayListUnmanaged(Lz77Code));
}

export class Lz77Decoder {
    alloc: std.mem.Allocator,
    buf: std.ArrayListUnmanaged(u8),
    read_offset: usize,
    fn new(alloc: std.mem.Allocator): Lz77Decoder;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn buffer(): &[]u8;
    fn extendFromSlice(_: auto, slice: &[]u8);
    fn decode(_: auto, code: Lz77Code): FlateError;
    fn read(_: auto, out: []u8): ReadResult;
}

export class HuffmanCode {
    width: u8,
    bits: u16,
    fn new(width: u8, bits: u16): HuffmanCode;
    fn eql(other: HuffmanCode): bool;
    fn inverseEndian(): HuffmanCode;
}

export class HuffmanDecoderResult {
    decoder: HuffmanDecoder,
    err: FlateError,
    fn ok(decoder_val: HuffmanDecoder): HuffmanDecoderResult;
    fn fail(alloc: std.mem.Allocator, err: FlateError): HuffmanDecoderResult;
    fn isOk(): bool;
    fn isErr(): bool;
}

export class HuffmanDecoderBuilder {
    alloc: std.mem.Allocator,
    table: std.ArrayListUnmanaged(u16),
    eob_symbol: u16?,
    safely_peek_bitwidth: u8?,
    max_bitwidth: u8,
    fn new(alloc: std.mem.Allocator, max_bitwidth: u8, safely_peek: u8?, eob_symbol: u16?): HuffmanDecoderBuilder;
    fn fromBitwidthes(alloc: std.mem.Allocator, bitwidthes: &[]u8, safely_peek: u8?, eob_symbol: u16?): HuffmanDecoderResult;
    fn getSafelyPeekBitwidth(): u8?;
    fn setMapping(_: auto, symbol: u16, code: HuffmanCode): FlateError;
    fn restoreCanonical(_: auto, bitwidthes: &[]u8): HuffmanDecoderResult;
    fn finish(_: auto): HuffmanDecoder;
    fn deinit(_: auto);
}

export class DecodeSymbolResult {
    symbol: u16,
    err: FlateError,
    fn ok(sym: u16): DecodeSymbolResult;
    fn fail(err: FlateError): DecodeSymbolResult;
    fn isOk(): bool;
    fn isErr(): bool;
}

export class HuffmanDecoder {
    alloc: std.mem.Allocator,
    table: std.ArrayListUnmanaged(u16),
    safely_peek_bitwidth: u8,
    max_bitwidth: u8,
    fn deinit(_: auto);
    fn getSafelyPeekBitwidth(): u8;
    fn decode(reader: &mut BitReader): DecodeSymbolResult;
    fn decodeUnchecked(reader: &mut BitReader): u16;
}

export class HuffmanEncoderResult {
    encoder: HuffmanEncoder,
    err: FlateError,
    fn ok(enc: HuffmanEncoder): HuffmanEncoderResult;
    fn fail(alloc: std.mem.Allocator, err: FlateError): HuffmanEncoderResult;
    fn isOk(): bool;
    fn isErr(): bool;
}

export class HuffmanEncoderBuilder {
    alloc: std.mem.Allocator,
    table: std.ArrayListUnmanaged(HuffmanCode),
    fn new(alloc: std.mem.Allocator, symbol_count: usize): HuffmanEncoderBuilder;
    fn fromBitwidthes(alloc: std.mem.Allocator, bitwidthes: &[]u8): HuffmanEncoderResult;
    fn fromFrequencies(alloc: std.mem.Allocator, symbol_frequencies: &[]usize, max_bitwidth: u8): HuffmanEncoderResult;
    fn setMapping(_: auto, symbol: u16, code: HuffmanCode): FlateError;
    fn restoreCanonical(_: auto, bitwidthes: &[]u8): HuffmanEncoderResult;
    fn finish(_: auto): HuffmanEncoder;
    fn deinit(_: auto);
}

export class HuffmanEncoder {
    alloc: std.mem.Allocator,
    table: std.ArrayListUnmanaged(HuffmanCode),
    fn deinit(_: auto);
    fn encode(writer: &mut BitWriter, symbol: u16): FlateError;
    fn lookup(symbol: u16): HuffmanCode;
    fn usedMaxSymbol(): u16?;
}

export fn calcOptimalMaxBitwidth(alloc: std.mem.Allocator, frequencies: &[]usize): u8;
export fn calcLengthLimitedBitwidthes(alloc: std.mem.Allocator, max_bitwidth: u8, frequencies: &[]usize): []u8;
export class ExtraBits {
    present: bool,
    bits: u8,
    extra: u16,
}

export class DistanceBits {
    present: bool,
    code: u8,
    bits: u8,
    extra: u16,
}

export class DeflateSymbol {
    is_eob: bool,
    lz_code: Lz77Code,
    fn endOfBlock(): DeflateSymbol;
    fn fromCode(c: Lz77Code): DeflateSymbol;
    fn eql(other: DeflateSymbol): bool;
    fn symbolCode(): u16;
    fn extraLength(): ExtraBits;
    fn distanceInfo(): DistanceBits;
}

export class SymbolEncoder {
    literal: HuffmanEncoder,
    distance: HuffmanEncoder,
    fn deinit(_: auto);
    fn encode(writer: &mut BitWriter, sym: DeflateSymbol): FlateError;
}

export class SymbolEncoderResult {
    encoder: SymbolEncoder,
    err: FlateError,
    fn ok(enc: SymbolEncoder): SymbolEncoderResult;
    fn fail(alloc: std.mem.Allocator, err: FlateError): SymbolEncoderResult;
    fn isOk(): bool;
    fn isErr(): bool;
}

export class SymbolDecoder {
    literal: HuffmanDecoder,
    distance: HuffmanDecoder,
    fn deinit(_: auto);
    fn decodeUnchecked(reader: &mut BitReader): DeflateSymbol;
    fn decodeLiteralOrLength(reader: &mut BitReader): DeflateSymbol;
    fn decodeDistance(reader: &mut BitReader): u16;
}

export class SymbolDecoderResult {
    decoder: SymbolDecoder,
    err: FlateError,
    fn ok(decoder_val: SymbolDecoder): SymbolDecoderResult;
    fn fail(alloc: std.mem.Allocator, err: FlateError): SymbolDecoderResult;
    fn isOk(): bool;
    fn isErr(): bool;
}

export fn fixedHuffmanBuild(alloc: std.mem.Allocator): SymbolEncoderResult;
export fn fixedHuffmanLoad(alloc: std.mem.Allocator): SymbolDecoderResult;
export fn dynamicHuffmanBuild(alloc: std.mem.Allocator, symbols: &[]DeflateSymbol): SymbolEncoderResult;
export fn dynamicHuffmanSave(alloc: std.mem.Allocator, writer: &mut BitWriter, codec: &SymbolEncoder): FlateError;
export fn dynamicHuffmanLoad(alloc: std.mem.Allocator, reader: &mut BitReader): SymbolDecoderResult;
export enum BlockType {
    Raw,
    Fixed,
    Dynamic
}

export class DeflateEncodeOptions {
    block_size: usize,
    dynamic_huffman: bool,
    use_lz77: bool,
    lz77_mode: Lz77EncoderMode,
    lz77_window_size: u16,
    fn new(): DeflateEncodeOptions;
    fn withLz77(mode: Lz77EncoderMode, window_size: u16): DeflateEncodeOptions;
    fn noCompression(): DeflateEncodeOptions;
    fn blockSize(size: usize): DeflateEncodeOptions;
    fn fixedHuffmanCodes(): DeflateEncodeOptions;
    fn getBlockType(): BlockType;
    fn getBlockSize(): usize;
}

export class DeflateEncoder {
    alloc: std.mem.Allocator,
    writer: BitWriter,
    block_type: BlockType,
    block_size: usize,
    raw_buf: std.ArrayListUnmanaged(u8),
    lz77: Lz77Encoder,
    lz_codes: std.ArrayListUnmanaged(Lz77Code),
    sym_buf: std.ArrayListUnmanaged(DeflateSymbol),
    original_size: usize,
    finished: bool,
    fn new(alloc: std.mem.Allocator): DeflateEncoder;
    fn withOptions(alloc: std.mem.Allocator, options: DeflateEncodeOptions): DeflateEncoder;
    fn deinit(_: auto);
    fn writeAll(_: auto, buf: &[]u8): FlateError;
    fn flush(_: auto): FlateError;
    fn zlibSyncFlush(_: auto): FlateError;
    fn flushBlock(_: auto, is_final: bool): FlateError;
    fn finish(_: auto): Finish;
}

export class DeflateDecoder {
    alloc: std.mem.Allocator,
    bit_reader: BitReader,
    lz77_decoder: Lz77Decoder,
    has_block_decoder: bool,
    block_decoder: SymbolDecoder,
    eos: bool,
    fn new(alloc: std.mem.Allocator, data: &[]u8): DeflateDecoder;
    fn fromBitReader(alloc: std.mem.Allocator, br: BitReader): DeflateDecoder;
    fn deinit(_: auto);
    fn unreadDecodedData(): &[]u8;
    fn reset(_: auto);
    fn asInnerMut(_: auto): &mut ByteReader;
    fn readNonCompressedBlock(_: auto): FlateError;
    fn readCompressedBlock(_: auto): FlateError;
    fn read(_: auto, out: []u8): ReadResult;
    fn readToEnd(_: auto, out_buf: &mut std.ArrayListUnmanaged(u8)): FlateError;
}

export fn deflateCompress(alloc: std.mem.Allocator, input: &[]u8): Finish;
export fn deflateCompressWithOptions(alloc: std.mem.Allocator, input: &[]u8, options: DeflateEncodeOptions): Finish;
export fn deflateDecompress(alloc: std.mem.Allocator, input: &[]u8, out_buf: &mut std.ArrayListUnmanaged(u8)): FlateError;
export enum ZlibCompressionLevel {
    Fastest,
    Fast,
    Default,
    Slowest
}

export fn zlibLevelFromU2(level: u8): ZlibCompressionLevel;
export fn zlibLevelAsU2(level: ZlibCompressionLevel): u8;
export fn zlibLevelFromLz77(f: Lz77CompressionLevel): ZlibCompressionLevel;
export enum Lz77WindowSize {
    B256,
    B512,
    KB1,
    KB2,
    KB4,
    KB8,
    KB16,
    KB32
}

export fn windowSizeFromU4(cinfo: u8): Lz77WindowSize?;
export fn windowSizeAsU4(ws: Lz77WindowSize): u8;
export fn windowSizeFromU16(size: u16): Lz77WindowSize;
export fn windowSizeToU16(ws: Lz77WindowSize): u16;
export enum FlushMode {
    None,
    Sync
}

export class ZlibHeaderResult {
    header: ZlibHeader,
    err: FlateError,
    fn ok(h: ZlibHeader): ZlibHeaderResult;
    fn fail(err: FlateError): ZlibHeaderResult;
    fn isOk(): bool;
    fn isErr(): bool;
}

export class ZlibHeader {
    window_size: Lz77WindowSize,
    compression_level: ZlibCompressionLevel,
    fn new(ws: Lz77WindowSize, level: ZlibCompressionLevel): ZlibHeader;
    fn windowSize(): Lz77WindowSize;
    fn compressionLevel(): ZlibCompressionLevel;
    fn readFrom(reader: &mut ByteReader): ZlibHeaderResult;
    fn writeTo(writer: &mut ByteWriter): FlateError;
}

export class ZlibEncodeOptions {
    header: ZlibHeader,
    deflate_options: DeflateEncodeOptions,
    flush_mode: FlushMode,
    fn new(): ZlibEncodeOptions;
    fn withLz77(mode: Lz77EncoderMode, window_size: u16): ZlibEncodeOptions;
    fn noCompression(): ZlibEncodeOptions;
    fn blockSize(size: usize): ZlibEncodeOptions;
    fn fixedHuffmanCodes(): ZlibEncodeOptions;
    fn flushMode(mode: FlushMode): ZlibEncodeOptions;
}

export class ZlibEncoder {
    header: ZlibHeader,
    flush_mode: FlushMode,
    writer: DeflateEncoder,
    adler32: Adler32,
    init_err: FlateError,
    fn new(alloc: std.mem.Allocator): ZlibEncoder;
    fn withOptions(alloc: std.mem.Allocator, options: ZlibEncodeOptions): ZlibEncoder;
    fn deinit(_: auto);
    fn getHeader(): ZlibHeader;
    fn writeAll(_: auto, buf: &[]u8): FlateError;
    fn flush(_: auto): FlateError;
    fn finish(_: auto): Finish;
}

export class ZlibDecoderResult {
    decoder: ZlibDecoder,
    err: FlateError,
    fn ok(decoder_val: ZlibDecoder): ZlibDecoderResult;
    fn fail(alloc: std.mem.Allocator, err: FlateError): ZlibDecoderResult;
    fn isOk(): bool;
    fn isErr(): bool;
}

export class ZlibDecoder {
    header: ZlibHeader,
    reader: DeflateDecoder,
    adler32: Adler32,
    eos: bool,
    fn new(alloc: std.mem.Allocator, data: &[]u8): ZlibDecoderResult;
    fn deinit(_: auto);
    fn getHeader(): ZlibHeader;
    fn unreadDecodedData(): &[]u8;
    fn read(_: auto, out: []u8): ReadResult;
    fn readToEnd(_: auto, alloc: std.mem.Allocator, out_buf: &mut std.ArrayListUnmanaged(u8)): FlateError;
}

export fn zlibCompress(alloc: std.mem.Allocator, input: &[]u8): Finish;
export fn zlibDecompress(alloc: std.mem.Allocator, input: &[]u8, out_buf: &mut std.ArrayListUnmanaged(u8)): FlateError;
export enum GzipCompressionLevel {
    Fastest,
    Slowest,
    Unknown
}

export fn gzipLevelToU8(lvl: GzipCompressionLevel): u8;
export fn gzipLevelFromU8(x: u8): GzipCompressionLevel;
export fn gzipLevelFromLz77(f: Lz77CompressionLevel): GzipCompressionLevel;
export enum OsKind {
    Fat,
    Amiga,
    Vms,
    Unix,
    VmCms,
    AtariTos,
    Hpfs,
    Macintosh,
    ZSystem,
    CpM,
    Tops20,
    Ntfs,
    Qdos,
    AcornRiscos,
    Unknown,
    Undefined
}

export class Os {
    kind: OsKind,
    raw_code: u8,
    fn fromU8(x: u8): Os;
    fn unix(): Os;
    fn ntfs(): Os;
    fn unknown(): Os;
    fn toU8(): u8;
    fn eql(other: Os): bool;
}

export class ExtraSubField {
    id: [2]u8,
    data: std.ArrayListUnmanaged(u8),
    fn new(alloc: std.mem.Allocator, id: [2]u8, payload: &[]u8): ExtraSubField;
    fn clone(alloc: std.mem.Allocator): ExtraSubField;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn writeLen(): usize;
    fn writeTo(writer: &mut ByteWriter): FlateError;
}

export class ExtraField {
    subfields: std.ArrayListUnmanaged(ExtraSubField),
    fn new(): ExtraField;
    fn push(_: auto, alloc: std.mem.Allocator, sf: ExtraSubField);
    fn clone(alloc: std.mem.Allocator): ExtraField;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn writeTo(writer: &mut ByteWriter): FlateError;
}

export class GzipTrailer {
    crc32: u32,
    input_size: u32,
    fn readFrom(reader: &mut ByteReader, out: &mut GzipTrailer): FlateError;
    fn writeTo(writer: &mut ByteWriter): FlateError;
}

export class GzipHeader {
    modification_time: u32,
    compression_level: GzipCompressionLevel,
    os: Os,
    is_text: bool,
    is_verified: bool,
    has_extra: bool,
    extra_field: ExtraField,
    has_filename: bool,
    filename: std.ArrayListUnmanaged(u8),
    has_comment: bool,
    comment: std.ArrayListUnmanaged(u8),
    fn defaultNew(): GzipHeader;
    fn clone(alloc: std.mem.Allocator): GzipHeader;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getModificationTime(): u32;
    fn getCompressionLevel(): GzipCompressionLevel;
    fn getOs(): Os;
    fn isText(): bool;
    fn isVerified(): bool;
    fn getFilename(): (&[]u8)?;
    fn getComment(): (&[]u8)?;
    fn flags(): u8;
    fn computeCrc16(alloc: std.mem.Allocator): u16;
    fn writeTo(alloc: std.mem.Allocator, writer: &mut ByteWriter): FlateError;
    fn readFrom(alloc: std.mem.Allocator, reader: &mut ByteReader, out: &mut GzipHeader): FlateError;
}

export class GzipHeaderBuilder {
    alloc: std.mem.Allocator,
    header: GzipHeader,
    fn new(alloc: std.mem.Allocator): GzipHeaderBuilder;
    fn deinit(_: auto);
    fn modificationTime(_: auto, mtime: u32);
    fn os(_: auto, os_val: Os);
    fn text(_: auto);
    fn verify(_: auto);
    fn extraField(_: auto, extra: ExtraField);
    fn filename(_: auto, name: &[]u8);
    fn comment(_: auto, text_val: &[]u8);
    fn finish(): GzipHeader;
}

export class GzipEncodeOptions {
    alloc: std.mem.Allocator,
    header: GzipHeader,
    deflate_options: DeflateEncodeOptions,
    fn new(alloc: std.mem.Allocator): GzipEncodeOptions;
    fn deinit(_: auto);
    fn noCompression(_: auto);
    fn setHeader(_: auto, hdr: GzipHeader);
    fn blockSize(_: auto, size: usize);
    fn fixedHuffmanCodes(_: auto);
}

export class GzipEncoder {
    alloc: std.mem.Allocator,
    header: GzipHeader,
    crc32: Crc32,
    input_size: u32,
    writer: DeflateEncoder,
    init_err: FlateError,
    fn new(alloc: std.mem.Allocator): GzipEncoder;
    fn withOptions(alloc: std.mem.Allocator, options: &GzipEncodeOptions): GzipEncoder;
    fn deinit(_: auto);
    fn getHeader(_: auto): &GzipHeader;
    fn writeAll(_: auto, buf: &[]u8): FlateError;
    fn flush(_: auto): FlateError;
    fn finish(_: auto): Finish;
}

export class GzipDecoderResult {
    decoder: GzipDecoder,
    err: FlateError,
    fn ok(decoder_val: GzipDecoder): GzipDecoderResult;
    fn fail(alloc: std.mem.Allocator, err: FlateError): GzipDecoderResult;
    fn isOk(): bool;
    fn isErr(): bool;
}

export class GzipDecoder {
    alloc: std.mem.Allocator,
    header: GzipHeader,
    reader: DeflateDecoder,
    crc32: Crc32,
    eos: bool,
    fn new(alloc: std.mem.Allocator, data: &[]u8): GzipDecoderResult;
    fn deinit(_: auto);
    fn getHeader(_: auto): &GzipHeader;
    fn unreadDecodedData(): &[]u8;
    fn resetWithHeader(_: auto, hdr: GzipHeader);
    fn read(_: auto, out: []u8): ReadResult;
    fn readToEnd(_: auto, out_buf: &mut std.ArrayListUnmanaged(u8)): FlateError;
}

export class MultiDecoderResult {
    decoder: MultiDecoder,
    err: FlateError,
    fn ok(decoder_val: MultiDecoder): MultiDecoderResult;
    fn fail(alloc: std.mem.Allocator, err: FlateError): MultiDecoderResult;
    fn isOk(): bool;
    fn isErr(): bool;
}

export class MultiDecoder {
    alloc: std.mem.Allocator,
    decoder: GzipDecoder,
    eos: bool,
    fn new(alloc: std.mem.Allocator, data: &[]u8): MultiDecoderResult;
    fn deinit(_: auto);
    fn getHeader(_: auto): &GzipHeader;
    fn read(_: auto, out: []u8): ReadResult;
    fn readToEnd(_: auto, out_buf: &mut std.ArrayListUnmanaged(u8)): FlateError;
}

export fn gzipCompress(alloc: std.mem.Allocator, input: &[]u8): Finish;
export fn gzipDecompress(alloc: std.mem.Allocator, input: &[]u8, out_buf: &mut std.ArrayListUnmanaged(u8)): FlateError;
export fn gzipDecompressMulti(alloc: std.mem.Allocator, input: &[]u8, out_buf: &mut std.ArrayListUnmanaged(u8)): FlateError;
export class TransactionalBitReader {
    bit_reader: BitReader,
    saved_bit_state: BitReaderState,
    saved_byte_pos: usize,
    in_transaction: bool,
    fn new(alloc: std.mem.Allocator): TransactionalBitReader;
    fn fromSlice(alloc: std.mem.Allocator, data: &[]u8): TransactionalBitReader;
    fn deinit(_: auto);
    fn feed(_: auto, chunk: &[]u8);
    fn setEof(_: auto);
    fn startTransaction(_: auto);
    fn commitTransaction(_: auto);
    fn abortTransaction(_: auto);
    fn bitReaderMut(_: auto): &mut BitReader;
    fn byteReaderMut(_: auto): &mut ByteReader;
}

export class NonBlockingDeflateDecoder {
    alloc: std.mem.Allocator,
    state: NbDeflateState,
    eos: bool,
    raw_len: u16,
    bit_reader: TransactionalBitReader,
    lz77_decoder: Lz77Decoder,
    has_symbol_decoder: bool,
    symbol_decoder: SymbolDecoder,
    block_eob: bool,
    fn new(alloc: std.mem.Allocator): NonBlockingDeflateDecoder;
    fn fromSlice(alloc: std.mem.Allocator, data: &[]u8): NonBlockingDeflateDecoder;
    fn deinit(_: auto);
    fn feed(_: auto, chunk: &[]u8);
    fn setEof(_: auto);
    fn txBitReaderMut(_: auto): &mut TransactionalBitReader;
    fn decodeSymbolsStep(_: auto): FlateError;
    fn read(_: auto, out: []u8): ReadResult;
}

export class NonBlockingZlibDecoder {
    has_header: bool,
    header: ZlibHeader,
    reader: NonBlockingDeflateDecoder,
    adler32: Adler32,
    eos: bool,
    fn new(alloc: std.mem.Allocator): NonBlockingZlibDecoder;
    fn fromSlice(alloc: std.mem.Allocator, data: &[]u8): NonBlockingZlibDecoder;
    fn deinit(_: auto);
    fn feed(_: auto, chunk: &[]u8);
    fn setEof(_: auto);
    fn readHeader(_: auto): ZlibHeaderResult;
    fn read(_: auto, out: []u8): ReadResult;
}

export class NonBlockingGzipDecoder {
    alloc: std.mem.Allocator,
    has_header: bool,
    header: GzipHeader,
    reader: NonBlockingDeflateDecoder,
    crc32: Crc32,
    eos: bool,
    fn new(alloc: std.mem.Allocator): NonBlockingGzipDecoder;
    fn fromSlice(alloc: std.mem.Allocator, data: &[]u8): NonBlockingGzipDecoder;
    fn deinit(_: auto);
    fn feed(_: auto, chunk: &[]u8);
    fn setEof(_: auto);
    fn readHeader(_: auto): FlateError;
    fn getHeader(_: auto): &GzipHeader;
    fn read(_: auto, out: []u8): ReadResult;
}

