// COLRv1 variable paint resolution (`ColrInstance`, `ResolvedColorLine`,
// `ResolvedClipBox`, `ItemVariationStore` + `DeltaSetIndexMap` evaluation).
//
// Ported from `skrifa::color::instance` (crates.io/skrifa@0.50.0).

const std = @import("std");
import {
    Fixed,
    F2Dot14,
    GlyphId16,
    BoundingBoxF32,
} from "../../../font-types/src/index.cp";
import {
    Colr,
    FontData,
    ClipBox,
    ColorLine,
    VarColorLine,
    Extend,
    Affine2x3,
    VarAffine2x3,
    DeltaSetIndex,
    DeltaSetIndexMap,
    ItemVariationStore,
    NO_VARIATION_INDEX,
} from "../../../read-fonts/src/index.cp";
import { LocationRef } from "../instance.cp";
import { ColorStop, Transform, MAX_INLINE_COLOR_STOPS } from "./mod.cp";

// ============================================================================
// ResolvedClipBox
// ============================================================================

/// A resolved COLRv1 clip box in font design units (after applying any
/// `ClipBoxFormat2` variation deltas).
pub struct ResolvedClipBox {
    xMin: f32,
    yMin: f32,
    xMax: f32,
    yMax: f32,

    /// Converts this resolved clip box into a `BoundingBoxF32`.
    pub fn toBoundingBox(): BoundingBoxF32 {
        return BoundingBoxF32 {
            .xMin = _.xMin,
            .yMin = _.yMin,
            .xMax = _.xMax,
            .yMax = _.yMax,
        };
    }

    /// Returns the width (`xMax - xMin`).
    pub fn width(): f32 {
        return _.xMax - _.xMin;
    }

    /// Returns the height (`yMax - yMin`).
    pub fn height(): f32 {
        return _.yMax - _.yMin;
    }
}

// ============================================================================
// ResolvedColorLine
// ============================================================================

/// Resolved gradient color line with normalized offsets and extend mode.
pub struct ResolvedColorLine {
    extend: Extend,
    stops: [MAX_INLINE_COLOR_STOPS]ColorStop,
    count: usize,

    /// Returns the slice of resolved `ColorStop`s.
    pub fn slice(): []const ColorStop {
        return _.stops[0.._.count];
    }

    /// Normalizes stop offsets into `[0.0, 1.0]` when a gradient's stop range
    /// `[minOff, maxOff]` differs from `[0.0, 1.0]`, returning `(minOff, maxOff)`
    /// so the caller can adjust gradient geometry (per COLRv1 spec).
    pub fn normalizeOffsets(*_): [2]f32 {
        if (_.count == 0) return .{ 0.0, 1.0 };
        let minOff: f32 = _.stops[0].offset;
        let maxOff: f32 = _.stops[0].offset;
        let i: usize = 1;
        while (i < _.count) : (i += 1) {
            if (_.stops[i].offset < minOff) minOff = _.stops[i].offset;
            if (_.stops[i].offset > maxOff) maxOff = _.stops[i].offset;
        }
        const span = maxOff - minOff;
        if (span > 0.0 and (minOff != 0.0 or maxOff != 1.0)) {
            let j: usize = 0;
            while (j < _.count) : (j += 1) {
                _.stops[j].offset = (_.stops[j].offset - minOff) / span;
            }
        }
        return .{ minOff, maxOff };
    }
}

// ============================================================================
// ColrInstance
// ============================================================================

/// Resolved instance of a `COLR` table at a specific variation `LocationRef`.
///
/// Caches `DeltaSetIndexMap` and `ItemVariationStore` references so that
/// variable paints (`PaintVar*`), `VarColorLine`, `VarAffine2x3`, and
/// `ClipBoxFormat2` can compute deltas efficiently during traversal.
pub struct ColrInstance {
    colr: Colr,
    location: LocationRef,
    varIndexMapOpt: DeltaSetIndexMap?,
    varStoreOpt: ItemVariationStore?,

