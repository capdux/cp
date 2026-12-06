// Type definitions for CP

export fn memcmp(buf1: &[]u8, pos1: usize, buf2: &[]u8, pos2: usize, num: usize): bool;
export class StreamSearch {
    allocator: std.mem.Allocator,
    maxMatches: usize,
    matches: usize,
    _cb: MatchCallback,
    _ctx: (&mut anyopaque)?,
    _lookbehindSize: usize,
    _needle: []u8,
    _bufPos: usize,
    _lookbehind: []u8,
    _occ: [256]usize,
    fn init(allocator: std.mem.Allocator, pattern: &[]u8, cb: MatchCallback, ctx: (&mut anyopaque)?): !StreamSearch;
    fn deinit(_: auto);
    fn reset(_: auto);
    fn push(_: auto, chunk: &[]u8, pos: usize): usize;
    fn flush(_: auto);
    fn destroy(_: auto);
    fn needle(): &[]u8;
    fn lookbehindSize(): usize;
    fn matchNeedle(data: &[]u8, start_pos: i64, match_len: usize): bool;
    fn feed(_: auto, data: &[]u8): usize;
}

