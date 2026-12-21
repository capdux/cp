// Source: crates.io/lab@0.11.0 (https://github.com/TooManyBees/lab, MIT) | Upstream LOC: 1302 -> CP LOC: 1084 (83.3%)
// Tools for converting sRGB colors to CIE L*a*b* and cylindrical CIELCh color spaces,
// with both scalar and portable 8-lane SIMD batch conversion routines.
//
// RGB colors are represented as `u8` triples in `[0, 255]`, while L*a*b* and LCh colors
// are represented using `f32` channels (`Lab { l, a, b }`, `LCh { l, c, h }`).
//
// Converting single values:
//   - `Lab.fromRgb(rgb: [3]u8)` / `Lab.fromRgba(rgba: [4]u8)` / `lab.toRgb()`
//   - `LCh.fromRgb(rgb: [3]u8)` / `LCh.fromLab(lab: Lab)` / `lch.toLab()` / `lch.toRgb()`
//
// Converting slices (portable 8-lane SIMD accelerated):
//   - `rgbsToLabs(allocator, rgbs)` / `rgbBytesToLabs(allocator, bytes)`
//   - `labsToRgbs(allocator, labs)` / `labsToRgbBytes(allocator, labs)`

const std = @import("std");

import * as simd_math from "./simd_math.cp";
import * as simd_rgbs_to_labs from "./simd_rgbs_to_labs.cp";
import * as simd_labs_to_rgbs from "./simd_labs_to_rgbs.cp";

/// CIE κ parameter used in XYZ <-> L*a*b* continuity conversion (24389 / 27).
pub const KAPPA: f32 = 24389.0 / 27.0;

/// CIE ε parameter used in XYZ <-> L*a*b* continuity conversion (216 / 24389).
pub const EPSILON: f32 = 216.0 / 24389.0;

/// Cube root of `EPSILON` (6 / 29).
pub const CBRT_EPSILON: f32 = 6.0 / 29.0;

/// sRGB linear/gamma threshold S₀.
pub const S_0: f32 = 0.003130668442500564;

/// sRGB encoded threshold E₀ scaled to `[0..255]`.
pub const E_0_255: f32 = 3294.6 * S_0;

/// D65 reference white point X coordinate (computed from sRGB primaries).
pub const WHITE_X: f32 = 0.9504492182750991;

/// D65 reference white point Z coordinate (computed from sRGB primaries).
pub const WHITE_Z: f32 = 1.0889166484304715;

/// Struct representing a color in CIE L*a*b* color space.
pub struct Lab {
    /// Lightness L* in `[0, 100]`.
    l: f32,
    /// Green-red opponent channel a*.
    a: f32,
    /// Blue-yellow opponent channel b*.
    b: f32,

    /// Default black color `(0.0, 0.0, 0.0)`.
    pub const DEFAULT = Lab { l: 0.0, a: 0.0, b: 0.0 };

    /// Constructs a `Lab` from explicit `(l, a, b)` coordinates.
    pub static fn init(l: f32, a: f32, b: f32): Lab {
        return Lab { l: l, a: a, b: b };
    }

    /// Constructs a new `Lab` from an sRGB `[3]u8` triple.
    pub static fn fromRgb(rgb: [3]u8): Lab {
        return rgbToLab(rgb[0], rgb[1], rgb[2]);
    }

    /// Constructs a new `Lab` from a normalized sRGB `[3]f32` triple in `[0.0, 1.0]`.
    pub static fn fromRgbNormalized(rgb: [3]f32): Lab {
        return xyzToLab(rgbToXyzNormalized(rgb));
    }

    /// Constructs a new `Lab` from an sRGBA `[4]u8` quadruple (discarding alpha).
    pub static fn fromRgba(rgba: [4]u8): Lab {
        return Lab.fromRgb([rgba[0], rgba[1], rgba[2]]);
    }

    /// Constructs a new `Lab` from a normalized sRGBA `[4]f32` quadruple (discarding alpha).
    pub static fn fromRgbaNormalized(rgba: [4]f32): Lab {
        return Lab.fromRgbNormalized([rgba[0], rgba[1], rgba[2]]);
    }

    /// Converts this `Lab` color into an sRGB `[3]u8` triple.
    pub fn toRgb(): [3]u8 {
        return xyzToRgb(labToXyz(_));
    }

