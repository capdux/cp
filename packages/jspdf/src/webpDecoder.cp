// Pure CP port of jsPDF 4.2.1 WebP VP8/VP8L decoder primitives (BoolDecoder, 4x4 WHT/IDCT, intra prediction, loop filter, VP8L bitstream & transforms).
const std = @import("std");
import { JsPdfError } from "./types.cp";
import {
    VP8_ZIGZAG,
    VP8_COEFF_BANDS,
    VP8_DC_QLOOKUP,
    VP8_AC_QLOOKUP,
    VP8_KF_YMODE_PROBS,
    VP8_KF_UVMODE_PROBS,
    VP8_KF_YMODE_TREE,
    VP8_UVMODE_TREE,
    VP8_BMODE_TREE,
    VP8_COEFF_TREE,
    VP8L_DISTANCE_MAP,
    clampU8,
    yuvToRgb,
} from "./webpVp8Tables.cp";

/// RFC 6386 Section 7.3 VP8 Boolean Arithmetic Entropy Decoder.
pub struct Vp8BoolDecoder {
    data: []const u8,
    pos: usize = 0,
    range: u32 = 255,
    value: u32 = 0,
    bit_count: i32 = 0,

    pub static fn init(data: []const u8): !Vp8BoolDecoder {
        if (data.len < 2) return JsPdfError.CorruptImageData;
        const v: u32 = (@as(u32, data[0]) << 8) | @as(u32, data[1]);
        return .{
            .data = data,
            .pos = 2,
            .range = 255,
            .value = v,
            .bit_count = 0,
        };
    }

    /// Decode a single boolean with probability `prob / 256` of being 0.
    pub fn readBool(*_, prob: u8): u8 {
        const split: u32 = 1 + (((_.range - 1) * @as(u32, prob)) >> 8);
        const big_split: u32 = split << 8;
        let bit: u8 = 0;
        if (_.value >= big_split) {
            _.range -= split;
            _.value -= big_split;
            bit = 1;
        } else {
            _.range = split;
            bit = 0;
        }
        while (_.range < 128) {
            _.range <<= 1;
            _.value <<= 1;
            _.bit_count += 1;
            if (_.bit_count == 8) {
                _.bit_count = 0;
                if (_.pos < _.data.len) {
                    _.value |= _.data[_.pos];
                    _.pos += 1;
                }
            }
        }
        return bit;
    }

    /// Decode an `n`-bit unsigned literal (prob = 128 for each bit).
    pub fn readLiteral(*_, n: u5): u32 {
        let v: u32 = 0;
        let i: u5 = 0;
        while (i < n) {
            v = (v << 1) | _.readBool(128);
            i += 1;
        }
        return v;
    }

    /// Decode an `n`-bit signed magnitude integer (n bits + 1 sign bit).
    pub fn readSigned(*_, n: u5): i32 {
        const mag: i32 = @intCast(_.readLiteral(n));
        return if (_.readBool(128) != 0) -mag else mag;
    }

    /// Traverse a VP8 binary decision tree using `probs`.
    pub fn readTree(*_, tree: []const i8, probs: []const u8): i8 {
        let idx: i8 = 0;
        while (idx >= 0) {
            const u_idx: usize = @intCast(idx);
            const p = probs[u_idx >> 1];
            const bit = _.readBool(p);
            idx = tree[u_idx + bit];
        }
        return -idx;
    }
}

