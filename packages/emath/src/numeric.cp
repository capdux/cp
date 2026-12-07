// packages/emath/src/numeric.cp — Numeric type trait helpers mirroring emath::Numeric
const std = @import("std");

/// Compile-time metadata and f64 conversion helpers for numeric types (`emath::Numeric`).
pub fn Numeric(comptime T: type): type {
    return struct {
        /// True for integer types, false for floating-point types.
        pub const INTEGRAL: bool = switch (@typeInfo(T)) {
            .int => true,
            else => false,
        };

        /// Minimum finite representable value as `T`.
        pub const MIN: T = switch (@typeInfo(T)) {
            .int => std.math.minInt(T),
            .float => -std.math.floatMax(T),
            else => @compileError("Numeric requires int or float"),
        };

        /// Maximum finite representable value as `T`.
        pub const MAX: T = switch (@typeInfo(T)) {
            .int => std.math.maxInt(T),
            .float => std.math.floatMax(T),
            else => @compileError("Numeric requires int or float"),
        };

        /// Minimum value as `f64`.
        pub const MIN_F64: f64 = switch (@typeInfo(T)) {
            .int => @floatFromInt(std.math.minInt(T)),
            .float => -@as(f64, std.math.floatMax(T)),
            else => 0.0,
        };

        /// Maximum value as `f64`.
        pub const MAX_F64: f64 = switch (@typeInfo(T)) {
            .int => @floatFromInt(std.math.maxInt(T)),
            .float => @as(f64, std.math.floatMax(T)),
            else => 0.0,
        };

        /// Convert `T` to `f64`.
        pub static fn toF64(val: T): f64 {
            return switch (@typeInfo(T)) {
                .int => @floatFromInt(val),
                .float => @floatCast(val),
                else => 0.0,
            };
        }

        /// Convert `f64` to `T` with clamping & rounding for integral types.
        pub static fn fromF64(num: f64): T {
            return switch (@typeInfo(T)) {
                .float => @floatCast(num),
                .int => {
                    if (std.math.isNan(num)) return 0;
                    const rounded = @round(num);
                    if (rounded <= MIN_F64) return MIN;
                    if (rounded >= MAX_F64) return MAX;
                    return @intFromFloat(rounded);
                },
                else => 0,
            };
        }

        /// Check if `val` is finite (always true for integers).
        pub static fn isFinite(val: T): bool {
            return switch (@typeInfo(T)) {
                .int => true,
                .float => std.math.isFinite(val),
                else => false,
            };
        }

        /// Clamp `val` to `[lo, hi]`.
        pub static fn clamp(val: T, lo: T, hi: T): T {
            if (val < lo) return lo;
            if (val > hi) return hi;
            return val;
        }
    };
}

/// Convert any numeric `T` to `f64`.
pub fn numericToF64(comptime T: type, val: T): f64 {
    return Numeric(T).toF64(val);
}

/// Convert `f64` to any numeric `T`.
pub fn numericFromF64(comptime T: type, num: f64): T {
    return Numeric(T).fromF64(num);
}

/// Returns true if numeric type `T` is integral.
pub fn numericIsIntegral(comptime T: type): bool {
    return Numeric(T).INTEGRAL;
}