    /// Converts this `Lab` color into an sRGBA `[4]u8` quadruple with the given `alpha`.
    pub fn toRgba(alpha: u8): [4]u8 {
        const rgb = _.toRgb();
        return [rgb[0], rgb[1], rgb[2], alpha];
    }

    /// Converts this `Lab` color into a normalized sRGB `[3]f32` triple in `[0.0, 1.0]`.
    pub fn toRgbNormalized(): [3]f32 {
        return xyzToRgbNormalized(labToXyz(_));
    }

    /// Converts this `Lab` color into cylindrical `LCh`.
    pub fn toLch(): LCh {
        return LCh.fromLab(_);
    }

    /// Measures the squared Euclidean (CIE76 ΔE²) perceptual distance between two `Lab` colors.
    pub fn squaredDistance(other: Lab): f32 {
        const dl = _.l - other.l;
        const da = _.a - other.a;
        const db = _.b - other.b;
        return dl * dl + da * da + db * db;
    }

    /// Measures the Euclidean (CIE76 ΔE) perceptual distance between two `Lab` colors.
    pub fn distance(other: Lab): f32 {
        return @sqrt(_.squaredDistance(other));
    }

    /// Linearly interpolates between this `Lab` color and `other` at parameter `t` in `[0, 1]`.
    pub fn lerp(other: Lab, t: f32): Lab {
        return Lab {
            l: _.l + (other.l - _.l) * t,
            a: _.a + (other.a - _.a) * t,
            b: _.b + (other.b - _.b) * t,
        };
    }

    /// Exact channel-wise equality comparison.
    pub fn eql(other: Lab): bool {
        return _.l == other.l && _.a == other.a && _.b == other.b;
    }

    /// Approximate channel-wise equality within absolute tolerance `eps`.
    pub fn approxEql(other: Lab, eps: f32): bool {
        return @abs(_.l - other.l) <= eps &&
            @abs(_.a - other.a) <= eps &&
            @abs(_.b - other.b) <= eps;
    }

    /// Relative channel-wise equality matching `approx::RelativeEq` used by upstream tests.
    pub fn relativeEql(other: Lab, eps: f32, max_relative: f32): bool {
        return approxRelativeF32(_.l, other.l, eps, max_relative) &&
            approxRelativeF32(_.a, other.a, eps, max_relative) &&
            approxRelativeF32(_.b, other.b, eps, max_relative);
    }
}

/// Struct representing a color in cylindrical CIELCh color space.
pub struct LCh {
    /// Lightness L* in `[0, 100]`.
    l: f32,
    /// Chroma C* (radial distance from neutral axis).
    c: f32,
    /// Hue angle h in radians (`atan2(b*, a*)`).
    h: f32,

    /// Default black color `(0.0, 0.0, 0.0)`.
    pub const DEFAULT = LCh { l: 0.0, c: 0.0, h: 0.0 };

    /// Constructs an `LCh` from explicit `(l, c, h)` coordinates.
    pub static fn init(l: f32, c: f32, h: f32): LCh {
        return LCh { l: l, c: c, h: h };
    }

    /// Constructs a new `LCh` from an sRGB `[3]u8` triple.
    pub static fn fromRgb(rgb: [3]u8): LCh {
        return LCh.fromLab(Lab.fromRgb(rgb));
    }

    /// Constructs a new `LCh` from an sRGBA `[4]u8` quadruple (discarding alpha).
    pub static fn fromRgba(rgba: [4]u8): LCh {
        return LCh.fromLab(Lab.fromRgba(rgba));
    }

    /// Constructs a new `LCh` from a `Lab` color.
    pub static fn fromLab(lab: Lab): LCh {
        return LCh {
            l: lab.l,
            c: std.math.hypot(lab.a, lab.b),
            h: std.math.atan2(lab.b, lab.a),
        };
    }

    /// Converts this `LCh` color into an sRGB `[3]u8` triple.
    pub fn toRgb(): [3]u8 {
        return _.toLab().toRgb();
    }

    /// Converts this `LCh` color into a `Lab` color.
    pub fn toLab(): Lab {
        return Lab {
            l: _.l,
            a: _.c * @cos(_.h),
            b: _.c * @sin(_.h),
        };
    }

    /// Converts this `LCh` color into an sRGBA `[4]u8` quadruple with the given `alpha`.
    pub fn toRgba(alpha: u8): [4]u8 {
        return _.toLab().toRgba(alpha);
    }

