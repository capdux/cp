// Extended serialization/deserialization helpers (`rmpv::ext`), fluent Value builders,
// and MessagePack Timestamp extension (`ext type -1`, 32/64/96-bit) support.
// Reuses `cap:bin` big-endian read/write primitives.

const std = @import("std");
import {
    readU32BE,
    readU64BE,
    writeU32BE,
    writeU64BE,
} from "cap:bin";
import { readI64BE, writeI64BE } from "./marker.cp";
import { Integer } from "./integer.cp";
import { Utf8String } from "./utf8_string.cp";
import { ValueRef, MapEntryRef } from "./value_ref.cp";
import { Value, MapEntry } from "./value.cp";

/// Special MessagePack extension type ID for Timestamp (-1).
pub const TIMESTAMP_EXT_TYPE: i8 = -1;

/// Sentinel struct name used by `rmpv::ext` for serde-compatible Ext tuples.
pub const MSGPACK_EXT_STRUCT_NAME: []const u8 = "_ExtStruct";

/// Errors returned by `rmpv::ext` conversion and typed extraction helpers.
pub const ExtError = error{
    /// Expected a different MessagePack value type during `fromValue`.
    TypeMismatch,
    /// Required map field was not present.
    MissingField,
    /// Numeric value was out of range for the target integer type.
    NumberOutOfRange,
    /// String payload contained invalid UTF-8.
    InvalidUtf8,
    /// Timestamp extension payload had an invalid byte length or nanosecond value.
    InvalidTimestamp,
    /// Allocator ran out of memory.
    OutOfMemory,
};

/// MessagePack Timestamp extension (`type_id = -1`) per the MessagePack specification.
/// Supports 32-bit (seconds only, 0..2^32-1), 64-bit (30-bit nanos + 34-bit secs),
/// and 96-bit (32-bit nanos + 64-bit signed secs) wire formats.
pub struct Timestamp {
    seconds: i64,
    nanos: u32,

    pub static fn init(seconds: i64, nanos: u32): ExtError!Timestamp {
        if (nanos >= 1_000_000_000) {
            return ExtError.InvalidTimestamp;
        }
        return Timestamp{ .seconds = seconds, .nanos = nanos };
    }

    pub fn eql(other: Timestamp): bool {
        return _.seconds == other.seconds && _.nanos == other.nanos;
    }

    /// Encode this `Timestamp` into a canonical MessagePack `Value.Ext(-1, ...)`.
    pub fn toValue(alloc: std.mem.Allocator): ExtError!Value {
        if (_.nanos >= 1_000_000_000) {
            return ExtError.InvalidTimestamp;
        }
        // 32-bit format: nanos == 0 and 0 <= seconds <= u32::MAX
        if (_.nanos == 0 && _.seconds >= 0 && _.seconds <= 0xFFFFFFFF) {
            let buf: [4]u8 = undefined;
            * = writeU32BE(&buf, 0, @intCast(_.seconds));
            return Value.fromExt(alloc, TIMESTAMP_EXT_TYPE, &buf) catch return ExtError.OutOfMemory;
        }
        // 64-bit format: 0 <= seconds <= (1 << 34) - 1
        if (_.seconds >= 0 && _.seconds <= 0x3_FFFF_FFFF) {
            const combined: u64 = ((_.nanos as u64) << 34) | (@as(u64, @intCast(_.seconds)) & 0x3_FFFF_FFFF);
            let buf: [8]u8 = undefined;
            * = writeU64BE(&buf, 0, combined);
            return Value.fromExt(alloc, TIMESTAMP_EXT_TYPE, &buf) catch return ExtError.OutOfMemory;
        }
        // 96-bit format: 32-bit unsigned nanos + 64-bit signed seconds
        let buf: [12]u8 = undefined;
        * = writeU32BE(&buf, 0, _.nanos);
        * = writeI64BE(&buf, 4, _.seconds);
        return Value.fromExt(alloc, TIMESTAMP_EXT_TYPE, &buf) catch return ExtError.OutOfMemory;
    }

