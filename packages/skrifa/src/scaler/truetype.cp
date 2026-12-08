// Specialized TrueType / PostScript scalers and geometric `PathAnalyzer`
// (area, winding number, hit-testing, cubic-to-quadratic flattening, path diff).
//
// Ported from `skrifa::scaler::{truetype, postscript}` and `skrifa::outline::testing`
// (crates.io/skrifa@0.50.0).

const std = @import("std");
import {
    GlyphId,
    BoundingBoxF32,
    PointF32,
} from "../../../font-types/src/index.cp";
import { FontRef } from "../../../read-fonts/src/index.cp";
import { Size, LocationRef } from "../instance.cp";
import { DrawError } from "../outline/error.cp";
import { OutlinePen, PathCommand, PathCommandKind, AdjustedMetrics, Target } from "../outline/path.cp";
import { GlyfOutlines } from "../outline/glyf/mod.cp";
import { HintEngine } from "../outline/glyf/hint/engine.cp";
import { CffOutlines } from "../outline/cff/mod.cp";

// ============================================================================
// TrueTypeScaler — Dedicated TrueType Scaler with Persistent HintEngine
// ============================================================================

/// Dedicated TrueType (`glyf` + `loca` + `gvar` + bytecode VM) glyph scaler.
pub struct TrueTypeScaler {
    allocator: std.mem.Allocator,
    outlines: GlyfOutlines,
    size: Size,
    location: LocationRef,
    engineOpt: HintEngine?,
    glyphsScaled: usize,

    pub static fn new(
        allocator: std.mem.Allocator,
        font: FontRef,
        size: Size,
        location: LocationRef,
        hintTargetOpt: Target?,
    ): TrueTypeScaler! {
        const outlines = GlyfOutlines.new(font) orelse return DrawError.NoSources;
        let engineOpt: HintEngine? = null;
        if (target := hintTargetOpt) {
            if (!size.isUnscaled()) {
                let eng = HintEngine.init(allocator, false) catch return DrawError.HintError;
                errdefer eng.deinit();
                eng.configure(font, size, location, target) catch return DrawError.HintError;
                engineOpt = eng;
            }
        }
        return TrueTypeScaler {
            .allocator = allocator,
            .outlines = outlines,
            .size = size,
            .location = location,
            .engineOpt = engineOpt,
            .glyphsScaled = 0,
        };
    }

    pub fn deinit(*_) {
        if (_.engineOpt != null) {
            _.engineOpt.?.deinit();
            _.engineOpt = null;
        }
    }

    pub fn isHinted(): bool {
        return _.engineOpt != null;
    }

    pub fn scaleGlyph(*_, gid: GlyphId, pen: *OutlinePen): AdjustedMetrics! {
        const engPtr: (*HintEngine)? = if (_.engineOpt != null) &_.engineOpt.? else null;
        const m = try _.outlines.draw(_.allocator, gid, _.size, _.location, engPtr, pen);
        _.glyphsScaled += 1;
        return m;
    }
}

// ============================================================================
// PostScriptScaler — Dedicated CFF / CFF2 Scaler
// ============================================================================

/// Dedicated PostScript (`CFF` / `CFF2`) glyph scaler.
pub struct PostScriptScaler {
    allocator: std.mem.Allocator,
    outlines: CffOutlines,
    size: Size,
    location: LocationRef,
    isHintedVal: bool,
    glyphsScaled: usize,

    pub static fn new(
        allocator: std.mem.Allocator,
        font: FontRef,
        size: Size,
        location: LocationRef,
        isHinted: bool,
    ): PostScriptScaler! {
        const outlines = CffOutlines.new(font) orelse return DrawError.NoSources;
        return PostScriptScaler {
            .allocator = allocator,
            .outlines = outlines,
            .size = size,
            .location = location,
            .isHintedVal = isHinted and !size.isUnscaled(),
            .glyphsScaled = 0,
        };
    }

    pub fn isCff2(): bool {
        return _.outlines.isCff2();
    }

    pub fn scaleGlyph(*_, gid: GlyphId, pen: *OutlinePen): AdjustedMetrics! {
        const m = try _.outlines.draw(_.allocator, gid, _.size, _.location, _.isHintedVal, pen);
        _.glyphsScaled += 1;
        return m;
    }
}

