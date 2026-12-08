// Global font metrics (`Metrics`, `DecorationMetrics`) and per-glyph metrics (`GlyphMetrics`).
//
// Ported from `skrifa::metrics` (crates.io/skrifa@0.50.0).

const std = @import("std");
import {
    Tag,
    Fixed,
    F2Dot14,
    GlyphId,
    GlyphId16,
    BoundingBoxF32,
    BoundingBoxI32,
} from "../../font-types/src/index.cp";
import {
    FontRef,
    Head,
    Maxp,
    Hhea,
    Hmtx,
    Vhea,
    Vmtx,
    Os2,
    SelectionFlags,
    Post,
    Loca,
    Glyf,
    Glyph,
    Hvar,
    Vvar,
    Mvar,
    MvarTags,
    Gvar,
    FloatItemDelta,
} from "../../read-fonts/src/index.cp";
import { Size, LocationRef } from "./instance.cp";

// ============================================================================
// BoundingBox Alias
// ============================================================================

/// Axis-aligned bounding box in floating-point coordinates (font units or pixels).
pub const BoundingBox = BoundingBoxF32;

// ============================================================================
// DecorationMetrics
// ============================================================================

/// Metrics for a text decoration (underline or strikeout).
pub struct DecorationMetrics {
    /// Offset to the top of the decoration from the baseline.
    offset: f32,
    /// Thickness of the decoration stroke.
    thickness: f32,

    /// Creates a new `DecorationMetrics`.
    pub static fn new(offset: f32, thickness: f32): DecorationMetrics {
        return DecorationMetrics {
            .offset = offset,
            .thickness = thickness,
        };
    }

    /// Scales the decoration metrics by `scale`.
    pub fn scaled(scale: f32): DecorationMetrics {
        return DecorationMetrics {
            .offset = _.offset * scale,
            .thickness = _.thickness * scale,
        };
    }

    /// Exact equality check.
    pub fn eql(other: DecorationMetrics): bool {
        return _.offset == other.offset and _.thickness == other.thickness;
    }
}

// ============================================================================
// Metrics — Global Font Metrics
// ============================================================================

/// Metrics for a text face at a given `Size` and `LocationRef`.
///
/// Reflects the exact `skrifa::metrics::Metrics` resolution order:
/// - `unitsPerEm` and `bounds` from `head`
/// - `glyphCount` from `maxp`
/// - `ascent`, `descent`, `leading` from `OS/2` (if `USE_TYPO_METRICS` is set)
///   or `hhea` (falling back to `OS/2` winAscent/winDescent if hhea is zero)
/// - `capHeight`, `xHeight`, `averageWidth`, `maxWidth`, `strikeout` from `OS/2`
/// - `italicAngle`, `isMonospace`, `underline` from `post`
/// - Variable font deltas applied from `MVAR` when `location` is non-default.
pub struct Metrics {
    /// Number of font design units per em unit.
    unitsPerEm: u16,
    /// Number of glyphs in the font.
    glyphCount: u16,
    /// True if the font is monospace (`post.isFixedPitch != 0`).
    isMonospace: bool,
    /// Italic angle in counter-clockwise degrees from the vertical.
    italicAngle: f32,
    /// Distance from the baseline to the top of the alignment box.
    ascent: f32,
    /// Distance from the baseline to the bottom of the alignment box (typically negative).
    descent: f32,
    /// Recommended additional spacing between lines.
    leading: f32,
    /// Distance from the baseline to the top of a typical English capital.
    capHeight: f32?,
    /// Distance from the baseline to the top of the lowercase "x".
    xHeight: f32?,
    /// Average width of all non-empty glyphs in the font.
    averageWidth: f32?,
    /// Maximum advance width of all glyphs in the font.
    maxWidth: f32?,
    /// Union of minimum bounding boxes for all glyphs.
    bounds: BoundingBox?,
    /// Metrics for an underline decoration.
    underline: DecorationMetrics?,
    /// Metrics for a strikeout decoration.
    strikeout: DecorationMetrics?,

