// Color.js Unified Color Space Conversion Engine
// Converts between any two of the 54 registered ColorSpaces via XYZ D65 hub,
// with direct shortcuts for shared-base spaces and gamut-relative chroma scaling.

import { Vec3, clamp, isNone, noneCoord, skipNone, vec3 } from "./math_util.cp";
import { adaptBradford } from "./cat.cp";
import { SpaceId, getSpaceInfo } from "./spaces_core.cp";
import {
    xyzD65ToAbsD65,
    absD65ToXyzD65,
    srgbLinearToXyzD65,
    xyzD65ToSrgbLinear,
    srgbLinearToSrgb,
    srgbToSrgbLinear,
    p3LinearToXyzD65,
    xyzD65ToP3Linear,
    p3LinearToP3,
    p3ToP3Linear,
    a98LinearToXyzD65,
    xyzD65ToA98Linear,
    a98ToLinear,
    a98FromLinear,
    proPhotoLinearToXyzD50,
    xyzD50ToProPhotoLinear,
    proPhotoToLinear,
    proPhotoFromLinear,
    rec2020LinearToXyzD65,
    xyzD65ToRec2020Linear,
    rec2020ToLinear,
    rec2020FromLinear,
    rec2020OetfToLinear,
    rec2020OetfFromLinear,
    rec2100PqToLinear,
    rec2100PqFromLinear,
    rec2100HlgToLinear,
    rec2100HlgFromLinear,
    acescgToXyzD65,
    xyzD65ToAcescg,
    acesccToAcescg,
    acescgToAcescc,
    rgbToHsl,
    hslToRgb,
    rgbToHsv,
    hsvToRgb,
    hsvToHwb,
    hwbToHsv,
} from "./spaces_rgb.cp";
import {
    xyzD50ToLab,
    labToXyzD50,
    xyzD65ToLabD65,
    labD65ToXyzD65,
    labToLch,
    lchToLab,
    xyzD65ToLuv,
    luvToXyzD65,
    luvToLchuv,
    lchuvToLuv,
    lchuvToHsluv,
    hsluvToLchuv,
    lchuvToHpluv,
    hpluvToLchuv,
    xyzD65ToOklab,
    oklabToXyzD65,
    oklabToOklch,
    oklchToOklab,
    oklabToOklrab,
    oklrabToOklab,
    oklrabToOklrch,
    oklrchToOklrab,
    okhslToOklab,
    oklabToOkhsl,
    okhsvToOklab,
    oklabToOkhsv,
    absXyzD65ToJzazbz,
    jzazbzToAbsXyzD65,
    jzazbzToJzczhz,
    jzczhzToJzazbz,
    absXyzD65ToIctcp,
    ictcpToAbsXyzD65,
} from "./spaces_perceptual.cp";
import {
    xyzD65ToCam16Jmh,
    cam16JmhToXyzD65,
    xyzD65ToHct,
    hctToXyzD65,
    xyzD65ToHelmlab,
    helmlabToXyzD65,
    xyzD65ToHelmGen,
    helmGenToXyzD65,
    helmGenToHelmGenLch,
    helmGenLchToHelmGen,
} from "./spaces_cam.cp";

