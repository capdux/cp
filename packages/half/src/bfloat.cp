// Source: crates.io/half (https://github.com/VoidStarKat/half-rs)
// Port of `half/src/bfloat.rs` — Google Brain Float 16 (`bf16` / `Bf16`) half-precision float.

import {
    FpCategory,
    Ordering,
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
    f32_to_bf16,
    f64_to_bf16,
    bf16_to_f32,
    bf16_to_f64,
    add_bf16,
    subtract_bf16,
    multiply_bf16,
    divide_bf16,
    remainder_bf16,
} from "./bfloat_convert.cp";
import {
    parse_f32_str,
    parse_f32_radix,
    fmt_u16_hex,
    fmt_u16_binary,
    fmt_u16_octal,
} from "./binary16.cp";

/// A 16-bit floating point type implementing the `bfloat16` format (1-bit sign, 8-bit exponent
/// with bias 127, 7-bit significand).
///
/// The `bfloat16` format is a truncated IEEE 754 `binary32` float that preserves the exponent
/// range of `f32` (~`1e-38` to `3.4e38`) with 8 bits of significand precision (7 explicit + 1
/// implicit). Mirrors Rust `half::bf16`.
@[Copy, Clone, PartialEq, Debug, Hash]
pub struct Bf16 {
    /// Raw bfloat16 16-bit storage representation.
    pub bits: u16,

    // ========================================================================
    // bfloat16 Constants (38 constants mirroring `half::bf16`)
    // ========================================================================

    /// Approximate number of significant digits in base 10.
    pub const DIGITS: u32 = 2;
    /// Machine epsilon value of `Bf16` (`2^-7 = 0.0078125`).
    pub const EPSILON: Bf16 = Bf16 { bits: 0x3C00 };
    /// Positive infinity (+∞).
    pub const INFINITY: Bf16 = Bf16 { bits: 0x7F80 };
    /// Number of significant digits in base 2.
    pub const MANTISSA_DIGITS: u32 = 8;
    /// Largest finite `Bf16` value (`~3.3895314e38`).
    pub const MAX: Bf16 = Bf16 { bits: 0x7F7F };
    /// Maximum possible power of 10 exponent.
    pub const MAX_10_EXP: i32 = 38;
    /// Maximum possible power of 2 exponent.
    pub const MAX_EXP: i32 = 128;
    /// Smallest finite `Bf16` value (`~-3.3895314e38`).
    pub const MIN: Bf16 = Bf16 { bits: 0xFF7F };
    /// Minimum possible normal power of 10 exponent.
    pub const MIN_10_EXP: i32 = -37;
    /// One greater than the minimum possible normal power of 2 exponent.
    pub const MIN_EXP: i32 = -125;
    /// Smallest positive normal `Bf16` value (`2^-126`).
    pub const MIN_POSITIVE: Bf16 = Bf16 { bits: 0x0080 };
    /// Quiet Not a Number (NaN).
    pub const NAN: Bf16 = Bf16 { bits: 0x7FC0 };
    /// Negative infinity (-∞).
    pub const NEG_INFINITY: Bf16 = Bf16 { bits: 0xFF80 };
    /// The radix or base of the internal representation.
    pub const RADIX: u32 = 2;

    /// Minimum positive subnormal `Bf16` value (`2^-133`).
    pub const MIN_POSITIVE_SUBNORMAL: Bf16 = Bf16 { bits: 0x0001 };
    /// Maximum subnormal `Bf16` value (`2^-126 - 2^-133`).
    pub const MAX_SUBNORMAL: Bf16 = Bf16 { bits: 0x007F };

    /// The value `1.0`.
    pub const ONE: Bf16 = Bf16 { bits: 0x3F80 };
    /// The value `+0.0`.
    pub const ZERO: Bf16 = Bf16 { bits: 0x0000 };
    /// The value `-0.0`.
    pub const NEG_ZERO: Bf16 = Bf16 { bits: 0x8000 };
    /// The value `-1.0`.
    pub const NEG_ONE: Bf16 = Bf16 { bits: 0xBF80 };

