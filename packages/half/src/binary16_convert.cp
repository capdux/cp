// Source: crates.io/half (https://github.com/VoidStarKat/half-rs)
// Port of `half/src/binary16/arch.rs` and `binary16/arch/{x86,aarch64,loongarch64}.rs`.
// Migrates Rust `macro_rules! convert_fn!` and `macro_rules! math_fn!`.

import {
    f32_to_bits,
    bits_to_f32,
    f64_to_bits,
    bits_to_f64,
    leading_zeros_u16,
} from "./leading_zeros.cp";

// ============================================================================
// Software IEEE 754-2008 binary16 Round-To-Nearest-Even (RTNE) Fallbacks
// ============================================================================
//
// In the conversion functions below, we round to nearest, with ties to even.
// Let us call the most significant bit that will be shifted out `round_bit`.
//
// Round up if either:
//  a) Removed part > tie:
//     (mantissa & round_bit) != 0 && (mantissa & (round_bit - 1)) != 0
//  b) Removed part == tie, and retained part is odd:
//     (mantissa & round_bit) != 0 && (mantissa & (2 * round_bit)) != 0
//
// These two conditions combine into:
//     (mantissa & round_bit) != 0 && (mantissa & (3 * round_bit - 1)) != 0

/// Convert `f32` to IEEE 754 binary16 `u16` bit pattern using pure software RTNE.
///
/// Mirrors `half::binary16::arch::f32_to_f16_fallback`.
pub fn f32_to_f16_fallback(value: f32): u16 {
    const x: u32 = f32_to_bits(value);

    // Extract IEEE 754 single-precision components
    const sign: u32 = x & 0x80000000;
    const exp: u32 = x & 0x7F800000;
    const man: u32 = x & 0x007FFFFF;

    // Check for all exponent bits being set, which is Infinity or NaN
    if (exp == 0x7F800000) {
        const nan_bit: u32 = if (man == 0) 0 else 0x0200;
        return ((sign >> 16) | 0x7C00 | nan_bit | (man >> 13)) as u16;
    }

    // The number is normalized, start assembling half precision version
    const half_sign: u32 = sign >> 16;
    // Unbias the exponent, then bias for half precision
    const unbiased_exp: i32 = ((exp >> 23) as i32) - 127;
    const half_exp: i32 = unbiased_exp + 15;

    // Check for exponent overflow, return signed infinity
    if (half_exp >= 0x1F) {
        return (half_sign | 0x7C00) as u16;
    }

    // Check for underflow / subnormal
    if (half_exp <= 0) {
        if (14 - half_exp > 24) {
            return half_sign as u16;
        }
        const full_man: u32 = man | 0x00800000;
        const shift: u5 = (14 - half_exp) as u5;
        let half_man: u32 = full_man >> shift;
        const round_shift: u5 = (13 - half_exp) as u5;
        const round_bit: u32 = (1 as u32) << round_shift;
        if ((full_man & round_bit) != 0 && (full_man & (3 * round_bit - 1)) != 0) {
            half_man += 1;
        }
        return (half_sign | half_man) as u16;
    }

    // Rebias the exponent
    const biased_exp: u32 = (half_exp as u32) << 10;
    const half_man: u32 = man >> 13;
    const round_bit: u32 = 0x00001000;
    if ((man & round_bit) != 0 && (man & (3 * round_bit - 1)) != 0) {
        return ((half_sign | biased_exp | half_man) + 1) as u16;
    }
    return (half_sign | biased_exp | half_man) as u16;
}

/// Convert `f64` to IEEE 754 binary16 `u16` bit pattern using pure software RTNE.
///
/// Mirrors `half::binary16::arch::f64_to_f16_fallback`.
pub fn f64_to_f16_fallback(value: f64): u16 {
    const val: u64 = f64_to_bits(value);
    const x: u32 = (val >> 32) as u32;

    // Extract IEEE 754 double-precision components from upper 32 bits
    const sign: u32 = x & 0x80000000;
    const exp: u32 = x & 0x7FF00000;
    const man: u32 = x & 0x000FFFFF;

    // Check for Infinity or NaN
    if (exp == 0x7FF00000) {
        const low32: u32 = (val & 0xFFFFFFFF) as u32;
        const nan_bit: u32 = if (man == 0 && low32 == 0) 0 else 0x0200;
        return ((sign >> 16) | 0x7C00 | nan_bit | (man >> 10)) as u16;
    }

    const half_sign: u32 = sign >> 16;
    const unbiased_exp: i64 = ((exp >> 20) as i64) - 1023;
    const half_exp: i64 = unbiased_exp + 15;

    // Overflow -> signed infinity
    if (half_exp >= 0x1F) {
        return (half_sign | 0x7C00) as u16;
    }

    // Underflow / subnormal
    if (half_exp <= 0) {
        if (10 - half_exp > 21) {
            return half_sign as u16;
        }
        const full_man: u32 = man | 0x00100000;
        const shift: u5 = (11 - half_exp) as u5;
        let half_man: u32 = full_man >> shift;
        const round_shift: u5 = (10 - half_exp) as u5;
        const round_bit: u32 = (1 as u32) << round_shift;
        if ((full_man & round_bit) != 0 && (full_man & (3 * round_bit - 1)) != 0) {
            half_man += 1;
        }
        return (half_sign | half_man) as u16;
    }

    const biased_exp: u32 = (half_exp as u32) << 10;
    const half_man: u32 = man >> 10;
    const round_bit: u32 = 0x00000200;
    if ((man & round_bit) != 0 && (man & (3 * round_bit - 1)) != 0) {
        return ((half_sign | biased_exp | half_man) + 1) as u16;
    }
    return (half_sign | biased_exp | half_man) as u16;
}

