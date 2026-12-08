// Cytoscape Advanced Node Drawing Geometry:
// Pie chart slices, stripe bands, background image fit/contain/cover placement, border/outline offsets, and ghost shadows
// Ported from cytoscape/src/extensions/renderer/canvas/{drawing-nodes, drawing-shapes, drawing-images}.mjs
const std = @import("std");
import { Point, BoundingBox, PI, TWO_PI, HALF_PI } from "./math.cp";
import { RgbaColor } from "./colors.cp";
import { clampF64, absF64 } from "./util.cp";

pub const MAX_PIE_SLICES: usize = 16;

pub struct PieSliceSpec {
    pub percent: f64 = 0.0, // 0..100
    pub color: RgbaColor = RgbaColor{ r: 153, g: 153, b: 153, a: 1.0 },
    pub opacity: f64 = 1.0,
}

pub struct ComputedPieArc {
    pub startAngle: f64,
    pub endAngle: f64,
    pub color: RgbaColor,
    pub opacity: f64,
    pub radius: f64,
}

/// Compute angular start/end arcs for a Cytoscape pie-chart node (`pie-size`, `pie-start-angle`, `pie-1..16-*`).
pub fn computePieNodeArcs(
    allocator: std.mem.Allocator,
    slices: []const PieSliceSpec,
    nodeWidth: f64,
    nodeHeight: f64,
    pieSizeRatio: f64,
    startAngleRad: f64,
): !std.ArrayListUnmanaged(ComputedPieArc) {
    let out = std.ArrayListUnmanaged(ComputedPieArc).empty;
    errdefer out.deinit(allocator);

    const radius = @min(nodeWidth, nodeHeight) * 0.5 * clampF64(pieSizeRatio, 0.0, 1.0);
    if (radius <= 0.0) return out;

    let curAngle = startAngleRad - HALF_PI;
    for (s of slices) {
        if (s.percent <= 0.0) continue;
        const sweep = (clampF64(s.percent, 0.0, 100.0) / 100.0) * TWO_PI;
        try out.append(allocator, ComputedPieArc{
            startAngle: curAngle,
            endAngle: curAngle + sweep,
            color: s.color,
            opacity: clampF64(s.opacity, 0.0, 1.0),
            radius: radius,
        });
        curAngle += sweep;
    }
    return out;
}

/// Compute vertical or horizontal stripe bands for a Cytoscape striped node.
pub struct ComputedStripeBand {
    pub rect: BoundingBox,
    pub color: RgbaColor,
    pub opacity: f64,
}

pub fn computeStripeBands(
    allocator: std.mem.Allocator,
    stripes: []const PieSliceSpec,
    cx: f64,
    cy: f64,
    w: f64,
    h: f64,
    vertical: bool,
): !std.ArrayListUnmanaged(ComputedStripeBand) {
    let out = std.ArrayListUnmanaged(ComputedStripeBand).empty;
    errdefer out.deinit(allocator);

    const x0 = cx - w * 0.5;
    const y0 = cy - h * 0.5;
    let cursor: f64 = 0.0;

    for (s of stripes) {
        if (s.percent <= 0.0) continue;
        const frac = clampF64(s.percent, 0.0, 100.0) / 100.0;
        let rect = BoundingBox.empty();
        if (vertical) {
            const bw = w * frac;
            rect = BoundingBox.fromXYWH(x0 + cursor, y0, bw, h);
            cursor += bw;
        } else {
            const bh = h * frac;
            rect = BoundingBox.fromXYWH(x0, y0 + cursor, w, bh);
            cursor += bh;
        }
        try out.append(allocator, ComputedStripeBand{
            rect: rect,
            color: s.color,
            opacity: clampF64(s.opacity, 0.0, 1.0),
        });
    }
    return out;
}

// ---------------------------------------------------------------------------
// Background Image Fit / Contain / Cover Placement Math
// ---------------------------------------------------------------------------

pub enum BackgroundFitMode {
    None,
    Contain,
    Cover,
}

pub struct ImagePlacement {
    pub dstX: f64,
    pub dstY: f64,
    pub dstW: f64,
    pub dstH: f64,
}

