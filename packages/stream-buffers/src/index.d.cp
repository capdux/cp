// Type definitions for CP

export enum Encoding {
    Utf8,
    Ascii,
    Latin1,
    Hex,
    Base64
}

export fn decodeString(allocator: std.mem.Allocator, data: &[]u8, encoding: Encoding): ![]u8;
export fn encodeBytes(allocator: std.mem.Allocator, raw: &[]u8, encoding: Encoding): ![]u8;
export fn calcNewCapacity(current_cap: usize, current_len: usize, incoming_size: usize, increment_amount: usize): usize;
export fn growBuffer(allocator: std.mem.Allocator, buf: &mut []u8, len: usize, incoming: usize, inc: usize): !void;
export class ReadableStreamBufferOptions {
    frequency: u64,
    chunkSize: usize,
    initialSize: usize,
    incrementAmount: usize,
}

export class ReadableStreamBuffer {
    allocator: std.mem.Allocator,
    buffer: []u8,
    len: usize,
    stopped: bool,
    frequency: u64,
    chunkSize: usize,
    incrementAmount: usize,
    allow_push: bool,
    eof_pushed: bool,
    fn init(allocator: std.mem.Allocator, opts: ReadableStreamBufferOptions): !ReadableStreamBuffer;
    fn deinit(_: auto);
    fn size(): usize;
    fn maxSize(): usize;
    fn isStopped(): bool;
    fn isEnded(): bool;
    fn put(_: auto, data: &[]u8): !void;
    fn putEncoded(_: auto, data: &[]u8, encoding: Encoding): !void;
    fn stop(_: auto): !void;
    fn readChunk(_: auto): !([]u8)?;
    fn readAll(_: auto): !([]u8)?;
}

export class WritableStreamBufferOptions {
    initialSize: usize,
    incrementAmount: usize,
}

export class WritableStreamBuffer {
    allocator: std.mem.Allocator,
    buffer: []u8,
    len: usize,
    incrementAmount: usize,
    fn init(allocator: std.mem.Allocator, opts: WritableStreamBufferOptions): !WritableStreamBuffer;
    fn deinit(_: auto);
    fn size(): usize;
    fn maxSize(): usize;
    fn write(_: auto, chunk: &[]u8): !void;
    fn writeEncoded(_: auto, data: &[]u8, encoding: Encoding): !void;
    fn getContents(_: auto, length: usize?): !([]u8)?;
    fn getContentsAsString(_: auto, encoding: Encoding, length: usize?): !([]u8)?;
}

