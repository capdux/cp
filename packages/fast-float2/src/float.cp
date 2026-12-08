// IEEE-754 f32 and f64 format specifications and fast-path power-of-10 tables.
// Ported 1:1 from crates.io/fast-float2@0.2.4 src/float.rs.

const std = @import("std");

/// IEEE-754 binary floating-point format parameters used by Eisel-Lemire and fallback algorithms.
pub struct FloatSpec {
    pub mantissa_explicit_bits: usize,
    pub min_exponent_round_to_even: i32,
    pub max_exponent_round_to_even: i32,
    pub min_exponent_fast_path: i64,
    pub max_exponent_fast_path: i64,
    pub max_exponent_disguised_fast_path: i64,
    pub minimum_exponent: i32,
    pub infinite_power: i32,
    pub sign_index: usize,
    pub smallest_power_of_ten: i32,
    pub largest_power_of_ten: i32,
    pub max_mantissa_fast_path: u64,
}

/// IEEE-754 single-precision (f32) format specification.
pub const F32_SPEC: FloatSpec = FloatSpec {
    mantissa_explicit_bits: 23,
    min_exponent_round_to_even: -17,
    max_exponent_round_to_even: 10,
    min_exponent_fast_path: -10,
    max_exponent_fast_path: 10,
    max_exponent_disguised_fast_path: 17,
    minimum_exponent: -127,
    infinite_power: 0xFF,
    sign_index: 31,
    smallest_power_of_ten: -65,
    largest_power_of_ten: 38,
    max_mantissa_fast_path: @as(u64, 2) << 23,
};

/// IEEE-754 double-precision (f64) format specification.
pub const F64_SPEC: FloatSpec = FloatSpec {
    mantissa_explicit_bits: 52,
    min_exponent_round_to_even: -4,
    max_exponent_round_to_even: 23,
    min_exponent_fast_path: -22,
    max_exponent_fast_path: 22,
    max_exponent_disguised_fast_path: 37,
    minimum_exponent: -1023,
    infinite_power: 0x7FF,
    sign_index: 63,
    smallest_power_of_ten: -342,
    largest_power_of_ten: 308,
    max_mantissa_fast_path: @as(u64, 2) << 52,
};

const F32_POW10_TABLE: [16]f32 = [
    1e0, 1e1, 1e2, 1e3, 1e4, 1e5, 1e6, 1e7,
    1e8, 1e9, 1e10, 0.0, 0.0, 0.0, 0.0, 0.0,
];

const F64_POW10_TABLE: [32]f64 = [
    1e0, 1e1, 1e2, 1e3, 1e4, 1e5, 1e6, 1e7,
    1e8, 1e9, 1e10, 1e11, 1e12, 1e13, 1e14, 1e15,
    1e16, 1e17, 1e18, 1e19, 1e20, 1e21, 1e22, 0.0,
    0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0,
];

/// Exact power of 10 in f32 for 0 <= exponent <= 10.
pub fn pow10FastPathF32(exponent: usize): f32 {
    return F32_POW10_TABLE[exponent & 15];
}

/// Exact power of 10 in f64 for 0 <= exponent <= 22.
pub fn pow10FastPathF64(exponent: usize): f64 {
    return F64_POW10_TABLE[exponent & 31];
}

/// Construct an f32 from its low 32 IEEE-754 bit pattern.
pub fn f32FromU64Bits(v: u64): f32 {
    const bits: u32 = @truncate(v & 0xFFFF_FFFF);
    return @bitCast(bits);
}

/// Construct an f64 from its 64-bit IEEE-754 bit pattern.
pub fn f64FromU64Bits(v: u64): f64 {
    return @bitCast(v);
}

/// Positive infinity in f32.
pub fn f32Infinity(): f32 {
    return std.math.inf(f32);
}

/// Negative infinity in f32.
pub fn f32NegInfinity(): f32 {
    return -std.math.inf(f32);
}

/// Quiet NaN in f32.
pub fn f32Nan(): f32 {
    return std.math.nan(f32);
}

/// Negative quiet NaN in f32.
pub fn f32NegNan(): f32 {
    return -std.math.nan(f32);
}

/// Positive infinity in f64.
pub fn f64Infinity(): f64 {
    return std.math.inf(f64);
}

/// Negative infinity in f64.
pub fn f64NegInfinity(): f64 {
    return -std.math.inf(f64);
}

/// Quiet NaN in f64.
pub fn f64Nan(): f64 {
    return std.math.nan(f64);
}

/// Negative quiet NaN in f64.
pub fn f64NegNan(): f64 {
    return -std.math.nan(f64);
}

/// Convert u64 mantissa to f32.
pub fn f32FromU64(v: u64): f32 {
    return @floatFromInt(v);
}

/// Convert u64 mantissa to f64.
pub fn f64FromU64(v: u64): f64 {
    return @floatFromInt(v);
}
