// Type definitions for CP

import { eqIgnoreCase } from "cap:ascii";
export enum Encoding {
    auto,
    buffer,
    string_enc,
    uint8array,
    array,
    object
}

export enum ChunkKind {
    buffer,
    uint8array,
    string_chunk,
    array,
    object
}

export fn parseEncoding(raw: (&[]u8)?): Encoding;
export class Chunk {
    kind: ChunkKind,
    bytes: &[]u8,
    items: &[]&[]u8,
    fn fromBuffer(data: &[]u8): Chunk;
    fn fromUint8Array(data: &[]u8): Chunk;
    fn fromString(data: &[]u8): Chunk;
    fn fromArray(items: &[]&[]u8): Chunk;
    fn fromObject(data: &[]u8): Chunk;
}

export class ConcatOptions {
    encoding: (&[]u8)?,
}

export class ConcatStream {
    allocator: std.mem.Allocator,
    encoding: Encoding,
    should_infer_encoding: bool,
    body: std.ArrayListUnmanaged(Chunk),
    finished: bool,
    fn init(allocator: std.mem.Allocator, opts: ConcatOptions): ConcatStream;
    fn deinit(_: auto);
    fn write(_: auto, chunk: Chunk): !void;
    fn writeBytes(_: auto, data: &[]u8): !void;
    fn writeString(_: auto, data: &[]u8): !void;
    fn writeUint8(_: auto, data: &[]u8): !void;
    fn writeArray(_: auto, items: &[]&[]u8): !void;
    fn inferEncoding(override: Chunk?): Encoding;
    fn getBodyBytes(_: auto, alloc: std.mem.Allocator): ![]u8;
    fn getBodyArray(_: auto, alloc: std.mem.Allocator): ![]&[]u8;
    fn getBodyObjects(_: auto): &[]Chunk;
}

export fn stringConcat(alloc: std.mem.Allocator, parts: &[]Chunk): ![]u8;
export fn bufferConcat(alloc: std.mem.Allocator, parts: &[]Chunk): ![]u8;
export fn u8Concat(alloc: std.mem.Allocator, parts: &[]Chunk): ![]u8;
export fn arrayConcat(alloc: std.mem.Allocator, parts: &[]Chunk): ![]&[]u8;
