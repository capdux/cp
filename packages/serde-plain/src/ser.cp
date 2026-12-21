// Plain text serializer mirroring crates.io/serde_plain/src/ser.rs
const std = @import("std");
import { encodeCodepoint } from "cap:utf8";
import { SerdePlainError, PlainError } from "./err.cp";

/// A simple serializer that formats primitive values, unit variants, optionals,
/// and newtype wrappers into plain UTF-8 strings.
pub struct Serializer {
    pub static fn new(): Serializer {
        return Serializer {};
    }

    pub fn serializeBool(alloc: std.mem.Allocator, v: bool): SerdePlainError![]u8 {
        return unsafe { alloc.dupe(u8, if (v) "true" else "false") };
    }

    pub fn serializeU8(alloc: std.mem.Allocator, v: u8): SerdePlainError![]u8 {
        return std.fmt.allocPrint(alloc, "{d}", .{v});
    }

    pub fn serializeU16(alloc: std.mem.Allocator, v: u16): SerdePlainError![]u8 {
        return std.fmt.allocPrint(alloc, "{d}", .{v});
    }

    pub fn serializeU32(alloc: std.mem.Allocator, v: u32): SerdePlainError![]u8 {
        return std.fmt.allocPrint(alloc, "{d}", .{v});
    }

    pub fn serializeU64(alloc: std.mem.Allocator, v: u64): SerdePlainError![]u8 {
        return std.fmt.allocPrint(alloc, "{d}", .{v});
    }

    pub fn serializeUsize(alloc: std.mem.Allocator, v: usize): SerdePlainError![]u8 {
        return std.fmt.allocPrint(alloc, "{d}", .{v});
    }

    pub fn serializeI8(alloc: std.mem.Allocator, v: i8): SerdePlainError![]u8 {
        return std.fmt.allocPrint(alloc, "{d}", .{v});
    }

    pub fn serializeI16(alloc: std.mem.Allocator, v: i16): SerdePlainError![]u8 {
        return std.fmt.allocPrint(alloc, "{d}", .{v});
    }

    pub fn serializeI32(alloc: std.mem.Allocator, v: i32): SerdePlainError![]u8 {
        return std.fmt.allocPrint(alloc, "{d}", .{v});
    }

    pub fn serializeI64(alloc: std.mem.Allocator, v: i64): SerdePlainError![]u8 {
        return std.fmt.allocPrint(alloc, "{d}", .{v});
    }

    pub fn serializeIsize(alloc: std.mem.Allocator, v: isize): SerdePlainError![]u8 {
        return std.fmt.allocPrint(alloc, "{d}", .{v});
    }

    pub fn serializeF32(alloc: std.mem.Allocator, v: f32): SerdePlainError![]u8 {
        return std.fmt.allocPrint(alloc, "{d}", .{v});
    }

    pub fn serializeF64(alloc: std.mem.Allocator, v: f64): SerdePlainError![]u8 {
        return std.fmt.allocPrint(alloc, "{d}", .{v});
    }

    pub fn serializeChar(alloc: std.mem.Allocator, cp: u21): SerdePlainError![]u8 {
        let buf: [4]u8 = undefined;
        const n = encodeCodepoint(u32(cp), &buf);
        if (n == 0) return SerdePlainError.InvalidChar;
        return unsafe { alloc.dupe(u8, buf[0..n]) };
    }

    pub fn serializeStr(alloc: std.mem.Allocator, v: []const u8): SerdePlainError![]u8 {
        return unsafe { alloc.dupe(u8, v) };
    }

    pub fn serializeBytes(alloc: std.mem.Allocator, bytes: []const u8): SerdePlainError![]u8 {
        * = alloc;
        * = bytes;
        return SerdePlainError.ImpossibleSerialization;
    }

    pub fn serializeUnit(alloc: std.mem.Allocator): SerdePlainError![]u8 {
        return unsafe { alloc.dupe(u8, "") };
    }

    pub fn serializeUnitStruct(alloc: std.mem.Allocator, name: []const u8): SerdePlainError![]u8 {
        * = alloc;
        * = name;
        return SerdePlainError.ImpossibleSerialization;
    }

    pub fn serializeUnitVariant(
        alloc: std.mem.Allocator,
        name: []const u8,
        variant_index: u32,
        variant: []const u8,
    ): SerdePlainError![]u8 {
        * = name;
        * = variant_index;
        return unsafe { alloc.dupe(u8, variant) };
    }

    pub fn serializeNewtypeVariant(
        alloc: std.mem.Allocator,
        name: []const u8,
        variant_index: u32,
        variant: []const u8,
    ): SerdePlainError![]u8 {
        * = alloc;
        * = name;
        * = variant_index;
        * = variant;
        return SerdePlainError.ImpossibleSerialization;
    }

    pub fn serializeNone(alloc: std.mem.Allocator): SerdePlainError![]u8 {
        return unsafe { alloc.dupe(u8, "") };
    }

    pub fn serializeSeq(len: usize?): SerdePlainError!u0 {
        * = len;
        return SerdePlainError.ImpossibleSerialization;
    }

    pub fn serializeTuple(len: usize): SerdePlainError!u0 {
        * = len;
        return SerdePlainError.ImpossibleSerialization;
    }

