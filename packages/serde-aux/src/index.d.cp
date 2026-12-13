// Type definitions for CP

export enum SerdeAuxErrorKind {
    None,
    InvalidType,
    InvalidNumber,
    InvalidBool,
    InvalidTimestamp,
    InvalidEnumValue,
    MissingField,
    ParseJsonFailed,
    Overflow,
    OutOfMemory,
    Custom
}

export class SerdeAuxError {
    kind: SerdeAuxErrorKind,
    detail: &[]u8,
    fn ok(): SerdeAuxError;
    fn invalidType(msg: &[]u8): SerdeAuxError;
    fn invalidNumber(msg: &[]u8): SerdeAuxError;
    fn invalidBool(msg: &[]u8): SerdeAuxError;
    fn invalidTimestamp(msg: &[]u8): SerdeAuxError;
    fn invalidEnumValue(msg: &[]u8): SerdeAuxError;
    fn missingField(msg: &[]u8): SerdeAuxError;
    fn parseJsonFailed(msg: &[]u8): SerdeAuxError;
    fn overflow(msg: &[]u8): SerdeAuxError;
    fn outOfMemory(): SerdeAuxError;
    fn custom(msg: &[]u8): SerdeAuxError;
    fn isOk(): bool;
    fn message(): &[]u8;
}

export fn AuxResult(comptime T: type): type;
export fn boolTrue(): bool;
export fn boolFalse(): bool;
export fn defaultU8(comptime V: u8): u8;
export fn defaultU16(comptime V: u16): u16;
export fn defaultU32(comptime V: u32): u32;
export fn defaultU64(comptime V: u64): u64;
export fn defaultUsize(comptime V: usize): usize;
export fn defaultI8(comptime V: i8): i8;
export fn defaultI16(comptime V: i16): i16;
export fn defaultI32(comptime V: i32): i32;
export fn defaultI64(comptime V: i64): i64;
export fn defaultIsize(comptime V: isize): isize;
export fn defaultF32(comptime V: f32): f32;
export fn defaultF64(comptime V: f64): f64;
export fn defaultBool(comptime V: bool): bool;
export fn defaultStr(comptime V: &[]u8): &[]u8;
export class TimestampUtc {
    secs: i64,
    nanos: u32,
    fn fromTimestamp(secs: i64, nanos: u32): TimestampUtc;
    fn fromSecondsF64(seconds: f64): TimestampUtc;
    fn fromMillisI64(ms: i64): TimestampUtc;
    fn fromMillisF64(ms: f64): TimestampUtc;
    fn timestamp(): i64;
    fn timestampMillis(): i64;
    fn timestampMicros(): i64;
    fn subsecMillis(): u32;
    fn subsecNanos(): u32;
    fn eq(other: TimestampUtc): bool;
    fn formatRfc3339(buf: &mut [32]u8): &[]u8;
}

export class OwnedString {
    allocator: std.mem.Allocator?,
    data: &[]u8,
    owned_buf: std.ArrayListUnmanaged(u8),
    fn borrowed(s: &[]u8): OwnedString;
    fn fromOwned(allocator: std.mem.Allocator, buf: std.ArrayListUnmanaged(u8)): OwnedString;
    fn deinit(_: auto);
    fn asSlice(): &[]u8;
    fn len(): usize;
}

export fn parseNumberStr(comptime T: type, raw: &[]u8): AuxResult(T);
export fn convertF64ToNumber(comptime T: type, num: f64): AuxResult(T);
export fn deserializeNumberFromString(comptime T: type, val: JsonValue): AuxResult(T);
export fn deserializeNumberFromJson(comptime T: type, allocator: std.mem.Allocator, json_src: &[]u8): AuxResult(T);
export fn deserializeOptionNumberFromString(comptime T: type, val: JsonValue): AuxResult(T?);
export fn deserializeBoolFromAnything(val: JsonValue): AuxResult(bool);
export fn deserializeBoolFromJson(allocator: std.mem.Allocator, json_src: &[]u8): AuxResult(bool);
export fn formatNumberToString(allocator: std.mem.Allocator, num: f64): AuxResult(OwnedString);
export fn deserializeStringFromNumber(allocator: std.mem.Allocator, val: JsonValue): AuxResult(OwnedString);
export fn deserializeDatetimeUtcFromMilliseconds(val: JsonValue): AuxResult(TimestampUtc);
export fn deserializeDatetimeUtcFromSeconds(val: JsonValue): AuxResult(TimestampUtc);
export fn deserializeJsonPrimitive(comptime T: type, val: JsonValue): AuxResult(T);
export fn deserializeDefaultFromNull(comptime T: type, val: JsonValue, default_val: T): AuxResult(T);
export fn deserializeDefaultFromEmptyObject(comptime T: type, val: JsonValue, default_val: T): AuxResult(T);
export fn deserializeToTypeOrFallback(comptime T: type, val: JsonValue, fallback_fn: &() => T): T;
export fn deserializeToTypeOrNone(comptime T: type, val: JsonValue): T?;
export fn TypeOrLossyString(comptime T: type): type;
export fn deserializeToTypeOrStringLossy(comptime T: type, allocator: std.mem.Allocator, val: JsonValue): TypeOrLossyString(T);
export enum PatternKind {
    Byte,
    Str,
    Pred,
    Multiple
}

