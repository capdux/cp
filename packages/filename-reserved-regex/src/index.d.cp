// Type definitions for CP

export fn isReservedChar(c: u8): bool;
export fn hasFilenameReserved(input: &[]u8): bool;
export fn replaceFilenameReserved(alloc: std.mem.Allocator, input: &[]u8, replacement: &[]u8): ![]u8;
export fn isWindowsReservedName(input: &[]u8): bool;
