// Ported 1:1 from tiny-skia-path@0.12.0 `src/floating_point.rs`
const std = @import("std");
import { FiniteF32, NonZeroPositiveF32, NormalizedF32 } from "strict-num";

pub const FLOAT_PI: f32 = 3.14159265;
pub const F32_EPSILON: f32 = std.math.floatEps(f32);
pub const F32_MAX: f32 = std.math.floatMax(f32);
pub const F32_MIN: f32 = -std.math.floatMax(f32);

const MAX_I32_FITS_IN_F32: f32 = 2147483520.0;
const MIN_I32_FITS_IN_F32: f32 = -MAX_I32_FITS_IN_F32;

/// Return the closest `i32` for the given `f32`.
/// Returns `MAX_I32_FITS_IN_F32` as `i32` for NaN.
pub fn saturateFromF32(x_in: f32): i32 {
    let x = if (x_in < MAX_I32_FITS_IN_F32) x_in else MAX_I32_FITS_IN_F32;
    x = if (x > MIN_I32_FITS_IN_F32) x else MIN_I32_FITS_IN_F32;
    return @intFromFloat(x);
}

/// Return the closest `i32` for the given `f64`.
/// Returns `i32::MAX` for NaN.
pub fn saturateFromF64(x_in: f64): i32 {
    const max_f: f64 = @floatFromInt(std.math.maxInt(i32));
    const min_f: f64 = @floatFromInt(std.math.minInt(i32));
    let x = if (x_in < max_f) x_in else max_f;
    x = if (x > min_f) x else min_f;
    return @intFromFloat(x);
}

/// Floor `x` and saturate-cast to `i32`.
pub fn saturateFloor(x: f32): i32 {
    return saturateFromF32(@floor(x));
}

/// Ceil `x` and saturate-cast to `i32`.
pub fn saturateCeil(x: f32): i32 {
    return saturateFromF32(@ceil(x));
}

/// Round `x` (`floor(x) + 0.5`) and saturate-cast to `i32`.
pub fn saturateRound(x: f32): i32 {
    return saturateFromF32(@floor(x) + 0.5);
}

/// Convert a sign-bit int (float interpreted as `i32`) into a 2s-complement int.
/// Also converts `-0.0` (`0x80000000`) to `0`.
fn signBitTo2sCompliment(x_in: i32): i32 {
    let x = x_in;
    if (x < 0) {
        x &= 0x7FFFFFFF;
        x = -x;
    }
    return x;
}

/// Return the float as a 2s-complement `i32` for cheap ULP comparisons.
pub fn f32As2sCompliment(x: f32): i32 {
    const bits: i32 = @bitCast(x);
    return signBitTo2sCompliment(bits);
}

/// Non-panicking clamp matching Skia's `SkTPin` (returns `max_v` for NaN/inf).
pub fn boundF32(val: f32, min_v: f32, max_v: f32): f32 {
    let res = if (val < max_v) val else max_v;
    if (std.math.isNan(val)) {
        res = max_v;
    }
    if (res > min_v) {
        return res;
    }
    return min_v;
}

/// An immutable `f32` that is strictly larger than `0.0` and strictly less than `1.0`.
pub struct NormalizedF32Exclusive {
    inner: FiniteF32,

    /// A predefined `0.5` value.
    pub const HALF: NormalizedF32Exclusive = NormalizedF32Exclusive {
        inner: FiniteF32.newUnchecked(0.5),
    };

    /// Any valid value (`HALF`).
    pub const ANY: NormalizedF32Exclusive = NormalizedF32Exclusive {
        inner: FiniteF32.newUnchecked(0.5),
    };

    /// Creates a `NormalizedF32Exclusive` if `0.0 < n < 1.0`.
    pub static fn new(n: f32): NormalizedF32Exclusive? {
        if (n > 0.0 && n < 1.0) {
            if (f := FiniteF32.new(n)) {
                return NormalizedF32Exclusive { inner: f };
            }
        }
        return null;
    }

    /// Creates a `NormalizedF32Exclusive` clamping `n` into `[EPSILON, 1.0 - EPSILON]`.
    pub static fn newBounded(n: f32): NormalizedF32Exclusive {
        const clamped = boundF32(n, F32_EPSILON, 1.0 - F32_EPSILON);
        return NormalizedF32Exclusive {
            inner: FiniteF32.newUnchecked(clamped),
        };
    }

    /// Returns the underlying `f32`.
    pub fn get(): f32 {
        return _.inner.get();
    }

    /// Converts into `NormalizedF32` (`[0.0, 1.0]`).
    pub fn toNormalized(): NormalizedF32 {
        return NormalizedF32.newUnchecked(_.inner.get());
    }

    pub fn eql(other: NormalizedF32Exclusive): bool {
        return _.inner.eq(other.inner);
    }
}
