// Source: crates.io/float_next_after@2.0.0 (https://gitlab.com/bronsonbdevost/next_afterf, MIT) | Upstream LOC: 184 -> CP LOC: 192 (104.3%)
// IEEE 754 next_after for f32 and f64: returns the next representable float value in the direction of y.
//
// Behavior (compatible with C standard library nextafter and IEEE 754):
// - x == y -> returns y (preserving sign of y when x = +0.0, y = -0.0 or vice versa)
// - x is NaN or y is NaN -> returns NaN
// - x == +infinity and y < x -> returns f64/f32 max finite value
// - x == -infinity and y > x -> returns f64/f32 min finite value
// - x == +infinity and y == +infinity -> returns +infinity
// - x == -infinity and y == -infinity -> returns -infinity
// - x == +/-0.0 and y > 0 -> returns smallest positive subnormal
// - x == +/-0.0 and y < 0 -> returns smallest negative subnormal
// - x == -0.0 and y == +0.0 -> returns +0.0
// - x == +0.0 and y == -0.0 -> returns -0.0

const std = @import("std");

/// Exact IEEE 754 bit patterns for f64 boundary values.
pub const F64_SMALLEST_POS_BITS: u64 = 0x0000_0000_0000_0001;
pub const F64_LARGEST_NEG_BITS: u64 = 0x8000_0000_0000_0001;
pub const F64_LARGEST_SUBNORMAL_BITS: u64 = 0x000F_FFFF_FFFF_FFFF;
pub const F64_SMALLEST_NORMAL_BITS: u64 = 0x0010_0000_0000_0000;
pub const F64_SIGN_BIT: u64 = 0x8000_0000_0000_0000;

/// Exact IEEE 754 bit patterns for f32 boundary values.
pub const F32_SMALLEST_POS_BITS: u32 = 0x0000_0001;
pub const F32_LARGEST_NEG_BITS: u32 = 0x8000_0001;
pub const F32_LARGEST_SUBNORMAL_BITS: u32 = 0x007F_FFFF;
pub const F32_SMALLEST_NORMAL_BITS: u32 = 0x0080_0000;
pub const F32_SIGN_BIT: u32 = 0x8000_0000;

/// Smallest positive subnormal f64 (`5e-324`).
pub const F64_SMALLEST_POS: f64 = @bitCast(F64_SMALLEST_POS_BITS);
/// Largest negative subnormal f64 (`-5e-324`).
pub const F64_LARGEST_NEG: f64 = @bitCast(F64_LARGEST_NEG_BITS);
/// Smallest positive subnormal f32 (`1e-45`).
pub const F32_SMALLEST_POS: f32 = @bitCast(F32_SMALLEST_POS_BITS);
/// Largest negative subnormal f32 (`-1e-45`).
pub const F32_LARGEST_NEG: f32 = @bitCast(F32_LARGEST_NEG_BITS);

/// Returns true if the sign bit of `x` is 0 (positive, including +0.0).
pub fn isSignPositiveF64(x: f64): bool {
    const bits: u64 = @bitCast(x);
    return (bits & F64_SIGN_BIT) == 0;
}

/// Returns true if the sign bit of `x` is 0 (positive, including +0.0).
pub fn isSignPositiveF32(x: f32): bool {
    const bits: u32 = @bitCast(x);
    return (bits & F32_SIGN_BIT) == 0;
}

/// Copies the sign of `y` onto `x` for `f64`.
pub fn copySignF64(x: f64, y: f64): f64 {
    if (isSignPositiveF64(x) == isSignPositiveF64(y)) {
        return x;
    } else {
        return -x;
    }
}

/// Copies the sign of `y` onto `x` for `f32`.
pub fn copySignF32(x: f32, y: f32): f32 {
    if (isSignPositiveF32(x) == isSignPositiveF32(y)) {
        return x;
    } else {
        return -x;
    }
}

/// Short-circuit check for special f64 operand pairs (equality, NaN, signed zero).
fn shortCircuitF64(x: f64, y: f64): f64? {
    // If x and y are equal (also -0.0 == 0.0 in IEEE 754), return y.
    if (y == x) {
        return y;
    }

    // If x or y is NaN, return NaN.
    if (std.math.isNan(x) || std.math.isNan(y)) {
        return std.math.nan(f64);
    }

    // Note: Infinity is intentionally not short-circuited here;
    // decrementing +inf bits yields MAX, incrementing -inf bits yields MIN.

    // If x is (+/-)0.0 and y != 0.0, return smallest subnormal signed toward y.
    if (x == 0.0) {
        return copySignF64(F64_SMALLEST_POS, y);
    }

    return null;
}

/// Short-circuit check for special f32 operand pairs (equality, NaN, signed zero).
fn shortCircuitF32(x: f32, y: f32): f32? {
    if (y == x) {
        return y;
    }

    if (std.math.isNan(x) || std.math.isNan(y)) {
        return std.math.nan(f32);
    }

    if (x == 0.0) {
        return copySignF32(F32_SMALLEST_POS, y);
    }

    return null;
}

/// Returns the next representable `f64` value from `x` in the direction of `y`.
pub fn nextAfterF64(x: f64, y: f64): f64 {
    const sc = shortCircuitF64(x, y);
    if (sc != null) {
        return sc.?;
    }

    const x_bits: u64 = @bitCast(x);
    const next_bits: u64 = if ((y > x) == (x > 0.0)) x_bits + 1 else x_bits - 1;
    const return_value: f64 = @bitCast(next_bits);

    if (return_value != 0.0) {
        return return_value;
    }

    // Preserve the sign of the input when stepping into zero.
    return copySignF64(return_value, x);
}

/// Returns the next representable `f32` value from `x` in the direction of `y`.
pub fn nextAfterF32(x: f32, y: f32): f32 {
    const sc = shortCircuitF32(x, y);
    if (sc != null) {
        return sc.?;
    }

    const x_bits: u32 = @bitCast(x);
    const next_bits: u32 = if ((y > x) == (x > 0.0)) x_bits + 1 else x_bits - 1;
    const return_value: f32 = @bitCast(next_bits);

    if (return_value != 0.0) {
        return return_value;
    }

    return copySignF32(return_value, x);
}

/// Returns the next representable `f64` toward +infinity.
pub fn nextUpF64(x: f64): f64 {
    return nextAfterF64(x, std.math.inf(f64));
}

/// Returns the next representable `f64` toward -infinity.
pub fn nextDownF64(x: f64): f64 {
    return nextAfterF64(x, -std.math.inf(f64));
}

/// Returns the next representable `f32` toward +infinity.
pub fn nextUpF32(x: f32): f32 {
    return nextAfterF32(x, std.math.inf(f32));
}

/// Returns the next representable `f32` toward -infinity.
pub fn nextDownF32(x: f32): f32 {
    return nextAfterF32(x, -std.math.inf(f32));
}

/// Object wrapper providing method-call syntax (`NextAfterF64.of(x).nextAfter(y)`).
pub struct NextAfterF64 {
    value: f64,

    pub static fn of(v: f64): NextAfterF64 {
        return NextAfterF64 { value: v };
    }

    pub fn nextAfter(y: f64): f64 {
        return nextAfterF64(_.value, y);
    }
}

/// Object wrapper providing method-call syntax (`NextAfterF32.of(x).nextAfter(y)`).
pub struct NextAfterF32 {
    value: f32,

    pub static fn of(v: f32): NextAfterF32 {
        return NextAfterF32 { value: v };
    }

    pub fn nextAfter(y: f32): f32 {
        return nextAfterF32(_.value, y);
    }
}
