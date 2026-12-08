// Color.js RGB, Linear RGB, HDR RGB, XYZ Absolute, and Cylindrical RGB Color Spaces
// Pure CP port of srgb, srgb-linear, p3, p3-linear, a98rgb, a98rgb-linear, prophoto,
// prophoto-linear, rec2020, rec2020-linear, rec2020-oetf, rec2100-linear, rec2100-pq,
// rec2100-hlg, acescg, acescc, hsl, hsv, hwb, xyz-abs-d65

import {
    Vec3,
    Mat3,
    multiplyV3M3x3,
    spow,
    signF64,
    powF64,
    expF64,
    exp2F64,
    lnF64,
    log2F64,
    min2,
    max2,
    min3,
    max3,
    fmodPos,
    isNone,
    noneCoord,
    skipNone,
    vec3,
} from "./math_util.cp";
import { adaptBradford } from "./cat.cp";

// ---------------------------------------------------------------------------
// 1. XYZ Absolute D65 (diffuse media white = 203 cd/m^2 per BT.2048)
// ---------------------------------------------------------------------------

pub const MEDIA_WHITE_LUMINANCE: f64 = 203.0;

pub fn xyzD65ToAbsD65(xyz: Vec3): Vec3 {
    return vec3(xyz[0] * MEDIA_WHITE_LUMINANCE, xyz[1] * MEDIA_WHITE_LUMINANCE, xyz[2] * MEDIA_WHITE_LUMINANCE);
}

pub fn absD65ToXyzD65(abs_xyz: Vec3): Vec3 {
    return vec3(abs_xyz[0] / MEDIA_WHITE_LUMINANCE, abs_xyz[1] / MEDIA_WHITE_LUMINANCE, abs_xyz[2] / MEDIA_WHITE_LUMINANCE);
}

// ---------------------------------------------------------------------------
// 2. sRGB & Linear sRGB
// ---------------------------------------------------------------------------

pub const SRGB_TO_XYZ: Mat3 = [
    [0.41239079926595934, 0.357584339383878, 0.1804807884018343],
    [0.21263900587151027, 0.715168678767756, 0.07219231536073371],
    [0.01933081871559182, 0.11919477979462598, 0.9505321522496607],
];

pub const XYZ_TO_SRGB: Mat3 = [
    [3.2409699419045226, -1.537383177570094, -0.4986107602930034],
    [-0.9692436362808796, 1.8759675015077202, 0.04155505740717559],
    [0.05563007969699366, -0.20397695888897652, 1.0569715142428786],
];

pub fn srgbLinearToXyzD65(rgb: Vec3): Vec3 {
    return multiplyV3M3x3(rgb, SRGB_TO_XYZ);
}

pub fn xyzD65ToSrgbLinear(xyz: Vec3): Vec3 {
    return multiplyV3M3x3(xyz, XYZ_TO_SRGB);
}

pub fn linearChannelToSrgb(val: f64): f64 {
    const sign: f64 = if (val < 0.0) -1.0 else 1.0;
    const abs_v = val * sign;
    if (abs_v > 0.0031308) {
        return sign * (1.055 * powF64(abs_v, 1.0 / 2.4) - 0.055);
    }
    return 12.92 * val;
}

pub fn srgbChannelToLinear(val: f64): f64 {
    const sign: f64 = if (val < 0.0) -1.0 else 1.0;
    const abs_v = val * sign;
    if (abs_v <= 0.04045) {
        return val / 12.92;
    }
    return sign * powF64((abs_v + 0.055) / 1.055, 2.4);
}

pub fn srgbLinearToSrgb(rgb: Vec3): Vec3 {
    return vec3(linearChannelToSrgb(skipNone(rgb[0])), linearChannelToSrgb(skipNone(rgb[1])), linearChannelToSrgb(skipNone(rgb[2])));
}

pub fn srgbToSrgbLinear(rgb: Vec3): Vec3 {
    return vec3(srgbChannelToLinear(skipNone(rgb[0])), srgbChannelToLinear(skipNone(rgb[1])), srgbChannelToLinear(skipNone(rgb[2])));
}

