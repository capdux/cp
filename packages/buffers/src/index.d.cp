// Type definitions for CP

export class BufferPos {
    buf: usize,
    offset: usize,
}

export class Buffers {
    allocator: std.mem.Allocator,
    buffers: std.ArrayList([]u8),
    length: usize,
    fn init(allocator: std.mem.Allocator): Buffers;
    fn fromSlices(allocator: std.mem.Allocator, bufs: &[]&[]u8): Buffers ! AnyErr;
    fn deinit(_: auto);
    fn totalLength(): usize;
    fn bufferCount(): usize;
    fn push(_: auto, buf: &[]u8): usize ! AnyErr;
    fn pushMany(_: auto, bufs: &[]&[]u8): usize ! AnyErr;
    fn unshift(_: auto, buf: &[]u8): usize ! AnyErr;
    fn unshiftMany(_: auto, bufs: &[]&[]u8): usize ! AnyErr;
    fn copy(dst: []u8, d_start: usize, start: usize?, end: usize?): usize ! AnyErr;
    fn splice(_: auto, start_idx: i64, how_many_opt: usize?, reps: &[]&[]u8): Buffers ! AnyErr;
    fn slice(start_opt: usize?, end_opt: usize?): []u8 ! AnyErr;
    fn pos(i: i64): BufferPos ! AnyErr;
    fn get(i: i64): u8 ! AnyErr;
    fn set(_: auto, i: i64, b: u8): u8 ! AnyErr;
    fn indexOf(needle: &[]u8, offset_opt: usize?): i64 ! AnyErr;
    fn toBuffer(): []u8 ! AnyErr;
    fn toString(encoding_opt: (&[]u8)?, start_opt: usize?, end_opt: usize?): []u8 ! AnyErr;
}

export fn createBuffers(allocator: std.mem.Allocator, bufs: &[]&[]u8): Buffers ! AnyErr;