    /// Computes global font metrics for `font` at the specified `size` and `location`.
    pub static fn new(font: FontRef, size: Size, location: LocationRef): Metrics {
        const headOpt: Head? = font.head() catch null;
        const maxpOpt: Maxp? = font.maxp() catch null;
        const hheaOpt: Hhea? = font.hhea() catch null;
        const os2Opt: Os2? = font.os2() catch null;
        const postOpt: Post? = font.post() catch null;
        const mvarOpt: Mvar? = font.mvar() catch null;

        let upem: u16 = 0;
        let boundsVal: BoundingBox? = null;
        if (head := headOpt) {
            upem = head.unitsPerEm();
            boundsVal = BoundingBox {
                .xMin = @as(f32, @floatFromInt(head.xMin())),
                .yMin = @as(f32, @floatFromInt(head.yMin())),
                .xMax = @as(f32, @floatFromInt(head.xMax())),
                .yMax = @as(f32, @floatFromInt(head.yMax())),
            };
        }

        const scale: f32 = size.linearScale(upem);
        const coords = location.effectiveCoords();

        let glyphCountVal: u16 = 0;
        if (maxp := maxpOpt) {
            glyphCountVal = maxp.numGlyphs();
        }

        let isMono = false;
        let italicAngleVal: f32 = 0.0;
        let underlineVal: DecorationMetrics? = null;
        if (post := postOpt) {
            isMono = post.isMonospace();
            italicAngleVal = @floatCast(post.italicAngle().toF64());
            underlineVal = DecorationMetrics {
                .offset = @as(f32, @floatFromInt(post.underlinePosition().toI16())),
                .thickness = @as(f32, @floatFromInt(post.underlineThickness().toI16())),
            };
        }

        let ascentVal: f32 = 0.0;
        let descentVal: f32 = 0.0;
        let leadingVal: f32 = 0.0;
        let capHeightVal: f32? = null;
        let xHeightVal: f32? = null;
        let avgWidthVal: f32? = null;
        let maxWidthVal: f32? = null;
        let strikeoutVal: DecorationMetrics? = null;

        let useTypo = false;
        if (os2 := os2Opt) {
            useTypo = os2.fsSelection().contains(SelectionFlags.USE_TYPO_METRICS);
            if (os2.xAvgCharWidth() != 0) {
                avgWidthVal = @as(f32, @floatFromInt(os2.xAvgCharWidth()));
            }
            if (ch := os2.sCapHeight()) {
                capHeightVal = @as(f32, @floatFromInt(ch));
            }
            if (xh := os2.sxHeight()) {
                xHeightVal = @as(f32, @floatFromInt(xh));
            }
            strikeoutVal = DecorationMetrics {
                .offset = @as(f32, @floatFromInt(os2.yStrikeoutPosition())),
                .thickness = @as(f32, @floatFromInt(os2.yStrikeoutSize())),
            };
            if (useTypo) {
                ascentVal = @as(f32, @floatFromInt(os2.sTypoAscender()));
                descentVal = @as(f32, @floatFromInt(os2.sTypoDescender()));
                leadingVal = @as(f32, @floatFromInt(os2.sTypoLineGap()));
            }
        }

        if (hhea := hheaOpt) {
            if (hhea.advanceWidthMax().toU16() != 0) {
                maxWidthVal = @as(f32, @floatFromInt(hhea.advanceWidthMax().toU16()));
            }
            if (!useTypo) {
                ascentVal = @as(f32, @floatFromInt(hhea.ascender().toI16()));
                descentVal = @as(f32, @floatFromInt(hhea.descender().toI16()));
                leadingVal = @as(f32, @floatFromInt(hhea.lineGap().toI16()));
            }
        }

        // Fallback to OS/2 win metrics if both ascent and descent are still zero
        if (ascentVal == 0.0 and descentVal == 0.0) {
            if (os2 := os2Opt) {
                if (os2.sTypoAscender() != 0 or os2.sTypoDescender() != 0) {
                    ascentVal = @as(f32, @floatFromInt(os2.sTypoAscender()));
                    descentVal = @as(f32, @floatFromInt(os2.sTypoDescender()));
                    leadingVal = @as(f32, @floatFromInt(os2.sTypoLineGap()));
                } else {
                    ascentVal = @as(f32, @floatFromInt(os2.usWinAscent()));
                    descentVal = -@as(f32, @floatFromInt(os2.usWinDescent()));
                }
            }
        }

        // Apply MVAR deltas when variation coordinates are active
        if (coords.len > 0) {
            if (mvar := mvarOpt) {
                if (d := mvar.metricDeltaExact(MvarTags.HORIZONTAL_ASCENDER, coords)) {
                    ascentVal += d.toF32();
                }
                if (d := mvar.metricDeltaExact(MvarTags.HORIZONTAL_DESCENDER, coords)) {
                    descentVal += d.toF32();
                }
                if (d := mvar.metricDeltaExact(MvarTags.HORIZONTAL_LINE_GAP, coords)) {
                    leadingVal += d.toF32();
                }
                if (ch := capHeightVal) {
                    if (d := mvar.metricDeltaExact(MvarTags.CAP_HEIGHT, coords)) {
                        capHeightVal = ch + d.toF32();
                    }
                }
                if (xh := xHeightVal) {
                    if (d := mvar.metricDeltaExact(MvarTags.X_HEIGHT, coords)) {
                        xHeightVal = xh + d.toF32();
                    }
                }
                if (ul := underlineVal) {
                    let ulOff = ul.offset;
                    let ulThick = ul.thickness;
                    if (d := mvar.metricDeltaExact(MvarTags.UNDERLINE_OFFSET, coords)) {
                        ulOff += d.toF32();
                    }
                    if (d := mvar.metricDeltaExact(MvarTags.UNDERLINE_SIZE, coords)) {
                        ulThick += d.toF32();
                    }
                    underlineVal = DecorationMetrics.new(ulOff, ulThick);
                }
                if (so := strikeoutVal) {
                    let soOff = so.offset;
                    let soThick = so.thickness;
                    if (d := mvar.metricDeltaExact(MvarTags.STRIKEOUT_OFFSET, coords)) {
                        soOff += d.toF32();
                    }
                    if (d := mvar.metricDeltaExact(MvarTags.STRIKEOUT_SIZE, coords)) {
                        soThick += d.toF32();
                    }
                    strikeoutVal = DecorationMetrics.new(soOff, soThick);
                }
            }
        }

        // Apply linear scale factor
        if (scale != 1.0) {
            ascentVal *= scale;
            descentVal *= scale;
            leadingVal *= scale;
            if (ch := capHeightVal) capHeightVal = ch * scale;
            if (xh := xHeightVal) xHeightVal = xh * scale;
            if (aw := avgWidthVal) avgWidthVal = aw * scale;
            if (mw := maxWidthVal) maxWidthVal = mw * scale;
            if (b := boundsVal) {
                boundsVal = BoundingBox {
                    .xMin = b.xMin * scale,
                    .yMin = b.yMin * scale,
                    .xMax = b.xMax * scale,
                    .yMax = b.yMax * scale,
                };
            }
            if (ul := underlineVal) underlineVal = ul.scaled(scale);
            if (so := strikeoutVal) strikeoutVal = so.scaled(scale);
        }

        return Metrics {
            .unitsPerEm = upem,
            .glyphCount = glyphCountVal,
            .isMonospace = isMono,
            .italicAngle = italicAngleVal,
            .ascent = ascentVal,
            .descent = descentVal,
            .leading = leadingVal,
            .capHeight = capHeightVal,
            .xHeight = xHeightVal,
            .averageWidth = avgWidthVal,
            .maxWidth = maxWidthVal,
            .bounds = boundsVal,
            .underline = underlineVal,
            .strikeout = strikeoutVal,
        };
    }

