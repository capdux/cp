// Type definitions for CP

export fn toInt32(x: f64): i32;
export fn hashText(str: &[]u8): f64;
export fn colorValue(str: &[]u8): u32;
export fn hexBuf(str: &[]u8): [7]u8;
export fn hex(allocator: std.mem.Allocator, str: &[]u8): ![]u8;
export fn textHex(allocator: std.mem.Allocator, str: &[]u8): ![]u8;
