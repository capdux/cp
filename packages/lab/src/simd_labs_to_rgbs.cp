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
    let out = try allocator.alloc([3]u8, labs.len);
    let offset: usize = 0;

    while (offset + 8 <= labs.len) {
        const rgbs = sliceLabsToSliceRgbs(labs[offset .. offset + 8]);
        for (i of 0..8) {
            out[offset + i] = rgbs[i];
        }
        offset += 8;
    }

    const rem = labs.len - offset;
    if (rem > 0) {
        let padded: [8]Lab = undefined;
        for (i of 0..8) {
            padded[i] = if (i < rem) labs[offset + i] else BLANK_LAB;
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
    let out = try allocator.alloc(u8, labs.len * 3);
    let offset: usize = 0;

    while (offset + 8 <= labs.len) {
        const bytes = sliceLabsToRgbBytes(labs[offset .. offset + 8]);
        for (i of 0..24) {
            out[offset * 3 + i] = bytes[i];
        }
        offset += 8;
    }

    const rem = labs.len - offset;
    if (rem > 0) {
        let padded: [8]Lab = undefined;
        for (i of 0..8) {
            padded[i] = if (i < rem) labs[offset + i] else BLANK_LAB;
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
    for (i of 0..8) {
        l_arr[i] = labs[i].l;
        a_arr[i] = labs[i].a;
        b_arr[i] = labs[i].b;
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
    const r_arr: [8]f32 = @round(r_vec);
    const g_arr: [8]f32 = @round(g_vec);
    const b_arr: [8]f32 = @round(b_vec);

    let rgbs: [8][3]u8 = undefined;
    for (i of 0..8) {
        rgbs[i] = [
            floatChannelToU8(r_arr[i]),
            floatChannelToU8(g_arr[i]),
            floatChannelToU8(b_arr[i]),
        ];
    }
    return rgbs;
}

/// Packs planar `(R, G, B)` 8-lane vectors in `[0..255]` into flat `[24]u8`.
fn simdToRgbBytes(r_vec: Vec8f, g_vec: Vec8f, b_vec: Vec8f): [24]u8 {
    const r_arr: [8]f32 = @round(r_vec);
    const g_arr: [8]f32 = @round(g_vec);
    const b_arr: [8]f32 = @round(b_vec);

    let bytes: [24]u8 = undefined;
    for (i of 0..8) {
        bytes[3 * i] = floatChannelToU8(r_arr[i]);
        bytes[3 * i + 1] = floatChannelToU8(g_arr[i]);
        bytes[3 * i + 2] = floatChannelToU8(b_arr[i]);
    }
    return bytes;
}
