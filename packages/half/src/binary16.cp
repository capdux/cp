// Source: crates.io/half (https://github.com/VoidStarKat/half-rs)
// Port of `half/src/binary16.rs` — IEEE 754-2008 binary16 (`f16` / `F16`) half-precision float.

import {
    FpCategory,
    Ordering,
    ParseFloatError,
    cmp_u16,
    cmp_i16,
    u16_to_le_bytes,
    u16_to_be_bytes,
    u16_to_ne_bytes,
    u16_from_le_bytes,
    u16_from_be_bytes,
    u16_from_ne_bytes,
} from "./leading_zeros.cp";
import {
    f32_to_f16,
    f32_to_f16_fallback,
    f64_to_f16,
    f64_to_f16_fallback,
    f16_to_f32,
    f16_to_f32_fallback,
    f16_to_f64,
    f16_to_f64_fallback,
    add_f16,
    subtract_f16,
    multiply_f16,
    divide_f16,
    remainder_f16,
} from "./binary16_convert.cp";

/// A 16-bit floating point type implementing the IEEE 754-2008 standard `binary16` a.k.a "half"
/// format (1-bit sign, 5-bit exponent with bias 15, 10-bit significand).
///
/// Mirrors Rust `half::f16` (named `F16` in CP to avoid shadowing Zig's primitive `f16`).
@[Copy, Clone, PartialEq, Debug, Hash]
pub struct F16 {
    /// Raw IEEE 754-2008 binary16 16-bit storage representation.
    pub bits: u16,

    // ========================================================================
    // IEEE 754-2008 binary16 Constants (38 constants mirroring `half::f16`)
    // ========================================================================

    /// Approximate number of significant digits in base 10.
    pub const DIGITS: u32 = 3;
    /// Machine epsilon value of `F16` (`2^-10 = 0.0009765625`).
    pub const EPSILON: F16 = F16 { bits: 0x1400 };
    /// Positive infinity (+∞).
    pub const INFINITY: F16 = F16 { bits: 0x7C00 };
    /// Number of significant digits in base 2.
    pub const MANTISSA_DIGITS: u32 = 11;
    /// Largest finite `F16` value (`65504.0`).
    pub const MAX: F16 = F16 { bits: 0x7BFF };
    /// Maximum possible power of 10 exponent.
    pub const MAX_10_EXP: i32 = 4;
    /// Maximum possible power of 2 exponent.
    pub const MAX_EXP: i32 = 16;
    /// Smallest finite `F16` value (`-65504.0`).
    pub const MIN: F16 = F16 { bits: 0xFBFF };
    /// Minimum possible normal power of 10 exponent.
    pub const MIN_10_EXP: i32 = -4;
    /// One greater than the minimum possible normal power of 2 exponent.
    pub const MIN_EXP: i32 = -13;
    /// Smallest positive normal `F16` value (`2^-14`).
    pub const MIN_POSITIVE: F16 = F16 { bits: 0x0400 };
    /// Quiet Not a Number (NaN).
    pub const NAN: F16 = F16 { bits: 0x7E00 };
    /// Negative infinity (-∞).
    pub const NEG_INFINITY: F16 = F16 { bits: 0xFC00 };
    /// The radix or base of the internal representation.
    pub const RADIX: u32 = 2;

    /// Minimum positive subnormal `F16` value (`2^-24`).
    pub const MIN_POSITIVE_SUBNORMAL: F16 = F16 { bits: 0x0001 };
    /// Maximum subnormal `F16` value (`2^-14 - 2^-24`).
    pub const MAX_SUBNORMAL: F16 = F16 { bits: 0x03FF };

    /// The value `1.0`.
    pub const ONE: F16 = F16 { bits: 0x3C00 };
    /// The value `+0.0`.
    pub const ZERO: F16 = F16 { bits: 0x0000 };
    /// The value `-0.0`.
    pub const NEG_ZERO: F16 = F16 { bits: 0x8000 };
    /// The value `-1.0`.
    pub const NEG_ONE: F16 = F16 { bits: 0xBC00 };

