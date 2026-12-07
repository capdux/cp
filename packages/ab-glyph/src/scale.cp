// `PxScaleFont<F>`: a font paired with a `PxScale`, providing pixel-scaled metrics & glyph helpers.
// Ported 1:1 from `ab_glyph/src/scale.rs`.

const std = @import("std");
import {
    PxScale,
    PxScaleFactor,
    Rect,
    GlyphId,
    Glyph,
    CodepointIdIter,
} from "./types.cp";
import { OutlinedGlyph } from "./outlined.cp";

/// A font paired with an associated `PxScale`.
/// Mirrors `ab_glyph::PxScaleFont<F>` and `ab_glyph::ScaleFont<F>`.
export fn PxScaleFont(comptime F: type): type {
    return struct {
        pub font_val: F,
        pub scale_val: PxScale,

        /// Construct a new `PxScaleFont`.
        pub static fn new(font_in: F, scale_in: PxScale): @This() {
            const Self = @This();
            return Self {
                font_val: font_in,
                scale_val: scale_in,
            };
        }

        /// Return a copy with its pixel scale replaced by `new_scale`.
        pub fn withScale(new_scale: PxScale): @This() {
            const Self = @This();
            return Self {
                font_val: _.font_val,
                scale_val: new_scale,
            };
        }

        /// Return a copy with a uniform pixel scale `s`.
        pub fn withUniformScale(s: f32): @This() {
            return _.withScale(PxScale.from(s));
        }

        /// Returns the pixel scale associated with this font.
        pub fn scale(): PxScale {
            return _.scale_val;
        }

        /// Returns the underlying font.
        pub fn font(): F {
            return _.font_val;
        }

        /// Scale factor for horizontal unscaled font units.
        pub fn hScaleFactor(): f32 {
            return _.scale_val.x / _.font_val.heightUnscaled();
        }

        /// Scale factor for vertical unscaled font units.
        pub fn vScaleFactor(): f32 {
            return _.scale_val.y / _.font_val.heightUnscaled();
        }

        /// Combined 2D `PxScaleFactor`.
        pub fn scaleFactor(): PxScaleFactor {
            return PxScaleFactor {
                horizontal: _.hScaleFactor(),
                vertical: _.vScaleFactor(),
            };
        }

        /// Pixel-scaled ascent.
        pub fn ascent(): f32 {
            return _.vScaleFactor() * _.font_val.ascentUnscaled();
        }

        /// Pixel-scaled descent.
        pub fn descent(): f32 {
            return _.vScaleFactor() * _.font_val.descentUnscaled();
        }

        /// Pixel-scaled height (`ascent - descent`, equal to `scale.y`).
        pub fn height(): f32 {
            return _.scale_val.y;
        }

        /// Pixel-scaled line gap.
        pub fn lineGap(): f32 {
            return _.vScaleFactor() * _.font_val.lineGapUnscaled();
        }

        /// Look up a `GlyphId` for Unicode codepoint `c`.
        pub fn glyphId(c: u21): GlyphId {
            return _.font_val.glyphId(c);
        }

        /// Construct a `Glyph` for `c` with this font's pixel scale at `point(0.0, 0.0)`.
        pub fn scaledGlyph(c: u21): Glyph {
            return _.font_val.glyphId(c).withScale(_.scale_val);
        }

        /// Pixel-scaled horizontal advance for `id`.
        pub fn hAdvance(id: GlyphId): f32 {
            return _.hScaleFactor() * _.font_val.hAdvanceUnscaled(id);
        }

        /// Pixel-scaled horizontal left side bearing for `id`.
        pub fn hSideBearing(id: GlyphId): f32 {
            return _.hScaleFactor() * _.font_val.hSideBearingUnscaled(id);
        }

        /// Pixel-scaled vertical advance for `id`.
        pub fn vAdvance(id: GlyphId): f32 {
            return _.vScaleFactor() * _.font_val.vAdvanceUnscaled(id);
        }

        /// Pixel-scaled vertical top side bearing for `id`.
        pub fn vSideBearing(id: GlyphId): f32 {
            return _.vScaleFactor() * _.font_val.vSideBearingUnscaled(id);
        }

        /// Pixel-scaled kerning between `first` and `second`.
        pub fn kern(first: GlyphId, second: GlyphId): f32 {
            return _.hScaleFactor() * _.font_val.kernUnscaled(first, second);
        }

        /// Layout bounds of `glyph` (uses `glyph.scale`).
        pub fn glyphBounds(glyph: Glyph): Rect {
            return _.font_val.glyphBounds(glyph);
        }

        /// Number of glyphs in this font.
        pub fn glyphCount(): usize {
            return _.font_val.glyphCount();
        }

        /// Iterator over distinct `(GlyphId, codepoint)` pairs.
        pub fn codepointIds(alloc: std.mem.Allocator): CodepointIdIter {
            return _.font_val.codepointIds(alloc);
        }

        /// Compute glyph outline ready for drawing.
        pub fn outlineGlyph(alloc: std.mem.Allocator, glyph: Glyph): OutlinedGlyph? {
            return _.font_val.outlineGlyph(alloc, glyph);
        }
    };
}
