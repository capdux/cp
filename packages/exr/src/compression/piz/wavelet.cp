// 2D Haar wavelet transform for OpenEXR PIZ lossless compression (14-bit and 16-bit modes).
// Ported from crates.io/exr@1.74.3 `src/compression/piz/wavelet.rs` (OpenEXR `ImfWav.cpp`).

const std = @import("std");
import { ExrError } from "../../error.cp";
import { Vec2Usize, minUsize } from "../../math.cp";

const BIT_COUNT: i32 = 16;
const OFFSET: i32 = 1 << (BIT_COUNT - 1);
const MOD_MASK: i32 = (1 << BIT_COUNT) - 1;

/// Pair of 16-bit wavelet coefficients `(low, high)`.
pub struct WaveletPair {
    pub a: u16,
    pub b: u16,
}

/// Returns `true` if `value < (1 << 14)`, enabling the faster 14-bit wavelet lifting path.
pub fn is14Bit(value: u16): bool {
    return value < (1 << 14);
}

/// Forward 14-bit Haar wavelet lifting step (for values `< 16384`).
pub fn encode14Bit(a_in: u16, b_in: u16): WaveletPair {
    const a: i32 = (@as(i16, @bitCast(a_in))) as i32;
    const b: i32 = (@as(i16, @bitCast(b_in))) as i32;
    const m: i32 = (a + b) >> 1;
    const d: i32 = a - b;
    const m16: i16 = @truncate(m);
    const d16: i16 = @truncate(d);
    return WaveletPair {
        a: @bitCast(m16),
        b: @bitCast(d16),
    };
}

/// Inverse 14-bit Haar wavelet lifting step.
pub fn decode14Bit(l_in: u16, h_in: u16): WaveletPair {
    const l: i32 = (@as(i16, @bitCast(l_in))) as i32;
    const hi: i32 = (@as(i16, @bitCast(h_in))) as i32;
    const ai: i32 = l + (hi & 1) + (hi >> 1);
    const a16: i16 = @truncate(ai);
    const b16: i16 = @truncate(ai - hi);
    return WaveletPair {
        a: @bitCast(a16),
        b: @bitCast(b16),
    };
}

/// Forward 16-bit modular Haar wavelet lifting step (for full-range 16-bit values).
pub fn encode16Bit(a_in: u16, b_in: u16): WaveletPair {
    const a: i32 = a_in as i32;
    const b: i32 = b_in as i32;
    const a_offset: i32 = (a + OFFSET) & MOD_MASK;
    let m: i32 = (a_offset + b) >> 1;
    let d: i32 = a_offset - b;
    if (d < 0) {
        m = (m + OFFSET) & MOD_MASK;
    }
    d = d & MOD_MASK;
    return WaveletPair {
        a: m as u16,
        b: d as u16,
    };
}

/// Inverse 16-bit modular Haar wavelet lifting step.
pub fn decode16Bit(l_in: u16, h_in: u16): WaveletPair {
    const m: i32 = l_in as i32;
    const d: i32 = h_in as i32;
    const b: i32 = (m - (d >> 1)) & MOD_MASK;
    const a: i32 = (d + b - OFFSET) & MOD_MASK;
    return WaveletPair {
        a: a as u16,
        b: b as u16,
    };
}

fn encodePair(a: u16, b: u16, use_14bit: bool): WaveletPair {
    if (use_14bit) return encode14Bit(a, b);
    return encode16Bit(a, b);
}

fn decodePair(l: u16, h: u16, use_14bit: bool): WaveletPair {
    if (use_14bit) return decode14Bit(l, h);
    return decode16Bit(l, h);
}

/// Forward 2D Haar wavelet transform in place over `buffer`.
/// `count` is `(width, height)` in samples; `stride` is `(x_stride, y_stride)` in `u16` elements.
pub fn encode(
    buffer: []u16,
    count: Vec2Usize,
    stride: Vec2Usize,
    max_value: u16,
): void ! ExrError {
    return encode14Or16Bit(buffer, count, stride, is14Bit(max_value));
}