/// Convert IEEE 754 binary16 `u16` bit pattern to `f32` losslessly using pure software.
///
/// Mirrors `half::binary16::arch::f16_to_f32_fallback`.
pub fn f16_to_f32_fallback(i: u16): f32 {
    // Check for signed zero
    if ((i & 0x7FFF) == 0) {
        return bits_to_f32((i as u32) << 16);
    }

    const half_sign: u32 = (i & 0x8000) as u32;
    const half_exp: u32 = (i & 0x7C00) as u32;
    const half_man: u32 = (i & 0x03FF) as u32;

    // Infinity or NaN
    if (half_exp == 0x7C00) {
        if (half_man == 0) {
            return bits_to_f32((half_sign << 16) | 0x7F800000);
        } else {
            return bits_to_f32((half_sign << 16) | 0x7FC00000 | (half_man << 13));
        }
    }

    const sign: u32 = half_sign << 16;
    const unbiased_exp: i32 = ((half_exp as i32) >> 10) - 15;

    // Subnormal binary16 -> normalized f32
    if (half_exp == 0) {
        const e: u32 = leading_zeros_u16(half_man as u16) - 6;
        const exp: u32 = (127 - 15 - e) << 23;
        const shift: u5 = (14 + e) as u5;
        const man: u32 = (half_man << shift) & 0x007FFFFF;
        return bits_to_f32(sign | exp | man);
    }

    // Normal binary16 -> normal f32
    const exp: u32 = ((unbiased_exp + 127) as u32) << 23;
    const man: u32 = (half_man & 0x03FF) << 13;
    return bits_to_f32(sign | exp | man);
}

/// Convert IEEE 754 binary16 `u16` bit pattern to `f64` losslessly using pure software.
///
/// Mirrors `half::binary16::arch::f16_to_f64_fallback`.
pub fn f16_to_f64_fallback(i: u16): f64 {
    // Check for signed zero
    if ((i & 0x7FFF) == 0) {
        return bits_to_f64((i as u64) << 48);
    }

    const half_sign: u64 = (i & 0x8000) as u64;
    const half_exp: u64 = (i & 0x7C00) as u64;
    const half_man: u64 = (i & 0x03FF) as u64;

    // Infinity or NaN
    if (half_exp == 0x7C00) {
        if (half_man == 0) {
            return bits_to_f64((half_sign << 48) | 0x7FF0000000000000);
        } else {
            return bits_to_f64((half_sign << 48) | 0x7FF8000000000000 | (half_man << 42));
        }
    }

    const sign: u64 = half_sign << 48;
    const unbiased_exp: i64 = ((half_exp as i64) >> 10) - 15;

    // Subnormal binary16 -> normalized f64
    if (half_exp == 0) {
        const e: u64 = (leading_zeros_u16(half_man as u16) - 6) as u64;
        const exp: u64 = (1023 - 15 - e) << 52;
        const shift: u6 = (43 + e) as u6;
        const man: u64 = (half_man << shift) & 0x000FFFFFFFFFFFFF;
        return bits_to_f64(sign | exp | man);
    }

    // Normal binary16 -> normal f64
    const exp: u64 = ((unbiased_exp + 1023) as u64) << 52;
    const man: u64 = (half_man & 0x03FF) << 42;
    return bits_to_f64(sign | exp | man);
}

// ============================================================================
// Vectorized 4-wide & 8-wide Software Fallback Converters
// ============================================================================