    /// Euler's number (e).
    pub const E: F16 = F16 { bits: 0x4170 };
    /// Archimedes' constant (π).
    pub const PI: F16 = F16 { bits: 0x4248 };
    /// `1 / π`.
    pub const FRAC_1_PI: F16 = F16 { bits: 0x3518 };
    /// `1 / sqrt(2)`.
    pub const FRAC_1_SQRT_2: F16 = F16 { bits: 0x39A8 };
    /// `2 / π`.
    pub const FRAC_2_PI: F16 = F16 { bits: 0x3918 };
    /// `2 / sqrt(π)`.
    pub const FRAC_2_SQRT_PI: F16 = F16 { bits: 0x3C83 };
    /// `π / 2`.
    pub const FRAC_PI_2: F16 = F16 { bits: 0x3E48 };
    /// `π / 3`.
    pub const FRAC_PI_3: F16 = F16 { bits: 0x3C30 };
    /// `π / 4`.
    pub const FRAC_PI_4: F16 = F16 { bits: 0x3A48 };
    /// `π / 6`.
    pub const FRAC_PI_6: F16 = F16 { bits: 0x3830 };
    /// `π / 8`.
    pub const FRAC_PI_8: F16 = F16 { bits: 0x3648 };
    /// `ln(10)`.
    pub const LN_10: F16 = F16 { bits: 0x409B };
    /// `ln(2)`.
    pub const LN_2: F16 = F16 { bits: 0x398C };
    /// `log10(e)`.
    pub const LOG10_E: F16 = F16 { bits: 0x36F3 };
    /// `log10(2)`.
    pub const LOG10_2: F16 = F16 { bits: 0x34D1 };
    /// `log2(e)`.
    pub const LOG2_E: F16 = F16 { bits: 0x3DC5 };
    /// `log2(10)`.
    pub const LOG2_10: F16 = F16 { bits: 0x42A5 };
    /// `sqrt(2)`.
    pub const SQRT_2: F16 = F16 { bits: 0x3DA8 };

    // ========================================================================
    // Constructors & Conversions (1:1 Rust `half::f16` API)
    // ========================================================================

    /// Constructs a 16-bit floating point value from the raw bits.
    pub static fn from_bits(bits: u16): F16 {
        return F16 { bits: bits };
    }

    /// Constructs a 16-bit floating point value from a 32-bit floating point value.
    ///
    /// This operation is lossy. If the 32-bit value is too large to fit in 16-bit, ±∞ will result.
    /// NaN values are preserved. 32-bit subnormal values are too tiny to be represented in 16-bit
    /// and result in ±0. Exponents that underflow the minimum 16-bit exponent will result in 16-bit
    /// subnormals or ±0. All other values are truncated and rounded to the nearest representable
    /// 16-bit value (RTNE).
    pub static fn from_f32(value: f32): F16 {
        return F16 { bits: f32_to_f16(value) };
    }

    /// Constructs a 16-bit floating point value from a 32-bit floating point value using pure
    /// software conversion (const-compatible equivalent of `f16::from_f32_const`).
    pub static fn from_f32_const(value: f32): F16 {
        return F16 { bits: f32_to_f16_fallback(value) };
    }

    /// Constructs a 16-bit floating point value from a 64-bit floating point value.
    pub static fn from_f64(value: f64): F16 {
        return F16 { bits: f64_to_f16(value) };
    }

    /// Constructs a 16-bit floating point value from a 64-bit floating point value using pure
    /// software conversion (const-compatible equivalent of `f16::from_f64_const`).
    pub static fn from_f64_const(value: f64): F16 {
        return F16 { bits: f64_to_f16_fallback(value) };
    }

    /// Losslessly converts an `i8` into an `F16` (mirrors `impl From<i8> for f16`).
    pub static fn from_i8(x: i8): F16 {
        return F16.from_f32(x as f32);
    }

    /// Losslessly converts a `u8` into an `F16` (mirrors `impl From<u8> for f16`).
    pub static fn from_u8(x: u8): F16 {
        return F16.from_f32(x as f32);
    }

    /// Returns the default `F16` value (`+0.0`).
    pub static fn default(): F16 {
        return F16.ZERO;
    }

    /// Converts an `F16` into the underlying bit representation.
    pub fn to_bits(): u16 {
        return _.bits;
    }

    /// Returns the memory representation of this floating point number as a byte array in
    /// little-endian (least significant byte first) byte order.
    pub fn to_le_bytes(): [2]u8 {
        return u16_to_le_bytes(_.bits);
    }

