// High-level single-step anti-aliased glyph rasterization (`RasterizedGlyph`,
// `rasterizeGlyph`) combining `head`/`hhea`/`hmtx` metrics, unified CFF/CFF2/glyf/VARC
// outline extraction, and analytic scanline coverage into a Strict-RAII `OwnedBytes`
// alpha mask.

const std = @import("std");
import { OwnedBytes } from "cap:col";
import { GlyphId } from "../../font-types/src/index.cp";
import { FontRef } from "../../read-fonts/src/index.cp";
import { Size, LocationRef } from "./instance.cp";
import { Metrics } from "./metrics.cp";
import { OutlineGlyphCollection } from "./outline/mod.cp";
import { OutlinePen, DrawSettings } from "./outline/path.cp";
import { Rasterizer } from "./outline/raster.cp";

// ============================================================================
// RasterizedGlyph — Strict-RAII Alpha Mask + Scaled Font Metrics
// ============================================================================

/// Single-step rasterized glyph bitmap and scaled horizontal/vertical metrics.
///
/// `pixels` stores an 8-bit anti-aliased alpha coverage mask (`0..255`) in
/// top-down row-major order with length `width * height`. For empty glyphs
/// (such as whitespace), `width == 0`, `height == 0`, and `pixels.isEmpty()`.
pub struct RasterizedGlyph {
    pub pixels: OwnedBytes,
    pub width: u32,
    pub height: u32,
    /// Horizontal placement offset from pen origin to left bitmap edge (pixels).
    pub offset_x: i32,
    /// Vertical placement offset from baseline to top bitmap edge (Y-up pixels).
    pub offset_y: i32,
    /// Scaled horizontal advance width in pixels.
    pub advance_px: f32,
    /// Scaled font ascender in pixels.
    pub ascent_px: f32,
    /// Scaled font descender in pixels (typically negative).
    pub descent_px: f32,

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.pixels.~init();
    }

    /// Returns true if the glyph produced no inked pixels (`width == 0 || height == 0`).
    pub fn isEmpty(): bool {
        return _.width == 0 || _.height == 0 || _.pixels.isEmpty();
    }

    /// Returns the alpha coverage byte `[0..255]` at top-down `(x, y)`.
    pub fn coverageAt(x: u32, y: u32): u8 {
        if (x >= _.width || y >= _.height) return 0;
        const idx = @as(usize, y) * @as(usize, _.width) + @as(usize, x);
        const slice = _.pixels.asSlice();
        if (idx >= slice.len) return 0;
        return slice[idx];
    }

    /// Counts the number of non-zero (covered) pixels in the alpha mask.
    pub fn coveredPixelCount(): usize {
        let count: usize = 0;
        for (px of _.pixels.asSlice()) {
            if (px > 0) count += 1;
        }
        return count;
    }

    /// Computes total alpha coverage sum across all pixels.
    pub fn totalCoverage(): u64 {
        let sum: u64 = 0;
        for (px of _.pixels.asSlice()) {
            sum += @as(u64, px);
        }
        return sum;
    }
}

// ============================================================================
// rasterizeGlyph — Single-Step Font Outline Extraction & Rasterization
// ============================================================================

/// Extracts and rasterizes glyph `gid` from `font` at `font_size_px` into a
/// Strict-RAII `RasterizedGlyph` (supporting CFF v1, CFF2, TrueType `glyf`,
/// and `VARC` outlines).
///
/// Computes `scale = font_size_px / units_per_em`, `advance_px`, `ascent_px`,
/// and `descent_px` from `head`/`hhea`/`hmtx` (with `Metrics` fallback).
/// Empty glyphs (e.g. space) return `width = 0, height = 0` with valid metrics.
pub fn rasterizeGlyph(
    alloc: std.mem.Allocator,
    font: &FontRef,
    gid: u16,
    font_size_px: f32,
): RasterizedGlyph! {
    const fontVal = font.*;
    const glyphId = GlyphId.new(gid);

    // 1. Read head / hhea / hmtx to compute scale, ascent, descent, and advance.
    let upem: u16 = 0;
    if (head := fontVal.head() catch null) {
        upem = head.unitsPerEm();
    }
    if (upem == 0) {
        upem = fontVal.unitsPerEm();
    }
    const scale: f32 = if (upem > 0 && font_size_px > 0.0)
        font_size_px / @as(f32, @floatFromInt(upem))
    else
        0.0;

    let ascentPx: f32 = 0.0;
    let descentPx: f32 = 0.0;
    if (hhea := fontVal.hhea() catch null) {
        ascentPx = @as(f32, @floatFromInt(hhea.ascender().toI16())) * scale;
        descentPx = @as(f32, @floatFromInt(hhea.descender().toI16())) * scale;
    }
    if (ascentPx == 0.0 && descentPx == 0.0 && font_size_px > 0.0) {
        const globalMetrics = Metrics.new(fontVal, Size.new(font_size_px), LocationRef.defaultVal());
        ascentPx = globalMetrics.ascent;
        descentPx = globalMetrics.descent;
    }

    let advancePx: f32 = 0.0;
    let hasHmtxAdvance = false;
    if (hmtx := fontVal.hmtx() catch null) {
        if (adv := hmtx.advance(glyphId)) {
            advancePx = @as(f32, @floatFromInt(adv)) * scale;
            hasHmtxAdvance = true;
        }
    }

    if (font_size_px <= 0.0) {
        return RasterizedGlyph {
            .pixels = OwnedBytes.init(alloc),
            .width = 0,
            .height = 0,
            .offset_x = 0,
            .offset_y = 0,
            .advance_px = advancePx,
            .ascent_px = ascentPx,
            .descent_px = descentPx,
        };
    }

    // 2. Extract outline via OutlineGlyphCollection (CFF v1 / CFF2 / glyf / VARC).
    const outlines = OutlineGlyphCollection.new(fontVal);
    const outlineGlyphOpt = outlines.get(glyphId);
    if (outlineGlyphOpt == null) {
        return RasterizedGlyph {
            .pixels = OwnedBytes.init(alloc),
            .width = 0,
            .height = 0,
            .offset_x = 0,
            .offset_y = 0,
            .advance_px = advancePx,
            .ascent_px = ascentPx,
            .descent_px = descentPx,
        };
    }
    const outlineGlyph = outlineGlyphOpt.?;

    let pen = OutlinePen.init(alloc);
    defer pen.deinit();

    const settings = DrawSettings.unhinted(Size.new(font_size_px), LocationRef.defaultVal());
    const adj = outlineGlyph.draw(alloc, settings, *pen)?;
    if (!hasHmtxAdvance) {
        if (adjAdv := adj.advanceWidth) {
            advancePx = adjAdv;
        }
    }

    // 3. Rasterize pen commands into tightly fitted anti-aliased alpha mask.
    const maskOpt = Rasterizer.rasterizePen(alloc, pen)?;
    if (maskOpt == null) {
        return RasterizedGlyph {
            .pixels = OwnedBytes.init(alloc),
            .width = 0,
            .height = 0,
            .offset_x = 0,
            .offset_y = 0,
            .advance_px = advancePx,
            .ascent_px = ascentPx,
            .descent_px = descentPx,
        };
    }
    let mask = maskOpt.?;
    defer mask.deinit();

    let pixels = OwnedBytes.fromSlice(alloc, mask.pixels)?;
    return RasterizedGlyph {
        .pixels = move pixels,
        .width = mask.width,
        .height = mask.height,
        .offset_x = mask.left,
        .offset_y = mask.top,
        .advance_px = advancePx,
        .ascent_px = ascentPx,
        .descent_px = descentPx,
    };
}