    /// Returns total line height (`ascent - descent + leading`).
    pub fn lineHeight(): f32 {
        return _.ascent - _.descent + _.leading;
    }
}

// ============================================================================
// GlyphMetrics — Per-Glyph Metrics
// ============================================================================

/// Glyph-specific metrics for a font at a given `Size` and `LocationRef`.
pub struct GlyphMetrics {
    font: FontRef,
    sizeVal: Size,
    locationVal: LocationRef,
    unitsPerEmVal: u16,
    scaleVal: f32,
    hmtxOpt: Hmtx?,
    vmtxOpt: Vmtx?,
    hvarOpt: Hvar?,
    vvarOpt: Vvar?,
    locaOpt: Loca?,
    glyfOpt: Glyf?,
    gvarOpt: Gvar?,

    /// Creates a new `GlyphMetrics` instance for `font` at `sizeArg` and `locationArg`.
    pub static fn new(font: FontRef, sizeArg: Size, locationArg: LocationRef): GlyphMetrics {
        const upem = font.unitsPerEm();
        return GlyphMetrics {
            .font = font,
            .sizeVal = sizeArg,
            .locationVal = locationArg,
            .unitsPerEmVal = upem,
            .scaleVal = sizeArg.linearScale(upem),
            .hmtxOpt = font.hmtx() catch null,
            .vmtxOpt = font.vmtx() catch null,
            .hvarOpt = font.hvar() catch null,
            .vvarOpt = font.vvar() catch null,
            .locaOpt = font.loca() catch null,
            .glyfOpt = font.glyf() catch null,
            .gvarOpt = font.gvar() catch null,
        };
    }

    /// Returns the number of font design units per em unit.
    pub fn unitsPerEm(): u16 {
        return _.unitsPerEmVal;
    }

    /// Returns the size for which these metrics were constructed.
    pub fn size(): Size {
        return _.sizeVal;
    }

    /// Returns the variation location for which these metrics were constructed.
    pub fn location(): LocationRef {
        return _.locationVal;
    }