    /// Decode a `Timestamp` from a `Value.Ext(-1, ...)` payload.
    pub static fn fromValue(val: Value): ExtError!Timestamp {
        const ext = val.asExt() ?? return ExtError.TypeMismatch;
        if (ext.type_id != TIMESTAMP_EXT_TYPE) {
            return ExtError.InvalidTimestamp;
        }
        return Timestamp.fromExtBytes(ext.data);
    }

    /// Decode a `Timestamp` from a `ValueRef.Ext(-1, ...)` payload.
    pub static fn fromValueRef(val: ValueRef): ExtError!Timestamp {
        const ext = val.asExt() ?? return ExtError.TypeMismatch;
        if (ext.type_id != TIMESTAMP_EXT_TYPE) {
            return ExtError.InvalidTimestamp;
        }
        return Timestamp.fromExtBytes(ext.data);
    }

    /// Decode a `Timestamp` from raw 4-, 8-, or 12-byte extension data.
    pub static fn fromExtBytes(data: []const u8): ExtError!Timestamp {
        if (data.len == 4) {
            const secs = readU32BE(data, 0) ?? return ExtError.InvalidTimestamp;
            return Timestamp{ .seconds = secs as i64, .nanos = 0 };
        }
        if (data.len == 8) {
            const raw = readU64BE(data, 0) ?? return ExtError.InvalidTimestamp;
            const nanos: u32 = @intCast(raw >> 34);
            const secs: i64 = @intCast(raw & 0x3_FFFF_FFFF);
            if (nanos >= 1_000_000_000) {
                return ExtError.InvalidTimestamp;
            }
            return Timestamp{ .seconds = secs, .nanos = nanos };
        }
        if (data.len == 12) {
            const nanos = readU32BE(data, 0) ?? return ExtError.InvalidTimestamp;
            const secs = readI64BE(data, 4) ?? return ExtError.InvalidTimestamp;
            if (nanos >= 1_000_000_000) {
                return ExtError.InvalidTimestamp;
            }
            return Timestamp{ .seconds = secs, .nanos = nanos };
        }
        return ExtError.InvalidTimestamp;
    }
}

/// Fluent builder for constructing owned `Value.Array` containers safely with `errdefer`.
pub struct ArrayBuilder {
    alloc: std.mem.Allocator,
    items: std.ArrayListUnmanaged(Value),

    pub static fn init(alloc: std.mem.Allocator): ArrayBuilder {
        return ArrayBuilder{
            .alloc = alloc,
            .items = std.ArrayListUnmanaged(Value).empty,
        };
    }

    pub fn deinit(*_) {
        for (i of 0.._.items.items.len) {
            _.items.items[i].deinit(_.alloc);
        }
        _.items.deinit(_.alloc);
    }

    pub fn len(): usize {
        return _.items.items.len;
    }

    pub fn push(*_, val: Value): ExtError!void {
        _.items.append(_.alloc, val) catch return ExtError.OutOfMemory;
    }

    pub fn pushNil(*_): ExtError!void {
        return _.push(Value.nil());
    }

    pub fn pushBool(*_, v: bool): ExtError!void {
        return _.push(Value.fromBool(v));
    }

    pub fn pushU64(*_, v: u64): ExtError!void {
        return _.push(Value.fromU64(v));
    }

    pub fn pushI64(*_, v: i64): ExtError!void {
        return _.push(Value.fromI64(v));
    }

    pub fn pushF64(*_, v: f64): ExtError!void {
        return _.push(Value.fromF64(v));
    }

    pub fn pushStr(*_, s: []const u8): ExtError!void {
        let v = Value.fromStr(_.alloc, s) catch return ExtError.OutOfMemory;
        errdefer v.deinit(_.alloc);
        try _.push(v);
    }

    pub fn pushBinary(*_, bytes: []const u8): ExtError!void {
        let v = Value.fromBinary(_.alloc, bytes) catch return ExtError.OutOfMemory;
        errdefer v.deinit(_.alloc);
        try _.push(v);
    }