    /// Returns the memory representation of this floating point number as a byte array in
    /// big-endian (most significant byte first) byte order.
    pub fn to_be_bytes(): [2]u8 {
        return u16_to_be_bytes(_.bits);
    }

    /// Returns the memory representation of this floating point number as a byte array in
    /// native byte order.
    pub fn to_ne_bytes(): [2]u8 {
        return u16_to_ne_bytes(_.bits);
    }

    /// Creates a floating point value from its representation as a byte array in little endian.
    pub static fn from_le_bytes(bytes: [2]u8): F16 {
        return F16.from_bits(u16_from_le_bytes(bytes));
    }

    /// Creates a floating point value from its representation as a byte array in big endian.
    pub static fn from_be_bytes(bytes: [2]u8): F16 {
        return F16.from_bits(u16_from_be_bytes(bytes));
    }

    /// Creates a floating point value from its representation as a byte array in native endian.
    pub static fn from_ne_bytes(bytes: [2]u8): F16 {
        return F16.from_bits(u16_from_ne_bytes(bytes));
    }

    /// Converts an `F16` value into an `f32` value.
    ///
    /// This conversion is lossless as all 16-bit floating point values can be represented exactly
    /// in 32-bit floating point.
    pub fn to_f32(): f32 {
        return f16_to_f32(_.bits);
    }

    /// Converts an `F16` value into an `f32` value using pure software conversion.
    pub fn to_f32_const(): f32 {
        return f16_to_f32_fallback(_.bits);
    }

    /// Converts an `F16` value into an `f64` value.
    ///
    /// This conversion is lossless as all 16-bit floating point values can be represented exactly
    /// in 64-bit floating point.
    pub fn to_f64(): f64 {
        return f16_to_f64(_.bits);
    }

    /// Converts an `F16` value into an `f64` value using pure software conversion.
    pub fn to_f64_const(): f64 {
        return f16_to_f64_fallback(_.bits);
    }

    // ========================================================================
    // Classification & Sign Predicates
    // ========================================================================

    /// Returns `true` if this value is `NaN` and `false` otherwise.
    pub fn is_nan(): bool {
        return (_.bits & 0x7FFF) > 0x7C00;
    }

    /// Returns `true` if this value is positive infinity or negative infinity and `false` otherwise.
    pub fn is_infinite(): bool {
        return (_.bits & 0x7FFF) == 0x7C00;
    }

    /// Returns `true` if this number is neither infinite nor `NaN`.
    pub fn is_finite(): bool {
        return (_.bits & 0x7C00) != 0x7C00;
    }

    /// Returns `true` if the number is neither zero, infinite, subnormal, or `NaN`.
    pub fn is_normal(): bool {
        const exp: u16 = _.bits & 0x7C00;
        return exp != 0x7C00 && exp != 0;
    }

    /// Returns `true` if the number is subnormal (exponent == 0 and mantissa != 0).
    pub fn is_subnormal(): bool {
        const exp: u16 = _.bits & 0x7C00;
        const man: u16 = _.bits & 0x03FF;
        return exp == 0 && man != 0;
    }

    /// Returns `true` if this value is `+0.0` or `-0.0`.
    pub fn is_zero(): bool {
        return (_.bits & 0x7FFF) == 0;
    }

    /// Returns the floating point category of the number.
    pub fn classify(): FpCategory {
        const exp: u16 = _.bits & 0x7C00;
        const man: u16 = _.bits & 0x03FF;
        if (exp == 0) {
            if (man == 0) {
                return FpCategory.Zero;
            }
            return FpCategory.Subnormal;
        }
        if (exp == 0x7C00) {
            if (man == 0) {
                return FpCategory.Infinite;
            }
            return FpCategory.Nan;
        }
        return FpCategory.Normal;
    }

    /// Returns a number that represents the sign of `self`:
    /// - `1.0` if positive, `+0.0`, or `+∞`
    /// - `-1.0` if negative, `-0.0`, or `-∞`
    /// - `NaN` if `NaN`
    pub fn signum(): F16 {
        if (_.is_nan()) {
            return F16 { bits: _.bits };
        }
        if ((_.bits & 0x8000) != 0) {
            return F16.NEG_ONE;
        }
        return F16.ONE;
    }

