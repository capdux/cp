// Color.js Appearance Models and Data-Driven Perceptual Spaces:
// CAM16-JMh, HCT (Material Design), Helmlab MetricSpace (v21), HelmGen & HelmGenLCh
// Pure CP port of src/spaces/cam16.js, hct.js, helmlab.js, helmgen.js, helmgenlch.js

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
    spow,
    copySign,
    cbrtF64,
    pow3,
    pow4,
    powF64,
    expF64,
    sinhF64,
    asinhF64,
    atan2F64,
    zdiv,
    clamp,
    interpolate,
    constrainAngle,
    bisectLeft,
    fmodPos,
    min2,
    max2,
    min3,
    max3,
    skipNone,
    noneCoord,
    vec3,
    vec2,
} from "./math_util.cp";
import { WHITE_D65 } from "./cat.cp";
import { rectToPolar, polarToRect } from "./spaces_perceptual.cp";

// ---------------------------------------------------------------------------
// 1. CAM16 Color Appearance Model & CAM16-JMh
// ---------------------------------------------------------------------------

pub enum Cam16Surround {
    Dark,
    Dim,
    Average,
}

pub struct Cam16Environment {
    ref_white: Vec3;
    la: f64;
    yb: f64;
    c: f64;
    nc: f64;
    fl: f64;
    fl_root: f64;
    n: f64;
    z: f64;
    nbb: f64;
    ncb: f64;
    d_rgb: Vec3;
    d_rgb_inv: Vec3;
    a_w: f64;
    discounting: bool;
}

pub struct Cam16Correlates {
    j: f64;
    c: f64;
    h: f64;
    s: f64;
    q: f64;
    m: f64;
    h_quad: f64;
}

pub const CAM16_M_CAT16: Mat3 = [
    [0.401288, 0.650173, -0.051461],
    [-0.250268, 1.204414, 0.045854],
    [-0.002079, 0.048952, 0.953127],
];

pub const CAM16_M_CAT16_INV: Mat3 = [
    [1.8620678550872327, -1.0112546305316843, 0.14918677544445175],
    [0.38752654323613717, 0.6214474419314753, -0.008973985167612518],
    [-0.015841498849333856, -0.03412293802851557, 1.0499644368778496],
];

pub const CAM16_M1: Mat3 = [
    [460.0, 451.0, 288.0],
    [460.0, -891.0, -261.0],
    [460.0, -220.0, -6300.0],
];

const CAM16_ADAPTED_COEF: f64 = 0.42;
const CAM16_ADAPTED_COEF_INV: f64 = 1.0 / 0.42;

const HUE_QUAD_H: [5]f64 = [20.14, 90.0, 164.25, 237.53, 380.14];
const HUE_QUAD_E: [5]f64 = [0.8, 0.7, 1.0, 1.2, 0.8];
const HUE_QUAD_BIG_H: [5]f64 = [0.0, 100.0, 200.0, 300.0, 400.0];

pub fn cam16Adapt(coords: Vec3, fl: f64): Vec3 {
    const x0 = spow(fl * @abs(coords[0]) * 0.01, CAM16_ADAPTED_COEF);
    const x1 = spow(fl * @abs(coords[1]) * 0.01, CAM16_ADAPTED_COEF);
    const x2 = spow(fl * @abs(coords[2]) * 0.01, CAM16_ADAPTED_COEF);
    return vec3((400.0 * copySign(x0, coords[0])) / (x0 + 27.13), (400.0 * copySign(x1, coords[1])) / (x1 + 27.13), (400.0 * copySign(x2, coords[2])) / (x2 + 27.13));
}

pub fn cam16Unadapt(adapted: Vec3, fl: f64): Vec3 {
    const constant = (100.0 / fl) * powF64(27.13, CAM16_ADAPTED_COEF_INV);
    const c0 = @abs(adapted[0]);
    const c1 = @abs(adapted[1]);
    const c2 = @abs(adapted[2]);
    return vec3(copySign(constant * spow(c0 / (400.0 - c0), CAM16_ADAPTED_COEF_INV), adapted[0]), copySign(constant * spow(c1 / (400.0 - c1), CAM16_ADAPTED_COEF_INV), adapted[1]), copySign(constant * spow(c2 / (400.0 - c2), CAM16_ADAPTED_COEF_INV), adapted[2]));
}

pub fn cam16HueQuadrature(h: f64): f64 {
    let hp = constrainAngle(h);
    if (hp <= HUE_QUAD_H[0]) hp += 360.0;
    const idx_raw = bisectLeft(&HUE_QUAD_H, hp);
    const i = if (idx_raw > 0) idx_raw - 1 else 0;
    const hi = HUE_QUAD_H[i];
    const hii = HUE_QUAD_H[i + 1];
    const ei = HUE_QUAD_E[i];
    const eii = HUE_QUAD_E[i + 1];
    const big_hi = HUE_QUAD_BIG_H[i];
    const t = (hp - hi) / ei;
    return big_hi + (100.0 * t) / (t + (hii - hp) / eii);
}

