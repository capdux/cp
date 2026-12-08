// Extended font metrics, vertical metrics, caret metrics, and device-table
// queries (`VerticalMetrics`, `CaretMetrics`, `GaspBehavior`, `FontSummary`).
//
// Companion to `skrifa::metrics` reusing `read-fonts` tables (`vhea`, `vmtx`,
// `VORG`, `gasp`, `hdmx`, `LTSH`, `OS/2`, `head`).

const std = @import("std");
import { GlyphId, GlyphId16 } from "../../font-types/src/index.cp";
import {
    FontRef,
    Head,
    Hhea,
    Vhea,
    Vmtx,
    Vorg,
    Os2,
    Post,
    Gasp,
    GaspRangeBehavior,
    Hdmx,
    Ltsh,
    Mvar,
    MvarTags,
} from "../../read-fonts/src/index.cp";
import { Size, LocationRef } from "./instance.cp";
import { Attributes } from "./attribute.cp";
import { Metrics } from "./metrics.cp";

// ============================================================================
// VerticalMetrics
// ============================================================================

/// Global vertical typography metrics derived from `vhea` and `VORG` tables,
/// scaled by `Size` and adjusted by `MVAR` vertical tags when variable.
pub struct VerticalMetrics {
    ascent: f32,
    descent: f32,
    lineGap: f32,
    advanceHeightMax: f32,
    defaultVertOriginY: f32?,
    hasVhea: bool,

    pub static fn new(font: FontRef, size: Size, location: LocationRef): VerticalMetrics {
        const upem = font.unitsPerEm();
        const scale = size.linearScale(upem);
        const coords = location.effectiveCoords();

        let res = VerticalMetrics {
            .ascent = 0.0,
            .descent = 0.0,
            .lineGap = 0.0,
            .advanceHeightMax = 0.0,
            .defaultVertOriginY = null,
            .hasVhea = false,
        };

        const vheaOpt: Vhea? = font.vhea() catch null;
        if (vhea := vheaOpt) {
            res.hasVhea = true;
            res.ascent = @as(f32, @floatFromInt(vhea.ascender().toI16()));
            res.descent = @as(f32, @floatFromInt(vhea.descender().toI16()));
            res.lineGap = @as(f32, @floatFromInt(vhea.lineGap().toI16()));
            res.advanceHeightMax = @as(f32, @floatFromInt(vhea.advanceHeightMax().toU16()));
        }

        const vorgOpt: Vorg? = font.vorg() catch null;
        if (vorg := vorgOpt) {
            res.defaultVertOriginY = @as(f32, @floatFromInt(vorg.defaultVertOriginY())) * scale;
        }

        if (coords.len > 0 and res.hasVhea) {
            const mvarOpt: Mvar? = font.mvar() catch null;
            if (mvar := mvarOpt) {
                if (d := mvar.metricDeltaExact(MvarTags.VERTICAL_ASCENDER, coords)) {
                    res.ascent += d.toF32();
                }
                if (d := mvar.metricDeltaExact(MvarTags.VERTICAL_DESCENDER, coords)) {
                    res.descent += d.toF32();
                }
                if (d := mvar.metricDeltaExact(MvarTags.VERTICAL_LINE_GAP, coords)) {
                    res.lineGap += d.toF32();
                }
            }
        }

        res.ascent *= scale;
        res.descent *= scale;
        res.lineGap *= scale;
        res.advanceHeightMax *= scale;
        return res;
    }

    /// Queries the vertical origin Y for `gid` from `VORG` (scaled by `size`),
    /// falling back to `defaultVertOriginY` if `gid` has no explicit override.
    pub static fn glyphVertOriginY(font: FontRef, gid: GlyphId, size: Size): f32? {
        const vorg = font.vorg() catch return null;
        const gid16 = gid.toGlyphId16() orelse return null;
        const raw = vorg.verticalOriginY(gid16);
        const scale = size.linearScale(font.unitsPerEm());
        return @as(f32, @floatFromInt(raw)) * scale;
    }
}

// ============================================================================
// CaretMetrics
// ============================================================================

/// Cursor / caret slope and offset metrics from `hhea` (or `vhea`).
pub struct CaretMetrics {
    slopeRise: i16,
    slopeRun: i16,
    offset: f32,