// ---------------------------------------------------------------------------
// 3. Display P3 & Linear P3 (uses sRGB transfer curve)
// ---------------------------------------------------------------------------

pub const P3_TO_XYZ: Mat3 = [
    [0.4865709486482162, 0.26566769316909306, 0.1982172852343625],
    [0.2289745640697488, 0.6917385218365064, 0.079286914093745],
    [0.0, 0.04511338185890264, 1.043944368900976],
];

pub const XYZ_TO_P3: Mat3 = [
    [2.493496911941425, -0.9313836179191239, -0.40271078445071684],
    [-0.8294889695615747, 1.7626640603183463, 0.023624685841943577],
    [0.03584583024378447, -0.07617238926804182, 0.9568845240076872],
];

pub fn p3LinearToXyzD65(rgb: Vec3): Vec3 {
    return multiplyV3M3x3(rgb, P3_TO_XYZ);
}

pub fn xyzD65ToP3Linear(xyz: Vec3): Vec3 {
    return multiplyV3M3x3(xyz, XYZ_TO_P3);
}

pub fn p3LinearToP3(rgb: Vec3): Vec3 {
    return srgbLinearToSrgb(rgb);
}

pub fn p3ToP3Linear(rgb: Vec3): Vec3 {
    return srgbToSrgbLinear(rgb);
}

// ---------------------------------------------------------------------------
// 4. Adobe RGB (1998) & Linear A98 RGB
// ---------------------------------------------------------------------------

pub const A98_TO_XYZ: Mat3 = [
    [0.5766690429101305, 0.1855582379065463, 0.1882286462349947],
    [0.29734497525053605, 0.6273635662554661, 0.07529145849399788],
    [0.02703136138641234, 0.07068885253582723, 0.9913375368376388],
];

pub const XYZ_TO_A98: Mat3 = [
    [2.0415879038107465, -0.5650069742788596, -0.34473135077832956],
    [-0.9692436362808795, 1.8759675015077202, 0.04155505740717557],
    [0.013444280632031142, -0.11836239223101838, 1.0151749943912054],
];

pub fn a98LinearToXyzD65(rgb: Vec3): Vec3 {
    return multiplyV3M3x3(rgb, A98_TO_XYZ);
}

pub fn xyzD65ToA98Linear(xyz: Vec3): Vec3 {
    return multiplyV3M3x3(xyz, XYZ_TO_A98);
}

pub fn a98ToLinear(rgb: Vec3): Vec3 {
    const g = 563.0 / 256.0;
    return vec3(powF64(@abs(skipNone(rgb[0])), g) * signF64(skipNone(rgb[0])), powF64(@abs(skipNone(rgb[1])), g) * signF64(skipNone(rgb[1])), powF64(@abs(skipNone(rgb[2])), g) * signF64(skipNone(rgb[2])));
}

pub fn a98FromLinear(rgb: Vec3): Vec3 {
    const g = 256.0 / 563.0;
    return vec3(powF64(@abs(skipNone(rgb[0])), g) * signF64(skipNone(rgb[0])), powF64(@abs(skipNone(rgb[1])), g) * signF64(skipNone(rgb[1])), powF64(@abs(skipNone(rgb[2])), g) * signF64(skipNone(rgb[2])));
}

// ---------------------------------------------------------------------------
// 5. ProPhoto RGB & Linear ProPhoto RGB (D50 white point)
// ---------------------------------------------------------------------------

pub const PROPHOTO_TO_XYZ_D50: Mat3 = [
    [0.79776664490064230, 0.13518129740053308, 0.03134773412839220],
    [0.28807482881940130, 0.71183523424187300, 0.00008993693872564],
    [0.0, 0.0, 0.82510460251046020],
];

pub const XYZ_D50_TO_PROPHOTO: Mat3 = [
    [1.34578688164715830, -0.25557208737979464, -0.05110186497554526],
    [-0.54463070512490190, 1.50824774284514680, 0.02052744743642139],
    [0.0, 0.0, 1.21196754563894520],
];

