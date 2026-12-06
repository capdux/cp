// UUID formatting implementations (fallback + SIMD swizzle paths).
// Ported 1:1 from `uuid-simd@0.8.0/src/format.rs`.

import {
    AsciiCase,
    LOWER_CHARSET,
    UPPER_CHARSET,
    V128,
    V256,
    encodeBytes16,
    u8x16x2Swizzle,
    v256Or,
    i16x8GetLane7,
    i32x4GetLane3,
} from "./spec.cp";

/// SWIZZLE table for expanding 32 hex bytes into a 36-byte hyphenated UUID.
/// Exact byte-for-byte port of `SWIZZLE` in `uuid-simd@0.8.0/src/format.rs`.
pub const FORMAT_HYPHENATED_SWIZZLE: [32]u8 = [
    0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07,
    0x80, 0x08, 0x09, 0x0a, 0x0b, 0x80, 0x0c, 0x0d,
    0x80, 0x80, 0x80, 0x00, 0x01, 0x02, 0x03, 0x80,
    0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0a, 0x0b,
];

/// DASH mask OR'd after swizzling to insert `-` (`0x2D`) at positions 8, 13, 18, 23.
/// Exact byte-for-byte port of `DASH` in `uuid-simd@0.8.0/src/format.rs`.
pub const FORMAT_HYPHENATED_DASH: [32]u8 = [
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x2d, 0x00, 0x00, 0x00, 0x00, 0x2d, 0x00, 0x00,
    0x00, 0x00, 0x2d, 0x00, 0x00, 0x00, 0x00, 0x2d,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
];

fn lookupHexChar(nibble: u8, case: AsciiCase): u8 {
    const idx = @as(usize, @intCast(nibble & 0x0f));
    if (case == AsciiCase.Lower) {
        return LOWER_CHARSET[idx];
    }
    return UPPER_CHARSET[idx];
}

/// Scalar fallback for formatting a 16-byte UUID into 32 simple hex bytes (`format_simple_fallback`).
pub fn formatSimpleFallback(src: [16]u8, case: AsciiCase): [32]u8 {
    let dst: [32]u8 = [
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    ];
    let i: usize = 0;
    while (i < 16) {
        const x = src[i];
        dst[i * 2] = lookupHexChar(x >> 4, case);
        dst[i * 2 + 1] = lookupHexChar(x & 0x0f, case);
        i += 1;
    }
    return dst;
}

/// Scalar fallback for formatting a 16-byte UUID into 36 hyphenated hex bytes (`format_hyphenated_fallback`).
pub fn formatHyphenatedFallback(src: [16]u8, case: AsciiCase): [36]u8 {
    let dst: [36]u8 = [
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    ];
    const starts: [5]usize = [0, 9, 14, 19, 24];
    const ends: [5]usize = [8, 13, 18, 23, 36];

    let g: usize = 0;
    let i: usize = 0;
    while (g < 5) {
        const start = starts[g];
        const end = ends[g];
        let j: usize = start;
        while (j < end) {
            const x = src[i];
            i += 1;
            dst[j] = lookupHexChar(x >> 4, case);
            dst[j + 1] = lookupHexChar(x & 0x0f, case);
            j += 2;
        }
        if (g < 4) {
            dst[end] = '-';
        }
        g += 1;
    }
    return dst;
}

/// SIMD-vectorized path for formatting a 16-byte UUID into 32 simple hex bytes (`format_simple_simd`).
pub fn formatSimpleSimd(src: [16]u8, case: AsciiCase): [32]u8 {
    const x = V128.fromBytes(src);
    const y = encodeBytes16(x, case);
    return y.lanes;
}

/// SIMD-vectorized path for formatting a 16-byte UUID into 36 hyphenated hex bytes (`format_hyphenated_simd`).
pub fn formatHyphenatedSimd(src: [16]u8, case: AsciiCase): [36]u8 {
    const a = encodeBytes16(V128.fromBytes(src), case);
    const a1 = u8x16x2Swizzle(a, FORMAT_HYPHENATED_SWIZZLE);
    const dash = V256.fromBytes(FORMAT_HYPHENATED_DASH);
    const a2 = v256Or(a1, dash);

    let dst: [36]u8 = [
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    ];
    let i: usize = 0;
    while (i < 32) {
        dst[i] = a2.lanes[i];
        i += 1;
    }

    const bytes_14_15 = i16x8GetLane7(a.lo128());
    const bytes_28_31 = i32x4GetLane3(a.hi128());
    dst[16] = @as(u8, @intCast(bytes_14_15 & 0xff));
    dst[17] = @as(u8, @intCast((bytes_14_15 >> 8) & 0xff));
    dst[32] = @as(u8, @intCast(bytes_28_31 & 0xff));
    dst[33] = @as(u8, @intCast((bytes_28_31 >> 8) & 0xff));
    dst[34] = @as(u8, @intCast((bytes_28_31 >> 16) & 0xff));
    dst[35] = @as(u8, @intCast((bytes_28_31 >> 24) & 0xff));

    return dst;
}
