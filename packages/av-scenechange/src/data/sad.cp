// Sum of Absolute Differences (SAD) kernels for planes and arbitrary block sizes.
const std = @import("std");
import { Plane, pixelToU16, assertPixelType } from "v-frame";
import { BlockSize } from "./block.cp";
import { PlaneRegion } from "./plane.cp";

/// Computes Sum of Absolute Differences (SAD) across two entire `v-frame` `Plane(T)`s.
pub fn sadPlane(comptime T: type, plane1: *const Plane(T), plane2: *const Plane(T)): u64 {
    assertPixelType(T);
    const w = @min(plane1.width(), plane2.width());
    const h = @min(plane1.height(), plane2.height());
    const s1 = plane1.geometry().stride();
    const o1 = plane1.geometry().dataOrigin();
    const d1 = plane1.data();

    const s2 = plane2.geometry().stride();
    const o2 = plane2.geometry().dataOrigin();
    const d2 = plane2.data();

    let total: u64 = 0;
    let y: usize = 0;
    while (y < h) {
        const r1 = o1 + y * s1;
        const r2 = o2 + y * s2;
        let x: usize = 0;
        while (x < w) {
            const p1: i32 = @intCast(pixelToU16(T, d1[r1 + x]));
            const p2: i32 = @intCast(pixelToU16(T, d2[r2 + x]));
            total += @as(u64, @abs(p1 - p2));
            x += 1;
        }
        y += 1;
    }
    return total;
}

/// Computes SAD between two `PlaneRegion(T)`s over `(width, height)` pixels.
pub fn getSad(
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
    let y: usize = 0;
    while (y < h) {
        let x: usize = 0;
        while (x < w) {
            const p1: i32 = @intCast(pixelToU16(T, plane_org.pixelClamped(@intCast(x), @intCast(y))));
            const p2: i32 = @intCast(pixelToU16(T, plane_ref.pixelClamped(@intCast(x), @intCast(y))));
            total += @as(u64, @abs(p1 - p2));
            x += 1;
        }
        y += 1;
    }
    if (total > std.math.maxInt(u32)) return std.math.maxInt(u32);
    return @intCast(total);
}

/// Computes SAD for a specific AV1 `BlockSize` at arbitrary signed coordinates `(org_x, org_y)` and `(ref_x, ref_y)`.
pub fn sadBlock(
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
    const org_reg = PlaneRegion(T).new(org_plane, .{ x: org_x, y: org_y, width: w, height: h });
    const ref_reg = PlaneRegion(T).new(ref_plane, .{ x: ref_x, y: ref_y, width: w, height: h });
    return getSad(T, org_reg, ref_reg, w, h, if (T == u8) 8 else 10);
}

/// Computes SAD between two contiguous 8x8 `u16` blocks.
pub fn sad8x8U16(a: *const [64]u16, b: *const [64]u16): u32 {
    let sum: u32 = 0;
    let i: usize = 0;
    while (i < 64) {
        const pa: i32 = @intCast(a[i]);
        const pb: i32 = @intCast(b[i]);
        sum += @as(u32, @abs(pa - pb));
        i += 1;
    }
    return sum;
}

/// Computes SAD between two contiguous 4x4 `u16` blocks.
pub fn sad4x4U16(a: *const [16]u16, b: *const [16]u16): u32 {
    let sum: u32 = 0;
    let i: usize = 0;
    while (i < 16) {
        const pa: i32 = @intCast(a[i]);
        const pb: i32 = @intCast(b[i]);
        sum += @as(u32, @abs(pa - pb));
        i += 1;
    }
    return sum;
}

/// Computes SAD between a block in `org_plane` at `(org_x, org_y)` and a half-pel bilinearly
/// interpolated block in `ref_plane` at `(ref_x_half, ref_y_half)` (in 1/2-pel units).
pub fn sadSubpelHalf(
    comptime T: type,
    org_plane: *const Plane(T),
    ref_plane: *const Plane(T),
    org_x: isize,
    org_y: isize,
    ref_x_half: isize,
    ref_y_half: isize,
    w: usize,
    h: usize,
): u32 {
    assertPixelType(T);
    const org_reg = PlaneRegion(T).fromPlane(org_plane);
    const ref_reg = PlaneRegion(T).fromPlane(ref_plane);

    const rx_int: isize = @divFloor(ref_x_half, 2);
    const ry_int: isize = @divFloor(ref_y_half, 2);
    const fx: bool = (@mod(ref_x_half, 2) != 0);
    const fy: bool = (@mod(ref_y_half, 2) != 0);

    let total: u64 = 0;
    let y: usize = 0;
    while (y < h) {
        const oy = org_y + @as(isize, @intCast(y));
        const ry = ry_int + @as(isize, @intCast(y));
        let x: usize = 0;
        while (x < w) {
            const ox = org_x + @as(isize, @intCast(x));
            const rx = rx_int + @as(isize, @intCast(x));
            const org_v: i32 = @intCast(pixelToU16(T, org_reg.pixelClamped(ox, oy)));
            const r00: i32 = @intCast(pixelToU16(T, ref_reg.pixelClamped(rx, ry)));
            let ref_v: i32 = r00;
            if (fx and fy) {
                const r10: i32 = @intCast(pixelToU16(T, ref_reg.pixelClamped(rx + 1, ry)));
                const r01: i32 = @intCast(pixelToU16(T, ref_reg.pixelClamped(rx, ry + 1)));
                const r11: i32 = @intCast(pixelToU16(T, ref_reg.pixelClamped(rx + 1, ry + 1)));
                ref_v = (r00 + r10 + r01 + r11 + 2) >> 2;
            } else if (fx) {
                const r10: i32 = @intCast(pixelToU16(T, ref_reg.pixelClamped(rx + 1, ry)));
                ref_v = (r00 + r10 + 1) >> 1;
            } else if (fy) {
                const r01: i32 = @intCast(pixelToU16(T, ref_reg.pixelClamped(rx, ry + 1)));
                ref_v = (r00 + r01 + 1) >> 1;
            }
            total += @as(u64, @abs(org_v - ref_v));
            x += 1;
        }
        y += 1;
    }
    if (total > std.math.maxInt(u32)) return std.math.maxInt(u32);
    return @intCast(total);
}

/// Computes SAD between two flat slices of `u8` pixels.
pub fn sadRowU8(a: []const u8, b: []const u8): u64 {
    const n = @min(a.len, b.len);
    let sum: u64 = 0;
    let i: usize = 0;
    while (i < n) {
        const pa: i32 = @intCast(a[i]);
        const pb: i32 = @intCast(b[i]);
        sum += @as(u64, @abs(pa - pb));
        i += 1;
    }
    return sum;
}