    /// Exact channel-wise equality comparison.
    pub fn eql(other: LCh): bool {
        return _.l == other.l && _.c == other.c && _.h == other.h;
    }

    /// Approximate channel-wise equality within tolerance `eps`.
    pub fn approxEql(other: LCh, eps: f32): bool {
        return @abs(_.l - other.l) <= eps &&
            @abs(_.c - other.c) <= eps &&
            @abs(_.h - other.h) <= eps;
    }

    /// Relative channel-wise equality matching `approx::RelativeEq`.
    pub fn relativeEql(other: LCh, eps: f32, max_relative: f32): bool {
        return approxRelativeF32(_.l, other.l, eps, max_relative) &&
            approxRelativeF32(_.c, other.c, eps, max_relative) &&
            approxRelativeF32(_.h, other.h, eps, max_relative);
    }
}

/// Relative floating-point comparison helper matching `approx::relative_eq!`.
fn approxRelativeF32(a: f32, b: f32, eps: f32, max_relative: f32): bool {
    const diff = @abs(a - b);
    if (diff <= eps) return true;
    const largest = @max(@abs(a), @abs(b));
    return diff <= largest * max_relative;
}

/// Fused 3-term dot product `a0*b0 + a1*b1 + a2*b2` using `@mulAdd`.
fn mul3(a0: f32, a1: f32, a2: f32, b0: f32, b1: f32, b2: f32): f32 {
    return @mulAdd(f32, a2, b2, @mulAdd(f32, a1, b1, a0 * b0));
}

/// Converts a single sRGB `(r, g, b)` byte triple to `Lab`.
pub fn rgbToLab(r: u8, g: u8, b: u8): Lab {
    return xyzToLab(rgbToXyz(r, g, b));
}

/// Converts a single sRGB `(r, g, b)` byte triple to CIE XYZ D65.
pub fn rgbToXyz(r: u8, g: u8, b: u8): [3]f32 {
    return rgbToXyzInner(@floatFromInt(r), @floatFromInt(g), @floatFromInt(b));
}

/// Converts a normalized sRGB `[3]f32` triple in `[0.0, 1.0]` to CIE XYZ D65.
pub fn rgbToXyzNormalized(rgb: [3]f32): [3]f32 {
    return rgbToXyzInner(rgb[0] * 255.0, rgb[1] * 255.0, rgb[2] * 255.0);
}

/// Inverse sRGB companding for a single channel in `[0.0, 255.0]`.
fn rgbToXyzMap(c: f32): f32 {
    if (c > E_0_255) {
        const a_val: f32 = 0.055 * 255.0;
        const d_val: f32 = 1.055 * 255.0;
        return std.math.pow(f32, (c + a_val) / d_val, 2.4);
    }
    const d_low: f32 = 12.92 * 255.0;
    return c / d_low;
}

/// Inner scalar sRGB `[0..255]` -> CIE XYZ D65 matrix multiplication.
fn rgbToXyzInner(r_in: f32, g_in: f32, b_in: f32): [3]f32 {
    const r = rgbToXyzMap(r_in);
    const g = rgbToXyzMap(g_in);
    const b = rgbToXyzMap(b_in);

    const x = mul3(
        r,
        g,
        b,
        0.4124108464885388,
        0.3575845678529519,
        0.18045380393360833,
    );
    const y = mul3(
        r,
        g,
        b,
        0.21264934272065283,
        0.7151691357059038,
        0.07218152157344333,
    );
    const z = mul3(
        r,
        g,
        b,
        0.019331758429150258,
        0.11919485595098397,
        0.9503900340503373,
    );

    return [x, y, z];
}

/// CIE Lab cube-root transfer function for a single XYZ channel.
fn xyzToLabMap(c: f32): f32 {
    if (c > EPSILON) {
        return std.math.pow(f32, c, 1.0 / 3.0);
    }
    return (KAPPA * c + 16.0) / 116.0;
}

/// Converts a CIE XYZ D65 triple to `Lab`.
pub fn xyzToLab(xyz: [3]f32): Lab {
    const x = xyzToLabMap(xyz[0] / WHITE_X);
    const y = xyzToLabMap(xyz[1]);
    const z = xyzToLabMap(xyz[2] / WHITE_Z);

    return Lab {
        l: (116.0 * y) - 16.0,
        a: 500.0 * (x - y),
        b: 200.0 * (y - z),
    };
}

