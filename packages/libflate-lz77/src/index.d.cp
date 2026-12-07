// Type definitions for CP

export class PointerCode {
    length: u16,
    backward_distance: u16,
}

export union Code {
    Literal: u8,
    Pointer: PointerCode,
    fn eql(other: Code): bool;
}

export enum CompressionLevel {
    None,
    Fast,
    Balance,
    Best
}

export class CodeVecSink {
    items: std.ArrayList(Code),
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): CodeVecSink;
    fn deinit(_: auto);
    fn consume(_: auto, code: Code): !void;
    fn slice(): &[]Code;
    fn clear(_: auto);
}

export class NoCompressionLz77Encoder {
    fn new(): NoCompressionLz77Encoder;
    fn encode(_: auto, buf: &[]u8, sink: auto): !void;
    fn flush(_: auto, sink: auto): !void;
    fn compressionLevel(): CompressionLevel;
    fn windowSize(): u16;
}

export fn rleDecode(allocator: std.mem.Allocator, buffer: &mut std.ArrayList(u8), distance: usize, length: usize): !void;
export class Lz77Decoder {
    buf: std.ArrayList(u8),
    offset: usize,
    allocator: std.mem.Allocator,
    fn new(allocator: std.mem.Allocator): Lz77Decoder;
    fn deinit(_: auto);
    fn decode(_: auto, code: Code): void ! Lz77Error;
    fn extendFromSlice(_: auto, slice_in: &[]u8): !void;
    fn clear(_: auto);
    fn buffer(): &[]u8;
    fn read(_: auto, out_buf: []u8): usize;
    fn readToEnd(_: auto, allocator: std.mem.Allocator, dest: &mut std.ArrayList(u8)): !usize;
    fn truncateOldBuffer(_: auto);
}

