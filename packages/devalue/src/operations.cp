// devalue/src/operations.cp — Default stringify and parse operations
const std = @import("std");
import { Value, ValueArena, BoxedKind, typeOfValue, getTypeTag, bytesPerElementForTag } from "./value.cp";

pub enum ObjectShapeKind { Plain, NullProto, NotPlain, SymbolKeys }
pub struct ObjectShape { kind: ObjectShapeKind }
pub struct ViewInfo { buffer: *Value, byteOffset: usize, byteLength: usize, length: usize, bufferByteLength: usize }
pub struct RegExpInfo { source: []const u8, flags: []const u8 }

pub struct StringifyOperations {
    typeOfFn: fn(*const Value) -> []const u8 = defaultTypeOf,
    tagOfFn: fn(*const Value) -> []const u8 = defaultTagOf,
    isThenableFn: fn(*const Value) -> bool = defaultIsThenable,
    toISOStringFn: fn(*const Value) -> []const u8 = defaultToISOString,
    toStringValueFn: fn(*const Value) -> []const u8 = defaultToStringValue,
    regExpInfoFn: fn(*const Value) -> RegExpInfo = defaultRegExpInfo,
    shapeOfFn: fn(*const Value) -> ObjectShape = defaultShapeOf,
    lengthOfFn: fn(*const Value) -> u64 = defaultLengthOf,
}

pub fn defaultTypeOf(val: *const Value): []const u8 { return typeOfValue(val); }
pub fn defaultTagOf(val: *const Value): []const u8 { return getTypeTag(val); }
pub fn defaultIsThenable(val: *const Value): bool { return switch (val.*) { .Promise => true, else => false }; }
pub fn defaultToISOString(val: *const Value): []const u8 { return switch (val.*) { .Date => |d| if (d.valid) d.iso else "", else => "" }; }
pub fn defaultToStringValue(val: *const Value): []const u8 {
    return switch (val.*) { .Url => |u| u, .UrlSearchParams => |u| u, .Temporal => |t| t.text, else => "" };
}
pub fn defaultRegExpInfo(val: *const Value): RegExpInfo {
    return switch (val.*) { .RegExp => |r| RegExpInfo{ .source = r.source, .flags = r.flags }, else => RegExpInfo{ .source = "", .flags = "" } };
}
pub fn defaultShapeOf(val: *const Value): ObjectShape {
    return switch (val.*) {
        .Object => |o| ObjectShape{ .kind = if (o.nullProto) ObjectShapeKind.NullProto else ObjectShapeKind.Plain },
        .SymbolKeyedObject => ObjectShape{ .kind = ObjectShapeKind.SymbolKeys },
        else => ObjectShape{ .kind = ObjectShapeKind.NotPlain },
    };
}
pub fn defaultLengthOf(val: *const Value): u64 { return switch (val.*) { .Array => |a| a.length, else => 0 }; }

pub fn defaultViewInfo(val: *const Value): ViewInfo? {
    switch (val.*) {
        .TypedArray => |ta| {
            const bufLen: usize = switch (ta.buffer.*) { .ArrayBuffer => |ab| ab.bytes.len, else => ta.byteLength };
            return ViewInfo{ .buffer = ta.buffer, .byteOffset = ta.byteOffset, .byteLength = ta.byteLength, .length = ta.length, .bufferByteLength = bufLen };
        },
        .DataView => |dv| {
            const bufLen: usize = switch (dv.buffer.*) { .ArrayBuffer => |ab| ab.bytes.len, else => dv.byteLength };
            return ViewInfo{ .buffer = dv.buffer, .byteOffset = dv.byteOffset, .byteLength = dv.byteLength, .length = dv.byteLength, .bufferByteLength = bufLen };
        },
        else => return null,
    }
}

pub const defaultStringifyOperations: StringifyOperations = StringifyOperations{};