pub fn cam16InvHueQuadrature(big_h: f64): f64 {
    let hp = fmodPos(big_h, 400.0);
    const idx_u32: u32 = @intFromFloat(@floor(0.01 * hp));
    const i: usize = @min(usize(idx_u32), 3);
    hp = fmodPos(hp, 100.0);
    const hi = HUE_QUAD_H[i];
    const hii = HUE_QUAD_H[i + 1];
    const ei = HUE_QUAD_E[i];
    const eii = HUE_QUAD_E[i + 1];
    return constrainAngle((hp * (eii * hi - ei * hii) - 100.0 * hi * eii) / (hp * (eii - ei) - 100.0 * eii));
}

pub fn cam16Environment(
    ref_white: Vec3,
    adapting_luminance: f64,
    background_luminance: f64,
    surround: Cam16Surround,
    discounting: bool,
): Cam16Environment {
    const xyz_w: Vec3 = [ref_white[0] * 100.0, ref_white[1] * 100.0, ref_white[2] * 100.0];
    const yw = xyz_w[1];
    const rgb_w = multiplyV3M3x3(xyz_w, CAM16_M_CAT16);

    let f_val: f64 = 1.0;
    let c_val: f64 = 0.69;
    let nc_val: f64 = 1.0;
    switch (surround) {
        .Dark => {
            f_val = 0.8;
            c_val = 0.525;
            nc_val = 0.8;
        },
        .Dim => {
            f_val = 0.9;
            c_val = 0.59;
            nc_val = 0.9;
        },
        .Average => {
            f_val = 1.0;
            c_val = 0.69;
            nc_val = 1.0;
        },
    }

    const k = 1.0 / (5.0 * adapting_luminance + 1.0);
    const k4 = pow4(k);
    const fl = k4 * adapting_luminance + 0.1 * (1.0 - k4) * (1.0 - k4) * cbrtF64(5.0 * adapting_luminance);
    const fl_root = powF64(fl, 0.25);

    const n = background_luminance / yw;
    const z = 1.48 + @sqrt(n);
    const nbb = 0.725 * powF64(n, -0.2);
    const ncb = nbb;

    const d = if (discounting)
        1.0
    else
        max2(min2(f_val * (1.0 - (1.0 / 3.6) * expF64((-adapting_luminance - 42.0) / 92.0)), 1.0), 0.0);

    const d_rgb: Vec3 = [
        interpolate(1.0, yw / rgb_w[0], d),
        interpolate(1.0, yw / rgb_w[1], d),
        interpolate(1.0, yw / rgb_w[2], d),
    ];
    const d_rgb_inv: Vec3 = [1.0 / d_rgb[0], 1.0 / d_rgb[1], 1.0 / d_rgb[2]];

    const rgb_cw: Vec3 = [rgb_w[0] * d_rgb[0], rgb_w[1] * d_rgb[1], rgb_w[2] * d_rgb[2]];
    const rgb_aw = cam16Adapt(rgb_cw, fl);
    const a_w = nbb * (2.0 * rgb_aw[0] + rgb_aw[1] + 0.05 * rgb_aw[2]);

    return Cam16Environment{
        ref_white: ref_white,
        la: adapting_luminance,
        yb: background_luminance,
        c: c_val,
        nc: nc_val,
        fl: fl,
        fl_root: fl_root,
        n: n,
        z: z,
        nbb: nbb,
        ncb: ncb,
        d_rgb: d_rgb,
        d_rgb_inv: d_rgb_inv,
        a_w: a_w,
        discounting: discounting,
    };
}

/// Default CAM16-JMh viewing conditions (D65, La = (64/pi)*0.2, Yb = 20, Average).
pub fn defaultCam16Env(): Cam16Environment {
    return cam16Environment(WHITE_D65, (64.0 / PI) * 0.2, 20.0, .Average, false);
}

pub fn toCam16(xyz_d65: Vec3, env: Cam16Environment): Cam16Correlates {
    const xyz100: Vec3 = [skipNone(xyz_d65[0]) * 100.0, skipNone(xyz_d65[1]) * 100.0, skipNone(xyz_d65[2]) * 100.0];
    const raw_rgb = multiplyV3M3x3(xyz100, CAM16_M_CAT16);
    const rgb_c: Vec3 = [raw_rgb[0] * env.d_rgb[0], raw_rgb[1] * env.d_rgb[1], raw_rgb[2] * env.d_rgb[2]];
    const rgb_a = cam16Adapt(rgb_c, env.fl);

    const a = rgb_a[0] + (-12.0 * rgb_a[1] + rgb_a[2]) / 11.0;
    const b = (rgb_a[0] + rgb_a[1] - 2.0 * rgb_a[2]) / 9.0;
    const h_rad = fmodPos(atan2F64(b, a), TAU);

    const et = 0.25 * (@cos(h_rad + 2.0) + 3.8);
    const t = (50000.0 / 13.0) * env.nc * env.ncb *
        zdiv(et * @sqrt(a * a + b * b), rgb_a[0] + rgb_a[1] + 1.05 * rgb_a[2] + 0.305);
    const alpha = spow(t, 0.9) * powF64(1.64 - powF64(0.29, env.n), 0.73);

    const big_a = env.nbb * (2.0 * rgb_a[0] + rgb_a[1] + 0.05 * rgb_a[2]);
    const j_root = spow(big_a / env.a_w, 0.5 * env.c * env.z);
    const j = 100.0 * spow(j_root, 2.0);
    const q = (4.0 / env.c) * j_root * (env.a_w + 4.0) * env.fl_root;
    const c = alpha * j_root;
    const m = c * env.fl_root;
    const h = constrainAngle(h_rad * RAD_TO_DEG);
    const h_quad = cam16HueQuadrature(h);
    const s = 50.0 * spow((env.c * alpha) / (env.a_w + 4.0), 0.5);

    return Cam16Correlates{ j: j, c: c, h: h, s: s, q: q, m: m, h_quad: h_quad };
}

