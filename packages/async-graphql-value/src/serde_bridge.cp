// Typed serializer and deserializer helpers for ConstValue.
// Mirrors crates.io/async-graphql-value serializer.rs and deserializer.rs.
const std = @import("std");
import { Name, Number } from "./name.cp";
import { ConstValue, ConstValueKind } from "./const_value.cp";

pub struct SerializerError {
    message: []u8,

    pub static fn init(alloc: std.mem.Allocator, msg: []const u8): !SerializerError {
        return SerializerError { message: try unsafe { alloc.dupe(u8, msg) } };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.message.len > 0) unsafe { alloc.free(_.message); }
        _.message = "";
    }
}

pub struct DeserializerError {
    message: []u8,

    pub static fn init(alloc: std.mem.Allocator, msg: []const u8): !DeserializerError {
        return DeserializerError { message: try unsafe { alloc.dupe(u8, msg) } };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.message.len > 0) unsafe { alloc.free(_.message); }
        _.message = "";
    }
}

/// Builder-style serializer producing `ConstValue` sequences, maps, structs, and tagged variants.
pub struct ValueSerializer {
    alloc: std.mem.Allocator,

    pub static fn init(alloc: std.mem.Allocator): ValueSerializer {
        return ValueSerializer { alloc: alloc };
    }

    pub fn serializeBool(v: bool): ConstValue { return ConstValue.fromBool(v); }
    pub fn serializeI8(v: i8): ConstValue { return ConstValue.fromI64(i64(v)); }
    pub fn serializeI16(v: i16): ConstValue { return ConstValue.fromI64(i64(v)); }
    pub fn serializeI32(v: i32): ConstValue { return ConstValue.fromI64(i64(v)); }
    pub fn serializeI64(v: i64): ConstValue { return ConstValue.fromI64(v); }
    pub fn serializeU8(v: u8): ConstValue { return ConstValue.fromU64(u64(v)); }
    pub fn serializeU16(v: u16): ConstValue { return ConstValue.fromU64(u64(v)); }
    pub fn serializeU32(v: u32): ConstValue { return ConstValue.fromU64(u64(v)); }
    pub fn serializeU64(v: u64): ConstValue { return ConstValue.fromU64(v); }
    pub fn serializeF32(v: f32): ConstValue { return ConstValue.fromF64(f64(v)); }
    pub fn serializeF64(v: f64): ConstValue { return ConstValue.fromF64(v); }
    pub fn serializeNone(): ConstValue { return ConstValue.nullValue(); }
    pub fn serializeUnit(): ConstValue { return ConstValue.nullValue(); }

    pub fn serializeStr(s: []const u8): !ConstValue {
        return try ConstValue.fromStr(_.alloc, s);
    }

    pub fn serializeBytes(bytes: []const u8): !ConstValue {
        return try ConstValue.fromBinary(_.alloc, bytes);
    }

    pub fn serializeUnitVariant(variant: []const u8): !ConstValue {
        return try ConstValue.fromStr(_.alloc, variant);
    }

    pub fn serializeNewtypeVariant(variant: []const u8, inner: ConstValue): !ConstValue {
        let obj = ConstValue.emptyObject();
        errdefer obj.deinit(_.alloc);
        try obj.objectInsert(_.alloc, variant, inner);
        return obj;
    }

    pub fn serializeSeq(items: []const ConstValue): !ConstValue {
        let list = ConstValue.emptyList();
        errdefer list.deinit(_.alloc);
        let i: usize = 0;
        while (i < items.len) {
            try list.listPush(_.alloc, try items[i].clone(_.alloc));
            i += 1;
        }
        return list;
    }

    pub fn serializeStructVariant(variant: []const u8, fields: ConstValue): !ConstValue {
        let obj = ConstValue.emptyObject();
        errdefer obj.deinit(_.alloc);
        try obj.objectInsert(_.alloc, variant, fields);
        return obj;
    }
}

/// Typed deserializer view over a `ConstValue` (mirroring serde Deserializer for ConstValue).
pub struct ValueDeserializer {
    val: *const ConstValue,

    pub static fn init(val: *const ConstValue): ValueDeserializer {
        return ValueDeserializer { val: val };
    }

    pub fn isNull(): bool { return _.val.kind == ConstValueKind.Null; }

    pub fn asBool(): !bool {
        if (_.val.kind != ConstValueKind.Boolean) return error.ExpectedBoolean;
        return _.val.bool_val;
    }

    pub fn asI64(): !i64 {
        if (_.val.kind != ConstValueKind.Number) return error.ExpectedNumber;
        return _.val.num_val.asI64() orelse error.IntegerOutOfRange;
    }

    pub fn asU64(): !u64 {
        if (_.val.kind != ConstValueKind.Number) return error.ExpectedNumber;
        return _.val.num_val.asU64() orelse error.IntegerOutOfRange;
    }

    pub fn asI32(): !i32 {
        const v = try _.asI64();
        if (v < std.math.minInt(i32) || v > std.math.maxInt(i32)) return error.IntegerOutOfRange;
        return @intCast(v);
    }

    pub fn asU32(): !u32 {
        const v = try _.asU64();
        if (v > std.math.maxInt(u32)) return error.IntegerOutOfRange;
        return @intCast(v);
    }

    pub fn asF64(): !f64 {
        if (_.val.kind != ConstValueKind.Number) return error.ExpectedNumber;
        return _.val.num_val.asF64();
    }

    /// Accepts either String or Enum (matching upstream ConstValue Deserializer behavior).
    pub fn asStr(): ![]const u8 {
        return switch (_.val.kind) {
            ConstValueKind.String => _.val.str_val,
            ConstValueKind.Enum => _.val.enum_val.asStr(),
            else => error.ExpectedString,
        };
    }

    pub fn asBytes(): ![]const u8 {
        if (_.val.kind != ConstValueKind.Binary) return error.ExpectedBinary;
        return _.val.bin_val;
    }

    pub fn asList(): ![]const ConstValue {
        if (_.val.kind != ConstValueKind.List) return error.ExpectedList;
        return _.val.list_val.items;
    }

    pub fn getField(name: []const u8): !ValueDeserializer {
        if (_.val.kind != ConstValueKind.Object) return error.ExpectedObject;
        const found = _.val.objectGet(name) orelse return error.MissingField;
        return ValueDeserializer.init(found);
    }

    pub fn getOptionalField(name: []const u8): ValueDeserializer? {
        if (_.val.kind != ConstValueKind.Object) return null;
        if (found := _.val.objectGet(name)) {
            if (found.kind == ConstValueKind.Null) return null;
            return ValueDeserializer.init(found);
        }
        return null;
    }

    /// Traverse a dot-separated field path (e.g. `"user.profile.age"`).
    pub fn getPath(path: []const u8): !ValueDeserializer {
        let cur = ValueDeserializer.init(_.val);
        let it = std.mem.splitScalar(u8, path, '.');
        while (seg := it.next()) {
            cur = try cur.getField(seg);
        }
        return cur;
    }
}
