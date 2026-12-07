// Type definitions for CP

import { BitIterator } from "./bit_iterator.cp";
import { Bzip2Decoder, Bzip2Error } from "./bzip2.cp";
export class Unbzip2Stream {
    allocator: std.mem.Allocator,
    bits: BitIterator,
    decoder: Bzip2Decoder,
    output: std.ArrayList(u8),
    block_size: u8,
    stream_crc: u32?,
    broken: bool,
    fn init(allocator: std.mem.Allocator): Unbzip2Stream;
    fn deinit(_: auto);
    fn decompressOne(_: auto): bool ! Bzip2Error;
    fn write(_: auto, data: &[]u8): void ! Bzip2Error;
    fn end(_: auto): void ! Bzip2Error;
    fn bytes(): &[]u8;
    fn toOwnedSlice(_: auto): []u8 ! Bzip2Error;
}

export fn decompress(allocator: std.mem.Allocator, compressed: &[]u8): []u8 ! Bzip2Error;
