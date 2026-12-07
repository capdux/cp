// Type definitions for CP

export class WBuf {
    allocator: std.mem.Allocator,
    buffers: std.ArrayListUnmanaged([]u8),
    to_reserve: usize,
    size: usize,
    max_size: usize,
    avail: usize,
    last: ([]u8)?,
    offset: usize,
    slice_queue: std.ArrayListUnmanaged([]u8),
    slice_queue_head: usize,
    force_reserve: bool,
    reserve_rate: usize,
    owns_buffers: bool,
    fn init(allocator: std.mem.Allocator): WBuf;
    fn deinit(_: auto);
    fn reserve(_: auto, n: usize);
    fn ensure(_: auto, n: usize): void ! WBufError;
    fn next(_: auto): void ! WBufError;
    fn rangeCheck(_: auto): void ! WBufError;
    fn move(_: auto, n: usize): void ! WBufError;
    fn slice(_: auto, start: usize, end: usize): WBuf ! WBufError;
    fn skip(_: auto, n: usize): WBuf ! WBufError;
    fn write(_: auto, str: &[]u8): void ! WBufError;
    fn writeUtf16(_: auto, codes: &[]u16): void ! WBufError;
    fn copyFrom(_: auto, buf: &[]u8, start: usize?, end: usize?): void ! WBufError;
    fn writeUInt8(_: auto, v: u8): void ! WBufError;
    fn writeUInt16BE(_: auto, v: u16): void ! WBufError;
    fn writeUInt24BE(_: auto, v: u32): void ! WBufError;
    fn writeUInt32BE(_: auto, v: u32): void ! WBufError;
    fn writeUInt16LE(_: auto, num: u16): void ! WBufError;
    fn writeUInt24LE(_: auto, num: u32): void ! WBufError;
    fn writeUInt32LE(_: auto, num: u32): void ! WBufError;
    fn render(allocator: std.mem.Allocator): []&[]u8 ! WBufError;
    fn renderFlat(allocator: std.mem.Allocator): []u8 ! WBufError;
    fn writeInt8(_: auto, num: i8): void ! WBufError;
    fn writeInt16LE(_: auto, num: i16): void ! WBufError;
    fn writeInt16BE(_: auto, num: i16): void ! WBufError;
    fn writeInt24LE(_: auto, num: i32): void ! WBufError;
    fn writeInt24BE(_: auto, num: i32): void ! WBufError;
    fn writeInt32LE(_: auto, num: i32): void ! WBufError;
    fn writeInt32BE(_: auto, num: i32): void ! WBufError;
    fn writeComb(_: auto, byte_size: u8, endian: Endian, value: u32): void ! WBufError;
}

