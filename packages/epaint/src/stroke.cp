// packages/epaint/src/stroke.cp — Stroke, StrokeKind, and PathStroke (epaint::stroke)
const std = @import("std");
import {
    Pos2,
    Rect,
    lerpF32,
    roundToPixelsF32,
    roundRectToPixels,
    roundRectToPixelCenter,
    canonicalF32Bits,
} from "../../emath/src/index.cp";
import { Color32 } from "../../ecolor/src/index.cp";
import { ColorMode, ColorUvFn } from "./color.cp";

/// Describes the width and color of a line.
///
/// The default stroke is the same as `Stroke.NONE`.
pub struct Stroke {
    width: f32 = 0.0,
    color: Color32 = Color32.TRANSPARENT,

    /// Same as `Stroke.default()`.
    pub const NONE: Stroke = Stroke{
        width: 0.0,
        color: Color32.TRANSPARENT,
    };

    /// Default stroke (NONE).
    pub static fn default(): Stroke {
        return Stroke.NONE;
    }

    /// Construct a new stroke with given width and color.
    pub static fn new(width: f32, color: Color32): Stroke {
        return Stroke{
            width: width,
            color: color,
        };
    }

    /// Equality comparison.
    pub fn eq(other: Stroke): bool {
        return _.width == other.width && _.color.eql(other.color);
    }

    /// True if width is zero/negative or color is transparent.
    pub fn isEmpty(): bool {
        return _.width <= 0.0 || _.color.eql(Color32.TRANSPARENT);
    }

    /// Interpolate the width (linearly) and color (in gamma space) towards `other`.
    /// `t = 0` gives self, `t = 1` gives other.
    pub fn lerp(other: Stroke, t: f32): Stroke {
        return Stroke{
            width: lerpF32(_.width, other.width, t),
            color: _.color.lerpToGamma(other.color, t),
        };
    }

    /// For vertical or horizontal lines: round the stroke center to produce a sharp, pixel-aligned line.
    pub fn roundCenterToPixel(pixels_per_point: f32, coord: *f32) {
        const pixel_size = 1.0 / pixels_per_point;
        if (_.width <= pixel_size || isNearestIntegerOdd(pixels_per_point * _.width)) {
            coord.* = roundCoordToPixelCenter(coord.*, pixels_per_point);
        } else {
            coord.* = roundToPixelsF32(coord.*, pixels_per_point);
        }
    }

    /// Round a rectangle to produce sharp pixel-aligned stroke edges.
    pub fn roundRectToPixel(pixels_per_point: f32, rect: *Rect) {
        const pixel_size = 1.0 / pixels_per_point;
        const w = _.width;
        if (w <= 0.0) {
            rect.* = roundRectToPixels(rect.*, pixels_per_point);
        } else if (w <= pixel_size || isNearestIntegerOdd(pixels_per_point * w)) {
            rect.* = roundRectToPixelCenter(rect.*, pixels_per_point);
        } else {
            rect.* = roundRectToPixels(rect.*, pixels_per_point);
        }
    }

    /// Compute a hash value for this stroke.
    pub fn hash(): u64 {
        const w_bits: u64 = u64(canonicalF32Bits(_.width));
        const c_bits: u64 = u64(_.color.r())
            | (u64(_.color.g()) << 8)
            | (u64(_.color.b()) << 16)
            | (u64(_.color.a()) << 24);
        return (w_bits << 32) ^ c_bits;
    }
}

/// Describes how the stroke of a shape should be painted relative to the shape boundary.
pub enum StrokeKind {
    /// The stroke should be painted entirely inside of the shape.
    Inside,
    /// The stroke should be painted right on the edge of the shape, half inside and half outside.
    Middle,
    /// The stroke should be painted entirely outside of the shape.
    Outside,

    pub fn eq(other: StrokeKind): bool {
        return _ == other;
    }
}

/// Describes the width, color mode, and placement kind of paths.
pub struct PathStroke {
    width: f32 = 0.0,
    color: ColorMode = ColorMode.Solid(Color32.TRANSPARENT),
    kind: StrokeKind = .Middle,

    /// Empty stroke constant.
    pub const NONE: PathStroke = PathStroke{
        width: 0.0,
        color: ColorMode.Solid(Color32.TRANSPARENT),
        kind: .Middle,
    };

    /// Default path stroke (NONE).
    pub static fn default(): PathStroke {
        return PathStroke.NONE;
    }

    /// Construct a new solid-color `PathStroke` with `StrokeKind.Middle`.
    pub static fn new(width: f32, color: Color32): PathStroke {
        return PathStroke{
            width: width,
            color: ColorMode.solid(color),
            kind: .Middle,
        };
    }

    /// Construct a new `PathStroke` with a UV color callback.
    pub static fn newUv(width: f32, callback: ColorUvFn): PathStroke {
        return PathStroke{
            width: width,
            color: ColorMode.uv(callback),
            kind: .Middle,
        };
    }

    /// Convert from a `Stroke` to a `PathStroke`.
    pub static fn fromStroke(value: Stroke): PathStroke {
        if (value.isEmpty()) {
            return PathStroke.NONE;
        }
        return PathStroke{
            width: value.width,
            color: ColorMode.solid(value.color),
            kind: .Middle,
        };
    }

    /// Return a copy with the specified `StrokeKind`.
    pub fn withKind(kind: StrokeKind): PathStroke {
        return PathStroke{
            width: _.width,
            color: _.color,
            kind: kind,
        };
    }

    /// Set the stroke to be painted right on the edge of the shape.
    pub fn middle(): PathStroke {
        return _.withKind(.Middle);
    }

    /// Set the stroke to be painted entirely outside of the shape.
    pub fn outside(): PathStroke {
        return _.withKind(.Outside);
    }

    /// Set the stroke to be painted entirely inside of the shape.
    pub fn inside(): PathStroke {
        return _.withKind(.Inside);
    }

    /// True if width is zero/negative or color is solid transparent.
    pub fn isEmpty(): bool {
        return _.width <= 0.0 || _.color.isTransparent();
    }

    /// Equality comparison.
    pub fn eq(other: PathStroke): bool {
        return _.width == other.width && _.color.eq(other.color) && _.kind == other.kind;
    }
}

/// Returns true if the nearest integer to `x` is odd.
pub fn isNearestIntegerOdd(x: f32): bool {
    const v = x * 0.5 + 0.25;
    const fract = v - @floor(v);
    return fract > 0.5;
}

/// Round a 1D logical coordinate to the nearest physical pixel center.
pub fn roundCoordToPixelCenter(coord: f32, pixels_per_point: f32): f32 {
    return (@floor(coord * pixels_per_point) + 0.5) / pixels_per_point;
}