/// Inverse CAM16 from `(J, C, h)` (used by HCT).
pub fn fromCam16JCh(j: f64, c: f64, h: f64, env: Cam16Environment): Vec3 {
    if (j == 0.0) return vec3(0.0, 0.0, 0.0);
    const h_rad = constrainAngle(skipNone(h)) * DEG_TO_RAD;
    const cosh = @cos(h_rad);
    const sinh = @sin(h_rad);
    const j_root = spow(j, 0.5) * 0.1;
    const alpha = c / j_root;
    return fromCam16Core(j_root, alpha, h_rad, cosh, sinh, env);
}

/// Inverse CAM16 from `(J, M, h)` (used by CAM16-JMh).
pub fn fromCam16JMh(j: f64, m: f64, h: f64, env: Cam16Environment): Vec3 {
    if (j == 0.0) return vec3(0.0, 0.0, 0.0);
    const h_rad = constrainAngle(skipNone(h)) * DEG_TO_RAD;
    const cosh = @cos(h_rad);
    const sinh = @sin(h_rad);
    const j_root = spow(j, 0.5) * 0.1;
    const alpha = m / env.fl_root / j_root;
    return fromCam16Core(j_root, alpha, h_rad, cosh, sinh, env);
}

fn fromCam16Core(j_root: f64, alpha: f64, h_rad: f64, cosh: f64, sinh: f64, env: Cam16Environment): Vec3 {
    const t = spow(alpha * powF64(1.64 - powF64(0.29, env.n), -0.73), 10.0 / 9.0);
    const et = 0.25 * (@cos(h_rad + 2.0) + 3.8);
    const big_a = env.a_w * spow(j_root, 2.0 / env.c / env.z);
    const p1 = (50000.0 / 13.0) * env.nc * env.ncb * et;
    const p2 = big_a / env.nbb;
    const r = 23.0 * (p2 + 0.305) * zdiv(t, 23.0 * p1 + t * (11.0 * cosh + 108.0 * sinh));
    const a = r * cosh;
    const b = r * sinh;

    const m1_out = multiplyV3M3x3(vec3(p2, a, b), CAM16_M1);
    const scaled: Vec3 = [m1_out[0] / 1403.0, m1_out[1] / 1403.0, m1_out[2] / 1403.0];
    const rgb_c = cam16Unadapt(scaled, env.fl);
    const unadapted: Vec3 = [rgb_c[0] * env.d_rgb_inv[0], rgb_c[1] * env.d_rgb_inv[1], rgb_c[2] * env.d_rgb_inv[2]];
    const xyz100 = multiplyV3M3x3(unadapted, CAM16_M_CAT16_INV);
    return vec3(xyz100[0] / 100.0, xyz100[1] / 100.0, xyz100[2] / 100.0);
}

pub fn xyzD65ToCam16Jmh(xyz: Vec3): Vec3 {
    const env = defaultCam16Env();
    const cam = toCam16(xyz, env);
    const eps = 105.0 / 100000.0;
    const is_achromatic = @abs(cam.m) < eps;
    return vec3(cam.j, if (is_achromatic) 0.0 else cam.m, if (is_achromatic) noneCoord() else cam.h);
}

pub fn cam16JmhToXyzD65(jmh: Vec3): Vec3 {
    const env = defaultCam16Env();
    return fromCam16JMh(skipNone(jmh[0]), skipNone(jmh[1]), skipNone(jmh[2]), env);
}

// ---------------------------------------------------------------------------
// 2. HCT (Google Material Design 3 Hue-Chroma-Tone)
// ---------------------------------------------------------------------------

const HCT_CIE_EPS: f64 = 216.0 / 24389.0;
const HCT_CIE_KAPPA: f64 = 24389.0 / 27.0;

pub fn toLstar(y: f64): f64 {
    const fy = if (y > HCT_CIE_EPS) cbrtF64(y) else (HCT_CIE_KAPPA * y + 16.0) / 116.0;
    return 116.0 * fy - 16.0;
}

pub fn fromLstar(lstar: f64): f64 {
    if (lstar > 8.0) return pow3((lstar + 16.0) / 116.0);
    return lstar / HCT_CIE_KAPPA;
}

pub fn hctViewingConditions(): Cam16Environment {
    const y50 = fromLstar(50.0);
    return cam16Environment(WHITE_D65, (200.0 / PI) * y50, y50 * 100.0, .Average, false);
}

