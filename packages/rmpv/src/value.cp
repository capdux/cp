// Owned dynamic MessagePack value (`rmpv::Value`).
// Provides full constructors, predicates, typed accessors, deep cloning,
// zero-copy `asRef` conversion, `toOwned` promotion from `ValueRef`, and recursive `deinit`.

const std = @import("std");
import { bytesEq } from "cap:bin";
import { Integer } from "./integer.cp";
import { Utf8String } from "./utf8_string.cp";
import { ValueRef, MapEntryRef, ExtValueRef } from "./value_ref.cp";

/// Discriminant tag for `Value`.
pub enum ValueTag {
    Nil,
    Boolean,
    Integer,
    F32,
    F64,
    String,
    Binary,
    Array,
    Map,
    Ext,
}

/// Owned key-value pair entry inside a `Value.Map`.
pub struct MapEntry {
    key: Value,
    val: Value,

    pub static fn init(k: Value, v: Value): MapEntry {
        return MapEntry{ .key = k, .val = v };
    }
}

/// Owned MessagePack extension payload `(type_id, data)`.
pub struct ExtValue {
    type_id: i8,
    data: []u8,

    pub static fn initOwned(type_id: i8, data: []u8): ExtValue {
        return ExtValue{ .type_id = type_id, .data = data };
    }

    pub static fn copyFrom(alloc: std.mem.Allocator, type_id: i8, data: []const u8): !ExtValue {
        if (data.len == 0) {
            return ExtValue{ .type_id = type_id, .data = @as([]u8, &.{}) };
        }
        const copy = try unsafe { alloc.dupe(u8, data) };
        return ExtValue{ .type_id = type_id, .data = copy };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.data.len > 0) {
            unsafe { alloc.free(_.data); }
        }
        _.data = @as([]u8, &.{});
    }

    pub fn clone(alloc: std.mem.Allocator): !ExtValue {
        return ExtValue.copyFrom(alloc, _.type_id, _.data);
    }

    pub fn asRef(): ExtValueRef {
        return ExtValueRef.init(_.type_id, _.data);
    }

    pub fn eql(other: ExtValue): bool {
        return _.type_id == other.type_id && bytesEq(_.data, other.data);
    }
}

/// Owned representation of any MessagePack value (`rmpv::Value`).
pub union(ValueTag) Value {
    /// Nil represents `nil`.
    Nil: void,
    /// Boolean represents `true` or `false`.
    Boolean: bool,
    /// Integer represents a signed or unsigned 64-bit integer.
    Integer: Integer,
    /// A 32-bit IEEE 754 floating-point number.
    F32: f32,
    /// A 64-bit IEEE 754 floating-point number.
    F64: f64,
    /// An owned MessagePack string (valid UTF-8 or raw bytes).
    String: Utf8String,
    /// An owned binary byte buffer.
    Binary: []u8,
    /// An owned sequence of `Value` elements.
    Array: []Value,
    /// An owned list of `(key, value)` pairs.
    Map: []MapEntry,
    /// An owned extended MessagePack type carrying `(i8, []u8)`.
    Ext: ExtValue,

    // --- Constructors ---

    /// Construct a `Value.Nil`.
    pub static fn nil(): Value {
        return Value{ .Nil = {} };
    }

    /// Construct a `Value.Boolean`.
    pub static fn fromBool(v: bool): Value {
        return Value{ .Boolean = v };
    }

    /// Construct a `Value.Integer` from an `Integer`.
    pub static fn fromInteger(v: Integer): Value {
        return Value{ .Integer = v };
    }

    /// Construct a `Value.Integer` from a `u64`.
    pub static fn fromU64(v: u64): Value {
        return Value{ .Integer = Integer.fromU64(v) };
    }

    /// Construct a `Value.Integer` from an `i64`.
    pub static fn fromI64(v: i64): Value {
        return Value{ .Integer = Integer.fromI64(v) };
    }

    /// Construct a `Value.F32`.
    pub static fn fromF32(v: f32): Value {
        return Value{ .F32 = v };
    }

    /// Construct a `Value.F64`.
    pub static fn fromF64(v: f64): Value {
        return Value{ .F64 = v };
    }

    /// Construct an owned `Value.String` by copying `s`.
    pub static fn fromStr(alloc: std.mem.Allocator, s: []const u8): !Value {
        const u = try Utf8String.fromStr(alloc, s);
        return Value{ .String = u };
    }