/// Convert coordinates from any non-gamut-relative space directly to XYZ D65.
pub fn toXyzD65(coords: Vec3, space: SpaceId): Vec3 {
    switch (space) {
        .XyzD65 => return coords,
        .XyzD50 => return adaptBradford(.D50, .D65, coords),
        .XyzAbsD65 => return absD65ToXyzD65(coords),
        .SrgbLinear => return srgbLinearToXyzD65(coords),
        .Srgb => return srgbLinearToXyzD65(srgbToSrgbLinear(coords)),
        .Hsl => return srgbLinearToXyzD65(srgbToSrgbLinear(hslToRgb(coords))),
        .Hsv => return srgbLinearToXyzD65(srgbToSrgbLinear(hsvToRgb(coords))),
        .Hwb => return srgbLinearToXyzD65(srgbToSrgbLinear(hsvToRgb(hwbToHsv(coords)))),
        .P3Linear => return p3LinearToXyzD65(coords),
        .P3 => return p3LinearToXyzD65(p3ToP3Linear(coords)),
        .HslP3 => return p3LinearToXyzD65(p3ToP3Linear(hslToRgb(coords))),
        .A98RgbLinear => return a98LinearToXyzD65(coords),
        .A98Rgb => return a98LinearToXyzD65(a98ToLinear(coords)),
        .ProPhotoLinear => return adaptBradford(.D50, .D65, proPhotoLinearToXyzD50(coords)),
        .ProPhoto => return adaptBradford(.D50, .D65, proPhotoLinearToXyzD50(proPhotoToLinear(coords))),
        .Rec2020Linear => return rec2020LinearToXyzD65(coords),
        .Rec2020 => return rec2020LinearToXyzD65(rec2020ToLinear(coords)),
        .Rec2020Oetf => return rec2020LinearToXyzD65(rec2020OetfToLinear(coords)),
        .HslRec2020 => return rec2020LinearToXyzD65(rec2020ToLinear(hslToRgb(coords))),
        .Rec2100Linear => return rec2020LinearToXyzD65(coords),
        .Rec2100Pq => return rec2020LinearToXyzD65(rec2100PqToLinear(coords)),
        .Rec2100Hlg => return rec2020LinearToXyzD65(rec2100HlgToLinear(coords)),
        .Acescg => return acescgToXyzD65(coords),
        .Acescc => return acescgToXyzD65(acesccToAcescg(coords)),
        .Lab => return adaptBradford(.D50, .D65, labToXyzD50(coords)),
        .LabD65 => return labD65ToXyzD65(coords),
        .Lch => return adaptBradford(.D50, .D65, labToXyzD50(lchToLab(coords))),
        .LchSrgb => return adaptBradford(.D50, .D65, labToXyzD50(lchToLab(gamutRelativeToBase(coords, .Lch, .Srgb)))),
        .LchP3 => return adaptBradford(.D50, .D65, labToXyzD50(lchToLab(gamutRelativeToBase(coords, .Lch, .P3)))),
        .LchRec2020 => return adaptBradford(.D50, .D65, labToXyzD50(lchToLab(gamutRelativeToBase(coords, .Lch, .Rec2020)))),
        .Oklab => return oklabToXyzD65(coords),
        .Oklch => return oklabToXyzD65(oklchToOklab(coords)),
        .OklchSrgb => return oklabToXyzD65(oklchToOklab(gamutRelativeToBase(coords, .Oklch, .Srgb))),
        .OklchP3 => return oklabToXyzD65(oklchToOklab(gamutRelativeToBase(coords, .Oklch, .P3))),
        .OklchRec2020 => return oklabToXyzD65(oklchToOklab(gamutRelativeToBase(coords, .Oklch, .Rec2020))),
        .Oklrab => return oklabToXyzD65(oklrabToOklab(coords)),
        .Oklrch => return oklabToXyzD65(oklrabToOklab(oklrchToOklrab(coords))),
        .Okhsl => return oklabToXyzD65(okhslToOklab(coords)),
        .Okhsv => return oklabToXyzD65(okhsvToOklab(coords)),
        .Luv => return luvToXyzD65(coords),
        .Lchuv => return luvToXyzD65(lchuvToLuv(coords)),
        .Hsluv => return luvToXyzD65(lchuvToLuv(hsluvToLchuv(coords))),
        .Hpluv => return luvToXyzD65(lchuvToLuv(hpluvToLchuv(coords))),
        .Jzazbz => return absD65ToXyzD65(jzazbzToAbsXyzD65(coords)),
        .Jzczhz => return absD65ToXyzD65(jzazbzToAbsXyzD65(jzczhzToJzazbz(coords))),
        .Ictcp => return absD65ToXyzD65(ictcpToAbsXyzD65(coords)),
        .Cam16Jmh => return cam16JmhToXyzD65(coords),
        .Hct => return hctToXyzD65(coords),
        .Helmlab => return helmlabToXyzD65(coords),
        .HelmGen => return helmGenToXyzD65(coords),
        .HelmGenLch => return helmGenToXyzD65(helmGenLchToHelmGen(coords)),
        .OkhslPrism => {
            const hsl = rgbToHsl(coords);
            return oklabToXyzD65(okhslToOklab(vec3(hsl[0], hsl[1] / 100.0, hsl[2] / 100.0)));
        },
        .OkhsvPrism => {
            const hsl = rgbToHsl(coords);
            return oklabToXyzD65(okhsvToOklab(vec3(hsl[0], hsl[1] / 100.0, hsl[2] / 100.0)));
        },
        .HpluvPrism => {
            return luvToXyzD65(lchuvToLuv(hpluvToLchuv(rgbToHsl(coords))));
        },
    }
}

