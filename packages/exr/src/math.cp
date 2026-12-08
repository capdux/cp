// Math utilities, 2D vectors, rounding modes, and IEEE 754 half-precision (f16) arithmetic.
// Ported from crates.io/exr@1.74.3 `src/math.rs` plus `half::f16` support.

const std = @import("std");
import {
    ExrError,
    i32ToUsize,
    usizeToI32,
    checkedAddI32,
    checkedSubI32,
    checkedMulUsize,
} from "./error.cp";

/// Simple two-dimensional vector of `usize` coordinates or dimensions.
pub struct Vec2Usize {
    pub x: usize,
    pub y: usize,

    pub static fn new(x: usize, y: usize): Vec2Usize {
        return Vec2Usize { x: x, y: y };
    }

    pub static fn zero(): Vec2Usize {
        return Vec2Usize { x: 0, y: 0 };
    }

    pub fn width(): usize {
        return _.x;
    }

    pub fn height(): usize {
        return _.y;
    }

    pub fn area(): usize {
        return _.x * _.y;
    }

    pub fn checkedArea(): usize ! ExrError {
        return checkedMulUsize(_.x, _.y);
    }

    pub fn max(other: Vec2Usize): Vec2Usize {
        return Vec2Usize {
            x: if (_.x > other.x) _.x else other.x,
            y: if (_.y > other.y) _.y else other.y,
        };
    }

    pub fn min(other: Vec2Usize): Vec2Usize {
        return Vec2Usize {
            x: if (_.x < other.x) _.x else other.x,
            y: if (_.y < other.y) _.y else other.y,
        };
    }

    pub fn add(other: Vec2Usize): Vec2Usize {
        return Vec2Usize { x: _.x + other.x, y: _.y + other.y };
    }

    pub fn sub(other: Vec2Usize): Vec2Usize {
        return Vec2Usize { x: _.x - other.x, y: _.y - other.y };
    }

    pub fn mul(other: Vec2Usize): Vec2Usize {
        return Vec2Usize { x: _.x * other.x, y: _.y * other.y };
    }

    pub fn div(other: Vec2Usize): Vec2Usize {
        return Vec2Usize { x: _.x / other.x, y: _.y / other.y };
    }

    pub fn eql(other: Vec2Usize): bool {
        return _.x == other.x && _.y == other.y;
    }

    /// Convert this 2D coordinate into a flat row-major index for `resolution`.
    pub fn flatIndexForSize(resolution: Vec2Usize): usize {
        return _.y * resolution.x + _.x;
    }

    /// Convert to `Vec2I32`, returning an error if either coordinate exceeds `i32` max.
    pub fn toI32(): Vec2I32 ! ExrError {
        const ix = usizeToI32(_.x) catch return ExrError.IntegerOverflow;
        const iy = usizeToI32(_.y) catch return ExrError.IntegerOverflow;
        return Vec2I32 { x: ix, y: iy };
    }

    /// Convert to `Vec2I32`, clamping or panicking on overflow (convenience).
    pub fn toI32Unchecked(): Vec2I32 {
        return Vec2I32 { x: _.x as i32, y: _.y as i32 };
    }
}

/// Simple two-dimensional vector of `i32` coordinates or offsets.
pub struct Vec2I32 {
    pub x: i32,
    pub y: i32,

    pub static fn new(x: i32, y: i32): Vec2I32 {
        return Vec2I32 { x: x, y: y };
    }

    pub static fn zero(): Vec2I32 {
        return Vec2I32 { x: 0, y: 0 };
    }

    pub fn width(): i32 {
        return _.x;
    }

    pub fn height(): i32 {
        return _.y;
    }

    pub fn area(): i32 {
        return _.x * _.y;
    }

    pub fn max(other: Vec2I32): Vec2I32 {
        return Vec2I32 {
            x: if (_.x > other.x) _.x else other.x,
            y: if (_.y > other.y) _.y else other.y,
        };
    }

    pub fn min(other: Vec2I32): Vec2I32 {
        return Vec2I32 {
            x: if (_.x < other.x) _.x else other.x,
            y: if (_.y < other.y) _.y else other.y,
        };
    }

    pub fn add(other: Vec2I32): Vec2I32 {
        return Vec2I32 { x: _.x + other.x, y: _.y + other.y };
    }