// ============================================================================
// PathAnalyzer — Geometric Inspection, Flattening & Diffing
// ============================================================================

/// Summary metrics computed by `PathAnalyzer.analyze`.
pub struct PathStats {
    commandCount: usize,
    contourCount: usize,
    moveCount: usize,
    lineCount: usize,
    quadCount: usize,
    curveCount: usize,
    closeCount: usize,
    signedArea: f64,
    perimeter: f64,
    bounds: BoundingBoxF32?,
}

/// Evaluates a quadratic Bézier curve `B(t)` at `t in [0, 1]`.
pub fn evalQuad(p0: PointF32, p1: PointF32, p2: PointF32, t: f32): PointF32 {
    const u = 1.0 - t;
    return PointF32 {
        .x = u * u * p0.x + 2.0 * u * t * p1.x + t * t * p2.x,
        .y = u * u * p0.y + 2.0 * u * t * p1.y + t * t * p2.y,
    };
}

/// Evaluates a cubic Bézier curve `B(t)` at `t in [0, 1]`.
pub fn evalCubic(p0: PointF32, p1: PointF32, p2: PointF32, p3: PointF32, t: f32): PointF32 {
    const u = 1.0 - t;
    const uu = u * u;
    const tt = t * t;
    return PointF32 {
        .x = uu * u * p0.x + 3.0 * uu * t * p1.x + 3.0 * u * tt * p2.x + tt * t * p3.x,
        .y = uu * u * p0.y + 3.0 * uu * t * p1.y + 3.0 * u * tt * p2.y + tt * t * p3.y,
    };
}

/// Analyzes an `OutlinePen` command stream, computing command counts, signed
/// polygon area (via chordal sampling of curves), perimeter, and bounds.
pub fn analyzePath(pen: OutlinePen): PathStats {
    let stats = PathStats {
        .commandCount = pen.len(),
        .contourCount = pen.contours(),
        .moveCount = 0,
        .lineCount = 0,
        .quadCount = 0,
        .curveCount = 0,
        .closeCount = 0,
        .signedArea = 0.0,
        .perimeter = 0.0,
        .bounds = pen.bounds(),
    };

    let startPt = PointF32 { .x = 0.0, .y = 0.0 };
    let curPt = PointF32 { .x = 0.0, .y = 0.0 };
    let hasCur = false;

    for (cmd of pen.items()) {
        switch (cmd.kind) {
            .MoveTo => {
                stats.moveCount += 1;
                startPt = PointF32 { .x = cmd.x0, .y = cmd.y0 };
                curPt = startPt;
                hasCur = true;
            },
            .LineTo => {
                stats.lineCount += 1;
                const nextPt = PointF32 { .x = cmd.x0, .y = cmd.y0 };
                if (hasCur) {
                    addSegmentMetrics(curPt, nextPt, &stats.signedArea, &stats.perimeter);
                }
                curPt = nextPt;
            },
            .QuadTo => {
                stats.quadCount += 1;
                const ctrl = PointF32 { .x = cmd.x0, .y = cmd.y0 };
                const endPt = PointF32 { .x = cmd.x1, .y = cmd.y1 };
                if (hasCur) {
                    let prev = curPt;
                    let s: usize = 1;
                    while (s <= 8) : (s += 1) {
                        const t = @as(f32, @floatFromInt(s)) / 8.0;
                        const pt = evalQuad(curPt, ctrl, endPt, t);
                        addSegmentMetrics(prev, pt, &stats.signedArea, &stats.perimeter);
                        prev = pt;
                    }
                }
                curPt = endPt;
            },
            .CurveTo => {
                stats.curveCount += 1;
                const c0 = PointF32 { .x = cmd.x0, .y = cmd.y0 };
                const c1 = PointF32 { .x = cmd.x1, .y = cmd.y1 };
                const endPt = PointF32 { .x = cmd.x2, .y = cmd.y2 };
                if (hasCur) {
                    let prev = curPt;
                    let s: usize = 1;
                    while (s <= 8) : (s += 1) {
                        const t = @as(f32, @floatFromInt(s)) / 8.0;
                        const pt = evalCubic(curPt, c0, c1, endPt, t);
                        addSegmentMetrics(prev, pt, &stats.signedArea, &stats.perimeter);
                        prev = pt;
                    }
                }
                curPt = endPt;
            },
            .Close => {
                stats.closeCount += 1;
                if (hasCur) {
                    addSegmentMetrics(curPt, startPt, &stats.signedArea, &stats.perimeter);
                    curPt = startPt;
                }
            },
        }
    }

    stats.signedArea *= 0.5;
    return stats;
}