    /// Returns `true` if and only if `self` has a positive sign, including `+0.0`, positive NaN, and +∞.
    pub fn is_sign_positive(): bool {
        return (_.bits & 0x8000) == 0;
    }

    /// Returns `true` if and only if `self` has a negative sign, including `-0.0`, negative NaN, and -∞.
    pub fn is_sign_negative(): bool {
        return (_.bits & 0x8000) != 0;
    }

    /// Returns a number composed of the magnitude of `self` and the sign of `sign`.
    pub fn copysign(sign: F16): F16 {
        return F16 { bits: (sign.bits & 0x8000) | (_.bits & 0x7FFF) };
    }

    // ========================================================================
    // Comparisons, Min / Max / Clamp & IEEE 754 total_cmp
    // ========================================================================

    /// IEEE 754 partial equality (`NaN != NaN`, `+0.0 == -0.0`).
    ///
    /// Mirrors `impl PartialEq for f16`.
    pub fn eq(other: F16): bool {
        if (_.is_nan() || other.is_nan()) {
            return false;
        }
        return (_.bits == other.bits) || (((_.bits | other.bits) & 0x7FFF) == 0);
    }

    /// IEEE 754 partial inequality.
    pub fn ne(other: F16): bool {
        return !_.eq(other);
    }

    /// IEEE 754 partial ordering comparison; returns `null` if either operand is `NaN`.
    ///
    /// Mirrors `impl PartialOrd for f16`.
    pub fn partial_cmp(other: F16): Ordering? {
        if (_.is_nan() || other.is_nan()) {
            return null;
        }
        const self_neg: bool = (_.bits & 0x8000) != 0;
        const other_neg: bool = (other.bits & 0x8000) != 0;
        if (!self_neg && !other_neg) {
            return cmp_u16(_.bits, other.bits);
        }
        if (!self_neg && other_neg) {
            if (((_.bits | other.bits) & 0x7FFF) == 0) {
                return Ordering.Equal;
            }
            return Ordering.Greater;
        }
        if (self_neg && !other_neg) {
            if (((_.bits | other.bits) & 0x7FFF) == 0) {
                return Ordering.Equal;
            }
            return Ordering.Less;
        }
        return cmp_u16(other.bits, _.bits);
    }

    /// Returns `true` if `self < other` under IEEE 754 partial ordering.
    pub fn lt(other: F16): bool {
        if (_.is_nan() || other.is_nan()) {
            return false;
        }
        const self_neg: bool = (_.bits & 0x8000) != 0;
        const other_neg: bool = (other.bits & 0x8000) != 0;
        if (!self_neg && !other_neg) {
            return _.bits < other.bits;
        }
        if (!self_neg && other_neg) {
            return false;
        }
        if (self_neg && !other_neg) {
            return ((_.bits | other.bits) & 0x7FFF) != 0;
        }
        return _.bits > other.bits;
    }

    /// Returns `true` if `self <= other` under IEEE 754 partial ordering.
    pub fn le(other: F16): bool {
        if (_.is_nan() || other.is_nan()) {
            return false;
        }
        const self_neg: bool = (_.bits & 0x8000) != 0;
        const other_neg: bool = (other.bits & 0x8000) != 0;
        if (!self_neg && !other_neg) {
            return _.bits <= other.bits;
        }
        if (!self_neg && other_neg) {
            return ((_.bits | other.bits) & 0x7FFF) == 0;
        }
        if (self_neg && !other_neg) {
            return true;
        }
        return _.bits >= other.bits;
    }

    /// Returns `true` if `self > other` under IEEE 754 partial ordering.
    pub fn gt(other: F16): bool {
        if (_.is_nan() || other.is_nan()) {
            return false;
        }
        const self_neg: bool = (_.bits & 0x8000) != 0;
        const other_neg: bool = (other.bits & 0x8000) != 0;
        if (!self_neg && !other_neg) {
            return _.bits > other.bits;
        }
        if (!self_neg && other_neg) {
            return ((_.bits | other.bits) & 0x7FFF) != 0;
        }
        if (self_neg && !other_neg) {
            return false;
        }
        return _.bits < other.bits;
    }