    pub fn checkedAdd(other: Vec2I32): Vec2I32 ! ExrError {
        const rx = checkedAddI32(_.x, other.x) catch return ExrError.IntegerOverflow;
        const ry = checkedAddI32(_.y, other.y) catch return ExrError.IntegerOverflow;
        return Vec2I32 { x: rx, y: ry };
    }

    pub fn sub(other: Vec2I32): Vec2I32 {
        return Vec2I32 { x: _.x - other.x, y: _.y - other.y };
    }

    pub fn checkedSub(other: Vec2I32): Vec2I32 ! ExrError {
        const rx = checkedSubI32(_.x, other.x) catch return ExrError.IntegerOverflow;
        const ry = checkedSubI32(_.y, other.y) catch return ExrError.IntegerOverflow;
        return Vec2I32 { x: rx, y: ry };
    }

    pub fn neg(): Vec2I32 {
        return Vec2I32 { x: -_.x, y: -_.y };
    }

    pub fn eql(other: Vec2I32): bool {
        return _.x == other.x && _.y == other.y;
    }

    /// Try to convert to `Vec2Usize`, returning an error on negative numbers.
    pub fn toUsize(): Vec2Usize ! ExrError {
        const ux = i32ToUsize(_.x) catch return ExrError.Invalid;
        const uy = i32ToUsize(_.y) catch return ExrError.Invalid;
        return Vec2Usize { x: ux, y: uy };
    }
}

/// Simple two-dimensional vector of `f32` coordinates (e.g. chromaticities, screen window center).
pub struct Vec2F32 {
    pub x: f32,
    pub y: f32,

    pub static fn new(x: f32, y: f32): Vec2F32 {
        return Vec2F32 { x: x, y: y };
    }

    pub static fn zero(): Vec2F32 {
        return Vec2F32 { x: 0.0, y: 0.0 };
    }

    pub fn add(other: Vec2F32): Vec2F32 {
        return Vec2F32 { x: _.x + other.x, y: _.y + other.y };
    }

    pub fn sub(other: Vec2F32): Vec2F32 {
        return Vec2F32 { x: _.x - other.x, y: _.y - other.y };
    }

    pub fn scale(s: f32): Vec2F32 {
        return Vec2F32 { x: _.x * s, y: _.y * s };
    }

    pub fn eql(other: Vec2F32): bool {
        return _.x == other.x && _.y == other.y;
    }
}

/// Construct a `Vec2Usize` shorthand.
pub fn vec2Usize(x: usize, y: usize): Vec2Usize {
    return Vec2Usize { x: x, y: y };
}

/// Construct a `Vec2I32` shorthand.
pub fn vec2I32(x: i32, y: i32): Vec2I32 {
    return Vec2I32 { x: x, y: y };
}

/// Construct a `Vec2F32` shorthand.
pub fn vec2F32(x: f32, y: f32): Vec2F32 {
    return Vec2F32 { x: x, y: y };
}

/// Computes `floor(log2(x))`. Returns 0 when `number` is 0.
pub fn floorLog2(number_in: u32): u32 {
    let number = number_in;
    let log: u32 = 0;
    while (number > 1) {
        log += 1;
        number >>= 1;
    }
    return log;
}

/// Computes `ceil(log2(x))`. Returns 0 when `number` is 0.
pub fn ceilLog2(number_in: u32): u32 {
    let number = number_in;
    let log: u32 = 0;
    let round_up: u32 = 0;
    while (number > 1) {
        if ((number & 1) != 0) {
            round_up = 1;
        }
        log += 1;
        number >>= 1;
    }
    return log + round_up;
}

/// Round up or down in OpenEXR mipmap / ripmap / tile level calculations.
pub enum RoundingMode: u8 {
    /// Round down (floor).
    down = 0,
    /// Round up (ceil).
    up = 1,

    /// Compute `floor(log2(n))` or `ceil(log2(n))` according to rounding mode.
    pub fn log2(number: u32): u32 {
        return switch (_) {
            .down => floorLog2(number),
            .up => ceilLog2(number),
        };
    }

    /// Divide `dividend` by `divisor` (both positive, `divisor >= 1`) with this rounding mode.
    pub fn divideUsize(dividend: usize, divisor: usize): usize {
        if (divisor == 0) return 0;
        return switch (_) {
            .up => (dividend + divisor - 1) / divisor,
            .down => dividend / divisor,
        };
    }

