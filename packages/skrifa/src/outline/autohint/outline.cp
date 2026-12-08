// Autohinter outline representation, tangent directions, point classification
// (weak / strong / inflection / round), and contour winding.
//
// Ported from `skrifa::outline::autohint::outline` (crates.io/skrifa@0.50.0).

const std = @import("std");
import { PointI32, PointF32 } from "../../../../font-types/src/index.cp";
import { PointFlags } from "../../../../read-fonts/src/index.cp";
import { OutlinePen, PathCommand, PathCommandKind } from "../path.cp";
import { Scale } from "./metrics.cp";

// ============================================================================
// Direction
// ============================================================================

/// Cardinal tangent direction along a glyph contour.
pub enum Direction: i8 {
    none = 0,
    right = 1,
    left = -1,
    up = 2,
    down = -2,

    /// Classifies a 2D vector `(dx, dy)` into a cardinal `Direction` if it lies
    /// within the autohinter's ~1/12 slope tolerance (`|minor| * 12 <= |major|`).
    pub static fn compute(dx: i32, dy: i32): Direction {
        const ax = if (dx < 0) -dx else dx;
        const ay = if (dy < 0) -dy else dy;
        if (ax == 0 and ay == 0) return .none;
        if (ay *% 12 <= ax) {
            return if (dx >= 0) .right else .left;
        }
        if (ax *% 12 <= ay) {
            return if (dy >= 0) .up else .down;
        }
        return .none;
    }

    /// Returns true if this direction is horizontal (`.left` or `.right`).
    pub fn isHorizontal(): bool {
        return _.* == .left or _.* == .right;
    }

    /// Returns true if this direction is vertical (`.up` or `.down`).
    pub fn isVertical(): bool {
        return _.* == .up or _.* == .down;
    }

    /// Returns the opposite cardinal direction.
    pub fn opposite(): Direction {
        return switch (_.*) {
            .right => .left,
            .left => .right,
            .up => .down,
            .down => .up,
            .none => .none,
        };
    }

    /// Returns true if `other` is the exact opposite of this direction.
    pub fn isOpposite(other: Direction): bool {
        return _.* != .none and _.* == other.opposite();
    }
}

// ============================================================================
// AutohintPointFlags & AutohintPoint
// ============================================================================

/// Per-point classification flags used during autohinting.
pub struct AutohintPointFlags {
    bits: u16,

    pub const NONE: u16 = 0;
    pub const CONIC: u16 = 1 << 0;
    pub const CUBIC: u16 = 1 << 1;
    pub const TOUCH_X: u16 = 1 << 2;
    pub const TOUCH_Y: u16 = 1 << 3;
    pub const WEAK_INTERPOLATION: u16 = 1 << 4;
    pub const INFLECTION: u16 = 1 << 5;
    pub const ROUND: u16 = 1 << 6;

    pub fn isOnCurve(): bool {
        return (_.bits & (CONIC | CUBIC)) == 0;
    }

    pub fn isOffCurve(): bool {
        return (_.bits & (CONIC | CUBIC)) != 0;
    }

    pub fn isWeak(): bool {
        return (_.bits & WEAK_INTERPOLATION) != 0;
    }

    pub fn isTouchedX(): bool {
        return (_.bits & TOUCH_X) != 0;
    }

    pub fn isTouchedY(): bool {
        return (_.bits & TOUCH_Y) != 0;
    }
}

/// A single point inside an `AutohintOutline`.
pub struct AutohintPoint {
    /// Original unscaled font-unit coordinates.
    fx: i32,
    fy: i32,
    /// Original scaled coordinates (`F26Dot6`).
    ox: i32,
    oy: i32,
    /// Current working / hinted coordinates (`F26Dot6`).
    x: i32,
    y: i32,
    /// Incoming tangent direction (from previous point to this point).
    inDir: Direction,
    /// Outgoing tangent direction (from this point to next point).
    outDir: Direction,
    /// Index of previous point in the same contour.
    prev: u16,
    /// Index of next point in the same contour.
    next: u16,
    /// Classification & touch flags.
    flags: AutohintPointFlags,

    /// Returns coordinate on axis `dim` (`0` = X, `1` = Y) in unscaled units.
    pub fn orgCoord(dim: u8): i32 {
        return if (dim == 0) _.fx else _.fy;
    }