pub fn xyzD65ToHct(xyz: Vec3): Vec3 {
    const env = hctViewingConditions();
    const t = toLstar(skipNone(xyz[1]));
    if (t == 0.0) {
        return vec3(noneCoord(), 0.0, 0.0);
    }
    const cam = toCam16(xyz, env);
    const eps = 145.0 / 100000.0;
    if (cam.c < eps) {
        return vec3(noneCoord(), 0.0, t);
    }
    return vec3(constrainAngle(cam.h), cam.c, t);
}

pub fn hctToXyzD65(hct: Vec3): Vec3 {
    const h = skipNone(hct[0]);
    const c = skipNone(hct[1]);
    const t = skipNone(hct[2]);

    if (t == 0.0) return vec3(0.0, 0.0, 0.0);

    const env = hctViewingConditions();
    const y = fromLstar(t);

    let j: f64 = 0.0;
    if (t > 0.0) {
        j = 0.00379058511492914 * t * t + 0.608983189401032 * t + 0.9155088574762233;
    } else {
        j = 9.514440756550361e-6 * t * t + 0.08693057439788597 * t - 21.928975842194614;
    }

    const threshold: f64 = 2e-12;
    const max_attempts: usize = 15;
    let attempt: usize = 0;
    let last: f64 = INF_F64;
    let best: Vec3 = [0.0, 0.0, 0.0];

    while (attempt <= max_attempts) : (attempt += 1) {
        const xyz = fromCam16JCh(j, c, h, env);
        const delta = @abs(xyz[1] - y);
        if (delta < last) {
            if (delta <= threshold) return xyz;
            best = xyz;
            last = delta;
        }
        j = j - ((xyz[1] - y) * j) / (2.0 * xyz[1]);
    }
    return best;
}

// ---------------------------------------------------------------------------
// 3. Helmlab MetricSpace (v21, 13-stage perceptual space)
// ---------------------------------------------------------------------------

const HELM_CAT_TO: Mat3 = [
    [1.000042977349746, 2.0718877053183e-05, -4.361018085669474e-05],
    [2.6946201090235744e-05, 0.9999906145080147, -1.4898828405401079e-05],
    [-7.941753620756204e-06, 1.2875204405137254e-05, 0.9997859822609763],
];

const HELM_CAT_FROM: Mat3 = [
    [0.9999570254019492, -2.071874272730964e-05, 4.361733292468361e-05],
    [-2.694517763358666e-05, 1.000009385946497, 1.490098223546482e-05],
    [7.943459292954202e-06, -1.287824596735154e-05, 1.000214063706999],
];

const HELM_M1: Mat3 = [
    [0.72129864331134985189, 0.45344826541531813024, -0.19288975751942616377],
    [-0.78821186949557897616, 1.79524137675723594043, 0.08761724511817850503],
    [-0.09177005999121559676, 0.45765588659459255361, 1.29220455139176770842],
];

const HELM_M1_INV: Mat3 = [
    [1.06510729580885898926, -0.31500440753011210715, 0.18034923817410389302],
    [0.47211077138377960383, 0.42719957659624552271, 0.04150680489380984689],
    [-0.09156391926309541407, -0.17367093631949789834, 0.77197903825582936399],
];

const HELM_M2: Mat3 = [
    [-0.26355622180094095963, 0.41683228837031738312, 0.49267631416564028335],
    [1.88975705087773215851, -3.12122320342057735232, 1.04216669210603840590],
    [0.35851086179620561545, 1.76940281937903676202, -1.41206260676953720967],
];

const HELM_M2_INV: Mat3 = [
    [0.91838978228150214278, 0.52320512370886662623, 0.70658045980908557038],
    [1.08990905744330257576, 0.07005324849041903723, 0.43197768747870440853],
    [1.59889572926420897581, 0.22061850068770233468, 0.01250603735522095097],
];

const HELM_GAMMA: Vec3 = [0.47229813098762524, 0.5149184096354483, 0.5113233386366979];
const HELM_INV_GAMMA: Vec3 = [2.1173067060606283, 1.9420552485353544, 1.9557096741686448];

const H_COS1: f64 = -0.02833024015436984;
const H_SIN1: f64 = -0.21131429516166544;
const H_COS2: f64 = 0.2189784817615645;
const H_SIN2: f64 = -0.06871898981942523;
const H_COS3: f64 = 0.005506053349515315;
const H_SIN3: f64 = -0.0641329861299175;
const H_COS4: f64 = -0.053592461436994296;
const H_SIN4: f64 = -0.00954137464208059;

const HK_WEIGHT: f64 = 0.2676231133101982;
const HK_POWER: f64 = 0.8934892185255707;
const HK_HUE_MOD: f64 = 0.7173169828841472;
const HK_SIN1: f64 = 0.6915224124600773;
const HK_COS2: f64 = 0.48647127559605596;
const HK_SIN2: f64 = 0.9853124591201782;

const L_CORR_P1: f64 = 0.5385456675962418;
const L_CORR_P2: f64 = 0.12508858146241716;
const L_CORR_P3: f64 = 0.6768950256217603;
const LH_COS1: f64 = -0.4963251525324449;
const LH_SIN1: f64 = -0.09564696283240552;

const LP_DARK: f64 = -0.029053748937210654;
const LP_DARK_HCOS: f64 = 1.3346761652952872;
const LP_DARK_HSIN: f64 = -0.1698908144723919;

