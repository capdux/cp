// Type definitions for CP

export fn hexCodeToInt(c: u8, shift: u3): u8;
export fn findPercent(uri: &[]u8, start: usize): usize?;
export fn decodeURIComponent(allocator: std.mem.Allocator, uri: &[]u8): !([]u8)?;
export fn fastDecodeURIComponent(allocator: std.mem.Allocator, uri: &[]u8): !([]u8)?;
