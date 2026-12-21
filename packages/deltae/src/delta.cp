// packages/deltae/src/delta.cp — CIE76, CIE94 (G/T), CIEDE2000, and CMC(l:c) Delta E formulas

const std = @import("std");
import { LabValue } from "./color.cp";

/// Mathematical constant pi in single-precision floating point.
pub const PI_F32: f32 = 3.14159265358979323846;

/// Convert degrees to radians.
pub fn toRadians(deg: f32): f32 {
    return deg * (PI_F32 / 180.0);
}

/// Convert radians to degrees.
pub fn toDegrees(rad: f32): f32 {
    return rad * (180.0 / PI_F32);
}

/// Raise an `f32` value to a non-negative integer power.
pub fn powiF32(base: f32, exp: i32): f32 {
    if (exp == 0) return 1.0;
    let neg = exp < 0;
    let n: u32 = @intCast(if (neg) -exp else exp);
    let result: f32 = 1.0;
    let factor = base;
    while (n > 0) {
        if ((n & 1) == 1) {
            result *= factor;
        }
        factor *= factor;
        n >>= 1;
    }
    return if (neg) 1.0 / result else result;
}

/// Round an `f32` value to `places` decimal places.
pub fn roundF32(val: f32, places: i32): f32 {
    let mult = powiF32(10.0, places);
    return @round(val * mult) / mult;
}

/// Compute hue angle h' in degrees in the range `[0.0, 360.0)`.
pub fn getHPrime(a: f32, b: f32): f32 {
    let h_prime = toDegrees(std.math.atan2(b, a));
    if (h_prime < 0.0) {
        return h_prime + 360.0;
    }
    return h_prime;
}

/// Supported Delta E color difference methods.
pub enum DEMethodKind {
    /// CIE Delta E 2000 (default perceptual standard).
    DE2000,
    /// CMC l:c with custom lightness and chroma tolerances.
    DECMC,
    /// CIE Delta E 1994 weighted for graphic arts.
    DE1994G,
    /// CIE Delta E 1994 weighted for textiles.
    DE1994T,
    /// CIE Delta E 1976 (Euclidean distance in Lab space).
    DE1976,
}

/// Delta E calculation method with optional CMC(l:c) tolerance weights.
pub struct DEMethod {
    pub kind: DEMethodKind,
    pub tl: f32,
    pub tc: f32,

    /// Standard CIE2000 method.
    pub static fn de2000(): DEMethod {
        return DEMethod { kind: .DE2000, tl: 1.0, tc: 1.0 };
    }

    /// Standard CIE1976 method.
    pub static fn de1976(): DEMethod {
        return DEMethod { kind: .DE1976, tl: 1.0, tc: 1.0 };
    }

    /// CIE1994 method weighted for graphics (`kL=1, K1=0.045, K2=0.015`).
    pub static fn de1994G(): DEMethod {
        return DEMethod { kind: .DE1994G, tl: 1.0, tc: 1.0 };
    }

    /// CIE1994 method weighted for textiles (`kL=2, K1=0.048, K2=0.014`).
    pub static fn de1994T(): DEMethod {
        return DEMethod { kind: .DE1994T, tl: 1.0, tc: 1.0 };
    }

    /// CMC(l:c) method with custom lightness (`tl`) and chroma (`tc`) tolerances.
    pub static fn deCmc(tl: f32, tc: f32): DEMethod {
        return DEMethod { kind: .DECMC, tl: tl, tc: tc };
    }

    /// Default Delta E method (DE2000).
    pub static fn defaultMethod(): DEMethod {
        return DEMethod.de2000();
    }

    /// Compare two `DEMethod` values for equality.
    pub fn eql(other: DEMethod): bool {
        if (_.kind != other.kind) return false;
        if (_.kind == .DECMC) {
            return _.tl == other.tl && _.tc == other.tc;
        }
        return true;
    }

    /// Format this `DEMethod` into a human-readable string matching upstream `Display`.
    pub fn format(alloc: std.mem.Allocator): std.mem.Allocator.Error![]u8 {
        return switch (_.kind) {
            .DE2000 => unsafe { alloc.dupe(u8, "DE2000") },
            .DE1976 => unsafe { alloc.dupe(u8, "DE1976") },
            .DE1994G => unsafe { alloc.dupe(u8, "DE1994G") },
            .DE1994T => unsafe { alloc.dupe(u8, "DE1994T") },
            .DECMC => {
                if (_.tl == 1.0 && _.tc == 1.0) {
                    return unsafe { alloc.dupe(u8, "DECMC1") };
                }
                if (_.tl == 2.0 && _.tc == 1.0) {
                    return unsafe { alloc.dupe(u8, "DECMC2") };
                }
                return std.fmt.allocPrint(alloc, "DECMC({d:.2}:{d:.2})", .{ _.tl, _.tc });
            },
        };
    }
}

