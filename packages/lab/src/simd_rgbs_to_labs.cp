// Portable 8-lane SIMD conversion from sRGB `[u8; 3]` and flat RGB byte slices to CIE L*a*b*.
// Mirrors `crates.io/lab@0.11.0/src/simd/rgbs_to_labs.rs`.

const std = @import("std");
import { Lab, EPSILON, E_0_255, KAPPA, WHITE_X, WHITE_Z } from "./index.cp";
import { Vec8f, splatF, powf256Ps } from "./simd_math.cp";

const BLANK_RGB: [3]u8 = [0, 0, 0];

/// Triple of 8-lane SIMD vectors (e.g. `(R, G, B)`, `(X, Y, Z)`, or `(L, a, b)`).
pub struct Vec8Triple {
    c0: Vec8f,
    c1: Vec8f,
    c2: Vec8f,
}

/// Converts a slice of `[3]u8` RGB colors into an owned slice of `Lab` values using 8-lane SIMD.
/// Caller owns the returned slice and must free it with `allocator.free(...)`.
pub fn rgbsToLabs(allocator: std.mem.Allocator, rgbs: []const [3]u8): ![]Lab {
    let out = try unsafe { allocator.alloc(Lab, rgbs.len) };
    let offset: usize = 0;

    while (offset + 8 <= rgbs.len) {
        const labs = sliceRgbsToSliceLabs(rgbs[offset .. offset + 8]);
        let _li1: usize = 0; while (_li1 < 8) : (_li1 += 1) {
            out[offset + _li1] = labs[_li1];
        }
        offset += 8;
    }

    // Pad trailing remainder to 8 elements so all outputs use identical SIMD math.
    const rem = rgbs.len - offset;
    if (rem > 0) {
        let padded: [8][3]u8 = undefined;
        let _li2: usize = 0; while (_li2 < 8) : (_li2 += 1) {
            padded[_li2] = if (_li2 < rem) rgbs[offset + _li2] else BLANK_RGB;
        }
        const labs = sliceRgbsToSliceLabs(&padded);
        for (i of 0..rem) {
            out[offset + i] = labs[i];
        }
    }

    return out;
}

/// Converts a flat slice of RGB bytes (`[r0, g0, b0, r1, g1, b1, ...]`) into an owned slice of `Lab`
/// values using 8-lane SIMD. Trailing bytes beyond a multiple of 3 are ignored.
pub fn rgbBytesToLabs(allocator: std.mem.Allocator, bytes: []const u8): ![]Lab {
    const count = bytes.len / 3;
    let out = try unsafe { allocator.alloc(Lab, count) };
    let byte_offset: usize = 0;
    let out_offset: usize = 0;

    while (byte_offset + 24 <= bytes.len) {
        const labs = sliceBytesToSliceLabs(bytes[byte_offset .. byte_offset + 24]);
        let _li3: usize = 0; while (_li3 < 8) : (_li3 += 1) {
            out[out_offset + _li3] = labs[_li3];
        }
        byte_offset += 24;
        out_offset += 8;
    }

    const rem_bytes = bytes.len - byte_offset;
    const rem_pixels = rem_bytes / 3;
    if (rem_pixels > 0) {
        let padded: [24]u8 = std.mem.zeroes([24]u8);
        for (i of 0..(rem_pixels * 3)) {
            padded[i] = bytes[byte_offset + i];
        }
        const labs = sliceBytesToSliceLabs(&padded);
        for (i of 0..rem_pixels) {
            out[out_offset + i] = labs[i];
        }
    }

    return out;
}

/// Converts an exact 8-pixel slice of `[3]u8` RGB triples into `[8]Lab`.
pub fn rgbsToLabsChunk(rgbs: []const [3]u8): [8]Lab {
    return sliceRgbsToSliceLabs(rgbs);
}

/// Core 8-pixel SIMD pipeline: `[3]u8` -> linear XYZ -> CIE L*a*b*.
fn sliceRgbsToSliceLabs(rgbs: []const [3]u8): [8]Lab {
    const rgb = rgbTriplesToSimd(rgbs);
    const xyz = rgbsToXyzs(rgb.c0, rgb.c1, rgb.c2);
    const lab = xyzsToLabs(xyz.c0, xyz.c1, xyz.c2);
    return simdToLabArray(lab.c0, lab.c1, lab.c2);
}

/// Core 8-pixel SIMD pipeline from 24 flat RGB bytes -> linear XYZ -> CIE L*a*b*.
fn sliceBytesToSliceLabs(bytes: []const u8): [8]Lab {
    const rgb = byteSliceToSimd(bytes);
    const xyz = rgbsToXyzs(rgb.c0, rgb.c1, rgb.c2);
    const lab = xyzsToLabs(xyz.c0, xyz.c1, xyz.c2);
    return simdToLabArray(lab.c0, lab.c1, lab.c2);
}

