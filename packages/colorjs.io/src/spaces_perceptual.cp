// Color.js Perceptual & HDR Uniform Color Spaces
// Pure CP port of lab, lab-d65, lch, luv, lchuv, hsluv, hpluv,
// oklab, oklch, oklrab, oklrch, okhsl, okhsv, jzazbz, jzczhz, ictcp

import {
    PI,
    TAU,
    DEG_TO_RAD,
    RAD_TO_DEG,
    INF_F64,
    Vec2,
    Vec3,
    Mat3,
    multiplyV3M3x3,
    dot2,
    dot3,
    spow,
    cbrtF64,
    pow3,
    powF64,
    atan2F64,
    constrainAngle,
    min2,
    max2,
    max3,
    isNone,
    noneCoord,
    skipNone,
    isFiniteF64,
    vec2,
    vec3,
} from "./math_util.cp";
import { WHITE_D50, WHITE_D65, xyzToUv } from "./cat.cp";
import { XYZ_TO_SRGB } from "./spaces_rgb.cp";

// ---------------------------------------------------------------------------
// 1. Generic Polar / Rectangular (LCH / OKLCH / LCHuv / JzCzHz / HelmGenLCh)
// ---------------------------------------------------------------------------

/// Convert rectangular `(L, a, b)` to polar `(L, C, h)` with achromatic epsilon `eps`.
pub fn rectToPolar(lab: Vec3, eps: f64): Vec3 {
    const l = lab[0];
    const a = skipNone(lab[1]);
    const b = skipNone(lab[2]);
    const is_achromatic = @abs(a) < eps && @abs(b) < eps;
    const h = if (is_achromatic) noneCoord() else constrainAngle(atan2F64(b, a) * RAD_TO_DEG);
    const c = if (is_achromatic) 0.0 else @sqrt(a * a + b * b);
    return vec3(l, c, h);
}

/// Convert polar `(L, C, h)` to rectangular `(L, a, b)`.
pub fn polarToRect(lch: Vec3): Vec3 {
    const l = lch[0];
    let c = skipNone(lch[1]);
    const h = lch[2];
    if (isNone(h)) {
        return vec3(l, 0.0, 0.0);
    }
    if (c < 0.0) c = 0.0;
    const rad = h * DEG_TO_RAD;
    return vec3(l, c * @cos(rad), c * @sin(rad));
}

// ---------------------------------------------------------------------------
// 2. CIE Lab (D50) and CIE Lab-D65
// ---------------------------------------------------------------------------

const CIE_EPS: f64 = 216.0 / 24389.0; // (6/29)^3
const CIE_EPS3: f64 = 24.0 / 116.0;
const CIE_KAPPA: f64 = 24389.0 / 27.0; // (29/3)^3

fn xyzToLabWithWhite(xyz: Vec3, white: Vec3): Vec3 {
    const x = skipNone(xyz[0]) / white[0];
    const y = skipNone(xyz[1]) / white[1];
    const z = skipNone(xyz[2]) / white[2];

    const fx = if (x > CIE_EPS) cbrtF64(x) else (CIE_KAPPA * x + 16.0) / 116.0;
    const fy = if (y > CIE_EPS) cbrtF64(y) else (CIE_KAPPA * y + 16.0) / 116.0;
    const fz = if (z > CIE_EPS) cbrtF64(z) else (CIE_KAPPA * z + 16.0) / 116.0;

    return vec3(116.0 * fy - 16.0, 500.0 * (fx - fy), 200.0 * (fy - fz));
}

fn labToXyzWithWhite(lab: Vec3, white: Vec3): Vec3 {
    const l = skipNone(lab[0]);
    const a = skipNone(lab[1]);
    const b = skipNone(lab[2]);

    const fy = (l + 16.0) / 116.0;
    const fx = a / 500.0 + fy;
    const fz = fy - b / 200.0;

    const xr = if (fx > CIE_EPS3) pow3(fx) else (116.0 * fx - 16.0) / CIE_KAPPA;
    const yr = if (l > 8.0) pow3((l + 16.0) / 116.0) else l / CIE_KAPPA;
    const zr = if (fz > CIE_EPS3) pow3(fz) else (116.0 * fz - 16.0) / CIE_KAPPA;

    return vec3(xr * white[0], yr * white[1], zr * white[2]);
}

pub fn xyzD50ToLab(xyz: Vec3): Vec3 {
    return xyzToLabWithWhite(xyz, WHITE_D50);
}

pub fn labToXyzD50(lab: Vec3): Vec3 {
    return labToXyzWithWhite(lab, WHITE_D50);
}

pub fn xyzD65ToLabD65(xyz: Vec3): Vec3 {
    return xyzToLabWithWhite(xyz, WHITE_D65);
}

pub fn labD65ToXyzD65(lab: Vec3): Vec3 {
    return labToXyzWithWhite(lab, WHITE_D65);
}

/// CIE Lab <-> CIE LCH (epsilon = 250 / 100000 = 0.0025).
pub fn labToLch(lab: Vec3): Vec3 {
    return rectToPolar(lab, 0.0025);
}

pub fn lchToLab(lch: Vec3): Vec3 {
    return polarToRect(lch);
}

// ---------------------------------------------------------------------------
// 3. CIE Luv, LCHuv, HSLuv, HPLuv
// ---------------------------------------------------------------------------

