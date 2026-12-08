// Color.js Functional (Tree-Shakeable) API, Space Accessor Views, and Compositing Helpers
// Pure CP port of src/index-fn.js, src/space-accessors.js, src/to.js, src/get.js, src/set.js,
// src/getAll.js, src/setAll.js, src/clone.js, src/equals.js, src/tryColor.js

const std = @import("std");
import {
    Vec2,
    Vec3,
    clamp,
    skipNone,
    isNone,
    constrainAngle,
    vec3,
} from "./math_util.cp";
import { SpaceId } from "./spaces_core.cp";
import { convertCoords, inGamutCoords } from "./convert.cp";
import { DeltaEMethod, DeltaE2000Options, DeltaECMCOptions } from "./delta_e.cp";
import { ContrastMethod } from "./contrast.cp";
import { DEFAULT_GAMUT_EPSILON, GamutOptions } from "./gamut.cp";
import { RangeOptions, StepsOptions, ColorRange } from "./interpolation.cp";
import { ParseError } from "./parse.cp";
import { SerializeOptions } from "./serialize.cp";
import { Color } from "./color.cp";

// ---------------------------------------------------------------------------
// 1. Functional API mirroring `colorjs.io/fn` (src/index-fn.js)
// ---------------------------------------------------------------------------

pub fn parse(css_str: []const u8): Color ! ParseError {
    return try Color.parse(css_str);
}

pub fn tryColor(css_str: []const u8): Color? {
    return Color.tryParse(css_str);
}

pub fn clone(c: Color): Color {
    return c.clone();
}

pub fn equals(c1: Color, c2: Color): bool {
    return c1.equals(c2);
}

pub fn to(c: Color, space: SpaceId): Color {
    return c.to(space);
}

pub fn get(c: Color, space: SpaceId, index: usize): f64 {
    return c.get(space, index);
}

pub fn set(c: *Color, space: SpaceId, index: usize, value: f64) {
    c.set(space, index, value);
}

pub fn getAll(c: Color, space: SpaceId): Vec3 {
    return c.getAll(space);
}

pub fn setAll(c: *Color, space: SpaceId, coords: Vec3) {
    c.coords = convertCoords(coords, space, c.space);
}

pub fn inGamut(c: Color, space: SpaceId): bool {
    return c.inGamut(space);
}

pub fn inGamutEps(c: Color, space: SpaceId, epsilon: f64): bool {
    return c.inGamutEps(space, epsilon);
}

pub fn toGamut(c: Color, opts: GamutOptions): Color {
    return c.toGamut(opts);
}

pub fn deltaE(c1: Color, c2: Color, method: DeltaEMethod): f64 {
    return c1.deltaE(c2, method);
}

pub fn deltaE76(c1: Color, c2: Color): f64 {
    return c1.deltaE76(c2);
}

pub fn deltaE2000(c1: Color, c2: Color): f64 {
    return c1.deltaE2000(c2);
}

pub fn deltaE2000Opts(c1: Color, c2: Color, opts: DeltaE2000Options): f64 {
    return c1.deltaE2000Opts(c2, opts);
}

pub fn deltaECMC(c1: Color, c2: Color): f64 {
    return c1.deltaECMC(c2);
}

pub fn deltaECMCOpts(c1: Color, c2: Color, opts: DeltaECMCOptions): f64 {
    return c1.deltaECMCOpts(c2, opts);
}

pub fn deltaEOK(c1: Color, c2: Color): f64 {
    return c1.deltaEOK(c2);
}

pub fn deltaEOK2(c1: Color, c2: Color): f64 {
    return c1.deltaEOK2(c2);
}

pub fn deltaEITP(c1: Color, c2: Color): f64 {
    return c1.deltaEITP(c2);
}

pub fn deltaEJz(c1: Color, c2: Color): f64 {
    return c1.deltaEJz(c2);
}

pub fn deltaEHCT(c1: Color, c2: Color): f64 {
    return c1.deltaEHCT(c2);
}

pub fn deltaEHelmlab(c1: Color, c2: Color): f64 {
    return c1.deltaEHelmlab(c2);
}

pub fn distance(c1: Color, c2: Color, space: SpaceId): f64 {
    return c1.distance(c2, space);
}

pub fn deltas(c1: Color, c2: Color, space: SpaceId): Vec3 {
    return c1.deltas(c2, space);
}

pub fn getLuminance(c: Color): f64 {
    return c.luminance();
}

pub fn setLuminance(c: *Color, y: f64) {
    c.setLuminance(y);
}

pub fn contrast(bg: Color, fg: Color, method: ContrastMethod): f64 {
    return bg.contrast(fg, method);
}

pub fn contrastWCAG21(c1: Color, c2: Color): f64 {
    return c1.contrastWCAG21(c2);
}

pub fn contrastAPCA(bg: Color, fg: Color): f64 {
    return bg.contrastAPCA(fg);
}

