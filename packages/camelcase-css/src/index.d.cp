// Type definitions for CP

export fn isWordChar(ch: u8): bool;
export fn toLowerAscii(ch: u8): u8;
export fn toUpperAscii(ch: u8): u8;
export fn eqlLowerAscii(input: &[]u8, lower_literal: &[]u8): bool;
export fn startsWithLowerAscii(input: &[]u8, lower_prefix: &[]u8): bool;
export fn camelCaseCssBuf(property: &[]u8, out: []u8): &[]u8;
export fn camelCaseCss(allocator: std.mem.Allocator, property: &[]u8): ![]u8;
export fn camelCaseCSS(allocator: std.mem.Allocator, property: &[]u8): ![]u8;
