// Type definitions for CP

export error BrotliJsError { UnexpectedEof, OutputBufferTooSmall, InvalidWindowBits, InvalidMetaBlock, InvalidHuffmanTable, InvalidCodeLengths, InvalidContextMap, InvalidDistance, InvalidTransform, TrailingGarbage, CompressionFailed, OutOfMemory }

export class BrotliInput {
    buffer: &[]u8,
    pos: usize,
    fn init(buffer: &[]u8): BrotliInput;
    fn remaining(): usize;
    fn read(_: auto, buf: []u8, offset: usize, count: usize): usize;
    fn reset(_: auto);
}

export class BrotliOutput {
    buffer: []u8,
    pos: usize,
    fn init(buffer: []u8): BrotliOutput;
    fn write(_: auto, buf: &[]u8, count: usize): usize ! BrotliJsError;
    fn written(): &[]u8;
    fn reset(_: auto);
}

export class BrotliDynamicOutput {
    alloc: std.mem.Allocator,
    list: std.ArrayList(u8),
    fn init(alloc: std.mem.Allocator): BrotliDynamicOutput;
    fn deinit(_: auto);
    fn write(_: auto, data: &[]u8): void ! BrotliJsError;
    fn toOwnedSlice(_: auto): []u8 ! BrotliJsError;
}

export class BrotliBitReader {
    buf: [BROTLI_IBUF_SIZE]u8,
    input: BrotliInput,
    buf_ptr: usize,
    val: u64,
    bit_pos: u32,
    bit_end_pos: u32,
    eos: bool,
    fn init(input: BrotliInput): BrotliBitReader ! BrotliJsError;
    fn readMoreInput(_: auto): void ! BrotliJsError;
    fn fillBitWindow(_: auto);
    fn peekBits(n_bits: u5): u32;
    fn dropBits(_: auto, n_bits: u32);
    fn readBits(_: auto, n_bits: u5): u32;
    fn checkEndOfStream(): bool;
}

export class SliceBitReader {
    data: &[]u8,
    byte_pos: usize,
    bit_buf: u64,
    bit_count: u32,
    fn init(data: &[]u8): SliceBitReader;
    fn refill(_: auto);
    fn availableBits(): usize;
    fn peekBits(_: auto, n: u5): u32;
    fn dropBits(_: auto, n: u32): void ! BrotliJsError;
    fn readBits(_: auto, n: u5): u32 ! BrotliJsError;
    fn alignToByte(_: auto): void ! BrotliJsError;
    fn copyBytes(_: auto, dst: []u8): void ! BrotliJsError;
}

export class PrefixCodeRange {
    offset: u32,
    nbits: u8,
}

export fn prefixCodeRange(offset: u32, nbits: u8): PrefixCodeRange;
export class HuffmanCode {
    bits: u8,
    value: u16,
}

export class HuffmanTreeGroup {
    alloc: std.mem.Allocator,
    alphabet_size: usize,
    num_htrees: usize,
    codes: []HuffmanCode,
    htrees: []usize,
    fn init(alloc: std.mem.Allocator, alphabet_size: usize, num_htrees: usize): HuffmanTreeGroup ! BrotliJsError;
    fn deinit(_: auto);
}

export fn getNextKey(key: usize, len: u5): usize;
export fn replicateValue(table: []HuffmanCode, base: usize, step: usize, end: usize, code: HuffmanCode);
export fn nextTableBitSize(count: &[HUFFMAN_MAX_CODE_LENGTH + 1]u16, len_in: usize, root_bits: usize): usize;
export fn buildHuffmanTable(root_table: []HuffmanCode, table_offset: usize, root_bits: usize, code_lengths: &[]u8, code_lengths_size: usize): usize;
export enum ContextMode {
    Lsb6 = 0,
    Msb6 = 1,
    Utf8 = 2,
    Signed = 3
}

export fn computeLiteralContext(mode: u8, p1: u8, p2: u8): u8;
export fn computeDistanceContext(copy_length: usize): u8;
export fn contextLookupTable(): &[]u8;
export class Transform {
    prefix: &[]u8,
    kind: u8,
    suffix: &[]u8,
}

export fn toUpperCase(dst: []u8, pos: usize): usize;
export fn transformDictionaryWord(dst: []u8, dst_offset: usize, word: &[]u8, word_len: usize, transform_id: usize): usize;
export fn getDictionaryWord(word_len: usize, word_index: usize): &[]u8;
export fn dictionarySizeBits(word_len: usize): u8;
export fn decodeWindowBits(br: &mut SliceBitReader): u8 ! BrotliJsError;
export fn decodeVarLenUint8(br: &mut SliceBitReader): u32 ! BrotliJsError;
export class MetaBlockHeader {
    meta_block_length: usize,
    input_end: bool,
    is_uncompressed: bool,
    is_metadata: bool,
}

export fn decodeMetaBlockLength(br: &mut SliceBitReader): MetaBlockHeader ! BrotliJsError;
export fn readSymbol(table: &[]HuffmanCode, table_offset: usize, br: &mut SliceBitReader): u16 ! BrotliJsError;
export fn readHuffmanCodeLengths(code_length_code_lengths: &[kCodeLengthCodes]u8, num_symbols: usize, code_lengths: []u8, br: &mut SliceBitReader): void ! BrotliJsError;
export fn readHuffmanCode(alphabet_size: usize, tables: []HuffmanCode, table_offset: usize, br: &mut SliceBitReader): usize ! BrotliJsError;
export fn readBlockLength(table: &[]HuffmanCode, table_offset: usize, br: &mut SliceBitReader): u32 ! BrotliJsError;
export fn inverseMoveToFrontTransform(v: []u8);
export fn decodeContextMap(alloc: std.mem.Allocator, context_map_size: usize, br: &mut SliceBitReader): struct { num_trees: usize, map: []u8 } ! BrotliJsError;
export fn translateShortCodes(code: usize, ringbuffer: &[4]i32, index: usize): i32;
export fn brotliDecompressedSize(input: &[]u8): usize ! BrotliJsError;
export fn decompress(alloc: std.mem.Allocator, input: &[]u8, out_size_hint: usize?): []u8 ! BrotliJsError;
export fn brotliDecompressBuffer(alloc: std.mem.Allocator, input: &[]u8, output: &mut BrotliOutput): usize ! BrotliJsError;
export enum CompressMode {
    Generic = 0,
    Text = 1,
    Font = 2
}

export class CompressOptions {
    mode: CompressMode,
    quality: u8,
    lgwin: u8,
    dictionary: &[]u8,
}

export fn compressBound(input_size: usize): usize;
export fn compress(alloc: std.mem.Allocator, buffer: &[]u8, opts: CompressOptions): []u8 ! BrotliJsError;
export fn compressInto(buffer: &[]u8, dst: []u8): usize ! BrotliJsError;
export fn compressUncompressed(alloc: std.mem.Allocator, input: &[]u8): []u8 ! BrotliJsError;