pub struct ParseOperations {
    fromISOStringFn: fn(*ValueArena, []const u8) -> !*Value = defaultFromISOString,
    fromStringValueFn: fn(*ValueArena, []const u8, []const u8) -> !*Value = defaultFromStringValue,
    fromArrayBufferFn: fn(*ValueArena, []const u8) -> !*Value = defaultFromArrayBuffer,
    fromRegExpInfoFn: fn(*ValueArena, []const u8, []const u8) -> !*Value = defaultFromRegExpInfo,
    fromViewInfoFn: fn(*ValueArena, []const u8, *Value, usize?, usize?) -> !*Value = defaultFromViewInfo,
    boxFn: fn(*ValueArena, *Value) -> !*Value = defaultBox,
    createArrayFn: fn(*ValueArena, u64) -> !*Value = defaultCreateArray,
    createSparseArrayFn: fn(*ValueArena, u64) -> !*Value = defaultCreateSparseArray,
    createObjectFn: fn(*ValueArena) -> !*Value = defaultCreateObject,
    createNullPrototypeObjectFn: fn(*ValueArena) -> !*Value = defaultCreateNullProtoObject,
    createSetFn: fn(*ValueArena) -> !*Value = defaultCreateSet,
    createMapFn: fn(*ValueArena) -> !*Value = defaultCreateMap,
}

pub fn defaultFromISOString(arena: *ValueArena, iso: []const u8) -> !*Value { return try arena.makeDate(iso, 0, iso.len > 0); }
pub fn defaultFromStringValue(arena: *ValueArena, tag: []const u8, text: []const u8) -> !*Value {
    if (std.mem.eql(u8, tag, "URL")) return try arena.makeUrl(text);
    if (std.mem.eql(u8, tag, "URLSearchParams")) return try arena.makeUrlSearchParams(text);
    return try arena.makeTemporal(tag, text);
}
pub fn defaultFromArrayBuffer(arena: *ValueArena, bytes: []const u8) -> !*Value { return try arena.makeArrayBuffer(bytes); }
pub fn defaultFromRegExpInfo(arena: *ValueArena, source: []const u8, flags: []const u8) -> !*Value { return try arena.makeRegExp(source, flags); }
pub fn defaultFromViewInfo(arena: *ValueArena, tag: []const u8, buffer: *Value, byteOffsetOpt: usize?, lengthOpt: usize?) -> !*Value {
    const bufLen: usize = switch (buffer.*) { .ArrayBuffer => |ab| ab.bytes.len, else => 0 };
    const byteOffset = byteOffsetOpt ?? 0;
    if (std.mem.eql(u8, tag, "DataView")) {
        const byteLength = lengthOpt ?? (if (bufLen >= byteOffset) bufLen - byteOffset else 0);
        return try arena.makeDataView(buffer, byteOffset, byteLength);
    }
    const bpe = bytesPerElementForTag(tag);
    const elemLen = lengthOpt ?? (if (bufLen >= byteOffset) (bufLen - byteOffset) / bpe else 0);
    return try arena.makeTypedArray(tag, buffer, byteOffset, elemLen * bpe, elemLen);
}
pub fn defaultBox(arena: *ValueArena, inner: *Value) -> !*Value {
    const kind: BoxedKind = switch (inner.*) { .String => BoxedKind.String, .Bool => BoxedKind.Boolean, .BigInt => BoxedKind.BigInt, else => BoxedKind.Number };
    return try arena.makeBoxed(kind, inner);
}
pub fn defaultCreateArray(arena: *ValueArena, length: u64) -> !*Value { return try arena.makeArray(length); }
pub fn defaultCreateSparseArray(arena: *ValueArena, length: u64) -> !*Value { return try arena.makeArray(length); }
pub fn defaultCreateObject(arena: *ValueArena) -> !*Value { return try arena.makeObject(false); }
pub fn defaultCreateNullProtoObject(arena: *ValueArena) -> !*Value { return try arena.makeObject(true); }
pub fn defaultCreateSet(arena: *ValueArena) -> !*Value { return try arena.makeSet(); }
pub fn defaultCreateMap(arena: *ValueArena) -> !*Value { return try arena.makeMap(); }
pub const defaultParseOperations: ParseOperations = ParseOperations{};
