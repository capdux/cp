// DWA perceptual transfer curves, half-float quantization, and AC/DC RLE coding.
// Ported from crates.io/exr@1.74.3 `src/compression/dwa/lossy_dct/`.

const std = @import("std");
import { ExrError } from "../../error.cp";
import { F16, f16BitsToF32, f32ToF16Bits } from "../../math.cp";

const LN_9_02501329156: f32 = 2.2; // ln(exp(2.2)) == 2.2

/// Convert a linear half-float value to DWA's perceptual nonlinear domain prior to 8x8 DCT.
pub fn dwaToNonlinear(x: F16): F16 {
    const value = x.toF32();
    if (!std.math.isFinite(value)) return F16.ZERO;

    const sign: f32 = if (value < 0.0) -1.0 else 1.0;
    const abs_v: f32 = @abs(value);

    const nonlinear: f32 = if (abs_v <= 1.0)
        std.math.pow(f32, abs_v, 1.0 / 2.2)
    else
        1.0 + @log(abs_v) / LN_9_02501329156;

    return F16.fromF32(sign * nonlinear);
}

/// Convert a DWA perceptual nonlinear half-float value back to linear domain after inverse DCT.
pub fn dwaToLinear(x: F16): F16 {
    const value = x.toF32();
    if (!std.math.isFinite(value)) return F16.ZERO;

    const sign: f32 = if (value < 0.0) -1.0 else 1.0;
    const abs_v: f32 = @abs(value);

    const linear: f32 = if (abs_v <= 1.0)
        std.math.pow(f32, abs_v, 2.2)
    else
        @exp(LN_9_02501329156 * (abs_v - 1.0));

    return F16.fromF32(sign * linear);
}

/// Standard OpenEXR DWA luminance JPEG-style quantization weights (row-major 8x8).
pub const QUANT_TABLE_Y: [64]f32 = [
    16.0, 11.0, 10.0, 16.0,  24.0,  40.0,  51.0,  61.0,
    12.0, 12.0, 14.0, 19.0,  26.0,  58.0,  60.0,  55.0,
    14.0, 13.0, 16.0, 24.0,  40.0,  57.0,  69.0,  56.0,
    14.0, 17.0, 22.0, 29.0,  51.0,  87.0,  80.0,  62.0,
    18.0, 22.0, 37.0, 56.0,  68.0, 109.0, 103.0,  77.0,
    24.0, 35.0, 55.0, 64.0,  81.0, 104.0, 113.0,  92.0,
    49.0, 64.0, 78.0, 87.0, 103.0, 121.0, 120.0, 101.0,
    72.0, 92.0, 95.0, 98.0, 112.0, 100.0, 103.0,  99.0,
];

/// Standard OpenEXR DWA chroma quantization weights (row-major 8x8).
pub const QUANT_TABLE_CBCR: [64]f32 = [
    17.0, 18.0, 24.0, 47.0, 99.0, 99.0, 99.0, 99.0,
    18.0, 21.0, 26.0, 66.0, 99.0, 99.0, 99.0, 99.0,
    24.0, 26.0, 56.0, 99.0, 99.0, 99.0, 99.0, 99.0,
    47.0, 66.0, 99.0, 99.0, 99.0, 99.0, 99.0, 99.0,
    99.0, 99.0, 99.0, 99.0, 99.0, 99.0, 99.0, 99.0,
    99.0, 99.0, 99.0, 99.0, 99.0, 99.0, 99.0, 99.0,
    99.0, 99.0, 99.0, 99.0, 99.0, 99.0, 99.0, 99.0,
    99.0, 99.0, 99.0, 99.0, 99.0, 99.0, 99.0, 99.0,
];

