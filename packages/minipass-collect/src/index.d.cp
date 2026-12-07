// Type definitions for CP

import { MinipassStream } from "../../minipass/src/index.cp";
export class Collect {
    stream: MinipassStream,
    alloc: std.mem.Allocator,
    chunks: std.ArrayList(u8),
    length: usize,
    fn init(alloc: std.mem.Allocator): Collect;
    fn deinit(_: auto);
    fn write(_: auto, chunk: &[]u8): !bool;
    fn end(_: auto, final_chunk: (&[]u8)?): !void;
    fn read(_: auto, out: []u8): usize;
    fn data(): &[]u8;
    fn isEnded(): bool;
}

export class CollectPassThrough {
    stream: MinipassStream,
    alloc: std.mem.Allocator,
    chunks: std.ArrayList(u8),
    length: usize,
    on_collect: CollectCallback?,
    fn init(alloc: std.mem.Allocator, on_collect: CollectCallback?): CollectPassThrough;
    fn deinit(_: auto);
    fn write(_: auto, chunk: &[]u8): !bool;
    fn end(_: auto, final_chunk: (&[]u8)?): !&[]u8;
    fn read(_: auto, out: []u8): usize;
    fn data(): &[]u8;
}

