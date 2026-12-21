// Unsigned singleton constant markers: MustBeU8, MustBeU16, MustBeU32, MustBeU64, MustBeU128, MustBePosInt.
// Mirrors crates.io/monostate@1.0.3 unsigned monostate types.

const std = @import("std");
import { JSON, JsonValue } from "cap:json";
import {
    MonostateErr,
    formatUnsignedRadix,
    formatUnsignedExp,
} from "./format.cp";
import {
    Ordering,
    hashU128,
    cmpU128,
    matchJsonUnsigned,
    matchRawUnsignedJson,
} from "./hash_cmp.cp";

fn MustBeUnsignedImpl(comptime T: type, comptime V: T, comptime label: []const u8): type {
    return struct {
        const Self = @This();
        pub const VALUE: T = V;
        pub const ValueType = T;

        pub static fn init(): Self {
            return .{};
        }

        pub static fn default(): Self {
            return .{};
        }

        pub fn value(): T {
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

        pub fn eqlValue(v: T): bool {
            * = _;
            return V == v;
        }

        pub fn cmp(other: Self): Ordering {
            * = _;
            * = other;
            return Ordering.Equal;
        }

        pub fn cmpValue(v: T): Ordering {
            * = _;
            return cmpU128(@as(u128, V), @as(u128, v));
        }

        pub fn hash(): u64 {
            * = _;
            return hashU128(@as(u128, V));
        }

        pub static fn expecting(): []const u8 {
            return std.fmt.comptimePrint("{s} `{d}`", .{ label, V });
        }

        pub fn display(allocator: std.mem.Allocator): ([]u8)! {
            * = _;
            return formatUnsignedRadix(allocator, @as(u128, V), 10, false, "");
        }

        pub fn debug(allocator: std.mem.Allocator): ([]u8)! {
            return _.display(allocator);
        }

        pub fn binary(allocator: std.mem.Allocator): ([]u8)! {
            * = _;
            return formatUnsignedRadix(allocator, @as(u128, V), 2, false, "");
        }

        pub fn binaryAlternate(allocator: std.mem.Allocator): ([]u8)! {
            * = _;
            return formatUnsignedRadix(allocator, @as(u128, V), 2, false, "0b");
        }

        pub fn octal(allocator: std.mem.Allocator): ([]u8)! {
            * = _;
            return formatUnsignedRadix(allocator, @as(u128, V), 8, false, "");
        }

        pub fn octalAlternate(allocator: std.mem.Allocator): ([]u8)! {
            * = _;
            return formatUnsignedRadix(allocator, @as(u128, V), 8, false, "0o");
        }

        pub fn lowerHex(allocator: std.mem.Allocator): ([]u8)! {
            * = _;
            return formatUnsignedRadix(allocator, @as(u128, V), 16, false, "");
        }

        pub fn lowerHexAlternate(allocator: std.mem.Allocator): ([]u8)! {
            * = _;
            return formatUnsignedRadix(allocator, @as(u128, V), 16, false, "0x");
        }

        pub fn upperHex(allocator: std.mem.Allocator): ([]u8)! {
            * = _;
            return formatUnsignedRadix(allocator, @as(u128, V), 16, true, "");
        }

        pub fn upperHexAlternate(allocator: std.mem.Allocator): ([]u8)! {
            * = _;
            return formatUnsignedRadix(allocator, @as(u128, V), 16, true, "0x");
        }

        pub fn lowerExp(allocator: std.mem.Allocator): ([]u8)! {
            * = _;
            return formatUnsignedExp(allocator, @as(u128, V), false);
        }

        pub fn upperExp(allocator: std.mem.Allocator): ([]u8)! {
            * = _;
            return formatUnsignedExp(allocator, @as(u128, V), true);
        }

        pub fn writeJsonTo(allocator: std.mem.Allocator, out: *std.ArrayList(u8)): void! {
            const s = try _.display(allocator);
            defer { unsafe { allocator.free(s); } }
            try out.appendSlice(allocator, s);
        }

        pub fn serializeJson(allocator: std.mem.Allocator): ([]u8)! {
            return _.display(allocator);
        }

        pub static fn deserializeFromJsonValue(jv: JsonValue): Self! {
            try matchJsonUnsigned(jv, @as(u128, V));
            return .{};
        }

        pub static fn deserializeJson(allocator: std.mem.Allocator, src: []const u8): Self! {
            if (@as(u128, V) > @as(u128, std.math.maxInt(i64))) {
                try matchRawUnsignedJson(src, @as(u128, V));
                return .{};
            }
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

/// Zero-sized singleton marker for a compile-time `u8` value.
pub fn MustBeU8(comptime V: u8): type {
    return MustBeUnsignedImpl(u8, V, "u8");
}

/// Zero-sized singleton marker for a compile-time `u16` value.
pub fn MustBeU16(comptime V: u16): type {
    return MustBeUnsignedImpl(u16, V, "u16");
}

/// Zero-sized singleton marker for a compile-time `u32` value.
pub fn MustBeU32(comptime V: u32): type {
    return MustBeUnsignedImpl(u32, V, "u32");
}

/// Zero-sized singleton marker for a compile-time `u64` value.
pub fn MustBeU64(comptime V: u64): type {
    return MustBeUnsignedImpl(u64, V, "u64");
}

/// Zero-sized singleton marker for a compile-time `u128` value.
pub fn MustBeU128(comptime V: u128): type {
    return MustBeUnsignedImpl(u128, V, "u128");
}

/// Zero-sized singleton marker for an untyped non-negative integer literal (`MustBe!(42)`).
pub fn MustBePosInt(comptime V: u128): type {
    return MustBeUnsignedImpl(u128, V, "integer");
}
