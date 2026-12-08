// Unscaled outline representation and TrueType quadratic/cubic contour-to-path
// emission.
//
// Ported from `skrifa::outline::{unscaled, path}` (crates.io/skrifa@0.50.0).

const std = @import("std");
import {
    F26Dot6,
    PointI32,
    PointF32,
} from "../../../font-types/src/index.cp";
import { PointFlags } from "../../../read-fonts/src/index.cp";
import { OutlinePen } from "./path.cp";

// ============================================================================
// UnscaledPoint & UnscaledOutline
// ============================================================================

/// A single point in an unscaled glyph outline (in font design units).
pub struct UnscaledPoint {
    x: i16,
    y: i16,
    flags: PointFlags,
    isContourStart: bool,

    pub fn isOnCurve(): bool {
        return _.flags.isOnCurve();
    }

    pub fn isOffCurveQuad(): bool {
        return _.flags.isOffCurveQuad();
    }

    pub fn isOffCurveCubic(): bool {
        return _.flags.isOffCurveCubic();
    }
}

/// Owned unscaled outline buffer (used by the autohinter and outline analysis).
pub struct UnscaledOutline {
    points: std.ArrayListUnmanaged(UnscaledPoint),
    contourEnds: std.ArrayListUnmanaged(u16),
    allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator): UnscaledOutline {
        return UnscaledOutline {
            .points = std.ArrayListUnmanaged(UnscaledPoint).empty,
            .contourEnds = std.ArrayListUnmanaged(u16).empty,
            .allocator = allocator,
        };
    }

    pub fn deinit(*_) {
        _.points.deinit(_.allocator);
        _.contourEnds.deinit(_.allocator);
    }

    pub fn clear(*_) {
        _.points.clearRetainingCapacity();
        _.contourEnds.clearRetainingCapacity();
    }

    pub fn pointCount(): usize {
        return _.points.items.len;
    }

    pub fn contourCount(): usize {
        return _.contourEnds.items.len;
    }

    /// Emits this unscaled outline (scaled by `scale`) to `pen`.
    pub fn toPath(scale: f32, pen: *OutlinePen): void! {
        let startIdx: usize = 0;
        for (endU16 of _.contourEnds.items) {
            const endIdx = @as(usize, endU16) + 1;
            if (endIdx > _.points.items.len or endIdx <= startIdx) {
                startIdx = endIdx;
                continue;
            }
            const contourPts = _.points.items[startIdx..endIdx];
            try emitUnscaledContour(contourPts, scale, pen);
            startIdx = endIdx;
        }
    }
}

