// Sum of Absolute Transformed Differences (SATD) using 2D Walsh-Hadamard transforms.
const std = @import("std");
import { Plane, pixelToU16, assertPixelType } from "v-frame";
import { BlockSize } from "./block.cp";
import { PlaneRegion, Rect } from "./plane.cp";
import { hadamard4x4, hadamard8x8, hadamard4x8, hadamard8x4 } from "./hadamard.cp";

/// Computes 4x4 Hadamard SATD between two `PlaneRegion(T)`s at offset `(dx, dy)`.
pub fn satd4x4Region(
    comptime T: type,
    org: PlaneRegion(T),
    ref_reg: PlaneRegion(T),
    dx: isize,
    dy: isize,
): u32 {
    assertPixelType(T);
    let diff: [16]i32 = undefined;
    let r: usize = 0;
    while (r < 4) {
        let c: usize = 0;
        while (c < 4) {
            const o: i32 = @intCast(pixelToU16(T, org.pixelClamped(dx + @as(isize, @intCast(c)), dy + @as(isize, @intCast(r)))));
            const p: i32 = @intCast(pixelToU16(T, ref_reg.pixelClamped(dx + @as(isize, @intCast(c)), dy + @as(isize, @intCast(r)))));
            diff[r * 4 + c] = o - p;
            c += 1;
        }
        r += 1;
    }
    hadamard4x4(&diff);
    let sum: u64 = 0;
    for (v in diff) {
        sum += @as(u64, @abs(v));
    }
    return @intCast((sum + 1) >> 1);
}

