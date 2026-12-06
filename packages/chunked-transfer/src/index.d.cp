// Type definitions for CP

import { Vec } from "cap:collections";
export error ChunkedError { InvalidInput, UnexpectedEof, ChunkSizeOverflow, BufferTooSmall }

export class DecoderError {
    message: string,
    fn description(): string;
    fn display(): string;
}

export trait ChunkRead {
    fn read(_: auto, buf: []u8): usize ! ChunkedError;
}

export trait ChunkWrite {
    fn write(_: auto, data: &[]u8): usize ! ChunkedError;
    fn flush(_: auto): !ChunkedError;
}

export class SliceReader implements ChunkRead {
    data: &[]u8,
    pos: usize,
    fn init(data: &[]u8): SliceReader;
    fn remaining(): usize;
    fn nextByte(_: auto): u8?;
    fn read(_: auto, buf: []u8): usize ! ChunkedError;
}

export fn isAsciiWhitespace(b: u8): bool;
export fn hexDigitValue(b: u8): u8?;
export fn parseHexChunkSize(bytes: &[]u8): usize ! ChunkedError;
export fn formatHexHeader(value: usize, out: []u8): usize;
export class Decoder implements ChunkRead {
    source: SliceReader,
    remaining_chunks_size: usize?,
    eof: bool,
    fn init(encoded: &[]u8): Decoder;
    fn fromReader(source: SliceReader): Decoder;
    fn remainingChunksSize(): usize?;
    fn intoInner(): SliceReader;
    fn getRef(): SliceReader;
    fn readChunkSize(_: auto): usize ! ChunkedError;
    fn readCarriageReturn(_: auto): !ChunkedError;
    fn readLineFeed(_: auto): !ChunkedError;
    fn read(_: auto, buf: []u8): usize ! ChunkedError;
    fn readToEnd(_: auto, out: &mut []u8): usize ! ChunkedError;
}

export class Encoder implements ChunkWrite {
    output: []u8,
    chunks_size: usize,
    buffer: []u8,
    flush_after_write: bool,
    finished: bool,
    fn init(): Encoder;
    fn withChunksSize(chunks: usize): Encoder;
    fn withFlushAfterWrite(): Encoder;
    fn isBufferEmpty(): bool;
    fn bufferLen(): usize;
    fn asBytes(): &[]u8;
    fn send(_: auto): !ChunkedError;
    fn write(_: auto, data: &[]u8): usize ! ChunkedError;
    fn writeAll(_: auto, data: &[]u8): !ChunkedError;
    fn flush(_: auto): !ChunkedError;
    fn finish(_: auto): !ChunkedError;
    fn deinit(_: auto);
}

export fn encodeChunked(data: &[]u8, chunk_size: usize): []u8 ! ChunkedError;
export fn decodeChunked(encoded: &[]u8): []u8 ! ChunkedError;
