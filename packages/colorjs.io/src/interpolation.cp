// Color.js Perceptual Interpolation, Ranges, Mixing, Steps, and Variations
// Pure CP port of src/interpolation.js and src/variations.js

const std = @import("std");
import {
    Vec3,
    HueArc,
    adjustAngles,
    interpolate,
    isNone,
    skipNone,
    max2,
    constrainAngle,
    vec2,
} from "./math_util.cp";
import { SpaceId, getSpaceInfo } from "./spaces_core.cp";
import { convertCoords } from "./convert.cp";
import { DeltaEMethod, deltaECoords } from "./delta_e.cp";
import { GamutOptions, toGamutCoords } from "./gamut.cp";

/// Raw color triple + space + alpha used by interpolation and steps.
pub struct PlainColor {
    space: SpaceId;
    coords: Vec3;
    alpha: f64;
}

/// Options for `createRange` and `mixPlain`.
pub struct RangeOptions {
    /// Interpolation color space (default = Lab, matching Color.js `defaults.interpolationSpace`).
    space: SpaceId = .Lab;
    /// Output color space (null = same as `space`).
    output_space: SpaceId? = null;
    /// Hue interpolation arc for polar spaces.
    hue: HueArc = .Shorter;
    /// Premultiply non-hue coordinates by alpha per CSS Color 4.
    premultiplied: bool = true;
}

/// Options for `stepsPlain`.
pub struct StepsOptions {
    range: RangeOptions = RangeOptions{};
    steps: usize = 2;
    max_steps: usize = 1000;
    /// If > 0, adaptively subdivide stops until adjacent colors differ by <= max_delta_e.
    max_delta_e: f64 = 0.0;
    delta_e_method: DeltaEMethod = .DeltaE76;
}

/// Premultiply or un-premultiply coordinates by alpha, preserving hue and `none` components.
pub fn premultiplyCoords(coords: Vec3, alpha: f64, hue_index: i8, undo: bool): Vec3 {
    if (isNone(alpha) || (undo && alpha == 0.0)) {
        return coords;
    }
    let out: Vec3 = [coords[0], coords[1], coords[2]];
    let i: usize = 0;
    while (i < 3) : (i += 1) {
        if ((i as i8) == hue_index || isNone(out[i])) continue;
        out[i] = if (undo) out[i] / alpha else out[i] * alpha;
    }
    return out;
}

/// Reusable interpolation range between two colors, supporting `.at(p)` for any `p` (0..1 or extrapolation).
pub struct ColorRange {
    interp_space: SpaceId;
    output_space: SpaceId;
    hue_index: i8;
    premultiplied: bool;
    start_coords: Vec3;
    end_coords: Vec3;
    start_alpha: f64;
    end_alpha: f64;

    /// Evaluate the range at position `p` (`0.0` = start, `1.0` = end).
    fn at(p: f64): PlainColor {
        let coords: Vec3 = [
            interpolate(_.start_coords[0], _.end_coords[0], p),
            interpolate(_.start_coords[1], _.end_coords[1], p),
            interpolate(_.start_coords[2], _.end_coords[2], p),
        ];
        const alpha = interpolate(_.start_alpha, _.end_alpha, p);

        if (_.premultiplied) {
            coords = premultiplyCoords(coords, alpha, _.hue_index, true);
        }

        if (_.output_space != _.interp_space) {
            coords = convertCoords(coords, _.interp_space, _.output_space);
        }

        return PlainColor{
            space: _.output_space,
            coords: coords,
            alpha: alpha,
        };
    }
}