    /// Returns `true` if `self >= other` under IEEE 754 partial ordering.
    pub fn ge(other: F16): bool {
        if (_.is_nan() || other.is_nan()) {
            return false;
        }
        const self_neg: bool = (_.bits & 0x8000) != 0;
        const other_neg: bool = (other.bits & 0x8000) != 0;
        if (!self_neg && !other_neg) {
            return _.bits >= other.bits;
        }
        if (!self_neg && other_neg) {
            return true;
        }
        if (self_neg && !other_neg) {
            return ((_.bits | other.bits) & 0x7FFF) == 0;
        }
        return _.bits <= other.bits;
    }

    /// Returns the maximum of the two numbers. If one is NaN, returns the other.
    pub fn max(other: F16): F16 {
        if (_.is_nan() || other.gt(F16 { bits: _.bits })) {
            return other;
        }
        return F16 { bits: _.bits };
    }

    /// Returns the minimum of the two numbers. If one is NaN, returns the other.
    pub fn min(other: F16): F16 {
        if (_.is_nan() || other.lt(F16 { bits: _.bits })) {
            return other;
        }
        return F16 { bits: _.bits };
    }

    /// Restrict a value to `[min_val, max_val]` unless it is NaN.
    pub fn clamp(min_val: F16, max_val: F16): F16 {
        if (_.is_nan()) {
            return F16 { bits: _.bits };
        }
        let x: F16 = F16 { bits: _.bits };
        if (x.lt(min_val)) {
            x = min_val;
        }
        if (x.gt(max_val)) {
            x = max_val;
        }
        return x;
    }

    /// Returns the total ordering between `self` and `other` in accordance with the
    /// IEEE 754-2008 `totalOrder` predicate.
    ///
    /// Order: `-qNaN < -sNaN < -Inf < -norm < -subnorm < -0.0 < +0.0 < +subnorm < +norm < +Inf < +sNaN < +qNaN`.
    pub fn total_cmp(other: F16): Ordering {
        let left: i16 = @bitCast(_.bits);
        let right: i16 = @bitCast(other.bits);
        const left_mask: u16 = (@bitCast(left >> 15) as u16) >> 1;
        const right_mask: u16 = (@bitCast(right >> 15) as u16) >> 1;
        const left_i: i16 = @bitCast(left_mask);
        const right_i: i16 = @bitCast(right_mask);
        left = left ^ left_i;
        right = right ^ right_i;
        return cmp_i16(left, right);
    }

    // ========================================================================
    // Arithmetic Operations (Neg, Abs, Add, Sub, Mul, Div, Rem, Assign)
    // ========================================================================

    /// Negate by flipping the sign bit (mirrors `impl Neg for f16`).
    pub fn neg(): F16 {
        return F16 { bits: _.bits ^ 0x8000 };
    }

    /// Absolute value by clearing the sign bit.
    pub fn abs(): F16 {
        return F16 { bits: _.bits & 0x7FFF };
    }

    /// Add `other` to `self` (mirrors `impl Add for f16`).
    pub fn add(other: F16): F16 {
        return F16 { bits: add_f16(_.bits, other.bits) };
    }

    /// Subtract `other` from `self` (mirrors `impl Sub for f16`).
    pub fn sub(other: F16): F16 {
        return F16 { bits: subtract_f16(_.bits, other.bits) };
    }

    /// Multiply `self` by `other` (mirrors `impl Mul for f16`).
    pub fn mul(other: F16): F16 {
        return F16 { bits: multiply_f16(_.bits, other.bits) };
    }

    /// Divide `self` by `other` (mirrors `impl Div for f16`).
    pub fn div(other: F16): F16 {
        return F16 { bits: divide_f16(_.bits, other.bits) };
    }

    /// Remainder of `self % other` (mirrors `impl Rem for f16`).
    pub fn rem(other: F16): F16 {
        return F16 { bits: remainder_f16(_.bits, other.bits) };
    }

    /// In-place addition (`self += other`, mirrors `impl AddAssign for f16`).
    pub fn add_assign(*_, other: F16) {
        _.bits = add_f16(_.bits, other.bits);
    }

    /// In-place subtraction (`self -= other`, mirrors `impl SubAssign for f16`).
    pub fn sub_assign(*_, other: F16) {
        _.bits = subtract_f16(_.bits, other.bits);
    }

