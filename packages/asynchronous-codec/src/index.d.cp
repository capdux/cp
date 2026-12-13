// Type definitions for CP

export error CodecError { InvalidUtf8, InvalidData, MaxLengthExceeded, UnexpectedEof, InvalidJson, InvalidCbor, WriteZero, Closed, OutOfMemory }

export class BytesMut {
    data: std.ArrayList(u8),
    head: usize,
    fn init(): BytesMut;
    fn withCapacity(allocator: std.mem.Allocator, cap: usize): !BytesMut;
    fn fromSlice(allocator: std.mem.Allocator, src: &[]u8): !BytesMut;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn readable(): &[]u8;
    fn readableMut(_: auto): []u8;
    fn len(): usize;
    fn isEmpty(): bool;
    fn capacity(): usize;
    fn clear(_: auto);
    fn compact(_: auto);
    fn reserve(_: auto, allocator: std.mem.Allocator, additional: usize): !void;
    fn extendFromSlice(_: auto, allocator: std.mem.Allocator, src: &[]u8): !void;
    fn putU8(_: auto, allocator: std.mem.Allocator, val: u8): !void;
    fn putU16Be(_: auto, allocator: std.mem.Allocator, val: u16): !void;
    fn putU32Be(_: auto, allocator: std.mem.Allocator, val: u32): !void;
    fn putU64Be(_: auto, allocator: std.mem.Allocator, val: u64): !void;
    fn advance(_: auto, count: usize);
    fn splitTo(_: auto, allocator: std.mem.Allocator, at: usize): ![]u8;
    fn splitOff(_: auto, allocator: std.mem.Allocator, at: usize): !BytesMut;
    fn toOwnedSlice(_: auto, allocator: std.mem.Allocator): ![]u8;
}

export class MemoryTransport {
    read_buf: std.ArrayList(u8),
    read_pos: usize,
    write_buf: std.ArrayList(u8),
    closed: bool,
    max_read_chunk: usize,
    max_write_chunk: usize,
    flushes: usize,
    fn init(): MemoryTransport;
    fn fromInput(allocator: std.mem.Allocator, input: &[]u8): !MemoryTransport;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn pushInput(_: auto, allocator: std.mem.Allocator, bytes: &[]u8): !void;
    fn loopbackWritten(_: auto, allocator: std.mem.Allocator): !void;
    fn written(): &[]u8;
    fn unread(): &[]u8;
    fn read(_: auto, dst: []u8): !usize;
    fn write(_: auto, allocator: std.mem.Allocator, src: &[]u8): !usize;
    fn flush(_: auto): !void;
    fn close(_: auto): !void;
}

export class LinesCodec {
    max_length: usize?,
    is_discarding: bool,
    fn new(): LinesCodec;
    fn newWithMaxLength(max_length: usize): LinesCodec;
    fn maxLength(): usize?;
    fn encode(_: auto, allocator: std.mem.Allocator, item: &[]u8, dst: &mut BytesMut): !void;
    fn decode(_: auto, allocator: std.mem.Allocator, src: &mut BytesMut): !([]u8)?;
    fn decodeEof(_: auto, allocator: std.mem.Allocator, src: &mut BytesMut): !([]u8)?;
}

export class BytesCodec {
    fn new(): BytesCodec;
    fn encode(_: auto, allocator: std.mem.Allocator, item: &[]u8, dst: &mut BytesMut): !void;
    fn decode(_: auto, allocator: std.mem.Allocator, src: &mut BytesMut): !([]u8)?;
    fn decodeEof(_: auto, allocator: std.mem.Allocator, src: &mut BytesMut): !([]u8)?;
}

export class LengthCodec {
    max_frame_len: usize?,
    fn new(): LengthCodec;
    fn withMaxFrameLen(max_frame_len: usize): LengthCodec;
    fn encode(_: auto, allocator: std.mem.Allocator, item: &[]u8, dst: &mut BytesMut): !void;
    fn decode(_: auto, allocator: std.mem.Allocator, src: &mut BytesMut): !([]u8)?;
    fn decodeEof(_: auto, allocator: std.mem.Allocator, src: &mut BytesMut): !([]u8)?;
}

export class JsonCodec {
    max_frame_len: usize?,
    fn new(): JsonCodec;
    fn withMaxFrameLen(max_frame_len: usize): JsonCodec;
    fn encode(_: auto, allocator: std.mem.Allocator, json_bytes: &[]u8, dst: &mut BytesMut): !void;
    fn decode(_: auto, allocator: std.mem.Allocator, src: &mut BytesMut): !([]u8)?;
    fn decodeEof(_: auto, allocator: std.mem.Allocator, src: &mut BytesMut): !([]u8)?;
}

export class CborCodec {
    max_frame_len: usize?,
    fn new(): CborCodec;
    fn withMaxFrameLen(max_frame_len: usize): CborCodec;
    fn encode(_: auto, allocator: std.mem.Allocator, cbor_item: &[]u8, dst: &mut BytesMut): !void;
    fn decode(_: auto, allocator: std.mem.Allocator, src: &mut BytesMut): !([]u8)?;
    fn decodeEof(_: auto, allocator: std.mem.Allocator, src: &mut BytesMut): !([]u8)?;
}

export enum Endianness {
    big,
    little
}

export class LengthDelimitedCodec {
    length_field_length: usize,
    length_field_offset: usize,
    length_adjustment: isize,
    num_skip: usize?,
    max_frame_length: usize,
    endianness: Endianness,
    fn new(): LengthDelimitedCodec;
    fn withLengthFieldLength(len: usize): LengthDelimitedCodec;
    fn withLittleEndian(): LengthDelimitedCodec;
    fn withMaxFrameLength(max_len: usize): LengthDelimitedCodec;
    fn headLen(): usize;
    fn encode(_: auto, allocator: std.mem.Allocator, item: &[]u8, dst: &mut BytesMut): !void;
    fn decode(_: auto, allocator: std.mem.Allocator, src: &mut BytesMut): !([]u8)?;
    fn decodeEof(_: auto, allocator: std.mem.Allocator, src: &mut BytesMut): !([]u8)?;
}

export fn Fuse(comptime T: type, comptime U: type): type;
export fn FramedParts(comptime T: type, comptime U: type): type;
export fn FramedRead(comptime T: type, comptime D: type): type;
export fn FramedWrite(comptime T: type, comptime E: type): type;
export fn Framed(comptime T: type, comptime U: type): type;