/// Convert XYZ D65 coordinates to any target ColorSpace.
pub fn fromXyzD65(xyz: Vec3, space: SpaceId): Vec3 {
    switch (space) {
        .XyzD65 => return xyz,
        .XyzD50 => return adaptBradford(.D65, .D50, xyz),
        .XyzAbsD65 => return xyzD65ToAbsD65(xyz),
        .SrgbLinear => return xyzD65ToSrgbLinear(xyz),
        .Srgb => return srgbLinearToSrgb(xyzD65ToSrgbLinear(xyz)),
        .Hsl => return rgbToHsl(srgbLinearToSrgb(xyzD65ToSrgbLinear(xyz))),
        .Hsv => return rgbToHsv(srgbLinearToSrgb(xyzD65ToSrgbLinear(xyz))),
        .Hwb => return hsvToHwb(rgbToHsv(srgbLinearToSrgb(xyzD65ToSrgbLinear(xyz)))),
        .P3Linear => return xyzD65ToP3Linear(xyz),
        .P3 => return p3LinearToP3(xyzD65ToP3Linear(xyz)),
        .HslP3 => return rgbToHsl(p3LinearToP3(xyzD65ToP3Linear(xyz))),
        .A98RgbLinear => return xyzD65ToA98Linear(xyz),
        .A98Rgb => return a98FromLinear(xyzD65ToA98Linear(xyz)),
        .ProPhotoLinear => return xyzD50ToProPhotoLinear(adaptBradford(.D65, .D50, xyz)),
        .ProPhoto => return proPhotoFromLinear(xyzD50ToProPhotoLinear(adaptBradford(.D65, .D50, xyz))),
        .Rec2020Linear => return xyzD65ToRec2020Linear(xyz),
        .Rec2020 => return rec2020FromLinear(xyzD65ToRec2020Linear(xyz)),
        .Rec2020Oetf => return rec2020OetfFromLinear(xyzD65ToRec2020Linear(xyz)),
        .HslRec2020 => return rgbToHsl(rec2020FromLinear(xyzD65ToRec2020Linear(xyz))),
        .Rec2100Linear => return xyzD65ToRec2020Linear(xyz),
        .Rec2100Pq => return rec2100PqFromLinear(xyzD65ToRec2020Linear(xyz)),
        .Rec2100Hlg => return rec2100HlgFromLinear(xyzD65ToRec2020Linear(xyz)),
        .Acescg => return xyzD65ToAcescg(xyz),
        .Acescc => return acescgToAcescc(xyzD65ToAcescg(xyz)),
        .Lab => return xyzD50ToLab(adaptBradford(.D65, .D50, xyz)),
        .LabD65 => return xyzD65ToLabD65(xyz),
        .Lch => return labToLch(xyzD50ToLab(adaptBradford(.D65, .D50, xyz))),
        .LchSrgb => return gamutRelativeFromBase(labToLch(xyzD50ToLab(adaptBradford(.D65, .D50, xyz))), .Lch, .Srgb),
        .LchP3 => return gamutRelativeFromBase(labToLch(xyzD50ToLab(adaptBradford(.D65, .D50, xyz))), .Lch, .P3),
        .LchRec2020 => return gamutRelativeFromBase(labToLch(xyzD50ToLab(adaptBradford(.D65, .D50, xyz))), .Lch, .Rec2020),
        .Oklab => return xyzD65ToOklab(xyz),
        .Oklch => return oklabToOklch(xyzD65ToOklab(xyz)),
        .OklchSrgb => return gamutRelativeFromBase(oklabToOklch(xyzD65ToOklab(xyz)), .Oklch, .Srgb),
        .OklchP3 => return gamutRelativeFromBase(oklabToOklch(xyzD65ToOklab(xyz)), .Oklch, .P3),
        .OklchRec2020 => return gamutRelativeFromBase(oklabToOklch(xyzD65ToOklab(xyz)), .Oklch, .Rec2020),
        .Oklrab => return oklabToOklrab(xyzD65ToOklab(xyz)),
        .Oklrch => return oklrabToOklrch(oklabToOklrab(xyzD65ToOklab(xyz))),
        .Okhsl => return oklabToOkhsl(xyzD65ToOklab(xyz)),
        .Okhsv => return oklabToOkhsv(xyzD65ToOklab(xyz)),
        .Luv => return xyzD65ToLuv(xyz),
        .Lchuv => return luvToLchuv(xyzD65ToLuv(xyz)),
        .Hsluv => return lchuvToHsluv(luvToLchuv(xyzD65ToLuv(xyz))),
        .Hpluv => return lchuvToHpluv(luvToLchuv(xyzD65ToLuv(xyz))),
        .Jzazbz => return absXyzD65ToJzazbz(xyzD65ToAbsD65(xyz)),
        .Jzczhz => return jzazbzToJzczhz(absXyzD65ToJzazbz(xyzD65ToAbsD65(xyz))),
        .Ictcp => return absXyzD65ToIctcp(xyzD65ToAbsD65(xyz)),
        .Cam16Jmh => return xyzD65ToCam16Jmh(xyz),
        .Hct => return xyzD65ToHct(xyz),
        .Helmlab => return xyzD65ToHelmlab(xyz),
        .HelmGen => return xyzD65ToHelmGen(xyz),
        .HelmGenLch => return helmGenToHelmGenLch(xyzD65ToHelmGen(xyz)),
        .OkhslPrism => {
            const ok = oklabToOkhsl(xyzD65ToOklab(xyz));
            return hslToRgb(vec3(ok[0], ok[1] * 100.0, ok[2] * 100.0));
        },
        .OkhsvPrism => {
            const ok = oklabToOkhsv(xyzD65ToOklab(xyz));
            return hslToRgb(vec3(ok[0], ok[1] * 100.0, ok[2] * 100.0));
        },
        .HpluvPrism => {
            return hslToRgb(lchuvToHpluv(luvToLchuv(xyzD65ToLuv(xyz))));
        },
    }
}

