// TrueType hinting twilight and glyph zones (`Zone`, `ZonePoint`, IUP interpolation).
//
// Ported from `skrifa::outline::glyf::hint::zone` (crates.io/skrifa@0.50.0).

const std = @import("std");
import { PointI32 } from "../../../../../font-types/src/index.cp";
import { PointFlags } from "../../../../../read-fonts/src/index.cp";
import { HintError } from "../../error.cp";
import { GraphicsState, ZonePointer } from "./graphics.cp";
import { mulDiv } from "./math.cp";

// ============================================================================
// Touch Flags
// ============================================================================

/// Bit 0: point touched in X direction.
pub const TOUCH_X: u8 = 0x01;
/// Bit 1: point touched in Y direction.
pub const TOUCH_Y: u8 = 0x02;
/// Bit 2: point is on-curve.
pub const FLAG_ON_CURVE: u8 = 0x04;

// ============================================================================
// Zone
// ============================================================================

/// A TrueType hinting zone (either the twilight zone `zp=0` or the glyph zone `zp=1`).
///
/// Stores unscaled (`unscaled`), original scaled (`original`), and current
/// hinted (`points`) coordinates in `F26Dot6`, alongside per-point touch flags
/// and contour end indices.
pub struct Zone {
    /// Original unscaled coordinates (font units).
    unscaled: []PointI32,
    /// Original scaled coordinates (`F26Dot6`, before hinting).
    original: []PointI32,
    /// Current working hinted coordinates (`F26Dot6`).
    points: []PointI32,
    /// Per-point flags (`PointFlags` on/off-curve + touch bits).
    flags: []PointFlags,
    /// Separate touch bitmask per point (`TOUCH_X | TOUCH_Y`).
    touched: []u8,
    /// Inclusive end point index for each contour.
    contours: []const u16,

    /// Creates an empty `Zone`.
    pub static fn empty(): Zone {
        return Zone {
            .unscaled = &.{},
            .original = &.{},
            .points = &.{},
            .flags = &.{},
            .touched = &.{},
            .contours = &.{},
        };
    }

    /// Returns the total number of points in this zone (including 4 phantom points
    /// for the glyph zone).
    pub fn len(): usize {
        return _.points.len;
    }

    /// Returns the current coordinate of point `idx`.
    pub fn point(idx: usize): PointI32! {
        if (idx >= _.points.len) return HintError.InvalidPointIndex;
        return _.points[idx];
    }

    /// Returns the original scaled coordinate of point `idx`.
    pub fn originalPoint(idx: usize): PointI32! {
        if (idx >= _.original.len) return HintError.InvalidPointIndex;
        return _.original[idx];
    }

    /// Marks point `idx` as touched according to `gs.freedomVector`.
    pub fn touch(*_, idx: usize, gs: GraphicsState) {
        if (idx >= _.touched.len) return;
        if (gs.freedomVector.x != 0) _.touched[idx] |= TOUCH_X;
        if (gs.freedomVector.y != 0) _.touched[idx] |= TOUCH_Y;
    }

    /// Moves point `idx` along `gs.freedomVector` by `distance` along `gs.projVector`
    /// and marks the point touched.
    pub fn movePoint(*_, idx: usize, distance: i32, gs: GraphicsState): void! {
        if (idx >= _.points.len) return HintError.InvalidPointIndex;
        const delta = gs.moveDelta(distance);
        _.points[idx].x +%= delta[0];
        _.points[idx].y +%= delta[1];
        _.touch(idx, gs);
    }

    /// Moves point `idx` by an explicit `(dx, dy)` pixel delta and marks touched.
    pub fn shiftPoint(*_, idx: usize, dx: i32, dy: i32, gs: GraphicsState): void! {
        if (idx >= _.points.len) return HintError.InvalidPointIndex;
        if (dx != 0) {
            _.points[idx].x +%= dx;
            if (idx < _.touched.len) _.touched[idx] |= TOUCH_X;
        }
        if (dy != 0) {
            _.points[idx].y +%= dy;
            if (idx < _.touched.len) _.touched[idx] |= TOUCH_Y;
        }
        * = gs;
    }

    /// Computes the signed projected distance `proj(p1 - p2)` along `gs.projVector`.
    pub fn projectDiff(p1: PointI32, p2: PointI32, gs: GraphicsState): i32 {
        return gs.projVector.project(p1.x -% p2.x, p1.y -% p2.y);
    }

    /// Computes the signed projected distance `dualProj(p1 - p2)` along `gs.dualProjVector`.
    pub fn dualProjectDiff(p1: PointI32, p2: PointI32, gs: GraphicsState): i32 {
        return gs.dualProjVector.project(p1.x -% p2.x, p1.y -% p2.y);
    }

