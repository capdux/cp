// Plain text deserializer mirroring crates.io/serde_plain/src/de.rs
const std = @import("std");
import { decodeCodepoint } from "cap:utf8";
import { SerdePlainError, PlainError } from "./err.cp";

/// A simple deserializer that parses plain UTF-8 strings into primitive values,
/// enums, optionals, and single-field newtype wrappers.
pub struct Deserializer {
    input: []const u8,

    pub static fn new(input: []const u8): Deserializer {
        return Deserializer { input: input };
    }

    pub fn asStr(): []const u8 {
        return _.input;
    }

    pub fn deserializeAny(): []const u8 {
        return _.input;
    }

    pub fn deserializeBool(): SerdePlainError!bool {
        if (std.mem.eql(u8, _.input, "true")) return true;
        if (std.mem.eql(u8, _.input, "false")) return false;
        return SerdePlainError.ParseError;
    }

    pub fn deserializeI8(): SerdePlainError!i8 {
        return std.fmt.parseInt(i8, _.input, 10) catch SerdePlainError.ParseError;
    }

    pub fn deserializeI16(): SerdePlainError!i16 {
        return std.fmt.parseInt(i16, _.input, 10) catch SerdePlainError.ParseError;
    }

    pub fn deserializeI32(): SerdePlainError!i32 {
        return std.fmt.parseInt(i32, _.input, 10) catch SerdePlainError.ParseError;
    }

    pub fn deserializeI64(): SerdePlainError!i64 {
        return std.fmt.parseInt(i64, _.input, 10) catch SerdePlainError.ParseError;
    }

    pub fn deserializeIsize(): SerdePlainError!isize {
        return std.fmt.parseInt(isize, _.input, 10) catch SerdePlainError.ParseError;
    }

    pub fn deserializeU8(): SerdePlainError!u8 {
        return std.fmt.parseInt(u8, _.input, 10) catch SerdePlainError.ParseError;
    }

    pub fn deserializeU16(): SerdePlainError!u16 {
        return std.fmt.parseInt(u16, _.input, 10) catch SerdePlainError.ParseError;
    }

    pub fn deserializeU32(): SerdePlainError!u32 {
        return std.fmt.parseInt(u32, _.input, 10) catch SerdePlainError.ParseError;
    }

    pub fn deserializeU64(): SerdePlainError!u64 {
        return std.fmt.parseInt(u64, _.input, 10) catch SerdePlainError.ParseError;
    }

    pub fn deserializeUsize(): SerdePlainError!usize {
        return std.fmt.parseInt(usize, _.input, 10) catch SerdePlainError.ParseError;
    }

    pub fn deserializeF32(): SerdePlainError!f32 {
        return std.fmt.parseFloat(f32, _.input) catch SerdePlainError.ParseError;
    }

    pub fn deserializeF64(): SerdePlainError!f64 {
        return std.fmt.parseFloat(f64, _.input) catch SerdePlainError.ParseError;
    }

    /// Parses a single Unicode scalar value from the input string.
    pub fn deserializeChar(): SerdePlainError!u21 {
        if (_.input.len == 0) return SerdePlainError.InvalidChar;
        const decoded = decodeCodepoint(_.input, 0);
        if (!decoded.valid || decoded.len != _.input.len) {
            return SerdePlainError.InvalidChar;
        }
        return @intCast(decoded.codepoint);
    }

    pub fn deserializeStr(): []const u8 {
        return _.input;
    }

    pub fn deserializeString(alloc: std.mem.Allocator): SerdePlainError![]u8 {
        return unsafe { alloc.dupe(u8, _.input) };
    }

    pub fn deserializeBytes(): SerdePlainError![]const u8 {
        return SerdePlainError.ImpossibleDeserialization;
    }

    pub fn deserializeByteBuf(): SerdePlainError![]u8 {
        return SerdePlainError.ImpossibleDeserialization;
    }

    pub fn deserializeUnit(): SerdePlainError!void {
        if (_.input.len != 0) return SerdePlainError.InvalidUnit;
    }