    /// Construct an owned `Value.String` from an already-owned `Utf8String`.
    pub static fn fromUtf8(u: Utf8String): Value {
        return Value{ .String = u };
    }

    /// Construct an owned `Value.Binary` by copying `bytes`.
    pub static fn fromBinary(alloc: std.mem.Allocator, bytes: []const u8): !Value {
        if (bytes.len == 0) {
            return Value{ .Binary = @as([]u8, &.{}) };
        }
        const copy = try unsafe { alloc.dupe(u8, bytes) };
        return Value{ .Binary = copy };
    }

    /// Construct an owned `Value.Binary` taking ownership of `bytes`.
    pub static fn fromBinaryOwned(bytes: []u8): Value {
        return Value{ .Binary = bytes };
    }

    /// Construct an owned `Value.Array` taking ownership of `items`.
    pub static fn fromArrayOwned(items: []Value): Value {
        return Value{ .Array = items };
    }

    /// Construct an owned `Value.Map` taking ownership of `entries`.
    pub static fn fromMapOwned(entries: []MapEntry): Value {
        return Value{ .Map = entries };
    }

    /// Construct an owned `Value.Ext` by copying `data`.
    pub static fn fromExt(alloc: std.mem.Allocator, type_id: i8, data: []const u8): !Value {
        const ext = try ExtValue.copyFrom(alloc, type_id, data);
        return Value{ .Ext = ext };
    }

    /// Promote a borrowed `ValueRef` into a fully owned `Value` (`ValueRef::to_owned`).
    pub static fn fromRef(alloc: std.mem.Allocator, vref: ValueRef): !Value {
        switch (vref) {
            .Nil => return Value.nil(),
            .Boolean => |b| return Value.fromBool(b),
            .Integer => |v| return Value.fromInteger(v),
            .F32 => |v| return Value.fromF32(v),
            .F64 => |v| return Value.fromF64(v),
            .String => |s| {
                const owned = try s.toOwned(alloc);
                return Value{ .String = owned };
            },
            .Binary => |b| return Value.fromBinary(alloc, b),
            .Array => |items| {
                if (items.len == 0) {
                    return Value{ .Array = @as([]Value, &.{}) };
                }
                let out = try unsafe { alloc.alloc(Value, items.len) };
                let built: usize = 0;
                errdefer {
                    for (j of 0..built) {
                        out[j].deinit(alloc);
                    }
                    unsafe { alloc.free(out); }
                }
                for (i of 0..items.len) {
                    out[i] = try Value.fromRef(alloc, items[i]);
                    built += 1;
                }
                return Value{ .Array = out };
            },
            .Map => |entries| {
                if (entries.len == 0) {
                    return Value{ .Map = @as([]MapEntry, &.{}) };
                }
                let out = try unsafe { alloc.alloc(MapEntry, entries.len) };
                let built: usize = 0;
                errdefer {
                    for (j of 0..built) {
                        out[j].key.deinit(alloc);
                        out[j].val.deinit(alloc);
                    }
                    unsafe { alloc.free(out); }
                }
                for (i of 0..entries.len) {
                    let k = try Value.fromRef(alloc, entries[i].key);
                    errdefer k.deinit(alloc);
                    const v = try Value.fromRef(alloc, entries[i].val);
                    out[i] = MapEntry.init(k, v);
                    built += 1;
                }
                return Value{ .Map = out };
            },
            .Ext => |e| return Value.fromExt(alloc, e.type_id, e.data),
        }
    }

    // --- Resource management & conversion ---

