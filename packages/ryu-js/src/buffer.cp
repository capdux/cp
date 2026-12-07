// Safe ECMAScript-compliant `Buffer` API for formatting `f32` and `f64` values.
// Ported 1:1 from `ryu-js@1.0.4/src/buffer/mod.rs`.

const std = @import("std");
import { format32, format64 } from "./pretty.cp";
import { format64ToFixed, MAX_BUFFER_SIZE } from "./to_fixed.cp";

/// ECMAScript string representation of `NaN`.
pub const NAN_STR: []const u8 = "NaN";
/// ECMAScript string representation of `+Infinity`.
pub const INFINITY_STR: []const u8 = "Infinity";
/// ECMAScript string representation of `-Infinity`.
pub const NEG_INFINITY_STR: []const u8 = "-Infinity";

/// Size in bytes of the internal `Buffer` formatting array (`132`).
pub const BUFFER_SIZE: usize = MAX_BUFFER_SIZE;

/// Check whether an `f32` is non-finite (`NaN`, `+Infinity`, or `-Infinity`).
pub fn isNonfiniteF32(f: f32): bool {
    const EXP_MASK: u32 = 0x7f800000;
    const bits: u32 = @as(u32, @bitCast(f));
    return (bits & EXP_MASK) == EXP_MASK;
}

/// Format a non-finite `f32` as `"NaN"`, `"Infinity"`, or `"-Infinity"`.
pub fn formatNonfiniteF32(f: f32): []const u8 {
    const MANTISSA_MASK: u32 = 0x007fffff;
    const SIGN_MASK: u32 = 0x80000000;
    const bits: u32 = @as(u32, @bitCast(f));
    if ((bits & MANTISSA_MASK) != 0) {
        return NAN_STR;
    } else if ((bits & SIGN_MASK) != 0) {
        return NEG_INFINITY_STR;
    } else {
        return INFINITY_STR;
    }
}

/// Check whether an `f64` is non-finite (`NaN`, `+Infinity`, or `-Infinity`).
pub fn isNonfiniteF64(f: f64): bool {
    const EXP_MASK: u64 = 0x7ff0000000000000;
    const bits: u64 = @as(u64, @bitCast(f));
    return (bits & EXP_MASK) == EXP_MASK;
}

/// Format a non-finite `f64` as `"NaN"`, `"Infinity"`, or `"-Infinity"`.
pub fn formatNonfiniteF64(f: f64): []const u8 {
    const MANTISSA_MASK: u64 = 0x000fffffffffffff;
    const SIGN_MASK: u64 = 0x8000000000000000;
    const bits: u64 = @as(u64, @bitCast(f));
    if ((bits & MANTISSA_MASK) != 0) {
        return NAN_STR;
    } else if ((bits & SIGN_MASK) != 0) {
        return NEG_INFINITY_STR;
    } else {
        return INFINITY_STR;
    }
}

/// Safe stack-allocated API for formatting IEEE-754 floating point numbers to ECMAScript text.
///
/// Mirrors Rust `ryu_js::Buffer`.
pub struct Buffer {
    bytes: [132]u8,

    /// Construct a new stack-allocated `Buffer`.
    pub static fn new(): Buffer {
        return Buffer { bytes: undefined };
    }

    /// Construct a default `Buffer` (alias of `new()`).
    pub static fn defaultValue(): Buffer {
        return Buffer.new();
    }

    /// Format an `f64` (including `NaN`, `Infinity`, `-Infinity`) into this buffer and return the slice.
    pub fn formatF64(*_, f: f64): []const u8 {
        if (isNonfiniteF64(f)) {
            return formatNonfiniteF64(f);
        }
        return _.formatFiniteF64(f);
    }

    /// Format a known-finite `f64` into this buffer and return the slice.
    pub fn formatFiniteF64(*_, f: f64): []const u8 {
        const n = format64(f, _.bytes[0..]);
        std.debug.assert(n <= _.bytes.len);
        return _.bytes[0..n];
    }

    /// Format an `f32` (including `NaN`, `Infinity`, `-Infinity`) into this buffer and return the slice.
    pub fn formatF32(*_, f: f32): []const u8 {
        if (isNonfiniteF32(f)) {
            return formatNonfiniteF32(f);
        }
        return _.formatFiniteF32(f);
    }

    /// Format a known-finite `f32` into this buffer and return the slice.
    pub fn formatFiniteF32(*_, f: f32): []const u8 {
        const n = format32(f, _.bytes[0..]);
        std.debug.assert(n <= _.bytes.len);
        return _.bytes[0..n];
    }

    /// Format any `f32` or `f64` value into this buffer (generic comptime dispatch mirroring `Buffer::format<F: Float>`).
    pub fn format(*_, comptime F: type, f: F): []const u8 {
        if (F == f64) {
            return _.formatF64(f);
        } else if (F == f32) {
            return _.formatF32(f);
        } else {
            @compileError("ryu-js Buffer.format only supports f32 and f64");
        }
    }

    /// Format any known-finite `f32` or `f64` value into this buffer (generic comptime dispatch mirroring `Buffer::format_finite<F: Float>`).
    pub fn formatFinite(*_, comptime F: type, f: F): []const u8 {
        if (F == f64) {
            return _.formatFiniteF64(f);
        } else if (F == f32) {
            return _.formatFiniteF32(f);
        } else {
            @compileError("ryu-js Buffer.formatFinite only supports f32 and f64");
        }
    }

    /// Format an `f64` into this buffer using ECMAScript `Number.prototype.toFixed(fraction_digits)`.
    ///
    /// `fraction_digits` is clamped to `[0, 100]` inclusive.
    /// Non-finite values return `"NaN"`, `"Infinity"`, or `"-Infinity"`.
    pub fn formatToFixed(*_, f: f64, fraction_digits: u8): []const u8 {
        const clamped: u8 = if (fraction_digits > 100) 100 else fraction_digits;
        if (isNonfiniteF64(f)) {
            return formatNonfiniteF64(f);
        }
        const n = format64ToFixed(f, clamped, _.bytes[0..]);
        std.debug.assert(n <= _.bytes.len);
        return _.bytes[0..n];
    }
}