    /// Creates a new `ColrInstance` for `colr` at `location`.
    pub static fn new(colr: Colr, location: LocationRef): ColrInstance {
        let mapOpt: DeltaSetIndexMap? = null;
        let storeOpt: ItemVariationStore? = null;
        if (!location.isDefault()) {
            const mapDataOpt = colr.varIndexMapData() catch null;
            if (md := mapDataOpt) {
                mapOpt = DeltaSetIndexMap.read(md) catch null;
            }
            const storeDataOpt = colr.itemVariationStoreData() catch null;
            if (sd := storeDataOpt) {
                storeOpt = ItemVariationStore.read(sd) catch null;
            }
        }
        return ColrInstance {
            .colr = colr,
            .location = location,
            .varIndexMapOpt = mapOpt,
            .varStoreOpt = storeOpt,
        };
    }

    /// Computes a raw variation delta (in font/fixed units) for `varIndexBase + offset`.
    pub fn varDelta(varIndexBase: u32, offset: u32): f32 {
        if (varIndexBase == NO_VARIATION_INDEX) return 0.0;
        const store = _.varStoreOpt orelse return 0.0;
        const coords = _.location.effectiveCoords();
        if (coords.len == 0) return 0.0;
        const idx = varIndexBase +% offset;
        let dsIdx = DeltaSetIndex {
            .outer = @intCast((idx >> 16) & 0xFFFF),
            .inner = @intCast(idx & 0xFFFF),
        };
        if (indexMap := _.varIndexMapOpt) {
            if (mapped := indexMap.get(idx)) {
                dsIdx = mapped;
            }
        }
        const deltaOpt = store.computeDelta(dsIdx, coords) catch null;
        if (d := deltaOpt) {
            return @as(f32, @floatFromInt(d));
        }
        return 0.0;
    }

    /// Computes a variation delta for an `F2Dot14` value (divides integer delta by 16384).
    pub fn varDeltaF2Dot14(varIndexBase: u32, offset: u32): f32 {
        return _.varDelta(varIndexBase, offset) / 16384.0;
    }

    /// Computes a variation delta for a `16.16 Fixed` value (divides integer delta by 65536).
    pub fn varDeltaFixed(varIndexBase: u32, offset: u32): f32 {
        return _.varDelta(varIndexBase, offset) / 65536.0;
    }

    /// Resolves a `ClipBox` for `gid` applying `ClipBoxFormat2` deltas if applicable.
    pub fn clipBox(gid: GlyphId16): ResolvedClipBox? {
        const cbOpt = _.colr.v1ClipBox(gid) catch return null;
        const cb = cbOpt orelse return null;
        let xMin: f32 = @as(f32, @floatFromInt(cb.xMin));
        let yMin: f32 = @as(f32, @floatFromInt(cb.yMin));
        let xMax: f32 = @as(f32, @floatFromInt(cb.xMax));
        let yMax: f32 = @as(f32, @floatFromInt(cb.yMax));
        if (cb.format == 2) {
            xMin += _.varDelta(cb.varIndexBase, 0);
            yMin += _.varDelta(cb.varIndexBase, 1);
            xMax += _.varDelta(cb.varIndexBase, 2);
            yMax += _.varDelta(cb.varIndexBase, 3);
        }
        return ResolvedClipBox {
            .xMin = xMin,
            .yMin = yMin,
            .xMax = xMax,
            .yMax = yMax,
        };
    }

    /// Resolves a static `ColorLine` into a `ResolvedColorLine`.
    pub fn resolveColorLine(line: ColorLine): ResolvedColorLine {
        let res = ResolvedColorLine {
            .extend = line.extend,
            .stops = std.mem.zeroes([MAX_INLINE_COLOR_STOPS]ColorStop),
            .count = 0,
        };
        const n = @min(line.len(), MAX_INLINE_COLOR_STOPS);
        let i: usize = 0;
        while (i < n) : (i += 1) {
            const st = line.stop(i) orelse break;
            res.stops[res.count] = ColorStop {
                .offset = st.stopOffsetF32(),
                .alpha = std.math.clamp(st.alphaF32(), 0.0, 1.0),
                .paletteIndex = st.paletteIndex,
            };
            res.count += 1;
        }
        return res;
    }

