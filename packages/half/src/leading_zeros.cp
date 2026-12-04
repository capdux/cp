// Source: crates.io/half (https://github.com/VoidStarKat/half-rs)
// Port of `half/src/leading_zeros.rs` plus shared IEEE 754 primitive types and bitcast utilities.

/// IEEE 754 floating-point classification categories.
///
/// Mirrors `core::num::FpCategory` used by `f16::classify` and `bf16::classify`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum FpCategory {
    /// Not a Number (NaN).
    Nan,
    /// Positive or negative infinity.
    Infinite,
    /// Positive or negative zero.
    Zero,
    /// De-normalized (subnormal) finite number.
    Subnormal,
    /// A regular normal floating-point number.
    Normal,
}

/// Total ordering result mirroring `core::cmp::Ordering`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum Ordering {
    /// An ordering where a compared value is less than another.
    Less,
    /// An ordering where a compared value is equal to another.
    Equal,
    /// An ordering where a compared value is greater than another.
    Greater,
}

/// Error returned when parsing a floating-point number from a string fails.
///
/// Mirrors `core::num::ParseFloatError` / `num_traits::ParseFloatError`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ParseFloatErrorKind {
    /// Input string was empty or whitespace-only.
    Empty,
    /// Input string contained invalid characters or malformed syntax.
    Invalid,
    /// Radix argument was outside the supported range `2..=36`.
    InvalidRadix,
}

/// Structured parse error for half-precision float string parsing.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ParseFloatError {
    pub kind: ParseFloatErrorKind,

    /// Construct an empty-input parse error.
    pub static fn empty(): ParseFloatError {
        return ParseFloatError { kind: ParseFloatErrorKind.Empty };
    }

    /// Construct an invalid-syntax parse error.
    pub static fn invalid(): ParseFloatError {
        return ParseFloatError { kind: ParseFloatErrorKind.Invalid };
    }

    /// Construct an invalid-radix parse error.
    pub static fn invalid_radix(): ParseFloatError {
        return ParseFloatError { kind: ParseFloatErrorKind.InvalidRadix };
    }
}

/// Reinterpret an `f32` value as its raw IEEE 754 `u32` bit pattern.
pub fn f32_to_bits(x: f32): u32 {
    const b: u32 = @bitCast(x);
    return b;
}

/// Reinterpret a raw IEEE 754 `u32` bit pattern as `f32`.
pub fn bits_to_f32(b: u32): f32 {
    const x: f32 = @bitCast(b);
    return x;
}

/// Reinterpret an `f64` value as its raw IEEE 754 `u64` bit pattern.
pub fn f64_to_bits(x: f64): u64 {
    const b: u64 = @bitCast(x);
    return b;
}

/// Reinterpret a raw IEEE 754 `u64` bit pattern as `f64`.
pub fn bits_to_f64(b: u64): f64 {
    const x: f64 = @bitCast(b);
    return x;
}

/// Compare two `u16` values and return an `Ordering`.
pub fn cmp_u16(a: u16, b: u16): Ordering {
    if (a < b) {
        return Ordering.Less;
    }
    if (a > b) {
        return Ordering.Greater;
    }
    return Ordering.Equal;
}

/// Compare two `i16` values and return an `Ordering`.
pub fn cmp_i16(a: i16, b: i16): Ordering {
    if (a < b) {
        return Ordering.Less;
    }
    if (a > b) {
        return Ordering.Greater;
    }
    return Ordering.Equal;
}

const FEATURE_NON_SPIRV: bool = true;

/// Count leading zero bits in a `u16` using hardware `@clz`.
///
/// Mirrors `half::leading_zeros::leading_zeros_u16` on non-SPIR-V targets (`#[cfg(not(target_arch = "spirv"))]`).
@cfg(FEATURE_NON_SPIRV)
pub fn leading_zeros_u16(x: u16): u32 {
    return @clz(x) as u32;
}