    /// Euler's number (e).
    pub const E: Bf16 = Bf16 { bits: 0x402E };
    /// Archimedes' constant (π).
    pub const PI: Bf16 = Bf16 { bits: 0x4049 };
    /// `1 / π`.
    pub const FRAC_1_PI: Bf16 = Bf16 { bits: 0x3EA3 };
    /// `1 / sqrt(2)`.
    pub const FRAC_1_SQRT_2: Bf16 = Bf16 { bits: 0x3F35 };
    /// `2 / π`.
    pub const FRAC_2_PI: Bf16 = Bf16 { bits: 0x3F23 };
    /// `2 / sqrt(π)`.
    pub const FRAC_2_SQRT_PI: Bf16 = Bf16 { bits: 0x3F90 };
    /// `π / 2`.
    pub const FRAC_PI_2: Bf16 = Bf16 { bits: 0x3FC9 };
    /// `π / 3`.
    pub const FRAC_PI_3: Bf16 = Bf16 { bits: 0x3F86 };
    /// `π / 4`.
    pub const FRAC_PI_4: Bf16 = Bf16 { bits: 0x3F49 };
    /// `π / 6`.
    pub const FRAC_PI_6: Bf16 = Bf16 { bits: 0x3F06 };
    /// `π / 8`.
    pub const FRAC_PI_8: Bf16 = Bf16 { bits: 0x3EC9 };
    /// `ln(10)`.
    pub const LN_10: Bf16 = Bf16 { bits: 0x4013 };
    /// `ln(2)`.
    pub const LN_2: Bf16 = Bf16 { bits: 0x3F31 };
    /// `log10(e)`.
    pub const LOG10_E: Bf16 = Bf16 { bits: 0x3EDE };
    /// `log10(2)`.
    pub const LOG10_2: Bf16 = Bf16 { bits: 0x3E9A };
    /// `log2(e)`.
    pub const LOG2_E: Bf16 = Bf16 { bits: 0x3FB9 };
    /// `log2(10)`.
    pub const LOG2_10: Bf16 = Bf16 { bits: 0x4055 };
    /// `sqrt(2)`.
    pub const SQRT_2: Bf16 = Bf16 { bits: 0x3FB5 };

    // ========================================================================
    // Constructors & Conversions (1:1 Rust `half::bf16` API)
    // ========================================================================

    /// Constructs a `bfloat16` floating point value from raw `u16` bits.
    pub static fn from_bits(bits: u16): Bf16 {
        return Bf16 { bits: bits };
    }

    /// Constructs a `bfloat16` floating point value from a 32-bit floating point value.
    ///
    /// This operation is lossy; values are rounded to nearest, ties to even (RTNE).
    pub static fn from_f32(value: f32): Bf16 {
        return Bf16 { bits: f32_to_bf16(value) };
    }

    /// Constructs a `bfloat16` floating point value from a 32-bit floating point value
    /// (const-compatible equivalent of `bf16::from_f32_const`).
    pub static fn from_f32_const(value: f32): Bf16 {
        return Bf16 { bits: f32_to_bf16(value) };
    }

    /// Constructs a `bfloat16` floating point value from a 64-bit floating point value.
    pub static fn from_f64(value: f64): Bf16 {
        return Bf16 { bits: f64_to_bf16(value) };
    }

    /// Constructs a `bfloat16` floating point value from a 64-bit floating point value
    /// (const-compatible equivalent of `bf16::from_f64_const`).
    pub static fn from_f64_const(value: f64): Bf16 {
        return Bf16 { bits: f64_to_bf16(value) };
    }

    /// Losslessly converts an `i8` into a `Bf16` (mirrors `impl From<i8> for bf16`).
    pub static fn from_i8(x: i8): Bf16 {
        return Bf16.from_f32(x as f32);
    }

    /// Losslessly converts a `u8` into a `Bf16` (mirrors `impl From<u8> for bf16`).
    pub static fn from_u8(x: u8): Bf16 {
        return Bf16.from_f32(x as f32);
    }

    /// Returns the default `Bf16` value (`+0.0`).
    pub static fn default(): Bf16 {
        return Bf16.ZERO;
    }

    /// Converts a `Bf16` into its underlying `u16` bit representation.
    pub fn to_bits(): u16 {
        return _.bits;
    }

    /// Returns the memory representation as a little-endian byte array `[low, high]`.
    pub fn to_le_bytes(): [2]u8 {
        return u16_to_le_bytes(_.bits);
    }