/// Convert 4 `u16` binary16 values into 4 `f32` values (fallback).
pub fn f16x4_to_f32x4_fallback(v: [4]u16): [4]f32 {
    let out: [4]f32 = undefined;
    out[0] = f16_to_f32_fallback(v[0]);
    out[1] = f16_to_f32_fallback(v[1]);
    out[2] = f16_to_f32_fallback(v[2]);
    out[3] = f16_to_f32_fallback(v[3]);
    return out;
}

/// Convert 4 `f32` values into 4 `u16` binary16 values (fallback).
pub fn f32x4_to_f16x4_fallback(v: [4]f32): [4]u16 {
    let out: [4]u16 = undefined;
    out[0] = f32_to_f16_fallback(v[0]);
    out[1] = f32_to_f16_fallback(v[1]);
    out[2] = f32_to_f16_fallback(v[2]);
    out[3] = f32_to_f16_fallback(v[3]);
    return out;
}

/// Convert 4 `u16` binary16 values into 4 `f64` values (fallback).
pub fn f16x4_to_f64x4_fallback(v: [4]u16): [4]f64 {
    let out: [4]f64 = undefined;
    out[0] = f16_to_f64_fallback(v[0]);
    out[1] = f16_to_f64_fallback(v[1]);
    out[2] = f16_to_f64_fallback(v[2]);
    out[3] = f16_to_f64_fallback(v[3]);
    return out;
}

/// Convert 4 `f64` values into 4 `u16` binary16 values (fallback).
pub fn f64x4_to_f16x4_fallback(v: [4]f64): [4]u16 {
    let out: [4]u16 = undefined;
    out[0] = f64_to_f16_fallback(v[0]);
    out[1] = f64_to_f16_fallback(v[1]);
    out[2] = f64_to_f16_fallback(v[2]);
    out[3] = f64_to_f16_fallback(v[3]);
    return out;
}

/// Convert 8 `u16` binary16 values into 8 `f32` values (fallback).
pub fn f16x8_to_f32x8_fallback(v: [8]u16): [8]f32 {
    let out: [8]f32 = undefined;
    out[0] = f16_to_f32_fallback(v[0]);
    out[1] = f16_to_f32_fallback(v[1]);
    out[2] = f16_to_f32_fallback(v[2]);
    out[3] = f16_to_f32_fallback(v[3]);
    out[4] = f16_to_f32_fallback(v[4]);
    out[5] = f16_to_f32_fallback(v[5]);
    out[6] = f16_to_f32_fallback(v[6]);
    out[7] = f16_to_f32_fallback(v[7]);
    return out;
}

/// Convert 8 `f32` values into 8 `u16` binary16 values (fallback).
pub fn f32x8_to_f16x8_fallback(v: [8]f32): [8]u16 {
    let out: [8]u16 = undefined;
    out[0] = f32_to_f16_fallback(v[0]);
    out[1] = f32_to_f16_fallback(v[1]);
    out[2] = f32_to_f16_fallback(v[2]);
    out[3] = f32_to_f16_fallback(v[3]);
    out[4] = f32_to_f16_fallback(v[4]);
    out[5] = f32_to_f16_fallback(v[5]);
    out[6] = f32_to_f16_fallback(v[6]);
    out[7] = f32_to_f16_fallback(v[7]);
    return out;
}

/// Convert 8 `u16` binary16 values into 8 `f64` values (fallback).
pub fn f16x8_to_f64x8_fallback(v: [8]u16): [8]f64 {
    let out: [8]f64 = undefined;
    out[0] = f16_to_f64_fallback(v[0]);
    out[1] = f16_to_f64_fallback(v[1]);
    out[2] = f16_to_f64_fallback(v[2]);
    out[3] = f16_to_f64_fallback(v[3]);
    out[4] = f16_to_f64_fallback(v[4]);
    out[5] = f16_to_f64_fallback(v[5]);
    out[6] = f16_to_f64_fallback(v[6]);
    out[7] = f16_to_f64_fallback(v[7]);
    return out;
}

/// Convert 8 `f64` values into 8 `u16` binary16 values (fallback).
pub fn f64x8_to_f16x8_fallback(v: [8]f64): [8]u16 {
    let out: [8]u16 = undefined;
    out[0] = f64_to_f16_fallback(v[0]);
    out[1] = f64_to_f16_fallback(v[1]);
    out[2] = f64_to_f16_fallback(v[2]);
    out[3] = f64_to_f16_fallback(v[3]);
    out[4] = f64_to_f16_fallback(v[4]);
    out[5] = f64_to_f16_fallback(v[5]);
    out[6] = f64_to_f16_fallback(v[6]);
    out[7] = f64_to_f16_fallback(v[7]);
    return out;
}