/// Converts a `Lab` color to CIE XYZ D65.
pub fn labToXyz(lab: Lab): [3]f32 {
    const fy = (lab.l + 16.0) / 116.0;
    const fx = (lab.a / 500.0) + fy;
    const fz = fy - (lab.b / 200.0);

    const xr = if (fx > CBRT_EPSILON)
        fx * fx * fx
    else
        ((fx * 116.0) - 16.0) / KAPPA;

    const yr = if (lab.l > EPSILON * KAPPA)
        fy * fy * fy
    else
        lab.l / KAPPA;

    const zr = if (fz > CBRT_EPSILON)
        fz * fz * fz
    else
        ((fz * 116.0) - 16.0) / KAPPA;

    return [xr * WHITE_X, yr, zr * WHITE_Z];
}

/// Forward sRGB companding transfer function clamped to `[0.0, 1.0]`.
fn xyzToRgbMap(c: f32): f32 {
    const v = if (c > S_0)
        1.055 * std.math.pow(f32, c, 1.0 / 2.4) - 0.055
    else
        12.92 * c;
    return @max(@min(v, 1.0), 0.0);
}

/// Converts a CIE XYZ D65 triple to normalized sRGB `[3]f32` in `[0.0, 1.0]`.
pub fn xyzToRgbNormalized(xyz: [3]f32): [3]f32 {
    const x = xyz[0];
    const y = xyz[1];
    const z = xyz[2];

    const r = mul3(
        x,
        y,
        z,
        3.240812398895283,
        -1.5373084456298136,
        -0.4985865229069666,
    );
    const g = mul3(
        x,
        y,
        z,
        -0.9692430170086407,
        1.8759663029085742,
        0.04155503085668564,
    );
    const b = mul3(
        x,
        y,
        z,
        0.055638398436112804,
        -0.20400746093241362,
        1.0571295702861434,
    );

    return [xyzToRgbMap(r), xyzToRgbMap(g), xyzToRgbMap(b)];
}

/// Converts a CIE XYZ D65 triple to an sRGB `[3]u8` triple.
pub fn xyzToRgb(xyz: [3]f32): [3]u8 {
    const rgb = xyzToRgbNormalized(xyz);
    return [
        @intFromFloat(@round(rgb[0] * 255.0)),
        @intFromFloat(@round(rgb[1] * 255.0)),
        @intFromFloat(@round(rgb[2] * 255.0)),
    ];
}

/// Converts a slice of `[3]u8` RGB colors to an owned slice of `Lab` values (SIMD-accelerated).
pub fn rgbsToLabs(allocator: std.mem.Allocator, rgbs: []const [3]u8): ![]Lab {
    return simd_rgbs_to_labs.rgbsToLabs(allocator, rgbs);
}

/// Converts a flat slice of RGB bytes into an owned slice of `Lab` values (SIMD-accelerated).
pub fn rgbBytesToLabs(allocator: std.mem.Allocator, bytes: []const u8): ![]Lab {
    return simd_rgbs_to_labs.rgbBytesToLabs(allocator, bytes);
}

/// Converts a slice of `Lab` values into an owned slice of `[3]u8` RGB triples (SIMD-accelerated).
pub fn labsToRgbs(allocator: std.mem.Allocator, labs: []const Lab): ![][3]u8 {
    return simd_labs_to_rgbs.labsToRgbs(allocator, labs);
}

/// Converts a slice of `Lab` values into an owned flat `[]u8` slice of RGB bytes (SIMD-accelerated).
pub fn labsToRgbBytes(allocator: std.mem.Allocator, labs: []const Lab): ![]u8 {
    return simd_labs_to_rgbs.labsToRgbBytes(allocator, labs);
}

/// Scalar reference implementation of `rgbsToLabs` (mirrors `lab::__scalar::rgbs_to_labs`).
pub fn scalarRgbsToLabs(allocator: std.mem.Allocator, rgbs: []const [3]u8): ![]Lab {
    let out = try unsafe { allocator.alloc(Lab, rgbs.len) };
    for (i of 0..rgbs.len) {
        out[i] = Lab.fromRgb(rgbs[i]);
    }
    return out;
}

