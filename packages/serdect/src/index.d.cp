// Type definitions for CP

import { encodedLen, encodeLower, encodeUpper, decodeMixed } from "base16ct";
export enum Ordering {
    Less,
    Equal,
    Greater
}

export fn zeroizeBytes(buf: []u8);
export fn cmpByteSlices(a: &[]u8, b: &[]u8): Ordering;
export fn hashByteSlice(bytes: &[]u8): u64;
export class BufferSerializer {
    alloc: std.mem.Allocator,
    human_readable: bool,
    output: []u8,
    has_output: bool,
    fn init(alloc: std.mem.Allocator, human_readable: bool): BufferSerializer;
    fn isHumanReadable(): bool;
    fn serializeStr(_: auto, s: &[]u8): !void;
    fn serializeBytes(_: auto, bytes: &[]u8): !void;
    fn asSlice(): &[]u8;
    fn toOwnedSlice(_: auto): []u8;
    fn deinit(_: auto);
}

export class SliceDeserializer {
    input: &[]u8,
    human_readable: bool,
    fn init(input: &[]u8, human_readable: bool): SliceDeserializer;
    fn isHumanReadable(): bool;
    fn deserializeStr(): !&[]u8;
    fn deserializeBytes(): !&[]u8;
}

export fn encodeHexBuf(comptime UPPERCASE: bool, value: &[]u8, out: []u8): !&[]u8;
export fn serializeHex(comptime UPPERCASE: bool, value: &[]u8, serializer: auto): !void;
export fn commonSerializeHexLowerOrBin(value: &[]u8, serializer: auto): !void;
export fn commonSerializeHexUpperOrBin(value: &[]u8, serializer: auto): !void;
export class ExactLength {
    fn lengthCheck(buffer_length: usize, data_length: usize): bool;
    fn expecting(buf: []u8, data_type: &[]u8, data_length: usize): !&[]u8;
}

export class UpperBound {
    fn lengthCheck(buffer_length: usize, data_length: usize): bool;
    fn expecting(buf: []u8, data_type: &[]u8, data_length: usize): !&[]u8;
}

export fn visitStrIntoBuf(comptime LengthPolicy: type, hex_str: &[]u8, buffer: []u8): !&[]u8;
export fn visitBytesIntoBuf(comptime LengthPolicy: type, raw: &[]u8, buffer: []u8): !&[]u8;
export fn visitStrIntoAlloc(alloc: std.mem.Allocator, hex_str: &[]u8): ![]u8;
export fn arraySerializeHexLowerOrBin(value: &[]u8, serializer: auto): !void;
export fn arraySerializeHexUpperOrBin(value: &[]u8, serializer: auto): !void;
export fn arrayDeserializeHexOrBin(buffer: []u8, deserializer: auto): !&[]u8;
export fn ArrayHexOrBin(comptime N: usize, comptime UPPERCASE: bool): type;
export fn ArrayHexLowerOrBin(comptime N: usize): type;
export fn ArrayHexUpperOrBin(comptime N: usize): type;
export fn sliceSerializeHexLowerOrBin(value: &[]u8, serializer: auto): !void;
export fn sliceSerializeHexUpperOrBin(value: &[]u8, serializer: auto): !void;
export fn sliceDeserializeHexOrBin(buffer: []u8, deserializer: auto): !&[]u8;
export fn sliceDeserializeHexOrBinVec(alloc: std.mem.Allocator, deserializer: auto): ![]u8;
export fn SliceHexOrBin(comptime UPPERCASE: bool): type;