    pub fn deserializeUnitStruct(name: []const u8): SerdePlainError!void {
        * = name;
        try _.deserializeUnit();
    }

    pub fn deserializeSeq(): SerdePlainError!u0 {
        return SerdePlainError.ImpossibleDeserialization;
    }

    pub fn deserializeTuple(len: usize): SerdePlainError!u0 {
        * = len;
        return SerdePlainError.ImpossibleDeserialization;
    }

    pub fn deserializeTupleStruct(name: []const u8, len: usize): SerdePlainError!u0 {
        * = name;
        * = len;
        return SerdePlainError.ImpossibleDeserialization;
    }

    pub fn deserializeMap(): SerdePlainError!u0 {
        return SerdePlainError.ImpossibleDeserialization;
    }

    pub fn deserializeStruct(name: []const u8): SerdePlainError!u0 {
        * = name;
        return SerdePlainError.ImpossibleDeserialization;
    }

    pub fn deserializeIdentifier(): []const u8 {
        return _.input;
    }

    pub fn deserializeIgnoredAny(): []const u8 {
        return _.input;
    }
}

/// Deserializes a value of type `T` from a plain string slice.
/// Supports `bool`, integers, floats, enums, optionals (empty string => `null`),
/// `void` (empty string), `[]const u8`, and single-field newtype structs.
pub fn fromStr(comptime T: type, s: []const u8): SerdePlainError!T {
    const info = @typeInfo(T);
    const de = Deserializer.new(s);

    if (T == []const u8) {
        return de.deserializeStr();
    }

    return switch (info) {
        .bool => de.deserializeBool(),
        .int => std.fmt.parseInt(T, s, 10) catch SerdePlainError.ParseError,
        .float => std.fmt.parseFloat(T, s) catch SerdePlainError.ParseError,
        .void => de.deserializeUnit(),
        .@"enum" => std.meta.stringToEnum(T, s) orelse SerdePlainError.InvalidEnumVariant,
        .optional => |opt| if (s.len == 0) null else try fromStr(opt.child, s),
        .@"struct" => |st| blk: {
            if (st.field_names.len == 1) {
                const FieldType = st.field_types[0];
                const inner = try fromStr(FieldType, s);
                let out: T = undefined;
                @field(out, st.field_names[0]) = inner;
                break :blk out;
            }
            break :blk SerdePlainError.ImpossibleDeserialization;
        },
        else => SerdePlainError.ImpossibleDeserialization,
    };
}

/// Deserializes a value of type `T` from a plain string, allocating if `T == []u8`.
pub fn fromStrAlloc(comptime T: type, alloc: std.mem.Allocator, s: []const u8): SerdePlainError!T {
    if (T == []u8) {
        return unsafe { alloc.dupe(u8, s) };
    }
    return fromStr(T, s);
}

/// Detailed deserialization outcome carrying either the parsed value or a rich `Error`.
pub fn DeserializeResult(comptime T: type): type {
    return struct {
        value: T?,
        err: PlainError?,

        pub fn isOk(): bool {
            return _.value != null;
        }
    };
}

/// Deserializes `T` from `s` with rich `Error` diagnostics.
pub fn fromStrDetailed(comptime T: type, s: []const u8): DeserializeResult(T) {
    const Res = DeserializeResult(T);
    const val = fromStr(T, s) catch |e| {
        const err_obj = switch (e) {
            SerdePlainError.ImpossibleDeserialization => PlainError.impossibleDeserialization(@typeName(T)),
            SerdePlainError.InvalidUnit => PlainError.custom("expected empty string for unit"),
            SerdePlainError.InvalidEnumVariant => PlainError.parse(@typeName(T), "unknown enum variant"),
            SerdePlainError.InvalidChar => PlainError.parse("char", "expected single unicode scalar"),
            else => PlainError.parse(@typeName(T), @errorName(e)),
        };
        return Res { value: null, err: err_obj };
    };
    return Res { value: val, err: null };
}
