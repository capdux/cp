// Type definitions for CP

export fn encodeHexInto(raw_bytes: &[]u8, out: []u8): usize;
export fn uniqueStringBuf(): [32]u8;
export fn uniqueStringInto(out: []u8): []u8;
export fn uniqueString(allocator: std.mem.Allocator): ![]u8;
export fn uniqueStringWithLength(allocator: std.mem.Allocator, length: usize): ![]u8;
export fn uniqueStringFromBytes(allocator: std.mem.Allocator, raw_bytes: &[]u8, length: usize): ![]u8;
export fn isValidUniqueString(value: &[]u8): bool;
