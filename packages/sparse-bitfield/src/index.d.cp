// Type definitions for CP

export class Options {
    page_offset: usize,
    page_size: usize,
    track_updates: bool,
    buffer: (&[]u8)?,
}

export class Page {
    offset: usize,
    buffer: []u8,
    updated: bool,
}

export class Bitfield {
    allocator: std.mem.Allocator,
    page_offset: usize,
    page_size: usize,
    page_mask: usize,
    page_count: usize,
    byte_length: usize,
    length: usize,
    track_updates: bool,
    pages: std.AutoHashMap(usize, Page),
    fn init(allocator: std.mem.Allocator, opts: Options): Bitfield ! BitfieldError;
    fn deinit(_: auto);
    fn getOrCreatePage(_: auto, index: usize): !&mut Page;
    fn get(i: usize): bool;
    fn getByte(i: usize): u8;
    fn set(_: auto, i: usize, v: bool): !bool;
    fn setByte(_: auto, i: usize, b: u8): !bool;
    fn toBuffer(allocator: std.mem.Allocator): ![]u8;
}

export fn powerOfTwo(x: usize): bool;