const PROPHOTO_ET: f64 = 1.0 / 512.0;
const PROPHOTO_ET2: f64 = 16.0 / 512.0;

pub fn proPhotoLinearToXyzD50(rgb: Vec3): Vec3 {
    return multiplyV3M3x3(rgb, PROPHOTO_TO_XYZ_D50);
}

pub fn xyzD50ToProPhotoLinear(xyz: Vec3): Vec3 {
    return multiplyV3M3x3(xyz, XYZ_D50_TO_PROPHOTO);
}

fn proPhotoChannelToLinear(v: f64): f64 {
    const sign: f64 = if (v < 0.0) -1.0 else 1.0;
    const abs_v = v * sign;
    if (abs_v < PROPHOTO_ET2) return v / 16.0;
    return sign * powF64(abs_v, 1.8);
}

fn proPhotoChannelFromLinear(v: f64): f64 {
    const sign: f64 = if (v < 0.0) -1.0 else 1.0;
    const abs_v = v * sign;
    if (abs_v >= PROPHOTO_ET) return sign * powF64(abs_v, 1.0 / 1.8);
    return 16.0 * v;
}

pub fn proPhotoToLinear(rgb: Vec3): Vec3 {
    return vec3(proPhotoChannelToLinear(skipNone(rgb[0])), proPhotoChannelToLinear(skipNone(rgb[1])), proPhotoChannelToLinear(skipNone(rgb[2])));
}

pub fn proPhotoFromLinear(rgb: Vec3): Vec3 {
    return vec3(proPhotoChannelFromLinear(skipNone(rgb[0])), proPhotoChannelFromLinear(skipNone(rgb[1])), proPhotoChannelFromLinear(skipNone(rgb[2])));
}

// ---------------------------------------------------------------------------
// 6. REC.2020 (BT.1886 display-referred & BT.2020 OETF scene-referred) & REC.2100
// ---------------------------------------------------------------------------

pub const REC2020_TO_XYZ: Mat3 = [
    [0.6369580483012914, 0.14461690358620832, 0.1688809751641721],
    [0.2627002120112671, 0.6779980715188708, 0.05930171646986196],
    [0.0, 0.028072693049087428, 1.060985057710791],
];

pub const XYZ_TO_REC2020: Mat3 = [
    [1.716651187971268, -0.355670783776392, -0.253366281373660],
    [-0.666684351832489, 1.616481236634939, 0.0157685458139111],
    [0.017639857445311, -0.042770613257809, 0.942103121235474],
];

pub fn rec2020LinearToXyzD65(rgb: Vec3): Vec3 {
    return multiplyV3M3x3(rgb, REC2020_TO_XYZ);
}

pub fn xyzD65ToRec2020Linear(xyz: Vec3): Vec3 {
    return multiplyV3M3x3(xyz, XYZ_TO_REC2020);
}

/// REC.2020 display-referred transfer (BT.1886 gamma 2.4).
pub fn rec2020ToLinear(rgb: Vec3): Vec3 {
    return vec3(spow(skipNone(rgb[0]), 2.4), spow(skipNone(rgb[1]), 2.4), spow(skipNone(rgb[2]), 2.4));
}

pub fn rec2020FromLinear(rgb: Vec3): Vec3 {
    return vec3(spow(skipNone(rgb[0]), 1.0 / 2.4), spow(skipNone(rgb[1]), 1.0 / 2.4), spow(skipNone(rgb[2]), 1.0 / 2.4));
}

/// REC.2020 scene-referred OETF (ITU-R BT.2020-2 table 4).
const REC2020_ALPHA: f64 = 1.09929682680944;
const REC2020_BETA: f64 = 0.018053968510807;

fn rec2020OetfChannelToLinear(val: f64): f64 {
    const sign: f64 = if (val < 0.0) -1.0 else 1.0;
    const abs_v = val * sign;
    if (abs_v < REC2020_BETA * 4.5) return val / 4.5;
    return sign * powF64((abs_v + REC2020_ALPHA - 1.0) / REC2020_ALPHA, 1.0 / 0.45);
}