    /// Recursively free all heap memory owned by this `Value`.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.*) {
            .String => |*s| s.deinit(alloc),
            .Binary => |b| {
                if (b.len > 0) {
                    unsafe { alloc.free(b); }
                }
            },
            .Array => |items| {
                for (i of 0..items.len) {
                    items[i].deinit(alloc);
                }
                if (items.len > 0) {
                    unsafe { alloc.free(items); }
                }
            },
            .Map => |entries| {
                for (i of 0..entries.len) {
                    entries[i].key.deinit(alloc);
                    entries[i].val.deinit(alloc);
                }
                if (entries.len > 0) {
                    unsafe { alloc.free(entries); }
                }
            },
            .Ext => |*e| e.deinit(alloc),
            else => {},
        }
        _.* = Value.nil();
    }

    /// Deep-clone this `Value` using `alloc`.
    pub fn clone(alloc: std.mem.Allocator): !Value {
        switch (_) {
            .Nil => return Value.nil(),
            .Boolean => |b| return Value.fromBool(b),
            .Integer => |v| return Value.fromInteger(v),
            .F32 => |v| return Value.fromF32(v),
            .F64 => |v| return Value.fromF64(v),
            .String => |s| return Value{ .String = try s.clone(alloc) },
            .Binary => |b| return Value.fromBinary(alloc, b),
            .Array => |items| {
                if (items.len == 0) {
                    return Value{ .Array = @as([]Value, &.{}) };
                }
                let out = try unsafe { alloc.alloc(Value, items.len) };
                let built: usize = 0;
                errdefer {
                    for (j of 0..built) {
                        out[j].deinit(alloc);
                    }
                    unsafe { alloc.free(out); }
                }
                for (i of 0..items.len) {
                    out[i] = try items[i].clone(alloc);
                    built += 1;
                }
                return Value{ .Array = out };
            },
            .Map => |entries| {
                if (entries.len == 0) {
                    return Value{ .Map = @as([]MapEntry, &.{}) };
                }
                let out = try unsafe { alloc.alloc(MapEntry, entries.len) };
                let built: usize = 0;
                errdefer {
                    for (j of 0..built) {
                        out[j].key.deinit(alloc);
                        out[j].val.deinit(alloc);
                    }
                    unsafe { alloc.free(out); }
                }
                for (i of 0..entries.len) {
                    let k = try entries[i].key.clone(alloc);
                    errdefer k.deinit(alloc);
                    const v = try entries[i].val.clone(alloc);
                    out[i] = MapEntry.init(k, v);
                    built += 1;
                }
                return Value{ .Map = out };
            },
            .Ext => |e| return Value{ .Ext = try e.clone(alloc) },
        }
    }

    /// Borrow this `Value` as a `ValueRef` (`Value::as_ref`).
    /// For `Array` and `Map`, allocates the wrapper slice using `alloc` (caller calls `vref.deinit(alloc)`).
    pub fn asRef(alloc: std.mem.Allocator): !ValueRef {
        switch (_) {
            .Nil => return ValueRef.nil(),
            .Boolean => |b| return ValueRef.fromBool(b),
            .Integer => |v| return ValueRef.fromInteger(v),
            .F32 => |v| return ValueRef.fromF32(v),
            .F64 => |v| return ValueRef.fromF64(v),
            .String => |s| return ValueRef.fromUtf8Ref(s.asRef()),
            .Binary => |b| return ValueRef.fromBinary(b),
            .Array => |items| {
                if (items.len == 0) {
                    return ValueRef{ .Array = @as([]ValueRef, &.{}) };
                }
                let out = try unsafe { alloc.alloc(ValueRef, items.len) };
                let built: usize = 0;
                errdefer {
                    for (j of 0..built) {
                        out[j].deinit(alloc);
                    }
                    unsafe { alloc.free(out); }
                }
                for (i of 0..items.len) {
                    out[i] = try items[i].asRef(alloc);
                    built += 1;
                }
                return ValueRef{ .Array = out };
            },
            .Map => |entries| {
                if (entries.len == 0) {
                    return ValueRef{ .Map = @as([]MapEntryRef, &.{}) };
                }
                let out = try unsafe { alloc.alloc(MapEntryRef, entries.len) };
                let built: usize = 0;
                errdefer {
                    for (j of 0..built) {
                        out[j].key.deinit(alloc);
                        out[j].val.deinit(alloc);
                    }
                    unsafe { alloc.free(out); }
                }
                for (i of 0..entries.len) {
                    let k = try entries[i].key.asRef(alloc);
                    errdefer k.deinit(alloc);
                    const v = try entries[i].val.asRef(alloc);
                    out[i] = MapEntryRef.init(k, v);
                    built += 1;
                }
                return ValueRef{ .Map = out };
            },
            .Ext => |e| return ValueRef{ .Ext = e.asRef() },
        }
    }

    // --- Predicates ---

    pub fn isNil(): bool {
        switch (_) {
            .Nil => return true,
            else => return false,
        }
    }

    pub fn isBool(): bool {
        switch (_) {
            .Boolean => return true,
            else => return false,
        }
    }

    pub fn isI64(): bool {
        switch (_) {
            .Integer => |v| return v.isI64(),
            else => return false,
        }
    }

    pub fn isU64(): bool {
        switch (_) {
            .Integer => |v| return v.isU64(),
            else => return false,
        }
    }

    pub fn isF32(): bool {
        switch (_) {
            .F32 => return true,
            else => return false,
        }
    }

    pub fn isF64(): bool {
        switch (_) {
            .F64 => return true,
            else => return false,
        }
    }

    pub fn isNumber(): bool {
        switch (_) {
            .Integer, .F32, .F64 => return true,
            else => return false,
        }
    }

    pub fn isStr(): bool {
        switch (_) {
            .String => |s| return s.isStr(),
            else => return false,
        }
    }

    pub fn isBin(): bool {
        switch (_) {
            .Binary => return true,
            else => return false,
        }
    }

    pub fn isArray(): bool {
        switch (_) {
            .Array => return true,
            else => return false,
        }
    }

    pub fn isMap(): bool {
        switch (_) {
            .Map => return true,
            else => return false,
        }
    }

    pub fn isExt(): bool {
        switch (_) {
            .Ext => return true,
            else => return false,
        }
    }

    // --- Accessors ---

    pub fn asBool(): bool? {
        switch (_) {
            .Boolean => |b| return b,
            else => return null,
        }
    }

    pub fn asI64(): i64? {
        switch (_) {
            .Integer => |v| return v.asI64(),
            else => return null,
        }
    }

    pub fn asU64(): u64? {
        switch (_) {
            .Integer => |v| return v.asU64(),
            else => return null,
        }
    }

    pub fn asF64(): f64? {
        switch (_) {
            .Integer => |v| return v.asF64(),
            .F32 => |v| return @floatCast(v),
            .F64 => |v| return v,
            else => return null,
        }
    }

    pub fn asF32(): f32? {
        switch (_) {
            .F32 => |v| return v,
            else => return null,
        }
    }

    pub fn asStr(): ([]const u8)? {
        switch (_) {
            .String => |s| return s.asStr(),
            else => return null,
        }
    }

    pub fn asSlice(): ([]const u8)? {
        switch (_) {
            .String => |s| return s.asBytes(),
            .Binary => |b| return b,
            else => return null,
        }
    }

    pub fn asArray(): ([]const Value)? {
        switch (_) {
            .Array => |items| return items,
            else => return null,
        }
    }

    pub fn asMap(): ([]const MapEntry)? {
        switch (_) {
            .Map => |entries| return entries,
            else => return null,
        }
    }

    pub fn asExt(): ExtValue? {
        switch (_) {
            .Ext => |e| return e,
            else => return null,
        }
    }

    /// Index into an `Array` value by position.
    pub fn getIndex(idx: usize): Value? {
        switch (_) {
            .Array => |items| {
                if (idx >= items.len) {
                    return null;
                }
                return items[idx];
            },
            else => return null,
        }
    }

    /// Look up a key in a `Map` value by structural equality.
    pub fn getKey(key: Value): Value? {
        switch (_) {
            .Map => |entries| {
                for (i of 0..entries.len) {
                    if (entries[i].key.eql(key)) {
                        return entries[i].val;
                    }
                }
                return null;
            },
            else => return null,
        }
    }

    /// Look up a UTF-8 string key in a `Map` value without allocating.
    pub fn getKeyStr(key: []const u8): Value? {
        switch (_) {
            .Map => |entries| {
                for (i of 0..entries.len) {
                    switch (entries[i].key) {
                        .String => |s| {
                            if (s.eqlStr(key)) {
                                return entries[i].val;
                            }
                        },
                        else => {},
                    }
                }
                return null;
            },
            else => return null,
        }
    }

    /// Returns the human-readable MessagePack type name of this `Value`.
    pub fn typeName(): []const u8 {
        switch (_) {
            .Nil => return "nil",
            .Boolean => return "boolean",
            .Integer => return "integer",
            .F32 => return "f32",
            .F64 => return "f64",
            .String => return "string",
            .Binary => return "binary",
            .Array => return "array",
            .Map => return "map",
            .Ext => return "ext",
        }
    }

    /// Deep structural equality comparison between two `Value`s.
    pub fn eql(other: Value): bool {
        switch (_) {
            .Nil => switch (other) {
                .Nil => return true,
                else => return false,
            },
            .Boolean => |a| switch (other) {
                .Boolean => |b| return a == b,
                else => return false,
            },
            .Integer => |a| switch (other) {
                .Integer => |b| return a.eql(b),
                else => return false,
            },
            .F32 => |a| switch (other) {
                .F32 => |b| return a == b,
                else => return false,
            },
            .F64 => |a| switch (other) {
                .F64 => |b| return a == b,
                else => return false,
            },
            .String => |a| switch (other) {
                .String => |b| return a.eql(b),
                else => return false,
            },
            .Binary => |a| switch (other) {
                .Binary => |b| return bytesEq(a, b),
                else => return false,
            },
            .Array => |a| switch (other) {
                .Array => |b| {
                    if (a.len != b.len) {
                        return false;
                    }
                    for (i of 0..a.len) {
                        if (!a[i].eql(b[i])) {
                            return false;
                        }
                    }
                    return true;
                },
                else => return false,
            },
            .Map => |a| switch (other) {
                .Map => |b| {
                    if (a.len != b.len) {
                        return false;
                    }
                    for (i of 0..a.len) {
                        if (!a[i].key.eql(b[i].key) || !a[i].val.eql(b[i].val)) {
                            return false;
                        }
                    }
                    return true;
                },
                else => return false,
            },
            .Ext => |a| switch (other) {
                .Ext => |b| return a.eql(b),
                else => return false,
            },
        }
    }

    /// Format a compact debug/display representation of `_` into `out`.
    pub fn appendDisplay(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): !void {
        switch (_) {
            .Nil => try out.appendSlice(alloc, "nil"),
            .Boolean => |b| try out.appendSlice(alloc, if (b) "true" else "false"),
            .Integer => |v| {
                let tmp: [32]u8 = undefined;
                const s = try v.formatBuf(&tmp);
                try out.appendSlice(alloc, s);
            },
            .F32 => |v| {
                let tmp: [64]u8 = undefined;
                const s = try std.fmt.bufPrint(&tmp, "{d}", .{v});
                try out.appendSlice(alloc, s);
            },
            .F64 => |v| {
                let tmp: [64]u8 = undefined;
                const s = try std.fmt.bufPrint(&tmp, "{d}", .{v});
                try out.appendSlice(alloc, s);
            },
            .String => |s| {
                try out.append(alloc, '"');
                try out.appendSlice(alloc, s.asBytes());
                try out.append(alloc, '"');
            },
            .Binary => |b| {
                try out.append(alloc, '[');
                for (i of 0..b.len) {
                    if (i > 0) {
                        try out.appendSlice(alloc, ", ");
                    }
                    let tmp: [8]u8 = undefined;
                    const s = try std.fmt.bufPrint(&tmp, "{d}", .{b[i]});
                    try out.appendSlice(alloc, s);
                }
                try out.append(alloc, ']');
            },
            .Array => |items| {
                try out.append(alloc, '[');
                for (i of 0..items.len) {
                    if (i > 0) {
                        try out.appendSlice(alloc, ", ");
                    }
                    try items[i].appendDisplay(alloc, out);
                }
                try out.append(alloc, ']');
            },
            .Map => |entries| {
                try out.append(alloc, '{');
                for (i of 0..entries.len) {
                    if (i > 0) {
                        try out.appendSlice(alloc, ", ");
                    }
                    try entries[i].key.appendDisplay(alloc, out);
                    try out.appendSlice(alloc, ": ");
                    try entries[i].val.appendDisplay(alloc, out);
                }
                try out.append(alloc, '}');
            },
            .Ext => |e| {
                let tmp: [32]u8 = undefined;
                const hdr = try std.fmt.bufPrint(&tmp, "Ext({d}, [", .{e.type_id});
                try out.appendSlice(alloc, hdr);
                for (i of 0..e.data.len) {
                    if (i > 0) {
                        try out.appendSlice(alloc, ", ");
                    }
                    let btmp: [8]u8 = undefined;
                    const bs = try std.fmt.bufPrint(&btmp, "{d}", .{e.data[i]});
                    try out.appendSlice(alloc, bs);
                }
                try out.appendSlice(alloc, "])");
            },
        }
    }

    /// Format `_` into a newly allocated display string (caller frees).
    pub fn toDisplayString(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        try _.appendDisplay(alloc, &out);
        return out.toOwnedSlice(alloc);
    }
}
