// Color.js Chromatic Adaptation Transforms (CATs), Illuminant White Points, and Chromaticity
// Pure CP port of src/adapt.js, src/CATs.js, and src/chromaticity.js

import { eqIgnoreCase } from "cap:ascii";
import { Vec2, Vec3, Mat3, multiplyV3M3x3, multiplyMat3, isFiniteF64, vec2, vec3 } from "./math_util.cp";

/// Standard CIE illuminant / white point identifiers.
pub enum WhitePoint {
    D50,
    D65,
    A,
    C,
    D55,
    D75,
    E,
    F2,
    F7,
    F11,
    ACES,
}

/// Chromatic Adaptation Transform (CAT) methods.
pub enum CatMethod {
    Bradford,
    VonKries,
    CAT02,
    CAT16,
}

/// D50 white point (four-digit chromaticity-derived, CSS Color 4 compatible).
pub const WHITE_D50: Vec3 = [
    0.3457 / 0.3585,
    1.0,
    (1.0 - 0.3457 - 0.3585) / 0.3585,
];

/// D65 white point (four-digit chromaticity-derived, CSS Color 4 compatible).
pub const WHITE_D65: Vec3 = [
    0.3127 / 0.3290,
    1.0,
    (1.0 - 0.3127 - 0.3290) / 0.3290,
];

/// Illuminant A (tungsten electric light, ASTM E308-01 2-deg).
pub const WHITE_A: Vec3 = [1.09850, 1.0, 0.35585];

/// Illuminant C (early daylight approximation, ASTM E308-01 2-deg).
pub const WHITE_C: Vec3 = [0.98074, 1.0, 1.18232];

/// Illuminant D55 (mid-morning / mid-afternoon daylight, ASTM E308-01 2-deg).
pub const WHITE_D55: Vec3 = [0.95682, 1.0, 0.92149];

/// Illuminant D75 (north sky daylight, ASTM E308-01 2-deg).
pub const WHITE_D75: Vec3 = [0.94972, 1.0, 1.22638];

/// Equal-energy illuminant E.
pub const WHITE_E: Vec3 = [1.0, 1.0, 1.0];

/// Illuminant F2 (cool white fluorescent, ASTM E308-01 2-deg).
pub const WHITE_F2: Vec3 = [0.99186, 1.0, 0.67393];

/// Illuminant F7 (broad-band daylight fluorescent, ASTM E308-01 2-deg).
pub const WHITE_F7: Vec3 = [0.95041, 1.0, 1.08747];

/// Illuminant F11 (narrow-band tri-band fluorescent, ASTM E308-01 2-deg).
pub const WHITE_F11: Vec3 = [1.00962, 1.0, 0.64350];

/// ACES white point (TB-2018-001, similar to D60).
pub const WHITE_ACES: Vec3 = [
    0.32168 / 0.33767,
    1.0,
    (1.0 - 0.32168 - 0.33767) / 0.33767,
];

/// Return the XYZ tristimulus values for a `WhitePoint` enum.
pub fn whitePointXYZ(wp: WhitePoint): Vec3 {
    switch (wp) {
        .D50 => return WHITE_D50,
        .D65 => return WHITE_D65,
        .A => return WHITE_A,
        .C => return WHITE_C,
        .D55 => return WHITE_D55,
        .D75 => return WHITE_D75,
        .E => return WHITE_E,
        .F2 => return WHITE_F2,
        .F7 => return WHITE_F7,
        .F11 => return WHITE_F11,
        .ACES => return WHITE_ACES,
    }
}

/// Parse a white point name (case-insensitive) into a `WhitePoint`.
pub fn parseWhitePoint(name: []const u8): WhitePoint? {
    if (eqIgnoreCase(name, "D65")) return .D65;
    if (eqIgnoreCase(name, "D50")) return .D50;
    if (eqIgnoreCase(name, "A")) return .A;
    if (eqIgnoreCase(name, "C")) return .C;
    if (eqIgnoreCase(name, "D55")) return .D55;
    if (eqIgnoreCase(name, "D75")) return .D75;
    if (eqIgnoreCase(name, "E")) return .E;
    if (eqIgnoreCase(name, "F2")) return .F2;
    if (eqIgnoreCase(name, "F7")) return .F7;
    if (eqIgnoreCase(name, "F11")) return .F11;
    if (eqIgnoreCase(name, "ACES")) return .ACES;
    return null;
}

/// Look up white point XYZ by string name.
pub fn getWhiteByName(name: []const u8): Vec3? {
    if (wp := parseWhitePoint(name)) {
        return whitePointXYZ(wp);
    }
    return null;
}