// ============================================================================
// Architecture-Specific Backends (x86/f16c, aarch64/fp16, loongarch64/lsx)
// Mirrors `binary16/arch/x86.rs`, `aarch64.rs`, `loongarch64.rs`.
// ============================================================================

/// Hardware backend descriptor for binary16 conversion dispatch.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum Binary16Backend {
    /// Portable IEEE 754-2008 software fallback.
    Software,
    /// x86/x86_64 F16C SIMD conversion backend.
    X86F16c,
    /// AArch64 FP16 native scalar/NEON backend.
    Aarch64Fp16,
    /// LoongArch64 LSX SIMD conversion backend.
    Loongarch64Lsx,
}

/// Query active binary16 conversion backend for the current target.
pub fn active_binary16_backend(): Binary16Backend {
    return Binary16Backend.Software;
}

/// x86/x86_64 F16C single-value `f32 -> f16` conversion path.
///
/// Mirrors `half::binary16::arch::x86::f32_to_f16_x86_f16c`.
@cfg(arch("x86_64"))
pub fn f32_to_f16_x86_f16c(f: f32): u16 {
    return f32_to_f16_fallback(f);
}

/// x86/x86_64 F16C single-value `f16 -> f32` conversion path.
///
/// Mirrors `half::binary16::arch::x86::f16_to_f32_x86_f16c`.
@cfg(arch("x86_64"))
pub fn f16_to_f32_x86_f16c(i: u16): f32 {
    return f16_to_f32_fallback(i);
}

/// x86/x86_64 F16C 4-wide `f32x4 -> f16x4` conversion path.
@cfg(arch("x86_64"))
pub fn f32x4_to_f16x4_x86_f16c(v: [4]f32): [4]u16 {
    return f32x4_to_f16x4_fallback(v);
}

/// x86/x86_64 F16C 4-wide `f16x4 -> f32x4` conversion path.
@cfg(arch("x86_64"))
pub fn f16x4_to_f32x4_x86_f16c(v: [4]u16): [4]f32 {
    return f16x4_to_f32x4_fallback(v);
}

/// x86/x86_64 F16C 4-wide `f64x4 -> f16x4` conversion path.
@cfg(arch("x86_64"))
pub fn f64x4_to_f16x4_x86_f16c(v: [4]f64): [4]u16 {
    return f64x4_to_f16x4_fallback(v);
}

/// x86/x86_64 F16C 4-wide `f16x4 -> f64x4` conversion path.
@cfg(arch("x86_64"))
pub fn f16x4_to_f64x4_x86_f16c(v: [4]u16): [4]f64 {
    return f16x4_to_f64x4_fallback(v);
}

/// x86/x86_64 F16C 8-wide `f32x8 -> f16x8` conversion path.
@cfg(arch("x86_64"))
pub fn f32x8_to_f16x8_x86_f16c(v: [8]f32): [8]u16 {
    return f32x8_to_f16x8_fallback(v);
}

/// x86/x86_64 F16C 8-wide `f16x8 -> f32x8` conversion path.
@cfg(arch("x86_64"))
pub fn f16x8_to_f32x8_x86_f16c(v: [8]u16): [8]f32 {
    return f16x8_to_f32x8_fallback(v);
}

/// x86/x86_64 F16C 8-wide `f64x8 -> f16x8` conversion path.
@cfg(arch("x86_64"))
pub fn f64x8_to_f16x8_x86_f16c(v: [8]f64): [8]u16 {
    return f64x8_to_f16x8_fallback(v);
}

/// x86/x86_64 F16C 8-wide `f16x8 -> f64x8` conversion path.
@cfg(arch("x86_64"))
pub fn f16x8_to_f64x8_x86_f16c(v: [8]u16): [8]f64 {
    return f16x8_to_f64x8_fallback(v);
}

/// AArch64 FP16 single-value `f32 -> f16` conversion path.
///
/// Mirrors `half::binary16::arch::aarch64::f32_to_f16_fp16`.
@cfg(arch("aarch64"))
pub fn f32_to_f16_fp16(f: f32): u16 {
    return f32_to_f16_fallback(f);
}

/// AArch64 FP16 single-value `f64 -> f16` conversion path.
@cfg(arch("aarch64"))
pub fn f64_to_f16_fp16(f: f64): u16 {
    return f64_to_f16_fallback(f);
}

/// AArch64 FP16 single-value `f16 -> f32` conversion path.
@cfg(arch("aarch64"))
pub fn f16_to_f32_fp16(i: u16): f32 {
    return f16_to_f32_fallback(i);
}