/// Create a `ColorRange` between `c1` and `c2` with CSS Color 4 hue fixup, missing-component
/// carry-forward, and optional alpha premultiplication.
pub fn createRange(c1: PlainColor, c2: PlainColor, opts: RangeOptions): ColorRange {
    const space = opts.space;
    const out_space = opts.output_space ?? space;
    const info = getSpaceInfo(space);

    let coords1 = convertCoords(c1.coords, c1.space, space);
    let coords2 = convertCoords(c2.coords, c2.space, space);

    // Gamut-map endpoints into interpolation space if bounded
    if (!info.is_unbounded) {
        coords1 = toGamutCoords(coords1, space, GamutOptions{ target_space: space });
        coords2 = toGamutCoords(coords2, space, GamutOptions{ target_space: space });
    }

    // Hue arc fixup for polar spaces
    if (info.hue_index >= 0) {
        const hi: usize = usize(info.hue_index as u8);
        let t1 = coords1[hi];
        let t2 = coords2[hi];
        if (isNone(t1) && !isNone(t2)) {
            t1 = t2;
        } else if (isNone(t2) && !isNone(t1)) {
            t2 = t1;
        }
        const adj = adjustAngles(opts.hue, vec2(t1, t2));
        coords1[hi] = adj[0];
        coords2[hi] = adj[1];
    }

    // Carry forward undefined alpha
    let a1 = c1.alpha;
    let a2 = c2.alpha;
    if (isNone(a1) && !isNone(a2)) {
        a1 = a2;
    } else if (isNone(a2) && !isNone(a1)) {
        a2 = a1;
    }

    if (opts.premultiplied) {
        coords1 = premultiplyCoords(coords1, a1, info.hue_index, false);
        coords2 = premultiplyCoords(coords2, a2, info.hue_index, false);
    }

    return ColorRange{
        interp_space: space,
        output_space: out_space,
        hue_index: info.hue_index,
        premultiplied: opts.premultiplied,
        start_coords: coords1,
        end_coords: coords2,
        start_alpha: a1,
        end_alpha: a2,
    };
}

/// Mix two colors at proportion `p` (default `0.5`).
pub fn mixPlain(c1: PlainColor, c2: PlainColor, p: f64, opts: RangeOptions): PlainColor {
    const r = createRange(c1, c2, opts);
    return r.at(p);
}

struct StepStop {
    p: f64;
    color: PlainColor;
}

/// Generate an array of discrete interpolated color stops between `c1` and `c2`.
/// Supports `steps`, `max_steps`, and adaptive `max_delta_e` midpoint subdivision.
/// Caller owns the returned slice and must free it with `allocator.free(...)`.
pub fn stepsPlain(c1: PlainColor, c2: PlainColor, opts: StepsOptions, allocator: std.mem.Allocator): ([]PlainColor)! {
    const r = createRange(c1, c2, opts.range);
    const total_delta = deltaECoords(c1.coords, c1.space, c2.coords, c2.space, opts.delta_e_method);

    let actual_steps = opts.steps;
    if (opts.max_delta_e > 0.0) {
        const needed_u64: u64 = @intFromFloat(@ceil(total_delta / opts.max_delta_e));
        const needed = usize(needed_u64) + 1;
        if (needed > actual_steps) actual_steps = needed;
    }
    if (opts.max_steps > 0 && actual_steps > opts.max_steps) {
        actual_steps = opts.max_steps;
    }
    if (actual_steps == 0) actual_steps = 1;

    let cap: usize = maxUsize(actual_steps, 16);
    let stops = try allocator.alloc(StepStop, cap);
    defer allocator.free(stops);
    let len: usize = 0;

    if (actual_steps == 1) {
        stops[0] = StepStop{ p: 0.5, color: r.at(0.5) };
        len = 1;
    } else {
        const step = 1.0 / f64(actual_steps - 1);
        let i: usize = 0;
        while (i < actual_steps) : (i += 1) {
            const p = f64(i) * step;
            stops[i] = StepStop{ p: p, color: r.at(p) };
        }
        len = actual_steps;
    }

    if (opts.max_delta_e > 0.0 && len >= 2) {
        let max_delta: f64 = 0.0;
        let i: usize = 1;
        while (i < len) : (i += 1) {
            const prev = stops[i - 1].color;
            const cur = stops[i].color;
            const de = deltaECoords(cur.coords, cur.space, prev.coords, prev.space, opts.delta_e_method);
            max_delta = max2(max_delta, de);
        }

        let guard: usize = 0;
        while (max_delta > opts.max_delta_e && len < opts.max_steps && guard < 16) : (guard += 1) {
            max_delta = 0.0;
            let j: usize = 1;
            while (j < len && len < opts.max_steps) : (j += 1) {
                const prev = stops[j - 1];
                const cur = stops[j];
                const p = (cur.p + prev.p) * 0.5;
                const mid_c = r.at(p);
                const de1 = deltaECoords(mid_c.coords, mid_c.space, prev.color.coords, prev.color.space, opts.delta_e_method);
                const de2 = deltaECoords(mid_c.coords, mid_c.space, cur.color.coords, cur.color.space, opts.delta_e_method);
                max_delta = max2(max_delta, max2(de1, de2));
                if (len == cap) {
                    const new_cap = cap * 2;
                    stops = try allocator.realloc(stops, new_cap);
                    cap = new_cap;
                }
                let shift: usize = len;
                while (shift > j) : (shift -= 1) {
                    stops[shift] = stops[shift - 1];
                }
                stops[j] = StepStop{ p: p, color: mid_c };
                len += 1;
                j += 1;
            }
        }
    }

    let out = try allocator.alloc(PlainColor, len);
    let k: usize = 0;
    while (k < len) : (k += 1) {
        out[k] = stops[k].color;
    }
    return out;
}