const U_PRIME_D65: f64 = (4.0 * WHITE_D65[0]) / (WHITE_D65[0] + 15.0 * WHITE_D65[1] + 3.0 * WHITE_D65[2]);
const V_PRIME_D65: f64 = (9.0 * WHITE_D65[1]) / (WHITE_D65[0] + 15.0 * WHITE_D65[1] + 3.0 * WHITE_D65[2]);

pub fn xyzD65ToLuv(xyz_in: Vec3): Vec3 {
    const xyz: Vec3 = [skipNone(xyz_in[0]), skipNone(xyz_in[1]), skipNone(xyz_in[2])];
    const y = xyz[1];
    const uv_c = xyzToUv(xyz);
    if (!isFiniteF64(uv_c[0]) || !isFiniteF64(uv_c[1])) {
        return vec3(0.0, 0.0, 0.0);
    }
    const l = if (y <= CIE_EPS) CIE_KAPPA * y else 116.0 * cbrtF64(y) - 16.0;
    return vec3(l, 13.0 * l * (uv_c[0] - U_PRIME_D65), 13.0 * l * (uv_c[1] - V_PRIME_D65));
}

pub fn luvToXyzD65(luv: Vec3): Vec3 {
    const l = luv[0];
    if (isNone(l) || l == 0.0) {
        return vec3(0.0, 0.0, 0.0);
    }
    const u = skipNone(luv[1]);
    const v = skipNone(luv[2]);
    const up = u / (13.0 * l) + U_PRIME_D65;
    const vp = v / (13.0 * l) + V_PRIME_D65;
    const y = if (l <= 8.0) l / CIE_KAPPA else pow3((l + 16.0) / 116.0);
    return vec3(y * ((9.0 * up) / (4.0 * vp)), y, y * ((12.0 - 3.0 * up - 20.0 * vp) / (4.0 * vp)));
}

/// CIE Luv <-> LCHuv (epsilon = 430 / 100000 = 0.0043).
pub fn luvToLchuv(luv: Vec3): Vec3 {
    return rectToPolar(luv, 0.0043);
}

pub fn lchuvToLuv(lchuv: Vec3): Vec3 {
    return polarToRect(lchuv);
}

pub struct BoundingLines {
    r0s: f64;
    r0i: f64;
    r1s: f64;
    r1i: f64;
    g0s: f64;
    g0i: f64;
    g1s: f64;
    g1i: f64;
    b0s: f64;
    b0i: f64;
    b1s: f64;
    b1i: f64;
}

pub fn calculateBoundingLines(l: f64): BoundingLines {
    const sub1 = pow3(l + 16.0) / 1560896.0;
    const sub2 = if (sub1 > CIE_EPS) sub1 else l / CIE_KAPPA;

    const m_r0 = XYZ_TO_SRGB[0][0];
    const m_r1 = XYZ_TO_SRGB[0][1];
    const m_r2 = XYZ_TO_SRGB[0][2];
    const m_g0 = XYZ_TO_SRGB[1][0];
    const m_g1 = XYZ_TO_SRGB[1][1];
    const m_g2 = XYZ_TO_SRGB[1][2];
    const m_b0 = XYZ_TO_SRGB[2][0];
    const m_b1 = XYZ_TO_SRGB[2][1];
    const m_b2 = XYZ_TO_SRGB[2][2];

    const s1r = sub2 * (284517.0 * m_r0 - 94839.0 * m_r2);
    const s2r = sub2 * (838422.0 * m_r2 + 769860.0 * m_r1 + 731718.0 * m_r0);
    const s3r = sub2 * (632260.0 * m_r2 - 126452.0 * m_r1);

    const s1g = sub2 * (284517.0 * m_g0 - 94839.0 * m_g2);
    const s2g = sub2 * (838422.0 * m_g2 + 769860.0 * m_g1 + 731718.0 * m_g0);
    const s3g = sub2 * (632260.0 * m_g2 - 126452.0 * m_g1);

    const s1b = sub2 * (284517.0 * m_b0 - 94839.0 * m_b2);
    const s2b = sub2 * (838422.0 * m_b2 + 769860.0 * m_b1 + 731718.0 * m_b0);
    const s3b = sub2 * (632260.0 * m_b2 - 126452.0 * m_b1);

    return BoundingLines{
        r0s: s1r / s3r,
        r0i: (s2r * l) / s3r,
        r1s: s1r / (s3r + 126452.0),
        r1i: ((s2r - 769860.0) * l) / (s3r + 126452.0),
        g0s: s1g / s3g,
        g0i: (s2g * l) / s3g,
        g1s: s1g / (s3g + 126452.0),
        g1i: ((s2g - 769860.0) * l) / (s3g + 126452.0),
        b0s: s1b / s3b,
        b0i: (s2b * l) / s3b,
        b1s: s1b / (s3b + 126452.0),
        b1i: ((s2b - 769860.0) * l) / (s3b + 126452.0),
    };
}

fn distanceFromOriginAngle(slope: f64, intercept: f64, angle: f64): f64 {
    const d = intercept / (@sin(angle) - slope * @cos(angle));
    return if (d < 0.0) INF_F64 else d;
}

fn distanceFromOriginLine(slope: f64, intercept: f64): f64 {
    return @abs(intercept) / @sqrt(slope * slope + 1.0);
}

