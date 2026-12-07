// Type definitions for CP

import { FD, pread, pwrite, close } from "cap:sys";
export class SlicerOptions {
    auto_close: bool,
    max_chunk_size: usize,
}

export class StreamOptions {
    start: u64,
    end: u64?,
    high_water_mark: usize,
}

export class FdSlicer {
    fd: FD,
    ref_count: i64,
    auto_close: bool,
    closed: bool,
    on_close: CloseCallback?,
    fn init(fd: FD, options: SlicerOptions): FdSlicer;
    fn read(_: auto, buffer: []u8, offset: usize, length: usize, position: u64): !usize;
    fn write(_: auto, buffer: &[]u8, offset: usize, length: usize, position: u64): !usize;
    fn createReadStream(_: auto, options: StreamOptions): FdReadStream;
    fn createWriteStream(_: auto, options: StreamOptions): FdWriteStream;
    fn ref(_: auto);
    fn unref(_: auto): !void;
}

export class FdReadStream {
    context: &mut FdSlicer,
    start: u64,
    end_offset: u64?,
    pos: u64,
    high_water_mark: usize,
    destroyed: bool,
    fn init(context: &mut FdSlicer, options: StreamOptions): FdReadStream;
    fn readChunk(_: auto, allocator: std.mem.Allocator, max_bytes: usize): !([]u8)?;
    fn readAll(_: auto, allocator: std.mem.Allocator): ![]u8;
    fn destroy(_: auto);
}

export class FdWriteStream {
    context: &mut FdSlicer,
    start: u64,
    end_offset: u64?,
    pos: u64,
    bytes_written: u64,
    progress_count: usize,
    destroyed: bool,
    fn init(context: &mut FdSlicer, options: StreamOptions): FdWriteStream;
    fn writeChunk(_: auto, data: &[]u8): !usize;
    fn finish(_: auto);
    fn destroy(_: auto);
}

export class BufferSlicer {
    buffer: []u8,
    ref_count: i64,
    max_chunk_size: usize,
    fn init(buffer: []u8, options: SlicerOptions): BufferSlicer;
    fn read(_: auto, dst: []u8, offset: usize, length: usize, position: usize): usize;
    fn write(_: auto, src: &[]u8, offset: usize, length: usize, position: usize): usize;
    fn createReadStream(_: auto, options: StreamOptions): BufferReadStream;
    fn createWriteStream(_: auto, options: StreamOptions): BufferWriteStream;
    fn ref(_: auto);
    fn unref(_: auto): !void;
}

export class BufferReadStream {
    slicer: &mut BufferSlicer,
    start: usize,
    end_offset: usize,
    pos: usize,
    destroyed: bool,
    fn readChunk(_: auto): (&[]u8)?;
    fn destroy(_: auto);
}

export class BufferWriteStream {
    slicer: &mut BufferSlicer,
    start: usize,
    end_offset: usize,
    pos: usize,
    bytes_written: usize,
    progress_count: usize,
    destroyed: bool,
    fn writeChunk(_: auto, data: &[]u8): !usize;
    fn destroy(_: auto);
}

export fn createFromFd(fd: FD, options: SlicerOptions): FdSlicer;
export fn createFromBuffer(buffer: []u8, options: SlicerOptions): BufferSlicer;
