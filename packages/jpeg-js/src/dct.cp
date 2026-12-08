// 2D Forward/Inverse Discrete Cosine Transform (FDCT / IDCT) and YCbCr/RGB color conversion.
const std = @import("std");
import { ZIGZAG, clampF32ToU8 } from "./tables.cp";

const PI: f64 = 3.14159265358979323846;

/// Precomputed 8x8 DCT cosine matrix C[u][x] = alpha(u) * cos((2*x + 1) * u * pi / 16)
fn buildCosTable(): [8][8]f32 {
    let tbl: [8][8]f32 = undefined;
    for (u of 0..8) {
        const alpha: f64 = if (u == 0) (1.0 / @sqrt(2.0)) else 1.0;
        for (x of 0..8) {
            const angle = (@as(f64, @floatFromInt(2 * x + 1)) * @as(f64, @floatFromInt(u)) * PI) / 16.0;
            tbl[u][x] = @floatCast(0.5 * alpha * @cos(angle));
        }
    }
    return tbl;
}

/// Forward 2D 8x8 DCT using separable 1D transforms (row pass then column pass).
/// Input `block` contains level-shifted samples in [-128.0, 127.0].
pub fn fdct8x8(block: *const [64]f32): [64]f32 {
    const cos_tbl = buildCosTable();
    let tmp: [64]f32 = undefined;
    let out: [64]f32 = undefined;

    // 1D DCT on rows
    for (row of 0..8) {
        const row_off: usize = @as(usize, @intCast(row)) * 8;
        for (u of 0..8) {
            let sum: f32 = 0.0;
            for (x of 0..8) {
                sum += block[row_off + @as(usize, @intCast(x))] * cos_tbl[u][x];
            }
            tmp[row_off + @as(usize, @intCast(u))] = sum;
        }
    }

    // 1D DCT on columns
    for (col of 0..8) {
        const c: usize = @intCast(col);
        for (v of 0..8) {
            let sum: f32 = 0.0;
            for (y of 0..8) {
                sum += tmp[@as(usize, @intCast(y)) * 8 + c] * cos_tbl[v][y];
            }
            out[@as(usize, @intCast(v)) * 8 + c] = sum;
        }
    }
    return out;
}

/// Inverse 2D 8x8 DCT using separable 1D transforms, returning clamped uint8 pixels in [0, 255].
pub fn idct8x8(coeffs: *const [64]f32): [64]u8 {
    const cos_tbl = buildCosTable();
    let tmp: [64]f32 = undefined;
    let out: [64]u8 = undefined;

    // 1D IDCT on rows
    for (row of 0..8) {
        const row_off: usize = @as(usize, @intCast(row)) * 8;
        for (x of 0..8) {
            let sum: f32 = 0.0;
            for (u of 0..8) {
                sum += coeffs[row_off + @as(usize, @intCast(u))] * cos_tbl[u][x];
            }
            tmp[row_off + @as(usize, @intCast(x))] = sum;
        }
    }

    // 1D IDCT on columns + level shift (+128) + clamp to [0, 255]
    for (col of 0..8) {
        const c: usize = @intCast(col);
        for (y of 0..8) {
            let sum: f32 = 0.0;
            for (v of 0..8) {
                sum += tmp[@as(usize, @intCast(v)) * 8 + c] * cos_tbl[v][y];
            }
            out[@as(usize, @intCast(y)) * 8 + c] = clampF32ToU8(sum + 128.0);
        }
    }
    return out;
}

/// Quantize a natural-order DCT block using `quant` (natural order) and reorder into zigzag order.
pub fn quantizeZigzag(dct: *const [64]f32, quant: *const [64]u8): [64]i32 {
    let zz: [64]i32 = undefined;
    for (k of 0..64) {
        const nat: usize = ZIGZAG[k];
        const q: f32 = @floatFromInt(quant[nat]);
        const val = dct[nat] / q;
        zz[k] = if (val >= 0.0) @intFromFloat(val + 0.5) else @intFromFloat(val - 0.5);
    }
    return zz;
}

/// Dequantize a zigzag-ordered coefficient block using `quant_zz` (zigzag order) into natural 8x8 order.
pub fn dequantizeNatural(zz_coeffs: *const [64]i32, quant_zz: *const [64]u16): [64]f32 {
    let nat: [64]f32 = undefined;
    for (k of 0..64) {
        const pos: usize = ZIGZAG[k];
        const q: f32 = @floatFromInt(quant_zz[k]);
        nat[pos] = @as(f32, @floatFromInt(zz_coeffs[k])) * q;
    }
    return nat;
}

pub struct YCbCrPixel {
    y: f32,
    cb: f32,
    cr: f32,
}

pub struct RgbPixel {
    r: u8,
    g: u8,
    b: u8,
}

/// Convert RGB (0..255) to level-shifted YCbCr ([-128..127]) per ITU-R BT.601 JFIF spec.
pub fn rgbToYCbCr(r_u8: u8, g_u8: u8, b_u8: u8): YCbCrPixel {
    const r: f32 = @floatFromInt(r_u8);
    const g: f32 = @floatFromInt(g_u8);
    const b: f32 = @floatFromInt(b_u8);
    return YCbCrPixel{
        .y = (0.299 * r + 0.587 * g + 0.114 * b) - 128.0,
        .cb = -0.168736 * r - 0.331264 * g + 0.5 * b,
        .cr = 0.5 * r - 0.418688 * g - 0.081312 * b,
    };
}

/// Convert YCbCr (0..255) to RGB (0..255) per ITU-R BT.601 JFIF spec.
pub fn ycbcrToRgb(y_u8: u8, cb_u8: u8, cr_u8: u8): RgbPixel {
    const y: f32 = @floatFromInt(y_u8);
    const cb: f32 = @as(f32, @floatFromInt(cb_u8)) - 128.0;
    const cr: f32 = @as(f32, @floatFromInt(cr_u8)) - 128.0;
    return RgbPixel{
        .r = clampF32ToU8(y + 1.402 * cr),
        .g = clampF32ToU8(y - 0.344136 * cb - 0.714136 * cr),
        .b = clampF32ToU8(y + 1.772 * cb),
    };
}

/// Convert CMYK (0..255, Adobe inverted) to RGB (0..255).
pub fn cmykToRgb(c_u8: u8, m_u8: u8, y_u8: u8, k_u8: u8): RgbPixel {
    const c: f32 = @floatFromInt(c_u8);
    const m: f32 = @floatFromInt(m_u8);
    const y: f32 = @floatFromInt(y_u8);
    const k: f32 = @floatFromInt(k_u8);
    return RgbPixel{
        .r = clampF32ToU8((c * k) / 255.0),
        .g = clampF32ToU8((m * k) / 255.0),
        .b = clampF32ToU8((y * k) / 255.0),
    };
}