fn calcMaxChromaHsluv(lines: BoundingLines, h: f64): f64 {
    const rad = (h / 360.0) * TAU;
    const r0 = distanceFromOriginAngle(lines.r0s, lines.r0i, rad);
    const r1 = distanceFromOriginAngle(lines.r1s, lines.r1i, rad);
    const g0 = distanceFromOriginAngle(lines.g0s, lines.g0i, rad);
    const g1 = distanceFromOriginAngle(lines.g1s, lines.g1i, rad);
    const b0 = distanceFromOriginAngle(lines.b0s, lines.b0i, rad);
    const b1 = distanceFromOriginAngle(lines.b1s, lines.b1i, rad);
    return min2(min2(min2(r0, r1), min2(g0, g1)), min2(b0, b1));
}

fn calcMaxChromaHpluv(lines: BoundingLines): f64 {
    const r0 = distanceFromOriginLine(lines.r0s, lines.r0i);
    const r1 = distanceFromOriginLine(lines.r1s, lines.r1i);
    const g0 = distanceFromOriginLine(lines.g0s, lines.g0i);
    const g1 = distanceFromOriginLine(lines.g1s, lines.g1i);
    const b0 = distanceFromOriginLine(lines.b0s, lines.b0i);
    const b1 = distanceFromOriginLine(lines.b1s, lines.b1i);
    return min2(min2(min2(r0, r1), min2(g0, g1)), min2(b0, b1));
}

pub fn lchuvToHsluv(lch: Vec3): Vec3 {
    let l = skipNone(lch[0]);
    const c = skipNone(lch[1]);
    const h = skipNone(lch[2]);
    let s: f64 = 0.0;
    if (l > 99.9999999) {
        s = 0.0;
        l = 100.0;
    } else if (l < 0.00000001) {
        s = 0.0;
        l = 0.0;
    } else {
        const lines = calculateBoundingLines(l);
        const mx = calcMaxChromaHsluv(lines, h);
        s = (c / mx) * 100.0;
    }
    return vec3(h, s, l);
}

pub fn hsluvToLchuv(hsl: Vec3): Vec3 {
    const h = skipNone(hsl[0]);
    const s = skipNone(hsl[1]);
    let l = skipNone(hsl[2]);
    let c: f64 = 0.0;
    if (l > 99.9999999) {
        l = 100.0;
        c = 0.0;
    } else if (l < 0.00000001) {
        l = 0.0;
        c = 0.0;
    } else {
        const lines = calculateBoundingLines(l);
        const mx = calcMaxChromaHsluv(lines, h);
        c = (mx / 100.0) * s;
    }
    return vec3(l, c, h);
}

pub fn lchuvToHpluv(lch: Vec3): Vec3 {
    let l = skipNone(lch[0]);
    const c = skipNone(lch[1]);
    const h = skipNone(lch[2]);
    let s: f64 = 0.0;
    if (l > 99.9999999) {
        s = 0.0;
        l = 100.0;
    } else if (l < 0.00000001) {
        s = 0.0;
        l = 0.0;
    } else {
        const lines = calculateBoundingLines(l);
        const mx = calcMaxChromaHpluv(lines);
        s = (c / mx) * 100.0;
    }
    return vec3(h, s, l);
}

pub fn hpluvToLchuv(hsl: Vec3): Vec3 {
    const h = skipNone(hsl[0]);
    const s = skipNone(hsl[1]);
    let l = skipNone(hsl[2]);
    let c: f64 = 0.0;
    if (l > 99.9999999) {
        l = 100.0;
        c = 0.0;
    } else if (l < 0.00000001) {
        l = 0.0;
        c = 0.0;
    } else {
        const lines = calculateBoundingLines(l);
        const mx = calcMaxChromaHpluv(lines);
        c = (mx / 100.0) * s;
    }
    return vec3(l, c, h);
}

// ---------------------------------------------------------------------------
// 4. Oklab, Oklch, Oklrab, Oklrch, Okhsl, Okhsv
// ---------------------------------------------------------------------------

pub const OKLAB_XYZ_TO_LMS: Mat3 = [
    [0.8190224379967030, 0.3619062600528904, -0.1288737815209879],
    [0.0329836539323885, 0.9292868615863434, 0.0361446663506424],
    [0.0481771893596242, 0.2642395317527308, 0.6335478284694309],
];

pub const OKLAB_LMS_TO_XYZ: Mat3 = [
    [1.2268798758459243, -0.5578149944602171, 0.2813910456659647],
    [-0.0405757452148008, 1.1122868032803170, -0.0717110580655164],
    [-0.0763729366746601, -0.4214933324022432, 1.5869240198367816],
];

pub const OKLAB_LMS_TO_LAB: Mat3 = [
    [0.2104542683093140, 0.7936177747023054, -0.0040720430116193],
    [1.9779985324311684, -2.4285922420485799, 0.4505937096174110],
    [0.0259040424655478, 0.7827717124575296, -0.8086757549230774],
];

pub const OKLAB_LAB_TO_LMS: Mat3 = [
    [1.0, 0.3963377773761749, 0.2158037573099136],
    [1.0, -0.1055613458156586, -0.0638541728258133],
    [1.0, -0.0894841775298119, -1.2914855480194092],
];

