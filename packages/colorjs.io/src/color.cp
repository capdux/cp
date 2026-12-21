// Color.js High-Level Color Value Type and Ergonomic API
// Pure CP port of src/color.js, src/clone.js, src/equals.js, src/to.js, src/get.js, src/set.js

const std = @import("std");
import {
    Vec2,
    Vec3,
    clamp,
    approxEq,
    approxEqVec3,
    isNone,
    vec3,
} from "./math_util.cp";
import { xyzToXy, xyzToUv } from "./cat.cp";
import { SpaceId, SpaceInfo, getSpaceInfo, resolveCoordRef } from "./spaces_core.cp";
import { convertCoords, toXyzD65, inGamutCoords, getCoordInSpace, setCoordInSpace } from "./convert.cp";
import {
    DeltaEMethod,
    DeltaE2000Options,
    DeltaECMCOptions,
    deltaECoords,
    deltaE76Coords,
    deltaE2000Coords,
    deltaE2000CoordsOpts,
    deltaECMCCoords,
    deltaECMCCoordsOpts,
    deltaEOKCoords,
    deltaEOK2Coords,
    deltaEITPCoords,
    deltaEJzCoords,
    deltaEHCTCoords,
    deltaEHelmlabCoords,
    distanceCoords,
    deltasCoords,
} from "./delta_e.cp";
import {
    ContrastMethod,
    getLuminanceCoords,
    setLuminanceCoords,
    contrastCoords,
    contrastWCAG21Coords,
    contrastAPCACoords,
    contrastLstarCoords,
    contrastMichelsonCoords,
    contrastWeberCoords,
    contrastDeltaPhiCoords,
} from "./contrast.cp";
import {
    DEFAULT_GAMUT_EPSILON,
    GamutOptions,
    toGamutCoords,
} from "./gamut.cp";
import {
    PlainColor,
    RangeOptions,
    StepsOptions,
    ColorRange,
    createRange,
    mixPlain,
    stepsPlain,
    lightenPlain,
    darkenPlain,
    saturatePlain,
    rotateHuePlain,
    invertPlain,
} from "./interpolation.cp";
import { ParseError, parseColor, tryParseColor } from "./parse.cp";
import { SerializeOptions, serializeColorBuf, serializeColor } from "./serialize.cp";

/// Value-type representation of a Color in any of the 54 built-in ColorSpaces.
pub struct Color {
    space: SpaceId;
    coords: Vec3;
    alpha: f64;

    // -----------------------------------------------------------------------
    // Constructors
    // -----------------------------------------------------------------------

    static fn init(space: SpaceId, coords: Vec3, alpha: f64): Color {
        const a = if (isNone(alpha)) alpha else clamp(0.0, alpha, 1.0);
        return Color{ space: space, coords: coords, alpha: a };
    }

    static fn initOpaque(space: SpaceId, coords: Vec3): Color {
        return Color{ space: space, coords: coords, alpha: 1.0 };
    }

    static fn fromPlain(p: PlainColor): Color {
        return Color.init(p.space, p.coords, p.alpha);
    }

    static fn fromSrgb(r: f64, g: f64, b: f64): Color {
        return Color{ space: .Srgb, coords: vec3(r, g, b), alpha: 1.0 };
    }

    static fn fromSrgbAlpha(r: f64, g: f64, b: f64, a: f64): Color {
        return Color.init(.Srgb, vec3(r, g, b), a);
    }

    static fn fromSrgb8(r: u8, g: u8, b: u8): Color {
        return Color{
            space: .Srgb,
            coords: vec3(f64(r) / 255.0, f64(g) / 255.0, f64(b) / 255.0),
            alpha: 1.0,
        };
    }

    static fn parse(css_str: []const u8): Color ! ParseError {
        const parsed = try parseColor(css_str);
        return Color{
            space: parsed.space,
            coords: parsed.coords,
            alpha: parsed.alpha,
        };
    }

    static fn tryParse(css_str: []const u8): Color? {
        if (parsed := tryParseColor(css_str)) {
            return Color{
                space: parsed.space,
                coords: parsed.coords,
                alpha: parsed.alpha,
            };
        }
        return null;
    }

    // -----------------------------------------------------------------------
    // Inspection, Cloning, and Equality
    // -----------------------------------------------------------------------

    fn clone(): Color {
        return Color{ space: _.space, coords: _.coords, alpha: _.alpha };
    }

    fn toPlain(): PlainColor {
        return PlainColor{ space: _.space, coords: _.coords, alpha: _.alpha };
    }