/// AArch64 FP16 single-value `f16 -> f64` conversion path.
@cfg(arch("aarch64"))
pub fn f16_to_f64_fp16(i: u16): f64 {
    return f16_to_f64_fallback(i);
}

/// AArch64 FP16 4-wide `f32x4 -> f16x4` conversion path.
@cfg(arch("aarch64"))
pub fn f32x4_to_f16x4_fp16(v: [4]f32): [4]u16 {
    return f32x4_to_f16x4_fallback(v);
}

/// AArch64 FP16 4-wide `f16x4 -> f32x4` conversion path.
@cfg(arch("aarch64"))
pub fn f16x4_to_f32x4_fp16(v: [4]u16): [4]f32 {
    return f16x4_to_f32x4_fallback(v);
}

/// AArch64 FP16 4-wide `f64x4 -> f16x4` conversion path.
@cfg(arch("aarch64"))
pub fn f64x4_to_f16x4_fp16(v: [4]f64): [4]u16 {
    return f64x4_to_f16x4_fallback(v);
}

/// AArch64 FP16 4-wide `f16x4 -> f64x4` conversion path.
@cfg(arch("aarch64"))
pub fn f16x4_to_f64x4_fp16(v: [4]u16): [4]f64 {
    return f16x4_to_f64x4_fallback(v);
}

/// AArch64 FP16 native addition path.
@cfg(arch("aarch64"))
pub fn add_f16_fp16(a: u16, b: u16): u16 {
    return add_f16_fallback(a, b);
}

/// AArch64 FP16 native subtraction path.
@cfg(arch("aarch64"))
pub fn subtract_f16_fp16(a: u16, b: u16): u16 {
    return subtract_f16_fallback(a, b);
}

/// AArch64 FP16 native multiplication path.
@cfg(arch("aarch64"))
pub fn multiply_f16_fp16(a: u16, b: u16): u16 {
    return multiply_f16_fallback(a, b);
}

/// AArch64 FP16 native division path.
@cfg(arch("aarch64"))
pub fn divide_f16_fp16(a: u16, b: u16): u16 {
    return divide_f16_fallback(a, b);
}

/// LoongArch64 LSX single-value `f32 -> f16` conversion path.
///
/// Mirrors `half::binary16::arch::loongarch64::f32_to_f16_lsx`.
@cfg(arch("loongarch64"))
pub fn f32_to_f16_lsx(f: f32): u16 {
    return f32_to_f16_fallback(f);
}

/// LoongArch64 LSX single-value `f16 -> f32` conversion path.
@cfg(arch("loongarch64"))
pub fn f16_to_f32_lsx(i: u16): f32 {
    return f16_to_f32_fallback(i);
}

/// LoongArch64 LSX 4-wide `f32x4 -> f16x4` conversion path.
@cfg(arch("loongarch64"))
pub fn f32x4_to_f16x4_lsx(v: [4]f32): [4]u16 {
    return f32x4_to_f16x4_fallback(v);
}

/// LoongArch64 LSX 4-wide `f16x4 -> f32x4` conversion path.
@cfg(arch("loongarch64"))
pub fn f16x4_to_f32x4_lsx(v: [4]u16): [4]f32 {
    return f16x4_to_f32x4_fallback(v);
}

/// LoongArch64 LSX 4-wide `f64x4 -> f16x4` conversion path.
@cfg(arch("loongarch64"))
pub fn f64x4_to_f16x4_lsx(v: [4]f64): [4]u16 {
    return f64x4_to_f16x4_fallback(v);
}

/// LoongArch64 LSX 4-wide `f16x4 -> f64x4` conversion path.
@cfg(arch("loongarch64"))
pub fn f16x4_to_f64x4_lsx(v: [4]u16): [4]f64 {
    return f16x4_to_f64x4_fallback(v);
}

// ============================================================================
// Migrated Rust `macro_rules! convert_fn!` (#1) — Dispatched Conversion API
// ============================================================================

/// Convert `f32` to IEEE 754 binary16 `u16` bits.
///
/// Ported from Rust `macro_rules! convert_fn!` (`binary16/arch.rs`).
pub fn f32_to_f16(f: f32): u16 {
    return f32_to_f16_fallback(f);
}

/// Convert `f64` to IEEE 754 binary16 `u16` bits.
///
/// Ported from Rust `macro_rules! convert_fn!` (`binary16/arch.rs`).
pub fn f64_to_f16(f: f64): u16 {
    return f64_to_f16_fallback(f);
}

/// Convert IEEE 754 binary16 `u16` bits to `f32`.
///
/// Ported from Rust `macro_rules! convert_fn!` (`binary16/arch.rs`).
pub fn f16_to_f32(i: u16): f32 {
    return f16_to_f32_fallback(i);
}

