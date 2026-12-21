// Portable 8-lane SIMD conversion from CIE L*a*b* to sRGB `[u8; 3]` and flat RGB byte slices.
// Mirrors `crates.io/lab@0.11.0/src/simd/labs_to_rgbs.rs`.

const std = @import("std");
import { Lab, CBRT_EPSILON, EPSILON, KAPPA, S_0, WHITE_X, WHITE_Z } from "./index.cp";
import { Vec8f, splatF, powf256Ps } from "./simd_math.cp";
import { Vec8Triple } from "./simd_rgbs_to_labs.cp";

const BLANK_LAB = Lab {
    l: 0.0,
    a: 0.0,
    b: 0.0,
};

/// Converts a slice of `Lab` colors into an owned slice of `[3]u8` RGB triples using 8-lane SIMD.
/// Caller owns the returned slice and must free it with `allocator.free(...)`.
pub fn labsToRgbs(allocator: std.mem.Allocator, labs: []const Lab): ![][3]u8 {
    let out = try unsafe { allocator.alloc([3]u8, labs.len) };
    let offset: usize = 0;

    while (offset + 8 <= labs.len) {
        const rgbs = sliceLabsToSliceRgbs(labs[offset .. offset + 8]);
        let _li1: usize = 0; while (_li1 < 8) : (_li1 += 1) {
            out[offset + _li1] = rgbs[_li1];
        }
        offset += 8;
    }

    const rem = labs.len - offset;
    if (rem > 0) {
        let padded: [8]Lab = undefined;
        let _li2: usize = 0; while (_li2 < 8) : (_li2 += 1) {
            padded[_li2] = if (_li2 < rem) labs[offset + _li2] else BLANK_LAB;
        }
        const rgbs = sliceLabsToSliceRgbs(&padded);
        for (i of 0..rem) {
            out[offset + i] = rgbs[i];
        }
    }

    return out;
}

/// Converts a slice of `Lab` colors into an owned flat `[]u8` slice of interleaved RGB bytes
/// using 8-lane SIMD. Caller owns the returned slice and must free it with `allocator.free(...)`.
pub fn labsToRgbBytes(allocator: std.mem.Allocator, labs: []const Lab): ![]u8 {
    let out = try unsafe { allocator.alloc(u8, labs.len * 3) };
    let offset: usize = 0;

    while (offset + 8 <= labs.len) {
        const bytes = sliceLabsToRgbBytes(labs[offset .. offset + 8]);
        let _li3: usize = 0; while (_li3 < 24) : (_li3 += 1) {
            out[offset * 3 + _li3] = bytes[_li3];
        }
        offset += 8;
    }

    const rem = labs.len - offset;
    if (rem > 0) {
        let padded: [8]Lab = undefined;
        let _li4: usize = 0; while (_li4 < 8) : (_li4 += 1) {
            padded[_li4] = if (_li4 < rem) labs[offset + _li4] else BLANK_LAB;
        }
        const bytes = sliceLabsToRgbBytes(&padded);
        for (i of 0..(rem * 3)) {
            out[offset * 3 + i] = bytes[i];
        }
    }

    return out;
}

/// Converts an exact 8-element `Lab` slice into `[8][3]u8`.
pub fn labsToRgbsChunk(labs: []const Lab): [8][3]u8 {
    return sliceLabsToSliceRgbs(labs);
}

/// Core 8-pixel SIMD pipeline: `Lab` -> CIE XYZ D65 -> `[8][3]u8`.
fn sliceLabsToSliceRgbs(labs: []const Lab): [8][3]u8 {
    const lab = labSliceToSimd(labs);
    const xyz = labsToXyzs(lab.c0, lab.c1, lab.c2);
    const rgb = xyzsToRgbs(xyz.c0, xyz.c1, xyz.c2);
    return simdToRgbArray(rgb.c0, rgb.c1, rgb.c2);
}

/// Core 8-pixel SIMD pipeline: `Lab` -> CIE XYZ D65 -> `[24]u8`.
fn sliceLabsToRgbBytes(labs: []const Lab): [24]u8 {
    const lab = labSliceToSimd(labs);
    const xyz = labsToXyzs(lab.c0, lab.c1, lab.c2);
    const rgb = xyzsToRgbs(xyz.c0, xyz.c1, xyz.c2);
    return simdToRgbBytes(rgb.c0, rgb.c1, rgb.c2);
}

/// Loads 8 `Lab` structs into planar `(L, a, b)` 8-lane `f32` vectors.
fn labSliceToSimd(labs: []const Lab): Vec8Triple {
    let l_arr: [8]f32 = undefined;
    let a_arr: [8]f32 = undefined;
    let b_arr: [8]f32 = undefined;
    let _li5: usize = 0; while (_li5 < 8) : (_li5 += 1) {
        l_arr[_li5] = labs[_li5].l;
        a_arr[_li5] = labs[_li5].a;
        b_arr[_li5] = labs[_li5].b;
    }
    return Vec8Triple {
        c0: l_arr,
        c1: a_arr,
        c2: b_arr,
    };
}