/// Computes 8x8 Hadamard SATD between two `PlaneRegion(T)`s at offset `(dx, dy)`.
pub fn satd8x8Region(
    comptime T: type,
    org: PlaneRegion(T),
    ref_reg: PlaneRegion(T),
    dx: isize,
    dy: isize,
): u32 {
    assertPixelType(T);
    let diff: [64]i32 = undefined;
    let r: usize = 0;
    while (r < 8) {
        let c: usize = 0;
        while (c < 8) {
            const o: i32 = @intCast(pixelToU16(T, org.pixelClamped(dx + @as(isize, @intCast(c)), dy + @as(isize, @intCast(r)))));
            const p: i32 = @intCast(pixelToU16(T, ref_reg.pixelClamped(dx + @as(isize, @intCast(c)), dy + @as(isize, @intCast(r)))));
            diff[r * 8 + c] = o - p;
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

/// Computes 4x8 Hadamard SATD between two `PlaneRegion(T)`s at offset `(dx, dy)`.
pub fn satd4x8Region(
    comptime T: type,
    org: PlaneRegion(T),
    ref_reg: PlaneRegion(T),
    dx: isize,
    dy: isize,
): u32 {
    assertPixelType(T);
    let diff: [32]i32 = undefined;
    let r: usize = 0;
    while (r < 8) {
        let c: usize = 0;
        while (c < 4) {
            const o: i32 = @intCast(pixelToU16(T, org.pixelClamped(dx + @as(isize, @intCast(c)), dy + @as(isize, @intCast(r)))));
            const p: i32 = @intCast(pixelToU16(T, ref_reg.pixelClamped(dx + @as(isize, @intCast(c)), dy + @as(isize, @intCast(r)))));
            diff[r * 4 + c] = o - p;
            c += 1;
        }
        r += 1;
    }
    hadamard4x8(&diff);
    let sum: u64 = 0;
    for (v in diff) {
        sum += @as(u64, @abs(v));
    }
    return @intCast((sum + 1) >> 1);
}

/// Computes 8x4 Hadamard SATD between two `PlaneRegion(T)`s at offset `(dx, dy)`.
pub fn satd8x4Region(
    comptime T: type,
    org: PlaneRegion(T),
    ref_reg: PlaneRegion(T),
    dx: isize,
    dy: isize,
): u32 {
    assertPixelType(T);
    let diff: [32]i32 = undefined;
    let r: usize = 0;
    while (r < 4) {
        let c: usize = 0;
        while (c < 8) {
            const o: i32 = @intCast(pixelToU16(T, org.pixelClamped(dx + @as(isize, @intCast(c)), dy + @as(isize, @intCast(r)))));
            const p: i32 = @intCast(pixelToU16(T, ref_reg.pixelClamped(dx + @as(isize, @intCast(c)), dy + @as(isize, @intCast(r)))));
            diff[r * 8 + c] = o - p;
            c += 1;
        }
        r += 1;
    }
    hadamard8x4(&diff);
    let sum: u64 = 0;
    for (v in diff) {
        sum += @as(u64, @abs(v));
    }
    return @intCast((sum + 1) >> 1);
}

/// Computes SATD between two `PlaneRegion(T)`s for any `(w, h)` multiple of 4.
/// Uses 8x8 Hadamard tiles when both dimensions are multiples of 8, otherwise 4x4 tiles.
pub fn getSatd(
    comptime T: type,
    plane_org: PlaneRegion(T),
    plane_ref: PlaneRegion(T),
    w: usize,
    h: usize,
    bit_depth: usize,
): u32 {
    assertPixelType(T);
    * = bit_depth;
    let total: u64 = 0;

    if (w >= 8 and h >= 8 and (w & 7) == 0 and (h & 7) == 0) {
        let y: usize = 0;
        while (y < h) {
            let x: usize = 0;
            while (x < w) {
                total += @as(u64, satd8x8Region(T, plane_org, plane_ref, @intCast(x), @intCast(y)));
                x += 8;
            }
            y += 8;
        }
    } else if (w == 4 and h == 8) {
        total = satd4x8Region(T, plane_org, plane_ref, 0, 0);
    } else if (w == 8 and h == 4) {
        total = satd8x4Region(T, plane_org, plane_ref, 0, 0);
    } else {
        let y: usize = 0;
        while (y < h) {
            let x: usize = 0;
            while (x < w) {
                total += @as(u64, satd4x4Region(T, plane_org, plane_ref, @intCast(x), @intCast(y)));
                x += 4;
            }
            y += 4;
        }
    }

    if (total > std.math.maxInt(u32)) return std.math.maxInt(u32);
    return @intCast(total);
}

/// Computes 8x8 SATD directly between two contiguous `[64]u16` blocks (used in intra cost estimation).
pub fn satd8x8U16(org: *const [64]u16, pred: *const [64]u16): u32 {
    let diff: [64]i32 = undefined;
    let i: usize = 0;
    while (i < 64) {
        diff[i] = @as(i32, @intCast(org[i])) - @as(i32, @intCast(pred[i]));
        i += 1;
    }
    hadamard8x8(&diff);
    let sum: u64 = 0;
    for (v in diff) {
        sum += @as(u64, @abs(v));
    }
    return @intCast((sum + 2) >> 2);
}

/// Computes 4x4 SATD directly between two contiguous `[16]u16` blocks.
pub fn satd4x4U16(org: *const [16]u16, pred: *const [16]u16): u32 {
    let diff: [16]i32 = undefined;
    let i: usize = 0;
    while (i < 16) {
        diff[i] = @as(i32, @intCast(org[i])) - @as(i32, @intCast(pred[i]));
        i += 1;
    }
    hadamard4x4(&diff);
    let sum: u64 = 0;
    for (v in diff) {
        sum += @as(u64, @abs(v));
    }
    return @intCast((sum + 1) >> 1);
}

/// Computes SATD for a `BlockSize` at arbitrary plane coordinates.
pub fn satdBlock(
    comptime T: type,
    org_plane: *const Plane(T),
    ref_plane: *const Plane(T),
    org_x: isize,
    org_y: isize,
    ref_x: isize,
    ref_y: isize,
    bsize: BlockSize,
): u32 {
    assertPixelType(T);
    const w = bsize.width();
    const h = bsize.height();
    const org_reg = PlaneRegion(T).new(org_plane, Rect.new(org_x, org_y, w, h));
    const ref_reg = PlaneRegion(T).new(ref_plane, Rect.new(ref_x, ref_y, w, h));
    return getSatd(T, org_reg, ref_reg, w, h, if (T == u8) 8 else 10);
}
