// String singleton marker MustBeStr(V), universal MustBe(V) dispatcher, and JSON tag discriminators.
// Mirrors crates.io/monostate@1.0.3 src/string.rs, src/value.rs, and src/lib.rs.

const std = @import("std");
import { JSON, JsonValue } from "cap:json";
import { MonostateErr, writeJsonQuotedStr } from "./format.cp";
import { Ordering, hashStr, cmpStr } from "./hash_cmp.cp";
import { MustBeBool, MustBeChar } from "./bool_char.cp";
import { MustBeU8, MustBeU16, MustBeU32, MustBeU64, MustBeU128, MustBePosInt } from "./unsigned.cp";
import { MustBeI8, MustBeI16, MustBeI32, MustBeI64, MustBeI128, MustBeNegInt, MustBeInt } from "./signed.cp";

/// Type-level constant string wrapper (mirrors `monostate::ConstStr`).
pub fn ConstStr(comptime S: []const u8): type {
    return struct {
        pub const VALUE: []const u8 = S;
        pub const LEN: usize = S.len;
    };
}

/// Zero-sized singleton type that only deserializes from the exact string `V`.
pub fn MustBeStr(comptime V: []const u8): type {
    return struct {
        const Self = @This();
        pub const VALUE: []const u8 = V;
        pub const ValueType = []const u8;

        pub static fn init(): Self {
            return .{};
        }

        pub static fn default(): Self {
            return .{};
        }

        pub fn value(): []const u8 {
            * = _;
            return V;
        }

        pub fn len(): usize {
            * = _;
            return V.len;
        }

        pub fn isEmpty(): bool {
            * = _;
            return V.len == 0;
        }

        pub fn asBytes(): []const u8 {
            * = _;
            return V;
        }

        pub fn clone(): Self {
            * = _;
            return .{};
        }

        pub fn eql(other: Self): bool {
            * = _;
            * = other;
            return true;
        }

        pub fn eqlValue(s: []const u8): bool {
            * = _;
            return std.mem.eql(u8, V, s);
        }

        pub fn cmp(other: Self): Ordering {
            * = _;
            * = other;
            return Ordering.Equal;
        }

        pub fn cmpValue(s: []const u8): Ordering {
            * = _;
            return cmpStr(V, s);
        }

        pub fn hash(): u64 {
            * = _;
            return hashStr(V);
        }

        pub static fn expecting(allocator: std.mem.Allocator): ([]u8)! {
            let quoted: std.ArrayList(u8) = .empty;
            errdefer quoted.deinit(allocator);
            try writeJsonQuotedStr(allocator, &quoted, V);
            const q = try quoted.toOwnedSlice(allocator);
            defer { unsafe { allocator.free(q); } }
            return std.fmt.allocPrint(allocator, "string {s}", .{q});
        }

        pub fn display(allocator: std.mem.Allocator): ([]u8)! {
            * = _;
            return unsafe { allocator.dupe(u8, V) };
        }

        pub fn debug(allocator: std.mem.Allocator): ([]u8)! {
            * = _;
            let out: std.ArrayList(u8) = .empty;
            errdefer out.deinit(allocator);
            try writeJsonQuotedStr(allocator, &out, V);
            return out.toOwnedSlice(allocator);
        }

        pub fn writeJsonTo(allocator: std.mem.Allocator, out: *std.ArrayList(u8)): void! {
            * = _;
            try writeJsonQuotedStr(allocator, out, V);
        }

        pub fn serializeJson(allocator: std.mem.Allocator): ([]u8)! {
            let out: std.ArrayList(u8) = .empty;
            errdefer out.deinit(allocator);
            try _.writeJsonTo(allocator, &out);
            return out.toOwnedSlice(allocator);
        }

        pub static fn deserializeFromJsonValue(jv: JsonValue): Self! {
            if (jv.tag != .String) return MonostateErr.InvalidType;
            if (!std.mem.eql(u8, jv.str_val, V)) return MonostateErr.InvalidValue;
            return .{};
        }

        pub static fn deserializeJson(allocator: std.mem.Allocator, src: []const u8): Self! {
            let parsed = try JSON.parse(allocator, src);
            defer parsed.deinit(allocator);
            return deserializeFromJsonValue(parsed);
        }

        pub static fn validateJson(allocator: std.mem.Allocator, src: []const u8): bool {
            * = deserializeJson(allocator, src) catch return false;
            return true;
        }
    };
}

/// Universal compile-time `MustBe(V)` constructor mirroring Rust's `monostate::MustBe!(...)` macro.
/// Dispatches booleans -> `MustBeBool`, strings -> `MustBeStr`, integers -> `MustBeInt`/`MustBeU*`/`MustBeI*`,
/// and `u21` codepoints -> `MustBeChar`.
pub fn MustBe(comptime V: anytype): type {
    const T = @TypeOf(V);
    if (T == bool) return MustBeBool(V);
    if (T == u21) return MustBeChar(V);
    if (T == u8) return MustBeU8(V);
    if (T == u16) return MustBeU16(V);
    if (T == u32) return MustBeU32(V);
    if (T == u64) return MustBeU64(V);
    if (T == u128) return MustBeU128(V);
    if (T == i8) return MustBeI8(V);
    if (T == i16) return MustBeI16(V);
    if (T == i32) return MustBeI32(V);
    if (T == i64) return MustBeI64(V);
    if (T == i128) return MustBeI128(V);
    if (@typeInfo(T) == .comptime_int) {
        if (V >= 0) return MustBePosInt(V);
        return MustBeNegInt(V);
    }
    switch (@typeInfo(T)) {
        .pointer => |ptr| {
            if (ptr.size == .slice and ptr.child == u8) {
                return MustBeStr(V);
            }
            if (ptr.size == .one) {
                switch (@typeInfo(ptr.child)) {
                    .array => |arr| {
                        if (arr.child == u8) {
                            return MustBeStr(V[0..arr.len]);
                        }
                    },
                    else => {},
                }
            }
        },
        else => {},
    }
    @compileError("MustBe(...) requires a bool, integer, u21 char, or string literal");
}

/// Looks up `field_name` in a parsed JSON object `JsonValue` and validates it against monostate `MarkerType`.
pub fn validateJsonField(comptime MarkerType: type, obj: JsonValue, field_name: []const u8): MarkerType! {
    if (obj.tag != .Object) return MonostateErr.ExpectedObject;
    for (field of obj.obj_val) {
        if (std.mem.eql(u8, field.key, field_name)) {
            return MarkerType.deserializeFromJsonValue(field.value);
        }
    }
    return MonostateErr.MissingField;
}

/// Returns true iff JSON object `obj` contains `field_name` matching `MarkerType`.
pub fn matchJsonField(comptime MarkerType: type, obj: JsonValue, field_name: []const u8): bool {
    * = validateJsonField(MarkerType, obj, field_name) catch return false;
    return true;
}

/// Parses a JSON object string and checks whether `field_name` matches `MarkerType`.
pub fn matchJsonObjectTag(
    comptime MarkerType: type,
    allocator: std.mem.Allocator,
    json_src: []const u8,
    field_name: []const u8,
): bool! {
    let parsed = try JSON.parse(allocator, json_src);
    defer parsed.deinit(allocator);
    return matchJsonField(MarkerType, parsed, field_name);
}