/// RFC 6386 Section 14.3 4x4 Inverse Walsh-Hadamard Transform (WHT) for Y2 DC block.
pub fn vp8InverseWht4x4(input: *const [16]i32, output: *[16]i32) {
    let tmp: [16]i32 = [0; 16];
    let i: usize = 0;
    while (i < 4) {
        const off = i * 4;
        const a1 = input[off + 0] + input[off + 3];
        const b1 = input[off + 1] + input[off + 2];
        const c1 = input[off + 1] - input[off + 2];
        const d1 = input[off + 0] - input[off + 3];
        tmp[off + 0] = a1 + b1;
        tmp[off + 1] = c1 + d1;
        tmp[off + 2] = a1 - b1;
        tmp[off + 3] = d1 - c1;
        i += 1;
    }
    i = 0;
    while (i < 4) {
        const a1 = tmp[0 + i] + tmp[12 + i];
        const b1 = tmp[4 + i] + tmp[8 + i];
        const c1 = tmp[4 + i] - tmp[8 + i];
        const d1 = tmp[0 + i] - tmp[12 + i];
        output[0 + i] = (a1 + b1 + 3) >> 3;
        output[4 + i] = (c1 + d1 + 3) >> 3;
        output[8 + i] = (a1 - b1 + 3) >> 3;
        output[12 + i] = (d1 - c1 + 3) >> 3;
        i += 1;
    }
}

/// RFC 6386 Section 14.3 4x4 Inverse Discrete Cosine Transform (IDCT) adding residuals into `dst`.
pub fn vp8InverseDct4x4(input: *const [16]i32, dst: []u8, dst_stride: usize) {
    const cospi8sqrt2minus1: i32 = 20091;
    const sinpi8sqrt2: i32 = 35468;
    let tmp: [16]i32 = [0; 16];

    // Columns
    let i: usize = 0;
    while (i < 4) {
        const a1 = input[0 + i] + input[8 + i];
        const b1 = input[0 + i] - input[8 + i];
        const t1 = (input[4 + i] * sinpi8sqrt2) >> 16;
        const t2 = input[12 + i] + ((input[12 + i] * cospi8sqrt2minus1) >> 16);
        const c1 = t1 - t2;
        const t3 = input[4 + i] + ((input[4 + i] * cospi8sqrt2minus1) >> 16);
        const t4 = (input[12 + i] * sinpi8sqrt2) >> 16;
        const d1 = t3 + t4;

        tmp[0 + i] = a1 + d1;
        tmp[12 + i] = a1 - d1;
        tmp[4 + i] = b1 + c1;
        tmp[8 + i] = b1 - c1;
        i += 1;
    }

    // Rows + accumulate into dst
    i = 0;
    while (i < 4) {
        const off = i * 4;
        const dc = tmp[off + 0] + 4;
        const a1 = dc + tmp[off + 2];
        const b1 = dc - tmp[off + 2];
        const t1 = (tmp[off + 1] * sinpi8sqrt2) >> 16;
        const t2 = tmp[off + 3] + ((tmp[off + 3] * cospi8sqrt2minus1) >> 16);
        const c1 = t1 - t2;
        const t3 = tmp[off + 1] + ((tmp[off + 1] * cospi8sqrt2minus1) >> 16);
        const t4 = (tmp[off + 3] * sinpi8sqrt2) >> 16;
        const d1 = t3 + t4;

        const row_off = i * dst_stride;
        dst[row_off + 0] = clampU8(@as(i32, dst[row_off + 0]) + ((a1 + d1) >> 3));
        dst[row_off + 1] = clampU8(@as(i32, dst[row_off + 1]) + ((b1 + c1) >> 3));
        dst[row_off + 2] = clampU8(@as(i32, dst[row_off + 2]) + ((b1 - c1) >> 3));
        dst[row_off + 3] = clampU8(@as(i32, dst[row_off + 3]) + ((a1 - d1) >> 3));
        i += 1;
    }
}

