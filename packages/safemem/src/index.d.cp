// Type definitions for CP

export fn idxCheck(slice_len: usize, idx: usize);
export fn lenCheck(slice_len: usize, start: usize, count: usize);
export fn copyOver(slice: []T, src_idx: usize, dest_idx: usize, count: usize);
export fn tryCopyOver(slice: []T, src_idx: usize, dest_idx: usize, count: usize): !void;
export fn writeBytes(slice: []u8, byte: u8);
export fn prepend(alloc: std.mem.Allocator, elems: &[]T, vec: &mut std.ArrayList(T)): !void;
