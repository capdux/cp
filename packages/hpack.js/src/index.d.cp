// Type definitions for CP

export error HpackError { ZeroIndexedField, IndexedFieldOob, TableSizeTooLarge, TableSizeSanityCheckFailed, BufferTooSmallForInt, IncompleteInteger, IntegerOverflow, NotEnoughOctetsForString, EosInEncoding, InvalidHuffmanPadding, InvalidHuffmanCode, OutOfMemory }

export fn stringify(allocator: std.mem.Allocator, arr: &[]u8): []u8 ! HpackError;
export fn toArray(allocator: std.mem.Allocator, str: &[]u8): []u8 ! HpackError;
export fn bytesEqual(a: &[]u8, b: &[]u8): bool;
export fn entrySize(name_len: usize, value_len: usize): usize;
export class StaticEntry {
    name: &[]u8,
    value: &[]u8,
    name_size: usize,
    total_size: usize,
}

export fn lookupStatic(index: usize): StaticEntry?;
export fn reverseLookupStatic(name: &[]u8, value: &[]u8): isize;
export fn findStaticNameIndex(name: &[]u8): usize;
export class HuffmanCode {
    bit_len: u8,
    code: u32,
}

export class HuffmanNode {
    left: u16,
    right: u16,
    sym: i16,
}

export class HuffmanTrie {
    nodes: [HUFFMAN_MAX_NODES]HuffmanNode,
    count: usize,
    fn build(): HuffmanTrie;
}

export fn encodedHuffmanLen(input: &[]u8): usize;
export fn encodeHuffman(allocator: std.mem.Allocator, input: &[]u8): []u8 ! HpackError;
export fn decodeHuffman(allocator: std.mem.Allocator, input: &[]u8): []u8 ! HpackError;
export class TableOptions {
    max_size: usize,
    lookup_depth: usize,
}

export class DynamicEntry {
    name: []u8,
    value: []u8,
    name_size: usize,
    total_size: usize,
}

export class TableLookupResult {
    name: &[]u8,
    value: &[]u8,
    name_size: usize,
    total_size: usize,
}

export class Table {
    allocator: std.mem.Allocator,
    dynamic: std.ArrayList(DynamicEntry),
    size: usize,
    max_size: usize,
    protocol_max_size: usize,
    length: usize,
    lookup_depth: usize,
    fn init(allocator: std.mem.Allocator, options: TableOptions): Table;
    fn deinit(_: auto);
    fn lookup(index: usize): TableLookupResult ! HpackError;
    fn reverseLookup(name: &[]u8, value: &[]u8): isize;
    fn add(_: auto, name: &[]u8, value: &[]u8, name_size: usize, value_size: usize): void ! HpackError;
    fn evict(_: auto);
    fn updateSize(_: auto, new_size: usize): void ! HpackError;
}

export class Encoder {
    allocator: std.mem.Allocator,
    buffer: std.ArrayList(u8),
    word: u32,
    bit_offset: usize,
    fn init(allocator: std.mem.Allocator): Encoder;
    fn deinit(_: auto);
    fn slice(): &[]u8;
    fn render(_: auto): []u8 ! HpackError;
    fn encodeBit(_: auto, bit: u8): void ! HpackError;
    fn encodeBits(_: auto, bits: u32, len: usize): void ! HpackError;
    fn skipBits(_: auto, num: usize): void ! HpackError;
    fn encodeInt(_: auto, num: usize): void ! HpackError;
    fn encodeStr(_: auto, value: &[]u8, is_huffman: bool): void ! HpackError;
}

export class Decoder {
    allocator: std.mem.Allocator,
    buffer: std.ArrayList(u8),
    offset: usize,
    bit_offset: usize,
    fn init(allocator: std.mem.Allocator): Decoder;
    fn deinit(_: auto);
    fn isEmpty(): bool;
    fn remaining(): usize;
    fn push(_: auto, chunk: &[]u8): void ! HpackError;
    fn compact(_: auto);
    fn has(n: usize): bool;
    fn readU8(_: auto): u8 ! HpackError;
    fn peekU8(): u8 ! HpackError;
    fn decodeBit(_: auto): u8 ! HpackError;
    fn skipBits(_: auto, n: usize): void ! HpackError;
    fn decodeInt(_: auto): usize ! HpackError;
    fn decodeStr(_: auto, allocator: std.mem.Allocator): []u8 ! HpackError;
}

export class HeaderInput {
    name: &[]u8,
    value: &[]u8,
    never_index: bool,
    incremental: bool,
    huffman: bool,
}

export class CompressorOptions {
    table: TableOptions,
}

export class Compressor {
    allocator: std.mem.Allocator,
    table: Table,
    out_buffer: std.ArrayList(u8),
    fn init(allocator: std.mem.Allocator, options: CompressorOptions): Compressor;
    fn deinit(_: auto);
    fn write(_: auto, headers: &[]HeaderInput): void ! HpackError;
    fn read(_: auto): []u8 ! HpackError;
    fn updateTableSize(_: auto, new_size: usize): void ! HpackError;
    fn reset(_: auto): void ! HpackError;
    fn encodeHeader(_: auto, enc: &mut Encoder, header: HeaderInput): void ! HpackError;
}

export class DecodedHeader {
    name: []u8,
    value: []u8,
    never_index: bool,
}

export class DecompressorOptions {
    table: TableOptions,
}

export class Decompressor {
    allocator: std.mem.Allocator,
    decoder: Decoder,
    table: Table,
    headers: std.ArrayList(DecodedHeader),
    fn init(allocator: std.mem.Allocator, options: DecompressorOptions): Decompressor;
    fn deinit(_: auto);
    fn clearHeaders(_: auto);
    fn write(_: auto, data: &[]u8): void ! HpackError;
    fn execute(_: auto): void ! HpackError;
    fn updateTableSize(_: auto, new_size: usize): void ! HpackError;
    fn readAll(): &[]DecodedHeader;
    fn executeOne(_: auto): void ! HpackError;
    fn processIndexed(_: auto): void ! HpackError;
    fn processLiteral(_: auto, incremental: bool, never_index: bool): void ! HpackError;
    fn processUpdate(_: auto): void ! HpackError;
}

