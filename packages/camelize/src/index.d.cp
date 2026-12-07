// Type definitions for CP

export fn isWordChar(c: u8): bool;
export fn camelCase(alloc: std.mem.Allocator, str: &[]u8): ![]u8;
export fn walk(alloc: std.mem.Allocator, val: std.json.Value): !std.json.Value;
export fn camelize(alloc: std.mem.Allocator, val: std.json.Value): !std.json.Value;
