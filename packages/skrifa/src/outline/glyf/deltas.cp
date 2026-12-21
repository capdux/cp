// TrueType `gvar` tuple delta accumulation and IUP (Interpolation of Untouched
// Points) for simple and composite glyphs.
//
// Ported from `skrifa::outline::glyf::deltas` (crates.io/skrifa@0.50.0).

const std = @import("std");
import {
    F2Dot14,
    Fixed,
    GlyphId,
    PointI32,
} from "../../../../font-types/src/index.cp";
import {
    Gvar,
    GlyphVariationData,
    IupInterpolator,
} from "../../../../read-fonts/src/index.cp";
import { DrawError } from "../error.cp";

// ============================================================================
// Simple Glyph Delta Application
// ============================================================================

/// Applies `gvar` variation deltas (with automatic IUP for sparse point sets)
/// to a simple glyph's unscaled points + 4 phantom points.
pub fn applySimpleGlyphDeltas(
    allocator: std.mem.Allocator,
    gvar: Gvar,
    gid: GlyphId,
    coords: []const F2Dot14,
    points: *[]PointI32,
    contourEnds: []const u16,
): void! {
    const n = points.len;
    if (coords.len == 0 or n == 0) return;
    const gvdOpt = gvar.glyphVariationData(gid) catch return DrawError.InvalidVariation;
    const gvd = gvdOpt orelse return;
    if (gvd.isEmpty()) return;

    let deltas = unsafe { allocator.alloc(PointI32, n) } catch return DrawError.OutOfMemory;
    defer { unsafe { allocator.free(deltas); } }
    let iupScratch = unsafe { allocator.alloc(PointI32, n) } catch return DrawError.OutOfMemory;
    defer { unsafe { allocator.free(iupScratch); } }
    let touched = unsafe { allocator.alloc(bool, n) } catch return DrawError.OutOfMemory;
    defer { unsafe { allocator.free(touched); } }

    let i: usize = 0;
    while (i < n) : (i += 1) {
        deltas[i] = PointI32.ZERO;
        iupScratch[i] = PointI32.ZERO;
        touched[i] = false;
    }

    const emptyArr = std.mem.zeroes([0]Fixed);
    const emptyScalars: []const Fixed = emptyArr[0..0];
    gvd.computeSimpleDeltas(coords, emptyScalars, points, contourEnds, deltas, iupScratch, touched) catch {
        return DrawError.InvalidVariation;
    };

    let k: usize = 0;
    while (k < n) : (k += 1) {
        points[k].x +%= deltas[k].x;
        points[k].y +%= deltas[k].y;
    }
}

// ============================================================================
// Composite Glyph Delta Application
// ============================================================================

/// Computes per-component + 4-phantom-point `gvar` deltas for a composite glyph.
/// `outDeltas` must have length `componentCount + 4`.
pub fn computeCompositeGlyphDeltas(
    allocator: std.mem.Allocator,
    gvar: Gvar,
    gid: GlyphId,
    coords: []const F2Dot14,
    outDeltas: *[]PointI32,
): void! {
    * = allocator;
    let i: usize = 0;
    while (i < outDeltas.len) : (i += 1) {
        outDeltas[i] = PointI32.ZERO;
    }
    if (coords.len == 0 or outDeltas.len == 0) return;

    const gvdOpt = gvar.glyphVariationData(gid) catch return DrawError.InvalidVariation;
    const gvd = gvdOpt orelse return;
    if (gvd.isEmpty()) return;

    const emptyArr = std.mem.zeroes([0]Fixed);
    const emptyScalars: []const Fixed = emptyArr[0..0];
    gvd.computeCompositeDeltas(coords, emptyScalars, outDeltas);
}

// ============================================================================
// Standalone IUP Helper (F26Dot6 / FUnits)
// ============================================================================

/// Performs TrueType/gvar 1D Interpolation of Untouched Points (IUP) on a
/// single contour slice `[start, end)` given original coordinates `orig`,
/// delta accumulators `deltas`, and `touched` flags.
pub fn interpolateUntouchedContour1D(
    orig: []const i32,
    deltas: *[]i32,
    touched: []const bool,
    start: usize,
    end: usize,
) {
    if (end <= start or end > orig.len or end > deltas.*.len or end > touched.len) return;

    let firstTouched: usize? = null;
    let i = start;
    while (i < end) : (i += 1) {
        if (touched[i]) {
            firstTouched = i;
            break;
        }
    }
    const first = firstTouched orelse return;

    let cur = first;
    let next = first + 1;
    while (next < end) : (next += 1) {
        if (touched[next]) {
            if (next > cur + 1) {
                iupSpan(orig, deltas, cur + 1, next, cur, next);
            }
            cur = next;
        }
    }

    if (cur == first) {
        const d = deltas.*[first];
        let k = start;
        while (k < end) : (k += 1) {
            if (k != first) deltas.*[k] = d;
        }
    } else {
        iupSpan(orig, deltas, cur + 1, end, cur, first);
        iupSpan(orig, deltas, start, first, cur, first);
    }
}

fn iupSpan(
    orig: []const i32,
    deltas: *[]i32,
    pStart: usize,
    pEnd: usize,
    ref1: usize,
    ref2: usize,
) {
    if (pStart >= pEnd) return;
    let o1 = orig[ref1];
    let o2 = orig[ref2];
    let d1 = deltas.*[ref1];
    let d2 = deltas.*[ref2];
    if (o1 > o2) {
        const to = o1;
        o1 = o2;
        o2 = to;
        const td = d1;
        d1 = d2;
        d2 = td;
    }
    const span: i64 = @as(i64, o2) - @as(i64, o1);
    let p = pStart;
    while (p < pEnd) : (p += 1) {
        const o = orig[p];
        if (o <= o1) {
            deltas.*[p] = d1;
        } else if (o >= o2) {
            deltas.*[p] = d2;
        } else if (span != 0) {
            const num: i64 = (@as(i64, o) - @as(i64, o1)) * (@as(i64, d2) - @as(i64, d1));
            const half: i64 = @divTrunc(span, 2);
            const q: i64 = if (num >= 0) @divTrunc(num + half, span) else @divTrunc(num - half, span);
            deltas.*[p] = d1 +% @as(i32, @intCast(q));
        } else {
            deltas.*[p] = d1;
        }
    }
}
