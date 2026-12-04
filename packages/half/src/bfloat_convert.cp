// Source: crates.io/half (https://github.com/VoidStarKat/half-rs)
// Port of `half/src/bfloat/convert.rs` plus vectorized 4-wide/8-wide/slice and arithmetic helpers.

import {
    f32_to_bits,
    bits_to_f32,
    f64_to_bits,
    bits_to_f64,
    leading_zeros_u16,
} from "./leading_zeros.cp";

// ============================================================================
// Core bfloat16 <-> f32 / f64 Round-To-Nearest-Even (RTNE) Conversions
// Mirrors `half/src/bfloat/convert.rs`.
// ============================================================================

/// Convert `f32` to Google Brain Float 16 (`bf16`) `u16` bit pattern using RTNE.
///
/// Preserves NaN payload (quiet NaN bit `0x0040` set), infinities, and signed zeros.
/// Mirrors `half::bfloat::convert::f32_to_bf16`.
pub fn f32_to_bf16(value: f32): u16 {
    const x: u32 = f32_to_bits(value);

    // Check for NaN: keep high part of mantissa and set quiet NaN bit
    if ((x & 0x7FFFFFFF) > 0x7F800000) {
        return (((x >> 16) | 0x0040) as u16);
    }

    // Round to nearest, ties to even
    const round_bit: u32 = 0x00008000;
    if ((x & round_bit) != 0 && (x & (3 * round_bit - 1)) != 0) {
        return ((x >> 16) as u16) +% 1;
    }
    return (x >> 16) as u16;
}

/// Convert `f64` to Google Brain Float 16 (`bf16`) `u16` bit pattern using RTNE.
///
/// Mirrors `half::bfloat::convert::f64_to_bf16`.
pub fn f64_to_bf16(value: f64): u16 {
    const val: u64 = f64_to_bits(value);
    const x: u32 = (val >> 32) as u32;

    // Extract IEEE 754 double-precision components from upper 32 bits
    const sign: u32 = x & 0x80000000;
    const exp: u32 = x & 0x7FF00000;
    const man: u32 = x & 0x000FFFFF;

    // Check for all exponent bits set (Infinity or NaN)
    if (exp == 0x7FF00000) {
        const low32: u32 = (val & 0xFFFFFFFF) as u32;
        const nan_bit: u32 = if (man == 0 && low32 == 0) 0 else 0x0040;
        return ((sign >> 16) | 0x7F80 | nan_bit | (man >> 13)) as u16;
    }

    const half_sign: u32 = sign >> 16;
    // Unbias f64 exponent (bias 1023), rebias for bf16 (bias 127)
    const unbiased_exp: i64 = ((exp >> 20) as i64) - 1023;
    const half_exp: i64 = unbiased_exp + 127;

    // Check for exponent overflow -> signed infinity
    if (half_exp >= 0xFF) {
        return (half_sign | 0x7F80) as u16;
    }

    // Check for underflow / subnormal
    if (half_exp <= 0) {
        if (7 - half_exp > 21) {
            return half_sign as u16;
        }
        const full_man: u32 = man | 0x00100000;
        const shift: u5 = (14 - half_exp) as u5;
        let half_man: u32 = full_man >> shift;
        const round_shift: u5 = (13 - half_exp) as u5;
        const round_bit: u32 = (1 as u32) << round_shift;
        if ((full_man & round_bit) != 0 && (full_man & (3 * round_bit - 1)) != 0) {
            half_man += 1;
        }
        return (half_sign | half_man) as u16;
    }

    // Rebias exponent for normal bf16
    const biased_exp: u32 = (half_exp as u32) << 7;
    const half_man: u32 = man >> 13;
    const round_bit: u32 = 0x00001000;
    if ((man & round_bit) != 0 && (man & (3 * round_bit - 1)) != 0) {
        return ((half_sign | biased_exp | half_man) + 1) as u16;
    }
    return (half_sign | biased_exp | half_man) as u16;
}

/// Convert `bf16` `u16` bit pattern losslessly to `f32`.
///
/// Mirrors `half::bfloat::convert::bf16_to_f32`.
pub fn bf16_to_f32(i: u16): f32 {
    // If NaN, keep current mantissa and set quiet NaN bit
    if ((i & 0x7FFF) > 0x7F80) {
        return bits_to_f32(((i as u32) | 0x0040) << 16);
    }
    return bits_to_f32((i as u32) << 16);
}

