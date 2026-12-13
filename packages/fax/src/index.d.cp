// Type definitions for CP

export enum Color {
    Black,
    White
}

export class Bits {
    data: u16,
    len: u8,
    fn new(data: u16, len: u8): Bits;
    fn eql(other: Bits): bool;
    fn masked(): u16;
}

export union Mode {
    Pass: void,
    Horizontal: void,
    Vertical: i8,
    Extension: void,
    EOF: void,
    fn eql(other: Mode): bool;
}

export class VecWriter {
    alloc: std.mem.Allocator,
    data: std.ArrayList(u8),
    partial: u32,
    bit_len: u8,
    fn new(alloc: std.mem.Allocator): VecWriter;
    fn withCapacity(alloc: std.mem.Allocator, n_bits: usize): !VecWriter;
    fn deinit(_: auto);
    fn write(_: auto, bits: Bits): !void;
    fn pad(_: auto): !void;
    fn finish(_: auto): ![]u8;
    fn bytes(): &[]u8;
}

export class ByteReader {
    input: &[]u8,
    pos: usize,
    partial: u32,
    valid: u8,
    fn new(input: &[]u8): ByteReader;
    fn fill(_: auto);
    fn peek(bits: u8): u16?;
    fn consume(_: auto, bits: u8);
    fn expect(_: auto, bits: Bits): bool;
    fn bitsToByteBoundary(): u8;
}

export fn sliceReader(slice: &[]u8): ByteReader;
export class SliceBits {
    slice: &[]u8,
    byte_idx: usize,
    bit_idx: u8,
    fn new(slice: &[]u8): SliceBits;
    fn next(_: auto): bool?;
}

export fn sliceBits(slice: &[]u8): SliceBits;
export class Transitions {
    edges: &[]u32,
    pos: usize,
    fn new(edges: &[]u32): Transitions;
    fn seekBack(_: auto, start: u32);
    fn nextColor(_: auto, start: u32, color: Color, start_of_row: bool): u32?;
    fn next(_: auto): u32?;
    fn peek(): u32?;
    fn skip(_: auto, n: usize);
}

export class RunPair {
    val: u16,
    len: u8,
}

export class ModeEntry {
    val: Mode,
    len: u8,
}

export class RunCodeEntry {
    val: u16,
    bits: Bits,
}

export class ModeCodeEntry {
    val: Mode,
    bits: Bits,
}

export class RunLeaf {
    width: u8,
    lut: &[]RunPair?,
}

export union RunPrefixEntry {
    Value: RunPair,
    Leaf: RunLeaf,
}

export fn modeDecode(reader: &mut ByteReader): Mode?;
export fn modeEncode(val: Mode): Bits?;
export fn blackDecode(reader: &mut ByteReader): u16?;
export fn blackEncode(val: u16): Bits?;
export fn whiteDecode(reader: &mut ByteReader): u16?;
export fn whiteEncode(val: u16): Bits?;
export class PelIter {
    transitions: &[]u32,
    width: u32,
    x: u32,
    idx: usize,
    color: Color,
    fn new(transitions: &[]u32, width: u32): PelIter;
    fn next(_: auto): Color?;
}

export fn pels(line: &[]u32, width: u32): PelIter;
export enum DecodeStatus {
    Incomplete,
    End
}

export class Line {
    transitions: &[]u32,
    width: u32,
    fn pels(): PelIter;
}

export class Group3Decoder {
    alloc: std.mem.Allocator,
    reader: ByteReader,
    current: std.ArrayList(u32),
    fn new(alloc: std.mem.Allocator, input: &[]u8): !Group3Decoder;
    fn deinit(_: auto);
    fn advance(_: auto): !DecodeStatus;
    fn transitions(): &[]u32;
}

export fn decodeG3Lines(alloc: std.mem.Allocator, input: &[]u8): !std.ArrayList([]u32);
export class Group4Decoder {
    alloc: std.mem.Allocator,
    reader: ByteReader,
    reference: std.ArrayList(u32),
    current: std.ArrayList(u32),
    width: u32,
    fn new(alloc: std.mem.Allocator, input: &[]u8, width: u32): Group4Decoder;
    fn deinit(_: auto);
    fn advance(_: auto): !DecodeStatus;
    fn transition(): &[]u32;
    fn line(): Line;
}

export fn decodeG4Lines(alloc: std.mem.Allocator, input: &[]u8, width: u32, height: u32?): !std.ArrayList([]u32);
export fn encodeColor(writer: &mut VecWriter, color: Color, run_len: u32): !void;
export class Encoder {
    alloc: std.mem.Allocator,
    writer: VecWriter,
    reference: std.ArrayList(u32),
    current: std.ArrayList(u32),
    fn new(alloc: std.mem.Allocator): Encoder;
    fn deinit(_: auto);
    fn encodeLine(_: auto, line_pels: &[]Color, width: u32): !void;
    fn finish(_: auto): ![]u8;
}

export fn wrapTiff(alloc: std.mem.Allocator, data: &[]u8, width: u32, height: u32): ![]u8;