/// Convert coordinates from `from_space` to `to_space`, with fast direct paths
/// for commonly paired spaces (Lab <-> LCH, Oklab <-> Oklch, sRGB <-> HSL/HSV/HWB, etc.).
pub fn convertCoords(coords: Vec3, from_space: SpaceId, to_space: SpaceId): Vec3 {
    if (from_space == to_space) return coords;

    // Fast direct paths avoiding unnecessary XYZ round-trips
    if (from_space == .Srgb && to_space == .SrgbLinear) return srgbToSrgbLinear(coords);
    if (from_space == .SrgbLinear && to_space == .Srgb) return srgbLinearToSrgb(coords);
    if (from_space == .Srgb && to_space == .Hsl) return rgbToHsl(coords);
    if (from_space == .Hsl && to_space == .Srgb) return hslToRgb(coords);
    if (from_space == .Srgb && to_space == .Hsv) return rgbToHsv(coords);
    if (from_space == .Hsv && to_space == .Srgb) return hsvToRgb(coords);
    if (from_space == .Hsv && to_space == .Hwb) return hsvToHwb(coords);
    if (from_space == .Hwb && to_space == .Hsv) return hwbToHsv(coords);
    if (from_space == .Lab && to_space == .Lch) return labToLch(coords);
    if (from_space == .Lch && to_space == .Lab) return lchToLab(coords);
    if (from_space == .Oklab && to_space == .Oklch) return oklabToOklch(coords);
    if (from_space == .Oklch && to_space == .Oklab) return oklchToOklab(coords);
    if (from_space == .Oklab && to_space == .Oklrab) return oklabToOklrab(coords);
    if (from_space == .Oklrab && to_space == .Oklab) return oklrabToOklab(coords);
    if (from_space == .Oklab && to_space == .Okhsl) return oklabToOkhsl(coords);
    if (from_space == .Okhsl && to_space == .Oklab) return okhslToOklab(coords);
    if (from_space == .Oklab && to_space == .Okhsv) return oklabToOkhsv(coords);
    if (from_space == .Okhsv && to_space == .Oklab) return okhsvToOklab(coords);
    if (from_space == .Luv && to_space == .Lchuv) return luvToLchuv(coords);
    if (from_space == .Lchuv && to_space == .Luv) return lchuvToLuv(coords);
    if (from_space == .Jzazbz && to_space == .Jzczhz) return jzazbzToJzczhz(coords);
    if (from_space == .Jzczhz && to_space == .Jzazbz) return jzczhzToJzazbz(coords);
    if (from_space == .HelmGen && to_space == .HelmGenLch) return helmGenToHelmGenLch(coords);
    if (from_space == .HelmGenLch && to_space == .HelmGen) return helmGenLchToHelmGen(coords);
    if (from_space == .P3 && to_space == .P3Linear) return p3ToP3Linear(coords);
    if (from_space == .P3Linear && to_space == .P3) return p3LinearToP3(coords);
    if (from_space == .P3 && to_space == .HslP3) return rgbToHsl(coords);
    if (from_space == .HslP3 && to_space == .P3) return hslToRgb(coords);
    if (from_space == .Rec2020 && to_space == .HslRec2020) return rgbToHsl(coords);
    if (from_space == .HslRec2020 && to_space == .Rec2020) return hslToRgb(coords);

    const xyz = toXyzD65(coords, from_space);
    return fromXyzD65(xyz, to_space);
}

