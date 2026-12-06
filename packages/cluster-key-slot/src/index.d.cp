// Type definitions for CP

export fn crc16(bytes: &[]u8): u16;
export fn toUTF8Array(allocator: std.mem.Allocator, units: &[]u16): ![]u8;
export fn extractHashTag(key: &[]u8): &[]u8;
export fn generate(key: &[]u8): u16;
export fn calculate(key: &[]u8): u16;
export fn generateMulti(keys: &[]&[]u8): i32;
