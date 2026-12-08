// 8x8 Forward and Inverse 2D Discrete Cosine Transform (DCT) and zig-zag ordering for OpenEXR DWA.
// Ported from crates.io/exr@1.74.3 `src/compression/dwa/discrete_cosine_transform/mod.rs`.

const std = @import("std");

// Precomputed cosine factors for 8-point orthonormal DCT-II / DCT-III
const C1: f32 = 0.9807852804032304; // cos(1 * pi / 16)
const C2: f32 = 0.9238795325112867; // cos(2 * pi / 16)
const C3: f32 = 0.8314696123025452; // cos(3 * pi / 16)
const C4: f32 = 0.7071067811865476; // cos(4 * pi / 16) = 1 / sqrt(2)
const C5: f32 = 0.5555702330196022; // cos(5 * pi / 16)
const C6: f32 = 0.3826834323650898; // cos(6 * pi / 16)
const C7: f32 = 0.1950903220161283; // cos(7 * pi / 16)

/// Standard 8x8 JPEG / OpenEXR zig-zag scan order mapping linear zig-zag index `0..64` -> row-major `(y * 8 + x)`.
pub const ZIG_ZAG_TO_ROW_MAJOR: [64]u8 = [
    0,  1,  8, 16,  9,  2,  3, 10,
    17, 24, 32, 25, 18, 11,  4,  5,
    12, 19, 26, 33, 40, 48, 41, 34,
    27, 20, 13,  6,  7, 14, 21, 28,
    35, 42, 49, 56, 57, 50, 43, 36,
    29, 22, 15, 23, 30, 37, 44, 51,
    58, 59, 52, 45, 38, 31, 39, 46,
    53, 60, 61, 54, 47, 55, 62, 63,
];

/// Inverse zig-zag table mapping row-major `(y * 8 + x)` -> zig-zag index `0..64`.
pub const ROW_MAJOR_TO_ZIG_ZAG: [64]u8 = [
    0,  1,  5,  6, 14, 15, 27, 28,
    2,  4,  7, 13, 16, 26, 29, 42,
    3,  8, 12, 17, 25, 30, 41, 43,
    9, 11, 18, 24, 31, 40, 44, 53,
    10, 19, 23, 32, 39, 45, 52, 54,
    20, 22, 33, 38, 46, 51, 55, 60,
    21, 34, 37, 47, 50, 56, 59, 61,
    35, 36, 48, 49, 57, 58, 62, 63,
];

/// 1D forward 8-point orthonormal DCT-II (Arai/Loeffler butterfly).
fn dct1DForward(x: [8]f32): [8]f32 {
    const s07 = x[0] + x[7];
    const d07 = x[0] - x[7];
    const s16 = x[1] + x[6];
    const d16 = x[1] - x[6];
    const s25 = x[2] + x[5];
    const d25 = x[2] - x[5];
    const s34 = x[3] + x[4];
    const d34 = x[3] - x[4];

    // Even part
    const e0 = s07 + s34;
    const e3 = s07 - s34;
    const e1 = s16 + s25;
    const e2 = s16 - s25;

    const y0 = 0.5 * C4 * (e0 + e1);
    const y4 = 0.5 * C4 * (e0 - e1);
    const y2 = 0.5 * (C2 * e3 + C6 * e2);
    const y6 = 0.5 * (C6 * e3 - C2 * e2);

    // Odd part
    const y1 = 0.5 * (C1 * d07 + C3 * d16 + C5 * d25 + C7 * d34);
    const y3 = 0.5 * (C3 * d07 - C7 * d16 - C1 * d25 - C5 * d34);
    const y5 = 0.5 * (C5 * d07 - C1 * d16 + C7 * d25 + C3 * d34);
    const y7 = 0.5 * (C7 * d07 - C5 * d16 + C3 * d25 - C1 * d34);

    return [y0, y1, y2, y3, y4, y5, y6, y7];
}