    /// Divide `u32` `dividend` by `divisor` with this rounding mode.
    pub fn divideU32(dividend: u32, divisor: u32): u32 {
        if (divisor == 0) return 0;
        return switch (_) {
            .up => (dividend + divisor - 1) / divisor,
            .down => dividend / divisor,
        };
    }

    /// Divide `i32` `dividend` by `divisor` (both non-negative, `divisor >= 1`).
    pub fn divideI32(dividend: i32, divisor: i32): i32 {
        if (divisor <= 0) return 0;
        return switch (_) {
            .up => @divTrunc(dividend + divisor - 1, divisor),
            .down => @divTrunc(dividend, divisor),
        };
    }
}

/// OpenEXR integer floor division (`div_p`): rounds towards negative infinity.
/// Matches `ImfMath.h` `divp(x, y)` for positive `y`.
pub fn divP(x: i32, y: i32): i32 {
    if (x >= 0) {
        if (y >= 0) {
            return @divTrunc(x, y);
        } else {
            return -@divTrunc(x, -y);
        }
    } else {
        if (y >= 0) {
            return -@divTrunc(y - 1 - x, y);
        } else {
            return @divTrunc(-y - 1 - x, -y);
        }
    }
}

/// OpenEXR positive modulo (`mod_p`): result always has the sign of `y` (non-negative for `y > 0`).
/// Matches `ImfMath.h` `modp(x, y)`.
pub fn modP(x: i32, y: i32): i32 {
    return x - y * divP(x, y);
}

/// Compute `div_p` for `usize` (always non-negative, equivalent to integer division).
pub fn divPUsize(x: usize, y: usize): usize {
    if (y == 0) return 0;
    return x / y;
}

/// Compute `mod_p` for `usize`.
pub fn modPUsize(x: usize, y: usize): usize {
    if (y == 0) return 0;
    return x % y;
}

// ============================================================================
// IEEE 754 binary16 (Half-Precision Floating Point) — `F16`
// ============================================================================

/// IEEE 754 binary16 half-precision floating-point value stored as its raw 16-bit representation.
/// Provides exact bit-level conversion to/from `f32` and `f64` (round-to-nearest-even)
/// matching `half::f16` and OpenEXR `Imath::half`.
pub struct F16 {
    pub bits: u16,

    /// +0.0
    pub const ZERO: F16 = F16 { bits: 0x0000 };
    /// -0.0
    pub const NEG_ZERO: F16 = F16 { bits: 0x8000 };
    /// 1.0
    pub const ONE: F16 = F16 { bits: 0x3C00 };
    /// -1.0
    pub const NEG_ONE: F16 = F16 { bits: 0xBC00 };
    /// 2.0
    pub const TWO: F16 = F16 { bits: 0x4000 };
    /// 0.5
    pub const HALF: F16 = F16 { bits: 0x3800 };
    /// Largest finite `f16` value (65504.0).
    pub const MAX: F16 = F16 { bits: 0x7BFF };
    /// Smallest finite `f16` value (-65504.0).
    pub const MIN: F16 = F16 { bits: 0xFBFF };
    /// Smallest positive normal `f16` value (2^-14 ≈ 6.1035e-5).
    pub const MIN_POSITIVE: F16 = F16 { bits: 0x0400 };
    /// Machine epsilon (2^-10 ≈ 0.0009765625).
    pub const EPSILON: F16 = F16 { bits: 0x1400 };
    /// Positive infinity.
    pub const INFINITY: F16 = F16 { bits: 0x7C00 };
    /// Negative infinity.
    pub const NEG_INFINITY: F16 = F16 { bits: 0xFC00 };
    /// Canonical quiet NaN.
    pub const NAN: F16 = F16 { bits: 0x7E00 };

    /// Construct an `F16` from its raw IEEE 754 16-bit pattern.
    pub static fn fromBits(bits: u16): F16 {
        return F16 { bits: bits };
    }

    /// Return the raw IEEE 754 16-bit pattern.
    pub fn toBits(): u16 {
        return _.bits;
    }

    /// Construct an `F16` from little-endian bytes.
    pub static fn fromLeBytes(bytes: [2]u8): F16 {
        return F16 { bits: std.mem.readInt(u16, &bytes, .little) };
    }

    /// Convert this `F16` to little-endian bytes.
    pub fn toLeBytes(): [2]u8 {
        let out: [2]u8 = [0, 0];
        std.mem.writeInt(u16, &out, _.bits, .little);
        return out;
    }

