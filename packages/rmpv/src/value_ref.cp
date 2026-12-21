// Borrowed zero-copy dynamic MessagePack value (`rmpv::ValueRef<'a>`).
// String, Binary, and Ext payloads borrow directly from the input byte slice without copying.
// Container slices (`Array` and `Map`) are allocated with an explicit allocator and freed via `deinit`.

const std = @import("std");
import { bytesEq } from "cap:bin";
import { Integer } from "./integer.cp";
import { Utf8StringRef } from "./utf8_string.cp";

/// Discriminant tag for `ValueRef`.
pub enum ValueRefTag {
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

/// Key-value pair entry inside a `ValueRef.Map`.
pub struct MapEntryRef {
    key: ValueRef,
    val: ValueRef,

    pub static fn init(k: ValueRef, v: ValueRef): MapEntryRef {
        return MapEntryRef{ .key = k, .val = v };
    }
}

/// Borrowed MessagePack extension payload `(type_id, data)`.
pub struct ExtValueRef {
    type_id: i8,
    data: []const u8,

    pub static fn init(type_id: i8, data: []const u8): ExtValueRef {
        return ExtValueRef{ .type_id = type_id, .data = data };
    }

    pub fn eql(other: ExtValueRef): bool {
        return _.type_id == other.type_id && bytesEq(_.data, other.data);
    }
}

/// Borrowed zero-copy representation of any MessagePack value (`rmpv::ValueRef<'a>`).
pub union(ValueRefTag) ValueRef {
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
    /// A borrowed UTF-8 (or raw) MessagePack string.
    String: Utf8StringRef,
    /// A borrowed binary byte slice.
    Binary: []const u8,
    /// An ordered sequence of `ValueRef` elements.
    Array: []ValueRef,
    /// An ordered list of `(key, value)` pairs.
    Map: []MapEntryRef,
    /// An extended MessagePack type carrying `(i8, []const u8)`.
    Ext: ExtValueRef,

    // --- Constructors ---

    /// Construct a `ValueRef.Nil`.
    pub static fn nil(): ValueRef {
        return ValueRef{ .Nil = {} };
    }

    /// Construct a `ValueRef.Boolean`.
    pub static fn fromBool(v: bool): ValueRef {
        return ValueRef{ .Boolean = v };
    }

    /// Construct a `ValueRef.Integer` from an `Integer`.
    pub static fn fromInteger(v: Integer): ValueRef {
        return ValueRef{ .Integer = v };
    }

    /// Construct a `ValueRef.Integer` from a `u64`.
    pub static fn fromU64(v: u64): ValueRef {
        return ValueRef{ .Integer = Integer.fromU64(v) };
    }

    /// Construct a `ValueRef.Integer` from an `i64`.
    pub static fn fromI64(v: i64): ValueRef {
        return ValueRef{ .Integer = Integer.fromI64(v) };
    }

    /// Construct a `ValueRef.F32`.
    pub static fn fromF32(v: f32): ValueRef {
        return ValueRef{ .F32 = v };
    }

    /// Construct a `ValueRef.F64`.
    pub static fn fromF64(v: f64): ValueRef {
        return ValueRef{ .F64 = v };
    }

    /// Construct a `ValueRef.String` borrowing `s`.
    pub static fn fromStr(s: []const u8): ValueRef {
        return ValueRef{ .String = Utf8StringRef.fromStr(s) };
    }

    /// Construct a `ValueRef.String` from a `Utf8StringRef`.
    pub static fn fromUtf8Ref(s: Utf8StringRef): ValueRef {
        return ValueRef{ .String = s };
    }

    /// Construct a `ValueRef.Binary` borrowing `bytes`.
    pub static fn fromBinary(bytes: []const u8): ValueRef {
        return ValueRef{ .Binary = bytes };
    }

    /// Construct a `ValueRef.Array` from a slice of `ValueRef`.
    pub static fn fromArray(items: []ValueRef): ValueRef {
        return ValueRef{ .Array = items };
    }

    /// Construct a `ValueRef.Map` from a slice of `MapEntryRef`.
    pub static fn fromMap(entries: []MapEntryRef): ValueRef {
        return ValueRef{ .Map = entries };
    }

    /// Construct a `ValueRef.Ext` borrowing `data`.
    pub static fn fromExt(type_id: i8, data: []const u8): ValueRef {
        return ValueRef{ .Ext = ExtValueRef.init(type_id, data) };
    }

    // --- Resource management ---

