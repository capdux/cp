// SuperJSON rich value representation covering all JS types supported by SuperJSON 2.2.7:
// undefined, null, boolean, number (including NaN/Infinity/-Infinity/-0), bigint, string,
// Date, RegExp, URL, Error, Symbol, TypedArray (all 11 variants), Set, Map, Array, Object, Custom.
const std = @import("std");

pub const TypedArrayKind = enum {
    Int8Array,
    Uint8Array,
    Int16Array,
    Uint16Array,
    Int32Array,
    Uint32Array,
    Float32Array,
    Float64Array,
    Uint8ClampedArray,
    BigInt64Array,
    BigUint64Array,

    pub fn name(): []const u8 {
        return switch (_) {
            .Int8Array => "Int8Array",
            .Uint8Array => "Uint8Array",
            .Int16Array => "Int16Array",
            .Uint16Array => "Uint16Array",
            .Int32Array => "Int32Array",
            .Uint32Array => "Uint32Array",
            .Float32Array => "Float32Array",
            .Float64Array => "Float64Array",
            .Uint8ClampedArray => "Uint8ClampedArray",
            .BigInt64Array => "BigInt64Array",
            .BigUint64Array => "BigUint64Array",
        };
    }

    pub static fn parseName(s: []const u8): TypedArrayKind? {
        if (std.mem.eql(u8, s, "Int8Array")) return .Int8Array;
        if (std.mem.eql(u8, s, "Uint8Array")) return .Uint8Array;
        if (std.mem.eql(u8, s, "Int16Array")) return .Int16Array;
        if (std.mem.eql(u8, s, "Uint16Array")) return .Uint16Array;
        if (std.mem.eql(u8, s, "Int32Array")) return .Int32Array;
        if (std.mem.eql(u8, s, "Uint32Array")) return .Uint32Array;
        if (std.mem.eql(u8, s, "Float32Array")) return .Float32Array;
        if (std.mem.eql(u8, s, "Float64Array")) return .Float64Array;
        if (std.mem.eql(u8, s, "Uint8ClampedArray")) return .Uint8ClampedArray;
        if (std.mem.eql(u8, s, "BigInt64Array")) return .BigInt64Array;
        if (std.mem.eql(u8, s, "BigUint64Array")) return .BigUint64Array;
        return null;
    }

    pub fn isBigInt(): bool {
        return _ == .BigInt64Array or _ == .BigUint64Array;
    }
};

pub struct RegExpValue {
    pub pattern: []const u8,
    pub flags: []const u8,
}

pub struct ErrorValue {
    pub name: []const u8,
    pub message: []const u8,
    pub stack: ([]const u8)? = null,
    pub cause: (*SuperValue)? = null,
    pub extra: []const ObjectEntry = &.{},
}

pub struct TypedArrayValue {
    pub kind: TypedArrayKind,
    pub numbers: []const f64 = &.{},
    pub bigints: []const []const u8 = &.{},
}

pub struct MapEntry {
    pub key: SuperValue,
    pub val: SuperValue,
}

pub struct ObjectEntry {
    pub key: []const u8,
    pub val: SuperValue,
}

pub struct CustomValue {
    pub type_name: []const u8,
    pub payload: *SuperValue,
}

pub struct ClassInstance {
    pub class_name: []const u8,
    pub fields: []const ObjectEntry,
}