    /// Convert a 32-bit `f32` to IEEE 754 `F16` using round-to-nearest-even.
    pub static fn fromF32(value: f32): F16 {
        return F16 { bits: f32ToF16Bits(value) };
    }

    /// Convert a 64-bit `f64` to IEEE 754 `F16`.
    pub static fn fromF64(value: f64): F16 {
        return F16 { bits: f32ToF16Bits(value as f32) };
    }

    /// Convert this `F16` to a 32-bit `f32` losslessly.
    pub fn toF32(): f32 {
        return f16BitsToF32(_.bits);
    }

    /// Convert this `F16` to a 64-bit `f64` losslessly.
    pub fn toF64(): f64 {
        return f16BitsToF32(_.bits) as f64;
    }

    /// Returns `true` if this value is NaN.
    pub fn isNan(): bool {
        return (_.bits & 0x7FFF) > 0x7C00;
    }

    /// Returns `true` if this value is +Inf or -Inf.
    pub fn isInfinite(): bool {
        return (_.bits & 0x7FFF) == 0x7C00;
    }

    /// Returns `true` if this value is finite (neither NaN nor infinite).
    pub fn isFinite(): bool {
        return (_.bits & 0x7C00) != 0x7C00;
    }

    /// Returns `true` if this value is neither zero, subnormal, infinite, nor NaN.
    pub fn isNormal(): bool {
        const exp = _.bits & 0x7C00;
        return exp != 0 && exp != 0x7C00;
    }

    /// Returns `true` if this value is a non-zero subnormal number.
    pub fn isSubnormal(): bool {
        return (_.bits & 0x7C00) == 0 && (_.bits & 0x03FF) != 0;
    }

    /// Returns `true` if the sign bit is set (negative or -0.0 or negative NaN).
    pub fn isSignNegative(): bool {
        return (_.bits & 0x8000) != 0;
    }

    /// Returns `true` if the sign bit is clear.
    pub fn isSignPositive(): bool {
        return (_.bits & 0x8000) == 0;
    }

    /// Return the absolute value (clears the sign bit).
    pub fn abs(): F16 {
        return F16 { bits: _.bits & 0x7FFF };
    }

    /// Negate the value (flips the sign bit).
    pub fn neg(): F16 {
        return F16 { bits: _.bits ^ 0x8000 };
    }

    pub fn add(other: F16): F16 {
        return F16.fromF32(_.toF32() + other.toF32());
    }

    pub fn sub(other: F16): F16 {
        return F16.fromF32(_.toF32() - other.toF32());
    }

    pub fn mul(other: F16): F16 {
        return F16.fromF32(_.toF32() * other.toF32());
    }

    pub fn div(other: F16): F16 {
        return F16.fromF32(_.toF32() / other.toF32());
    }

    pub fn min(other: F16): F16 {
        if (_.isNan()) return other;
        if (other.isNan()) return _;
        return if (_.toF32() <= other.toF32()) _ else other;
    }

    pub fn max(other: F16): F16 {
        if (_.isNan()) return other;
        if (other.isNan()) return _;
        return if (_.toF32() >= other.toF32()) _ else other;
    }

    pub fn clamp(lo: F16, hi: F16): F16 {
        return _.max(lo).min(hi);
    }

    /// Exact bitwise equality (treats +0.0 != -0.0 and identical NaNs as equal).
    pub fn bitsEql(other: F16): bool {
        return _.bits == other.bits;
    }

    /// Floating-point equality (IEEE 754 semantics: NaN != NaN, +0.0 == -0.0).
    pub fn eql(other: F16): bool {
        if (_.isNan() || other.isNan()) return false;
        if ((_.bits & 0x7FFF) == 0 && (other.bits & 0x7FFF) == 0) return true;
        return _.bits == other.bits;
    }
}