/// Scalar reference implementation of `rgbBytesToLabs` (mirrors `lab::__scalar::rgb_bytes_to_labs`).
pub fn scalarRgbBytesToLabs(allocator: std.mem.Allocator, bytes: []const u8): ![]Lab {
    const count = bytes.len / 3;
    let out = try unsafe { allocator.alloc(Lab, count) };
    for (i of 0..count) {
        out[i] = rgbToLab(bytes[3 * i], bytes[3 * i + 1], bytes[3 * i + 2]);
    }
    return out;
}

/// Scalar reference implementation of `labsToRgbs` (mirrors `lab::__scalar::labs_to_rgbs`).
pub fn scalarLabsToRgbs(allocator: std.mem.Allocator, labs: []const Lab): ![][3]u8 {
    let out = try unsafe { allocator.alloc([3]u8, labs.len) };
    for (i of 0..labs.len) {
        out[i] = labs[i].toRgb();
    }
    return out;
}

/// Scalar reference implementation of `labsToRgbBytes` (mirrors `lab::__scalar::labs_to_rgb_bytes`).
pub fn scalarLabsToRgbBytes(allocator: std.mem.Allocator, labs: []const Lab): ![]u8 {
    let out = try unsafe { allocator.alloc(u8, labs.len * 3) };
    for (i of 0..labs.len) {
        const rgb = labs[i].toRgb();
        out[3 * i] = rgb[0];
        out[3 * i + 1] = rgb[1];
        out[3 * i + 2] = rgb[2];
    }
    return out;
}

/// Converts a flat slice of RGBA bytes (`[r, g, b, a, ...]`) into an owned slice of `Lab` values,
/// discarding the alpha channel. Trailing bytes beyond a multiple of 4 are ignored.
pub fn rgbaBytesToLabs(allocator: std.mem.Allocator, bytes: []const u8): ![]Lab {
    const count = bytes.len / 4;
    let out = try unsafe { allocator.alloc(Lab, count) };
    for (i of 0..count) {
        out[i] = rgbToLab(bytes[4 * i], bytes[4 * i + 1], bytes[4 * i + 2]);
    }
    return out;
}

/// Converts a slice of `Lab` values into an owned flat `[]u8` slice of RGBA bytes with fixed `alpha`.
pub fn labsToRgbaBytes(allocator: std.mem.Allocator, labs: []const Lab, alpha: u8): ![]u8 {
    let out = try unsafe { allocator.alloc(u8, labs.len * 4) };
    for (i of 0..labs.len) {
        const rgb = labs[i].toRgb();
        out[4 * i] = rgb[0];
        out[4 * i + 1] = rgb[1];
        out[4 * i + 2] = rgb[2];
        out[4 * i + 3] = alpha;
    }
    return out;
}

/// Converts a slice of `[3]u8` RGB colors into an owned slice of cylindrical `LCh` colors.
pub fn rgbsToLchs(allocator: std.mem.Allocator, rgbs: []const [3]u8): ![]LCh {
    const labs = try rgbsToLabs(allocator, rgbs);
    defer { unsafe { allocator.free(labs); } }
    let out = try unsafe { allocator.alloc(LCh, labs.len) };
    for (i of 0..labs.len) {
        out[i] = LCh.fromLab(labs[i]);
    }
    return out;
}

/// Converts a slice of cylindrical `LCh` colors into an owned slice of `[3]u8` RGB triples.
pub fn lchsToRgbs(allocator: std.mem.Allocator, lchs: []const LCh): ![][3]u8 {
    let labs = try unsafe { allocator.alloc(Lab, lchs.len) };
    defer { unsafe { allocator.free(labs); } }
    for (i of 0..lchs.len) {
        labs[i] = lchs[i].toLab();
    }
    return labsToRgbs(allocator, labs);
}

/// Converts a slice of `Lab` values into `[]LCh` in place-allocated output slice.
pub fn labsToLchs(allocator: std.mem.Allocator, labs: []const Lab): ![]LCh {
    let out = try unsafe { allocator.alloc(LCh, labs.len) };
    for (i of 0..labs.len) {
        out[i] = LCh.fromLab(labs[i]);
    }
    return out;
}

/// Converts a slice of `LCh` values into `[]Lab`.
pub fn lchsToLabs(allocator: std.mem.Allocator, lchs: []const LCh): ![]Lab {
    let out = try unsafe { allocator.alloc(Lab, lchs.len) };
    for (i of 0..lchs.len) {
        out[i] = lchs[i].toLab();
    }
    return out;
}