pub const SuperValue = union(enum) {
    undefined_val,
    null_val,
    bool_val: bool,
    int_val: i64,
    float_val: f64,
    bigint_val: []const u8,
    string_val: []const u8,
    date_val: i64,
    regexp_val: RegExpValue,
    url_val: []const u8,
    error_val: ErrorValue,
    symbol_val: []const u8,
    typed_array_val: TypedArrayValue,
    set_val: []const SuperValue,
    map_val: []const MapEntry,
    array_val: []const SuperValue,
    object_val: []const ObjectEntry,
    class_val: ClassInstance,
    custom_val: CustomValue,

    pub fn isPrimitive(): bool {
        return switch (_) {
            .undefined_val, .null_val, .bool_val, .int_val, .float_val, .bigint_val, .string_val, .symbol_val => true,
            else => false,
        };
    }

    pub fn isNegativeZero(): bool {
        return switch (_) {
            .float_val => |f| f == 0.0 and std.math.signbit(f),
            else => false,
        };
    }

    pub fn isNonFiniteFloat(): bool {
        return switch (_) {
            .float_val => |f| std.math.isNan(f) or std.math.isInf(f),
            else => false,
        };
    }

    /// Look up a field on an `.object_val` or `.class_val` by key name.
    pub fn getField(key: []const u8): SuperValue? {
        const entries: []const ObjectEntry = switch (_) {
            .object_val => |e| e,
            .class_val => |c| c.fields,
            else => return null,
        };
        for (entry of entries) {
            if (std.mem.eql(u8, entry.key, key)) return entry.val;
        }
        return null;
    }

    /// Deep equality comparison handling NaN, -0, Sets, Maps, Dates, RegExps, TypedArrays, etc.
    pub fn eql(other: SuperValue): bool {
        if (std.meta.activeTag(_) != std.meta.activeTag(other)) return false;
        return switch (_) {
            .undefined_val, .null_val => true,
            .bool_val => |a| a == other.bool_val,
            .int_val => |a| a == other.int_val,
            .float_val => |a| {
                const b = other.float_val;
                if (std.math.isNan(a) and std.math.isNan(b)) return true;
                if (a == 0.0 and b == 0.0) return std.math.signbit(a) == std.math.signbit(b);
                return a == b;
            },
            .bigint_val => |a| std.mem.eql(u8, a, other.bigint_val),
            .string_val => |a| std.mem.eql(u8, a, other.string_val),
            .date_val => |a| a == other.date_val,
            .regexp_val => |a| std.mem.eql(u8, a.pattern, other.regexp_val.pattern) and
                std.mem.eql(u8, a.flags, other.regexp_val.flags),
            .url_val => |a| std.mem.eql(u8, a, other.url_val),
            .symbol_val => |a| std.mem.eql(u8, a, other.symbol_val),
            .error_val => |a| std.mem.eql(u8, a.name, other.error_val.name) and
                std.mem.eql(u8, a.message, other.error_val.message) and
                eqlObjectEntries(a.extra, other.error_val.extra),
            .typed_array_val => |a| {
                const b = other.typed_array_val;
                if (a.kind != b.kind or a.numbers.len != b.numbers.len or a.bigints.len != b.bigints.len) return false;
                for (i of 0..a.numbers.len) {
                    const x = a.numbers[i];
                    const y = b.numbers[i];
                    if (std.math.isNan(x) and std.math.isNan(y)) continue;
                    if (x == 0.0 and y == 0.0 and std.math.signbit(x) == std.math.signbit(y)) continue;
                    if (x != y) return false;
                }
                for (i of 0..a.bigints.len) {
                    if (!std.mem.eql(u8, a.bigints[i], b.bigints[i])) return false;
                }
                return true;
            },
            .set_val => |a| eqlSuperSlice(a, other.set_val),
            .map_val => |a| {
                const b = other.map_val;
                if (a.len != b.len) return false;
                for (i of 0..a.len) {
                    if (!a[i].key.eql(b[i].key) or !a[i].val.eql(b[i].val)) return false;
                }
                return true;
            },
            .array_val => |a| eqlSuperSlice(a, other.array_val),
            .object_val => |a| eqlObjectEntries(a, other.object_val),
            .class_val => |a| std.mem.eql(u8, a.class_name, other.class_val.class_name) and
                eqlObjectEntries(a.fields, other.class_val.fields),
            .custom_val => |a| std.mem.eql(u8, a.type_name, other.custom_val.type_name) and
                a.payload.eql(other.custom_val.payload.*),
        };
    }
};

fn eqlSuperSlice(a: []const SuperValue, b: []const SuperValue): bool {
    if (a.len != b.len) return false;
    for (i of 0..a.len) {
        if (!a[i].eql(b[i])) return false;
    }
    return true;
}