/// Parse a CAT method name (case-insensitive).
pub fn parseCatMethod(name: []const u8): CatMethod? {
    if (eqIgnoreCase(name, "Bradford")) return .Bradford;
    if (eqIgnoreCase(name, "von Kries") || eqIgnoreCase(name, "vonKries") || eqIgnoreCase(name, "von-kries")) return .VonKries;
    if (eqIgnoreCase(name, "CAT02")) return .CAT02;
    if (eqIgnoreCase(name, "CAT16")) return .CAT16;
    return null;
}

// ---------------------------------------------------------------------------
// Cone-response matrices (XYZ <-> Cone fundamentals)
// ---------------------------------------------------------------------------

pub const VON_KRIES_TO_CONE: Mat3 = [
    [0.4002400, 0.7076000, -0.0808100],
    [-0.2263000, 1.1653200, 0.0457000],
    [0.0000000, 0.0000000, 0.9182200],
];

pub const VON_KRIES_FROM_CONE: Mat3 = [
    [1.8599363874558397, -1.1293816185800916, 0.21989740959619328],
    [0.3611914362417676, 0.6388124632850422, -0.000006370596838649899],
    [0.0, 0.0, 1.0890636230968613],
];

pub const BRADFORD_TO_CONE: Mat3 = [
    [0.8951000, 0.2664000, -0.1614000],
    [-0.7502000, 1.7135000, 0.0367000],
    [0.0389000, -0.0685000, 1.0296000],
];

pub const BRADFORD_FROM_CONE: Mat3 = [
    [0.9869929054667121, -0.14705425642099013, 0.15996265166373122],
    [0.4323052697233945, 0.5183602715367774, 0.049291228212855594],
    [-0.00852866457517732, 0.04004282165408486, 0.96848669578755],
];

pub const CAT02_TO_CONE: Mat3 = [
    [0.7328000, 0.4296000, -0.1624000],
    [-0.7036000, 1.6975000, 0.0061000],
    [0.0030000, 0.0136000, 0.9834000],
];

pub const CAT02_FROM_CONE: Mat3 = [
    [1.0961238208355142, -0.27886900021828726, 0.18274517938277307],
    [0.4543690419753592, 0.4735331543074117, 0.07209780371722911],
    [-0.009627608738429355, -0.00569803121611342, 1.0153256399545427],
];

pub const CAT16_TO_CONE: Mat3 = [
    [0.401288, 0.650173, -0.051461],
    [-0.250268, 1.204414, 0.045854],
    [-0.002079, 0.048952, 0.953127],
];

pub const CAT16_FROM_CONE: Mat3 = [
    [1.862067855087233, -1.0112546305316845, 0.14918677544445172],
    [0.3875265432361372, 0.6214474419314753, -0.008973985167612521],
    [-0.01584149884933386, -0.03412293802851557, 1.0499644368778496],
];

/// Precomputed Bradford chromatic adaptation matrix: D65 -> D50.
pub const BRADFORD_D65_TO_D50: Mat3 = [
    [1.0479297925449969, 0.022946870601609652, -0.05019226628920524],
    [0.02962780877005599, 0.9904344267538799, -0.017073799063418826],
    [-0.009243040646204504, 0.015055191490298152, 0.7518742814281371],
];

/// Precomputed Bradford chromatic adaptation matrix: D50 -> D65.
pub const BRADFORD_D50_TO_D65: Mat3 = [
    [0.955473421488075, -0.02309845494876471, 0.06325924320057072],
    [-0.0283697093338637, 1.0099953980813041, 0.021041441191917323],
    [0.012314014864481998, -0.020507649298898964, 1.330365926242124],
];

/// Return `(toCone_M, fromCone_M)` matrices for a given `CatMethod`.
pub fn catToConeMatrix(method: CatMethod): Mat3 {
    switch (method) {
        .Bradford => return BRADFORD_TO_CONE,
        .VonKries => return VON_KRIES_TO_CONE,
        .CAT02 => return CAT02_TO_CONE,
        .CAT16 => return CAT16_TO_CONE,
    }
}

pub fn catFromConeMatrix(method: CatMethod): Mat3 {
    switch (method) {
        .Bradford => return BRADFORD_FROM_CONE,
        .VonKries => return VON_KRIES_FROM_CONE,
        .CAT02 => return CAT02_FROM_CONE,
        .CAT16 => return CAT16_FROM_CONE,
    }
}