/// Emits a single `UnscaledPoint` contour to `pen` with linear scaling.
pub fn emitUnscaledContour(
    pts: []const UnscaledPoint,
    scale: f32,
    pen: *OutlinePen,
): void! {
    const n = pts.len;
    if (n == 0) return;

    // Locate first on-curve point (or synthesize midpoint if all off-curve)
    let firstOnCurve: usize? = null;
    let i: usize = 0;
    while (i < n) : (i += 1) {
        if (pts[i].isOnCurve()) {
            firstOnCurve = i;
            break;
        }
    }

    let startX: f32 = 0.0;
    let startY: f32 = 0.0;
    let startIdx: usize = 0;
    let stepCount: usize = n;

    if (idx := firstOnCurve) {
        startX = @as(f32, @floatFromInt(pts[idx].x)) * scale;
        startY = @as(f32, @floatFromInt(pts[idx].y)) * scale;
        startIdx = (idx + 1) % n;
        stepCount = n;
    } else {
        // All points are off-curve: start at midpoint between last and first
        const pLast = pts[n - 1];
        const pFirst = pts[0];
        startX = (@as(f32, @floatFromInt(pLast.x)) + @as(f32, @floatFromInt(pFirst.x))) * 0.5 * scale;
        startY = (@as(f32, @floatFromInt(pLast.y)) + @as(f32, @floatFromInt(pFirst.y))) * 0.5 * scale;
        startIdx = 0;
        stepCount = n;
    }

    try pen.moveTo(startX, startY);

    let pendingQuad = false;
    let qx: f32 = 0.0;
    let qy: f32 = 0.0;
    let cubicCount: u8 = 0;
    let c0x: f32 = 0.0;
    let c0y: f32 = 0.0;
    let c1x: f32 = 0.0;
    let c1y: f32 = 0.0;

    let step: usize = 0;
    while (step < stepCount) : (step += 1) {
        const pt = pts[(startIdx + step) % n];
        const px = @as(f32, @floatFromInt(pt.x)) * scale;
        const py = @as(f32, @floatFromInt(pt.y)) * scale;

        if (pt.isOnCurve()) {
            if (pendingQuad) {
                try pen.quadTo(qx, qy, px, py);
                pendingQuad = false;
            } else if (cubicCount == 2) {
                try pen.curveTo(c0x, c0y, c1x, c1y, px, py);
                cubicCount = 0;
            } else if (cubicCount == 1) {
                try pen.quadTo(c0x, c0y, px, py);
                cubicCount = 0;
            } else {
                try pen.lineTo(px, py);
            }
        } else if (pt.isOffCurveCubic()) {
            if (cubicCount == 0) {
                c0x = px;
                c0y = py;
                cubicCount = 1;
            } else if (cubicCount == 1) {
                c1x = px;
                c1y = py;
                cubicCount = 2;
            } else {
                // Consecutive cubic off-curve points: emit implicit midpoint
                const mx = (c1x + px) * 0.5;
                const my = (c1y + py) * 0.5;
                try pen.curveTo(c0x, c0y, c1x, c1y, mx, my);
                c0x = px;
                c0y = py;
                cubicCount = 1;
            }
        } else {
            // Quadratic off-curve point
            if (pendingQuad) {
                const mx = (qx + px) * 0.5;
                const my = (qy + py) * 0.5;
                try pen.quadTo(qx, qy, mx, my);
            }
            qx = px;
            qy = py;
            pendingQuad = true;
        }
    }

    // Flush trailing pending control points back to start point
    if (pendingQuad) {
        try pen.quadTo(qx, qy, startX, startY);
    } else if (cubicCount == 2) {
        try pen.curveTo(c0x, c0y, c1x, c1y, startX, startY);
    } else if (cubicCount == 1) {
        try pen.quadTo(c0x, c0y, startX, startY);
    }

    try pen.close();
}

// ============================================================================
// Scaled F26Dot6 / f32 Contour Emission
// ============================================================================

/// Emits a TrueType outline represented as `PointF32` coordinates, `PointFlags`,
/// and `contourEnds` (inclusive end indices) directly to `pen`.
pub fn emitScaledContoursF32(
    points: []const PointF32,
    flags: []const PointFlags,
    contourEnds: []const u16,
    pen: *OutlinePen,
): void! {
    const count = @min(points.len, flags.len);
    let start: usize = 0;
    for (endU16 of contourEnds) {
        const end = @as(usize, endU16) + 1;
        if (end > count or end <= start) {
            start = end;
            continue;
        }
        try emitSingleContourF32(points[start..end], flags[start..end], pen);
        start = end;
    }
}

/// Emits a single `PointF32` contour to `pen`.
pub fn emitSingleContourF32(
    pts: []const PointF32,
    flags: []const PointFlags,
    pen: *OutlinePen,
): void! {
    const n = @min(pts.len, flags.len);
    if (n == 0) return;

    let firstOn: usize? = null;
    let i: usize = 0;
    while (i < n) : (i += 1) {
        if (flags[i].isOnCurve()) {
            firstOn = i;
            break;
        }
    }

    let startX: f32 = 0.0;
    let startY: f32 = 0.0;
    let startIdx: usize = 0;

    if (idx := firstOn) {
        startX = pts[idx].x;
        startY = pts[idx].y;
        startIdx = (idx + 1) % n;
    } else {
        startX = (pts[n - 1].x + pts[0].x) * 0.5;
        startY = (pts[n - 1].y + pts[0].y) * 0.5;
        startIdx = 0;
    }

    try pen.moveTo(startX, startY);

    let pendingQuad = false;
    let qx: f32 = 0.0;
    let qy: f32 = 0.0;
    let cubicCount: u8 = 0;
    let c0x: f32 = 0.0;
    let c0y: f32 = 0.0;
    let c1x: f32 = 0.0;
    let c1y: f32 = 0.0;

    let step: usize = 0;
    while (step < n) : (step += 1) {
        const k = (startIdx + step) % n;
        const px = pts[k].x;
        const py = pts[k].y;
        const fl = flags[k];

        if (fl.isOnCurve()) {
            if (pendingQuad) {
                try pen.quadTo(qx, qy, px, py);
                pendingQuad = false;
            } else if (cubicCount == 2) {
                try pen.curveTo(c0x, c0y, c1x, c1y, px, py);
                cubicCount = 0;
            } else if (cubicCount == 1) {
                try pen.quadTo(c0x, c0y, px, py);
                cubicCount = 0;
            } else {
                try pen.lineTo(px, py);
            }
        } else if (fl.isOffCurveCubic()) {
            if (cubicCount == 0) {
                c0x = px;
                c0y = py;
                cubicCount = 1;
            } else if (cubicCount == 1) {
                c1x = px;
                c1y = py;
                cubicCount = 2;
            } else {
                const mx = (c1x + px) * 0.5;
                const my = (c1y + py) * 0.5;
                try pen.curveTo(c0x, c0y, c1x, c1y, mx, my);
                c0x = px;
                c0y = py;
                cubicCount = 1;
            }
        } else {
            if (pendingQuad) {
                const mx = (qx + px) * 0.5;
                const my = (qy + py) * 0.5;
                try pen.quadTo(qx, qy, mx, my);
            }
            qx = px;
            qy = py;
            pendingQuad = true;
        }
    }

    if (pendingQuad) {
        try pen.quadTo(qx, qy, startX, startY);
    } else if (cubicCount == 2) {
        try pen.curveTo(c0x, c0y, c1x, c1y, startX, startY);
    } else if (cubicCount == 1) {
        try pen.quadTo(c0x, c0y, startX, startY);
    }

    try pen.close();
}