fn maxUsize(a: usize, b: usize): usize {
    return if (a > b) a else b;
}

// ---------------------------------------------------------------------------
// Color Variations (lighten, darken, saturate, desaturate, rotateHue, invert)
// ---------------------------------------------------------------------------

/// Lighten a color by multiplying OKLCh lightness by `(1 + amount)` (default `amount = 0.25`).
pub fn lightenPlain(c: PlainColor, amount: f64): PlainColor {
    let lch = convertCoords(c.coords, c.space, .Oklch);
    lch[0] = skipNone(lch[0]) * (1.0 + amount);
    return PlainColor{
        space: c.space,
        coords: convertCoords(lch, .Oklch, c.space),
        alpha: c.alpha,
    };
}

/// Darken a color by multiplying OKLCh lightness by `(1 - amount)` (default `amount = 0.25`).
pub fn darkenPlain(c: PlainColor, amount: f64): PlainColor {
    let lch = convertCoords(c.coords, c.space, .Oklch);
    lch[0] = skipNone(lch[0]) * (1.0 - amount);
    return PlainColor{
        space: c.space,
        coords: convertCoords(lch, .Oklch, c.space),
        alpha: c.alpha,
    };
}

/// Scale OKLCh chroma by `(1 + amount)`.
pub fn saturatePlain(c: PlainColor, amount: f64): PlainColor {
    let lch = convertCoords(c.coords, c.space, .Oklch);
    lch[1] = max2(0.0, skipNone(lch[1]) * (1.0 + amount));
    return PlainColor{
        space: c.space,
        coords: convertCoords(lch, .Oklch, c.space),
        alpha: c.alpha,
    };
}

/// Rotate OKLCh hue by `degrees`.
pub fn rotateHuePlain(c: PlainColor, degrees: f64): PlainColor {
    let lch = convertCoords(c.coords, c.space, .Oklch);
    if (!isNone(lch[2])) {
        lch[2] = constrainAngle(lch[2] + degrees);
    }
    return PlainColor{
        space: c.space,
        coords: convertCoords(lch, .Oklch, c.space),
        alpha: c.alpha,
    };
}

/// Invert a color in sRGB (`1 - r, 1 - g, 1 - b`) and convert back to its space.
pub fn invertPlain(c: PlainColor): PlainColor {
    let rgb = convertCoords(c.coords, c.space, .Srgb);
    rgb[0] = 1.0 - skipNone(rgb[0]);
    rgb[1] = 1.0 - skipNone(rgb[1]);
    rgb[2] = 1.0 - skipNone(rgb[2]);
    return PlainColor{
        space: c.space,
        coords: convertCoords(rgb, .Srgb, c.space),
        alpha: c.alpha,
    };
}
