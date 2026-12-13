// Type definitions for CP

export class ExtractedStrings {
    strings: [][]u8,
    bytes_consumed: usize,
    ascii_count: usize,
    utf8_count: usize,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn len(): usize;
    fn get(idx: usize): (&[]u8)?;
}

export fn isAllAscii(bytes: &[]u8): bool;
export fn isValidUtf8(bytes: &[]u8): bool;
export class Extractor {
    source: &[]u8,
    position: usize,
    end: usize,
    validate_utf8: bool,
    fn init(source: &[]u8, start: usize, length: usize): Extractor;
    fn remaining(): usize;
    fn readByte(_: auto): !u8;
    fn readU16BE(_: auto): !u16;
    fn readU32BE(_: auto): !u32;
    fn readStringSlice(_: auto): !(&[]u8)?;
}

export fn extractStrings(allocator: std.mem.Allocator, position: usize, size: usize, source: &[]u8): !ExtractedStrings;
export fn packStrings(allocator: std.mem.Allocator, strings: &[]&[]u8): ![]u8;
export fn isNativeAvailable(): bool;
export fn extractStringViews(allocator: std.mem.Allocator, position: usize, size: usize, source: &[]u8): ![]&[]u8;
export fn countPackedStrings(position: usize, size: usize, source: &[]u8): !usize;
export fn utf16LengthOfUtf8(bytes: &[]u8): usize;