const CS_COS1: f64 = -0.195370576218515;
const CS_SIN1: f64 = 0.5330819227283227;
const CS_COS2: f64 = 0.08863325582067766;
const CS_SIN2: f64 = 0.9365540137751136;
const CS_COS3: f64 = 0.13789738139719568;
const CS_SIN3: f64 = 0.061650260197979936;
const CS_COS4: f64 = 0.0641970862504494;
const CS_SIN4: f64 = -0.027401052793571013;

const CP_COS1: f64 = -0.09900209889026965;
const CP_SIN1: f64 = 0.059635520647228726;
const CP_COS2: f64 = -0.013586499967803128;
const CP_SIN2: f64 = 0.2253393118474472;

const LC1: f64 = -1.5239477450767043;
const LC2: f64 = -1.751157310240011;

const HLC_COS1: f64 = -0.43576378069144767;
const HLC_SIN1: f64 = 1.060094063845983;
const HLC_COS2: f64 = 0.47931193034584496;
const HLC_SIN2: f64 = -0.2622579649434462;

const HL_COS1: f64 = 0.13610794232685908;
const HL_SIN1: f64 = 0.1168702235362288;
const HL_COS2: f64 = -0.01617739641422492;
const HL_SIN2: f64 = 0.038145638815030566;

const HELM_PHI: f64 = -28.2 * DEG_TO_RAD;

fn helmHueDelta(h: f64): f64 {
    return H_COS1 * @cos(h) + H_SIN1 * @sin(h) +
        H_COS2 * @cos(2.0 * h) + H_SIN2 * @sin(2.0 * h) +
        H_COS3 * @cos(3.0 * h) + H_SIN3 * @sin(3.0 * h) +
        H_COS4 * @cos(4.0 * h) + H_SIN4 * @sin(4.0 * h);
}

fn helmHueDeltaDeriv(h: f64): f64 {
    return -H_COS1 * @sin(h) + H_SIN1 * @cos(h) +
        -2.0 * H_COS2 * @sin(2.0 * h) + 2.0 * H_SIN2 * @cos(2.0 * h) +
        -3.0 * H_COS3 * @sin(3.0 * h) + 3.0 * H_SIN3 * @cos(3.0 * h) +
        -4.0 * H_COS4 * @sin(4.0 * h) + 4.0 * H_SIN4 * @cos(4.0 * h);
}

fn helmChromaScaleH(h: f64): f64 {
    const log_s = CS_COS1 * @cos(h) + CS_SIN1 * @sin(h) +
        CS_COS2 * @cos(2.0 * h) + CS_SIN2 * @sin(2.0 * h) +
        CS_COS3 * @cos(3.0 * h) + CS_SIN3 * @sin(3.0 * h) +
        CS_COS4 * @cos(4.0 * h) + CS_SIN4 * @sin(4.0 * h);
    return expF64(log_s);
}

fn helmLChromaScale(l: f64): f64 {
    const dl = l - 0.5;
    return expF64(clamp(-30.0, LC1 * dl + LC2 * dl * dl, 30.0));
}

fn helmHlcScale(h: f64, l: f64): f64 {
    const hf = HLC_COS1 * @cos(h) + HLC_SIN1 * @sin(h) +
        HLC_COS2 * @cos(2.0 * h) + HLC_SIN2 * @sin(2.0 * h);
    return expF64(clamp(-30.0, (l - 0.5) * hf, 30.0));
}

fn helmHueLightnessScale(h: f64): f64 {
    const log_s = HL_COS1 * @cos(h) + HL_SIN1 * @sin(h) +
        HL_COS2 * @cos(2.0 * h) + HL_SIN2 * @sin(2.0 * h);
    return expF64(log_s);
}

fn helmChromaPowerH(h: f64): f64 {
    return 1.0 + CP_COS1 * @cos(h) + CP_SIN1 * @sin(h) +
        CP_COS2 * @cos(2.0 * h) + CP_SIN2 * @sin(2.0 * h);
}

fn helmLCorrectFwd(l: f64, h: f64): f64 {
    const t = l * (1.0 - l);
    let res = l + L_CORR_P1 * t + L_CORR_P2 * t * (0.5 - l) + L_CORR_P3 * t * t;
    res += t * (LH_COS1 * @cos(h) + LH_SIN1 * @sin(h));
    return res;
}

fn helmLCorrectInv(l1: f64, h: f64): f64 {
    const lh = LH_COS1 * @cos(h) + LH_SIN1 * @sin(h);
    let l = l1;
    let i: usize = 0;
    while (i < 15) : (i += 1) {
        const t = l * (1.0 - l);
        const dt = 1.0 - 2.0 * l;
        const f = l + (L_CORR_P1 + lh) * t + L_CORR_P2 * t * (0.5 - l) + L_CORR_P3 * t * t - l1;
        let dfdl = 1.0 + (L_CORR_P1 + lh) * dt + L_CORR_P2 * (dt * (0.5 - l) - t) + L_CORR_P3 * 2.0 * t * dt;
        if (@abs(dfdl) < 1e-10) dfdl = 1.0;
        l -= f / dfdl;
    }
    return l;
}