fn rec2020OetfChannelFromLinear(val: f64): f64 {
    const sign: f64 = if (val < 0.0) -1.0 else 1.0;
    const abs_v = val * sign;
    if (abs_v >= REC2020_BETA) {
        return sign * (REC2020_ALPHA * powF64(abs_v, 0.45) - (REC2020_ALPHA - 1.0));
    }
    return 4.5 * val;
}

pub fn rec2020OetfToLinear(rgb: Vec3): Vec3 {
    return vec3(rec2020OetfChannelToLinear(skipNone(rgb[0])), rec2020OetfChannelToLinear(skipNone(rgb[1])), rec2020OetfChannelToLinear(skipNone(rgb[2])));
}

pub fn rec2020OetfFromLinear(rgb: Vec3): Vec3 {
    return vec3(rec2020OetfChannelFromLinear(skipNone(rgb[0])), rec2020OetfChannelFromLinear(skipNone(rgb[1])), rec2020OetfChannelFromLinear(skipNone(rgb[2])));
}

// ---------------------------------------------------------------------------
// 7. REC.2100-PQ and REC.2100-HLG
// ---------------------------------------------------------------------------

const PQ_N: f64 = 2610.0 / 16384.0;
const PQ_N_INV: f64 = 16384.0 / 2610.0;
const PQ_M: f64 = 2523.0 / 32.0;
const PQ_M_INV: f64 = 32.0 / 2523.0;
const PQ_C1: f64 = 3424.0 / 4096.0;
const PQ_C2: f64 = 2413.0 / 128.0;
const PQ_C3: f64 = 2392.0 / 128.0;

fn pqChannelToLinear(val: f64): f64 {
    const vp = powF64(max2(val, 0.0), PQ_M_INV);
    const num = max2(vp - PQ_C1, 0.0);
    const denom = PQ_C2 - PQ_C3 * vp;
    const x = powF64(num / denom, PQ_N_INV);
    return (x * 10000.0) / MEDIA_WHITE_LUMINANCE;
}

fn pqChannelFromLinear(val: f64): f64 {
    const x = max2((val * MEDIA_WHITE_LUMINANCE) / 10000.0, 0.0);
    const xn = powF64(x, PQ_N);
    const num = PQ_C1 + PQ_C2 * xn;
    const denom = 1.0 + PQ_C3 * xn;
    return powF64(num / denom, PQ_M);
}

pub fn rec2100PqToLinear(rgb: Vec3): Vec3 {
    return vec3(pqChannelToLinear(skipNone(rgb[0])), pqChannelToLinear(skipNone(rgb[1])), pqChannelToLinear(skipNone(rgb[2])));
}

pub fn rec2100PqFromLinear(rgb: Vec3): Vec3 {
    return vec3(pqChannelFromLinear(skipNone(rgb[0])), pqChannelFromLinear(skipNone(rgb[1])), pqChannelFromLinear(skipNone(rgb[2])));
}

const HLG_A: f64 = 0.17883277;
const HLG_B: f64 = 0.28466892;
const HLG_C: f64 = 0.55991073;
const HLG_SCALE: f64 = 3.7743;

fn hlgChannelToLinear(val: f64): f64 {
    if (val <= 0.5) {
        return ((val * val) / 3.0) * HLG_SCALE;
    }
    return ((expF64((val - HLG_C) / HLG_A) + HLG_B) / 12.0) * HLG_SCALE;
}

fn hlgChannelFromLinear(val_in: f64): f64 {
    const val = val_in / HLG_SCALE;
    if (val <= 1.0 / 12.0) {
        return spow(3.0 * val, 0.5);
    }
    return HLG_A * lnF64(12.0 * val - HLG_B) + HLG_C;
}

pub fn rec2100HlgToLinear(rgb: Vec3): Vec3 {
    return vec3(hlgChannelToLinear(skipNone(rgb[0])), hlgChannelToLinear(skipNone(rgb[1])), hlgChannelToLinear(skipNone(rgb[2])));
}

