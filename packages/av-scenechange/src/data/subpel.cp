// AV1 8-tap subpixel interpolation filters (regular, smooth, sharp) and quarter/eighth-pel distortion.
const std = @import("std");
import { Plane, pixelToU16, assertPixelType } from "v-frame";
import { clamp } from "../math.cp";
import { PlaneRegion } from "./plane.cp";
import { hadamard8x8 } from "./hadamard.cp";

/// Subpixel interpolation filter family from the AV1 specification.
pub const SubpelFilterKind = enum(u8) {
    Regular = 0,
    Smooth = 1,
    Sharp = 2,
    Bilinear = 3,
};

/// 8-tap regular AV1 subpixel filter table for 1/8-pel phases `0..7` (sum of taps = 128).
pub const SUBPEL_TAPS_REGULAR: [8][8]i16 = [
    [0, 0, 0, 128, 0, 0, 0, 0],
    [0, 2, -6, 126, 8, -2, 0, 0],
    [0, 2, -10, 122, 18, -4, 0, 0],
    [0, 2, -12, 116, 28, -8, 2, 0],
    [0, 2, -14, 110, 38, -10, 2, 0],
    [0, 2, -14, 102, 48, -12, 2, 0],
    [0, 2, -16, 94, 58, -12, 2, 0],
    [0, 2, -14, 84, 66, -12, 2, 0],
];

/// 8-tap smooth AV1 subpixel filter table for 1/8-pel phases `0..7` (sum of taps = 128).
pub const SUBPEL_TAPS_SMOOTH: [8][8]i16 = [
    [0, 0, 0, 128, 0, 0, 0, 0],
    [0, 0, 14, 100, 14, 0, 0, 0],
    [0, 0, 12, 98, 18, 0, 0, 0],
    [0, 0, 10, 94, 24, 0, 0, 0],
    [0, 0, 8, 90, 30, 0, 0, 0],
    [0, 0, 6, 84, 36, 2, 0, 0],
    [0, 0, 4, 78, 42, 4, 0, 0],
    [0, 0, 2, 72, 48, 6, 0, 0],
];

/// 8-tap sharp AV1 subpixel filter table for 1/8-pel phases `0..7` (sum of taps = 128).
pub const SUBPEL_TAPS_SHARP: [8][8]i16 = [
    [0, 0, 0, 128, 0, 0, 0, 0],
    [-2, 4, -10, 128, 12, -6, 2, 0],
    [-2, 6, -16, 124, 24, -10, 4, -2],
    [-2, 6, -18, 118, 36, -14, 4, -2],
    [-2, 8, -20, 110, 46, -16, 4, -2],
    [-2, 6, -20, 102, 58, -18, 4, -2],
    [-2, 6, -20, 92, 68, -18, 4, -2],
    [-2, 6, -18, 82, 76, -18, 4, -2],
];

/// Applies a 1D 8-tap filter to 8 samples and rounds with shift 7 (`(sum + 64) >> 7`).
pub fn convolve8Tap(samples: *const [8]i32, taps: *const [8]i16, max_val: i32): u16 {
    let sum: i32 = 0;
    let k: usize = 0;
    while (k < 8) {
        sum += samples[k] * @as(i32, taps[k]);
        k += 1;
    }
    const rounded = (sum + 64) >> 7;
    return @intCast(clamp(i32, rounded, 0, max_val));
}

/// Bilinearly interpolates a single pixel at eighth-pel coordinates `(x_8, y_8)`.
pub fn sampleEighthPelBilinear(
    comptime T: type,
    reg: PlaneRegion(T),
    x_8: isize,
    y_8: isize,
): u16 {
    assertPixelType(T);
    const xi: isize = @divFloor(x_8, 8);
    const yi: isize = @divFloor(y_8, 8);
    const fx: i32 = @intCast(@mod(x_8, 8));
    const fy: i32 = @intCast(@mod(y_8, 8));

    const p00: i32 = @intCast(pixelToU16(T, reg.pixelClamped(xi, yi)));
    if (fx == 0 and fy == 0) return @intCast(p00);

    const p10: i32 = @intCast(pixelToU16(T, reg.pixelClamped(xi + 1, yi)));
    if (fy == 0) {
        return @intCast(((8 - fx) * p00 + fx * p10 + 4) >> 3);
    }

    const p01: i32 = @intCast(pixelToU16(T, reg.pixelClamped(xi, yi + 1)));
    if (fx == 0) {
        return @intCast(((8 - fy) * p00 + fy * p01 + 4) >> 3);
    }

    const p11: i32 = @intCast(pixelToU16(T, reg.pixelClamped(xi + 1, yi + 1)));
    const top = (8 - fx) * p00 + fx * p10;
    const bot = (8 - fx) * p01 + fx * p11;
    return @intCast(((8 - fy) * top + fy * bot + 32) >> 6);
}

