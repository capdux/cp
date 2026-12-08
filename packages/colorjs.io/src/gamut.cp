// Color.js Gamut Checking and Gamut Mapping Algorithms
// Pure CP port of src/inGamut.js and src/toGamut.js:
// - Clip
// - CSS Color 4 Binary Search in OKLCh (JND = 0.02, eps = 0.0001)
// - Raytrace (3D slab ray-box intersection in linear RGB + 4-step OKLCh L/h correction)
// - Generic Binary Search Coordinate Reduction (lch.c, oklch.c, hct, hct-tonal, custom coord)

import { eqIgnoreCase } from "cap:ascii";
import {
    INF_F64,
    NEG_INF_F64,
    Vec3,
    clamp,
    min2,
    max2,
    powF64,
    log10F64,
    isNone,
    skipNone,
    isFiniteF64,
    vec2,
    vec3,
} from "./math_util.cp";
import { WHITE_D65 } from "./cat.cp";
import { SpaceId, getSpaceInfo } from "./spaces_core.cp";
import { convertCoords, inGamutCoords, clipCoordsToSpace } from "./convert.cp";
import { DeltaEMethod, deltaECoords, deltaEOKCoords } from "./delta_e.cp";

pub const DEFAULT_GAMUT_EPSILON: f64 = 0.000075;

/// Gamut mapping algorithm selection.
pub enum GamutMethod {
    Clip,
    Css,
    Raytrace,
    LchChroma,
    OklchChroma,
    Hct,
    HctTonal,
    CustomCoord,
}

/// Parse a gamut mapping method name (case-insensitive).
pub fn parseGamutMethod(name: []const u8): GamutMethod? {
    if (eqIgnoreCase(name, "clip")) return .Clip;
    if (eqIgnoreCase(name, "css")) return .Css;
    if (eqIgnoreCase(name, "raytrace")) return .Raytrace;
    if (eqIgnoreCase(name, "lch.c")) return .LchChroma;
    if (eqIgnoreCase(name, "oklch.c")) return .OklchChroma;
    if (eqIgnoreCase(name, "hct")) return .Hct;
    if (eqIgnoreCase(name, "hct-tonal")) return .HctTonal;
    return null;
}

/// Options for `toGamutCoords`.
pub struct GamutOptions {
    /// Target gamut space (null = keep color's own space).
    target_space: SpaceId? = null;
    /// Gamut mapping algorithm (default = LchChroma, matching Color.js `defaults.gamut_mapping = "lch.c"`).
    method: GamutMethod = .LchChroma;
    /// Delta E metric used by binary-search reduction (default = DeltaE2000).
    delta_e: DeltaEMethod = .DeltaE2000;
    /// Target Just Noticeable Difference threshold (default = 2.0).
    jnd: f64 = 2.0;
    /// Custom space & coordinate index when `method == .CustomCoord`.
    custom_space: SpaceId = .Lch;
    custom_coord_index: usize = 1;
}

fn calcEpsilon(jnd: f64): f64 {
    const order: f64 = if (jnd == 0.0) 0.0 else @floor(log10F64(@abs(jnd)));
    return max2(powF64(10.0, order - 2.0), 1e-6);
}

// ---------------------------------------------------------------------------
// 1. Simple Clipping
// ---------------------------------------------------------------------------

pub fn toGamutClipCoords(coords: Vec3, src_space: SpaceId, target_space: SpaceId): Vec3 {
    const in_target = convertCoords(coords, src_space, target_space);
    const clipped = clipCoordsToSpace(in_target, target_space);
    return if (target_space == src_space) clipped else convertCoords(clipped, target_space, src_space);
}

// ---------------------------------------------------------------------------
// 2. CSS Color 4 Gamut Mapping Algorithm (OKLCh binary search, deltaEOK)
// ---------------------------------------------------------------------------

const OKLAB_WHITE: Vec3 = [1.0, 0.0, 0.0];
const OKLAB_BLACK: Vec3 = [0.0, 0.0, 0.0];