/// Compute the 3x3 chromatic adaptation matrix from source white `w1` to destination white `w2`
/// using the specified CAT method.
pub fn computeAdaptMatrix(w1: Vec3, w2: Vec3, method: CatMethod): Mat3 {
    const to_cone = catToConeMatrix(method);
    const from_cone = catFromConeMatrix(method);
    const cone_s = multiplyV3M3x3(w1, to_cone);
    const cone_d = multiplyV3M3x3(w2, to_cone);

    const scale: Mat3 = [
        [cone_d[0] / cone_s[0], 0.0, 0.0],
        [0.0, cone_d[1] / cone_s[1], 0.0],
        [0.0, 0.0, cone_d[2] / cone_s[2]],
    ];

    const scaled = multiplyMat3(scale, to_cone);
    return multiplyMat3(from_cone, scaled);
}

/// Adapt CIE XYZ tristimulus values from white point `w1` to `w2` using `method`.
pub fn adaptXYZ(w1: WhitePoint, w2: WhitePoint, xyz: Vec3, method: CatMethod): Vec3 {
    if (w1 == w2) return xyz;

    if (method == .Bradford) {
        if (w1 == .D65 && w2 == .D50) {
            return multiplyV3M3x3(xyz, BRADFORD_D65_TO_D50);
        }
        if (w1 == .D50 && w2 == .D65) {
            return multiplyV3M3x3(xyz, BRADFORD_D50_TO_D65);
        }
    }

    const mat = computeAdaptMatrix(whitePointXYZ(w1), whitePointXYZ(w2), method);
    return multiplyV3M3x3(xyz, mat);
}

/// Adapt CIE XYZ tristimulus values using Bradford CAT (Color.js default).
pub fn adaptBradford(w1: WhitePoint, w2: WhitePoint, xyz: Vec3): Vec3 {
    return adaptXYZ(w1, w2, xyz, .Bradford);
}

/// Adapt CIE XYZ tristimulus values between arbitrary XYZ white point vectors.
pub fn adaptXYZCustom(w1: Vec3, w2: Vec3, xyz: Vec3, method: CatMethod): Vec3 {
    if (w1[0] == w2[0] && w1[1] == w2[1] && w1[2] == w2[2]) return xyz;
    const mat = computeAdaptMatrix(w1, w2, method);
    return multiplyV3M3x3(xyz, mat);
}

// ---------------------------------------------------------------------------
// CIE Chromaticity coordinates (xy and u'v')
// ---------------------------------------------------------------------------

/// Compute CIE 1931 `(x, y)` chromaticity coordinates from CIE XYZ.
pub fn xyzToXy(xyz: Vec3): Vec2 {
    const sum = xyz[0] + xyz[1] + xyz[2];
    return vec2(xyz[0] / sum, xyz[1] / sum);
}

/// Compute CIE 1976 UCS `(u', v')` chromaticity coordinates from CIE XYZ.
pub fn xyzToUv(xyz: Vec3): Vec2 {
    const denom = xyz[0] + 15.0 * xyz[1] + 3.0 * xyz[2];
    return vec2((4.0 * xyz[0]) / denom, (9.0 * xyz[1]) / denom);
}

/// Reconstruct CIE XYZ from `(x, y)` chromaticity and luminance `Y`.
pub fn xyToXyz(x: f64, y: f64, lum_y: f64): Vec3 {
    if (y == 0.0 || !isFiniteF64(y)) return vec3(0.0, 0.0, 0.0);
    return vec3((x * lum_y) / y, lum_y, ((1.0 - x - y) * lum_y) / y);
}

/// Reconstruct CIE XYZ from `(u', v')` chromaticity and luminance `Y`.
pub fn uvToXyz(u_prime: f64, v_prime: f64, lum_y: f64): Vec3 {
    if (v_prime == 0.0 || !isFiniteF64(v_prime)) return vec3(0.0, 0.0, 0.0);
    const x = (9.0 * u_prime) / (4.0 * v_prime);
    const z = (12.0 - 3.0 * u_prime - 20.0 * v_prime) / (4.0 * v_prime);
    return vec3(lum_y * x, lum_y, lum_y * z);
}

/// Estimate correlated color temperature (CCT in Kelvin) from CIE `(x, y)` chromaticity
/// using McCamy's cubic approximation.
pub fn xyToCCT(x: f64, y: f64): f64 {
    const n = (x - 0.3320) / (0.1858 - y);
    return 449.0 * n * n * n + 3525.0 * n * n + 6823.3 * n + 5520.33;
}