    /// Returns original scaled coordinate on axis `dim` (`F26Dot6`).
    pub fn scaledCoord(dim: u8): i32 {
        return if (dim == 0) _.ox else _.oy;
    }

    /// Returns current hinted coordinate on axis `dim` (`F26Dot6`).
    pub fn curCoord(dim: u8): i32 {
        return if (dim == 0) _.x else _.y;
    }

    /// Sets current hinted coordinate on axis `dim` (`F26Dot6`) and marks touched.
    pub fn setCurCoord(*_, dim: u8, val: i32) {
        if (dim == 0) {
            _.x = val;
            _.flags.bits |= AutohintPointFlags.TOUCH_X;
        } else {
            _.y = val;
            _.flags.bits |= AutohintPointFlags.TOUCH_Y;
        }
    }
}

/// Range of points belonging to a single closed contour in `AutohintOutline`.
pub struct AutohintContour {
    start: usize,
    end: usize,
    isClockwise: bool,
}

// ============================================================================
// AutohintOutline
// ============================================================================

/// Working outline representation for the FreeType-compatible autohinter.
pub struct AutohintOutline {
    allocator: std.mem.Allocator,
    points: std.ArrayListUnmanaged(AutohintPoint),
    contours: std.ArrayListUnmanaged(AutohintContour),
    unitsPerEm: u16,
    /// True if overall glyph orientation is clockwise (TrueType convention).
    orientationFillRight: bool,

    pub static fn init(allocator: std.mem.Allocator, unitsPerEm: u16): AutohintOutline {
        return AutohintOutline {
            .allocator = allocator,
            .points = std.ArrayListUnmanaged(AutohintPoint).empty,
            .contours = std.ArrayListUnmanaged(AutohintContour).empty,
            .unitsPerEm = unitsPerEm,
            .orientationFillRight = true,
        };
    }

    pub fn deinit(*_) {
        _.points.deinit(_.allocator);
        _.contours.deinit(_.allocator);
    }

    pub fn clear(*_) {
        _.points.clearRetainingCapacity();
        _.contours.clearRetainingCapacity();
    }

    /// Populates this `AutohintOutline` from an unscaled `OutlinePen` command stream
    /// and scales all points according to `scale`.
    pub fn loadFromPen(*_, pen: OutlinePen, scale: Scale): void! {
        _.clear();
        let curStart: usize = 0;
        let inContour = false;

        for (cmd of pen.items()) {
            switch (cmd.kind) {
                .MoveTo => {
                    if (inContour and _.points.items.len > curStart) {
                        try _.finishContour(curStart);
                    }
                    curStart = _.points.items.len;
                    inContour = true;
                    try _.appendPoint(cmd.x0, cmd.y0, AutohintPointFlags.NONE, scale);
                },
                .LineTo => {
                    if (!inContour) {
                        curStart = _.points.items.len;
                        inContour = true;
                    }
                    try _.appendPoint(cmd.x0, cmd.y0, AutohintPointFlags.NONE, scale);
                },
                .QuadTo => {
                    try _.appendPoint(cmd.x0, cmd.y0, AutohintPointFlags.CONIC, scale);
                    try _.appendPoint(cmd.x1, cmd.y1, AutohintPointFlags.NONE, scale);
                },
                .CurveTo => {
                    try _.appendPoint(cmd.x0, cmd.y0, AutohintPointFlags.CUBIC, scale);
                    try _.appendPoint(cmd.x1, cmd.y1, AutohintPointFlags.CUBIC, scale);
                    try _.appendPoint(cmd.x2, cmd.y2, AutohintPointFlags.NONE, scale);
                },
                .Close => {
                    if (inContour and _.points.items.len > curStart) {
                        try _.finishContour(curStart);
                    }
                    inContour = false;
                },
            }
        }
        if (inContour and _.points.items.len > curStart) {
            try _.finishContour(curStart);
        }

        _.computeDirectionsAndFlags();
    }

    fn appendPoint(*_, fxF: f32, fyF: f32, flagBits: u16, scale: Scale): void! {
        const fx: i32 = @intFromFloat(@round(fxF));
        const fy: i32 = @intFromFloat(@round(fyF));
        const ox = scale.scaleX(fx);
        const oy = scale.scaleY(fy);
        try _.points.append(_.allocator, AutohintPoint {
            .fx = fx,
            .fy = fy,
            .ox = ox,
            .oy = oy,
            .x = ox,
            .y = oy,
            .inDir = .none,
            .outDir = .none,
            .prev = 0,
            .next = 0,
            .flags = AutohintPointFlags { .bits = flagBits },
        });
    }