    /// Extracts horizontal caret metrics from `hhea` (with `MVAR` deltas if variable).
    pub static fn horizontal(font: FontRef, size: Size, location: LocationRef): CaretMetrics? {
        const hhea = font.hhea() catch return null;
        const scale = size.linearScale(font.unitsPerEm());
        let rise: i16 = hhea.caretSlopeRise();
        let run: i16 = hhea.caretSlopeRun();
        let off: f32 = @as(f32, @floatFromInt(hhea.caretOffset()));

        const coords = location.effectiveCoords();
        if (coords.len > 0) {
            const mvarOpt: Mvar? = font.mvar() catch null;
            if (mvar := mvarOpt) {
                if (d := mvar.metricDeltaExact(MvarTags.HORIZONTAL_CARET_RISE, coords)) {
                    rise +%= @as(i16, @intFromFloat(@round(d.toF32())));
                }
                if (d := mvar.metricDeltaExact(MvarTags.HORIZONTAL_CARET_RUN, coords)) {
                    run +%= @as(i16, @intFromFloat(@round(d.toF32())));
                }
                if (d := mvar.metricDeltaExact(MvarTags.HORIZONTAL_CARET_OFFSET, coords)) {
                    off += d.toF32();
                }
            }
        }

        return CaretMetrics {
            .slopeRise = rise,
            .slopeRun = run,
            .offset = off * scale,
        };
    }

    /// Returns the caret slant angle in degrees (0.0 for vertical caret).
    pub fn angleDegrees(): f32 {
        if (_.slopeRise == 0 and _.slopeRun == 0) return 0.0;
        const rad = std.math.atan2(@as(f32, @floatFromInt(_.slopeRun)), @as(f32, @floatFromInt(_.slopeRise)));
        return rad * (180.0 / std.math.pi);
    }
}

// ============================================================================
// GaspRecommendation — Grid-Fitting & Smoothing Policy at a Given PPEM
// ============================================================================

/// Grid-fitting and anti-aliasing recommendation from the `gasp` table.
pub struct GaspRecommendation {
    gridFit: bool,
    doGray: bool,
    symmetricGridFit: bool,
    symmetricSmoothing: bool,
    hasGaspTable: bool,

    /// Queries the `gasp` table of `font` for `ppem`. If the font has no `gasp`
    /// table, returns a default recommendation (`gridFit = true, doGray = true`).
    pub static fn forPpem(font: FontRef, ppem: u16): GaspRecommendation {
        const gaspOpt: Gasp? = font.gasp() catch null;
        const gasp = gaspOpt orelse {
            return GaspRecommendation {
                .gridFit = true,
                .doGray = true,
                .symmetricGridFit = false,
                .symmetricSmoothing = true,
                .hasGaspTable = false,
            };
        };
        if (beh := gasp.behaviorForPpem(ppem)) {
            return GaspRecommendation {
                .gridFit = beh.gridfit(),
                .doGray = beh.doGray(),
                .symmetricGridFit = beh.symmetricGridfit(),
                .symmetricSmoothing = beh.symmetricSmoothing(),
                .hasGaspTable = true,
            };
        }
        return GaspRecommendation {
            .gridFit = false,
            .doGray = true,
            .symmetricGridFit = false,
            .symmetricSmoothing = true,
            .hasGaspTable = true,
        };
    }
}

// ============================================================================
// FontSummary — High-Level Inspection Snapshot
// ============================================================================

/// Compact summary of a font's tables, metrics, variation axes, and capabilities.
pub struct FontSummary {
    unitsPerEm: u16,
    glyphCount: u16,
    tableCount: usize,
    isVariable: bool,
    axisCount: usize,
    hasGlyf: bool,
    hasCff: bool,
    hasCff2: bool,
    hasColr: bool,
    hasBitmap: bool,
    hasVarc: bool,
    attributes: Attributes,

    pub static fn inspect(font: FontRef): FontSummary {
        const fvarOpt = font.fvar() catch null;
        const axesLen: usize = if (fv := fvarOpt) fv.numAxes() else 0;
        const hasSbix = (font.sbix() catch null) != null;
        const hasCbdt = (font.cblc() catch null) != null;
        const hasEbdt = (font.eblc() catch null) != null;

        return FontSummary {
            .unitsPerEm = font.unitsPerEm(),
            .glyphCount = font.glyphCount(),
            .tableCount = font.tableDirectory.numTables(),
            .isVariable = axesLen > 0,
            .axisCount = axesLen,
            .hasGlyf = (font.glyf() catch null) != null,
            .hasCff = (font.cff() catch null) != null,
            .hasCff2 = (font.cff2() catch null) != null,
            .hasColr = (font.colr() catch null) != null,
            .hasBitmap = hasSbix or hasCbdt or hasEbdt,
            .hasVarc = (font.varc() catch null) != null,
            .attributes = Attributes.fromFont(font),
        };
    }
}