    /// In-place multiplication (`self *= other`, mirrors `impl MulAssign for f16`).
    pub fn mul_assign(*_, other: F16) {
        _.bits = multiply_f16(_.bits, other.bits);
    }

    /// In-place division (`self /= other`, mirrors `impl DivAssign for f16`).
    pub fn div_assign(*_, other: F16) {
        _.bits = divide_f16(_.bits, other.bits);
    }

    /// In-place remainder (`self %= other`, mirrors `impl RemAssign for f16`).
    pub fn rem_assign(*_, other: F16) {
        _.bits = remainder_f16(_.bits, other.bits);
    }

    /// Sum a slice of `F16` values (mirrors `impl Sum for f16`).
    pub static fn sum_slice(items: []const F16): F16 {
        let acc: f32 = 0.0;
        let i: usize = 0;
        while (i < items.len) {
            acc = acc + items[i].to_f32();
            i += 1;
        }
        return F16.from_f32(acc);
    }

    /// Product of a slice of `F16` values (mirrors `impl Product for f16`).
    pub static fn product_slice(items: []const F16): F16 {
        let acc: f32 = 1.0;
        let i: usize = 0;
        while (i < items.len) {
            acc = acc * items[i].to_f32();
            i += 1;
        }
        return F16.from_f32(acc);
    }

    // ========================================================================
    // Parsing & Formatting (FromStr, Display, Debug, Hex, Octal, Binary)
    // ========================================================================

    /// Parse a decimal floating-point string into `F16` (mirrors `impl FromStr for f16`).
    pub static fn from_str(src: string): F16? {
        if (src.len == 0) {
            return null;
        }
        if (v := parse_f32_str(src)) {
            return F16.from_f32(v);
        }
        return null;
    }

    /// Parse a floating-point string in base `radix` (2..=36) into `F16`.
    pub static fn from_str_radix(src: string, radix: u32): F16? {
        if (src.len == 0 || radix < 2 || radix > 36) {
            return null;
        }
        if (radix == 10) {
            return F16.from_str(src);
        }
        if (v := parse_f32_radix(src, radix)) {
            return F16.from_f32(v);
        }
        return null;
    }

    /// Serialize `F16` as `f32` (mirrors `f16::serialize_as_f32` for serde interop).
    pub fn serialize_as_f32(): f32 {
        return _.to_f32();
    }

    /// Format `F16` raw bits as lowercase hexadecimal into `buf` (e.g. `"3c00"`).
    /// Returns number of bytes written. Mirrors `impl LowerHex for f16`.
    pub fn fmt_lower_hex(buf: []u8): usize {
        return fmt_u16_hex(_.bits, buf, false);
    }

    /// Format `F16` raw bits as uppercase hexadecimal into `buf` (e.g. `"3C00"`).
    /// Mirrors `impl UpperHex for f16`.
    pub fn fmt_upper_hex(buf: []u8): usize {
        return fmt_u16_hex(_.bits, buf, true);
    }

    /// Format `F16` raw bits as 16-bit binary into `buf`.
    /// Mirrors `impl Binary for f16`.
    pub fn fmt_binary(buf: []u8): usize {
        return fmt_u16_binary(_.bits, buf);
    }

    /// Format `F16` raw bits as octal into `buf`.
    /// Mirrors `impl Octal for f16`.
    pub fn fmt_octal(buf: []u8): usize {
        return fmt_u16_octal(_.bits, buf);
    }

    // ========================================================================
    // Thin Legacy CamelCase Wrappers (backward compatibility with @cap/half-f16)
    // ========================================================================

    /// Legacy alias for `F16.from_bits`.
    pub static fn fromBits(b: u16): F16 {
        return F16.from_bits(b);
    }

    /// Legacy alias for `F16.from_le_bytes([b0, b1])`.
    pub static fn fromLeBytes(b0: u8, b1: u8): F16 {
        let arr: [2]u8 = undefined;
        arr[0] = b0;
        arr[1] = b1;
        return F16.from_le_bytes(arr);
    }

    /// Legacy alias for `F16.from_f32`.
    pub static fn fromF32(x: f32): F16 {
        return F16.from_f32(x);
    }

    /// Legacy alias for `F16.to_f32`.
    pub fn toF32(): f32 {
        return _.to_f32();
    }

