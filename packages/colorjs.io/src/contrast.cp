// Color.js Relative Luminance and Contrast Algorithms
// Pure CP port of src/luminance.js, src/contrast.js, and all 6 src/contrast/*.js modules:
// WCAG21, APCA (0.0.98G), Lstar, Michelson, Weber, DeltaPhi

import { eqIgnoreCase } from "cap:ascii";
import { SQRT2, Vec3, powF64, max2, skipNone } from "./math_util.cp";
import { SpaceId } from "./spaces_core.cp";
import { convertCoords, toXyzD65, setCoordInSpace } from "./convert.cp";

/// All 6 contrast algorithms supported by Color.js 0.7.1.
pub enum ContrastMethod {
    WCAG21,
    APCA,
    Lstar,
    Michelson,
    Weber,
    DeltaPhi,
}

/// Parse a contrast algorithm name (case-insensitive).
pub fn parseContrastMethod(name: []const u8): ContrastMethod? {
    if (eqIgnoreCase(name, "WCAG21") || eqIgnoreCase(name, "WCAG")) return .WCAG21;
    if (eqIgnoreCase(name, "APCA")) return .APCA;
    if (eqIgnoreCase(name, "Lstar")) return .Lstar;
    if (eqIgnoreCase(name, "Michelson")) return .Michelson;
    if (eqIgnoreCase(name, "Weber")) return .Weber;
    if (eqIgnoreCase(name, "DeltaPhi")) return .DeltaPhi;
    return null;
}

/// Relative luminance (CIE XYZ D65 Y coordinate).
pub fn getLuminanceCoords(coords: Vec3, space: SpaceId): f64 {
    return toXyzD65(coords, space)[1];
}

/// Set relative luminance (CIE XYZ D65 Y coordinate) and convert back to `space`.
pub fn setLuminanceCoords(coords: Vec3, space: SpaceId, lum_y: f64): Vec3 {
    return setCoordInSpace(coords, space, .XyzD65, 1, lum_y);
}

// ---------------------------------------------------------------------------
// 1. WCAG 2.1 Relative Luminance Contrast Ratio (1.0 .. 21.0)
// ---------------------------------------------------------------------------

pub fn contrastWCAG21Coords(c1: Vec3, s1: SpaceId, c2: Vec3, s2: SpaceId): f64 {
    let y1 = max2(getLuminanceCoords(c1, s1), 0.0);
    let y2 = max2(getLuminanceCoords(c2, s2), 0.0);
    if (y2 > y1) {
        const tmp = y1;
        y1 = y2;
        y2 = tmp;
    }
    return (y1 + 0.05) / (y2 + 0.05);
}

/// WCAG 2.1 AA compliance check (4.5:1 normal text, 3.0:1 large text).
pub fn meetsWcagAA(ratio: f64, large_text: bool): bool {
    const thresh: f64 = if (large_text) 3.0 else 4.5;
    return ratio >= thresh;
}

/// WCAG 2.1 AAA compliance check (7.0:1 normal text, 4.5:1 large text).
pub fn meetsWcagAAA(ratio: f64, large_text: bool): bool {
    const thresh: f64 = if (large_text) 4.5 else 7.0;
    return ratio >= thresh;
}

// ---------------------------------------------------------------------------
// 2. APCA 0.0.98G (Accessible Perceptual Contrast Algorithm, signed Lc)
// ---------------------------------------------------------------------------

const APCA_NORM_BG: f64 = 0.56;
const APCA_NORM_TXT: f64 = 0.57;
const APCA_REV_TXT: f64 = 0.62;
const APCA_REV_BG: f64 = 0.65;
const APCA_BLK_THRS: f64 = 0.022;
const APCA_BLK_CLMP: f64 = 1.414;
const APCA_LO_CLIP: f64 = 0.1;
const APCA_DELTA_Y_MIN: f64 = 0.0005;
const APCA_SCALE_BOW: f64 = 1.14;
const APCA_LO_BOW_OFFSET: f64 = 0.027;
const APCA_SCALE_WOB: f64 = 1.14;

fn apcaFclamp(y: f64): f64 {
    if (y >= APCA_BLK_THRS) return y;
    return y + powF64(APCA_BLK_THRS - y, APCA_BLK_CLMP);
}

fn apcaLinearize(val: f64): f64 {
    const sign: f64 = if (val < 0.0) -1.0 else 1.0;
    return sign * powF64(@abs(val), 2.4);
}

fn apcaLuminance(srgb: Vec3): f64 {
    const r = skipNone(srgb[0]);
    const g = skipNone(srgb[1]);
    const b = skipNone(srgb[2]);
    return apcaLinearize(r) * 0.2126729 + apcaLinearize(g) * 0.7151522 + apcaLinearize(b) * 0.072175;
}