pub const OKHSL_LMS_TO_SRGB_LINEAR: Mat3 = [
    [4.0767416360759583, -3.3077115392580629, 0.2309699031821043],
    [-1.2684379732850315, 2.6097573492876882, -0.3413193760026570],
    [-0.0041960761386756, -0.7034186179359362, 1.7076146940746117],
];

pub fn xyzD65ToOklab(xyz: Vec3): Vec3 {
    const lms = multiplyV3M3x3(xyz, OKLAB_XYZ_TO_LMS);
    const lms_c: Vec3 = [cbrtF64(lms[0]), cbrtF64(lms[1]), cbrtF64(lms[2])];
    return multiplyV3M3x3(lms_c, OKLAB_LMS_TO_LAB);
}

pub fn oklabToXyzD65(lab: Vec3): Vec3 {
    const lms_g = multiplyV3M3x3(lab, OKLAB_LAB_TO_LMS);
    const lms: Vec3 = [pow3(lms_g[0]), pow3(lms_g[1]), pow3(lms_g[2])];
    return multiplyV3M3x3(lms, OKLAB_LMS_TO_XYZ);
}

/// Oklab <-> Oklch (epsilon = 0.8 / 100000 = 8e-6).
pub fn oklabToOklch(lab: Vec3): Vec3 {
    return rectToPolar(lab, 8e-6);
}

pub fn oklchToOklab(lch: Vec3): Vec3 {
    return polarToRect(lch);
}

// Björn Ottosson toe functions for Oklrab / Okhsl / Okhsv
const OK_K1: f64 = 0.206;
const OK_K2: f64 = 0.03;
const OK_K3: f64 = (1.0 + OK_K1) / (1.0 + OK_K2);

pub fn okToe(x: f64): f64 {
    const t = OK_K3 * x - OK_K1;
    return 0.5 * (t + @sqrt(t * t + 4.0 * OK_K2 * OK_K3 * x));
}

pub fn okToeInv(x: f64): f64 {
    return (x * x + OK_K1 * x) / (OK_K3 * (x + OK_K2));
}

pub fn oklabToOklrab(lab: Vec3): Vec3 {
    return vec3(okToe(skipNone(lab[0])), lab[1], lab[2]);
}

pub fn oklrabToOklab(lrab: Vec3): Vec3 {
    return vec3(okToeInv(skipNone(lrab[0])), lrab[1], lrab[2]);
}

pub fn oklrabToOklrch(lrab: Vec3): Vec3 {
    return rectToPolar(lrab, 8e-6);
}

pub fn oklrchToOklrab(lrch: Vec3): Vec3 {
    return polarToRect(lrch);
}

fn okToSt(cusp: Vec2): Vec2 {
    return vec2(cusp[1] / cusp[0], cusp[1] / (1.0 - cusp[0]));
}

fn okGetStMid(a: f64, b: f64): Vec2 {
    const s = 0.11516993 + 1.0 / (
        7.44778970 + 4.15901240 * b +
        a * (
            -2.19557347 + 1.75198401 * b +
            a * (
                -2.13704948 - 10.02301043 * b +
                a * (-4.24894561 + 5.38770819 * b + 4.69891013 * a)
            )
        )
    );
    const t = 0.11239642 + 1.0 / (
        1.61320320 - 0.68124379 * b +
        a * (
            0.40370612 + 0.90148123 * b +
            a * (
                -0.27087943 + 0.61223990 * b +
                a * (0.00299215 - 0.45399568 * b - 0.14661872 * a)
            )
        )
    );
    return vec2(s, t);
}

pub fn oklabToLinearSrgbDirect(lab: Vec3): Vec3 {
    const lms_g = multiplyV3M3x3(lab, OKLAB_LAB_TO_LMS);
    const lms: Vec3 = [pow3(lms_g[0]), pow3(lms_g[1]), pow3(lms_g[2])];
    return multiplyV3M3x3(lms, OKHSL_LMS_TO_SRGB_LINEAR);
}