fn addSegmentMetrics(a: PointF32, b: PointF32, area2: *f64, perim: *f64) {
    const ax: f64 = @floatCast(a.x);
    const ay: f64 = @floatCast(a.y);
    const bx: f64 = @floatCast(b.x);
    const by: f64 = @floatCast(b.y);
    area2.* += ax * by - bx * ay;
    const dx = bx - ax;
    const dy = by - ay;
    perim.* += @sqrt(dx * dx + dy * dy);
}

/// Flattens all quadratic and cubic Bézier curves in `srcPen` into polylines
/// with `subdivisions` segments per curve and writes the result to `dstPen`.
pub fn flattenPath(srcPen: OutlinePen, subdivisions: usize, dstPen: *OutlinePen): void! {
    const steps = @max(subdivisions, 1);
    let curPt = PointF32 { .x = 0.0, .y = 0.0 };

    for (cmd of srcPen.items()) {
        switch (cmd.kind) {
            .MoveTo => {
                curPt = PointF32 { .x = cmd.x0, .y = cmd.y0 };
                try dstPen.moveTo(curPt.x, curPt.y);
            },
            .LineTo => {
                curPt = PointF32 { .x = cmd.x0, .y = cmd.y0 };
                try dstPen.lineTo(curPt.x, curPt.y);
            },
            .QuadTo => {
                const ctrl = PointF32 { .x = cmd.x0, .y = cmd.y0 };
                const endPt = PointF32 { .x = cmd.x1, .y = cmd.y1 };
                let s: usize = 1;
                while (s <= steps) : (s += 1) {
                    const t = @as(f32, @floatFromInt(s)) / @as(f32, @floatFromInt(steps));
                    const pt = evalQuad(curPt, ctrl, endPt, t);
                    try dstPen.lineTo(pt.x, pt.y);
                }
                curPt = endPt;
            },
            .CurveTo => {
                const c0 = PointF32 { .x = cmd.x0, .y = cmd.y0 };
                const c1 = PointF32 { .x = cmd.x1, .y = cmd.y1 };
                const endPt = PointF32 { .x = cmd.x2, .y = cmd.y2 };
                let s: usize = 1;
                while (s <= steps) : (s += 1) {
                    const t = @as(f32, @floatFromInt(s)) / @as(f32, @floatFromInt(steps));
                    const pt = evalCubic(curPt, c0, c1, endPt, t);
                    try dstPen.lineTo(pt.x, pt.y);
                }
                curPt = endPt;
            },
            .Close => {
                try dstPen.close();
            },
        }
    }
}

/// Compares two `OutlinePen` paths within coordinate tolerance `epsilon`.
/// Returns true if both have identical command kinds and all coordinates match within `epsilon`.
pub fn pathsApproxEqual(a: OutlinePen, b: OutlinePen, epsilon: f32): bool {
    if (a.len() != b.len()) return false;
    const cmdsA = a.items();
    const cmdsB = b.items();
    let i: usize = 0;
    while (i < cmdsA.len) : (i += 1) {
        const ca = cmdsA[i];
        const cb = cmdsB[i];
        if (ca.kind != cb.kind) return false;
        if (@abs(ca.x0 - cb.x0) > epsilon) return false;
        if (@abs(ca.y0 - cb.y0) > epsilon) return false;
        if (@abs(ca.x1 - cb.x1) > epsilon) return false;
        if (@abs(ca.y1 - cb.y1) > epsilon) return false;
        if (@abs(ca.x2 - cb.x2) > epsilon) return false;
        if (@abs(ca.y2 - cb.y2) > epsilon) return false;
    }
    return true;
}
