// HSVA and gamma-corrected HsvaGamma color models for ecolor (crates.io/ecolor@0.38.0)
// Mirrors upstream `ecolor/src/hsva.rs` and `ecolor/src/hsva_gamma.rs`.

const std = @import("std");
import {
    clampF32,
    fractF32,
    linearF32FromGammaU8,
    gammaU8FromLinearF32,
    linearU8FromLinearF32,
    linearFromGamma,
    gammaFromLinear,
} from "./gamma.cp";
import { Rgba } from "./rgba.cp";
import { Color32 } from "./color32.cp";

/// HSV tuple `(h, s, v)` all in `[0, 1]`.
pub struct Hsv {
    pub h: f32,
    pub s: f32,
    pub v: f32,
}

/// Converts linear RGB `[r, g, b]` in `[0, 1]` to HSV `(h, s, v)` in `[0, 1]`.
pub fn hsvFromRgb(rgb: [3]f32): Hsv {
    const r = rgb[0];
    const g = rgb[1];
    const b = rgb[2];
    const min_c = @min(r, @min(g, b));
    const max_c = @max(r, @max(g, b));
    const range = max_c - min_c;

    let h: f32 = 0.0;
    if (max_c == min_c) {
        h = 0.0;
    } else if (max_c == r) {
        h = (g - b) / (6.0 * range);
    } else if (max_c == g) {
        h = (b - r) / (6.0 * range) + 1.0 / 3.0;
    } else {
        h = (r - g) / (6.0 * range) + 2.0 / 3.0;
    }
    h = fractF32(h + 1.0);
    if (h < 0.0) h += 1.0;

    const s: f32 = if (max_c == 0.0) 0.0 else 1.0 - min_c / max_c;
    return Hsv{ h: h, s: s, v: max_c };
}

/// Converts HSV `(h, s, v)` in `[0, 1]` to linear RGB `[r, g, b]` in `[0, 1]`.
pub fn rgbFromHsv(h_in: f32, s_in: f32, v: f32): [3]f32 {
    let h = fractF32(fractF32(h_in) + 1.0);
    if (h < 0.0) h += 1.0;
    const s = clampF32(s_in, 0.0, 1.0);

    const h6 = h * 6.0;
    const sector_f = @floor(h6);
    const f = h6 - sector_f;
    const p = v * (1.0 - s);
    const q = v * (1.0 - f * s);
    const t = v * (1.0 - (1.0 - f) * s);

    const sector: i32 = @mod(@as(i32, @intFromFloat(sector_f)), 6);
    if (sector == 0) {
        const res: [3]f32 = [v, t, p];
        return res;
    } else if (sector == 1) {
        const res: [3]f32 = [q, v, p];
        return res;
    } else if (sector == 2) {
        const res: [3]f32 = [p, v, t];
        return res;
    } else if (sector == 3) {
        const res: [3]f32 = [p, q, v];
        return res;
    } else if (sector == 4) {
        const res: [3]f32 = [t, p, v];
        return res;
    } else {
        const res: [3]f32 = [v, p, q];
        return res;
    }
}

// ---------------------------------------------------------------------------
// Hsva (linear value, unmultiplied alpha; negative alpha => additive)
// ---------------------------------------------------------------------------

pub struct Hsva {
    pub h: f32,
    pub s: f32,
    pub v: f32,
    pub a: f32,

    pub static fn default(): Hsva {
        return Hsva{ h: 0.0, s: 0.0, v: 0.0, a: 0.0 };
    }

    pub static fn new(h: f32, s: f32, v: f32, a: f32): Hsva {
        return Hsva{ h: h, s: s, v: v, a: a };
    }

    pub static fn fromRgb(rgb: [3]f32): Hsva {
        const hsv = hsvFromRgb(rgb);
        return Hsva{ h: hsv.h, s: hsv.s, v: hsv.v, a: 1.0 };
    }

    pub static fn fromSrgb(srgb: [3]u8): Hsva {
        return Hsva.fromRgb([
            linearF32FromGammaU8(srgb[0]),
            linearF32FromGammaU8(srgb[1]),
            linearF32FromGammaU8(srgb[2]),
        ]);
    }

    pub static fn fromAdditiveRgb(rgb: [3]f32): Hsva {
        const hsv = hsvFromRgb(rgb);
        return Hsva{ h: hsv.h, s: hsv.s, v: hsv.v, a: -0.5 };
    }

    pub static fn fromAdditiveSrgb(srgb: [3]u8): Hsva {
        return Hsva.fromAdditiveRgb([
            linearF32FromGammaU8(srgb[0]),
            linearF32FromGammaU8(srgb[1]),
            linearF32FromGammaU8(srgb[2]),
        ]);
    }