/// Loads 8 `[3]u8` triples into planar `(R, G, B)` 8-lane `f32` vectors.
fn rgbTriplesToSimd(rgbs: []const [3]u8): Vec8Triple {
    let r_arr: [8]f32 = undefined;
    let g_arr: [8]f32 = undefined;
    let b_arr: [8]f32 = undefined;
    let _li4: usize = 0; while (_li4 < 8) : (_li4 += 1) {
        r_arr[_li4] = @floatFromInt(rgbs[_li4][0]);
        g_arr[_li4] = @floatFromInt(rgbs[_li4][1]);
        b_arr[_li4] = @floatFromInt(rgbs[_li4][2]);
    }
    return Vec8Triple {
        c0: r_arr,
        c1: g_arr,
        c2: b_arr,
    };
}

/// Loads 24 interleaved RGB bytes into planar `(R, G, B)` 8-lane `f32` vectors.
fn byteSliceToSimd(bytes: []const u8): Vec8Triple {
    let r_arr: [8]f32 = undefined;
    let g_arr: [8]f32 = undefined;
    let b_arr: [8]f32 = undefined;
    let _li5: usize = 0; while (_li5 < 8) : (_li5 += 1) {
        r_arr[_li5] = @floatFromInt(bytes[3 * _li5]);
        g_arr[_li5] = @floatFromInt(bytes[3 * _li5 + 1]);
        b_arr[_li5] = @floatFromInt(bytes[3 * _li5 + 2]);
    }
    return Vec8Triple {
        c0: r_arr,
        c1: g_arr,
        c2: b_arr,
    };
}

/// Converts planar 8-lane sRGB channels `(r, g, b)` in `[0..255]` into CIE XYZ D65.
fn rgbsToXyzs(r_in: Vec8f, g_in: Vec8f, b_in: Vec8f): Vec8Triple {
    const r = rgbsToXyzsMap(r_in);
    const g = rgbsToXyzsMap(g_in);
    const b = rgbsToXyzsMap(b_in);

    const x = (r * splatF(0.4124108464885388) + g * splatF(0.3575845678529519)) +
        b * splatF(0.18045380393360833);
    const y = (r * splatF(0.21264934272065283) + g * splatF(0.7151691357059038)) +
        b * splatF(0.07218152157344333);
    const z = (r * splatF(0.019331758429150258) + g * splatF(0.11919485595098397)) +
        b * splatF(0.9503900340503373);

    return Vec8Triple { c0: x, c1: y, c2: z };
}

/// Inverse sRGB companding transfer function across 8 lanes.
fn rgbsToXyzsMap(c: Vec8f): Vec8f {
    const mask = c > splatF(E_0_255);

    const a_val: f32 = 0.055 * 255.0;
    const d_high: f32 = 1.055 * 255.0;
    const t0 = (c + splatF(a_val)) / splatF(d_high);
    const true_branch = powf256Ps(t0, splatF(2.4));

    const d_low: f32 = 12.92 * 255.0;
    const false_branch = c / splatF(d_low);

    return @select(f32, mask, true_branch, false_branch);
}

/// Converts planar 8-lane CIE XYZ D65 channels into CIE L*a*b*.
fn xyzsToLabs(x_in: Vec8f, y_in: Vec8f, z_in: Vec8f): Vec8Triple {
    const x = xyzsToLabsMap(x_in / splatF(WHITE_X));
    const y = xyzsToLabsMap(y_in);
    const z = xyzsToLabsMap(z_in / splatF(WHITE_Z));

    const l = y * splatF(116.0) + splatF(-16.0);
    const a = (x - y) * splatF(500.0);
    const b = (y - z) * splatF(200.0);

    return Vec8Triple { c0: l, c1: a, c2: b };
}

/// CIE Lab cube-root transfer function across 8 lanes.
fn xyzsToLabsMap(c: Vec8f): Vec8f {
    const mask = c > splatF(EPSILON);
    const false_branch = (c * splatF(KAPPA) + splatF(16.0)) / splatF(116.0);
    const true_branch = powf256Ps(c, splatF(1.0 / 3.0));
    return @select(f32, mask, true_branch, false_branch);
}

/// Packs planar `(L, a, b)` 8-lane vectors back into an array of 8 `Lab` structs.
fn simdToLabArray(l_vec: Vec8f, a_vec: Vec8f, b_vec: Vec8f): [8]Lab {
    const l_arr: [8]f32 = @bitCast(l_vec);
    const a_arr: [8]f32 = @bitCast(a_vec);
    const b_arr: [8]f32 = @bitCast(b_vec);

    let labs: [8]Lab = undefined;
    let _li6: usize = 0; while (_li6 < 8) : (_li6 += 1) {
        labs[_li6] = Lab {
            l: l_arr[_li6],
            a: a_arr[_li6],
            b: b_arr[_li6],
        };
    }
    return labs;
}
