// Type definitions for CP

export class Point {
    line: usize,
    column: usize,
    offset: usize,
}

export class Location {
    allocator: std.mem.Allocator,
    value: &[]u8,
    indices: std.ArrayListUnmanaged(usize),
    cr: usize,
    cr_init: bool,
    cr_eof: bool,
    lf: usize,
    lf_init: bool,
    lf_eof: bool,
    fn init(allocator: std.mem.Allocator, doc: &[]u8): Location;
    fn deinit(_: auto);
    fn lastIndex(): usize;
    fn indexOfByte(needle: u8, start_idx: usize): usize?;
    fn grow(_: auto): bool;
    fn toPoint(_: auto, offset: usize): Point?;
    fn toOffset(_: auto, point: Point): usize?;
    fn toOffsetLineCol(_: auto, line: usize, column: usize): usize?;
}

export fn location(allocator: std.mem.Allocator, doc: &[]u8): Location;