pub fn contrastLstar(c1: Color, c2: Color): f64 {
    return c1.contrastLstar(c2);
}

pub fn contrastMichelson(c1: Color, c2: Color): f64 {
    return c1.contrastMichelson(c2);
}

pub fn contrastWeber(c1: Color, c2: Color): f64 {
    return c1.contrastWeber(c2);
}

pub fn contrastDeltaPhi(c1: Color, c2: Color): f64 {
    return c1.contrastDeltaPhi(c2);
}

pub fn xy(c: Color): Vec2 {
    return c.xy();
}

pub fn uv(c: Color): Vec2 {
    return c.uv();
}

pub fn range(c1: Color, c2: Color, opts: RangeOptions): ColorRange {
    return c1.range(c2, opts);
}

pub fn mix(c1: Color, c2: Color, p: f64, opts: RangeOptions): Color {
    return c1.mix(c2, p, opts);
}

pub fn steps(c1: Color, c2: Color, opts: StepsOptions, allocator: std.mem.Allocator): ([]Color)! {
    return try c1.steps(c2, opts, allocator);
}

pub fn lighten(c: Color, amount: f64): Color {
    return c.lighten(amount);
}

pub fn darken(c: Color, amount: f64): Color {
    return c.darken(amount);
}

pub fn serialize(c: Color, opts: SerializeOptions, allocator: std.mem.Allocator): ([]u8)! {
    return try c.toString(opts, allocator);
}

pub fn serializeBuf(c: Color, opts: SerializeOptions, buf: []u8): []const u8 {
    return c.toStringBuf(opts, buf);
}

// ---------------------------------------------------------------------------
// 2. Typed Space Accessor Structs (src/space-accessors.js)
// ---------------------------------------------------------------------------

pub struct RgbChannels {
    r: f64;
    g: f64;
    b: f64;

    fn toVec3(): Vec3 {
        return vec3(_.r, _.g, _.b);
    }

    static fn fromVec3(v: Vec3): RgbChannels {
        return RgbChannels{ r: v[0], g: v[1], b: v[2] };
    }
}

pub struct HslChannels {
    h: f64;
    s: f64;
    l: f64;

    fn toVec3(): Vec3 {
        return vec3(_.h, _.s, _.l);
    }

    static fn fromVec3(v: Vec3): HslChannels {
        return HslChannels{ h: v[0], s: v[1], l: v[2] };
    }
}

pub struct HwbChannels {
    h: f64;
    w: f64;
    b: f64;

    fn toVec3(): Vec3 {
        return vec3(_.h, _.w, _.b);
    }

    static fn fromVec3(v: Vec3): HwbChannels {
        return HwbChannels{ h: v[0], w: v[1], b: v[2] };
    }
}

pub struct HsvChannels {
    h: f64;
    s: f64;
    v: f64;

    fn toVec3(): Vec3 {
        return vec3(_.h, _.s, _.v);
    }

    static fn fromVec3(v: Vec3): HsvChannels {
        return HsvChannels{ h: v[0], s: v[1], v: v[2] };
    }
}

pub struct LabChannels {
    l: f64;
    a: f64;
    b: f64;

    fn toVec3(): Vec3 {
        return vec3(_.l, _.a, _.b);
    }

    static fn fromVec3(v: Vec3): LabChannels {
        return LabChannels{ l: v[0], a: v[1], b: v[2] };
    }
}

pub struct LchChannels {
    l: f64;
    c: f64;
    h: f64;

    fn toVec3(): Vec3 {
        return vec3(_.l, _.c, _.h);
    }

    static fn fromVec3(v: Vec3): LchChannels {
        return LchChannels{ l: v[0], c: v[1], h: v[2] };
    }
}

pub struct XyzChannels {
    x: f64;
    y: f64;
    z: f64;

    fn toVec3(): Vec3 {
        return vec3(_.x, _.y, _.z);
    }

    static fn fromVec3(v: Vec3): XyzChannels {
        return XyzChannels{ x: v[0], y: v[1], z: v[2] };
    }
}

pub struct HctChannels {
    h: f64;
    c: f64;
    t: f64;

    fn toVec3(): Vec3 {
        return vec3(_.h, _.c, _.t);
    }

    static fn fromVec3(v: Vec3): HctChannels {
        return HctChannels{ h: v[0], c: v[1], t: v[2] };
    }
}

pub fn asSrgb(c: Color): RgbChannels {
    return RgbChannels.fromVec3(c.getAll(.Srgb));
}

pub fn asSrgbLinear(c: Color): RgbChannels {
    return RgbChannels.fromVec3(c.getAll(.SrgbLinear));
}

pub fn asP3(c: Color): RgbChannels {
    return RgbChannels.fromVec3(c.getAll(.P3));
}