export class Pattern {
    kind: PatternKind,
    byte_val: u8,
    str_val: &[]u8,
    pred_fn: (&(u8) => bool)?,
    multi: &[]Pattern,
    fn fromByte(c: u8): Pattern;
    fn fromStr(s: &[]u8): Pattern;
    fn fromPred(p: &(u8) => bool): Pattern;
    fn fromMultiple(patterns: &[]Pattern): Pattern;
    fn splitInto(allocator: std.mem.Allocator, input: &[]u8, out: &mut std.ArrayListUnmanaged([]const u8)): bool;
}

export fn VecResult(comptime T: type): type;
export class StringOrVecToVec {
    separator: Pattern,
    skip_empty: bool,
    trim_parts: bool,
    fn default(): StringOrVecToVec;
    fn withSeparator(sep: Pattern): StringOrVecToVec;
    fn setSkipEmpty(_: auto, skip: bool): &mut StringOrVecToVec;
    fn setTrimParts(_: auto, do_trim: bool): &mut StringOrVecToVec;
    fn deserializeStrings(allocator: std.mem.Allocator, val: JsonValue): AuxResult(VecResult([]const u8));
    fn deserializeNumbers(comptime T: type, allocator: std.mem.Allocator, val: JsonValue): AuxResult(VecResult(T));
    fn deserializeWithParser(comptime T: type, allocator: std.mem.Allocator, val: JsonValue, parser_fn: &(&[]u8) => AuxResult(T)): AuxResult(VecResult(T));
}

export fn deserializeVecFromStringOrVec(comptime T: type, allocator: std.mem.Allocator, val: JsonValue): AuxResult(VecResult(T));
export fn strSlicesEq(a: &[]u8, b: &[]u8): bool;
export fn getFieldCaseInsensitive(obj: JsonValue, field_name: &[]u8): JsonValue?;
export fn countFieldCaseInsensitive(obj: JsonValue, field_name: &[]u8): usize;
export fn hasFieldCaseInsensitive(obj: JsonValue, field_name: &[]u8): bool;
export fn deserializeStructCaseInsensitive(comptime T: type, obj: JsonValue): AuxResult(T);
export fn deserializeStructCaseInsensitiveFromJson(comptime T: type, allocator: std.mem.Allocator, json_src: &[]u8): AuxResult(T);
export fn enumFromI64(comptime E: type, raw: i64): AuxResult(E);
export fn deserializeEnumFromNumber(comptime E: type, val: JsonValue): AuxResult(E);
export fn deserializeEnumFromNumberOrName(comptime E: type, val: JsonValue): AuxResult(E);
export fn serializeEnumToNumber(comptime E: type, v: E): i64;
export fn deserializeEnumFromJson(comptime E: type, allocator: std.mem.Allocator, json_src: &[]u8): AuxResult(E);
export fn serdeIntrospect(comptime T: type): &[]&[]u8;
export fn serdeFieldCount(comptime T: type): usize;
export fn serdeHasField(comptime T: type, name: &[]u8): bool;
export fn serdeHasFieldIgnoreCase(comptime T: type, name: &[]u8): bool;
export fn serdeFieldIndex(comptime T: type, name: &[]u8): usize?;
export fn getDefaultSerdeRecord(comptime T: type): T;
export fn fieldNumberFromString(comptime T: type, obj: JsonValue, key: &[]u8): AuxResult(T);
export fn fieldOptionNumberFromString(comptime T: type, obj: JsonValue, key: &[]u8): AuxResult(T?);
export fn fieldBoolFromAnything(obj: JsonValue, key: &[]u8): AuxResult(bool);
export fn fieldBoolOrDefault(obj: JsonValue, key: &[]u8, default_val: bool): AuxResult(bool);
export fn fieldStringFromNumber(allocator: std.mem.Allocator, obj: JsonValue, key: &[]u8): AuxResult(OwnedString);
export fn fieldDefaultFromNull(comptime T: type, obj: JsonValue, key: &[]u8, default_val: T): AuxResult(T);
export fn fieldDefaultFromEmptyObject(comptime T: type, obj: JsonValue, key: &[]u8, default_val: T): AuxResult(T);
export fn fieldDatetimeFromMillis(obj: JsonValue, key: &[]u8): AuxResult(TimestampUtc);
export fn fieldDatetimeFromSeconds(obj: JsonValue, key: &[]u8): AuxResult(TimestampUtc);
export fn fieldVecFromStringOrVec(comptime T: type, allocator: std.mem.Allocator, obj: JsonValue, key: &[]u8): AuxResult(VecResult(T));
export fn fieldToTypeOrNone(comptime T: type, obj: JsonValue, key: &[]u8): T?;
export fn fieldEnumFromNumber(comptime E: type, obj: JsonValue, key: &[]u8): AuxResult(E);
export fn fieldNumberFromStringIgnoreCase(comptime T: type, obj: JsonValue, key: &[]u8): AuxResult(T);
export fn fieldBoolFromAnythingIgnoreCase(obj: JsonValue, key: &[]u8): AuxResult(bool);