fn eqlObjectEntries(a: []const ObjectEntry, b: []const ObjectEntry): bool {
    if (a.len != b.len) return false;
    for (i of 0..a.len) {
        if (!std.mem.eql(u8, a[i].key, b[i].key) or !a[i].val.eql(b[i].val)) return false;
    }
    return true;
}

/// Convert a `std.json.Value` to a `SuperValue` allocated in `arena`.
pub fn superFromJson(arena: std.mem.Allocator, jv: std.json.Value): !SuperValue {
    return switch (jv) {
        .null => .null_val,
        .bool => |b| .{ .bool_val = b },
        .integer => |n| .{ .int_val = n },
        .float => |f| .{ .float_val = f },
        .number_string => |s| .{ .float_val = std.fmt.parseFloat(f64, s) catch 0.0 },
        .string => |s| .{ .string_val = try arena.dupe(u8, s) },
        .array => |arr| {
            let items = try arena.alloc(SuperValue, arr.items.len);
            for (i of 0..arr.items.len) {
                items[i] = try superFromJson(arena, arr.items[i]);
            }
            return .{ .array_val = items };
        },
        .object => |obj| {
            let entries = try arena.alloc(ObjectEntry, obj.count());
            let it = obj.iterator();
            let idx: usize = 0;
            while (kv := it.next()) {
                entries[idx] = ObjectEntry {
                    key: try arena.dupe(u8, kv.key_ptr.*),
                    val: try superFromJson(arena, kv.value_ptr.*),
                };
                idx += 1;
            }
            return .{ .object_val = entries };
        },
    };
}

/// Write a `std.json.Value` to an `ArrayListUnmanaged(u8)` buffer as compact JSON.
pub fn writeJsonValue(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), jv: std.json.Value): !void {
    switch (jv) {
        .null => try out.appendSlice(alloc, "null"),
        .bool => |b| try out.appendSlice(alloc, if (b) "true" else "false"),
        .integer => |n| {
            const s = try std.fmt.allocPrint(alloc, "{d}", .{ n });
            defer { unsafe { alloc.free(s); } }
            try out.appendSlice(alloc, s);
        },
        .float => |f| {
            const s = try std.fmt.allocPrint(alloc, "{d}", .{ f });
            defer { unsafe { alloc.free(s); } }
            try out.appendSlice(alloc, s);
        },
        .number_string => |s| try out.appendSlice(alloc, s),
        .string => |s| try writeJsonString(alloc, out, s),
        .array => |arr| {
            try out.append(alloc, '[');
            for (i of 0..arr.items.len) {
                if (i > 0) try out.append(alloc, ',');
                try writeJsonValue(alloc, out, arr.items[i]);
            }
            try out.append(alloc, ']');
        },
        .object => |obj| {
            try out.append(alloc, '{');
            let it = obj.iterator();
            let first = true;
            while (kv := it.next()) {
                if (!first) try out.append(alloc, ',');
                first = false;
                try writeJsonString(alloc, out, kv.key_ptr.*);
                try out.append(alloc, ':');
                try writeJsonValue(alloc, out, kv.value_ptr.*);
            }
            try out.append(alloc, '}');
        },
    }
}

/// Write a JSON-escaped string with surrounding double quotes.
pub fn writeJsonString(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), s: []const u8): !void {
    try out.append(alloc, '"');
    for (c of s) {
        switch (c) {
            '"' => try out.appendSlice(alloc, "\\\""),
            '\\' => try out.appendSlice(alloc, "\\\\"),
            '\n' => try out.appendSlice(alloc, "\\n"),
            '\r' => try out.appendSlice(alloc, "\\r"),
            '\t' => try out.appendSlice(alloc, "\\t"),
            0x08 => try out.appendSlice(alloc, "\\b"),
            0x0c => try out.appendSlice(alloc, "\\f"),
            else => {
                if (c < 0x20) {
                    const hex = try std.fmt.allocPrint(alloc, "\\u{x:0>4}", .{ c });
                    defer { unsafe { alloc.free(hex); } }
                    try out.appendSlice(alloc, hex);
                } else {
                    try out.append(alloc, c);
                }
            },
        }
    }
    try out.append(alloc, '"');
}
