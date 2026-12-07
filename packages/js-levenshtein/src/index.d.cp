// Type definitions for CP

export fn minStep(d0: usize, d1: usize, d2: usize, bx: usize, ay: usize): usize;
export fn levenshtein(alloc: std.mem.Allocator, a_in: &[]u8, b_in: &[]u8): !usize;