/// Compute destination rectangle for a node background image given `background-fit` (`none`, `contain`, `cover`).
pub fn computeBackgroundImagePlacement(
    nodeCx: f64,
    nodeCy: f64,
    nodeW: f64,
    nodeH: f64,
    imgW: f64,
    imgH: f64,
    fit: BackgroundFitMode,
    posXRatio: f64,
    posYRatio: f64,
): ImagePlacement {
    if (imgW <= 0.0 || imgH <= 0.0 || nodeW <= 0.0 || nodeH <= 0.0) {
        return ImagePlacement{ dstX: nodeCx, dstY: nodeCy, dstW: 0.0, dstH: 0.0 };
    }
    let dw = imgW;
    let dh = imgH;
    switch (fit) {
        BackgroundFitMode.None => {},
        BackgroundFitMode.Contain => {
            const scale = @min(nodeW / imgW, nodeH / imgH);
            dw = imgW * scale;
            dh = imgH * scale;
        },
        BackgroundFitMode.Cover => {
            const scale = @max(nodeW / imgW, nodeH / imgH);
            dw = imgW * scale;
            dh = imgH * scale;
        },
    }
    const left = (nodeCx - nodeW * 0.5) + (nodeW - dw) * clampF64(posXRatio, 0.0, 1.0);
    const top = (nodeCy - nodeH * 0.5) + (nodeH - dh) * clampF64(posYRatio, 0.0, 1.0);
    return ImagePlacement{ dstX: left, dstY: top, dstW: dw, dstH: dh };
}

// ---------------------------------------------------------------------------
// Border Position (inside / center / outside) & Outline Offset Math
// ---------------------------------------------------------------------------

pub enum BorderPosition {
    Center,
    Inside,
    Outside,
}

pub struct BorderGeometry {
    pub drawW: f64,
    pub drawH: f64,
    pub outerW: f64,
    pub outerH: f64,
}

pub fn computeBorderGeometry(w: f64, h: f64, borderWidth: f64, pos: BorderPosition): BorderGeometry {
    const bw = @max(borderWidth, 0.0);
    switch (pos) {
        BorderPosition.Center => return BorderGeometry{
            drawW: w,
            drawH: h,
            outerW: w + bw,
            outerH: h + bw,
        },
        BorderPosition.Inside => return BorderGeometry{
            drawW: @max(w - bw, 0.0),
            drawH: @max(h - bw, 0.0),
            outerW: w,
            outerH: h,
        },
        BorderPosition.Outside => return BorderGeometry{
            drawW: w + bw,
            drawH: h + bw,
            outerW: w + 2.0 * bw,
            outerH: h + 2.0 * bw,
        },
    }
}

/// Apply `background-blacken` (-1.0 brightens toward white, +1.0 darkens toward black).
pub fn applyBackgroundBlacken(c: RgbaColor, blacken: f64): RgbaColor {
    const b = clampF64(blacken, -1.0, 1.0);
    if (absF64(b) < 1e-6) return c;
    if (b > 0.0) {
        const keep = 1.0 - b;
        return RgbaColor{
            r: @as(u8, @intFromFloat(@round(@as(f64, @floatFromInt(c.r)) * keep))),
            g: @as(u8, @intFromFloat(@round(@as(f64, @floatFromInt(c.g)) * keep))),
            b: @as(u8, @intFromFloat(@round(@as(f64, @floatFromInt(c.b)) * keep))),
            a: c.a,
        };
    } else {
        const lift = -b;
        return RgbaColor{
            r: @as(u8, @intFromFloat(@round(@as(f64, @floatFromInt(c.r)) + (255.0 - @as(f64, @floatFromInt(c.r))) * lift))),
            g: @as(u8, @intFromFloat(@round(@as(f64, @floatFromInt(c.g)) + (255.0 - @as(f64, @floatFromInt(c.g))) * lift))),
            b: @as(u8, @intFromFloat(@round(@as(f64, @floatFromInt(c.b)) + (255.0 - @as(f64, @floatFromInt(c.b))) * lift))),
            a: c.a,
        };
    }
}