    /// Resolves a variable `VarColorLine` into a `ResolvedColorLine`.
    pub fn resolveVarColorLine(line: VarColorLine): ResolvedColorLine {
        let res = ResolvedColorLine {
            .extend = line.extend,
            .stops = std.mem.zeroes([MAX_INLINE_COLOR_STOPS]ColorStop),
            .count = 0,
        };
        const n = @min(line.len(), MAX_INLINE_COLOR_STOPS);
        let i: usize = 0;
        while (i < n) : (i += 1) {
            const st = line.stop(i) orelse break;
            const off = st.stopOffsetF32() + _.varDeltaF2Dot14(st.varIndexBase, 0);
            const alphaVal = std.math.clamp(
                st.alphaF32() + _.varDeltaF2Dot14(st.varIndexBase, 1),
                0.0,
                1.0,
            );
            res.stops[res.count] = ColorStop {
                .offset = off,
                .alpha = alphaVal,
                .paletteIndex = st.paletteIndex,
            };
            res.count += 1;
        }
        return res;
    }

    /// Resolves a static `Affine2x3` into a `Transform`.
    pub static fn resolveAffine(aff: Affine2x3): Transform {
        const arr = aff.toF32Array();
        return Transform.new(arr[0], arr[1], arr[2], arr[3], arr[4], arr[5]);
    }

    /// Resolves a variable `VarAffine2x3` into a `Transform`.
    pub fn resolveVarAffine(vaff: VarAffine2x3): Transform {
        const base = vaff.baseAffine().toF32Array();
        return Transform.new(
            base[0] + _.varDeltaFixed(vaff.varIndexBase, 0),
            base[1] + _.varDeltaFixed(vaff.varIndexBase, 1),
            base[2] + _.varDeltaFixed(vaff.varIndexBase, 2),
            base[3] + _.varDeltaFixed(vaff.varIndexBase, 3),
            base[4] + _.varDeltaFixed(vaff.varIndexBase, 4),
            base[5] + _.varDeltaFixed(vaff.varIndexBase, 5),
        );
    }

    /// Resolves a COLRv1 linear gradient's `(p0, p1, p2)` parallelogram control points
    /// into canonical two-point `(start, end)` gradient endpoints by projecting `p1`
    /// perpendicularly onto the vector orthogonal to `p2 - p0` (per OpenType COLRv1 spec).
    pub static fn resolveLinearGradientPoints(
        x0: f32,
        y0: f32,
        x1: f32,
        y1: f32,
        x2: f32,
        y2: f32,
    ): [4]f32 {
        const dx2 = x2 - x0;
        const dy2 = y2 - y0;
        const lenSq = dx2 * dx2 + dy2 * dy2;
        if (lenSq < 1e-12) {
            return .{ x0, y0, x1, y1 };
        }
        // Normal vector rotated 90 degrees from (p2 - p0)
        const nx = -dy2;
        const ny = dx2;
        const dx1 = x1 - x0;
        const dy1 = y1 - y0;
        const proj = (dx1 * nx + dy1 * ny) / lenSq;
        return .{
            x0,
            y0,
            x0 + proj * nx,
            y0 + proj * ny,
        };
    }

    /// Converts a COLRv1 sweep gradient angle (`F2Dot14` half-turns: 1.0 = 180 deg)
    /// into degrees in `[0, 360)`.
    pub static fn sweepAngleToDegrees(f2dot14Val: f32): f32 {
        return (f2dot14Val + 1.0) * 180.0;
    }

    /// Converts a COLRv1 rotation/skew angle (`F2Dot14` half-turns: 1.0 = 180 deg)
    /// into degrees.
    pub static fn halfTurnsToDegrees(f2dot14Val: f32): f32 {
        return f2dot14Val * 180.0;
    }
}