/// Interpolates an 8x8 block from `ref_plane` at eighth-pel coordinates `(ref_x8, ref_y8)`
/// using either 8-tap separable filtering or bilinear interpolation.
pub fn interpolateBlock8x8(
    comptime T: type,
    ref_plane: *const Plane(T),
    ref_x8: isize,
    ref_y8: isize,
    kind: SubpelFilterKind,
    bit_depth: usize,
    out: *[64]u16,
) {
    assertPixelType(T);
    const reg = PlaneRegion(T).fromPlane(ref_plane);

    if (kind == .Bilinear) {
        let r: usize = 0;
        while (r < 8) {
            let c: usize = 0;
            while (c < 8) {
                out[r * 8 + c] = sampleEighthPelBilinear(
                    T,
                    reg,
                    ref_x8 + @as(isize, @intCast(c * 8)),
                    ref_y8 + @as(isize, @intCast(r * 8)),
                );
                c += 1;
            }
            r += 1;
        }
        return;
    }

    const max_val: i32 = (@as(i32, 1) << @as(u5, @intCast(bit_depth))) - 1;
    const xi: isize = @divFloor(ref_x8, 8);
    const yi: isize = @divFloor(ref_y8, 8);
    const fx: usize = @intCast(@mod(ref_x8, 8));
    const fy: usize = @intCast(@mod(ref_y8, 8));
    const h_taps = if (kind == .Smooth) &SUBPEL_TAPS_SMOOTH[fx] else &SUBPEL_TAPS_REGULAR[fx];
    const v_taps = if (kind == .Smooth) &SUBPEL_TAPS_SMOOTH[fy] else &SUBPEL_TAPS_REGULAR[fy];

    // Intermediate 15x8 buffer for separable horizontal -> vertical 8-tap pass
    let tmp: [15 * 8]i32 = undefined;
    let r: usize = 0;
    while (r < 15) {
        const sy = yi + @as(isize, @intCast(r)) - 3;
        let c: usize = 0;
        while (c < 8) {
            let h_samples: [8]i32 = undefined;
            let k: usize = 0;
            while (k < 8) {
                const sx = xi + @as(isize, @intCast(c)) + @as(isize, @intCast(k)) - 3;
                h_samples[k] = @intCast(pixelToU16(T, reg.pixelClamped(sx, sy)));
                k += 1;
            }
            tmp[r * 8 + c] = @intCast(convolve8Tap(&h_samples, h_taps, max_val));
            c += 1;
        }
        r += 1;
    }

    let r2: usize = 0;
    while (r2 < 8) {
        let c: usize = 0;
        while (c < 8) {
            let v_samples: [8]i32 = undefined;
            let k: usize = 0;
            while (k < 8) {
                v_samples[k] = tmp[(r2 + k) * 8 + c];
                k += 1;
            }
            out[r2 * 8 + c] = convolve8Tap(&v_samples, v_taps, max_val);
            c += 1;
        }
        r2 += 1;
    }
}

/// Computes 8x8 SAD at eighth-pel coordinates `(ref_x8, ref_y8)` using bilinear interpolation.
pub fn sadEighthPel8x8(
    comptime T: type,
    org_plane: *const Plane(T),
    ref_plane: *const Plane(T),
    org_x: isize,
    org_y: isize,
    ref_x8: isize,
    ref_y8: isize,
): u32 {
    assertPixelType(T);
    const org_reg = PlaneRegion(T).fromPlane(org_plane);
    const ref_reg = PlaneRegion(T).fromPlane(ref_plane);

    let total: u32 = 0;
    let r: usize = 0;
    while (r < 8) {
        const oy = org_y + @as(isize, @intCast(r));
        const ry8 = ref_y8 + @as(isize, @intCast(r * 8));
        let c: usize = 0;
        while (c < 8) {
            const ox = org_x + @as(isize, @intCast(c));
            const rx8 = ref_x8 + @as(isize, @intCast(c * 8));
            const o: i32 = @intCast(pixelToU16(T, org_reg.pixelClamped(ox, oy)));
            const p: i32 = @intCast(sampleEighthPelBilinear(T, ref_reg, rx8, ry8));
            total += @as(u32, @abs(o - p));
            c += 1;
        }
        r += 1;
    }
    return total;
}

/// Computes 8x8 Hadamard SATD at eighth-pel coordinates `(ref_x8, ref_y8)` using `kind`.
pub fn satdEighthPel8x8(
    comptime T: type,
    org_plane: *const Plane(T),
    ref_plane: *const Plane(T),
    org_x: isize,
    org_y: isize,
    ref_x8: isize,
    ref_y8: isize,
    kind: SubpelFilterKind,
    bit_depth: usize,
): u32 {
    assertPixelType(T);
    const org_reg = PlaneRegion(T).fromPlane(org_plane);
    let pred: [64]u16 = undefined;
    interpolateBlock8x8(T, ref_plane, ref_x8, ref_y8, kind, bit_depth, &pred);

    let diff: [64]i32 = undefined;
    let r: usize = 0;
    while (r < 8) {
        let c: usize = 0;
        while (c < 8) {
            const o: i32 = @intCast(pixelToU16(T, org_reg.pixelClamped(org_x + @as(isize, @intCast(c)), org_y + @as(isize, @intCast(r)))));
            diff[r * 8 + c] = o - @as(i32, @intCast(pred[r * 8 + c]));
            c += 1;
        }
        r += 1;
    }
    hadamard8x8(&diff);
    let sum: u64 = 0;
    for (v in diff) {
        sum += @as(u64, @abs(v));
    }
    return @intCast((sum + 2) >> 2);
}