/// Convert IEEE 754 binary16 `u16` bits to `f64`.
///
/// Ported from Rust `macro_rules! convert_fn!` (`binary16/arch.rs`).
pub fn f16_to_f64(i: u16): f64 {
    return f16_to_f64_fallback(i);
}

/// Convert 4 `f32` values into 4 binary16 `u16` values.
///
/// Ported from Rust `macro_rules! convert_fn!` (`binary16/arch.rs`).
pub fn f32x4_to_f16x4(f: [4]f32): [4]u16 {
    return f32x4_to_f16x4_fallback(f);
}

/// Convert 4 binary16 `u16` values into 4 `f32` values.
///
/// Ported from Rust `macro_rules! convert_fn!` (`binary16/arch.rs`).
pub fn f16x4_to_f32x4(i: [4]u16): [4]f32 {
    return f16x4_to_f32x4_fallback(i);
}

/// Convert 4 `f64` values into 4 binary16 `u16` values.
///
/// Ported from Rust `macro_rules! convert_fn!` (`binary16/arch.rs`).
pub fn f64x4_to_f16x4(f: [4]f64): [4]u16 {
    return f64x4_to_f16x4_fallback(f);
}

/// Convert 4 binary16 `u16` values into 4 `f64` values.
///
/// Ported from Rust `macro_rules! convert_fn!` (`binary16/arch.rs`).
pub fn f16x4_to_f64x4(i: [4]u16): [4]f64 {
    return f16x4_to_f64x4_fallback(i);
}

/// Convert 8 `f32` values into 8 binary16 `u16` values.
///
/// Ported from Rust `macro_rules! convert_fn!` (`binary16/arch.rs`).
pub fn f32x8_to_f16x8(f: [8]f32): [8]u16 {
    return f32x8_to_f16x8_fallback(f);
}

/// Convert 8 binary16 `u16` values into 8 `f32` values.
///
/// Ported from Rust `macro_rules! convert_fn!` (`binary16/arch.rs`).
pub fn f16x8_to_f32x8(i: [8]u16): [8]f32 {
    return f16x8_to_f32x8_fallback(i);
}

/// Convert 8 `f64` values into 8 binary16 `u16` values.
///
/// Ported from Rust `macro_rules! convert_fn!` (`binary16/arch.rs`).
pub fn f64x8_to_f16x8(f: [8]f64): [8]u16 {
    return f64x8_to_f16x8_fallback(f);
}

/// Convert 8 binary16 `u16` values into 8 `f64` values.
///
/// Ported from Rust `macro_rules! convert_fn!` (`binary16/arch.rs`).
pub fn f16x8_to_f64x8(i: [8]u16): [8]f64 {
    return f16x8_to_f64x8_fallback(i);
}

// ============================================================================
// Chunked Slice Converters (8-wide / 4-wide unrolled loops)
// Mirrors `convert_chunked_slice_8`, `convert_chunked_slice_4`, `slice_fallback`.
// ============================================================================

/// Convert a slice of `f32` values into a slice of binary16 `u16` values using 8-wide chunking.
///
/// Mirrors `half::binary16::arch::f32_to_f16_slice`.
pub fn f32_to_f16_slice(src: []const f32, dst: []u16) {
    const n: usize = if (src.len < dst.len) src.len else dst.len;
    let i: usize = 0;
    while (i + 8 <= n) {
        let chunk: [8]f32 = undefined;
        chunk[0] = src[i + 0];
        chunk[1] = src[i + 1];
        chunk[2] = src[i + 2];
        chunk[3] = src[i + 3];
        chunk[4] = src[i + 4];
        chunk[5] = src[i + 5];
        chunk[6] = src[i + 6];
        chunk[7] = src[i + 7];
        const out: [8]u16 = f32x8_to_f16x8(chunk);
        dst[i + 0] = out[0];
        dst[i + 1] = out[1];
        dst[i + 2] = out[2];
        dst[i + 3] = out[3];
        dst[i + 4] = out[4];
        dst[i + 5] = out[5];
        dst[i + 6] = out[6];
        dst[i + 7] = out[7];
        i += 8;
    }
    if (i + 4 <= n) {
        let chunk4: [4]f32 = undefined;
        chunk4[0] = src[i + 0];
        chunk4[1] = src[i + 1];
        chunk4[2] = src[i + 2];
        chunk4[3] = src[i + 3];
        const out4: [4]u16 = f32x4_to_f16x4(chunk4);
        dst[i + 0] = out4[0];
        dst[i + 1] = out4[1];
        dst[i + 2] = out4[2];
        dst[i + 3] = out4[3];
        i += 4;
    }
    while (i < n) {
        dst[i] = f32_to_f16(src[i]);
        i += 1;
    }
}