pub fn toGamutCSSCoords(coords: Vec3, src_space: SpaceId, target_space: SpaceId): Vec3 {
    const jnd: f64 = 0.02;
    const eps: f64 = 0.0001;

    const info = getSpaceInfo(target_space);
    if (info.is_unbounded) {
        return convertCoords(coords, src_space, target_space);
    }

    const origin_oklch = convertCoords(coords, src_space, .Oklch);
    const l = skipNone(origin_oklch[0]);

    if (l >= 1.0) {
        return convertCoords(OKLAB_WHITE, .Oklab, target_space);
    }
    if (l <= 0.0) {
        return convertCoords(OKLAB_BLACK, .Oklab, target_space);
    }
    if (inGamutCoords(origin_oklch, .Oklch, target_space, 0.0)) {
        return convertCoords(origin_oklch, .Oklch, target_space);
    }

    let min_c: f64 = 0.0;
    let max_c: f64 = skipNone(origin_oklch[1]);
    let min_in_gamut = true;
    let current = origin_oklch;
    let clipped = clipCoordsToSpace(convertCoords(current, .Oklch, target_space), target_space);

    let e = deltaEOKCoords(clipped, target_space, current, .Oklch);
    if (e < jnd) return clipped;

    while (max_c - min_c > eps) {
        const chroma = (min_c + max_c) * 0.5;
        current[1] = chroma;
        if (min_in_gamut && inGamutCoords(current, .Oklch, target_space, 0.0)) {
            min_c = chroma;
        } else {
            clipped = clipCoordsToSpace(convertCoords(current, .Oklch, target_space), target_space);
            e = deltaEOKCoords(clipped, target_space, current, .Oklch);
            if (e < jnd) {
                if (jnd - e < eps) {
                    break;
                }
                min_in_gamut = false;
                min_c = chroma;
            } else {
                max_c = chroma;
            }
        }
    }
    return clipped;
}

// ---------------------------------------------------------------------------
// 3. CSS Raytrace Gamut Mapping Algorithm (3D slab ray-box intersection)
// ---------------------------------------------------------------------------

/// Slab method intersection of 3D ray `start -> end` with AABB `vec2(bmin, bmax)`.
pub fn raytraceBox(start: Vec3, end: Vec3, bmin: Vec3, bmax: Vec3): Vec3? {
    let tfar: f64 = INF_F64;
    let tnear: f64 = NEG_INF_F64;
    let dir: Vec3 = [0.0, 0.0, 0.0];

    let i: usize = 0;
    while (i < 3) : (i += 1) {
        const a = start[i];
        const b = end[i];
        const d = b - a;
        const bn = bmin[i];
        const bx = bmax[i];
        dir[i] = d;

        if (@abs(d) > 1e-12) {
            const inv_d = 1.0 / d;
            const t1 = (bn - a) * inv_d;
            const t2 = (bx - a) * inv_d;
            tnear = max2(min2(t1, t2), tnear);
            tfar = min2(max2(t1, t2), tfar);
        } else if (a < bn || a > bx) {
            return null;
        }
    }

    if (tnear > tfar || tfar < 0.0) return null;
    if (tnear < 0.0) tnear = tfar;
    if (!isFiniteF64(tnear)) return null;

    return vec3(start[0] + dir[0] * tnear, start[1] + dir[1] * tnear, start[2] + dir[2] * tnear);
}

pub fn toGamutRayTraceCoords(coords: Vec3, src_space: SpaceId, target_space: SpaceId): Vec3 {
    const target_info = getSpaceInfo(target_space);
    if (target_info.is_unbounded) {
        return convertCoords(coords, src_space, target_space);
    }

    const oklch_origin = convertCoords(coords, src_space, .Oklch);
    const lightness = skipNone(oklch_origin[0]);
    const hue = oklch_origin[2];

    if (lightness >= 1.0) {
        return convertCoords(OKLAB_WHITE, .Oklab, target_space);
    }
    if (lightness <= 0.0) {
        return convertCoords(OKLAB_BLACK, .Oklab, target_space);
    }

    // Resolve RGB gamut and optional linear RGB gamut
    let work_space = target_space;
    if (rg := target_info.rgb_gamut) {
        work_space = rg;
    }
    const work_info = getSpaceInfo(work_space);
    if (!work_info.is_rgb) {
        // Fallback to CSS OKLCh binary search for non-RGB spaces
        return toGamutCSSCoords(coords, src_space, target_space);
    }

    let mn = work_info.coords[0].range_min;
    let mx = work_info.coords[0].range_max;
    let bmax: Vec3 = [mx, mx, mx];

    if (lg := work_info.linear_gamut) {
        const temp = convertCoords(bmax, work_space, lg);
        mx = temp[0];
        bmax = vec3(mx, mx, mx);
        work_space = lg;
        mn = getSpaceInfo(lg).coords[0].range_min;
    }
    const bmin: Vec3 = [mn, mn, mn];

    let rgb_origin = convertCoords(oklch_origin, .Oklch, work_space);
    const in_box = rgb_origin[0] >= mn && rgb_origin[0] <= mx &&
        rgb_origin[1] >= mn && rgb_origin[1] <= mx &&
        rgb_origin[2] >= mn && rgb_origin[2] <= mx;

    if (!in_box) {
        let anchor = convertCoords(vec3(lightness, 0.0, hue), .Oklch, work_space);
        const low = mn + 1e-12;
        const high = mx - 1e-12;
        let last = rgb_origin;

        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if (i > 0) {
                let oklch_c = convertCoords(rgb_origin, work_space, .Oklch);
                oklch_c[0] = lightness;
                oklch_c[2] = hue;
                rgb_origin = convertCoords(oklch_c, .Oklch, work_space);
            }
            if (hit := raytraceBox(anchor, rgb_origin, bmin, bmax)) {
                if (i > 0 &&
                    rgb_origin[0] > low && rgb_origin[0] < high &&
                    rgb_origin[1] > low && rgb_origin[1] < high &&
                    rgb_origin[2] > low && rgb_origin[2] < high)
                {
                    anchor = rgb_origin;
                }
                last = hit;
                rgb_origin = hit;
            } else {
                rgb_origin = last;
                break;
            }
        }
    }

    const mapped = convertCoords(rgb_origin, work_space, target_space);
    return clipCoordsToSpace(mapped, target_space);
}

