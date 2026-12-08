// DWA/DWAA/DWAB quantization matrices, quality presets, and half-float error-bound helpers.
// Ported from crates.io/exr@1.74.3 `src/compression/dwa/lossy_dct/quantization.rs` and `half_float_quantizer.rs`.

const std = @import("std");
import { F16, f16BitsToF32, f32ToF16Bits } from "../../math.cp";
import { QUANT_TABLE_Y, QUANT_TABLE_CBCR } from "./lossy_dct.cp";
import { ZIG_ZAG_TO_ROW_MAJOR } from "./dct.cp";

/// Named quality presets for OpenEXR `dwaCompressionLevel`.
pub enum DwaQualityPreset: u8 {
    /// Essentially lossless DCT (`level = 0.0`).
    near_lossless = 0,
    /// High visual fidelity (`level = 15.0`).
    high = 1,
    /// OpenEXR standard default (`level = 45.0`).
    standard = 2,
    /// Smaller file size (`level = 100.0`).
    compact = 3,
    /// Aggressive lossy compression (`level = 250.0`).
    aggressive = 4,

    /// Return the corresponding OpenEXR `dwaCompressionLevel` float value.
    pub fn compressionLevel(): f32 {
        return switch (_) {
            .near_lossless => 0.0,
            .high => 15.0,
            .standard => 45.0,
            .compact => 100.0,
            .aggressive => 250.0,
        };
    }
}

/// Precomputed zig-zag ordered error tolerances for one 8x8 DCT block (luminance and chroma).
pub struct DwaQuantTables {
    pub compression_level: f32,
    pub base_error: f32,
    pub y_tolerance: [64]f32,
    pub cbcr_tolerance: [64]f32,

    /// Build luminance and chroma zig-zag tolerance tables from `dwaCompressionLevel`.
    pub static fn fromLevel(compression_level: f32): DwaQuantTables {
        const clamped = if (!std.math.isFinite(compression_level) || compression_level < 0.0)
            @as(f32, 0.0)
        else
            compression_level;
        const base_err = clamped / 100000.0;

        let y_tol: [64]f32 = [0.0; 64];
        let c_tol: [64]f32 = [0.0; 64];

        // DC coefficient (index 0) is never quantized beyond half-float precision
        y_tol[0] = 0.0;
        c_tol[0] = 0.0;

        let i: usize = 1;
        while (i < 64) : (i += 1) {
            const rm = ZIG_ZAG_TO_ROW_MAJOR[i] as usize;
            y_tol[i] = base_err * QUANT_TABLE_Y[rm];
            c_tol[i] = base_err * QUANT_TABLE_CBCR[rm];
        }

        return DwaQuantTables {
            compression_level: clamped,
            base_error: base_err,
            y_tolerance: y_tol,
            cbcr_tolerance: c_tol,
        };
    }

    /// Return the luminance error tolerance for zig-zag coefficient `zz_index`.
    pub fn toleranceY(zz_index: usize): f32 {
        if (zz_index >= 64) return 0.0;
        return _.y_tolerance[zz_index];
    }

    /// Return the chroma error tolerance for zig-zag coefficient `zz_index`.
    pub fn toleranceCbCr(zz_index: usize): f32 {
        if (zz_index >= 64) return 0.0;
        return _.cbcr_tolerance[zz_index];
    }
}

/// Count trailing zero bits in a 16-bit half-float representation (higher = fewer significant bits).
pub fn trailingZeroBitsU16(bits: u16): u8 {
    if (bits == 0) return 16;
    return @ctz(bits) as u8;
}

/// Quantize a half-float coefficient `src` to the half-float bit pattern with the most
/// trailing zero bits whose decoded `f32` value lies within `abs(cand - src) <= tolerance`.
/// Uses OpenEXR's exact bit-pruning search across mantissa bits.
pub fn quantizeHalfExact(src: f32, tolerance: f32): u16 {
    if (!std.math.isFinite(src)) return 0;
    if (@abs(src) <= tolerance) return 0;

    const exact = f32ToF16Bits(src);
    if (tolerance <= 0.0) return exact;

    let best = exact;
    let best_zeros = trailingZeroBitsU16(exact);

    // Search both truncation and round-up candidates for each mask width 1..=10
    let shift: u4 = 1;
    while (shift <= 10) : (shift += 1) {
        const step: u16 = (@as(u16, 1) << shift);
        const mask: u16 = ~(step - 1);

        const lo_cand = exact & mask;
        const lo_err = @abs(f16BitsToF32(lo_cand) - src);
        if (lo_err <= tolerance) {
            const z = trailingZeroBitsU16(lo_cand);
            if (z > best_zeros) {
                best = lo_cand;
                best_zeros = z;
            }
        }

        const hi_sum = @addWithOverflow(lo_cand, step);
        if (hi_sum[1] == 0 && (hi_sum[0] & 0x7C00) != 0x7C00) {
            const hi_cand = hi_sum[0];
            const hi_err = @abs(f16BitsToF32(hi_cand) - src);
            if (hi_err <= tolerance) {
                const z = trailingZeroBitsU16(hi_cand);
                if (z > best_zeros) {
                    best = hi_cand;
                    best_zeros = z;
                }
            }
        }
    }

    return best;
}

/// Compute the maximum quantization error introduced across a 64-element zig-zag DCT block.
pub fn measureBlockQuantizationError(
    zig_zag_f32: [64]f32,
    quantized_u16: [64]u16,
): f32 {
    let max_err: f32 = 0.0;
    let i: usize = 0;
    while (i < 64) : (i += 1) {
        const err = @abs(zig_zag_f32[i] - f16BitsToF32(quantized_u16[i]));
        if (err > max_err) max_err = err;
    }
    return max_err;
}

/// Count how many AC coefficients in a quantized 64-element block are non-zero.
pub fn countNonZeroAc(quantized_u16: [64]u16): usize {
    let count: usize = 0;
    let i: usize = 1;
    while (i < 64) : (i += 1) {
        if (quantized_u16[i] != 0) count += 1;
    }
    return count;
}