/// 1D inverse 8-point orthonormal DCT-III.
fn dct1DInverse(y: [8]f32): [8]f32 {
    // Even part
    const a0 = 0.5 * C4 * (y[0] + y[4]);
    const a1 = 0.5 * C4 * (y[0] - y[4]);
    const b0 = 0.5 * (C2 * y[2] + C6 * y[6]);
    const b1 = 0.5 * (C6 * y[2] - C2 * y[6]);

    const e0 = a0 + b0;
    const e1 = a1 + b1;
    const e2 = a1 - b1;
    const e3 = a0 - b0;

    // Odd part
    const o0 = 0.5 * (C1 * y[1] + C3 * y[3] + C5 * y[5] + C7 * y[7]);
    const o1 = 0.5 * (C3 * y[1] - C7 * y[3] - C1 * y[5] - C5 * y[7]);
    const o2 = 0.5 * (C5 * y[1] - C1 * y[3] + C7 * y[5] + C3 * y[7]);
    const o3 = 0.5 * (C7 * y[1] - C5 * y[3] + C3 * y[5] - C1 * y[7]);

    return [
        e0 + o0,
        e1 + o1,
        e2 + o2,
        e3 + o3,
        e3 - o3,
        e2 - o2,
        e1 - o1,
        e0 - o0,
    ];
}

/// Forward 8x8 2D orthonormal DCT in place over a 64-element row-major block.
pub fn forward8x8(block: *[64]f32) {
    // Pass 1: transform rows
    let r: usize = 0;
    while (r < 8) : (r += 1) {
        const base = r * 8;
        const row: [8]f32 = [
            block[base + 0], block[base + 1], block[base + 2], block[base + 3],
            block[base + 4], block[base + 5], block[base + 6], block[base + 7],
        ];
        const t = dct1DForward(row);
        let c: usize = 0;
        while (c < 8) : (c += 1) {
            block[base + c] = t[c];
        }
    }

    // Pass 2: transform columns
    let c: usize = 0;
    while (c < 8) : (c += 1) {
        const col: [8]f32 = [
            block[0 * 8 + c], block[1 * 8 + c], block[2 * 8 + c], block[3 * 8 + c],
            block[4 * 8 + c], block[5 * 8 + c], block[6 * 8 + c], block[7 * 8 + c],
        ];
        const t = dct1DForward(col);
        let r2: usize = 0;
        while (r2 < 8) : (r2 += 1) {
            block[r2 * 8 + c] = t[r2];
        }
    }
}

/// Inverse 8x8 2D orthonormal DCT in place over a 64-element row-major block.
pub fn inverse8x8(block: *[64]f32) {
    // Pass 1: inverse transform columns
    let c: usize = 0;
    while (c < 8) : (c += 1) {
        const col: [8]f32 = [
            block[0 * 8 + c], block[1 * 8 + c], block[2 * 8 + c], block[3 * 8 + c],
            block[4 * 8 + c], block[5 * 8 + c], block[6 * 8 + c], block[7 * 8 + c],
        ];
        const t = dct1DInverse(col);
        let r: usize = 0;
        while (r < 8) : (r += 1) {
            block[r * 8 + c] = t[r];
        }
    }

    // Pass 2: inverse transform rows
    let r: usize = 0;
    while (r < 8) : (r += 1) {
        const base = r * 8;
        const row: [8]f32 = [
            block[base + 0], block[base + 1], block[base + 2], block[base + 3],
            block[base + 4], block[base + 5], block[base + 6], block[base + 7],
        ];
        const t = dct1DInverse(row);
        let c2: usize = 0;
        while (c2 < 8) : (c2 += 1) {
            block[base + c2] = t[c2];
        }
    }
}

/// Reorder an 8x8 row-major DCT block into zig-zag scan order.
pub fn toZigZag(src: [64]f32): [64]f32 {
    let dst: [64]f32 = [0.0; 64];
    let i: usize = 0;
    while (i < 64) : (i += 1) {
        dst[i] = src[ZIG_ZAG_TO_ROW_MAJOR[i] as usize];
    }
    return dst;
}

/// Reorder a zig-zag scanned 64-element array back into an 8x8 row-major DCT block.
pub fn fromZigZag(src: [64]f32): [64]f32 {
    let dst: [64]f32 = [0.0; 64];
    let i: usize = 0;
    while (i < 64) : (i += 1) {
        dst[ZIG_ZAG_TO_ROW_MAJOR[i] as usize] = src[i];
    }
    return dst;
}