    /// Consume the builder and return the owned `Value.Array`.
    pub fn finish(*_): ExtError!Value {
        const slice = _.items.toOwnedSlice(_.alloc) catch return ExtError.OutOfMemory;
        return Value.fromArrayOwned(slice);
    }
}

/// Fluent builder for constructing owned `Value.Map` containers safely with `errdefer`.
pub struct MapBuilder {
    alloc: std.mem.Allocator,
    entries: std.ArrayListUnmanaged(MapEntry),

    pub static fn init(alloc: std.mem.Allocator): MapBuilder {
        return MapBuilder{
            .alloc = alloc,
            .entries = std.ArrayListUnmanaged(MapEntry).empty,
        };
    }

    pub fn deinit(*_) {
        for (i of 0.._.entries.items.len) {
            _.entries.items[i].key.deinit(_.alloc);
            _.entries.items[i].val.deinit(_.alloc);
        }
        _.entries.deinit(_.alloc);
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }

    pub fn put(*_, key: Value, val: Value): ExtError!void {
        _.entries.append(_.alloc, MapEntry.init(key, val)) catch return ExtError.OutOfMemory;
    }

    pub fn putStrVal(*_, key: []const u8, val: Value): ExtError!void {
        let k = Value.fromStr(_.alloc, key) catch return ExtError.OutOfMemory;
        errdefer k.deinit(_.alloc);
        try _.put(k, val);
    }

    pub fn putStrBool(*_, key: []const u8, v: bool): ExtError!void {
        return _.putStrVal(key, Value.fromBool(v));
    }

    pub fn putStrU64(*_, key: []const u8, v: u64): ExtError!void {
        return _.putStrVal(key, Value.fromU64(v));
    }

    pub fn putStrI64(*_, key: []const u8, v: i64): ExtError!void {
        return _.putStrVal(key, Value.fromI64(v));
    }

    pub fn putStrF64(*_, key: []const u8, v: f64): ExtError!void {
        return _.putStrVal(key, Value.fromF64(v));
    }

    pub fn putStrStr(*_, key: []const u8, s: []const u8): ExtError!void {
        let v = Value.fromStr(_.alloc, s) catch return ExtError.OutOfMemory;
        errdefer v.deinit(_.alloc);
        try _.putStrVal(key, v);
    }

    pub fn putStrBin(*_, key: []const u8, bytes: []const u8): ExtError!void {
        let v = Value.fromBinary(_.alloc, bytes) catch return ExtError.OutOfMemory;
        errdefer v.deinit(_.alloc);
        try _.putStrVal(key, v);
    }

    /// Consume the builder and return the owned `Value.Map`.
    pub fn finish(*_): ExtError!Value {
        const slice = _.entries.toOwnedSlice(_.alloc) catch return ExtError.OutOfMemory;
        return Value.fromMapOwned(slice);
    }
}

// --- Typed value conversion helpers (`rmpv::ext::to_value` / `from_value`) ---

/// Convert a native CP scalar, optional, or string slice into an owned MessagePack `Value`
/// (`rmpv::ext::to_value`).
pub fn toValue(alloc: std.mem.Allocator, value: anytype): ExtError!Value {
    const T = @TypeOf(value);
    const info = @typeInfo(T);
    switch (info) {
        .void, .null => return Value.nil(),
        .bool => return Value.fromBool(value),
        .int => |int_info| {
            if (int_info.signedness == .signed) {
                return Value.fromI64(@intCast(value));
            }
            return Value.fromU64(@intCast(value));
        },
        .comptime_int => {
            if (value < 0) {
                return Value.fromI64(@intCast(value));
            }
            return Value.fromU64(@intCast(value));
        },
        .float => |flt_info| {
            if (flt_info.bits <= 32) {
                return Value.fromF32(@floatCast(value));
            }
            return Value.fromF64(@floatCast(value));
        },
        .comptime_float => return Value.fromF64(@floatCast(value)),
        .optional => {
            if (inner := value) {
                return toValue(alloc, inner);
            }
            return Value.nil();
        },
        .pointer => |ptr_info| {
            if (ptr_info.size == .slice && ptr_info.child == u8) {
                return Value.fromStr(alloc, value) catch return ExtError.OutOfMemory;
            }
            if (ptr_info.size == .one) {
                const child_info = @typeInfo(ptr_info.child);
                if (child_info == .array && child_info.array.child == u8) {
                    return Value.fromStr(alloc, value[0..]) catch return ExtError.OutOfMemory;
                }
            }
            if (ptr_info.size == .slice) {
                let ab = ArrayBuilder.init(alloc);
                errdefer ab.deinit();
                for (i of 0..value.len) {
                    let elem = try toValue(alloc, value[i]);
                    errdefer elem.deinit(alloc);
                    try ab.push(elem);
                }
                return ab.finish();
            }
            return ExtError.TypeMismatch;
        },
        else => return ExtError.TypeMismatch,
    }
}