/// Convert `bf16` `u16` bit pattern losslessly to `f64`.
///
/// Mirrors `half::bfloat::convert::bf16_to_f64`.
pub fn bf16_to_f64(i: u16): f64 {
    // Signed zero
    if ((i & 0x7FFF) == 0) {
        return bits_to_f64((i as u64) << 48);
    }

    const half_sign: u64 = (i & 0x8000) as u64;
    const half_exp: u64 = (i & 0x7F80) as u64;
    const half_man: u64 = (i & 0x007F) as u64;

    // Infinity or NaN
    if (half_exp == 0x7F80) {
        if (half_man == 0) {
            return bits_to_f64((half_sign << 48) | 0x7FF0000000000000);
        } else {
            return bits_to_f64((half_sign << 48) | 0x7FF8000000000000 | (half_man << 45));
        }
    }

    const sign: u64 = half_sign << 48;
    const unbiased_exp: i64 = ((half_exp as i64) >> 7) - 127;

    // Subnormal bf16 -> normalized f64
    if (half_exp == 0) {
        const e: u64 = (leading_zeros_u16(half_man as u16) - 9) as u64;
        const exp: u64 = (1023 - 127 - e) << 52;
        const shift: u6 = (46 + e) as u6;
        const man: u64 = (half_man << shift) & 0x000FFFFFFFFFFFFF;
        return bits_to_f64(sign | exp | man);
    }

    // Normal bf16 -> normal f64
    const exp: u64 = ((unbiased_exp + 1023) as u64) << 52;
    const man: u64 = (half_man & 0x007F) << 45;
    return bits_to_f64(sign | exp | man);
}

// ============================================================================
// Vectorized 4-wide & 8-wide bfloat16 Converters
// ============================================================================

/// Convert 4 `bf16` `u16` values into 4 `f32` values.
pub fn bf16x4_to_f32x4(v: [4]u16): [4]f32 {
    let out: [4]f32 = undefined;
    out[0] = bf16_to_f32(v[0]);
    out[1] = bf16_to_f32(v[1]);
    out[2] = bf16_to_f32(v[2]);
    out[3] = bf16_to_f32(v[3]);
    return out;
}

/// Convert 4 `f32` values into 4 `bf16` `u16` values.
pub fn f32x4_to_bf16x4(v: [4]f32): [4]u16 {
    let out: [4]u16 = undefined;
    out[0] = f32_to_bf16(v[0]);
    out[1] = f32_to_bf16(v[1]);
    out[2] = f32_to_bf16(v[2]);
    out[3] = f32_to_bf16(v[3]);
    return out;
}

/// Convert 4 `bf16` `u16` values into 4 `f64` values.
pub fn bf16x4_to_f64x4(v: [4]u16): [4]f64 {
    let out: [4]f64 = undefined;
    out[0] = bf16_to_f64(v[0]);
    out[1] = bf16_to_f64(v[1]);
    out[2] = bf16_to_f64(v[2]);
    out[3] = bf16_to_f64(v[3]);
    return out;
}

/// Convert 4 `f64` values into 4 `bf16` `u16` values.
pub fn f64x4_to_bf16x4(v: [4]f64): [4]u16 {
    let out: [4]u16 = undefined;
    out[0] = f64_to_bf16(v[0]);
    out[1] = f64_to_bf16(v[1]);
    out[2] = f64_to_bf16(v[2]);
    out[3] = f64_to_bf16(v[3]);
    return out;
}

/// Convert 8 `bf16` `u16` values into 8 `f32` values.
pub fn bf16x8_to_f32x8(v: [8]u16): [8]f32 {
    let out: [8]f32 = undefined;
    out[0] = bf16_to_f32(v[0]);
    out[1] = bf16_to_f32(v[1]);
    out[2] = bf16_to_f32(v[2]);
    out[3] = bf16_to_f32(v[3]);
    out[4] = bf16_to_f32(v[4]);
    out[5] = bf16_to_f32(v[5]);
    out[6] = bf16_to_f32(v[6]);
    out[7] = bf16_to_f32(v[7]);
    return out;
}

/// Convert 8 `f32` values into 8 `bf16` `u16` values.
pub fn f32x8_to_bf16x8(v: [8]f32): [8]u16 {
    let out: [8]u16 = undefined;
    out[0] = f32_to_bf16(v[0]);
    out[1] = f32_to_bf16(v[1]);
    out[2] = f32_to_bf16(v[2]);
    out[3] = f32_to_bf16(v[3]);
    out[4] = f32_to_bf16(v[4]);
    out[5] = f32_to_bf16(v[5]);
    out[6] = f32_to_bf16(v[6]);
    out[7] = f32_to_bf16(v[7]);
    return out;
}

/// Convert 8 `bf16` `u16` values into 8 `f64` values.
pub fn bf16x8_to_f64x8(v: [8]u16): [8]f64 {
    let out: [8]f64 = undefined;
    out[0] = bf16_to_f64(v[0]);
    out[1] = bf16_to_f64(v[1]);
    out[2] = bf16_to_f64(v[2]);
    out[3] = bf16_to_f64(v[3]);
    out[4] = bf16_to_f64(v[4]);
    out[5] = bf16_to_f64(v[5]);
    out[6] = bf16_to_f64(v[6]);
    out[7] = bf16_to_f64(v[7]);
    return out;
}

/// Convert 8 `f64` values into 8 `bf16` `u16` values.
pub fn f64x8_to_bf16x8(v: [8]f64): [8]u16 {
    let out: [8]u16 = undefined;
    out[0] = f64_to_bf16(v[0]);
    out[1] = f64_to_bf16(v[1]);
    out[2] = f64_to_bf16(v[2]);
    out[3] = f64_to_bf16(v[3]);
    out[4] = f64_to_bf16(v[4]);
    out[5] = f64_to_bf16(v[5]);
    out[6] = f64_to_bf16(v[6]);
    out[7] = f64_to_bf16(v[7]);
    return out;
}