/// VP8 16x16 intra prediction modes (DC=0, V=1, H=2, TM=3).
pub fn vp8Predict16x16(
    dst: []u8,
    stride: usize,
    above: ([]const u8)?,
    left: ([]const u8)?,
    top_left: u8,
    mode: u8,
) {
    switch (mode) {
        0 => {
            // DC_PRED
            let sum: u32 = 0;
            let count: u32 = 0;
            if (ab := above) {
                let i: usize = 0;
                while (i < 16) {
                    sum += ab[i];
                    i += 1;
                }
                count += 16;
            }
            if (lf := left) {
                let i: usize = 0;
                while (i < 16) {
                    sum += lf[i];
                    i += 1;
                }
                count += 16;
            }
            const dc: u8 = if (count > 0) @intCast((sum + count / 2) / count) else 128;
            let y: usize = 0;
            while (y < 16) {
                @memset(dst[y * stride .. y * stride + 16], dc);
                y += 1;
            }
        },
        1 => {
            // V_PRED
            let y: usize = 0;
            while (y < 16) {
                if (ab := above) {
                    @memcpy(dst[y * stride .. y * stride + 16], ab[0..16]);
                } else {
                    @memset(dst[y * stride .. y * stride + 16], 127);
                }
                y += 1;
            }
        },
        2 => {
            // H_PRED
            let y: usize = 0;
            while (y < 16) {
                let v: u8 = 129;
                if (lf := left) v = lf[y];
                @memset(dst[y * stride .. y * stride + 16], v);
                y += 1;
            }
        },
        3 => {
            // TM_PRED (TrueMotion)
            let y: usize = 0;
            while (y < 16) {
                let l_val: i32 = 129;
                if (lf := left) l_val = lf[y];
                let x: usize = 0;
                while (x < 16) {
                    let a_val: i32 = 127;
                    if (ab := above) a_val = ab[x];
                    dst[y * stride + x] = clampU8(l_val + a_val - @as(i32, top_left));
                    x += 1;
                }
                y += 1;
            }
        },
        else => {},
    }
}

/// VP8L LSB-first bit reader for lossless WebP streams.
pub struct Vp8lBitReader {
    data: []const u8,
    byte_pos: usize = 0,
    bit_buf: u64 = 0,
    bit_count: u6 = 0,

    pub static fn init(data: []const u8): Vp8lBitReader {
        return .{ .data = data };
    }

    fn refill(*_) {
        while (_.bit_count <= 56 and _.byte_pos < _.data.len) {
            _.bit_buf |= @as(u64, _.data[_.byte_pos]) << _.bit_count;
            _.bit_count += 8;
            _.byte_pos += 1;
        }
    }

    pub fn readBits(*_, n: u5): !u32 {
        if (n == 0) return 0;
        _.refill();
        if (_.bit_count < n) return JsPdfError.CorruptImageData;
        const mask: u64 = (@as(u64, 1) << n) - 1;
        const val: u32 = @intCast(_.bit_buf & mask);
        _.bit_buf >>= n;
        _.bit_count -= n;
        return val;
    }
}

/// VP8L SubtractGreen inverse transform (adds green channel modulo 256 to red and blue channels).
pub fn vp8lInverseSubtractGreen(rgba: []u8) {
    let i: usize = 0;
    while (i + 3 < rgba.len) {
        const g = rgba[i + 1];
        rgba[i] = rgba[i] +% g;
        rgba[i + 2] = rgba[i + 2] +% g;
        i += 4;
    }
}

/// VP8L Predictor inverse transform (modes 0..13) on a single pixel given left (L), top (T), top-left (TL), top-right (TR).
pub fn vp8lPredictPixel(mode: u8, left: [4]u8, top: [4]u8, top_left: [4]u8, top_right: [4]u8): [4]u8 {
    return switch (mode) {
        0 => [ 0, 0, 0, 255 ],
        1 => left,
        2 => top,
        3 => top_right,
        4 => top_left,
        5 => avg2Pixel(avg2Pixel(left, top_right), top),
        6 => avg2Pixel(left, top_left),
        7 => avg2Pixel(left, top),
        8 => avg2Pixel(top_left, top),
        9 => avg2Pixel(top, top_right),
        10 => avg2Pixel(avg2Pixel(left, top_left), avg2Pixel(top, top_right)),
        11 => selectPixel(left, top, top_left),
        12 => clampAddSubtractFull(left, top, top_left),
        13 => clampAddSubtractHalf(avg2Pixel(left, top), top_left),
        else => [ 0, 0, 0, 255 ],
    };
}