    /// Returns the memory representation as a big-endian byte array `[high, low]`.
    pub fn to_be_bytes(): [2]u8 {
        return u16_to_be_bytes(_.bits);
    }

    /// Returns the memory representation as a native-endian byte array.
    pub fn to_ne_bytes(): [2]u8 {
        return u16_to_ne_bytes(_.bits);
    }

    /// Creates a `Bf16` from its little-endian byte array representation.
    pub static fn from_le_bytes(bytes: [2]u8): Bf16 {
        return Bf16.from_bits(u16_from_le_bytes(bytes));
    }

    /// Creates a `Bf16` from its big-endian byte array representation.
    pub static fn from_be_bytes(bytes: [2]u8): Bf16 {
        return Bf16.from_bits(u16_from_be_bytes(bytes));
    }

    /// Creates a `Bf16` from its native-endian byte array representation.
    pub static fn from_ne_bytes(bytes: [2]u8): Bf16 {
        return Bf16.from_bits(u16_from_ne_bytes(bytes));
    }

    /// Converts a `Bf16` value losslessly into an `f32` value.
    pub fn to_f32(): f32 {
        return bf16_to_f32(_.bits);
    }

    /// Converts a `Bf16` value losslessly into an `f32` value (const-compatible).
    pub fn to_f32_const(): f32 {
        return bf16_to_f32(_.bits);
    }

    /// Converts a `Bf16` value losslessly into an `f64` value.
    pub fn to_f64(): f64 {
        return bf16_to_f64(_.bits);
    }

    /// Converts a `Bf16` value losslessly into an `f64` value (const-compatible).
    pub fn to_f64_const(): f64 {
        return bf16_to_f64(_.bits);
    }

    // ========================================================================
    // Classification & Sign Predicates
    // ========================================================================

    /// Returns `true` if this value is `NaN` and `false` otherwise.
    pub fn is_nan(): bool {
        return (_.bits & 0x7FFF) > 0x7F80;
    }

    /// Returns `true` if this value is positive infinity or negative infinity.
    pub fn is_infinite(): bool {
        return (_.bits & 0x7FFF) == 0x7F80;
    }

    /// Returns `true` if this number is neither infinite nor `NaN`.
    pub fn is_finite(): bool {
        return (_.bits & 0x7F80) != 0x7F80;
    }

    /// Returns `true` if the number is neither zero, infinite, subnormal, or `NaN`.
    pub fn is_normal(): bool {
        const exp: u16 = _.bits & 0x7F80;
        return exp != 0x7F80 && exp != 0;
    }

    /// Returns `true` if the number is subnormal (exponent == 0 and mantissa != 0).
    pub fn is_subnormal(): bool {
        const exp: u16 = _.bits & 0x7F80;
        const man: u16 = _.bits & 0x007F;
        return exp == 0 && man != 0;
    }

    /// Returns `true` if this value is `+0.0` or `-0.0`.
    pub fn is_zero(): bool {
        return (_.bits & 0x7FFF) == 0;
    }