    fn finishContour(*_, start: usize): void! {
        let end = _.points.items.len;
        // Remove duplicate closing point if identical to start
        if (end > start + 1) {
            const first = _.points.items[start];
            const last = _.points.items[end - 1];
            if (first.fx == last.fx and first.fy == last.fy and first.flags.isOnCurve() and last.flags.isOnCurve()) {
                * = _.points.pop();
                end -= 1;
            }
        }
        if (end <= start) return;

        // Wire cyclic prev/next indices & compute signed shoelace area
        let area2: i64 = 0;
        let i = start;
        while (i < end) : (i += 1) {
            const prevIdx = if (i == start) end - 1 else i - 1;
            const nextIdx = if (i + 1 == end) start else i + 1;
            _.points.items[i].prev = @intCast(prevIdx);
            _.points.items[i].next = @intCast(nextIdx);
            const p0 = _.points.items[i];
            const p1 = _.points.items[nextIdx];
            area2 += (@as(i64, p0.fx) * @as(i64, p1.fy)) - (@as(i64, p1.fx) * @as(i64, p0.fy));
        }

        try _.contours.append(_.allocator, AutohintContour {
            .start = start,
            .end = end,
            .isClockwise = (area2 < 0),
        });
    }

    /// Computes incoming/outgoing directions and marks weak/inflection points
    /// across all contours.
    pub fn computeDirectionsAndFlags(*_) {
        let totalArea: i64 = 0;
        for (c of _.contours.items) {
            let i = c.start;
            while (i < c.end) : (i += 1) {
                const prevIdx = @as(usize, _.points.items[i].prev);
                const nextIdx = @as(usize, _.points.items[i].next);
                const pPrev = _.points.items[prevIdx];
                const pCur = _.points.items[i];
                const pNext = _.points.items[nextIdx];

                const inDx = pCur.fx -% pPrev.fx;
                const inDy = pCur.fy -% pPrev.fy;
                const outDx = pNext.fx -% pCur.fx;
                const outDy = pNext.fy -% pCur.fy;

                _.points.items[i].inDir = Direction.compute(inDx, inDy);
                _.points.items[i].outDir = Direction.compute(outDx, outDy);

                // Classify weak points (off-curve or collinear smooth points)
                if (pCur.flags.isOffCurve()) {
                    _.points.items[i].flags.bits |= AutohintPointFlags.WEAK_INTERPOLATION;
                } else {
                    const cross: i64 = @as(i64, inDx) * @as(i64, outDy) - @as(i64, inDy) * @as(i64, outDx);
                    const dot: i64 = @as(i64, inDx) * @as(i64, outDx) + @as(i64, inDy) * @as(i64, outDy);
                    if (dot > 0 and cross == 0) {
                        _.points.items[i].flags.bits |= AutohintPointFlags.WEAK_INTERPOLATION;
                    }
                }
                totalArea += (@as(i64, pCur.fx) * @as(i64, pNext.fy)) - (@as(i64, pNext.fx) * @as(i64, pCur.fy));
            }
        }
        _.orientationFillRight = (totalArea < 0);
    }

    /// Emits the hinted `F26Dot6` outline points back into an `OutlinePen`.
    pub fn emitToPen(pen: *OutlinePen): void! {
        const inv64: f32 = 1.0 / 64.0;
        for (c of _.contours.items) {
            const n = c.end - c.start;
            if (n == 0) continue;
            const pts = _.points.items[c.start..c.end];

            // Find first on-curve point
            let firstOn: usize? = null;
            let i: usize = 0;
            while (i < n) : (i += 1) {
                if (pts[i].flags.isOnCurve()) {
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
            let cubicCount: u8 = 0;
            let c0x: f32 = 0.0;
            let c0y: f32 = 0.0;
            let c1x: f32 = 0.0;
            let c1y: f32 = 0.0;

            let step: usize = 0;
            while (step < n) : (step += 1) {
                const p = pts[(startIdx + step) % n];
                const px = @as(f32, @floatFromInt(p.x)) * inv64;
                const py = @as(f32, @floatFromInt(p.y)) * inv64;
                if (p.flags.isOnCurve()) {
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
                } else if ((p.flags.bits & AutohintPointFlags.CUBIC) != 0) {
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
    }
}