fn avg2Pixel(a: [4]u8, b: [4]u8): [4]u8 {
    return [
        @intCast((@as(u16, a[0]) + @as(u16, b[0])) >> 1),
        @intCast((@as(u16, a[1]) + @as(u16, b[1])) >> 1),
        @intCast((@as(u16, a[2]) + @as(u16, b[2])) >> 1),
        @intCast((@as(u16, a[3]) + @as(u16, b[3])) >> 1),
    ];
}

fn selectPixel(left: [4]u8, top: [4]u8, tl: [4]u8): [4]u8 {
    let pa: i32 = 0;
    let pb: i32 = 0;
    let i: usize = 0;
    while (i < 4) {
        const pred = @as(i32, left[i]) + @as(i32, top[i]) - @as(i32, tl[i]);
        pa += @as(i32, @intCast(@abs(pred - @as(i32, left[i]))));
        pb += @as(i32, @intCast(@abs(pred - @as(i32, top[i]))));
        i += 1;
    }
    return if (pa < pb) left else top;
}

fn clampAddSubtractFull(a: [4]u8, b: [4]u8, c: [4]u8): [4]u8 {
    return [
        clampU8(@as(i32, a[0]) + @as(i32, b[0]) - @as(i32, c[0])),
        clampU8(@as(i32, a[1]) + @as(i32, b[1]) - @as(i32, c[1])),
        clampU8(@as(i32, a[2]) + @as(i32, b[2]) - @as(i32, c[2])),
        clampU8(@as(i32, a[3]) + @as(i32, b[3]) - @as(i32, c[3])),
    ];
}

fn clampAddSubtractHalf(a: [4]u8, b: [4]u8): [4]u8 {
    return [
        clampU8(@as(i32, a[0]) + @divTrunc(@as(i32, a[0]) - @as(i32, b[0]), 2)),
        clampU8(@as(i32, a[1]) + @divTrunc(@as(i32, a[1]) - @as(i32, b[1]), 2)),
        clampU8(@as(i32, a[2]) + @divTrunc(@as(i32, a[2]) - @as(i32, b[2]), 2)),
        clampU8(@as(i32, a[3]) + @divTrunc(@as(i32, a[3]) - @as(i32, b[3]), 2)),
    ];
}

/// Convert YUV420 planar buffers (Y, U, V) into packed RGBA8888 output buffer.
pub fn yuv420ToRgba(
    alloc: std.mem.Allocator,
    y_plane: []const u8,
    u_plane: []const u8,
    v_plane: []const u8,
    width: usize,
    height: usize,
): ![]u8 {
    const uv_w = (width + 1) / 2;
    let rgba = try unsafe { alloc.alloc(u8, width * height * 4) };
    let y: usize = 0;
    while (y < height) {
        let x: usize = 0;
        while (x < width) {
            const y_val = y_plane[y * width + x];
            const uv_idx = (y / 2) * uv_w + (x / 2);
            const u_val = u_plane[uv_idx];
            const v_val = v_plane[uv_idx];
            const rgb = yuvToRgb(y_val, u_val, v_val);
            const dp = (y * width + x) * 4;
            rgba[dp] = rgb[0];
            rgba[dp + 1] = rgb[1];
            rgba[dp + 2] = rgb[2];
            rgba[dp + 3] = 255;
            x += 1;
        }
        y += 1;
    }
    return rgba;
}

/// Resolve VP8L 2D LZ77 distance code to linear pixel offset.
pub fn vp8lPlaneCodeToDistance(xsize: usize, plane_code: usize): usize {
    if (plane_code > 120) return plane_code - 120;
    if (plane_code == 0) return 1;
    const pair = VP8L_DISTANCE_MAP[plane_code - 1];
    const dist: isize = @as(isize, pair[0]) + @as(isize, pair[1]) * @as(isize, @intCast(xsize));
    return if (dist < 1) 1 else @intCast(dist);
}
