// Signed singleton constant markers: MustBeI8, MustBeI16, MustBeI32, MustBeI64, MustBeI128, MustBeNegInt, MustBeInt.
// Mirrors crates.io/monostate@1.0.3 signed monostate types.

const std = @import("std");
import { JSON, JsonValue } from "cap:json";
import {
    MonostateErr,
    formatSignedDec,
    formatSignedRadix,
    formatSignedExp,
} from "./format.cp";
import {
    Ordering,
    hashI128,
    cmpI128,
    matchJsonSigned,
    matchRawSignedJson,
} from "./hash_cmp.cp";

fn MustBeSignedImpl(comptime T: type, comptime V: T, comptime bits: u8, comptime label: []const u8): type {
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
            return cmpI128(@as(i128, V), @as(i128, v));
        }

        pub fn hash(): u64 {
            * = _;
            return hashI128(@as(i128, V));
        }

        pub static fn expecting(): []const u8 {
            return std.fmt.comptimePrint("{s} `{d}`", .{ label, V });
        }

        pub fn display(allocator: std.mem.Allocator): ([]u8)! {
            * = _;
            return formatSignedDec(allocator, @as(i128, V));
        }

        pub fn debug(allocator: std.mem.Allocator): ([]u8)! {
            return _.display(allocator);
        }

        pub fn binary(allocator: std.mem.Allocator): ([]u8)! {
            * = _;
            return formatSignedRadix(allocator, @as(i128, V), bits, 2, false, "");
        }

        pub fn binaryAlternate(allocator: std.mem.Allocator): ([]u8)! {
            * = _;
            return formatSignedRadix(allocator, @as(i128, V), bits, 2, false, "0b");
        }

        pub fn octal(allocator: std.mem.Allocator): ([]u8)! {
            * = _;
            return formatSignedRadix(allocator, @as(i128, V), bits, 8, false, "");
        }

        pub fn octalAlternate(allocator: std.mem.Allocator): ([]u8)! {
            * = _;
            return formatSignedRadix(allocator, @as(i128, V), bits, 8, false, "0o");
        }

        pub fn lowerHex(allocator: std.mem.Allocator): ([]u8)! {
            * = _;
            return formatSignedRadix(allocator, @as(i128, V), bits, 16, false, "");
        }

        pub fn lowerHexAlternate(allocator: std.mem.Allocator): ([]u8)! {
            * = _;
            return formatSignedRadix(allocator, @as(i128, V), bits, 16, false, "0x");
        }

        pub fn upperHex(allocator: std.mem.Allocator): ([]u8)! {
            * = _;
            return formatSignedRadix(allocator, @as(i128, V), bits, 16, true, "");
        }

        pub fn upperHexAlternate(allocator: std.mem.Allocator): ([]u8)! {
            * = _;
            return formatSignedRadix(allocator, @as(i128, V), bits, 16, true, "0x");
        }

        pub fn lowerExp(allocator: std.mem.Allocator): ([]u8)! {
            * = _;
            return formatSignedExp(allocator, @as(i128, V), false);
        }

        pub fn upperExp(allocator: std.mem.Allocator): ([]u8)! {
            * = _;
            return formatSignedExp(allocator, @as(i128, V), true);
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
            try matchJsonSigned(jv, @as(i128, V));
            return .{};
        }

        pub static fn deserializeJson(allocator: std.mem.Allocator, src: []const u8): Self! {
            const v128: i128 = @as(i128, V);
            if (v128 < @as(i128, std.math.minInt(i64)) or v128 > @as(i128, std.math.maxInt(i64))) {
                try matchRawSignedJson(src, v128);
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

/// Zero-sized singleton marker for a compile-time `i8` value.
pub fn MustBeI8(comptime V: i8): type {
    return MustBeSignedImpl(i8, V, 8, "i8");
}

/// Zero-sized singleton marker for a compile-time `i16` value.
pub fn MustBeI16(comptime V: i16): type {
    return MustBeSignedImpl(i16, V, 16, "i16");
}

/// Zero-sized singleton marker for a compile-time `i32` value.
pub fn MustBeI32(comptime V: i32): type {
    return MustBeSignedImpl(i32, V, 32, "i32");
}

/// Zero-sized singleton marker for a compile-time `i64` value.
pub fn MustBeI64(comptime V: i64): type {
    return MustBeSignedImpl(i64, V, 64, "i64");
}

/// Zero-sized singleton marker for a compile-time `i128` value.
pub fn MustBeI128(comptime V: i128): type {
    return MustBeSignedImpl(i128, V, 128, "i128");
}

/// Zero-sized singleton marker for an untyped negative integer literal (`MustBe!(-1)`).
pub fn MustBeNegInt(comptime V: i128): type {
    return MustBeSignedImpl(i128, V, 128, "integer");
}

/// Zero-sized singleton marker for any signed or non-negative integer literal (`MustBeInt(200)` / `MustBeInt(-1)`).
pub fn MustBeInt(comptime V: i128): type {
    return MustBeSignedImpl(i128, V, 128, "integer");
}
