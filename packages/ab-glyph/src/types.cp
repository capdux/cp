// Core types for `ab-glyph`: `InvalidFont`, `PxScale`, `PxScaleFactor`, `Rect`, `GlyphId`,
// `Glyph`, `GlyphImage`, `GlyphImageFormat`, `GlyphSvg`, `CodepointIdIter`, `VariationAxis`.
// Ported 1:1 from `ab_glyph/src/err.rs`, `glyph.rs`, `codepoint_ids.rs`, `variable.rs`, `nostd_float.rs`.

const std = @import("std");
import {
    Point,
    point,
    floorF32,
    ceilF32,
    absF32,
    F32_EPSILON,
} from "ab-glyph-rasterizer";

/// Error returned when font bytes cannot be parsed as a valid OpenType/TrueType font.
export enum InvalidFont {
    InvalidFontData,
    InvalidCollectionIndex,
    MissingRequiredTable,
    CorruptTable,
    OutOfMemory,
}

/// Truncate `v` toward zero (mirrors `f32::trunc`).
export fn truncF32(v: f32): f32 {
    return @trunc(v);
}

/// Fractional part of `v` (mirrors `f32::fract`).
export fn fractF32(v: f32): f32 {
    return v - @trunc(v);
}

/// Round `v` to nearest integer, ties away from zero (mirrors `f32::round`).
export fn roundF32(v: f32): f32 {
    return @round(v);
}

/// Pixel scale (pixel-height of text).
/// Mirrors `ab_glyph::PxScale`.
export struct PxScale {
    pub x: f32,
    pub y: f32,

    /// Uniform pixel scale where `x == y == s`.
    pub static fn uniform(s: f32): PxScale {
        return PxScale { x: s, y: s };
    }

    /// Alias for `PxScale.uniform(s)` matching Rust `PxScale::from(f32)`.
    pub static fn from(s: f32): PxScale {
        return PxScale { x: s, y: s };
    }

    /// Returns a `PxScale` with both `x` and `y` rounded to the nearest integer.
    pub fn round(): PxScale {
        return PxScale {
            x: roundF32(_.x),
            y: roundF32(_.y),
        };
    }

    pub fn eql(other: PxScale): bool {
        return _.x == other.x && _.y == other.y;
    }
}

/// 2D scale factors for converting unscaled font units to pixel units.
/// Mirrors `ab_glyph::PxScaleFactor`.
export struct PxScaleFactor {
    pub horizontal: f32,
    pub vertical: f32,

    pub fn eql(other: PxScaleFactor): bool {
        return _.horizontal == other.horizontal && _.vertical == other.vertical;
    }
}

/// A rectangle with top-left corner at `min` and bottom-right corner at `max`.
/// Mirrors `ab_glyph::Rect`.
export struct Rect {
    pub min: Point,
    pub max: Point,

    pub static fn zero(): Rect {
        return Rect {
            min: point(0.0, 0.0),
            max: point(0.0, 0.0),
        };
    }

    pub fn width(): f32 {
        return _.max.x - _.min.x;
    }

    pub fn height(): f32 {
        return _.max.y - _.min.y;
    }

    pub fn eql(other: Rect): bool {
        return _.min.x == other.min.x && _.min.y == other.min.y
            && _.max.x == other.max.x && _.max.y == other.max.y;
    }
}

/// Glyph identifier within a font (`0` is `.notdef`).
/// Mirrors `ab_glyph::GlyphId`.
export struct GlyphId {
    pub id: u16,

    pub static fn new(raw: u16): GlyphId {
        return GlyphId { id: raw };
    }

    /// Construct a `Glyph` with given `scale` and `position`.
    pub fn withScaleAndPosition(scale: PxScale, position: Point): Glyph {
        return Glyph {
            id: _,
            scale: scale,
            position: position,
        };
    }

    /// Construct a `Glyph` with uniform pixel `scale` and `position`.
    pub fn withUniformScaleAndPosition(scale: f32, position: Point): Glyph {
        return Glyph {
            id: _,
            scale: PxScale.from(scale),
            position: position,
        };
    }

    /// Construct a `Glyph` with given `scale` at `point(0.0, 0.0)`.
    pub fn withScale(scale: PxScale): Glyph {
        return _.withScaleAndPosition(scale, point(0.0, 0.0));
    }

    /// Construct a `Glyph` with uniform pixel `scale` at `point(0.0, 0.0)`.
    pub fn withUniformScale(scale: f32): Glyph {
        return _.withScaleAndPosition(PxScale.from(scale), point(0.0, 0.0));
    }

    pub fn eql(other: GlyphId): bool {
        return _.id == other.id;
    }
}

/// A glyph with pixel scale and baseline position.
/// Mirrors `ab_glyph::Glyph`.
export struct Glyph {
    pub id: GlyphId,
    pub scale: PxScale,
    pub position: Point,

    pub fn eql(other: Glyph): bool {
        return _.id.eql(other.id) && _.scale.eql(other.scale)
            && _.position.x == other.position.x && _.position.y == other.position.y;
    }
}

/// Valid formats for a pre-rendered `GlyphImage`.
/// Mirrors `ab_glyph::GlyphImageFormat`.
export enum GlyphImageFormat {
    Png,
    BitmapMono,
    BitmapMonoPacked,
    BitmapGray2,
    BitmapGray2Packed,
    BitmapGray4,
    BitmapGray4Packed,
    BitmapGray8,
    BitmapPremulBgra32,
}

/// A pre-rendered raster image of a glyph (v2 layout).
/// Mirrors `ab_glyph::v2::GlyphImage`.
export struct GlyphImage {
    pub origin: Point,
    pub width: u16,
    pub height: u16,
    pub pixels_per_em: u16,
    pub data: []const u8,
    pub format: GlyphImageFormat,
}

/// Raw SVG glyph document covering `[start_glyph_id, end_glyph_id]`.
/// Mirrors `ab_glyph::GlyphSvg`.
export struct GlyphSvg {
    pub data: []const u8,
    pub start_glyph_id: GlyphId,
    pub end_glyph_id: GlyphId,
}

/// A `(GlyphId, codepoint)` pair yielded by `CodepointIdIter`.
export struct CodepointIdPair {
    pub glyph_id: GlyphId,
    pub codepoint: u21,
}

/// Iterator over distinct `(GlyphId, codepoint)` pairs in a font's Unicode `cmap`.
/// Mirrors `ab_glyph::CodepointIdIter`.
export struct CodepointIdIter {
    pub pairs: std.ArrayList(CodepointIdPair),
    pub index: usize,

    pub static fn empty(): CodepointIdIter {
        return CodepointIdIter {
            pairs: .empty,
            index: 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.pairs.deinit(alloc);
    }

    pub fn next(*_): CodepointIdPair? {
        if (_.index >= _.pairs.items.len) return null;
        const item = _.pairs.items[_.index];
        _.index += 1;
        return item;
    }

    pub fn len(): usize {
        return _.pairs.items.len - _.index;
    }
}

/// Design variation axis metadata from a variable font's `fvar` table.
/// Mirrors `ab_glyph::VariationAxis`.
export struct VariationAxis {
    pub tag: [4]u8,
    pub name: ([]u8)?,
    pub min_value: f32,
    pub default_value: f32,
    pub max_value: f32,
    pub hidden: bool,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (n := _.name) {
            unsafe { alloc.free(n); }
            _.name = null;
        }
    }
}

/// Helper for comparing 4-byte OpenType tags.
export fn tagEql(a: [4]u8, b: [4]u8): bool {
    return a[0] == b[0] && a[1] == b[1] && a[2] == b[2] && a[3] == b[3];
}
