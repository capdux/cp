// Type definitions for CP

export enum Encoding {
    Utf8,
    Ascii,
    Latin1,
    Hex,
    Base64
}

export class BufferView {
    buffer: &[]u8,
    byte_offset: usize,
    byte_length: usize,
}

export fn hexVal(c: u8): u8?;
export fn fromString(allocator: std.mem.Allocator, data: &[]u8, encoding: Encoding): []u8 ! ToBufferError;
export fn fromNumberArray(allocator: std.mem.Allocator, items: &[]f64): []u8 ! ToBufferError;
export fn toBuffer(allocator: std.mem.Allocator, input: BufferInput, encoding: Encoding): []u8 ! ToBufferError;