fn okComputeMaxSaturation(a: f64, b: f64): f64 {
    let k0: f64 = 0.0;
    let k1: f64 = 0.0;
    let k2: f64 = 0.0;
    let k3: f64 = 0.0;
    let k4: f64 = 0.0;
    let wl: f64 = 0.0;
    let wm: f64 = 0.0;
    let ws: f64 = 0.0;

    if (dot2(vec2(-1.8817031, -0.80936501), vec2(a, b)) > 1.0) {
        k0 = 1.19086277;
        k1 = 1.76576728;
        k2 = 0.59662641;
        k3 = 0.75515197;
        k4 = 0.56771245;
        wl = OKHSL_LMS_TO_SRGB_LINEAR[0][0];
        wm = OKHSL_LMS_TO_SRGB_LINEAR[0][1];
        ws = OKHSL_LMS_TO_SRGB_LINEAR[0][2];
    } else if (dot2(vec2(1.8144408, -1.19445267), vec2(a, b)) > 1.0) {
        k0 = 0.73956515;
        k1 = -0.45954404;
        k2 = 0.08285427;
        k3 = 0.12541073;
        k4 = -0.14503204;
        wl = OKHSL_LMS_TO_SRGB_LINEAR[1][0];
        wm = OKHSL_LMS_TO_SRGB_LINEAR[1][1];
        ws = OKHSL_LMS_TO_SRGB_LINEAR[1][2];
    } else {
        k0 = 1.35733652;
        k1 = -0.00915799;
        k2 = -1.1513021;
        k3 = -0.50559606;
        k4 = 0.00692167;
        wl = OKHSL_LMS_TO_SRGB_LINEAR[2][0];
        wm = OKHSL_LMS_TO_SRGB_LINEAR[2][1];
        ws = OKHSL_LMS_TO_SRGB_LINEAR[2][2];
    }

    let sat = k0 + k1 * a + k2 * b + k3 * a * a + k4 * a * b;

    const kl = OKLAB_LAB_TO_LMS[0][1] * a + OKLAB_LAB_TO_LMS[0][2] * b;
    const km = OKLAB_LAB_TO_LMS[1][1] * a + OKLAB_LAB_TO_LMS[1][2] * b;
    const ks = OKLAB_LAB_TO_LMS[2][1] * a + OKLAB_LAB_TO_LMS[2][2] * b;

    const l_ = 1.0 + sat * kl;
    const m_ = 1.0 + sat * km;
    const s_ = 1.0 + sat * ks;

    const l = pow3(l_);
    const m = pow3(m_);
    const s = pow3(s_);

    const lds = 3.0 * kl * l_ * l_;
    const mds = 3.0 * km * m_ * m_;
    const sds = 3.0 * ks * s_ * s_;

    const lds2 = 6.0 * kl * kl * l_;
    const mds2 = 6.0 * km * km * m_;
    const sds2 = 6.0 * ks * ks * s_;

    const f = wl * l + wm * m + ws * s;
    const f1 = wl * lds + wm * mds + ws * sds;
    const f2 = wl * lds2 + wm * mds2 + ws * sds2;

    sat -= (f * f1) / (f1 * f1 - 0.5 * f * f2);
    return sat;
}

pub fn okFindCusp(a: f64, b: f64): Vec2 {
    const s_cusp = okComputeMaxSaturation(a, b);
    const rgb = oklabToLinearSrgbDirect(vec3(1.0, s_cusp * a, s_cusp * b));
    const l_cusp = spow(1.0 / max3(rgb[0], rgb[1], rgb[2]), 1.0 / 3.0);
    return vec2(l_cusp, l_cusp * s_cusp);
}

pub fn okFindGamutIntersection(a: f64, b: f64, l1: f64, c1: f64, l0: f64, cusp: Vec2): f64 {
    let t: f64 = 0.0;
    if ((l1 - l0) * cusp[1] - (cusp[0] - l0) * c1 <= 0.0) {
        t = (cusp[1] * l0) / (c1 * cusp[0] + cusp[1] * (l0 - l1));
    } else {
        t = (cusp[1] * (l0 - 1.0)) / (c1 * (cusp[0] - 1.0) + cusp[1] * (l0 - l1));
        const dl = l1 - l0;
        const dc = c1;

        const kl = OKLAB_LAB_TO_LMS[0][1] * a + OKLAB_LAB_TO_LMS[0][2] * b;
        const km = OKLAB_LAB_TO_LMS[1][1] * a + OKLAB_LAB_TO_LMS[1][2] * b;
        const ks = OKLAB_LAB_TO_LMS[2][1] * a + OKLAB_LAB_TO_LMS[2][2] * b;

        const ldt_ = dl + dc * kl;
        const mdt_ = dl + dc * km;
        const sdt_ = dl + dc * ks;

        const big_l = l0 * (1.0 - t) + t * l1;
        const big_c = t * c1;

        const l_ = big_l + big_c * kl;
        const m_ = big_l + big_c * km;
        const s_ = big_l + big_c * ks;

        const lms: Vec3 = [pow3(l_), pow3(m_), pow3(s_)];
        const d1: Vec3 = [3.0 * ldt_ * l_ * l_, 3.0 * mdt_ * m_ * m_, 3.0 * sdt_ * s_ * s_];
        const d2: Vec3 = [6.0 * ldt_ * ldt_ * l_, 6.0 * mdt_ * mdt_ * m_, 6.0 * sdt_ * sdt_ * s_];

        const r_ = dot3(OKHSL_LMS_TO_SRGB_LINEAR[0], lms) - 1.0;
        const r1 = dot3(OKHSL_LMS_TO_SRGB_LINEAR[0], d1);
        const r2 = dot3(OKHSL_LMS_TO_SRGB_LINEAR[0], d2);
        const ur = r1 / (r1 * r1 - 0.5 * r_ * r2);
        const tr = if (ur >= 0.0) -r_ * ur else 1.7976931348623157e308;

        const g_ = dot3(OKHSL_LMS_TO_SRGB_LINEAR[1], lms) - 1.0;
        const g1 = dot3(OKHSL_LMS_TO_SRGB_LINEAR[1], d1);
        const g2 = dot3(OKHSL_LMS_TO_SRGB_LINEAR[1], d2);
        const ug = g1 / (g1 * g1 - 0.5 * g_ * g2);
        const tg = if (ug >= 0.0) -g_ * ug else 1.7976931348623157e308;

        const b_ = dot3(OKHSL_LMS_TO_SRGB_LINEAR[2], lms) - 1.0;
        const b1 = dot3(OKHSL_LMS_TO_SRGB_LINEAR[2], d1);
        const b2 = dot3(OKHSL_LMS_TO_SRGB_LINEAR[2], d2);
        const ub = b1 / (b1 * b1 - 0.5 * b_ * b2);
        const tb = if (ub >= 0.0) -b_ * ub else 1.7976931348623157e308;

        t += min2(tr, min2(tg, tb));
    }
    return t;
}