/// Quantize a single half-float DCT AC coefficient within error tolerance `tolerance`
/// by zeroing low-order mantissa bits to maximize Huffman compressibility.
pub fn quantizeHalf(src: f32, tolerance: f32): u16 {
    if (!std.math.isFinite(src)) return 0;
    if (@abs(src) <= tolerance) return 0;

    const base_bits = f32ToF16Bits(src);
    if (tolerance <= 0.0) return base_bits;

    // Try clearing progressively more mantissa bits (from 1 to 10) while staying within `tolerance`
    let best_bits = base_bits;
    let shift: u4 = 1;
    while (shift <= 10) : (shift += 1) {
        const mask: u16 = ~((@as(u16, 1) << shift) - 1);
        const cand = base_bits & mask;
        const cand_f = f16BitsToF32(cand);
        if (@abs(cand_f - src) <= tolerance) {
            best_bits = cand;
        } else {
            break;
        }
    }
    return best_bits;
}

/// DWA AC run-length marker for a run of `n` zeros (`0xFF00 | n`, where `1 <= n <= 63`).
pub const AC_ZERO_RUN_MARKER: u16 = 0xFF00;
/// DWA AC end-of-block marker (remaining AC coefficients in the 8x8 block are zero).
pub const AC_END_OF_BLOCK: u16 = 0xFF00;

/// RLE-encode the 63 zig-zag AC coefficients of an 8x8 block into `ac_out`.
pub fn encodeAcBlock(
    allocator: std.mem.Allocator,
    zig_zag_ac: []const u16, // length 63
    ac_out: *std.ArrayListUnmanaged(u16),
): void ! ExrError {
    // Find last non-zero AC coefficient
    let last_nz: usize = 63;
    while (last_nz > 0 && zig_zag_ac[last_nz - 1] == 0) {
        last_nz -= 1;
    }

    let i: usize = 0;
    while (i < last_nz) {
        if (zig_zag_ac[i] == 0) {
            let run: usize = 1;
            while (i + run < last_nz && zig_zag_ac[i + run] == 0 && run < 63) {
                run += 1;
            }
            if (run >= 2) {
                ac_out.append(allocator, AC_ZERO_RUN_MARKER | (run as u16)) catch return ExrError.OutOfMemory;
                i += run;
            } else {
                ac_out.append(allocator, 0) catch return ExrError.OutOfMemory;
                i += 1;
            }
        } else {
            ac_out.append(allocator, zig_zag_ac[i]) catch return ExrError.OutOfMemory;
            i += 1;
        }
    }

    if (last_nz < 63) {
        ac_out.append(allocator, AC_END_OF_BLOCK) catch return ExrError.OutOfMemory;
    }
}

/// RLE-decode 63 zig-zag AC coefficients for one 8x8 block from `ac_in[cursor..]`.
pub fn decodeAcBlock(
    ac_in: []const u16,
    cursor: *usize,
    out_ac: *[63]u16,
): void ! ExrError {
    @memset(out_ac, 0);
    let idx: usize = 0;
    while (idx < 63) {
        if (cursor.* >= ac_in.len) return ExrError.InvalidDwaData;
        const sym = ac_in[cursor.*];
        cursor.* += 1;

        if ((sym & 0xFF00) == AC_ZERO_RUN_MARKER) {
            const run = (sym & 0x00FF) as usize;
            if (run == 0) {
                // End-of-block: remaining coefficients are zero
                break;
            }
            if (idx + run > 63) return ExrError.InvalidDwaData;
            idx += run;
        } else {
            out_ac[idx] = sym;
            idx += 1;
        }
    }
}

/// Convert DC coefficients into delta-encoded 16-bit values for zlib compression.
pub fn encodeDcDeltas(dc_values: []u16) {
    if (dc_values.len < 2) return;
    let i: usize = dc_values.len - 1;
    while (i > 0) : (i -= 1) {
        dc_values[i] = dc_values[i] -% dc_values[i - 1];
    }
}

/// Reconstruct DC coefficients from delta-encoded 16-bit values.
pub fn decodeDcDeltas(dc_values: []u16) {
    if (dc_values.len < 2) return;
    let i: usize = 1;
    while (i < dc_values.len) : (i += 1) {
        dc_values[i] = dc_values[i] +% dc_values[i - 1];
    }
}
