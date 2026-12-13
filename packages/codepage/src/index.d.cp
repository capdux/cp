// Type definitions for CP

export class EncodeOptions {
    strict: bool,
    replacement: u8,
}

export class CodepageAlias {
    name: &[]u8,
    cp: u32,
}

export fn lookupSbcsTable(cp: u32): (&[256]u16)?;
export fn hascp(cp: u32): bool;
export fn resolveCodepageName(name: &[]u8): u32?;
export fn sbcsDecode(alloc: std.mem.Allocator, table: &[256]u16, data: &[]u8): ![]u8;
export fn sbcsEncode(alloc: std.mem.Allocator, table: &[256]u16, utf8_str: &[]u8, opts: EncodeOptions): ![]u8;
export fn decode(alloc: std.mem.Allocator, cp: u32, data: &[]u8): ![]u8;
export fn encode(alloc: std.mem.Allocator, cp: u32, utf8_str: &[]u8, opts: EncodeOptions): ![]u8;
export fn decodeByName(alloc: std.mem.Allocator, name: &[]u8, data: &[]u8): ![]u8;
export fn encodeByName(alloc: std.mem.Allocator, name: &[]u8, utf8_str: &[]u8, opts: EncodeOptions): ![]u8;
export fn isUtfCodepage(cp: u32): bool;
export fn decodeUtf8(alloc: std.mem.Allocator, data: &[]u8): ![]u8;
export fn encodeUtf8(alloc: std.mem.Allocator, utf8_str: &[]u8): ![]u8;
export fn decodeUtf16(alloc: std.mem.Allocator, data: &[]u8, big_endian: bool): ![]u8;
export fn encodeUtf16(alloc: std.mem.Allocator, utf8_str: &[]u8, big_endian: bool): ![]u8;
export fn decodeUtf32(alloc: std.mem.Allocator, data: &[]u8, big_endian: bool): ![]u8;
export fn encodeUtf32(alloc: std.mem.Allocator, utf8_str: &[]u8, big_endian: bool): ![]u8;
export fn decodeUsAscii(alloc: std.mem.Allocator, data: &[]u8): ![]u8;
export fn encodeUsAscii(alloc: std.mem.Allocator, utf8_str: &[]u8, replacement: u8): ![]u8;
export fn decodeUtf7(alloc: std.mem.Allocator, data: &[]u8): ![]u8;
export fn encodeUtf7(alloc: std.mem.Allocator, utf8_str: &[]u8): ![]u8;
export class DbcsPair {
    bytes: u16,
    unicode: u16,
}

export fn isDbcsCodepage(cp: u32): bool;
export fn decodeDbcs(alloc: std.mem.Allocator, cp: u32, data: &[]u8): ![]u8;
export fn encodeDbcs(alloc: std.mem.Allocator, cp: u32, utf8_str: &[]u8, replacement: u8): ![]u8;
