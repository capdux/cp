// Type definitions for CP

export class RepeatCache {
    alloc: std.mem.Allocator,
    cache: ([]u8)?,
    res: std.ArrayListUnmanaged(u8),
    fn init(alloc: std.mem.Allocator): RepeatCache;
    fn deinit(_: auto);
    fn repeat(_: auto, str: &[]u8, num_in: usize): ![]u8;
}

export fn repeat(alloc: std.mem.Allocator, str: &[]u8, num_in: usize): ![]u8;