/// Convert IEEE 754 `f32` to 16-bit IEEE 754 `binary16` bits (round-to-nearest-even).
pub fn f32ToF16Bits(value: f32): u16 {
    const bits: u32 = @bitCast(value);
    const sign: u32 = (bits >> 16) & 0x8000;
    const abs_bits: u32 = bits & 0x7FFF_FFFF;

    // NaN or Inf
    if (abs_bits >= 0x7F80_0000) {
        if (abs_bits > 0x7F80_0000) {
            // NaN: preserve payload and force quiet bit
            const payload: u32 = (abs_bits >> 13) & 0x03FF;
            return (sign | 0x7C00 | 0x0200 | payload) as u16;
        }
        return (sign | 0x7C00) as u16;
    }

    // Overflow to infinity (>= 65520.0, i.e., 0x477F_E000 rounds to 0x7C00)
    if (abs_bits >= 0x4780_0000) {
        return (sign | 0x7C00) as u16;
    }

    // Subnormal or underflow to zero (< 2^-14, exponent < 113 -> abs_bits < 0x3880_0000)
    if (abs_bits < 0x3880_0000) {
        if (abs_bits < 0x3300_0000) {
            // Too small even for smallest subnormal (2^-25)
            return sign as u16;
        }
        const exp: i32 = ((abs_bits >> 23) as i32) - 127;
        const mant: u32 = (abs_bits & 0x007F_FFFF) | 0x0080_0000;
        const shift: u5 = (-14 - exp) as u5;
        // Shift mantissa right by (shift + 13) with round-to-nearest-even
        const total_shift: u5 = shift + 13;
        const half_bit: u32 = (@as(u32, 1) << (total_shift - 1));
        const mask: u32 = (@as(u32, 1) << total_shift) - 1;
        const remainder: u32 = mant & mask;
        let sub_mant: u32 = mant >> total_shift;
        if (remainder > half_bit || (remainder == half_bit && (sub_mant & 1) != 0)) {
            sub_mant += 1;
        }
        return (sign | sub_mant) as u16;
    }

    // Normal number: re-bias exponent from 127 to 15 (subtract 112)
    const exp_h: u32 = ((abs_bits >> 23) - 112) << 10;
    const mant_h: u32 = (abs_bits >> 13) & 0x03FF;
    const rem: u32 = abs_bits & 0x1FFF;
    let combined: u32 = exp_h | mant_h;
    if (rem > 0x1000 || (rem == 0x1000 && (combined & 1) != 0)) {
        combined += 1;
    }
    return (sign | combined) as u16;
}

/// Convert 16-bit IEEE 754 `binary16` bits to IEEE 754 `f32`.
pub fn f16BitsToF32(h: u16): f32 {
    const sign: u32 = ((h as u32) & 0x8000) << 16;
    const exp: u32 = ((h as u32) >> 10) & 0x1F;
    let mant: u32 = (h as u32) & 0x03FF;

    if (exp == 0) {
        if (mant == 0) {
            return @bitCast(sign);
        }
        // Subnormal: normalize mantissa
        let e: u32 = 127 - 14;
        while ((mant & 0x0400) == 0) {
            mant <<= 1;
            e -= 1;
        }
        mant &= 0x03FF;
        const bits: u32 = sign | (e << 23) | (mant << 13);
        return @bitCast(bits);
    }

    if (exp == 31) {
        if (mant == 0) {
            const bits: u32 = sign | 0x7F80_0000;
            return @bitCast(bits);
        }
        // NaN: preserve payload and set quiet bit
        const bits: u32 = sign | 0x7FC0_0000 | (mant << 13);
        return @bitCast(bits);
    }

    const f32_exp: u32 = (exp + (127 - 15)) << 23;
    const bits: u32 = sign | f32_exp | (mant << 13);
    return @bitCast(bits);
}

/// Clamp `f32` to `[lo, hi]`.
pub fn clampF32(v: f32, lo: f32, hi: f32): f32 {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

/// Clamp `usize` to `[lo, hi]`.
pub fn clampUsize(v: usize, lo: usize, hi: usize): usize {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

/// Compute `min(a, b)` for `usize`.
pub fn minUsize(a: usize, b: usize): usize {
    return if (a < b) a else b;
}

/// Compute `max(a, b)` for `usize`.
pub fn maxUsize(a: usize, b: usize): usize {
    return if (a > b) a else b;
}

/// Compute `min(a, b)` for `i32`.
pub fn minI32(a: i32, b: i32): i32 {
    return if (a < b) a else b;
}

/// Compute `max(a, b)` for `i32`.
pub fn maxI32(a: i32, b: i32): i32 {
    return if (a > b) a else b;
}

/// Compute absolute value of `i32` as `u32`.
pub fn absI32(v: i32): u32 {
    if (v >= 0) return v as u32;
    return (-(v as i64)) as u32;
}
