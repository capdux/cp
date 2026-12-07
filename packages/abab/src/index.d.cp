// Type definitions for CP

export fn atobLookup(chr: u8): u8?;
export fn btoaLookup(index: usize): u8?;
export fn isAsciiWhitespace(c: u8): bool;
export fn isBase64Char(c: u8): bool;
export fn atob(allocator: std.mem.Allocator, data: &[]u8): !([]u8)?;
export fn btoaBytes(allocator: std.mem.Allocator, data: &[]u8): ![]u8;
export fn btoaCodePoints(allocator: std.mem.Allocator, codepoints: &[]u21): !([]u8)?;
export fn btoa(allocator: std.mem.Allocator, s: &[]u8): !([]u8)?;