fn helmDarkLFwd(l: f64, h: f64): f64 {
    const coeff = LP_DARK + LP_DARK_HCOS * @cos(h) + LP_DARK_HSIN * @sin(h);
    const oml = if (l < 1.0) 1.0 - l else 0.0;
    const g = coeff * l * oml * oml;
    return l * expF64(clamp(-30.0, g, 30.0));
}

fn helmDarkLInv(ln: f64, h: f64): f64 {
    const coeff = LP_DARK + LP_DARK_HCOS * @cos(h) + LP_DARK_HSIN * @sin(h);
    let l = ln;
    let i: usize = 0;
    while (i < 12) : (i += 1) {
        const oml = if (l < 1.0) 1.0 - l else 0.0;
        const g = coeff * l * oml * oml;
        const eg = expF64(clamp(-30.0, g, 30.0));
        const f = l * eg - ln;
        const gp = coeff * oml * (1.0 - 3.0 * l);
        let fp = eg * (1.0 + l * gp);
        if (@abs(fp) < 1e-10) fp = 1.0;
        l -= f / fp;
    }
    return l;
}

pub fn xyzD65ToHelmlab(xyz: Vec3): Vec3 {
    const adapted = multiplyV3M3x3(xyz, HELM_CAT_TO);
    const lms = multiplyV3M3x3(adapted, HELM_M1);
    const c_vec: Vec3 = [
        spow(lms[0], HELM_GAMMA[0]),
        spow(lms[1], HELM_GAMMA[1]),
        spow(lms[2], HELM_GAMMA[2]),
    ];
    const lab_raw = multiplyV3M3x3(c_vec, HELM_M2);
    let l = lab_raw[0];
    let a = lab_raw[1];
    let b = lab_raw[2];

    let h = atan2F64(b, a);
    let c = @sqrt(a * a + b * b);
    const h_new = h + helmHueDelta(h);
    a = c * @cos(h_new);
    b = c * @sin(h_new);

    const cr = @sqrt(a * a + b * b);
    const hk_boost = HK_WEIGHT * powF64(cr, clamp(0.01, HK_POWER, 10.0));
    const hr = atan2F64(b, a);
    const factor = 1.0 + HK_HUE_MOD * @cos(hr) + HK_SIN1 * @sin(hr) + HK_COS2 * @cos(2.0 * hr) + HK_SIN2 * @sin(2.0 * hr);
    l += hk_boost * factor;

    h = atan2F64(b, a);
    l = helmLCorrectFwd(l, h);

    h = atan2F64(b, a);
    l = helmDarkLFwd(l, h);

    h = atan2F64(b, a);
    const cs = helmChromaScaleH(h);
    a *= cs;
    b *= cs;

    h = atan2F64(b, a);
    c = @sqrt(a * a + b * b);
    const p = helmChromaPowerH(h);
    const cn = if (c > 0.0) powF64(c, p) else 0.0;
    a = cn * @cos(h);
    b = cn * @sin(h);

    const t_scale = helmLChromaScale(l);
    a *= t_scale;
    b *= t_scale;

    h = atan2F64(b, a);
    const hlc_s = helmHlcScale(h, l);
    a *= hlc_s;
    b *= hlc_s;

    h = atan2F64(b, a);
    l *= helmHueLightnessScale(h);

    const rot_cos = @cos(HELM_PHI);
    const rot_sin = @sin(HELM_PHI);
    return vec3(l, a * rot_cos - b * rot_sin, a * rot_sin + b * rot_cos);
}

pub fn helmlabToXyzD65(lab: Vec3): Vec3 {
    let l = skipNone(lab[0]);
    const a_in = skipNone(lab[1]);
    const b_in = skipNone(lab[2]);

    const rot_cos = @cos(HELM_PHI);
    const rot_sin = @sin(HELM_PHI);
    let a = a_in * rot_cos + b_in * rot_sin;
    let b = -a_in * rot_sin + b_in * rot_cos;

    let h = atan2F64(b, a);
    l /= helmHueLightnessScale(h);

    h = atan2F64(b, a);
    const hlc_s = helmHlcScale(h, l);
    a /= hlc_s;
    b /= hlc_s;

    const t_scale = helmLChromaScale(l);
    a /= t_scale;
    b /= t_scale;

    h = atan2F64(b, a);
    let c = @sqrt(a * a + b * b);
    const p = helmChromaPowerH(h);
    const co = if (c > 0.0) powF64(c, 1.0 / p) else 0.0;
    a = co * @cos(h);
    b = co * @sin(h);

    h = atan2F64(b, a);
    const cs = helmChromaScaleH(h);
    a /= cs;
    b /= cs;

    h = atan2F64(b, a);
    l = helmDarkLInv(l, h);

    h = atan2F64(b, a);
    l = helmLCorrectInv(l, h);

    const cr = @sqrt(a * a + b * b);
    const hk_boost = HK_WEIGHT * powF64(cr, clamp(0.01, HK_POWER, 10.0));
    const hr = atan2F64(b, a);
    const factor = 1.0 + HK_HUE_MOD * @cos(hr) + HK_SIN1 * @sin(hr) + HK_COS2 * @cos(2.0 * hr) + HK_SIN2 * @sin(2.0 * hr);
    l -= hk_boost * factor;

    const h_out = atan2F64(b, a);
    c = @sqrt(a * a + b * b);
    let h_raw = h_out;
    let i: usize = 0;
    while (i < 8) : (i += 1) {
        const f = h_raw + helmHueDelta(h_raw) - h_out;
        let fp = 1.0 + helmHueDeltaDeriv(h_raw);
        if (@abs(fp) < 1e-10) fp = 1.0;
        h_raw -= f / fp;
    }
    a = c * @cos(h_raw);
    b = c * @sin(h_raw);

    const lc = multiplyV3M3x3(vec3(l, a, b), HELM_M2_INV);
    const lms: Vec3 = [
        spow(lc[0], HELM_INV_GAMMA[0]),
        spow(lc[1], HELM_INV_GAMMA[1]),
        spow(lc[2], HELM_INV_GAMMA[2]),
    ];
    const xyz = multiplyV3M3x3(lms, HELM_M1_INV);
    return multiplyV3M3x3(xyz, HELM_CAT_FROM);
}