pub fn asA98Rgb(c: Color): RgbChannels {
    return RgbChannels.fromVec3(c.getAll(.A98Rgb));
}

pub fn asProPhoto(c: Color): RgbChannels {
    return RgbChannels.fromVec3(c.getAll(.ProPhoto));
}

pub fn asRec2020(c: Color): RgbChannels {
    return RgbChannels.fromVec3(c.getAll(.Rec2020));
}

pub fn asHsl(c: Color): HslChannels {
    return HslChannels.fromVec3(c.getAll(.Hsl));
}

pub fn asHsv(c: Color): HsvChannels {
    return HsvChannels.fromVec3(c.getAll(.Hsv));
}

pub fn asHwb(c: Color): HwbChannels {
    return HwbChannels.fromVec3(c.getAll(.Hwb));
}

pub fn asLab(c: Color): LabChannels {
    return LabChannels.fromVec3(c.getAll(.Lab));
}

pub fn asLabD65(c: Color): LabChannels {
    return LabChannels.fromVec3(c.getAll(.LabD65));
}

pub fn asLch(c: Color): LchChannels {
    return LchChannels.fromVec3(c.getAll(.Lch));
}

pub fn asOklab(c: Color): LabChannels {
    return LabChannels.fromVec3(c.getAll(.Oklab));
}

pub fn asOklch(c: Color): LchChannels {
    return LchChannels.fromVec3(c.getAll(.Oklch));
}

pub fn asXyzD65(c: Color): XyzChannels {
    return XyzChannels.fromVec3(c.getAll(.XyzD65));
}

pub fn asXyzD50(c: Color): XyzChannels {
    return XyzChannels.fromVec3(c.getAll(.XyzD50));
}

pub fn asHct(c: Color): HctChannels {
    return HctChannels.fromVec3(c.getAll(.Hct));
}

// ---------------------------------------------------------------------------
// 3. Porter-Duff Alpha Compositing & Color Harmonies
// ---------------------------------------------------------------------------

/// Porter-Duff `source-over` alpha compositing of `fg` over `bg` in `work_space` (default `Srgb`).
pub fn compositeOver(fg: Color, bg: Color, work_space: SpaceId): Color {
    const fa = clamp(0.0, if (isNone(fg.alpha)) 0.0 else fg.alpha, 1.0);
    const ba = clamp(0.0, if (isNone(bg.alpha)) 0.0 else bg.alpha, 1.0);
    const out_a = fa + ba * (1.0 - fa);
    if (out_a == 0.0) {
        return Color.init(work_space, vec3(0.0, 0.0, 0.0), 0.0);
    }
    const fc = fg.getAll(work_space);
    const bc = bg.getAll(work_space);
    const inv_a = 1.0 / out_a;
    const out_c: Vec3 = [
        (skipNone(fc[0]) * fa + skipNone(bc[0]) * ba * (1.0 - fa)) * inv_a,
        (skipNone(fc[1]) * fa + skipNone(bc[1]) * ba * (1.0 - fa)) * inv_a,
        (skipNone(fc[2]) * fa + skipNone(bc[2]) * ba * (1.0 - fa)) * inv_a,
    ];
    return Color.init(work_space, out_c, out_a);
}

/// Complementary color (180-degree OKLCh hue rotation).
pub fn complement(c: Color): Color {
    return c.rotateHue(180.0);
}

/// Triadic color harmony `[base, +120 deg, +240 deg]` in OKLCh.
pub fn triad(c: Color): [3]Color {
    const out: [3]Color = [c.clone(), c.rotateHue(120.0), c.rotateHue(240.0)];
    return out;
}

/// Analogous color harmony `[-30 deg, base, +30 deg]` in OKLCh.
pub fn analogous(c: Color): [3]Color {
    const out: [3]Color = [c.rotateHue(-30.0), c.clone(), c.rotateHue(30.0)];
    return out;
}

/// Split-complementary color harmony `[base, +150 deg, +210 deg]` in OKLCh.
pub fn splitComplement(c: Color): [3]Color {
    const out: [3]Color = [c.clone(), c.rotateHue(150.0), c.rotateHue(210.0)];
    return out;
}

/// Tetradic color harmony `[base, +90 deg, +180 deg, +270 deg]` in OKLCh.
pub fn tetrad(c: Color): [4]Color {
    const out: [4]Color = [c.clone(), c.rotateHue(90.0), c.rotateHue(180.0), c.rotateHue(270.0)];
    return out;
}

/// Verify whether a color is in gamut of sRGB with default Color.js epsilon.
pub fn isInSrgbGamut(c: Color): bool {
    return inGamutCoords(c.coords, c.space, .Srgb, DEFAULT_GAMUT_EPSILON);
}

/// Normalize a hue angle in degrees to `[0, 360)`.
pub fn normalizeHue(deg: f64): f64 {
    return constrainAngle(deg);
}