fn okGetCs(l: f64, a: f64, b: f64): Vec3 {
    const cusp = okFindCusp(a, b);
    const c_max = okFindGamutIntersection(a, b, l, 1.0, l, cusp);
    const st_max = okToSt(cusp);
    const k = c_max / min2(l * st_max[0], (1.0 - l) * st_max[1]);
    const st_mid = okGetStMid(a, b);

    const ca = l * st_mid[0];
    const cb = (1.0 - l) * st_mid[1];
    const ca4 = ca * ca * ca * ca;
    const cb4 = cb * cb * cb * cb;
    const c_mid = 0.9 * k * @sqrt(@sqrt(1.0 / (1.0 / ca4 + 1.0 / cb4)));

    const ca0 = l * 0.4;
    const cb0 = (1.0 - l) * 0.8;
    const c0 = @sqrt(1.0 / (1.0 / (ca0 * ca0) + 1.0 / (cb0 * cb0)));
    return vec3(c0, c_mid, c_max);
}

pub fn okhslToOklab(hsl: Vec3): Vec3 {
    const h = constrainAngle(skipNone(hsl[0])) / 360.0;
    const s = skipNone(hsl[1]);
    const l_in = skipNone(hsl[2]);
    const big_l = okToeInv(l_in);
    let a: f64 = 0.0;
    let b: f64 = 0.0;

    if (big_l != 0.0 && big_l != 1.0 && s != 0.0) {
        const a_ = @cos(TAU * h);
        const b_ = @sin(TAU * h);
        const cs = okGetCs(big_l, a_, b_);
        const c0 = cs[0];
        const c_mid = cs[1];
        const c_max = cs[2];

        const mid = 0.8;
        const mid_inv = 1.25;
        let t: f64 = 0.0;
        let k0: f64 = 0.0;
        let k1: f64 = 0.0;
        let k2: f64 = 0.0;

        if (s < mid) {
            t = mid_inv * s;
            k0 = 0.0;
            k1 = mid * c0;
            k2 = 1.0 - k1 / c_mid;
        } else {
            t = 5.0 * (s - 0.8);
            k0 = c_mid;
            k1 = (0.2 * c_mid * c_mid * 1.25 * 1.25) / c0;
            k2 = 1.0 - k1 / (c_max - c_mid);
        }

        const c = k0 + (t * k1) / (1.0 - k2 * t);
        a = c * a_;
        b = c * b_;
    }

    return vec3(big_l, a, b);
}

pub fn oklabToOkhsl(lab: Vec3): Vec3 {
    const eps_l = 1e-7;
    const eps_s = 1e-4;
    const big_l = skipNone(lab[0]);
    const a = skipNone(lab[1]);
    const b = skipNone(lab[2]);
    let s: f64 = 0.0;
    const l = okToe(big_l);

    const c = @sqrt(a * a + b * b);
    let h = 0.5 + atan2F64(-b, -a) / TAU;

    if (l != 0.0 && l != 1.0 && c != 0.0) {
        const a_ = a / c;
        const b_ = b / c;
        const cs = okGetCs(big_l, a_, b_);
        const c0 = cs[0];
        const c_mid = cs[1];
        const c_max = cs[2];

        const mid = 0.8;
        const mid_inv = 1.25;

        if (c < c_mid) {
            const k1 = mid * c0;
            const k2 = 1.0 - k1 / c_mid;
            const t = c / (k1 + k2 * c);
            s = t * mid;
        } else {
            const k0 = c_mid;
            const k1 = (0.2 * c_mid * c_mid * mid_inv * mid_inv) / c0;
            const k2 = 1.0 - k1 / (c_max - c_mid);
            const t = (c - k0) / (k1 + k2 * (c - k0));
            s = mid + 0.2 * t;
        }
    }

    const achromatic = @abs(s) < eps_s;
    if (achromatic || l == 0.0 || @abs(1.0 - l) < eps_l) {
        h = noneCoord();
        if (!achromatic) s = 0.0;
    } else {
        h = constrainAngle(h * 360.0);
    }

    return vec3(h, s, l);
}

pub fn okhsvToOklab(hsv: Vec3): Vec3 {
    const h = constrainAngle(skipNone(hsv[0])) / 360.0;
    const s = skipNone(hsv[1]);
    const v = skipNone(hsv[2]);

    let l = okToeInv(v);
    let a: f64 = 0.0;
    let b: f64 = 0.0;

    if (l != 0.0 && s != 0.0) {
        const a_ = @cos(TAU * h);
        const b_ = @sin(TAU * h);
        const cusp = okFindCusp(a_, b_);
        const st = okToSt(cusp);
        const s_max = st[0];
        const t_max = st[1];
        const s0: f64 = 0.5;
        const k = 1.0 - s0 / s_max;

        const lv = 1.0 - (s * s0) / (s0 + t_max - t_max * k * s);
        const cv = (s * t_max * s0) / (s0 + t_max - t_max * k * s);

        l = v * lv;
        let c = v * cv;

        const lvt = okToeInv(lv);
        const cvt = (cv * lvt) / lv;

        const l_new = okToeInv(l);
        c = (c * l_new) / l;
        l = l_new;

        const rgb = oklabToLinearSrgbDirect(vec3(lvt, a_ * cvt, b_ * cvt));
        const scale_l = spow(1.0 / max2(max2(rgb[0], rgb[1]), max2(rgb[2], 0.0)), 1.0 / 3.0);

        l *= scale_l;
        c *= scale_l;

        a = c * a_;
        b = c * b_;
    }

    return vec3(l, a, b);
}