/// Converts planar 8-lane CIE L*a*b* channels into CIE XYZ D65.
fn labsToXyzs(l: Vec8f, a: Vec8f, b: Vec8f): Vec8Triple {
    const fy = (l + splatF(16.0)) / splatF(116.0);
    const fx = (a / splatF(500.0)) + fy;
    const fz = fy - (b / splatF(200.0));

    const xr_mask = fx > splatF(CBRT_EPSILON);
    const xr_true = fx * fx * fx;
    const xr_false = (fx * splatF(116.0) - splatF(16.0)) / splatF(KAPPA);
    const xr = @select(f32, xr_mask, xr_true, xr_false);

    const yr_mask = l > splatF(EPSILON * KAPPA);
    const yr_true = fy * fy * fy;
    const yr_false = l / splatF(KAPPA);
    const yr = @select(f32, yr_mask, yr_true, yr_false);

    const zr_mask = fz > splatF(CBRT_EPSILON);
    const zr_true = fz * fz * fz;
    const zr_false = (fz * splatF(116.0) - splatF(16.0)) / splatF(KAPPA);
    const zr = @select(f32, zr_mask, zr_true, zr_false);

    return Vec8Triple {
        c0: xr * splatF(WHITE_X),
        c1: yr,
        c2: zr * splatF(WHITE_Z),
    };
}

/// Converts planar 8-lane CIE XYZ D65 channels into sRGB `[0..255]` floating-point channels.
fn xyzsToRgbs(x: Vec8f, y: Vec8f, z: Vec8f): Vec8Triple {
    const r_lin = (x * splatF(3.240812398895283) + y * splatF(-1.5373084456298136)) +
        z * splatF(-0.4985865229069666);
    const g_lin = (x * splatF(-0.9692430170086407) + y * splatF(1.8759663029085742)) +
        z * splatF(0.04155503085668564);
    const b_lin = (x * splatF(0.055638398436112804) + y * splatF(-0.20400746093241362)) +
        z * splatF(1.0571295702861434);

    return Vec8Triple {
        c0: xyzsToRgbsMap(r_lin),
        c1: xyzsToRgbsMap(g_lin),
        c2: xyzsToRgbsMap(b_lin),
    };
}

/// Forward sRGB companding transfer function scaled to `[0..255]` across 8 lanes.
fn xyzsToRgbsMap(c: Vec8f): Vec8f {
    const mask = c > splatF(S_0);
    const false_branch = c * splatF(12.92);
    const raised = powf256Ps(c, splatF(1.0 / 2.4));
    const true_branch = raised * splatF(1.055) - splatF(0.055);
    const blended = @select(f32, mask, true_branch, false_branch);
    const clamped = @max(@min(blended, splatF(1.0)), splatF(0.0));
    return clamped * splatF(255.0);
}

/// Clamps and rounds a single `f32` channel in `[0..255]` safely to `u8`.
fn floatChannelToU8(v: f32): u8 {
    if (std.math.isNan(v) || v <= 0.0) return 0;
    if (v >= 255.0) return 255;
    return @intFromFloat(@round(v));
}

/// Packs planar `(R, G, B)` 8-lane vectors in `[0..255]` into `[8][3]u8`.
fn simdToRgbArray(r_vec: Vec8f, g_vec: Vec8f, b_vec: Vec8f): [8][3]u8 {
    const r_arr: [8]f32 = @bitCast(@round(r_vec));
    const g_arr: [8]f32 = @bitCast(@round(g_vec));
    const b_arr: [8]f32 = @bitCast(@round(b_vec));

    let rgbs: [8][3]u8 = undefined;
    let _li6: usize = 0; while (_li6 < 8) : (_li6 += 1) {
        rgbs[_li6] = [
            floatChannelToU8(r_arr[_li6]),
            floatChannelToU8(g_arr[_li6]),
            floatChannelToU8(b_arr[_li6]),
        ];
    }
    return rgbs;
}

/// Packs planar `(R, G, B)` 8-lane vectors in `[0..255]` into flat `[24]u8`.
fn simdToRgbBytes(r_vec: Vec8f, g_vec: Vec8f, b_vec: Vec8f): [24]u8 {
    const r_arr: [8]f32 = @bitCast(@round(r_vec));
    const g_arr: [8]f32 = @bitCast(@round(g_vec));
    const b_arr: [8]f32 = @bitCast(@round(b_vec));

    let bytes: [24]u8 = undefined;
    let _li7: usize = 0; while (_li7 < 8) : (_li7 += 1) {
        bytes[3 * _li7] = floatChannelToU8(r_arr[_li7]);
        bytes[3 * _li7 + 1] = floatChannelToU8(g_arr[_li7]);
        bytes[3 * _li7 + 2] = floatChannelToU8(b_arr[_li7]);
    }
    return bytes;
}