    /// Legacy alias for `F16.is_nan`.
    pub fn isNan(): bool {
        return _.is_nan();
    }

    /// Legacy alias for `F16.is_infinite`.
    pub fn isInfinite(): bool {
        return _.is_infinite();
    }

    /// Legacy alias for `F16.is_zero`.
    pub fn isZero(): bool {
        return _.is_zero();
    }

    /// Legacy alias for `F16.to_le_bytes`.
    pub fn toLeBytes(): [2]u8 {
        return _.to_le_bytes();
    }
}

// ============================================================================
// Pure-CP Parsing & Bit-Formatting Helpers (shared by binary16 & bfloat)
// ============================================================================

/// Parse an ASCII decimal floating-point literal (including `inf`, `-inf`, `infinity`, `nan`)
/// into `f32`. Returns `null` on invalid input.
pub fn parse_f32_str(src: string): f32? {
    if (src.len == 0) {
        return null;
    }
    let idx: usize = 0;
    let negative: bool = false;
    if (src[idx] == '-') {
        negative = true;
        idx += 1;
    } else if (src[idx] == '+') {
        idx += 1;
    }
    if (idx >= src.len) {
        return null;
    }

    // Check special literals: nan, inf, infinity (case-insensitive)
    const rem_len: usize = src.len - idx;
    if (rem_len == 3) {
        const c0: u8 = ascii_lower(src[idx]);
        const c1: u8 = ascii_lower(src[idx + 1]);
        const c2: u8 = ascii_lower(src[idx + 2]);
        if (c0 == 'n' && c1 == 'a' && c2 == 'n') {
            return if (negative) -std.math.nan(f32) else std.math.nan(f32);
        }
        if (c0 == 'i' && c1 == 'n' && c2 == 'f') {
            return if (negative) -std.math.inf(f32) else std.math.inf(f32);
        }
    }
    if (rem_len == 8) {
        const c0: u8 = ascii_lower(src[idx]);
        const c1: u8 = ascii_lower(src[idx + 1]);
        const c2: u8 = ascii_lower(src[idx + 2]);
        const c3: u8 = ascii_lower(src[idx + 3]);
        const c4: u8 = ascii_lower(src[idx + 4]);
        const c5: u8 = ascii_lower(src[idx + 5]);
        const c6: u8 = ascii_lower(src[idx + 6]);
        const c7: u8 = ascii_lower(src[idx + 7]);
        if (c0 == 'i' && c1 == 'n' && c2 == 'f' && c3 == 'i' &&
            c4 == 'n' && c5 == 'i' && c6 == 't' && c7 == 'y') {
            return if (negative) -std.math.inf(f32) else std.math.inf(f32);
        }
    }

    let acc: f64 = 0.0;
    let has_digits: bool = false;
    while (idx < src.len && src[idx] >= '0' && src[idx] <= '9') {
        acc = acc * 10.0 + ((src[idx] - '0') as f64);
        has_digits = true;
        idx += 1;
    }

    if (idx < src.len && src[idx] == '.') {
        idx += 1;
        let frac_scale: f64 = 0.1;
        while (idx < src.len && src[idx] >= '0' && src[idx] <= '9') {
            acc = acc + ((src[idx] - '0') as f64) * frac_scale;
            frac_scale = frac_scale * 0.1;
            has_digits = true;
            idx += 1;
        }
    }

    if (!has_digits) {
        return null;
    }

    // Optional exponent part: e/E [+-] digits
    if (idx < src.len && (src[idx] == 'e' || src[idx] == 'E')) {
        idx += 1;
        let exp_neg: bool = false;
        if (idx < src.len && src[idx] == '-') {
            exp_neg = true;
            idx += 1;
        } else if (idx < src.len && src[idx] == '+') {
            idx += 1;
        }
        let exp_val: i32 = 0;
        let has_exp_digits: bool = false;
        while (idx < src.len && src[idx] >= '0' && src[idx] <= '9') {
            if (exp_val < 10000) {
                exp_val = exp_val * 10 + ((src[idx] - '0') as i32);
            }
            has_exp_digits = true;
            idx += 1;
        }
        if (!has_exp_digits) {
            return null;
        }
        const signed_exp: i32 = if (exp_neg) -exp_val else exp_val;
        let step: i32 = 0;
        if (signed_exp > 0) {
            while (step < signed_exp && step < 400) {
                acc = acc * 10.0;
                step += 1;
            }
        } else if (signed_exp < 0) {
            const pos_exp: i32 = -signed_exp;
            while (step < pos_exp && step < 400) {
                acc = acc * 0.1;
                step += 1;
            }
        }
    }

    if (idx != src.len) {
        return null;
    }
    const res: f32 = acc as f32;
    return if (negative) -res else res;
}