    fn spaceInfo(): SpaceInfo {
        return getSpaceInfo(_.space);
    }

    fn equals(other: Color): bool {
        if (_.space != other.space) return false;
        return approxEqVec3(_.coords, other.coords, 0.0) && approxEq(_.alpha, other.alpha, 0.0);
    }

    fn approxEquals(other: Color, eps: f64): bool {
        const other_c = if (other.space == _.space) other.coords else convertCoords(other.coords, other.space, _.space);
        return approxEqVec3(_.coords, other_c, eps) && approxEq(_.alpha, other.alpha, eps);
    }

    // -----------------------------------------------------------------------
    // Space Conversion & Coordinate Accessors
    // -----------------------------------------------------------------------

    fn to(target: SpaceId): Color {
        if (_.space == target) return _.clone();
        return Color{
            space: target,
            coords: convertCoords(_.coords, _.space, target),
            alpha: _.alpha,
        };
    }

    fn toInPlace(*_, target: SpaceId) {
        if (_.space == target) return;
        _.coords = convertCoords(_.coords, _.space, target);
        _.space = target;
    }

    fn getAll(target: SpaceId): Vec3 {
        return convertCoords(_.coords, _.space, target);
    }

    fn get(target: SpaceId, index: usize): f64 {
        return getCoordInSpace(_.coords, _.space, target, index);
    }

    fn set(*_, target: SpaceId, index: usize, value: f64) {
        _.coords = setCoordInSpace(_.coords, _.space, target, index, value);
    }

    fn getByRef(ref_str: []const u8): f64? {
        if (cr := resolveCoordRef(ref_str, _.space)) {
            return getCoordInSpace(_.coords, _.space, cr.space, cr.index);
        }
        return null;
    }

    fn setByRef(*_, ref_str: []const u8, value: f64): bool {
        if (cr := resolveCoordRef(ref_str, _.space)) {
            _.coords = setCoordInSpace(_.coords, _.space, cr.space, cr.index, value);
            return true;
        }
        return false;
    }

    // -----------------------------------------------------------------------
    // Gamut Checking & Gamut Mapping
    // -----------------------------------------------------------------------

    fn inGamut(target: SpaceId): bool {
        return inGamutCoords(_.coords, _.space, target, DEFAULT_GAMUT_EPSILON);
    }

    fn inGamutEps(target: SpaceId, epsilon: f64): bool {
        return inGamutCoords(_.coords, _.space, target, epsilon);
    }

    fn toGamut(opts: GamutOptions): Color {
        return Color{
            space: _.space,
            coords: toGamutCoords(_.coords, _.space, opts),
            alpha: _.alpha,
        };
    }

    fn toGamutInPlace(*_, opts: GamutOptions) {
        _.coords = toGamutCoords(_.coords, _.space, opts);
    }

    // -----------------------------------------------------------------------
    // Luminance & Chromaticity
    // -----------------------------------------------------------------------

    fn luminance(): f64 {
        return getLuminanceCoords(_.coords, _.space);
    }

    fn setLuminance(*_, y: f64) {
        _.coords = setLuminanceCoords(_.coords, _.space, y);
    }

    fn xy(): Vec2 {
        return xyzToXy(toXyzD65(_.coords, _.space));
    }

    fn uv(): Vec2 {
        return xyzToUv(toXyzD65(_.coords, _.space));
    }

    // -----------------------------------------------------------------------
    // Delta E & Distance
    // -----------------------------------------------------------------------

    fn deltaE(other: Color, method: DeltaEMethod): f64 {
        return deltaECoords(_.coords, _.space, other.coords, other.space, method);
    }

    fn deltaE76(other: Color): f64 {
        return deltaE76Coords(_.coords, _.space, other.coords, other.space);
    }

    fn deltaE2000(other: Color): f64 {
        return deltaE2000Coords(_.coords, _.space, other.coords, other.space);
    }

    fn deltaE2000Opts(other: Color, opts: DeltaE2000Options): f64 {
        return deltaE2000CoordsOpts(_.coords, _.space, other.coords, other.space, opts);
    }

    fn deltaECMC(other: Color): f64 {
        return deltaECMCCoords(_.coords, _.space, other.coords, other.space);
    }

    fn deltaECMCOpts(other: Color, opts: DeltaECMCOptions): f64 {
        return deltaECMCCoordsOpts(_.coords, _.space, other.coords, other.space, opts);
    }

