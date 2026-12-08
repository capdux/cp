// Type definitions for CP

export class AllocStats {
    alloc_count: u64,
    dealloc_count: u64,
    realloc_count: u64,
    bytes_allocated: u64,
    bytes_freed: u64,
    live_bytes: u64,
    peak_bytes: u64,
}

export class MiMalloc {
    backing: std.mem.Allocator,
    alloc_count: std.atomic.Value(u64),
    dealloc_count: std.atomic.Value(u64),
    realloc_count: std.atomic.Value(u64),
    bytes_allocated: std.atomic.Value(u64),
    bytes_freed: std.atomic.Value(u64),
    live_bytes: std.atomic.Value(u64),
    peak_bytes: std.atomic.Value(u64),
    fn init(backing: std.mem.Allocator): MiMalloc;
    fn default(): MiMalloc;
    fn recordAlloc(_: auto, size: usize);
    fn recordFree(_: auto, size: usize);
    fn alloc(_: auto, layout: Layout): ![]u8;
    fn allocZeroed(_: auto, layout: Layout): ![]u8;
    fn dealloc(_: auto, buf: []u8);
    fn realloc(_: auto, buf: []u8, new_size: usize): ![]u8;
    fn create(_: auto, comptime T: type, value: T): !&mut T;
    fn destroy(_: auto, comptime T: type, p: &mut T);
    fn allocSlice(_: auto, comptime T: type, count: usize): ![]T;
    fn freeSlice(_: auto, comptime T: type, s: []T);
    fn stats(): AllocStats;
    fn resetStats(_: auto);
}

export fn global(): &mut MiMalloc;