/// Predefined CIE2000 method constant.
pub const DE2000: DEMethod = DEMethod { kind: .DE2000, tl: 1.0, tc: 1.0 };
/// Predefined CIE1976 method constant.
pub const DE1976: DEMethod = DEMethod { kind: .DE1976, tl: 1.0, tc: 1.0 };
/// Predefined CIE1994 Graphics method constant.
pub const DE1994G: DEMethod = DEMethod { kind: .DE1994G, tl: 1.0, tc: 1.0 };
/// Predefined CIE1994 Textiles method constant.
pub const DE1994T: DEMethod = DEMethod { kind: .DE1994T, tl: 1.0, tc: 1.0 };
/// Predefined CMC(1:1) method constant (imperceptibility).
pub const DECMC1: DEMethod = DEMethod { kind: .DECMC, tl: 1.0, tc: 1.0 };
/// Predefined CMC(2:1) method constant (acceptability).
pub const DECMC2: DEMethod = DEMethod { kind: .DECMC, tl: 2.0, tc: 1.0 };

/// Compute Delta E 1976 (Euclidean distance in CIE Lab space).
pub fn deltaE1976(lab0: LabValue, lab1: LabValue): f32 {
    let dl = lab0.l - lab1.l;
    let da = lab0.a - lab1.a;
    let db = lab0.b - lab1.b;
    return @sqrt(dl * dl + da * da + db * db);
}

/// Compute Delta E 1994 weighted for textiles (`textiles = true`) or graphics (`textiles = false`).
pub fn deltaE1994(lab0: LabValue, lab1: LabValue, textiles: bool): f32 {
    let delta_l = lab0.l - lab1.l;
    let chroma_0 = @sqrt(lab0.a * lab0.a + lab0.b * lab0.b);
    let chroma_1 = @sqrt(lab1.a * lab1.a + lab1.b * lab1.b);
    let delta_chroma = chroma_0 - chroma_1;
    let delta_a = lab0.a - lab1.a;
    let delta_b = lab0.b - lab1.b;
    let hue_sq = delta_a * delta_a + delta_b * delta_b - delta_chroma * delta_chroma;
    let delta_hue = @sqrt(if (hue_sq < 0.0) @as(f32, 0.0) else hue_sq);

    let kl: f32 = if (textiles) 2.0 else 1.0;
    let k1: f32 = if (textiles) 0.048 else 0.045;
    let k2: f32 = if (textiles) 0.014 else 0.015;

    let s_l: f32 = 1.0;
    let s_c: f32 = 1.0 + k1 * chroma_0;
    let s_h: f32 = 1.0 + k2 * chroma_0;

    let term_l = delta_l / (kl * s_l);
    let term_c = delta_chroma / s_c;
    let term_h = delta_hue / s_h;

    return @sqrt(term_l * term_l + term_c * term_c + term_h * term_h);
}

/// Compute Delta E 1994 for Graphic Arts (`kL = 1, K1 = 0.045, K2 = 0.015`).
pub fn deltaE1994G(lab0: LabValue, lab1: LabValue): f32 {
    return deltaE1994(lab0, lab1, false);
}

/// Compute Delta E 1994 for Textiles (`kL = 2, K1 = 0.048, K2 = 0.014`).
pub fn deltaE1994T(lab0: LabValue, lab1: LabValue): f32 {
    return deltaE1994(lab0, lab1, true);
}

