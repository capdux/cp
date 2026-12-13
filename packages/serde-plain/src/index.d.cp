// Type definitions for CP

export error SerdePlainError { ImpossibleSerialization, ImpossibleDeserialization, ParseError, InvalidUnit, InvalidEnumVariant, InvalidChar, CustomMessage, BufferTooSmall, OutOfMemory }

export enum ErrorKind {
    ImpossibleSerialization,
    ImpossibleDeserialization,
    Parse,
    Custom
}

export class Serializer {
    fn new(): Serializer;
    fn serializeBool(alloc: std.mem.Allocator, v: bool): []u8 ! SerdePlainError;
    fn serializeU8(alloc: std.mem.Allocator, v: u8): []u8 ! SerdePlainError;
    fn serializeU16(alloc: std.mem.Allocator, v: u16): []u8 ! SerdePlainError;
    fn serializeU32(alloc: std.mem.Allocator, v: u32): []u8 ! SerdePlainError;
    fn serializeU64(alloc: std.mem.Allocator, v: u64): []u8 ! SerdePlainError;
    fn serializeUsize(alloc: std.mem.Allocator, v: usize): []u8 ! SerdePlainError;
    fn serializeI8(alloc: std.mem.Allocator, v: i8): []u8 ! SerdePlainError;
    fn serializeI16(alloc: std.mem.Allocator, v: i16): []u8 ! SerdePlainError;
    fn serializeI32(alloc: std.mem.Allocator, v: i32): []u8 ! SerdePlainError;
    fn serializeI64(alloc: std.mem.Allocator, v: i64): []u8 ! SerdePlainError;
    fn serializeIsize(alloc: std.mem.Allocator, v: isize): []u8 ! SerdePlainError;
    fn serializeF32(alloc: std.mem.Allocator, v: f32): []u8 ! SerdePlainError;
    fn serializeF64(alloc: std.mem.Allocator, v: f64): []u8 ! SerdePlainError;
    fn serializeChar(alloc: std.mem.Allocator, cp: u21): []u8 ! SerdePlainError;
    fn serializeStr(alloc: std.mem.Allocator, v: &[]u8): []u8 ! SerdePlainError;
    fn serializeBytes(alloc: std.mem.Allocator, bytes: &[]u8): []u8 ! SerdePlainError;
    fn serializeUnit(alloc: std.mem.Allocator): []u8 ! SerdePlainError;
    fn serializeUnitStruct(alloc: std.mem.Allocator, name: &[]u8): []u8 ! SerdePlainError;
    fn serializeUnitVariant(alloc: std.mem.Allocator, name: &[]u8, variant_index: u32, variant: &[]u8): []u8 ! SerdePlainError;
    fn serializeNewtypeVariant(alloc: std.mem.Allocator, name: &[]u8, variant_index: u32, variant: &[]u8): []u8 ! SerdePlainError;
    fn serializeNone(alloc: std.mem.Allocator): []u8 ! SerdePlainError;
    fn serializeSeq(len: usize?): u0 ! SerdePlainError;
    fn serializeTuple(len: usize): u0 ! SerdePlainError;
    fn serializeTupleStruct(name: &[]u8, len: usize): u0 ! SerdePlainError;
    fn serializeTupleVariant(name: &[]u8, variant_index: u32, variant: &[]u8, len: usize): u0 ! SerdePlainError;
    fn serializeMap(len: usize?): u0 ! SerdePlainError;
    fn serializeStruct(name: &[]u8, len: usize): u0 ! SerdePlainError;
    fn serializeStructVariant(name: &[]u8, variant_index: u32, variant: &[]u8, len: usize): u0 ! SerdePlainError;
}

export fn toString(alloc: std.mem.Allocator, value: auto): []u8 ! SerdePlainError;
export fn toStringBuf(buf: []u8, value: auto): []u8 ! SerdePlainError;
export class SerializeResult {
    value: ([]u8)?,
    err: PlainError?,
    fn isOk(): bool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn toStringDetailed(alloc: std.mem.Allocator, value: auto): SerializeResult;
export class Deserializer {
    input: &[]u8,
    fn new(input: &[]u8): Deserializer;
    fn asStr(): &[]u8;
    fn deserializeAny(): &[]u8;
    fn deserializeBool(): bool ! SerdePlainError;
    fn deserializeI8(): i8 ! SerdePlainError;
    fn deserializeI16(): i16 ! SerdePlainError;
    fn deserializeI32(): i32 ! SerdePlainError;
    fn deserializeI64(): i64 ! SerdePlainError;
    fn deserializeIsize(): isize ! SerdePlainError;
    fn deserializeU8(): u8 ! SerdePlainError;
    fn deserializeU16(): u16 ! SerdePlainError;
    fn deserializeU32(): u32 ! SerdePlainError;
    fn deserializeU64(): u64 ! SerdePlainError;
    fn deserializeUsize(): usize ! SerdePlainError;
    fn deserializeF32(): f32 ! SerdePlainError;
    fn deserializeF64(): f64 ! SerdePlainError;
    fn deserializeChar(): u21 ! SerdePlainError;
    fn deserializeStr(): &[]u8;
    fn deserializeString(alloc: std.mem.Allocator): []u8 ! SerdePlainError;
    fn deserializeBytes(): &[]u8 ! SerdePlainError;
    fn deserializeByteBuf(): []u8 ! SerdePlainError;
    fn deserializeUnit(): void ! SerdePlainError;
    fn deserializeUnitStruct(name: &[]u8): void ! SerdePlainError;
    fn deserializeSeq(): u0 ! SerdePlainError;
    fn deserializeTuple(len: usize): u0 ! SerdePlainError;
    fn deserializeTupleStruct(name: &[]u8, len: usize): u0 ! SerdePlainError;
    fn deserializeMap(): u0 ! SerdePlainError;
    fn deserializeStruct(name: &[]u8): u0 ! SerdePlainError;
    fn deserializeIdentifier(): &[]u8;
    fn deserializeIgnoredAny(): &[]u8;
}

export fn fromStr(comptime T: type, s: &[]u8): T ! SerdePlainError;
export fn fromStrAlloc(comptime T: type, alloc: std.mem.Allocator, s: &[]u8): T ! SerdePlainError;
export fn DeserializeResult(comptime T: type): type;
export fn fromStrDetailed(comptime T: type, s: &[]u8): DeserializeResult(T);
export fn PlainCodec(comptime T: type): type;
export fn Stringified(comptime T: type): type;
export fn parseEnumIgnoreCase(comptime E: type, s: &[]u8): E ! SerdePlainError;
export fn enumToStr(val: auto): &[]u8;
export fn optionalToString(alloc: std.mem.Allocator, val: auto, default_str: &[]u8): []u8 ! SerdePlainError;
