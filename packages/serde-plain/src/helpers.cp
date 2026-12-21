// Comptime adapter helpers mirroring crates.io/serde_plain/src/macros.rs
const std = @import("std");
import { SerdePlainError, PlainError } from "./err.cp";
import { toString, toStringBuf } from "./ser.cp";
import { fromStr, fromStrAlloc } from "./de.cp";

/// Comptime plain-text codec bound to a concrete type `T`.
/// Mirrors `derive_fromstr_from_deserialize!` and `derive_display_from_serialize!`.
pub fn PlainCodec(comptime T: type): type {
    return struct {
        /// Parses `s` into `T` using `serde_plain::from_str`.
        pub static fn parse(s: []const u8): SerdePlainError!T {
            return fromStr(T, s);
        }

        /// Parses `s` into `T` with allocator support (for owned strings).
        pub static fn parseAlloc(alloc: std.mem.Allocator, s: []const u8): SerdePlainError!T {
            return fromStrAlloc(T, alloc, s);
        }

        /// Parses `s` into `T`, returning `fallback` on any error.
        pub static fn parseOr(s: []const u8, fallback: T): T {
            return fromStr(T, s) catch fallback;
        }

        /// Formats `val` into an owned UTF-8 string using `serde_plain::to_string`.
        pub static fn format(alloc: std.mem.Allocator, val: T): SerdePlainError![]u8 {
            return toString(alloc, val);
        }

        /// Formats `val` into a caller-provided stack buffer.
        pub static fn formatBuf(buf: []u8, val: T): SerdePlainError![]u8 {
            return toStringBuf(buf, val);
        }

        /// Round-trips `val` through plain-text serialization and deserialization.
        pub static fn roundtrip(alloc: std.mem.Allocator, val: T): SerdePlainError!T {
            const text = try toString(alloc, val);
            defer { unsafe { alloc.free(text); } }
            return fromStr(T, text);
        }
    };
}

/// Wrapper type holding a value `T` with built-in plain-string conversion methods.
/// Mirrors `derive_deserialize_from_fromstr!` and `derive_serialize_from_display!`.
pub fn Stringified(comptime T: type): type {
    return struct {
        inner: T,

        pub static fn init(val: T): @This() {
            const Self = @This();
            return Self { inner: val };
        }

        pub static fn parse(s: []const u8): SerdePlainError!@This() {
            const Self = @This();
            const v = try fromStr(T, s);
            return Self { inner: v };
        }

        pub fn toPlainString(alloc: std.mem.Allocator): SerdePlainError![]u8 {
            return toString(alloc, _.inner);
        }

        pub fn toPlainBuf(buf: []u8): SerdePlainError![]u8 {
            return toStringBuf(buf, _.inner);
        }

        pub fn unwrap(): T {
            return _.inner;
        }
    };
}

/// Case-insensitive enum variant parser helper for plain-text configs and headers.
pub fn parseEnumIgnoreCase(comptime E: type, s: []const u8): SerdePlainError!E {
    const field_names = @typeInfo(E).@"enum".field_names;
    inline for (fname of field_names) {
        if (std.ascii.eqlIgnoreCase(fname, s)) {
            return @field(E, fname);
        }
    }
    return SerdePlainError.InvalidEnumVariant;
}

/// Formats an enum variant name into a static string slice without allocation.
pub fn enumToStr(val: anytype): []const u8 {
    return @tagName(val);
}

/// Serializes an optional value, returning `default_str` when `null`.
pub fn optionalToString(alloc: std.mem.Allocator, val: anytype, default_str: []const u8): SerdePlainError![]u8 {
    if (inner := val) {
        return toString(alloc, inner);
    }
    return unsafe { alloc.dupe(u8, default_str) };
}