    /// Sets the on-curve flag of point `idx`.
    pub fn setOnCurve(*_, idx: usize, onCurve: bool): void! {
        if (idx >= _.flags.len) return HintError.InvalidPointIndex;
        if (onCurve) {
            _.flags[idx].bits |= 0x01;
        } else {
            _.flags[idx].bits &= ~@as(u8, 0x01);
        }
    }

    /// Flips the on-curve flag of point `idx` (`FLIPPT`).
    pub fn flipOnCurve(*_, idx: usize): void! {
        if (idx >= _.flags.len) return HintError.InvalidPointIndex;
        _.flags[idx].bits ^= 0x01;
    }

    /// Clears the touch flag of point `idx` along `gs.freedomVector` (`UTP`).
    pub fn untouch(*_, idx: usize, gs: GraphicsState): void! {
        if (idx >= _.touched.len) return HintError.InvalidPointIndex;
        if (gs.freedomVector.x != 0) _.touched[idx] &= ~TOUCH_X;
        if (gs.freedomVector.y != 0) _.touched[idx] &= ~TOUCH_Y;
    }

    /// Interpolates untouched points along X (`isX == true`) or Y (`isX == false`)
    /// across every contour in this zone (`IUP[x]` / `IUP[y]`).
    pub fn interpolateUntouched(*_, isX: bool) {
        const touchMask: u8 = if (isX) TOUCH_X else TOUCH_Y;
        let start: usize = 0;
        for (endU16 of _.contours) {
            const end = @as(usize, endU16) + 1;
            if (end > _.points.len or end <= start) {
                start = end;
                continue;
            }
            _.iupContour(start, end, isX, touchMask);
            start = end;
        }
    }

    fn iupContour(*_, start: usize, end: usize, isX: bool, touchMask: u8) {
        // Find first touched point in contour [start, end)
        let firstTouched: usize? = null;
        let i = start;
        while (i < end) : (i += 1) {
            if ((_.touched[i] & touchMask) != 0) {
                firstTouched = i;
                break;
            }
        }
        const first = firstTouched orelse return;

        let cur = first;
        let next = first + 1;
        while (next < end) : (next += 1) {
            if ((_.touched[next] & touchMask) != 0) {
                if (next > cur + 1) {
                    _.iupInterpolateRange(cur + 1, next, cur, next, isX);
                }
                cur = next;
            }
        }

        if (cur == first) {
            // Single touched point in contour: shift all other points by same delta
            const delta = if (isX)
                _.points[first].x -% _.original[first].x
            else
                _.points[first].y -% _.original[first].y;
            let k = start;
            while (k < end) : (k += 1) {
                if (k == first) continue;
                if (isX) {
                    _.points[k].x +%= delta;
                } else {
                    _.points[k].y +%= delta;
                }
            }
        } else {
            // Wrap around from `cur` through `end-1` and `start` to `first`
            _.iupInterpolateRange(cur + 1, end, cur, first, isX);
            _.iupInterpolateRange(start, first, cur, first, isX);
        }
    }

    fn iupInterpolateRange(*_, pStart: usize, pEnd: usize, ref1: usize, ref2: usize, isX: bool) {
        if (pStart >= pEnd) return;
        const o1 = if (isX) _.original[ref1].x else _.original[ref1].y;
        const o2 = if (isX) _.original[ref2].x else _.original[ref2].y;
        const c1 = if (isX) _.points[ref1].x else _.points[ref1].y;
        const c2 = if (isX) _.points[ref2].x else _.points[ref2].y;

        let lowOrig = o1;
        let highOrig = o2;
        let lowCur = c1;
        let highCur = c2;
        if (o1 > o2) {
            lowOrig = o2;
            highOrig = o1;
            lowCur = c2;
            highCur = c1;
        }
        const dLow = lowCur -% lowOrig;
        const dHigh = highCur -% highOrig;
        const span = highOrig -% lowOrig;

        let p = pStart;
        while (p < pEnd) : (p += 1) {
            const origVal = if (isX) _.original[p].x else _.original[p].y;
            let newVal: i32 = origVal;
            if (origVal <= lowOrig) {
                newVal = origVal +% dLow;
            } else if (origVal >= highOrig) {
                newVal = origVal +% dHigh;
            } else if (span != 0) {
                newVal = lowCur +% mulDiv(origVal -% lowOrig, highCur -% lowCur, span);
            }
            if (isX) {
                _.points[p].x = newVal;
            } else {
                _.points[p].y = newVal;
            }
        }
    }
}