    pub static fn fromRgbaPremultiplied(r: f32, g: f32, b: f32, a: f32): Hsva {
        if (a <= 0.0) {
            if (r == 0.0 && g == 0.0 && b == 0.0 && a == 0.0) {
                return Hsva.default();
            }
            return Hsva.fromAdditiveRgb([r, g, b]);
        }
        const hsv = hsvFromRgb([r / a, g / a, b / a]);
        return Hsva{ h: hsv.h, s: hsv.s, v: hsv.v, a: a };
    }

    pub static fn fromRgbaUnmultiplied(r: f32, g: f32, b: f32, a: f32): Hsva {
        const hsv = hsvFromRgb([r, g, b]);
        return Hsva{ h: hsv.h, s: hsv.s, v: hsv.v, a: a };
    }

    pub static fn fromRgba(rgba: Rgba): Hsva {
        return Hsva.fromRgbaPremultiplied(rgba.r(), rgba.g(), rgba.b(), rgba.a());
    }

    pub static fn fromColor32(c: Color32): Hsva {
        return Hsva.fromRgba(c.toRgba());
    }

    pub static fn fromSrgbaPremultiplied(rgba: [4]u8): Hsva {
        return Hsva.fromColor32(Color32.fromRgbaPremultiplied(rgba[0], rgba[1], rgba[2], rgba[3]));
    }

    pub static fn fromSrgbaUnmultiplied(rgba: [4]u8): Hsva {
        return Hsva.fromColor32(Color32.fromRgbaUnmultiplied(rgba[0], rgba[1], rgba[2], rgba[3]));
    }

    pub fn toOpaque(): Hsva {
        return Hsva{ h: _.h, s: _.s, v: _.v, a: 1.0 };
    }

    pub fn toRgb(): [3]f32 {
        return rgbFromHsv(_.h, _.s, _.v);
    }

    pub fn toSrgb(): [3]u8 {
        const rgb = _.toRgb();
        return [
            gammaU8FromLinearF32(rgb[0]),
            gammaU8FromLinearF32(rgb[1]),
            gammaU8FromLinearF32(rgb[2]),
        ];
    }

    pub fn toRgbaUnmultiplied(): [4]f32 {
        const rgb = _.toRgb();
        return [rgb[0], rgb[1], rgb[2], _.a];
    }

    pub fn toRgbaPremultiplied(): [4]f32 {
        const u = _.toRgbaUnmultiplied();
        if (u[3] < 0.0) {
            return [u[0], u[1], u[2], 0.0];
        }
        return [u[3] * u[0], u[3] * u[1], u[3] * u[2], u[3]];
    }

    pub fn toRgba(): Rgba {
        return Rgba{ channels: _.toRgbaPremultiplied() };
    }

    pub fn toColor32(): Color32 {
        return Color32.fromRgba(_.toRgba());
    }

    pub fn toSrgbaPremultiplied(): [4]u8 {
        return _.toColor32().toArray();
    }

    pub fn toSrgbaUnmultiplied(): [4]u8 {
        const u = _.toRgbaUnmultiplied();
        return [
            gammaU8FromLinearF32(u[0]),
            gammaU8FromLinearF32(u[1]),
            gammaU8FromLinearF32(u[2]),
            linearU8FromLinearF32(@abs(u[3])),
        ];
    }

    pub fn approxEql(other: Hsva, eps: f32): bool {
        return @abs(_.h - other.h) <= eps &&
            @abs(_.s - other.s) <= eps &&
            @abs(_.v - other.v) <= eps &&
            @abs(_.a - other.a) <= eps;
    }
}

// ---------------------------------------------------------------------------
// HsvaGamma (perceptually even gamma-corrected brightness `v`)
// ---------------------------------------------------------------------------

pub struct HsvaGamma {
    pub h: f32,
    pub s: f32,
    pub v: f32,
    pub a: f32,

    pub static fn default(): HsvaGamma {
        return HsvaGamma{ h: 0.0, s: 0.0, v: 0.0, a: 0.0 };
    }

    pub static fn new(h: f32, s: f32, v: f32, a: f32): HsvaGamma {
        return HsvaGamma{ h: h, s: s, v: v, a: a };
    }

    pub static fn fromHsva(hsva: Hsva): HsvaGamma {
        return HsvaGamma{
            h: hsva.h,
            s: hsva.s,
            v: gammaFromLinear(hsva.v),
            a: hsva.a,
        };
    }

    pub static fn fromRgba(rgba: Rgba): HsvaGamma {
        return HsvaGamma.fromHsva(Hsva.fromRgba(rgba));
    }

    pub static fn fromColor32(c: Color32): HsvaGamma {
        return HsvaGamma.fromHsva(Hsva.fromColor32(c));
    }

    pub fn toHsva(): Hsva {
        return Hsva{
            h: _.h,
            s: _.s,
            v: linearFromGamma(_.v),
            a: _.a,
        };
    }

    pub fn toRgba(): Rgba {
        return _.toHsva().toRgba();
    }

    pub fn toColor32(): Color32 {
        return Color32.fromRgba(_.toRgba());
    }
}