// ---------------------------------------------------------------------------
// 4. Generic Binary Search Coordinate Reduction (lch.c, oklch.c, hct, hct-tonal)
// ---------------------------------------------------------------------------

fn toGamutBinarySearch(
    coords: Vec3,
    src_space: SpaceId,
    target_space: SpaceId,
    map_space: SpaceId,
    coord_idx: usize,
    de_method: DeltaEMethod,
    jnd_in: f64,
    bw_clamp_hct_tone: bool,
): Vec3 {
    const jnd = if (jnd_in == 0.0) 1e-16 else jnd_in;
    const clipped_init = clipCoordsToSpace(convertCoords(coords, src_space, target_space), target_space);

    if (deltaECoords(coords, src_space, clipped_init, target_space, de_method) <= jnd) {
        return clipped_init;
    }

    if (bw_clamp_hct_tone) {
        const tone = skipNone(convertCoords(coords, src_space, .Hct)[2]);
        if (tone >= 100.0) {
            return convertCoords(WHITE_D65, .XyzD65, target_space);
        }
        if (tone <= 0.0) {
            return convertCoords(vec3(0.0, 0.0, 0.0), .XyzD65, target_space);
        }
    }

    let mapped = convertCoords(coords, src_space, map_space);
    if (isNone(mapped[0])) mapped[0] = 0.0;
    if (isNone(mapped[1])) mapped[1] = 0.0;
    if (isNone(mapped[2])) mapped[2] = 0.0;

    const map_info = getSpaceInfo(map_space);
    const min_bound = map_info.coords[coord_idx].effMin();
    const eps = calcEpsilon(jnd);

    let lo = min_bound;
    let hi = mapped[coord_idx];

    let guard: usize = 0;
    while (hi - lo > eps && guard < 128) : (guard += 1) {
        const clipped = clipCoordsToSpace(convertCoords(mapped, map_space, target_space), target_space);
        const de = deltaECoords(mapped, map_space, clipped, target_space, de_method);
        if (de - jnd < eps) {
            lo = mapped[coord_idx];
        } else {
            hi = mapped[coord_idx];
        }
        mapped[coord_idx] = (lo + hi) * 0.5;
    }

    let result = convertCoords(mapped, map_space, target_space);
    if (!inGamutCoords(result, target_space, target_space, 0.0)) {
        result = clipCoordsToSpace(result, target_space);
    }
    return result;
}

// ---------------------------------------------------------------------------
// 5. Unified Entry Point
// ---------------------------------------------------------------------------

/// Map `coords` (in `src_space`) into the gamut of `opts.target_space ?? src_space`,
/// returning coordinates expressed back in `src_space` (matching Color.js `toGamut`).
pub fn toGamutCoords(coords: Vec3, src_space: SpaceId, opts: GamutOptions): Vec3 {
    const target_space = opts.target_space ?? src_space;
    if (inGamutCoords(coords, src_space, target_space, 0.0)) {
        return coords;
    }

    let in_target: Vec3 = [0.0, 0.0, 0.0];
    switch (opts.method) {
        .Clip => {
            in_target = clipCoordsToSpace(convertCoords(coords, src_space, target_space), target_space);
        },
        .Css => {
            in_target = toGamutCSSCoords(coords, src_space, target_space);
        },
        .Raytrace => {
            in_target = toGamutRayTraceCoords(coords, src_space, target_space);
        },
        .LchChroma => {
            in_target = toGamutBinarySearch(coords, src_space, target_space, .Lch, 1, opts.delta_e, opts.jnd, false);
        },
        .OklchChroma => {
            in_target = toGamutBinarySearch(coords, src_space, target_space, .Oklch, 1, opts.delta_e, opts.jnd, false);
        },
        .Hct => {
            in_target = toGamutBinarySearch(coords, src_space, target_space, .Hct, 1, .DeltaEHCT, 2.0, false);
        },
        .HctTonal => {
            in_target = toGamutBinarySearch(coords, src_space, target_space, .Hct, 1, .DeltaEHCT, 0.0, true);
        },
        .CustomCoord => {
            in_target = toGamutBinarySearch(
                coords,
                src_space,
                target_space,
                opts.custom_space,
                opts.custom_coord_index,
                opts.delta_e,
                opts.jnd,
                false,
            );
        },
    }

    return if (target_space == src_space) in_target else convertCoords(in_target, target_space, src_space);
}