/// Check if `coords` (in `src_space`) lie inside the gamut of `target_space` within `epsilon`.
pub fn inGamutCoords(coords: Vec3, src_space: SpaceId, target_space: SpaceId, epsilon: f64): bool {
    const info = getSpaceInfo(target_space);
    const check_space = info.gamut_space ?? target_space;
    const check_info = getSpaceInfo(check_space);
    if (check_info.is_unbounded) return true;

    const target_coords = if (src_space == check_space) coords else convertCoords(coords, src_space, check_space);
    let i: usize = 0;
    while (i < 3) : (i += 1) {
        const cm = check_info.coords[i];
        if (!cm.has_range) continue;
        const val = target_coords[i];
        if (isNone(val)) continue;
        if (val < cm.range_min - epsilon || val > cm.range_max + epsilon) {
            return false;
        }
    }
    return true;
}

/// Compute maximum in-gamut chroma for a polar base space (`Lch` or `Oklch`) against an RGB gamut
/// using binary search (matches `GamutRelativeColorSpace.maxChroma`).
pub fn computeMaxChroma(coords: Vec3, base_space: SpaceId, gamut_space: SpaceId): f64 {
    let lo: f64 = 0.0;
    let hi: f64 = if (base_space == .Oklch) 0.55 else 220.0;
    let i: usize = 0;
    while (i < 42) : (i += 1) {
        const mid = (lo + hi) * 0.5;
        const probe: Vec3 = [coords[0], mid, coords[2]];
        if (inGamutCoords(probe, base_space, gamut_space, 0.0)) {
            lo = mid;
        } else {
            hi = mid;
        }
    }
    return lo;
}

fn gamutRelativeToBase(coords: Vec3, base_space: SpaceId, gamut_space: SpaceId): Vec3 {
    let out: Vec3 = [coords[0], coords[1], coords[2]];
    if (isNone(out[0]) || isNone(out[2])) {
        if (out[1] != 0.0) out[1] = noneCoord();
    } else if (!isNone(out[1])) {
        out[1] *= computeMaxChroma(out, base_space, gamut_space);
    }
    return out;
}

fn gamutRelativeFromBase(coords: Vec3, base_space: SpaceId, gamut_space: SpaceId): Vec3 {
    let out: Vec3 = [coords[0], coords[1], coords[2]];
    if (isNone(out[0]) || isNone(out[2])) {
        if (out[1] != 0.0) out[1] = noneCoord();
    } else if (!isNone(out[1])) {
        const c_max = computeMaxChroma(out, base_space, gamut_space);
        out[1] = if (c_max > 0.0) out[1] / c_max else 0.0;
    }
    return out;
}

/// Clip coordinates to the bounded coordinate ranges of `space`.
pub fn clipCoordsToSpace(coords: Vec3, space: SpaceId): Vec3 {
    const info = getSpaceInfo(space);
    let out: Vec3 = [coords[0], coords[1], coords[2]];
    let i: usize = 0;
    while (i < 3) : (i += 1) {
        const cm = info.coords[i];
        if (cm.has_range) {
            out[i] = clamp(cm.range_min, out[i], cm.range_max);
        }
    }
    return out;
}

/// Read a single channel `index` (0..2) in `target_space` from `(src_space, coords)`.
pub fn getCoordInSpace(coords: Vec3, src_space: SpaceId, target_space: SpaceId, index: usize): f64 {
    if (index >= 3) return noneCoord();
    const converted = convertCoords(coords, src_space, target_space);
    return converted[index];
}

/// Set a single channel `index` (0..2) in `target_space` and convert back to `src_space`.
pub fn setCoordInSpace(coords: Vec3, src_space: SpaceId, target_space: SpaceId, index: usize, value: f64): Vec3 {
    if (index >= 3) return coords;
    let converted = convertCoords(coords, src_space, target_space);
    converted[index] = value;
    return convertCoords(converted, target_space, src_space);
}