/// Parse an ASCII floating-point string in base `radix` (2..=36) into `f32`.
pub fn parse_f32_radix(src: string, radix: u32): f32? {
    if (src.len == 0 || radix < 2 || radix > 36) {
        return null;
    }
    let idx: usize = 0;
    let negative: bool = false;
    if (src[idx] == '-') {
        negative = true;
        idx += 1;
    } else if (src[idx] == '+') {
        idx += 1;
    }
    if (idx >= src.len) {
        return null;
    }

    const r_f64: f64 = radix as f64;
    let acc: f64 = 0.0;
    let has_digits: bool = false;
    while (idx < src.len && src[idx] != '.') {
        if (dv := digit_value(src[idx], radix)) {
            acc = acc * r_f64 + (dv as f64);
            has_digits = true;
            idx += 1;
        } else {
            return null;
        }
    }

    if (idx < src.len && src[idx] == '.') {
        idx += 1;
        let scale: f64 = 1.0 / r_f64;
        while (idx < src.len) {
            if (dv := digit_value(src[idx], radix)) {
                acc = acc + (dv as f64) * scale;
                scale = scale / r_f64;
                has_digits = true;
                idx += 1;
            } else {
                return null;
            }
        }
    }

    if (!has_digits) {
        return null;
    }
    const res: f32 = acc as f32;
    return if (negative) -res else res;
}

/// Convert an ASCII character to lowercase.
pub fn ascii_lower(c: u8): u8 {
    if (c >= 'A' && c <= 'Z') {
        return c + 32;
    }
    return c;
}

/// Decode a single digit character in `radix` (2..=36).
pub fn digit_value(c: u8, radix: u32): u32? {
    let val: u32 = 99;
    if (c >= '0' && c <= '9') {
        val = (c - '0') as u32;
    } else if (c >= 'a' && c <= 'z') {
        val = ((c - 'a') as u32) + 10;
    } else if (c >= 'A' && c <= 'Z') {
        val = ((c - 'A') as u32) + 10;
    }
    if (val < radix) {
        return val;
    }
    return null;
}

/// Format a `u16` as 4 hexadecimal characters into `buf`.
pub fn fmt_u16_hex(bits: u16, buf: []u8, upper: bool): usize {
    if (buf.len < 4) {
        return 0;
    }
    const base_alpha: u8 = if (upper) 'A' else 'a';
    let shift: u4 = 12;
    let i: usize = 0;
    while (i < 4) {
        const nibble: u8 = ((bits >> shift) & 0xF) as u8;
        buf[i] = if (nibble < 10) ('0' + nibble) else (base_alpha + (nibble - 10));
        if (shift >= 4) {
            shift -= 4;
        }
        i += 1;
    }
    return 4;
}

/// Format a `u16` as 16 binary characters into `buf`.
pub fn fmt_u16_binary(bits: u16, buf: []u8): usize {
    if (buf.len < 16) {
        return 0;
    }
    let i: usize = 0;
    while (i < 16) {
        const shift: u4 = (15 - i) as u4;
        const bit: u16 = (bits >> shift) & 1;
        buf[i] = if (bit == 1) '1' else '0';
        i += 1;
    }
    return 16;
}

/// Format a `u16` as octal digits into `buf`.
pub fn fmt_u16_octal(bits: u16, buf: []u8): usize {
    if (buf.len < 6) {
        return 0;
    }
    let tmp: [6]u8 = undefined;
    let v: u16 = bits;
    let count: usize = 0;
    if (v == 0) {
        buf[0] = '0';
        return 1;
    }
    while (v > 0 && count < 6) {
        tmp[count] = '0' + ((v & 7) as u8);
        v = v >> 3;
        count += 1;
    }
    let i: usize = 0;
    while (i < count) {
        buf[i] = tmp[count - 1 - i];
        i += 1;
    }
    return count;
}
