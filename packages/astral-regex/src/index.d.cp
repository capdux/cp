// Type definitions for CP

export class Options {
    exact: bool,
}

export class AstralMatch {
    start: usize,
    end: usize,
    codepoint: u21,
    slice: &[]u8,
}

export fn isAstralCodePoint(cp: u32): bool;
export fn isHighSurrogate(unit: u16): bool;
export fn isLowSurrogate(unit: u16): bool;
export fn isSurrogatePair(high: u16, low: u16): bool;
export fn decodeSurrogatePair(high: u16, low: u16): u21?;
export fn encodeSurrogatePair(cp: u21): [2]u16?;
export fn decodeAstralUtf8At(input: &[]u8, pos: usize): u21?;
export class AstralRegex {
    exact: bool,
    fn init(options: Options): AstralRegex;
    fn pattern(): &[]u8;
    fn flags(): &[]u8;
    fn testStr(input: &[]u8): bool;
    fn testUtf16(units: &[]u16): bool;
    fn matchAll(allocator: std.mem.Allocator, input: &[]u8): ![]AstralMatch;
    fn matchUtf16(allocator: std.mem.Allocator, units: &[]u16): ![]usize;
    fn count(input: &[]u8): usize;
    fn replaceAll(allocator: std.mem.Allocator, input: &[]u8, replacement: &[]u8): ![]u8;
}

export fn astralRegex(options: Options): AstralRegex;
export fn hasAstral(input: &[]u8): bool;
export fn isExactAstral(input: &[]u8): bool;
