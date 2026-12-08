// B44 / B44A exponential and logarithmic linear-quantization lookup tables.
// Ported from OpenEXR `b44ExpLogTable.cpp` and crates.io/exr@1.74.3 `src/compression/b44/table.rs`.

const std = @import("std");
import { F16, f16BitsToF32, f32ToF16Bits } from "../../math.cp";

/// Convert a single half-float bit pattern from linear to OpenEXR B44 log-encoded space.
/// Matches `ImfB44Compressor` `logTable[i]`:
/// For positive finite `h`, `f = 8.0 * ln(h)` rounded to half-float; non-positive / NaN / Inf -> `0`.
pub fn b44LogHalf(bits: u16): u16 {
    if ((bits & 0x7C00) == 0x7C00) return 0; // Inf / NaN
    if ((bits & 0x8000) != 0) return 0; // Negative
    if (bits == 0) return 0; // Zero

    const f: f64 = f16BitsToF32(bits) as f64;
    if (f <= 0.0) return 0;
    const logged: f64 = 8.0 * @log(f);
    return f32ToF16Bits(logged as f32);
}

/// Convert a single half-float bit pattern from OpenEXR B44 log-encoded space back to linear.
/// Matches `ImfB44Compressor` `expTable[i]`:
/// For finite `h`, `f = exp(h / 8.0)` clamped to half-float max; NaN/Inf -> `0`.
pub fn b44ExpHalf(bits: u16): u16 {
    if ((bits & 0x7C00) == 0x7C00) return 0; // Inf / NaN
    const f: f64 = f16BitsToF32(bits) as f64;
    const scaled: f64 = f / 8.0;
    // Half max is 65504 -> ln(65504) ≈ 11.089866
    if (scaled > 11.089866) return F16.MAX.bits;
    if (scaled < -17.0) return 0;
    const val: f64 = @exp(scaled);
    return f32ToF16Bits(val as f32);
}

/// Convert a 4x4 block of half-float bits from linear space into B44 log space in place.
pub fn convertToLog(block: *[16]u16) {
    let i: usize = 0;
    while (i < 16) : (i += 1) {
        block[i] = b44LogHalf(block[i]);
    }
}

/// Convert a 4x4 block of half-float bits from B44 log space back to linear space in place.
pub fn convertFromLog(block: *[16]u16) {
    let i: usize = 0;
    while (i < 16) : (i += 1) {
        block[i] = b44ExpHalf(block[i]);
    }
}