    /// Recursively free any `Array` / `Map` container slices allocated during decoding.
    /// Does NOT free borrowed `String`, `Binary`, or `Ext` slices.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.*) {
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
            else => {},
        }
        _.* = ValueRef.nil();
    }

    // --- Predicates ---

    /// Returns `true` if `_` is `Nil`.
    pub fn isNil(): bool {
        switch (_) {
            .Nil => return true,
            else => return false,
        }
    }

    /// Returns `true` if `_` is `Boolean`.
    pub fn isBool(): bool {
        switch (_) {
            .Boolean => return true,
            else => return false,
        }
    }

    /// Returns `true` if `_` is an `Integer` representable as `i64`.
    pub fn isI64(): bool {
        switch (_) {
            .Integer => |v| return v.isI64(),
            else => return false,
        }
    }

    /// Returns `true` if `_` is an `Integer` representable as `u64`.
    pub fn isU64(): bool {
        switch (_) {
            .Integer => |v| return v.isU64(),
            else => return false,
        }
    }

    /// Returns `true` if `_` is `F32`.
    pub fn isF32(): bool {
        switch (_) {
            .F32 => return true,
            else => return false,
        }
    }

    /// Returns `true` if `_` is `F64`.
    pub fn isF64(): bool {
        switch (_) {
            .F64 => return true,
            else => return false,
        }
    }

    /// Returns `true` if `_` is `Integer`, `F32`, or `F64`.
    pub fn isNumber(): bool {
        switch (_) {
            .Integer, .F32, .F64 => return true,
            else => return false,
        }
    }

    /// Returns `true` if `_` is a valid UTF-8 `String`.
    pub fn isStr(): bool {
        switch (_) {
            .String => |s| return s.isStr(),
            else => return false,
        }
    }

    /// Returns `true` if `_` is `Binary`.
    pub fn isBin(): bool {
        switch (_) {
            .Binary => return true,
            else => return false,
        }
    }

    /// Returns `true` if `_` is `Array`.
    pub fn isArray(): bool {
        switch (_) {
            .Array => return true,
            else => return false,
        }
    }

    /// Returns `true` if `_` is `Map`.
    pub fn isMap(): bool {
        switch (_) {
            .Map => return true,
            else => return false,
        }
    }

    /// Returns `true` if `_` is `Ext`.
    pub fn isExt(): bool {
        switch (_) {
            .Ext => return true,
            else => return false,
        }
    }

    // --- Accessors ---

    /// If `_` is `Boolean`, returns the bool; otherwise `null`.
    pub fn asBool(): bool? {
        switch (_) {
            .Boolean => |b| return b,
            else => return null,
        }
    }

    /// If `_` is `Integer` fitting in `i64`, returns it; otherwise `null`.
    pub fn asI64(): i64? {
        switch (_) {
            .Integer => |v| return v.asI64(),
            else => return null,
        }
    }

    /// If `_` is `Integer` fitting in `u64`, returns it; otherwise `null`.
    pub fn asU64(): u64? {
        switch (_) {
            .Integer => |v| return v.asU64(),
            else => return null,
        }
    }

    /// If `_` is numeric (`Integer`, `F32`, or `F64`), returns its `f64` value; otherwise `null`.
    pub fn asF64(): f64? {
        switch (_) {
            .Integer => |v| return v.asF64(),
            .F32 => |v| return @floatCast(v),
            .F64 => |v| return v,
            else => return null,
        }
    }

    /// If `_` is `F32`, returns it; otherwise `null`.
    pub fn asF32(): f32? {
        switch (_) {
            .F32 => |v| return v,
            else => return null,
        }
    }

    /// If `_` is a valid UTF-8 `String`, returns its slice; otherwise `null`.
    pub fn asStr(): ([]const u8)? {
        switch (_) {
            .String => |s| return s.asStr(),
            else => return null,
        }
    }

    /// If `_` is `Binary` or `String`, returns the raw bytes; otherwise `null`.
    pub fn asSlice(): ([]const u8)? {
        switch (_) {
            .String => |s| return s.asBytes(),
            .Binary => |b| return b,
            else => return null,
        }
    }

    /// If `_` is `Array`, returns its element slice; otherwise `null`.
    pub fn asArray(): ([]const ValueRef)? {
        switch (_) {
            .Array => |items| return items,
            else => return null,
        }
    }

    /// If `_` is `Map`, returns its entry slice; otherwise `null`.
    pub fn asMap(): ([]const MapEntryRef)? {
        switch (_) {
            .Map => |entries| return entries,
            else => return null,
        }
    }

    /// If `_` is `Ext`, returns its `ExtValueRef`; otherwise `null`.
    pub fn asExt(): ExtValueRef? {
        switch (_) {
            .Ext => |e| return e,
            else => return null,
        }
    }

    /// Index into an `Array` value by position, returning `null` if out of bounds or not an array.
    pub fn getIndex(idx: usize): ValueRef? {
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

    /// Look up a key in a `Map` value by `ValueRef` equality.
    pub fn getKey(key: ValueRef): ValueRef? {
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

    /// Look up a UTF-8 string key in a `Map` value.
    pub fn getKeyStr(key: []const u8): ValueRef? {
        return _.getKey(ValueRef.fromStr(key));
    }

    /// Returns the human-readable MessagePack type name of this `ValueRef`.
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

    /// Deep structural equality comparison between two `ValueRef`s.
    pub fn eql(other: ValueRef): bool {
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

    /// Format a compact debug/display string of `_` into `out_list`.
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
}