/// Pure-software fallback for `leading_zeros_u16`, unrolled across all 16 bits.
///
/// Mirrors `half::leading_zeros::leading_zeros_u16_fallback` (using `crunchy::unroll!` in Rust).
/// Used on targets such as SPIR-V without `IntegerFunctions2INTEL`.
pub fn leading_zeros_u16_fallback(val: u16): u32 {
    let x: u16 = val;
    let c: u32 = 0;
    const msb: u16 = 0x8000;
    if ((x & msb) == 0) { c += 1; x = x << 1; } else { return c; }
    if ((x & msb) == 0) { c += 1; x = x << 1; } else { return c; }
    if ((x & msb) == 0) { c += 1; x = x << 1; } else { return c; }
    if ((x & msb) == 0) { c += 1; x = x << 1; } else { return c; }
    if ((x & msb) == 0) { c += 1; x = x << 1; } else { return c; }
    if ((x & msb) == 0) { c += 1; x = x << 1; } else { return c; }
    if ((x & msb) == 0) { c += 1; x = x << 1; } else { return c; }
    if ((x & msb) == 0) { c += 1; x = x << 1; } else { return c; }
    if ((x & msb) == 0) { c += 1; x = x << 1; } else { return c; }
    if ((x & msb) == 0) { c += 1; x = x << 1; } else { return c; }
    if ((x & msb) == 0) { c += 1; x = x << 1; } else { return c; }
    if ((x & msb) == 0) { c += 1; x = x << 1; } else { return c; }
    if ((x & msb) == 0) { c += 1; x = x << 1; } else { return c; }
    if ((x & msb) == 0) { c += 1; x = x << 1; } else { return c; }
    if ((x & msb) == 0) { c += 1; x = x << 1; } else { return c; }
    if ((x & msb) == 0) { c += 1; } else { return c; }
    return c;
}

/// Count leading zero bits in a `u32`.
pub fn leading_zeros_u32(x: u32): u32 {
    return @clz(x) as u32;
}

/// Count leading zero bits in a `u64`.
pub fn leading_zeros_u64(x: u64): u32 {
    return @clz(x) as u32;
}

/// Count trailing zero bits in a `u16`.
pub fn trailing_zeros_u16(x: u16): u32 {
    return @ctz(x) as u32;
}

/// Swap byte order of a `u16` (little-endian <-> big-endian).
pub fn swap_bytes_u16(x: u16): u16 {
    return ((x & 0x00FF) << 8) | ((x >> 8) & 0x00FF);
}

/// Convert a `u16` into little-endian byte array `[low, high]`.
pub fn u16_to_le_bytes(x: u16): [2]u8 {
    let out: [2]u8 = undefined;
    out[0] = (x & 0xFF) as u8;
    out[1] = ((x >> 8) & 0xFF) as u8;
    return out;
}

/// Convert a `u16` into big-endian byte array `[high, low]`.
pub fn u16_to_be_bytes(x: u16): [2]u8 {
    let out: [2]u8 = undefined;
    out[0] = ((x >> 8) & 0xFF) as u8;
    out[1] = (x & 0xFF) as u8;
    return out;
}

/// Convert a `u16` into native-endian byte array.
pub fn u16_to_ne_bytes(x: u16): [2]u8 {
    return u16_to_le_bytes(x);
}

/// Reconstruct a `u16` from little-endian bytes `[low, high]`.
pub fn u16_from_le_bytes(bytes: [2]u8): u16 {
    return (bytes[0] as u16) | ((bytes[1] as u16) << 8);
}

/// Reconstruct a `u16` from big-endian bytes `[high, low]`.
pub fn u16_from_be_bytes(bytes: [2]u8): u16 {
    return ((bytes[0] as u16) << 8) | (bytes[1] as u16);
}

/// Reconstruct a `u16` from native-endian bytes.
pub fn u16_from_ne_bytes(bytes: [2]u8): u16 {
    return u16_from_le_bytes(bytes);
}