    pub fn serializeTupleStruct(name: []const u8, len: usize): SerdePlainError!u0 {
        * = name;
        * = len;
        return SerdePlainError.ImpossibleSerialization;
    }

    pub fn serializeTupleVariant(name: []const u8, variant_index: u32, variant: []const u8, len: usize): SerdePlainError!u0 {
        * = name;
        * = variant_index;
        * = variant;
        * = len;
        return SerdePlainError.ImpossibleSerialization;
    }

    pub fn serializeMap(len: usize?): SerdePlainError!u0 {
        * = len;
        return SerdePlainError.ImpossibleSerialization;
    }

    pub fn serializeStruct(name: []const u8, len: usize): SerdePlainError!u0 {
        * = name;
        * = len;
        return SerdePlainError.ImpossibleSerialization;
    }

    pub fn serializeStructVariant(name: []const u8, variant_index: u32, variant: []const u8, len: usize): SerdePlainError!u0 {
        * = name;
        * = variant_index;
        * = variant;
        * = len;
        return SerdePlainError.ImpossibleSerialization;
    }
}

/// Serializes any supported plain value (bool, int, float, enum, optional,
/// single-field newtype struct, void, or UTF-8 string slice) to an owned string.
pub fn toString(alloc: std.mem.Allocator, value: anytype): SerdePlainError![]u8 {
    const T = @TypeOf(value);
    const info = @typeInfo(T);
    const ser = Serializer.new();

    if (T == []const u8 || T == []u8) {
        return ser.serializeStr(alloc, value);
    }

    return switch (info) {
        .bool => ser.serializeBool(alloc, value),
        .int => std.fmt.allocPrint(alloc, "{d}", .{value}),
        .comptime_int => std.fmt.allocPrint(alloc, "{d}", .{value}),
        .float => std.fmt.allocPrint(alloc, "{d}", .{value}),
        .comptime_float => std.fmt.allocPrint(alloc, "{d}", .{value}),
        .void => ser.serializeUnit(alloc),
        .@"enum" => ser.serializeUnitVariant(alloc, @typeName(T), 0, @tagName(value)),
        .optional => if (inner := value) toString(alloc, inner) else ser.serializeNone(alloc),
        .pointer => |ptr| blk: {
            if (ptr.size == .one) {
                const child_info = @typeInfo(ptr.child);
                if (child_info == .array && child_info.array.child == u8) {
                    break :blk ser.serializeStr(alloc, value[0..]);
                }
            }
            break :blk SerdePlainError.ImpossibleSerialization;
        },
        .@"struct" => |st| blk: {
            if (st.field_names.len == 1) {
                const field_name = st.field_names[0];
                break :blk toString(alloc, @field(value, field_name));
            }
            break :blk SerdePlainError.ImpossibleSerialization;
        },
        else => SerdePlainError.ImpossibleSerialization,
    };
}

/// Serializes a plain value into a caller-supplied buffer without heap allocation.
pub fn toStringBuf(buf: []u8, value: anytype): SerdePlainError![]u8 {
    const T = @TypeOf(value);
    const info = @typeInfo(T);

    if (T == []const u8 || T == []u8) {
        if (value.len > buf.len) return SerdePlainError.BufferTooSmall;
        @memcpy(buf[0..value.len], value);
        return buf[0..value.len];
    }

    return switch (info) {
        .bool => blk: {
            const s = if (value) "true" else "false";
            if (s.len > buf.len) break :blk SerdePlainError.BufferTooSmall;
            @memcpy(buf[0..s.len], s);
            break :blk buf[0..s.len];
        },
        .int, .comptime_int, .float, .comptime_float => std.fmt.bufPrint(buf, "{d}", .{value}) catch SerdePlainError.BufferTooSmall,
        .void => buf[0..0],
        .@"enum" => blk: {
            const name = @tagName(value);
            if (name.len > buf.len) break :blk SerdePlainError.BufferTooSmall;
            @memcpy(buf[0..name.len], name);
            break :blk buf[0..name.len];
        },
        .optional => if (inner := value) toStringBuf(buf, inner) else buf[0..0],
        .@"struct" => |st| blk: {
            if (st.field_names.len == 1) {
                break :blk toStringBuf(buf, @field(value, st.field_names[0]));
            }
            break :blk SerdePlainError.ImpossibleSerialization;
        },
        else => SerdePlainError.ImpossibleSerialization,
    };
}

/// Detailed serialization outcome carrying either the string or a rich `Error`.
pub struct SerializeResult {
    value: ([]u8)?,
    err: PlainError?,

    pub fn isOk(): bool {
        return _.value != null;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (v := _.value) {
            unsafe { alloc.free(v); }
            _.value = null;
        }
        if (_.err != null) {
            _.err.?.deinit(alloc);
            _.err = null;
        }
    }
}

/// Serializes `value` and returns a `SerializeResult` with rich `Error` diagnostics.
pub fn toStringDetailed(alloc: std.mem.Allocator, value: anytype): SerializeResult {
    const res = toString(alloc, value) catch |e| {
        if (e == SerdePlainError.ImpossibleSerialization) {
            return SerializeResult {
                value: null,
                err: PlainError.impossibleSerialization(@typeName(@TypeOf(value))),
            };
        }
        return SerializeResult {
            value: null,
            err: PlainError.custom(@errorName(e)),
        };
    };
    return SerializeResult { value: res, err: null };
}