// ---------------------------------------------------------------------------
// 4. HelmGen & HelmGenLCh (v0.11.1 generation-optimized color space)
// ---------------------------------------------------------------------------

const HG_ALPHA: f64 = 0.021;
const HG_CP: f64 = 0.978;
const HG_ENR_AMP: f64 = 0.058;
const HG_ENR_CENTER: f64 = 264.5 * DEG_TO_RAD;
const HG_ENR_SIGMA: f64 = 0.7;
const HG_ENR_LLO: f64 = 0.37;
const HG_ENR_LHI: f64 = 1.0;

const HG_M1: Mat3 = [
    [8.1548321559412884e-01, 3.6033406153856506e-01, -1.2434135574228214e-01],
    [3.3010083527450780e-02, 9.2928650570661686e-01, 3.6121927165754429e-02],
    [4.8188273564568611e-02, 2.6428415753384238e-01, 6.3349717841955344e-01],
];

const HG_M1_INV: Mat3 = [
    [1.2325947975032656e+00, -5.5575902392875232e-01, 2.7362015347715829e-01],
    [-4.0801327874216024e-02, 1.1122288637386530e+00, -7.1427535864437813e-02],
    [-7.6738259283377658e-02, -4.2172784577108585e-01, 1.5875238558143416e+00],
];

const HG_M2: Mat3 = [
    [0.21193779684470104, 0.7992121834263127, -0.00410075161564345],
    [2.4672018828033475, -2.9877348024830788, 0.520532919679731],
    [-0.11390787868068575, 1.3932982808117473, -1.279390402131062],
];

const HG_M2_INV: Mat3 = [
    [0.9930001151336143, 0.32599327253052285, 0.12945085631713921],
    [0.9930001151336139, -0.08708353111074627, -0.03861361743004929],
    [0.9930001151336136, -0.12386097008215022, -0.8351991365871061],
];

const HG_PW_IN: [21]f64 = [
    0.0, 0.05, 0.1, 0.15, 0.2, 0.25, 0.3, 0.35, 0.4, 0.45,
    0.5, 0.55, 0.6, 0.65, 0.7, 0.75, 0.8, 0.85, 0.9, 0.95, 1.0,
];

const HG_PW_OUT: [21]f64 = [
    0.0, 0.009494013522189627, 0.02564569838030986, 0.055259661658689105,
    0.10574901531227408, 0.16055853320726027, 0.21405964892993756, 0.26786230508811226,
    0.3220435246104499, 0.3739052098520243, 0.43020997780918835, 0.4835465162128873,
    0.5399824670411353, 0.5956710081330342, 0.6542161666450478, 0.7115380216519989,
    0.7702762412711669, 0.8293313467712837, 0.889406386197059, 0.9462829573474728, 1.0,
];

fn hgDepcubicFwd(x: f64): f64 {
    const s = @sqrt(HG_ALPHA / 3.0);
    const s3 = s * s * s;
    const t = x / (2.0 * s3);
    let y = 2.0 * s * sinhF64(asinhF64(t) / 3.0);
    const f = y * y * y + HG_ALPHA * y - x;
    const fp = 3.0 * y * y + HG_ALPHA;
    const fpp = 6.0 * y;
    const denom = 2.0 * fp * fp - f * fpp;
    if (@abs(denom) > 1e-30) {
        y -= (2.0 * f * fp) / denom;
    }
    return y;
}

fn hgDepcubicInv(y: f64): f64 {
    return y * y * y + HG_ALPHA * y;
}

fn hgEnrichGate(l: f64): f64 {
    const t = max2(0.0, min2(1.0, (l - HG_ENR_LLO) / (HG_ENR_LHI - HG_ENR_LLO)));
    const st = @sin(PI * t);
    return st * st;
}

fn hgEnrichFwd(l: f64, a: f64, b: f64): Vec2 {
    const c = @sqrt(a * a + b * b);
    if (c < 1e-12) return vec2(a, b);
    const gate = hgEnrichGate(l);
    if (gate < 1e-12) return vec2(a, b);
    const h = atan2F64(b, a);
    let dh = h - HG_ENR_CENTER;
    dh -= @round(dh / TAU) * TAU;
    const gauss = expF64(-0.5 * (dh / HG_ENR_SIGMA) * (dh / HG_ENR_SIGMA));
    const h_new = h + HG_ENR_AMP * gate * gauss;
    return vec2(c * @cos(h_new), c * @sin(h_new));
}