/// Compute CIE Delta E 2000 (CIEDE2000) perceptual color difference.
pub fn deltaE2000(lab0: LabValue, lab1: LabValue): f32 {
    let chroma_0 = @sqrt(lab0.a * lab0.a + lab0.b * lab0.b);
    let chroma_1 = @sqrt(lab1.a * lab1.a + lab1.b * lab1.b);

    let c_bar = (chroma_0 + chroma_1) / 2.0;
    let c_bar_7 = powiF32(c_bar, 7);
    let pow25_7 = powiF32(25.0, 7);

    let g = 0.5 * (1.0 - @sqrt(c_bar_7 / (c_bar_7 + pow25_7)));

    let a_prime_0 = lab0.a * (1.0 + g);
    let a_prime_1 = lab1.a * (1.0 + g);

    let c_prime_0 = @sqrt(a_prime_0 * a_prime_0 + lab0.b * lab0.b);
    let c_prime_1 = @sqrt(a_prime_1 * a_prime_1 + lab1.b * lab1.b);

    let l_bar_prime = (lab0.l + lab1.l) / 2.0;
    let c_bar_prime = (c_prime_0 + c_prime_1) / 2.0;

    let h_prime_0 = getHPrime(a_prime_0, lab0.b);
    let h_prime_1 = getHPrime(a_prime_1, lab1.b);

    let h_diff = h_prime_0 - h_prime_1;
    let h_bar_prime: f32 = 0.0;
    if (@abs(h_diff) > 180.0) {
        if (h_diff < 360.0) {
            h_bar_prime = (h_prime_0 + h_prime_1 + 360.0) / 2.0;
        } else {
            h_bar_prime = (h_prime_0 + h_prime_1 - 360.0) / 2.0;
        }
    } else {
        h_bar_prime = (h_prime_0 + h_prime_1) / 2.0;
    }

    let t = 1.0
        - 0.17 * @cos(toRadians(h_bar_prime - 30.0))
        + 0.24 * @cos(toRadians(2.0 * h_bar_prime))
        + 0.32 * @cos(toRadians(3.0 * h_bar_prime + 6.0))
        - 0.20 * @cos(toRadians(4.0 * h_bar_prime - 63.0));

    let delta_h = h_prime_1 - h_prime_0;
    if (delta_h > 180.0 && h_prime_1 <= h_prime_0) {
        delta_h += 360.0;
    } else if (delta_h > 180.0) {
        delta_h -= 360.0;
    }

    let delta_l_prime = lab1.l - lab0.l;
    let delta_c_prime = c_prime_1 - c_prime_0;
    let delta_h_prime = 2.0 * @sqrt(c_prime_0 * c_prime_1) * @sin(toRadians(delta_h) / 2.0);

    let l_minus_50_sq = (l_bar_prime - 50.0) * (l_bar_prime - 50.0);
    let s_l = 1.0 + ((0.015 * l_minus_50_sq) / @sqrt(20.0 + l_minus_50_sq));
    let s_c = 1.0 + 0.045 * c_bar_prime;
    let s_h = 1.0 + 0.015 * c_bar_prime * t;

    let theta_exp = (h_bar_prime - 275.0) / 25.0;
    let delta_theta = 30.0 * @exp(-(theta_exp * theta_exp));
    let c_bar_prime_7 = powiF32(c_bar_prime, 7);
    let r_c = 2.0 * @sqrt(c_bar_prime_7 / (c_bar_prime_7 + pow25_7));
    let r_t = -(r_c * @sin(toRadians(2.0 * delta_theta)));

    let k_l: f32 = 1.0;
    let k_c: f32 = 1.0;
    let k_h: f32 = 1.0;

    let dl_term = delta_l_prime / (k_l * s_l);
    let dc_term = delta_c_prime / (k_c * s_c);
    let dh_term = delta_h_prime / (k_h * s_h);

    let sum = dl_term * dl_term + dc_term * dc_term + dh_term * dh_term + r_t * dc_term * dh_term;
    return @sqrt(if (sum < 0.0) @as(f32, 0.0) else sum);
}

/// Compute CMC(l:c) color difference with lightness tolerance `tolerance_l` and chroma tolerance `tolerance_c`.
pub fn deltaECmc(lab0: LabValue, lab1: LabValue, tolerance_l: f32, tolerance_c: f32): f32 {
    let chroma_0 = @sqrt(lab0.a * lab0.a + lab0.b * lab0.b);
    let chroma_1 = @sqrt(lab1.a * lab1.a + lab1.b * lab1.b);
    let delta_c = chroma_0 - chroma_1;

    let delta_l = lab0.l - lab1.l;
    let delta_a = lab0.a - lab1.a;
    let delta_b = lab0.b - lab1.b;
    let hue_sq = delta_a * delta_a + delta_b * delta_b - delta_c * delta_c;
    let delta_h = @sqrt(if (hue_sq < 0.0) @as(f32, 0.0) else hue_sq);

    let s_l: f32 = if (lab0.l < 16.0) {
        0.511
    } else {
        (0.040975 * lab0.l) / (1.0 + (0.01765 * lab0.l))
    };

    let s_c = ((0.0638 * chroma_0) / (1.0 + (0.0131 * chroma_0))) + 0.638;

    let h = toDegrees(std.math.atan2(lab0.b, lab0.a));
    let h_1 = if (h >= 0.0) h else h + 360.0;

    let c4 = powiF32(chroma_0, 4);
    let f = @sqrt(c4 / (c4 + 1900.0));

    let t: f32 = if (h_1 >= 164.0 && h_1 < 345.0) {
        0.56 + @abs(0.2 * @cos(toRadians(h_1 + 168.0)))
    } else {
        0.36 + @abs(0.4 * @cos(toRadians(h_1 + 35.0)))
    };

    let s_h = s_c * (f * t + 1.0 - f);

    let tl_term = delta_l / (tolerance_l * s_l);
    let tc_term = delta_c / (tolerance_c * s_c);
    let th_term = delta_h / s_h;

    return @sqrt(tl_term * tl_term + tc_term * tc_term + th_term * th_term);
}

/// Dispatch Delta E computation for two `LabValue` colors using the given `DEMethod`.
pub fn computeDeltaEValue(reference: LabValue, sample: LabValue, method: DEMethod): f32 {
    return switch (method.kind) {
        .DE1976 => deltaE1976(reference, sample),
        .DE1994T => deltaE1994(reference, sample, true),
        .DE1994G => deltaE1994(reference, sample, false),
        .DE2000 => deltaE2000(reference, sample),
        .DECMC => deltaECmc(reference, sample, method.tl, method.tc),
    };
}
