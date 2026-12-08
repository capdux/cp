// Color.js Color Difference (Delta E) Metrics and Coordinate Distances
// Pure CP port of src/deltaE.js, src/distance.js, src/deltas.js, and all 9 src/deltaE/*.js metrics:
// deltaE76, deltaE2000, deltaECMC, deltaEOK, deltaEOK2, deltaEITP, deltaEJz, deltaEHCT, deltaEHelmlab

import { eqIgnoreCase } from "cap:ascii";
import {
    PI,
    DEG_TO_RAD,
    RAD_TO_DEG,
    Vec3,
    atan2F64,
    pow4,
    pow7,
    powF64,
    expF64,
    lnF64,
    max2,
    isNone,
    skipNone,
    distVec3,
    vec3,
} from "./math_util.cp";
import { SpaceId } from "./spaces_core.cp";
import { convertCoords } from "./convert.cp";
import { labToLch } from "./spaces_perceptual.cp";
import { hctViewingConditions, xyzD65ToHct, hctToXyzD65 } from "./spaces_cam.cp";

/// All 9 Delta E color-difference metrics supported by Color.js 0.7.1.
pub enum DeltaEMethod {
    DeltaE76,
    DeltaE2000,
    DeltaECMC,
    DeltaEOK,
    DeltaEOK2,
    DeltaEITP,
    DeltaEJz,
    DeltaEHCT,
    DeltaEHelmlab,
}

/// Parse a Delta E method name (case-insensitive, e.g. `"2000"`, `"76"`, `"CMC"`, `"OK"`, `"OK2"`, `"ITP"`, `"Jz"`, `"HCT"`, `"Helmlab"`).
pub fn parseDeltaEMethod(name: []const u8): DeltaEMethod? {
    if (eqIgnoreCase(name, "76") || eqIgnoreCase(name, "deltaE76")) return .DeltaE76;
    if (eqIgnoreCase(name, "2000") || eqIgnoreCase(name, "deltaE2000")) return .DeltaE2000;
    if (eqIgnoreCase(name, "CMC") || eqIgnoreCase(name, "deltaECMC")) return .DeltaECMC;
    if (eqIgnoreCase(name, "OK") || eqIgnoreCase(name, "deltaEOK")) return .DeltaEOK;
    if (eqIgnoreCase(name, "OK2") || eqIgnoreCase(name, "deltaEOK2")) return .DeltaEOK2;
    if (eqIgnoreCase(name, "ITP") || eqIgnoreCase(name, "deltaEITP")) return .DeltaEITP;
    if (eqIgnoreCase(name, "Jz") || eqIgnoreCase(name, "deltaEJz")) return .DeltaEJz;
    if (eqIgnoreCase(name, "HCT") || eqIgnoreCase(name, "deltaEHCT")) return .DeltaEHCT;
    if (eqIgnoreCase(name, "Helmlab") || eqIgnoreCase(name, "deltaEHelmlab")) return .DeltaEHelmlab;
    return null;
}

/// Euclidean coordinate distance between two colors in `space`.
pub fn distanceCoords(c1: Vec3, s1: SpaceId, c2: Vec3, s2: SpaceId, space: SpaceId): f64 {
    const a = convertCoords(c1, s1, space);
    const b = convertCoords(c2, s2, space);
    return distVec3(a, b);
}

/// Per-coordinate deltas `(c1 - c2)` in `space`.
pub fn deltasCoords(c1: Vec3, s1: SpaceId, c2: Vec3, s2: SpaceId, space: SpaceId): Vec3 {
    const a = convertCoords(c1, s1, space);
    const b = convertCoords(c2, s2, space);
    return vec3(skipNone(a[0]) - skipNone(b[0]), skipNone(a[1]) - skipNone(b[1]), skipNone(a[2]) - skipNone(b[2]));
}

// ---------------------------------------------------------------------------
// 1. Delta E 1976 (Euclidean distance in CIE Lab)
// ---------------------------------------------------------------------------

pub fn deltaE76Coords(c1: Vec3, s1: SpaceId, c2: Vec3, s2: SpaceId): f64 {
    return distanceCoords(c1, s1, c2, s2, .Lab);
}

// ---------------------------------------------------------------------------
// 2. Delta E 2000 (CIEDE2000 with configurable kL, kC, kH)
// ---------------------------------------------------------------------------

const DE2000_G_FACTOR: f64 = 6103515625.0; // 25^7

pub struct DeltaE2000Options {
    k_l: f64 = 1.0;
    k_c: f64 = 1.0;
    k_h: f64 = 1.0;
}