fn hgEnrichInv(l: f64, a: f64, b: f64): Vec2 {
    const c = @sqrt(a * a + b * b);
    if (c < 1e-12) return vec2(a, b);
    const gate = hgEnrichGate(l);
    if (gate < 1e-12) return vec2(a, b);
    const h_target = atan2F64(b, a);
    const sig2 = HG_ENR_SIGMA * HG_ENR_SIGMA;
    const ag = HG_ENR_AMP * gate;
    let h = h_target;
    let i: usize = 0;
    while (i < 8) : (i += 1) {
        let dh = h - HG_ENR_CENTER;
        dh -= @round(dh / TAU) * TAU;
        const gauss = expF64(-0.5 * dh * dh / sig2);
        const big_f = h + ag * gauss - h_target;
        const fp = 1.0 + ag * gauss * (-dh / sig2);
        const fpp = ag * gauss * (-1.0 / sig2 + (dh * dh) / (sig2 * sig2));
        const den = 2.0 * fp * fp - big_f * fpp;
        if (@abs(den) > 1e-30) {
            h -= (2.0 * big_f * fp) / den;
        }
    }
    return vec2(c * @cos(h), c * @sin(h));
}

fn hgPwLForward(l: f64): f64 {
    if (l <= 0.0 || l >= 1.0) return l;
    let lo: usize = 0;
    let hi: usize = 20;
    while (hi - lo > 1) {
        const mid = (lo + hi) / 2;
        if (HG_PW_IN[mid] <= l) lo = mid else hi = mid;
    }
    const t = (l - HG_PW_IN[lo]) / (HG_PW_IN[hi] - HG_PW_IN[lo]);
    return HG_PW_OUT[lo] + t * (HG_PW_OUT[hi] - HG_PW_OUT[lo]);
}

fn hgPwLInverse(l: f64): f64 {
    if (l <= HG_PW_OUT[0] || l >= HG_PW_OUT[20]) return l;
    let lo: usize = 0;
    let hi: usize = 20;
    while (hi - lo > 1) {
        const mid = (lo + hi) / 2;
        if (HG_PW_OUT[mid] <= l) lo = mid else hi = mid;
    }
    const t = (l - HG_PW_OUT[lo]) / (HG_PW_OUT[hi] - HG_PW_OUT[lo]);
    return HG_PW_IN[lo] + t * (HG_PW_IN[hi] - HG_PW_IN[lo]);
}

fn hgSmoothNeutralBlend(v: Vec3): Vec3 {
    const mean = (v[0] + v[1] + v[2]) / 3.0;
    const mx = max3(v[0], v[1], v[2]);
    const mn = min3(v[0], v[1], v[2]);
    const spread = (mx - mn) / max2(@abs(mean), 1e-30);
    const ratio = spread / 1e-5;
    const w = expF64(-(ratio * ratio));
    return vec3(v[0] + w * (mean - v[0]), v[1] + w * (mean - v[1]), v[2] + w * (mean - v[2]));
}

pub fn xyzD65ToHelmGen(xyz: Vec3): Vec3 {
    const lms = multiplyV3M3x3(xyz, HG_M1);
    const dc: Vec3 = [
        hgDepcubicFwd(max2(lms[0], 0.0)),
        hgDepcubicFwd(max2(lms[1], 0.0)),
        hgDepcubicFwd(max2(lms[2], 0.0)),
    ];
    const blended = hgSmoothNeutralBlend(dc);
    const lab = multiplyV3M3x3(blended, HG_M2);
    let l = lab[0];
    let a = lab[1];
    let b = lab[2];

    const c = @sqrt(a * a + b * b);
    if (c > 1e-12) {
        const s = powF64(c, HG_CP) / c;
        a *= s;
        b *= s;
    }

    l = hgPwLForward(l);
    const ab = hgEnrichFwd(l, a, b);
    return vec3(l, ab[0], ab[1]);
}

pub fn helmGenToXyzD65(lab: Vec3): Vec3 {
    let l = skipNone(lab[0]);
    const ab = hgEnrichInv(l, skipNone(lab[1]), skipNone(lab[2]));
    let a = ab[0];
    let b = ab[1];

    l = hgPwLInverse(l);

    const c = @sqrt(a * a + b * b);
    if (c > 1e-12) {
        const s = powF64(c, 1.0 / HG_CP) / c;
        a *= s;
        b *= s;
    }

    const lc = multiplyV3M3x3(vec3(l, a, b), HG_M2_INV);
    const blended = hgSmoothNeutralBlend(lc);
    const lms: Vec3 = [hgDepcubicInv(blended[0]), hgDepcubicInv(blended[1]), hgDepcubicInv(blended[2])];
    return multiplyV3M3x3(lms, HG_M1_INV);
}

/// HelmGen <-> HelmGenLCh (epsilon = 1.2 / 100000 = 1.2e-5).
pub fn helmGenToHelmGenLch(lab: Vec3): Vec3 {
    return rectToPolar(lab, 1.2e-5);
}

pub fn helmGenLchToHelmGen(lch: Vec3): Vec3 {
    return polarToRect(lch);
}