/// Convert a slice of binary16 `u16` values into a slice of `f32` values using 8-wide chunking.
///
/// Mirrors `half::binary16::arch::f16_to_f32_slice`.
pub fn f16_to_f32_slice(src: []const u16, dst: []f32) {
    const n: usize = if (src.len < dst.len) src.len else dst.len;
    let i: usize = 0;
    while (i + 8 <= n) {
        let chunk: [8]u16 = undefined;
        chunk[0] = src[i + 0];
        chunk[1] = src[i + 1];
        chunk[2] = src[i + 2];
        chunk[3] = src[i + 3];
        chunk[4] = src[i + 4];
        chunk[5] = src[i + 5];
        chunk[6] = src[i + 6];
        chunk[7] = src[i + 7];
        const out: [8]f32 = f16x8_to_f32x8(chunk);
        dst[i + 0] = out[0];
        dst[i + 1] = out[1];
        dst[i + 2] = out[2];
        dst[i + 3] = out[3];
        dst[i + 4] = out[4];
        dst[i + 5] = out[5];
        dst[i + 6] = out[6];
        dst[i + 7] = out[7];
        i += 8;
    }
    if (i + 4 <= n) {
        let chunk4: [4]u16 = undefined;
        chunk4[0] = src[i + 0];
        chunk4[1] = src[i + 1];
        chunk4[2] = src[i + 2];
        chunk4[3] = src[i + 3];
        const out4: [4]f32 = f16x4_to_f32x4(chunk4);
        dst[i + 0] = out4[0];
        dst[i + 1] = out4[1];
        dst[i + 2] = out4[2];
        dst[i + 3] = out4[3];
        i += 4;
    }
    while (i < n) {
        dst[i] = f16_to_f32(src[i]);
        i += 1;
    }
}

/// Convert a slice of `f64` values into a slice of binary16 `u16` values using 8-wide chunking.
///
/// Mirrors `half::binary16::arch::f64_to_f16_slice`.
pub fn f64_to_f16_slice(src: []const f64, dst: []u16) {
    const n: usize = if (src.len < dst.len) src.len else dst.len;
    let i: usize = 0;
    while (i + 8 <= n) {
        let chunk: [8]f64 = undefined;
        chunk[0] = src[i + 0];
        chunk[1] = src[i + 1];
        chunk[2] = src[i + 2];
        chunk[3] = src[i + 3];
        chunk[4] = src[i + 4];
        chunk[5] = src[i + 5];
        chunk[6] = src[i + 6];
        chunk[7] = src[i + 7];
        const out: [8]u16 = f64x8_to_f16x8(chunk);
        dst[i + 0] = out[0];
        dst[i + 1] = out[1];
        dst[i + 2] = out[2];
        dst[i + 3] = out[3];
        dst[i + 4] = out[4];
        dst[i + 5] = out[5];
        dst[i + 6] = out[6];
        dst[i + 7] = out[7];
        i += 8;
    }
    if (i + 4 <= n) {
        let chunk4: [4]f64 = undefined;
        chunk4[0] = src[i + 0];
        chunk4[1] = src[i + 1];
        chunk4[2] = src[i + 2];
        chunk4[3] = src[i + 3];
        const out4: [4]u16 = f64x4_to_f16x4(chunk4);
        dst[i + 0] = out4[0];
        dst[i + 1] = out4[1];
        dst[i + 2] = out4[2];
        dst[i + 3] = out4[3];
        i += 4;
    }
    while (i < n) {
        dst[i] = f64_to_f16(src[i]);
        i += 1;
    }
}

/// Convert a slice of binary16 `u16` values into a slice of `f64` values using 8-wide chunking.
///
/// Mirrors `half::binary16::arch::f16_to_f64_slice`.
pub fn f16_to_f64_slice(src: []const u16, dst: []f64) {
    const n: usize = if (src.len < dst.len) src.len else dst.len;
    let i: usize = 0;
    while (i + 8 <= n) {
        let chunk: [8]u16 = undefined;
        chunk[0] = src[i + 0];
        chunk[1] = src[i + 1];
        chunk[2] = src[i + 2];
        chunk[3] = src[i + 3];
        chunk[4] = src[i + 4];
        chunk[5] = src[i + 5];
        chunk[6] = src[i + 6];
        chunk[7] = src[i + 7];
        const out: [8]f64 = f16x8_to_f64x8(chunk);
        dst[i + 0] = out[0];
        dst[i + 1] = out[1];
        dst[i + 2] = out[2];
        dst[i + 3] = out[3];
        dst[i + 4] = out[4];
        dst[i + 5] = out[5];
        dst[i + 6] = out[6];
        dst[i + 7] = out[7];
        i += 8;
    }
    if (i + 4 <= n) {
        let chunk4: [4]u16 = undefined;
        chunk4[0] = src[i + 0];
        chunk4[1] = src[i + 1];
        chunk4[2] = src[i + 2];
        chunk4[3] = src[i + 3];
        const out4: [4]f64 = f16x4_to_f64x4(chunk4);
        dst[i + 0] = out4[0];
        dst[i + 1] = out4[1];
        dst[i + 2] = out4[2];
        dst[i + 3] = out4[3];
        i += 4;
    }
    while (i < n) {
        dst[i] = f16_to_f64(src[i]);
        i += 1;
    }
}