pub fn deltaE2000CoordsOpts(c1: Vec3, s1: SpaceId, c2: Vec3, s2: SpaceId, opts: DeltaE2000Options): f64 {
    const lab1 = convertCoords(c1, s1, .Lab);
    const lab2 = convertCoords(c2, s2, .Lab);

    const l1 = skipNone(lab1[0]);
    const a1 = skipNone(lab1[1]);
    const b1 = skipNone(lab1[2]);
    const l2 = skipNone(lab2[0]);
    const a2 = skipNone(lab2[1]);
    const b2 = skipNone(lab2[2]);

    let ch1 = labToLch(lab1)[1];
    let ch2 = labToLch(lab2)[1];
    if (ch1 < 0.0) ch1 = 0.0;
    if (ch2 < 0.0) ch2 = 0.0;

    const c_bar = (ch1 + ch2) * 0.5;
    const c7 = pow7(c_bar);
    const g = 0.5 * (1.0 - @sqrt(c7 / (c7 + DE2000_G_FACTOR)));

    const a_dash1 = (1.0 + g) * a1;
    const a_dash2 = (1.0 + g) * a2;

    const c_dash1 = @sqrt(a_dash1 * a_dash1 + b1 * b1);
    const c_dash2 = @sqrt(a_dash2 * a_dash2 + b2 * b2);

    let h1 = if (a_dash1 == 0.0 && b1 == 0.0) 0.0 else atan2F64(b1, a_dash1);
    let h2 = if (a_dash2 == 0.0 && b2 == 0.0) 0.0 else atan2F64(b2, a_dash2);
    if (h1 < 0.0) h1 += 2.0 * PI;
    if (h2 < 0.0) h2 += 2.0 * PI;
    h1 *= RAD_TO_DEG;
    h2 *= RAD_TO_DEG;

    const dl = l2 - l1;
    const dc = c_dash2 - c_dash1;

    const hdiff = h2 - h1;
    const hsum = h1 + h2;
    const habs = @abs(hdiff);
    let dh: f64 = 0.0;
    if (c_dash1 * c_dash2 == 0.0) {
        dh = 0.0;
    } else if (habs <= 180.0) {
        dh = hdiff;
    } else if (hdiff > 180.0) {
        dh = hdiff - 360.0;
    } else {
        dh = hdiff + 360.0;
    }

    const d_big_h = 2.0 * @sqrt(c_dash2 * c_dash1) * @sin((dh * DEG_TO_RAD) * 0.5);

    const l_dash = (l1 + l2) * 0.5;
    const c_dash = (c_dash1 + c_dash2) * 0.5;
    const c_dash7 = pow7(c_dash);

    let h_dash: f64 = 0.0;
    if (c_dash1 * c_dash2 == 0.0) {
        h_dash = hsum;
    } else if (habs <= 180.0) {
        h_dash = hsum * 0.5;
    } else if (hsum < 360.0) {
        h_dash = (hsum + 360.0) * 0.5;
    } else {
        h_dash = (hsum - 360.0) * 0.5;
    }

    const lsq = (l_dash - 50.0) * (l_dash - 50.0);
    const sl = 1.0 + (0.015 * lsq) / @sqrt(20.0 + lsq);
    const sc = 1.0 + 0.045 * c_dash;

    let t: f64 = 1.0;
    t -= 0.17 * @cos((h_dash - 30.0) * DEG_TO_RAD);
    t += 0.24 * @cos(2.0 * h_dash * DEG_TO_RAD);
    t += 0.32 * @cos((3.0 * h_dash + 6.0) * DEG_TO_RAD);
    t -= 0.20 * @cos((4.0 * h_dash - 63.0) * DEG_TO_RAD);

    const sh = 1.0 + 0.015 * c_dash * t;

    const theta_ratio = (h_dash - 275.0) / 25.0;
    const d_theta = 30.0 * expF64(-(theta_ratio * theta_ratio));
    const rc = 2.0 * @sqrt(c_dash7 / (c_dash7 + DE2000_G_FACTOR));
    const rt = -@sin(2.0 * d_theta * DEG_TO_RAD) * rc;

    const term_l = dl / (opts.k_l * sl);
    const term_c = dc / (opts.k_c * sc);
    const term_h = d_big_h / (opts.k_h * sh);
    const de2 = term_l * term_l + term_c * term_c + term_h * term_h + rt * term_c * term_h;
    return @sqrt(max2(de2, 0.0));
}

pub fn deltaE2000Coords(c1: Vec3, s1: SpaceId, c2: Vec3, s2: SpaceId): f64 {
    return deltaE2000CoordsOpts(c1, s1, c2, s2, DeltaE2000Options{});
}

// ---------------------------------------------------------------------------
// 3. Delta E CMC (l:c, default 2:1)
// ---------------------------------------------------------------------------

pub struct DeltaECMCOptions {
    l: f64 = 2.0;
    c: f64 = 1.0;
}

