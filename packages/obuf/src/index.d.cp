// Type definitions for CP

export fn readU16LEAt(buf: &[]u8, off: usize): u16;
export fn readU32LEAt(buf: &[]u8, off: usize): u32;
export fn signedInt8(num: u8): i8;
export fn signedInt16(num: u16): i16;
export fn signedInt24(num: u32): i32;
export fn signedInt32(num: u32): i32;
export class OffsetBuffer {
    allocator: std.mem.Allocator,
    offset: usize,
    size: usize,
    buffers: std.ArrayListUnmanaged([]const u8),
    fn init(allocator: std.mem.Allocator): OffsetBuffer;
    fn deinit(_: auto);
    fn shiftBuffers(_: auto, count: usize);
    fn isEmpty(): bool;
    fn clone(new_size: usize): !OffsetBuffer;
    fn toChunks(_: auto): ![]&[]u8;
    fn toString(_: auto): ![]u8;
    fn use(_: auto, buf: &[]u8, off: usize, n: usize): !void;
    fn push(_: auto, data: &[]u8): !void;
    fn has(n: usize): bool;
    fn skip(_: auto, n: usize);
    fn copy(target: []u8, target_off: usize, off: usize, n: usize): !void;
    fn take(_: auto, n: usize): ![]u8;
    fn peekUInt8(): u8;
    fn readUInt8(_: auto): u8;
    fn readUInt16LE(_: auto): u16;
    fn readUInt24LE(_: auto): u32;
    fn readUInt32LE(_: auto): u32;
    fn readUInt16BE(_: auto): u16;
    fn readUInt24BE(_: auto): u32;
    fn readUInt32BE(_: auto): u32;
    fn peekInt8(): i8;
    fn readInt8(_: auto): i8;
    fn readInt16BE(_: auto): i16;
    fn readInt16LE(_: auto): i16;
    fn readInt24BE(_: auto): i32;
    fn readInt24LE(_: auto): i32;
    fn readInt32BE(_: auto): i32;
    fn readInt32LE(_: auto): i32;
}