pub fn rec2100HlgFromLinear(rgb: Vec3): Vec3 {
    return vec3(hlgChannelFromLinear(skipNone(rgb[0])), hlgChannelFromLinear(skipNone(rgb[1])), hlgChannelFromLinear(skipNone(rgb[2])));
}

// ---------------------------------------------------------------------------
// 8. ACEScg & ACEScc (ACES white point adapted to/from D65 via Bradford)
// ---------------------------------------------------------------------------

pub const ACESCG_TO_XYZ_ACES: Mat3 = [
    [0.6624541811085053, 0.13400420645643313, 0.1561876870049078],
    [0.27222871678091454, 0.6740817658111484, 0.05368951740793705],
    [-0.005574649490394108, 0.004060733528982826, 1.0103391003129971],
];

pub const XYZ_ACES_TO_ACESCG: Mat3 = [
    [1.6410233796943257, -0.32480329418479, -0.23642469523761225],
    [-0.6636628587229829, 1.6153315916573379, 0.016756347685530137],
    [0.011721894328375376, -0.008284441996237409, 0.9883948585390215],
];

pub fn acescgToXyzD65(rgb: Vec3): Vec3 {
    const xyz_aces = multiplyV3M3x3(rgb, ACESCG_TO_XYZ_ACES);
    return adaptBradford(.ACES, .D65, xyz_aces);
}

pub fn xyzD65ToAcescg(xyz_d65: Vec3): Vec3 {
    const xyz_aces = adaptBradford(.D65, .ACES, xyz_d65);
    return multiplyV3M3x3(xyz_aces, XYZ_ACES_TO_ACESCG);
}

const ACESCC_EPS: f64 = 1.0 / 65536.0;
const ACESCC_LOW: f64 = (9.72 - 15.0) / 17.52;
const ACESCC_MAX: f64 = 1.4679963120447177; // (log2(65504) + 9.72) / 17.52

fn acesccChannelToLinear(val: f64): f64 {
    if (val <= ACESCC_LOW) {
        return (exp2F64(val * 17.52 - 9.72) - ACESCC_EPS) * 2.0;
    } else if (val < ACESCC_MAX) {
        return exp2F64(val * 17.52 - 9.72);
    }
    return 65504.0;
}

fn acesccChannelFromLinear(val: f64): f64 {
    if (val <= 0.0) {
        return (log2F64(ACESCC_EPS) + 9.72) / 17.52;
    } else if (val < ACESCC_EPS) {
        return (log2F64(ACESCC_EPS + val * 0.5) + 9.72) / 17.52;
    }
    return (log2F64(val) + 9.72) / 17.52;
}

pub fn acesccToAcescg(rgb: Vec3): Vec3 {
    return vec3(acesccChannelToLinear(skipNone(rgb[0])), acesccChannelToLinear(skipNone(rgb[1])), acesccChannelToLinear(skipNone(rgb[2])));
}

pub fn acescgToAcescc(rgb: Vec3): Vec3 {
    return vec3(acesccChannelFromLinear(skipNone(rgb[0])), acesccChannelFromLinear(skipNone(rgb[1])), acesccChannelFromLinear(skipNone(rgb[2])));
}

// ---------------------------------------------------------------------------
// 9. Cylindrical RGB Spaces: HSL, HSV, HWB
// ---------------------------------------------------------------------------

/// Convert gamma-encoded RGB `[0..1]` to HSL `vec3(h: 0..360 or none, s: 0..100, l: 0..100)`.
pub fn rgbToHsl(rgb: Vec3): Vec3 {
    const r = skipNone(rgb[0]);
    const g = skipNone(rgb[1]);
    const b = skipNone(rgb[2]);
    const mx = max3(r, g, b);
    const mn = min3(r, g, b);
    let h: f64 = noneCoord();
    let s: f64 = 0.0;
    const l = (mn + mx) / 2.0;
    const d = mx - mn;

    if (d != 0.0) {
        s = if (l == 0.0 || l == 1.0) 0.0 else (mx - l) / min2(l, 1.0 - l);
        if (mx == r) {
            const off: f64 = if (g < b) 6.0 else 0.0;
            h = (g - b) / d + off;
        } else if (mx == g) {
            h = (b - r) / d + 2.0;
        } else {
            h = (r - g) / d + 4.0;
        }
        h *= 60.0;
    }

    if (s < 0.0) {
        if (!isNone(h)) h += 180.0;
        s = @abs(s);
    }
    if (!isNone(h) && h >= 360.0) {
        h -= 360.0;
    }
    return vec3(h, s * 100.0, l * 100.0);
}