pub fn oklabToOkhsv(lab: Vec3): Vec3 {
    const eps = 1e-4;
    let l = skipNone(lab[0]);
    const a = skipNone(lab[1]);
    const b = skipNone(lab[2]);
    let s: f64 = 0.0;
    let v = okToe(l);
    let c = @sqrt(a * a + b * b);
    let h = 0.5 + atan2F64(-b, -a) / TAU;

    if (l != 0.0 && l != 1.0 && c != 0.0) {
        const a_ = a / c;
        const b_ = b / c;
        const cusp = okFindCusp(a_, b_);
        const st = okToSt(cusp);
        const s_max = st[0];
        const t_max = st[1];
        const s0: f64 = 0.5;
        const k = 1.0 - s0 / s_max;

        const t = t_max / (c + l * t_max);
        const lv = t * l;
        const cv = t * c;

        const lvt = okToeInv(lv);
        const cvt = (cv * lvt) / lv;

        const rgb = oklabToLinearSrgbDirect(vec3(lvt, a_ * cvt, b_ * cvt));
        const scale_l = spow(1.0 / max2(max2(rgb[0], rgb[1]), max2(rgb[2], 0.0)), 1.0 / 3.0);

        l /= scale_l;
        c /= scale_l;

        c = (c * okToe(l)) / l;
        l = okToe(l);

        v = l / lv;
        s = ((s0 + t_max) * cv) / (t_max * s0 + t_max * k * cv);
    }

    if (@abs(s) < eps || v == 0.0) {
        h = noneCoord();
    } else {
        h = constrainAngle(h * 360.0);
    }

    return vec3(h, s, v);
}

// ---------------------------------------------------------------------------
// 5. Jzazbz & JzCzHz (HDR Perceptual, base = XYZ_Abs_D65)
// ---------------------------------------------------------------------------

const JZ_B: f64 = 1.15;
const JZ_G: f64 = 0.66;
const JZ_N: f64 = 2610.0 / 16384.0;
const JZ_N_INV: f64 = 16384.0 / 2610.0;
const JZ_C1: f64 = 3424.0 / 4096.0;
const JZ_C2: f64 = 2413.0 / 128.0;
const JZ_C3: f64 = 2392.0 / 128.0;
const JZ_P: f64 = (1.7 * 2523.0) / 32.0;
const JZ_P_INV: f64 = 32.0 / (1.7 * 2523.0);
const JZ_D: f64 = -0.56;
const JZ_D0: f64 = 1.6295499532821566e-11;

pub const JZ_XYZ_TO_CONE: Mat3 = [
    [0.41478972, 0.579999, 0.0146480],
    [-0.2015100, 1.120649, 0.0531008],
    [-0.0166008, 0.264800, 0.6684799],
];

pub const JZ_CONE_TO_XYZ: Mat3 = [
    [1.9242264357876067, -1.0047923125953657, 0.037651404030618],
    [0.35031676209499907, 0.7264811939316552, -0.06538442294808501],
    [-0.09098281098284752, -0.3127282905230739, 1.5227665613052603],
];

pub const JZ_CONE_TO_IAB: Mat3 = [
    [0.5, 0.5, 0.0],
    [3.524000, -4.066708, 0.542708],
    [0.199076, 1.096799, -1.295875],
];

pub const JZ_IAB_TO_CONE: Mat3 = [
    [1.0, 0.13860504327153927, 0.05804731615611883],
    [1.0, -0.1386050432715393, -0.058047316156118904],
    [1.0, -0.09601924202631895, -0.81189189605603900],
];

fn jzPqEncode(val: f64): f64 {
    const vn = spow(val / 10000.0, JZ_N);
    const num = JZ_C1 + JZ_C2 * vn;
    const denom = 1.0 + JZ_C3 * vn;
    return spow(num / denom, JZ_P);
}

fn jzPqDecode(val: f64): f64 {
    const vp = spow(val, JZ_P_INV);
    const num = JZ_C1 - vp;
    const denom = JZ_C3 * vp - JZ_C2;
    return 10000.0 * spow(num / denom, JZ_N_INV);
}

pub fn absXyzD65ToJzazbz(xyz: Vec3): Vec3 {
    const xa = skipNone(xyz[0]);
    const ya = skipNone(xyz[1]);
    const za = skipNone(xyz[2]);

    const xm = JZ_B * xa - (JZ_B - 1.0) * za;
    const ym = JZ_G * ya - (JZ_G - 1.0) * xa;

    const lms = multiplyV3M3x3(vec3(xm, ym, za), JZ_XYZ_TO_CONE);
    const pq_lms: Vec3 = [jzPqEncode(lms[0]), jzPqEncode(lms[1]), jzPqEncode(lms[2])];
    const iab = multiplyV3M3x3(pq_lms, JZ_CONE_TO_IAB);
    const iz = iab[0];
    const jz = ((1.0 + JZ_D) * iz) / (1.0 + JZ_D * iz) - JZ_D0;
    return vec3(jz, iab[1], iab[2]);
}