    /// Returns the floating point category of the number.
    pub fn classify(): FpCategory {
        const exp: u16 = _.bits & 0x7F80;
        const man: u16 = _.bits & 0x007F;
        if (exp == 0) {
            if (man == 0) {
                return FpCategory.Zero;
            }
            return FpCategory.Subnormal;
        }
        if (exp == 0x7F80) {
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
    pub fn signum(): Bf16 {
        if (_.is_nan()) {
            return Bf16 { bits: _.bits };
        }
        if ((_.bits & 0x8000) != 0) {
            return Bf16.NEG_ONE;
        }
        return Bf16.ONE;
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
    pub fn copysign(sign: Bf16): Bf16 {
        return Bf16 { bits: (sign.bits & 0x8000) | (_.bits & 0x7FFF) };
    }

    // ========================================================================
    // Comparisons, Min / Max / Clamp & IEEE 754 total_cmp
    // ========================================================================

    /// IEEE 754 partial equality (`NaN != NaN`, `+0.0 == -0.0`).
    ///
    /// Mirrors `impl PartialEq for bf16`.
    pub fn eq(other: Bf16): bool {
        if (_.is_nan() || other.is_nan()) {
            return false;
        }
        return (_.bits == other.bits) || (((_.bits | other.bits) & 0x7FFF) == 0);
    }

    /// IEEE 754 partial inequality.
    pub fn ne(other: Bf16): bool {
        return !_.eq(other);
    }

    /// IEEE 754 partial ordering comparison; returns `null` if either operand is `NaN`.
    ///
    /// Mirrors `impl PartialOrd for bf16`.
    pub fn partial_cmp(other: Bf16): Ordering? {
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
    pub fn lt(other: Bf16): bool {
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
    pub fn le(other: Bf16): bool {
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
    pub fn gt(other: Bf16): bool {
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
    pub fn ge(other: Bf16): bool {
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
    pub fn max(other: Bf16): Bf16 {
        if (_.is_nan() || other.gt(Bf16 { bits: _.bits })) {
            return other;
        }
        return Bf16 { bits: _.bits };
    }

    /// Returns the minimum of the two numbers. If one is NaN, returns the other.
    pub fn min(other: Bf16): Bf16 {
        if (_.is_nan() || other.lt(Bf16 { bits: _.bits })) {
            return other;
        }
        return Bf16 { bits: _.bits };
    }

    /// Restrict a value to `[min_val, max_val]` unless it is NaN.
    pub fn clamp(min_val: Bf16, max_val: Bf16): Bf16 {
        if (_.is_nan()) {
            return Bf16 { bits: _.bits };
        }
        let x: Bf16 = Bf16 { bits: _.bits };
        if (x.lt(min_val)) {
            x = min_val;
        }
        if (x.gt(max_val)) {
            x = max_val;
        }
        return x;
    }

    /// Returns the total ordering between `self` and `other` per IEEE 754-2008 `totalOrder`.
    pub fn total_cmp(other: Bf16): Ordering {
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

    /// Negate by flipping the sign bit (mirrors `impl Neg for bf16`).
    pub fn neg(): Bf16 {
        return Bf16 { bits: _.bits ^ 0x8000 };
    }

    /// Absolute value by clearing the sign bit.
    pub fn abs(): Bf16 {
        return Bf16 { bits: _.bits & 0x7FFF };
    }

    /// Add `other` to `self` (mirrors `impl Add for bf16`).
    pub fn add(other: Bf16): Bf16 {
        return Bf16 { bits: add_bf16(_.bits, other.bits) };
    }

    /// Subtract `other` from `self` (mirrors `impl Sub for bf16`).
    pub fn sub(other: Bf16): Bf16 {
        return Bf16 { bits: subtract_bf16(_.bits, other.bits) };
    }

    /// Multiply `self` by `other` (mirrors `impl Mul for bf16`).
    pub fn mul(other: Bf16): Bf16 {
        return Bf16 { bits: multiply_bf16(_.bits, other.bits) };
    }

    /// Divide `self` by `other` (mirrors `impl Div for bf16`).
    pub fn div(other: Bf16): Bf16 {
        return Bf16 { bits: divide_bf16(_.bits, other.bits) };
    }

    /// Remainder of `self % other` (mirrors `impl Rem for bf16`).
    pub fn rem(other: Bf16): Bf16 {
        return Bf16 { bits: remainder_bf16(_.bits, other.bits) };
    }

    /// In-place addition (`self += other`, mirrors `impl AddAssign for bf16`).
    pub fn add_assign(*_, other: Bf16) {
        _.bits = add_bf16(_.bits, other.bits);
    }

    /// In-place subtraction (`self -= other`, mirrors `impl SubAssign for bf16`).
    pub fn sub_assign(*_, other: Bf16) {
        _.bits = subtract_bf16(_.bits, other.bits);
    }

    /// In-place multiplication (`self *= other`, mirrors `impl MulAssign for bf16`).
    pub fn mul_assign(*_, other: Bf16) {
        _.bits = multiply_bf16(_.bits, other.bits);
    }

    /// In-place division (`self /= other`, mirrors `impl DivAssign for bf16`).
    pub fn div_assign(*_, other: Bf16) {
        _.bits = divide_bf16(_.bits, other.bits);
    }

    /// In-place remainder (`self %= other`, mirrors `impl RemAssign for bf16`).
    pub fn rem_assign(*_, other: Bf16) {
        _.bits = remainder_bf16(_.bits, other.bits);
    }

    /// Sum a slice of `Bf16` values (mirrors `impl Sum for bf16`).
    pub static fn sum_slice(items: []const Bf16): Bf16 {
        let acc: f32 = 0.0;
        let i: usize = 0;
        while (i < items.len) {
            acc = acc + items[i].to_f32();
            i += 1;
        }
        return Bf16.from_f32(acc);
    }

    /// Product of a slice of `Bf16` values (mirrors `impl Product for bf16`).
    pub static fn product_slice(items: []const Bf16): Bf16 {
        let acc: f32 = 1.0;
        let i: usize = 0;
        while (i < items.len) {
            acc = acc * items[i].to_f32();
            i += 1;
        }
        return Bf16.from_f32(acc);
    }

    // ========================================================================
    // Parsing & Formatting
    // ========================================================================

    /// Parse a decimal floating-point string into `Bf16` (mirrors `impl FromStr for bf16`).
    pub static fn from_str(src: string): Bf16? {
        if (src.len == 0) {
            return null;
        }
        if (v := parse_f32_str(src)) {
            return Bf16.from_f32(v);
        }
        return null;
    }

    /// Parse a floating-point string in base `radix` (2..=36) into `Bf16`.
    pub static fn from_str_radix(src: string, radix: u32): Bf16? {
        if (src.len == 0 || radix < 2 || radix > 36) {
            return null;
        }
        if (radix == 10) {
            return Bf16.from_str(src);
        }
        if (v := parse_f32_radix(src, radix)) {
            return Bf16.from_f32(v);
        }
        return null;
    }

    /// Serialize `Bf16` as `f32` (mirrors `bf16::serialize_as_f32` for serde interop).
    pub fn serialize_as_f32(): f32 {
        return _.to_f32();
    }

    /// Format `Bf16` raw bits as lowercase hexadecimal into `buf`.
    pub fn fmt_lower_hex(buf: []u8): usize {
        return fmt_u16_hex(_.bits, buf, false);
    }

    /// Format `Bf16` raw bits as uppercase hexadecimal into `buf`.
    pub fn fmt_upper_hex(buf: []u8): usize {
        return fmt_u16_hex(_.bits, buf, true);
    }

    /// Format `Bf16` raw bits as 16-bit binary into `buf`.
    pub fn fmt_binary(buf: []u8): usize {
        return fmt_u16_binary(_.bits, buf);
    }

    /// Format `Bf16` raw bits as octal into `buf`.
    pub fn fmt_octal(buf: []u8): usize {
        return fmt_u16_octal(_.bits, buf);
    }

    // ========================================================================
    // Thin Legacy CamelCase Wrappers (backward compatibility with @cap/half-f16)
    // ========================================================================

    /// Legacy alias for `Bf16.from_bits`.
    pub static fn fromBits(b: u16): Bf16 {
        return Bf16.from_bits(b);
    }

    /// Legacy alias for `Bf16.from_le_bytes([b0, b1])`.
    pub static fn fromLeBytes(b0: u8, b1: u8): Bf16 {
        let arr: [2]u8 = undefined;
        arr[0] = b0;
        arr[1] = b1;
        return Bf16.from_le_bytes(arr);
    }

    /// Legacy alias for `Bf16.from_f32`.
    pub static fn fromF32(x: f32): Bf16 {
        return Bf16.from_f32(x);
    }

    /// Legacy alias for `Bf16.to_f32`.
    pub fn toF32(): f32 {
        return _.to_f32();
    }

    /// Legacy alias for `Bf16.is_nan`.
    pub fn isNan(): bool {
        return _.is_nan();
    }

    /// Legacy alias for `Bf16.is_infinite`.
    pub fn isInfinite(): bool {
        return _.is_infinite();
    }

    /// Legacy alias for `Bf16.is_zero`.
    pub fn isZero(): bool {
        return _.is_zero();
    }

    /// Legacy alias for `Bf16.to_le_bytes`.
    pub fn toLeBytes(): [2]u8 {
        return _.to_le_bytes();
    }
}

/// Rust-style lowercase alias `bf16` for `Bf16`.
pub type bf16 = Bf16;
