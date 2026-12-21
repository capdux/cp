// Singleton constant markers MustBeBool(V) and MustBeChar(V).
// Mirrors crates.io/monostate@1.0.3 MustBeBool<V> & MustBeChar<V>.

const std = @import("std");
import { JSON, JsonValue } from "cap:json";
import {
    MonostateErr,
    formatDebugChar,
    encodeCharUtf8,
    decodeSingleCharUtf8,
    writeJsonQuotedStr,
} from "./format.cp";
import {
    Ordering,
    hashBool,
    hashU128,
    cmpBool,
    cmpU128,
} from "./hash_cmp.cp";

/// Zero-sized singleton type that only deserializes from the exact boolean `V`.
pub fn MustBeBool(comptime V: bool): type {
    return struct {
        const Self = @This();
        pub const VALUE: bool = V;
        pub const ValueType = bool;

        pub static fn init(): Self {
            return .{};
        }

        pub static fn default(): Self {
            return .{};
        }

        pub fn value(): bool {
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

        pub fn eqlValue(v: bool): bool {
            * = _;
            return V == v;
        }

        pub fn cmp(other: Self): Ordering {
            * = _;
            * = other;
            return Ordering.Equal;
        }

        pub fn cmpValue(v: bool): Ordering {
            * = _;
            return cmpBool(V, v);
        }

        pub fn hash(): u64 {
            * = _;
            return hashBool(V);
        }

        pub static fn expecting(): []const u8 {
            return if (V) "boolean `true`" else "boolean `false`";
        }

        pub fn display(allocator: std.mem.Allocator): ([]u8)! {
            * = _;
            return unsafe { allocator.dupe(u8, if (V) "true" else "false") };
        }

        pub fn debug(allocator: std.mem.Allocator): ([]u8)! {
            return _.display(allocator);
        }

        pub fn writeJsonTo(allocator: std.mem.Allocator, out: *std.ArrayList(u8)): void! {
            * = _;
            try out.appendSlice(allocator, if (V) "true" else "false");
        }

        pub fn serializeJson(allocator: std.mem.Allocator): ([]u8)! {
            * = _;
            return unsafe { allocator.dupe(u8, if (V) "true" else "false") };
        }

        pub static fn deserializeFromJsonValue(jv: JsonValue): Self! {
            if (jv.tag != .Bool) return MonostateErr.InvalidType;
            if (jv.bool_val != V) return MonostateErr.InvalidValue;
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

/// Zero-sized singleton type that only deserializes from the exact Unicode scalar value `V`.
pub fn MustBeChar(comptime V: u21): type {
    return struct {
        const Self = @This();
        pub const VALUE: u21 = V;
        pub const ValueType = u21;

        pub static fn init(): Self {
            return .{};
        }

        pub static fn default(): Self {
            return .{};
        }

        pub fn value(): u21 {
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

        pub fn eqlValue(v: u21): bool {
            * = _;
            return V == v;
        }

        pub fn cmp(other: Self): Ordering {
            * = _;
            * = other;
            return Ordering.Equal;
        }

        pub fn cmpValue(v: u21): Ordering {
            * = _;
            return cmpU128(V, v);
        }

        pub fn hash(): u64 {
            * = _;
            return hashU128(V);
        }

        pub static fn expecting(allocator: std.mem.Allocator): ([]u8)! {
            const dbg = try formatDebugChar(allocator, V);
            defer { unsafe { allocator.free(dbg); } }
            return std.fmt.allocPrint(allocator, "char {s}", .{dbg});
        }

        pub fn display(allocator: std.mem.Allocator): ([]u8)! {
            * = _;
            return encodeCharUtf8(allocator, V);
        }

        pub fn debug(allocator: std.mem.Allocator): ([]u8)! {
            * = _;
            return formatDebugChar(allocator, V);
        }

        pub fn writeJsonTo(allocator: std.mem.Allocator, out: *std.ArrayList(u8)): void! {
            * = _;
            const utf8 = try encodeCharUtf8(allocator, V);
            defer { unsafe { allocator.free(utf8); } }
            try writeJsonQuotedStr(allocator, out, utf8);
        }

        pub fn serializeJson(allocator: std.mem.Allocator): ([]u8)! {
            let out: std.ArrayList(u8) = .empty;
            errdefer out.deinit(allocator);
            try _.writeJsonTo(allocator, &out);
            return out.toOwnedSlice(allocator);
        }

        pub static fn deserializeFromJsonValue(jv: JsonValue): Self! {
            if (jv.tag != .String) return MonostateErr.InvalidType;
            const cp = try decodeSingleCharUtf8(jv.str_val);
            if (cp != V) return MonostateErr.InvalidValue;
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