/// APCA 0.0.98G contrast: `background` first, `foreground` (text) second.
/// Positive values indicate dark text on light background; negative indicate light on dark.
pub fn contrastAPCACoords(bg: Vec3, bg_s: SpaceId, fg: Vec3, fg_s: SpaceId): f64 {
    const fg_srgb = convertCoords(fg, fg_s, .Srgb);
    const bg_srgb = convertCoords(bg, bg_s, .Srgb);

    const y_txt = apcaFclamp(apcaLuminance(fg_srgb));
    const y_bg = apcaFclamp(apcaLuminance(bg_srgb));
    const bow = y_bg > y_txt;

    let c: f64 = 0.0;
    if (@abs(y_bg - y_txt) < APCA_DELTA_Y_MIN) {
        c = 0.0;
    } else if (bow) {
        const s = powF64(y_bg, APCA_NORM_BG) - powF64(y_txt, APCA_NORM_TXT);
        c = s * APCA_SCALE_BOW;
    } else {
        const s = powF64(y_bg, APCA_REV_BG) - powF64(y_txt, APCA_REV_TXT);
        c = s * APCA_SCALE_WOB;
    }

    let sapc: f64 = 0.0;
    if (@abs(c) < APCA_LO_CLIP) {
        sapc = 0.0;
    } else if (c > 0.0) {
        sapc = c - APCA_LO_BOW_OFFSET;
    } else {
        sapc = c + APCA_LO_BOW_OFFSET;
    }
    return sapc * 100.0;
}

// ---------------------------------------------------------------------------
// 3. Lstar Contrast (CIE Lab L* absolute difference, Material Design)
// ---------------------------------------------------------------------------

pub fn contrastLstarCoords(c1: Vec3, s1: SpaceId, c2: Vec3, s2: SpaceId): f64 {
    const l1 = skipNone(convertCoords(c1, s1, .Lab)[0]);
    const l2 = skipNone(convertCoords(c2, s2, .Lab)[0]);
    return @abs(l1 - l2);
}

// ---------------------------------------------------------------------------
// 4. Michelson Luminance Contrast (0.0 .. 1.0)
// ---------------------------------------------------------------------------

pub fn contrastMichelsonCoords(c1: Vec3, s1: SpaceId, c2: Vec3, s2: SpaceId): f64 {
    let y1 = max2(getLuminanceCoords(c1, s1), 0.0);
    let y2 = max2(getLuminanceCoords(c2, s2), 0.0);
    if (y2 > y1) {
        const tmp = y1;
        y1 = y2;
        y2 = tmp;
    }
    const denom = y1 + y2;
    return if (denom == 0.0) 0.0 else (y1 - y2) / denom;
}

// ---------------------------------------------------------------------------
// 5. Weber Luminance Contrast (clamped at 50000 for Y2 == 0)
// ---------------------------------------------------------------------------

const WEBER_MAX: f64 = 50000.0;

pub fn contrastWeberCoords(c1: Vec3, s1: SpaceId, c2: Vec3, s2: SpaceId): f64 {
    let y1 = max2(getLuminanceCoords(c1, s1), 0.0);
    let y2 = max2(getLuminanceCoords(c2, s2), 0.0);
    if (y2 > y1) {
        const tmp = y1;
        y1 = y2;
        y2 = tmp;
    }
    return if (y2 == 0.0) WEBER_MAX else (y1 - y2) / y2;
}

// ---------------------------------------------------------------------------
// 6. Delta Phi Star Perceptual Lightness Contrast (Myndex)
// ---------------------------------------------------------------------------

const PHI: f64 = 1.6180339887498949; // (sqrt(5) + 1) / 2

pub fn contrastDeltaPhiCoords(c1: Vec3, s1: SpaceId, c2: Vec3, s2: SpaceId): f64 {
    const l1 = max2(skipNone(convertCoords(c1, s1, .LabD65)[0]), 0.0);
    const l2 = max2(skipNone(convertCoords(c2, s2, .LabD65)[0]), 0.0);
    const d_phi = @abs(powF64(l1, PHI) - powF64(l2, PHI));
    const c = powF64(d_phi, 1.0 / PHI) * SQRT2 - 40.0;
    return if (c < 7.5) 0.0 else c;
}

// ---------------------------------------------------------------------------
// 7. Unified Dispatcher
// ---------------------------------------------------------------------------

pub fn contrastCoords(bg: Vec3, bg_s: SpaceId, fg: Vec3, fg_s: SpaceId, method: ContrastMethod): f64 {
    switch (method) {
        .WCAG21 => return contrastWCAG21Coords(bg, bg_s, fg, fg_s),
        .APCA => return contrastAPCACoords(bg, bg_s, fg, fg_s),
        .Lstar => return contrastLstarCoords(bg, bg_s, fg, fg_s),
        .Michelson => return contrastMichelsonCoords(bg, bg_s, fg, fg_s),
        .Weber => return contrastWeberCoords(bg, bg_s, fg, fg_s),
        .DeltaPhi => return contrastDeltaPhiCoords(bg, bg_s, fg, fg_s),
    }
}