/// Forward 2D Haar wavelet transform selecting 14-bit or 16-bit lifting explicitly.
pub fn encode14Or16Bit(
    buffer: []u16,
    count: Vec2Usize,
    stride: Vec2Usize,
    use_14bit: bool,
): void ! ExrError {
    const count_x = count.x;
    const count_y = count.y;
    const offset_x = stride.x;
    const offset_y = stride.y;
    const min_count = minUsize(count_x, count_y);

    let p: usize = 1;
    let p2: usize = 2;

    while (p2 <= min_count) {
        let pos_y: usize = 0;
        const end_y = offset_y * (count_y - p2);
        const offset1_x = offset_x * p;
        const offset1_y = offset_y * p;
        const offset2_x = offset_x * p2;
        const offset2_y = offset_y * p2;

        while (pos_y <= end_y) {
            let pos_x = pos_y;
            const end_x = pos_x + offset_x * (count_x - p2);

            while (pos_x <= end_x) {
                const pos_right = pos_x + offset1_x;
                const pos_top = pos_x + offset1_y;
                const pos_top_right = pos_top + offset1_x;
                if (pos_top_right >= buffer.len) return ExrError.CompressionFailed;

                const row0 = encodePair(buffer[pos_x], buffer[pos_right], use_14bit);
                const row1 = encodePair(buffer[pos_top], buffer[pos_top_right], use_14bit);
                const col0 = encodePair(row0.a, row1.a, use_14bit);
                const col1 = encodePair(row0.b, row1.b, use_14bit);

                buffer[pos_x] = col0.a;
                buffer[pos_top] = col0.b;
                buffer[pos_right] = col1.a;
                buffer[pos_top_right] = col1.b;

                pos_x += offset2_x;
            }

            // Encode remaining odd pixel column
            if ((count_x & p) != 0) {
                const pos_top = pos_x + offset1_y;
                if (pos_top >= buffer.len) return ExrError.CompressionFailed;
                const col = encodePair(buffer[pos_x], buffer[pos_top], use_14bit);
                buffer[pos_x] = col.a;
                buffer[pos_top] = col.b;
            }

            pos_y += offset2_y;
        }

        // Encode remaining odd row
        if ((count_y & p) != 0) {
            let pos_x = pos_y;
            const end_x = pos_y + offset_x * (count_x - p2);
            while (pos_x <= end_x) {
                const pos_right = pos_x + offset1_x;
                if (pos_right >= buffer.len) return ExrError.CompressionFailed;
                const row = encodePair(buffer[pos_x], buffer[pos_right], use_14bit);
                buffer[pos_x] = row.a;
                buffer[pos_right] = row.b;
                pos_x += offset2_x;
            }
        }

        p = p2;
        p2 <<= 1;
    }
}

/// Inverse 2D Haar wavelet transform in place over `buffer`.
pub fn decode(
    buffer: []u16,
    count: Vec2Usize,
    stride: Vec2Usize,
    max_value: u16,
): void ! ExrError {
    return decode14Or16Bit(buffer, count, stride, is14Bit(max_value));
}

/// Inverse 2D Haar wavelet transform selecting 14-bit or 16-bit lifting explicitly.
pub fn decode14Or16Bit(
    buffer: []u16,
    count: Vec2Usize,
    stride: Vec2Usize,
    use_14bit: bool,
): void ! ExrError {
    const count_x = count.x;
    const count_y = count.y;
    const offset_x = stride.x;
    const offset_y = stride.y;
    const min_count = minUsize(count_x, count_y);

    let p: usize = 1;
    while (p <= min_count) {
        p <<= 1;
    }
    p >>= 1;
    let p2: usize = p;
    p >>= 1;

    while (p >= 1) {
        let pos_y: usize = 0;
        const end_y = offset_y * (count_y - p2);
        const offset1_x = offset_x * p;
        const offset1_y = offset_y * p;
        const offset2_x = offset_x * p2;
        const offset2_y = offset_y * p2;

        while (pos_y <= end_y) {
            let pos_x = pos_y;
            const end_x = pos_x + offset_x * (count_x - p2);

            while (pos_x <= end_x) {
                const pos_right = pos_x + offset1_x;
                const pos_top = pos_x + offset1_y;
                const pos_top_right = pos_top + offset1_x;
                if (pos_top_right >= buffer.len) return ExrError.CompressionFailed;

                const col0 = decodePair(buffer[pos_x], buffer[pos_top], use_14bit);
                const col1 = decodePair(buffer[pos_right], buffer[pos_top_right], use_14bit);
                const row0 = decodePair(col0.a, col1.a, use_14bit);
                const row1 = decodePair(col0.b, col1.b, use_14bit);

                buffer[pos_x] = row0.a;
                buffer[pos_right] = row0.b;
                buffer[pos_top] = row1.a;
                buffer[pos_top_right] = row1.b;

                pos_x += offset2_x;
            }

            // Decode remaining odd pixel column
            if ((count_x & p) != 0) {
                const pos_top = pos_x + offset1_y;
                if (pos_top >= buffer.len) return ExrError.CompressionFailed;
                const col = decodePair(buffer[pos_x], buffer[pos_top], use_14bit);
                buffer[pos_x] = col.a;
                buffer[pos_top] = col.b;
            }

            pos_y += offset2_y;
        }

        // Decode remaining odd row
        if ((count_y & p) != 0) {
            let pos_x = pos_y;
            const end_x = pos_y + offset_x * (count_x - p2);
            while (pos_x <= end_x) {
                const pos_right = pos_x + offset1_x;
                if (pos_right >= buffer.len) return ExrError.CompressionFailed;
                const row = decodePair(buffer[pos_x], buffer[pos_right], use_14bit);
                buffer[pos_x] = row.a;
                buffer[pos_right] = row.b;
                pos_x += offset2_x;
            }
        }

        p2 = p;
        p >>= 1;
    }
}