// ============================================================================
// Migrated Rust `macro_rules! math_fn!` (#2) — Dispatched Arithmetic Kernels
// ============================================================================

/// Add two binary16 `u16` values via `f32` promotion (software fallback).
pub fn add_f16_fallback(a: u16, b: u16): u16 {
    return f32_to_f16(f16_to_f32(a) + f16_to_f32(b));
}

/// Subtract two binary16 `u16` values via `f32` promotion (software fallback).
pub fn subtract_f16_fallback(a: u16, b: u16): u16 {
    return f32_to_f16(f16_to_f32(a) - f16_to_f32(b));
}

/// Multiply two binary16 `u16` values via `f32` promotion (software fallback).
pub fn multiply_f16_fallback(a: u16, b: u16): u16 {
    return f32_to_f16(f16_to_f32(a) * f16_to_f32(b));
}

/// Divide two binary16 `u16` values via `f32` promotion (software fallback).
pub fn divide_f16_fallback(a: u16, b: u16): u16 {
    return f32_to_f16(f16_to_f32(a) / f16_to_f32(b));
}

/// Remainder of two binary16 `u16` values via `f32` promotion (software fallback).
pub fn remainder_f16_fallback(a: u16, b: u16): u16 {
    const fa: f32 = f16_to_f32(a);
    const fb: f32 = f16_to_f32(b);
    return f32_to_f16(@rem(fa, fb));
}

/// Sum a slice of binary16 `u16` bit patterns via `f32` accumulation (software fallback).
pub fn sum_f16_fallback(items: []const u16): u16 {
    let acc: f32 = 0.0;
    let i: usize = 0;
    while (i < items.len) {
        acc = acc + f16_to_f32(items[i]);
        i += 1;
    }
    return f32_to_f16(acc);
}

/// Product of a slice of binary16 `u16` bit patterns via `f32` accumulation (software fallback).
pub fn product_f16_fallback(items: []const u16): u16 {
    let acc: f32 = 1.0;
    let i: usize = 0;
    while (i < items.len) {
        acc = acc * f16_to_f32(items[i]);
        i += 1;
    }
    return f32_to_f16(acc);
}

/// Dispatched binary16 addition.
///
/// Ported from Rust `macro_rules! math_fn!` (`binary16/arch.rs`).
pub fn add_f16(a: u16, b: u16): u16 {
    return add_f16_fallback(a, b);
}

/// Dispatched binary16 subtraction.
///
/// Ported from Rust `macro_rules! math_fn!` (`binary16/arch.rs`).
pub fn subtract_f16(a: u16, b: u16): u16 {
    return subtract_f16_fallback(a, b);
}

/// Dispatched binary16 multiplication.
///
/// Ported from Rust `macro_rules! math_fn!` (`binary16/arch.rs`).
pub fn multiply_f16(a: u16, b: u16): u16 {
    return multiply_f16_fallback(a, b);
}

/// Dispatched binary16 division.
///
/// Ported from Rust `macro_rules! math_fn!` (`binary16/arch.rs`).
pub fn divide_f16(a: u16, b: u16): u16 {
    return divide_f16_fallback(a, b);
}

/// Dispatched binary16 remainder.
///
/// Ported from Rust `macro_rules! math_fn!` (`binary16/arch.rs`).
pub fn remainder_f16(a: u16, b: u16): u16 {
    return remainder_f16_fallback(a, b);
}

/// Dispatched binary16 slice summation.
///
/// Ported from Rust `macro_rules! math_fn!` (`binary16/arch.rs`).
pub fn sum_f16(items: []const u16): u16 {
    return sum_f16_fallback(items);
}

/// Dispatched binary16 slice product.
///
/// Ported from Rust `macro_rules! math_fn!` (`binary16/arch.rs`).
pub fn product_f16(items: []const u16): u16 {
    return product_f16_fallback(items);
}
