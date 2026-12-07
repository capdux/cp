// Type definitions for CP

export error BaseXError { DecodeError, AlphabetTooShort, DuplicateAlphabetChar, NonAsciiAlphabet, InvalidUtf8 }

export class DecodeError {
    fn message(): &[]u8;
    fn display(allocator: std.mem.Allocator): ![]u8;
}

export fn isAscii(bytes: &[]u8): bool;
export fn validateUniqueBytes(alphabet: &[]u8): !void;
export fn validateUniqueChars(alphabet: &[]u21): !void;
export fn utf8ToCodepoints(allocator: std.mem.Allocator, s: &[]u8): ![]u21;
export fn codepointsRevToUtf8(allocator: std.mem.Allocator, cps: &[]u21): ![]u8;
export class BigUint {
    chunks: std.ArrayList(u32),
    allocator: std.mem.Allocator,
    fn withCapacity(allocator: std.mem.Allocator, capacity: usize): !BigUint;
    fn fromChunks(allocator: std.mem.Allocator, src: &[]u32): !BigUint;
    fn deinit(_: auto);
    fn divMod(_: auto, divider: u32): u32;
    fn mulAdd(_: auto, multiplicator: u32, addition: u32): !void;
    fn isZero(): bool;
    fn toBytesBe(allocator: std.mem.Allocator): ![]u8;
    fn fromBytesBe(allocator: std.mem.Allocator, bytes: &[]u8): !BigUint;
}

export fn powU32(base: u32, exp: u32): u32;
export fn encodeRawBytes(allocator: std.mem.Allocator, alpha: &[]u8, input: &[]u8): ![]u8;
export fn encodeRawChars(allocator: std.mem.Allocator, alpha: &[]u21, input: &[]u8): ![]u21;
export class U8Decoder {
    alphabet: &[]u8,
    lookup: [256]u8,
    fn new(alphabet: &[]u8): U8Decoder;
    fn carry(c: u8): u32?;
    fn decode(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
}

export class CharDecoder {
    alphabet: &[]u21,
    fn new(alphabet: &[]u21): CharDecoder;
    fn carry(c: u21): u32?;
    fn decode(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
}

export fn encodeBytes(allocator: std.mem.Allocator, alphabet: &[]u8, input: &[]u8): ![]u8;
export fn decodeBytes(allocator: std.mem.Allocator, alphabet: &[]u8, input: &[]u8): ![]u8;
export fn encode(allocator: std.mem.Allocator, alphabet: &[]u8, input: &[]u8): ![]u8;
export fn decode(allocator: std.mem.Allocator, alphabet: &[]u8, input: &[]u8): ![]u8;