// ============================================================================
// Slice Converters & Arithmetic Kernels for bfloat16
// ============================================================================

/// Convert a slice of `f32` values into a slice of `bf16` `u16` bit patterns.
pub fn f32_to_bf16_slice(src: []const f32, dst: []u16) {
    const n: usize = if (src.len < dst.len) src.len else dst.len;
    let i: usize = 0;
    while (i + 4 <= n) {
        dst[i + 0] = f32_to_bf16(src[i + 0]);
        dst[i + 1] = f32_to_bf16(src[i + 1]);
        dst[i + 2] = f32_to_bf16(src[i + 2]);
        dst[i + 3] = f32_to_bf16(src[i + 3]);
        i += 4;
    }
    while (i < n) {
        dst[i] = f32_to_bf16(src[i]);
        i += 1;
    }
}

/// Convert a slice of `bf16` `u16` bit patterns into a slice of `f32` values.
pub fn bf16_to_f32_slice(src: []const u16, dst: []f32) {
    const n: usize = if (src.len < dst.len) src.len else dst.len;
    let i: usize = 0;
    while (i + 4 <= n) {
        dst[i + 0] = bf16_to_f32(src[i + 0]);
        dst[i + 1] = bf16_to_f32(src[i + 1]);
        dst[i + 2] = bf16_to_f32(src[i + 2]);
        dst[i + 3] = bf16_to_f32(src[i + 3]);
        i += 4;
    }
    while (i < n) {
        dst[i] = bf16_to_f32(src[i]);
        i += 1;
    }
}

/// Convert a slice of `f64` values into a slice of `bf16` `u16` bit patterns.
pub fn f64_to_bf16_slice(src: []const f64, dst: []u16) {
    const n: usize = if (src.len < dst.len) src.len else dst.len;
    let i: usize = 0;
    while (i + 4 <= n) {
        dst[i + 0] = f64_to_bf16(src[i + 0]);
        dst[i + 1] = f64_to_bf16(src[i + 1]);
        dst[i + 2] = f64_to_bf16(src[i + 2]);
        dst[i + 3] = f64_to_bf16(src[i + 3]);
        i += 4;
    }
    while (i < n) {
        dst[i] = f64_to_bf16(src[i]);
        i += 1;
    }
}

/// Convert a slice of `bf16` `u16` bit patterns into a slice of `f64` values.
pub fn bf16_to_f64_slice(src: []const u16, dst: []f64) {
    const n: usize = if (src.len < dst.len) src.len else dst.len;
    let i: usize = 0;
    while (i + 4 <= n) {
        dst[i + 0] = bf16_to_f64(src[i + 0]);
        dst[i + 1] = bf16_to_f64(src[i + 1]);
        dst[i + 2] = bf16_to_f64(src[i + 2]);
        dst[i + 3] = bf16_to_f64(src[i + 3]);
        i += 4;
    }
    while (i < n) {
        dst[i] = bf16_to_f64(src[i]);
        i += 1;
    }
}

/// Add two `bf16` bit patterns via `f32` promotion.
pub fn add_bf16(a: u16, b: u16): u16 {
    return f32_to_bf16(bf16_to_f32(a) + bf16_to_f32(b));
}

/// Subtract two `bf16` bit patterns via `f32` promotion.
pub fn subtract_bf16(a: u16, b: u16): u16 {
    return f32_to_bf16(bf16_to_f32(a) - bf16_to_f32(b));
}

/// Multiply two `bf16` bit patterns via `f32` promotion.
pub fn multiply_bf16(a: u16, b: u16): u16 {
    return f32_to_bf16(bf16_to_f32(a) * bf16_to_f32(b));
}

/// Divide two `bf16` bit patterns via `f32` promotion.
pub fn divide_bf16(a: u16, b: u16): u16 {
    return f32_to_bf16(bf16_to_f32(a) / bf16_to_f32(b));
}

/// Remainder of two `bf16` bit patterns via `f32` promotion.
pub fn remainder_bf16(a: u16, b: u16): u16 {
    return f32_to_bf16(@rem(bf16_to_f32(a), bf16_to_f32(b)));
}

/// Sum a slice of `bf16` bit patterns via `f32` accumulation.
pub fn sum_bf16(items: []const u16): u16 {
    let acc: f32 = 0.0;
    let i: usize = 0;
    while (i < items.len) {
        acc = acc + bf16_to_f32(items[i]);
        i += 1;
    }
    return f32_to_bf16(acc);
}

/// Product of a slice of `bf16` bit patterns via `f32` accumulation.
pub fn product_bf16(items: []const u16): u16 {
    let acc: f32 = 1.0;
    let i: usize = 0;
    while (i < items.len) {
        acc = acc * bf16_to_f32(items[i]);
        i += 1;
    }
    return f32_to_bf16(acc);
}