fn hslHelper(n: f64, h: f64, s: f64, l: f64): f64 {
    const k = fmodPos(n + h / 30.0, 12.0);
    const a = s * min2(l, 1.0 - l);
    return l - a * max2(-1.0, min3(k - 3.0, 9.0 - k, 1.0));
}

/// Convert HSL `vec3(h: deg, s: 0..100, l: 0..100)` to gamma-encoded RGB `[0..1]`.
pub fn hslToRgb(hsl: Vec3): Vec3 {
    const h = fmodPos(skipNone(hsl[0]), 360.0);
    const s = skipNone(hsl[1]) / 100.0;
    const l = skipNone(hsl[2]) / 100.0;
    return vec3(hslHelper(0.0, h, s, l), hslHelper(8.0, h, s, l), hslHelper(4.0, h, s, l));
}

/// Convert gamma-encoded RGB `[0..1]` to HSV `vec3(h: 0..360 or none, s: 0..100, v: 0..100)`.
pub fn rgbToHsv(rgb: Vec3): Vec3 {
    const r = skipNone(rgb[0]);
    const g = skipNone(rgb[1]);
    const b = skipNone(rgb[2]);
    const mx = max3(r, g, b);
    const mn = min3(r, g, b);
    let h: f64 = noneCoord();
    let s: f64 = 0.0;
    const v = mx;
    const d = mx - mn;

    if (d != 0.0) {
        if (mx == r) {
            const off: f64 = if (g < b) 6.0 else 0.0;
            h = (g - b) / d + off;
        } else if (mx == g) {
            h = (b - r) / d + 2.0;
        } else {
            h = (r - g) / d + 4.0;
        }
        h *= 60.0;
    }

    if (v != 0.0) {
        s = d / v;
    }
    if (!isNone(h) && h >= 360.0) {
        h -= 360.0;
    }
    return vec3(h, s * 100.0, v * 100.0);
}

fn hsvHelper(n: f64, h: f64, s: f64, v: f64): f64 {
    const k = fmodPos(n + h / 60.0, 6.0);
    return v - v * s * max2(0.0, min3(k, 4.0 - k, 1.0));
}

/// Convert HSV `vec3(h: deg, s: 0..100, v: 0..100)` to gamma-encoded RGB `[0..1]`.
pub fn hsvToRgb(hsv: Vec3): Vec3 {
    const h = fmodPos(skipNone(hsv[0]), 360.0);
    const s = skipNone(hsv[1]) / 100.0;
    const v = skipNone(hsv[2]) / 100.0;
    return vec3(hsvHelper(5.0, h, s, v), hsvHelper(3.0, h, s, v), hsvHelper(1.0, h, s, v));
}

/// Convert HSV to HWB `vec3(h, w: 0..100, b: 0..100)`.
pub fn hsvToHwb(hsv: Vec3): Vec3 {
    const h = hsv[0];
    const s = skipNone(hsv[1]);
    const v = skipNone(hsv[2]);
    return vec3(h, (v * (100.0 - s)) / 100.0, 100.0 - v);
}

/// Convert HWB `vec3(h, w: 0..100, b: 0..100)` to HSV.
pub fn hwbToHsv(hwb: Vec3): Vec3 {
    const h = hwb[0];
    const w = skipNone(hwb[1]) / 100.0;
    const b = skipNone(hwb[2]) / 100.0;
    const sum = w + b;
    if (sum >= 1.0) {
        const gray = w / sum;
        return vec3(h, 0.0, gray * 100.0);
    }
    const v = 1.0 - b;
    const s = if (v == 0.0) 0.0 else 1.0 - w / v;
    return vec3(h, s * 100.0, v * 100.0);
}