    fn deltaEOK(other: Color): f64 {
        return deltaEOKCoords(_.coords, _.space, other.coords, other.space);
    }

    fn deltaEOK2(other: Color): f64 {
        return deltaEOK2Coords(_.coords, _.space, other.coords, other.space);
    }

    fn deltaEITP(other: Color): f64 {
        return deltaEITPCoords(_.coords, _.space, other.coords, other.space);
    }

    fn deltaEJz(other: Color): f64 {
        return deltaEJzCoords(_.coords, _.space, other.coords, other.space);
    }

    fn deltaEHCT(other: Color): f64 {
        return deltaEHCTCoords(_.coords, _.space, other.coords, other.space);
    }

    fn deltaEHelmlab(other: Color): f64 {
        return deltaEHelmlabCoords(_.coords, _.space, other.coords, other.space);
    }

    fn distance(other: Color, space: SpaceId): f64 {
        return distanceCoords(_.coords, _.space, other.coords, other.space, space);
    }

    fn deltas(other: Color, space: SpaceId): Vec3 {
        return deltasCoords(_.coords, _.space, other.coords, other.space, space);
    }

    // -----------------------------------------------------------------------
    // Contrast (6 algorithms)
    // -----------------------------------------------------------------------

    fn contrast(other: Color, method: ContrastMethod): f64 {
        return contrastCoords(_.coords, _.space, other.coords, other.space, method);
    }

    fn contrastWCAG21(other: Color): f64 {
        return contrastWCAG21Coords(_.coords, _.space, other.coords, other.space);
    }

    fn contrastAPCA(foreground: Color): f64 {
        return contrastAPCACoords(_.coords, _.space, foreground.coords, foreground.space);
    }

    fn contrastLstar(other: Color): f64 {
        return contrastLstarCoords(_.coords, _.space, other.coords, other.space);
    }

    fn contrastMichelson(other: Color): f64 {
        return contrastMichelsonCoords(_.coords, _.space, other.coords, other.space);
    }

    fn contrastWeber(other: Color): f64 {
        return contrastWeberCoords(_.coords, _.space, other.coords, other.space);
    }

    fn contrastDeltaPhi(other: Color): f64 {
        return contrastDeltaPhiCoords(_.coords, _.space, other.coords, other.space);
    }

    // -----------------------------------------------------------------------
    // Interpolation, Mixing, Steps, and Variations
    // -----------------------------------------------------------------------

    fn range(other: Color, opts: RangeOptions): ColorRange {
        return createRange(_.toPlain(), other.toPlain(), opts);
    }

    fn mix(other: Color, p: f64, opts: RangeOptions): Color {
        return Color.fromPlain(mixPlain(_.toPlain(), other.toPlain(), p, opts));
    }

    fn steps(other: Color, opts: StepsOptions, allocator: std.mem.Allocator): ([]Color)! {
        const plain_stops = try stepsPlain(_.toPlain(), other.toPlain(), opts, allocator);
        defer { unsafe { allocator.free(plain_stops); } }
        let out = try unsafe { allocator.alloc(Color, plain_stops.len) };
        let i: usize = 0;
        while (i < plain_stops.len) : (i += 1) {
            out[i] = Color.fromPlain(plain_stops[i]);
        }
        return out;
    }

    fn lighten(amount: f64): Color {
        return Color.fromPlain(lightenPlain(_.toPlain(), amount));
    }

    fn darken(amount: f64): Color {
        return Color.fromPlain(darkenPlain(_.toPlain(), amount));
    }

    fn saturate(amount: f64): Color {
        return Color.fromPlain(saturatePlain(_.toPlain(), amount));
    }

    fn rotateHue(degrees: f64): Color {
        return Color.fromPlain(rotateHuePlain(_.toPlain(), degrees));
    }

    fn invert(): Color {
        return Color.fromPlain(invertPlain(_.toPlain()));
    }

    // -----------------------------------------------------------------------
    // Serialization
    // -----------------------------------------------------------------------

    fn toStringBuf(opts: SerializeOptions, buf: []u8): []const u8 {
        return serializeColorBuf(_.space, _.coords, _.alpha, opts, buf);
    }

    fn toString(opts: SerializeOptions, allocator: std.mem.Allocator): ([]u8)! {
        return try serializeColor(_.space, _.coords, _.alpha, opts, allocator);
    }

    fn toHex(buf: []u8): []const u8 {
        return serializeColorBuf(_.space, _.coords, _.alpha, SerializeOptions{ format: .Hex }, buf);
    }
}