/// Extract a native CP scalar, optional, or UTF-8 string slice from a `Value`
/// (`rmpv::ext::from_value`).
pub fn fromValue(comptime T: type, val: Value): ExtError!T {
    const info = @typeInfo(T);
    switch (info) {
        .void => {
            if (!val.isNil()) {
                return ExtError.TypeMismatch;
            }
            return {};
        },
        .bool => {
            return val.asBool() ?? return ExtError.TypeMismatch;
        },
        .int => |int_info| {
            if (int_info.signedness == .signed) {
                const n = val.asI64() ?? return ExtError.TypeMismatch;
                if (n < std.math.minInt(T) || n > std.math.maxInt(T)) {
                    return ExtError.NumberOutOfRange;
                }
                return @intCast(n);
            } else {
                const n = val.asU64() ?? return ExtError.TypeMismatch;
                if (n > std.math.maxInt(T)) {
                    return ExtError.NumberOutOfRange;
                }
                return @intCast(n);
            }
        },
        .float => {
            const f = val.asF64() ?? return ExtError.TypeMismatch;
            return @floatCast(f);
        },
        .optional => |opt_info| {
            if (val.isNil()) {
                return @as(T, null);
            }
            return try fromValue(opt_info.child, val);
        },
        .pointer => |ptr_info| {
            if (ptr_info.size == .slice && ptr_info.child == u8 && ptr_info.is_const) {
                return val.asStr() ?? return ExtError.TypeMismatch;
            }
            return ExtError.TypeMismatch;
        },
        else => return ExtError.TypeMismatch,
    }
}

/// Typed field reader wrapping a `Value.Map` for ergonomic structured deserialization.
pub struct MapFieldReader {
    root: Value,

    pub static fn init(val: Value): ExtError!MapFieldReader {
        if (!val.isMap()) {
            return ExtError.TypeMismatch;
        }
        return MapFieldReader{ .root = val };
    }

    pub fn getRequired(key: []const u8): ExtError!Value {
        return _.root.getKeyStr(key) ?? return ExtError.MissingField;
    }

    pub fn getBool(key: []const u8): ExtError!bool {
        const v = try _.getRequired(key);
        return fromValue(bool, v);
    }

    pub fn getI64(key: []const u8): ExtError!i64 {
        const v = try _.getRequired(key);
        return fromValue(i64, v);
    }

    pub fn getU64(key: []const u8): ExtError!u64 {
        const v = try _.getRequired(key);
        return fromValue(u64, v);
    }

    pub fn getI32(key: []const u8): ExtError!i32 {
        const v = try _.getRequired(key);
        return fromValue(i32, v);
    }

    pub fn getF64(key: []const u8): ExtError!f64 {
        const v = try _.getRequired(key);
        return fromValue(f64, v);
    }

    pub fn getStr(key: []const u8): ExtError![]const u8 {
        const v = try _.getRequired(key);
        return fromValue([]const u8, v);
    }

    pub fn getOptU64(key: []const u8): ExtError!(u64?) {
        if (v := _.root.getKeyStr(key)) {
            if (v.isNil()) {
                return null;
            }
            return try fromValue(u64, v);
        }
        return null;
    }
}