/// Emits a TrueType outline represented in `F26Dot6` (`PointI32` where 64 = 1px)
/// to `pen`, converting each coordinate via `coord / 64.0`.
pub fn emitScaledContoursF26Dot6(
    points: []const PointI32,
    flags: []const PointFlags,
    contourEnds: []const u16,
    pen: *OutlinePen,
): void! {
    const count = @min(points.len, flags.len);
    let start: usize = 0;
    for (endU16 of contourEnds) {
        const end = @as(usize, endU16) + 1;
        if (end > count or end <= start) {
            start = end;
            continue;
        }
        try emitSingleContourF26Dot6(points[start..end], flags[start..end], pen);
        start = end;
    }
}

fn emitSingleContourF26Dot6(
    pts: []const PointI32,
    flags: []const PointFlags,
    pen: *OutlinePen,
): void! {
    const n = @min(pts.len, flags.len);
    if (n == 0) return;
    const inv64: f32 = 1.0 / 64.0;

    let firstOn: usize? = null;
    let i: usize = 0;
    while (i < n) : (i += 1) {
        if (flags[i].isOnCurve()) {
            firstOn = i;
            break;
        }
    }

    let startX: f32 = 0.0;
    let startY: f32 = 0.0;
    let startIdx: usize = 0;

    if (idx := firstOn) {
        startX = @as(f32, @floatFromInt(pts[idx].x)) * inv64;
        startY = @as(f32, @floatFromInt(pts[idx].y)) * inv64;
        startIdx = (idx + 1) % n;
    } else {
        startX = (@as(f32, @floatFromInt(pts[n - 1].x)) + @as(f32, @floatFromInt(pts[0].x))) * 0.5 * inv64;
        startY = (@as(f32, @floatFromInt(pts[n - 1].y)) + @as(f32, @floatFromInt(pts[0].y))) * 0.5 * inv64;
        startIdx = 0;
    }

    try pen.moveTo(startX, startY);

    let pendingQuad = false;
    let qx: f32 = 0.0;
    let qy: f32 = 0.0;

    let step: usize = 0;
    while (step < n) : (step += 1) {
        const k = (startIdx + step) % n;
        const px = @as(f32, @floatFromInt(pts[k].x)) * inv64;
        const py = @as(f32, @floatFromInt(pts[k].y)) * inv64;
        if (flags[k].isOnCurve()) {
            if (pendingQuad) {
                try pen.quadTo(qx, qy, px, py);
                pendingQuad = false;
            } else {
                try pen.lineTo(px, py);
            }
        } else {
            if (pendingQuad) {
                const mx = (qx + px) * 0.5;
                const my = (qy + py) * 0.5;
                try pen.quadTo(qx, qy, mx, my);
            }
            qx = px;
            qy = py;
            pendingQuad = true;
        }
    }

    if (pendingQuad) {
        try pen.quadTo(qx, qy, startX, startY);
    }
    try pen.close();
}