pub fn deltaECMCCoordsOpts(c1: Vec3, s1: SpaceId, c2: Vec3, s2: SpaceId, opts: DeltaECMCOptions): f64 {
    const lab1 = convertCoords(c1, s1, .Lab);
    const lab2 = convertCoords(c2, s2, .Lab);
    const lch1 = labToLch(lab1);
    const lch2 = labToLch(lab2);

    const l1 = skipNone(lab1[0]);
    const a1 = skipNone(lab1[1]);
    const b1 = skipNone(lab1[2]);
    const l2 = skipNone(lab2[0]);
    const a2 = skipNone(lab2[1]);
    const b2 = skipNone(lab2[2]);

    let ch1 = lch1[1];
    let ch2 = lch2[1];
    let h1 = if (isNone(lch1[2])) 0.0 else lch1[2];
    if (ch1 < 0.0) ch1 = 0.0;
    if (ch2 < 0.0) ch2 = 0.0;

    const dl = l1 - l2;
    const dc = ch1 - ch2;
    const da = a1 - a2;
    const db = b1 - b2;
    const h2 = da * da + db * db - dc * dc;

    const sl = if (l1 >= 16.0) (0.040975 * l1) / (1.0 + 0.01765 * l1) else 0.511;
    const sc = (0.0638 * ch1) / (1.0 + 0.0131 * ch1) + 0.638;

    const t = if (h1 >= 164.0 && h1 <= 345.0)
        0.56 + @abs(0.2 * @cos((h1 + 168.0) * DEG_TO_RAD))
    else
        0.36 + @abs(0.4 * @cos((h1 + 35.0) * DEG_TO_RAD));

    const c4 = pow4(ch1);
    const f = @sqrt(c4 / (c4 + 1900.0));
    const sh = sc * (f * t + 1.0 - f);

    const term_l = dl / (opts.l * sl);
    const term_c = dc / (opts.c * sc);
    const de2 = term_l * term_l + term_c * term_c + h2 / (sh * sh);
    return @sqrt(max2(de2, 0.0));
}

pub fn deltaECMCCoords(c1: Vec3, s1: SpaceId, c2: Vec3, s2: SpaceId): f64 {
    return deltaECMCCoordsOpts(c1, s1, c2, s2, DeltaECMCOptions{});
}

// ---------------------------------------------------------------------------
// 4. Delta E OK & Delta E OK2
// ---------------------------------------------------------------------------

pub fn deltaEOKCoords(c1: Vec3, s1: SpaceId, c2: Vec3, s2: SpaceId): f64 {
    const ok1 = convertCoords(c1, s1, .Oklab);
    const ok2 = convertCoords(c2, s2, .Oklab);
    return distVec3(ok1, ok2);
}

pub fn deltaEOK2Coords(c1: Vec3, s1: SpaceId, c2: Vec3, s2: SpaceId): f64 {
    const ok1 = convertCoords(c1, s1, .Oklab);
    const ok2 = convertCoords(c2, s2, .Oklab);
    const dl = skipNone(ok1[0]) - skipNone(ok2[0]);
    const da = 2.0 * (skipNone(ok1[1]) - skipNone(ok2[1]));
    const db = 2.0 * (skipNone(ok1[2]) - skipNone(ok2[2]));
    return @sqrt(dl * dl + da * da + db * db);
}

// ---------------------------------------------------------------------------
// 5. Delta E ITP (ITU-R BT.2124-0 in ICtCp)
// ---------------------------------------------------------------------------

pub fn deltaEITPCoords(c1: Vec3, s1: SpaceId, c2: Vec3, s2: SpaceId): f64 {
    const p1 = convertCoords(c1, s1, .Ictcp);
    const p2 = convertCoords(c2, s2, .Ictcp);
    const di = skipNone(p1[0]) - skipNone(p2[0]);
    const dt = skipNone(p1[1]) - skipNone(p2[1]);
    const dp = skipNone(p1[2]) - skipNone(p2[2]);
    return 720.0 * @sqrt(di * di + 0.25 * dt * dt + dp * dp);
}

// ---------------------------------------------------------------------------
// 6. Delta E Jz (JzCzHz)
// ---------------------------------------------------------------------------

pub fn deltaEJzCoords(c1: Vec3, s1: SpaceId, c2: Vec3, s2: SpaceId): f64 {
    const p1 = convertCoords(c1, s1, .Jzczhz);
    const p2 = convertCoords(c2, s2, .Jzczhz);
    const dj = skipNone(p1[0]) - skipNone(p2[0]);
    const dc = skipNone(p1[1]) - skipNone(p2[1]);

    let h1 = p1[2];
    let h2 = p2[2];
    if (isNone(h1) && isNone(h2)) {
        h1 = 0.0;
        h2 = 0.0;
    } else if (isNone(h1)) {
        h1 = h2;
    } else if (isNone(h2)) {
        h2 = h1;
    }

    const dh = h1 - h2;
    const d_big_h = 2.0 * @sqrt(max2(skipNone(p1[1]) * skipNone(p2[1]), 0.0)) * @sin((dh * 0.5) * DEG_TO_RAD);
    return @sqrt(dj * dj + dc * dc + d_big_h * d_big_h);
}