    /// Returns the linear scale factor (`ppem / unitsPerEm`, or `1.0` if unscaled).
    pub fn scale(): f32 {
        return _.scaleVal;
    }

    /// Returns the advance width for the given glyph ID, or `null` if unavailable.
    ///
    /// Applies `HVAR` deltas when variation coordinates are non-default.
    pub fn advanceWidth(gid: GlyphId): f32? {
        const hmtx = _.hmtxOpt orelse return null;
        const baseAdv = hmtx.advance(gid) orelse return null;
        let adv: f32 = @as(f32, @floatFromInt(baseAdv));
        const coords = _.locationVal.effectiveCoords();
        if (coords.len > 0) {
            if (hvar := _.hvarOpt) {
                if (d := hvar.advanceWidthDelta(gid, coords)) {
                    adv += d.toF32();
                }
            }
        }
        return adv * _.scaleVal;
    }

    /// Returns the left side bearing (LSB) for the given glyph ID, or `null` if unavailable.
    ///
    /// Applies `HVAR` LSB deltas when variation coordinates are non-default.
    pub fn leftSideBearing(gid: GlyphId): f32? {
        const hmtx = _.hmtxOpt orelse return null;
        const baseLsb = hmtx.sideBearing(gid) orelse return null;
        let lsb: f32 = @as(f32, @floatFromInt(baseLsb));
        const coords = _.locationVal.effectiveCoords();
        if (coords.len > 0) {
            if (hvar := _.hvarOpt) {
                if (d := hvar.lsbDelta(gid, coords)) {
                    lsb += d.toF32();
                }
            }
        }
        return lsb * _.scaleVal;
    }

    /// Returns the vertical advance height for the given glyph ID, or `null` if no `vmtx`.
    pub fn advanceHeight(gid: GlyphId): f32? {
        const vmtx = _.vmtxOpt orelse return null;
        const baseAdv = vmtx.advance(gid) orelse return null;
        let adv: f32 = @as(f32, @floatFromInt(baseAdv));
        const coords = _.locationVal.effectiveCoords();
        if (coords.len > 0) {
            if (vvar := _.vvarOpt) {
                if (d := vvar.advanceHeightDelta(gid, coords)) {
                    adv += d.toF32();
                }
            }
        }
        return adv * _.scaleVal;
    }

    /// Returns the top side bearing (TSB) for the given glyph ID, or `null` if no `vmtx`.
    pub fn topSideBearing(gid: GlyphId): f32? {
        const vmtx = _.vmtxOpt orelse return null;
        const baseTsb = vmtx.sideBearing(gid) orelse return null;
        let tsb: f32 = @as(f32, @floatFromInt(baseTsb));
        const coords = _.locationVal.effectiveCoords();
        if (coords.len > 0) {
            if (vvar := _.vvarOpt) {
                if (d := vvar.tsbDelta(gid, coords)) {
                    tsb += d.toF32();
                }
            }
        }
        return tsb * _.scaleVal;
    }

    /// Returns the bounding box of `gid` from the `glyf` table, scaled by `scale`.
    /// Returns an empty `0..0` box for empty TrueType glyphs (like space), or `null`
    /// if the font has no `glyf`/`loca` tables or `gid` is out of range.
    pub fn bounds(gid: GlyphId): BoundingBox? {
        const loca = _.locaOpt orelse return null;
        const glyf = _.glyfOpt orelse return null;
        const range = loca.getRange(gid) orelse return null;
        if (range.isEmpty()) {
            return BoundingBox {
                .xMin = 0.0,
                .yMin = 0.0,
                .xMax = 0.0,
                .yMax = 0.0,
            };
        }
        const g = glyf.glyphAtRange(range) catch return null;
        return BoundingBox {
            .xMin = @as(f32, @floatFromInt(g.xMin())) * _.scaleVal,
            .yMin = @as(f32, @floatFromInt(g.yMin())) * _.scaleVal,
            .xMax = @as(f32, @floatFromInt(g.xMax())) * _.scaleVal,
            .yMax = @as(f32, @floatFromInt(g.yMax())) * _.scaleVal,
        };
    }

    /// Returns the unscaled advance width as a `u16` directly from `hmtx`.
    pub fn unscaledAdvanceWidth(gid: GlyphId): u16? {
        const hmtx = _.hmtxOpt orelse return null;
        return hmtx.advance(gid);
    }

    /// Returns the unscaled left side bearing as an `i16` directly from `hmtx`.
    pub fn unscaledLeftSideBearing(gid: GlyphId): i16? {
        const hmtx = _.hmtxOpt orelse return null;
        return hmtx.sideBearing(gid);
    }
}
