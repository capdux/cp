// Fast single-plane noise variance estimator using Sobel edge rejection + Laplacian operator
// mirroring `crates.io/av1-grain@0.5.0/src/estimate.rs`.

const std = @import("std");
import { PlaneU8, PlaneU16 } from "./types.cp";

const EDGE_THRESHOLD: u16 = 50;

/// Estimates the amount of noise within an 8-bit `PlaneU8`.
/// Returns `null` if fewer than 16 smooth pixels are found.
/// Typical ranges: `0.0..0.5` = no noticeable noise; `0.5..1.0` = light photon noise.
pub fn estimatePlaneNoiseU8(plane: *const PlaneU8): f64? {
    if (plane.width < 3 or plane.height < 3) return null;

    let accum: u64 = 0;
    let count: u64 = 0;
    let i: usize = 1;
    while (i < plane.height - 1) {
        let j: usize = 1;
        while (j < plane.width - 1) {
            const m00: i16 = @as(i16, plane.pixelAt(j - 1, i - 1));
            const m01: i16 = @as(i16, plane.pixelAt(j, i - 1));
            const m02: i16 = @as(i16, plane.pixelAt(j + 1, i - 1));
            const m10: i16 = @as(i16, plane.pixelAt(j - 1, i));
            const m11: i16 = @as(i16, plane.pixelAt(j, i));
            const m12: i16 = @as(i16, plane.pixelAt(j + 1, i));
            const m20: i16 = @as(i16, plane.pixelAt(j - 1, i + 1));
            const m21: i16 = @as(i16, plane.pixelAt(j, i + 1));
            const m22: i16 = @as(i16, plane.pixelAt(j + 1, i + 1));

            const g_x: i16 = (m00 - m02) + (m20 - m22) + 2 * (m10 - m12);
            const g_y: i16 = (m00 - m20) + (m02 - m22) + 2 * (m01 - m21);
            const g_a: u16 = @as(u16, @abs(g_x)) + @as(u16, @abs(g_y));
            if (g_a < EDGE_THRESHOLD) {
                const v: i16 = 4 * m11 - 2 * (m01 + m21 + m10 + m12) + (m00 + m02 + m20 + m22);
                accum += @as(u64, @abs(v));
                count += 1;
            }
            j += 1;
        }
        i += 1;
    }

    if (count < 16) return null;
    return @as(f64, @floatFromInt(accum)) / @as(f64, @floatFromInt(6 * count)) * @sqrt(std.math.pi / 2.0);
}

/// Estimates the amount of noise within a 10/12/16-bit `PlaneU16` (downshifted to 8-bit).
pub fn estimatePlaneNoiseU16(plane: *const PlaneU16, bit_depth: usize): f64? {
    std.debug.assert(bit_depth > 8 and bit_depth <= 16);
    if (plane.width < 3 or plane.height < 3) return null;
    const shift: u4 = @as(u4, @intCast(bit_depth - 8));

    let accum: u64 = 0;
    let count: u64 = 0;
    let i: usize = 1;
    while (i < plane.height - 1) {
        let j: usize = 1;
        while (j < plane.width - 1) {
            const m00: i16 = @as(i16, @intCast((plane.pixelAt(j - 1, i - 1) >> shift) & 0xFF));
            const m01: i16 = @as(i16, @intCast((plane.pixelAt(j, i - 1) >> shift) & 0xFF));
            const m02: i16 = @as(i16, @intCast((plane.pixelAt(j + 1, i - 1) >> shift) & 0xFF));
            const m10: i16 = @as(i16, @intCast((plane.pixelAt(j - 1, i) >> shift) & 0xFF));
            const m11: i16 = @as(i16, @intCast((plane.pixelAt(j, i) >> shift) & 0xFF));
            const m12: i16 = @as(i16, @intCast((plane.pixelAt(j + 1, i) >> shift) & 0xFF));
            const m20: i16 = @as(i16, @intCast((plane.pixelAt(j - 1, i + 1) >> shift) & 0xFF));
            const m21: i16 = @as(i16, @intCast((plane.pixelAt(j, i + 1) >> shift) & 0xFF));
            const m22: i16 = @as(i16, @intCast((plane.pixelAt(j + 1, i + 1) >> shift) & 0xFF));

            const g_x: i16 = (m00 - m02) + (m20 - m22) + 2 * (m10 - m12);
            const g_y: i16 = (m00 - m20) + (m02 - m22) + 2 * (m01 - m21);
            const g_a: u16 = @as(u16, @abs(g_x)) + @as(u16, @abs(g_y));
            if (g_a < EDGE_THRESHOLD) {
                const v: i16 = 4 * m11 - 2 * (m01 + m21 + m10 + m12) + (m00 + m02 + m20 + m22);
                accum += @as(u64, @abs(v));
                count += 1;
            }
            j += 1;
        }
        i += 1;
    }

    if (count < 16) return null;
    return @as(f64, @floatFromInt(accum)) / @as(f64, @floatFromInt(6 * count)) * @sqrt(std.math.pi / 2.0);
}