// ---------------------------------------------------------------------------
// 7. Delta E HCT (CAM16 UCS ab + HCT Tone)
// ---------------------------------------------------------------------------

const HCT_UCS_C2: f64 = 0.0228;

fn hctConvertUcsAb(coords_in: Vec3): Vec3 {
    let coords = coords_in;
    if (skipNone(coords[1]) < 0.0) {
        coords = xyzD65ToHct(hctToXyzD65(coords));
    }
    const env = hctViewingConditions();
    const m = lnF64(max2(1.0 + HCT_UCS_C2 * skipNone(coords[1]) * env.fl_root, 1.0)) / HCT_UCS_C2;
    const hrad = skipNone(coords[0]) * DEG_TO_RAD;
    return vec3(skipNone(coords[2]), m * @cos(hrad), m * @sin(hrad));
}

pub fn deltaEHCTCoords(c1: Vec3, s1: SpaceId, c2: Vec3, s2: SpaceId): f64 {
    const h1 = hctConvertUcsAb(convertCoords(c1, s1, .Hct));
    const h2 = hctConvertUcsAb(convertCoords(c2, s2, .Hct));
    return distVec3(h1, h2);
}

// ---------------------------------------------------------------------------
// 8. Delta E Helmlab (MetricSpace v21 weighted Minkowski + compression)
// ---------------------------------------------------------------------------

const HELM_DE_SL: f64 = -0.9155125151657894;
const HELM_DE_SC: f64 = 2.9268353744941558;
const HELM_DE_WC: f64 = 3.966003089807536;
const HELM_DE_P: f64 = 1.9737081170404969;
const HELM_DE_COMPRESS: f64 = 52.473130649294724;
const HELM_DE_Q: f64 = 0.47897301074925214;

pub fn deltaEHelmlabCoords(c1: Vec3, s1: SpaceId, c2: Vec3, s2: SpaceId): f64 {
    const h1 = convertCoords(c1, s1, .Helmlab);
    const h2 = convertCoords(c2, s2, .Helmlab);

    const l1 = skipNone(h1[0]);
    const a1 = skipNone(h1[1]);
    const b1 = skipNone(h1[2]);
    const l2 = skipNone(h2[0]);
    const a2 = skipNone(h2[1]);
    const b2 = skipNone(h2[2]);

    const dl = l1 - l2;
    const da = a1 - a2;
    const db = b1 - b2;

    const l_avg = (l1 + l2) * 0.5;
    const sl = 1.0 + HELM_DE_SL * (l_avg - 0.5) * (l_avg - 0.5);

    const ch1 = @sqrt(a1 * a1 + b1 * b1);
    const ch2 = @sqrt(a2 * a2 + b2 * b2);
    const c_avg = (ch1 + ch2) * 0.5;
    const sc = 1.0 + HELM_DE_SC * c_avg;

    const raw = powF64((dl * dl) / (sl * sl) + (HELM_DE_WC * (da * da + db * db)) / (sc * sc), HELM_DE_P * 0.5);
    const compressed = raw / (1.0 + HELM_DE_COMPRESS * raw);
    return powF64(compressed, HELM_DE_Q);
}

// ---------------------------------------------------------------------------
// 9. Unified Dispatcher
// ---------------------------------------------------------------------------

pub fn deltaECoords(c1: Vec3, s1: SpaceId, c2: Vec3, s2: SpaceId, method: DeltaEMethod): f64 {
    switch (method) {
        .DeltaE76 => return deltaE76Coords(c1, s1, c2, s2),
        .DeltaE2000 => return deltaE2000Coords(c1, s1, c2, s2),
        .DeltaECMC => return deltaECMCCoords(c1, s1, c2, s2),
        .DeltaEOK => return deltaEOKCoords(c1, s1, c2, s2),
        .DeltaEOK2 => return deltaEOK2Coords(c1, s1, c2, s2),
        .DeltaEITP => return deltaEITPCoords(c1, s1, c2, s2),
        .DeltaEJz => return deltaEJzCoords(c1, s1, c2, s2),
        .DeltaEHCT => return deltaEHCTCoords(c1, s1, c2, s2),
        .DeltaEHelmlab => return deltaEHelmlabCoords(c1, s1, c2, s2),
    }
}