pub fn jzazbzToAbsXyzD65(jzazbz: Vec3): Vec3 {
    const jz = skipNone(jzazbz[0]);
    const az = skipNone(jzazbz[1]);
    const bz = skipNone(jzazbz[2]);

    const iz = (jz + JZ_D0) / (1.0 + JZ_D - JZ_D * (jz + JZ_D0));
    const pq_lms = multiplyV3M3x3(vec3(iz, az, bz), JZ_IAB_TO_CONE);
    const lms: Vec3 = [jzPqDecode(pq_lms[0]), jzPqDecode(pq_lms[1]), jzPqDecode(pq_lms[2])];
    const mxyz = multiplyV3M3x3(lms, JZ_CONE_TO_XYZ);

    const xm = mxyz[0];
    const ym = mxyz[1];
    const za = mxyz[2];
    const xa = (xm + (JZ_B - 1.0) * za) / JZ_B;
    const ya = (ym + (JZ_G - 1.0) * xa) / JZ_G;
    return vec3(xa, ya, za);
}

/// Jzazbz <-> JzCzHz (epsilon = 0.42 / 100000 = 4.2e-6).
pub fn jzazbzToJzczhz(jz: Vec3): Vec3 {
    return rectToPolar(jz, 4.2e-6);
}

pub fn jzczhzToJzazbz(jzczhz: Vec3): Vec3 {
    return polarToRect(jzczhz);
}

// ---------------------------------------------------------------------------
// 6. ICtCp (PQ form, base = XYZ_Abs_D65)
// ---------------------------------------------------------------------------

const ICTCP_C1: f64 = 3424.0 / 4096.0;
const ICTCP_C2: f64 = 2413.0 / 128.0;
const ICTCP_C3: f64 = 2392.0 / 128.0;
const ICTCP_M1: f64 = 2610.0 / 16384.0;
const ICTCP_M2: f64 = 2523.0 / 32.0;
const ICTCP_IM1: f64 = 16384.0 / 2610.0;
const ICTCP_IM2: f64 = 32.0 / 2523.0;

pub const ICTCP_XYZ_TO_LMS: Mat3 = [
    [0.3592832590121217, 0.6976051147779502, -0.0358915932320290],
    [-0.1920808463704993, 1.1004767970374321, 0.0753748658519118],
    [0.0070797844607479, 0.0748396662186362, 0.8433265453898765],
];

pub const ICTCP_LMS_TO_XYZ: Mat3 = [
    [2.0701522183894223, -1.3263473389671563, 0.2066510476294053],
    [0.3647385209748072, 0.6805660249472273, -0.0453045459220347],
    [-0.0497472075358123, -0.0492609666966131, 1.1880659249923042],
];

pub const ICTCP_LMS_TO_IPT: Mat3 = [
    [2048.0 / 4096.0, 2048.0 / 4096.0, 0.0],
    [6610.0 / 4096.0, -13613.0 / 4096.0, 7003.0 / 4096.0],
    [17933.0 / 4096.0, -17390.0 / 4096.0, -543.0 / 4096.0],
];

pub const ICTCP_IPT_TO_LMS: Mat3 = [
    [0.9999999999999998, 0.0086090370379328, 0.1110296250030260],
    [0.9999999999999998, -0.0086090370379328, -0.1110296250030259],
    [0.9999999999999998, 0.5600313357106791, -0.3206271749873188],
];

fn ictcpPqEncode(val: f64): f64 {
    const vn = powF64(max2(val / 10000.0, 0.0), ICTCP_M1);
    const num = ICTCP_C1 + ICTCP_C2 * vn;
    const denom = 1.0 + ICTCP_C3 * vn;
    return powF64(num / denom, ICTCP_M2);
}

fn ictcpPqDecode(val: f64): f64 {
    const vp = powF64(max2(val, 0.0), ICTCP_IM2);
    const num = max2(vp - ICTCP_C1, 0.0);
    const denom = ICTCP_C2 - ICTCP_C3 * vp;
    return 10000.0 * powF64(num / denom, ICTCP_IM1);
}

pub fn absXyzD65ToIctcp(xyz: Vec3): Vec3 {
    const lms = multiplyV3M3x3(xyz, ICTCP_XYZ_TO_LMS);
    const pq_lms: Vec3 = [ictcpPqEncode(lms[0]), ictcpPqEncode(lms[1]), ictcpPqEncode(lms[2])];
    return multiplyV3M3x3(pq_lms, ICTCP_LMS_TO_IPT);
}

pub fn ictcpToAbsXyzD65(ictcp: Vec3): Vec3 {
    const pq_lms = multiplyV3M3x3(ictcp, ICTCP_IPT_TO_LMS);
    const lms: Vec3 = [ictcpPqDecode(pq_lms[0]), ictcpPqDecode(pq_lms[1]), ictcpPqDecode(pq_lms[2])];
    return multiplyV3M3x3(lms, ICTCP_LMS_TO_XYZ);
}
