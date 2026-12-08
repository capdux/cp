// Autohinter edge grid-fitting, point alignment, weak-point interpolation,
// and `AutohintInstance` facade.
//
// Ported from `skrifa::outline::autohint::{hint/edges, hint/outline, instance}`
// (crates.io/skrifa@0.50.0).

const std = @import("std");
import { GlyphId } from "../../../../font-types/src/index.cp";
import { FontRef, Os2, Hhea } from "../../../../read-fonts/src/index.cp";
import { Size, LocationRef } from "../../instance.cp";
import { OutlinePen, Target } from "../path.cp";
import { mulDiv, round26Dot6 } from "../glyf/hint/math.cp";
import { ScriptId, BlueProperty, GlyphStyleMap } from "./style.cp";
import { Scale, ScaledBlue, ScaledStyleMetrics, ScaledAxisMetrics } from "./metrics.cp";
import { AutohintOutline, AutohintPointFlags } from "./outline.cp";
import { AxisHints, INVALID_INDEX } from "./topo.cp";

// ============================================================================
// Edge Grid-Fitting (FreeType af_latin_hint_edges)
// ============================================================================

/// Grid-fits all edges in `axis` using `axisMetrics`:
/// 1. Blue-zone anchored edges snap directly to their blue zone coordinate.
/// 2. Stem pairs `(edge1, edge2)` snap their width via `computeStemWidth`.
/// 3. Serif edges maintain relative distance from their base edge.
/// 4. Remaining standalone edges round to the nearest pixel grid while
///    preserving relative ordering between previously fitted anchor edges.
pub fn hintAxisEdges(axis: *AxisHints, axisMetrics: ScaledAxisMetrics) {
    let edges = axis.edges.items;
    const n = edges.len;
    if (n == 0) return;

    // Pass 1: Lock all blue-zone edges (vertical axis)
    let i: usize = 0;
    while (i < n) : (i += 1) {
        if (bluePos := edges[i].blueEdgePos) {
            edges[i].pos = bluePos;
            edges[i].markDone();
        }
    }

    // Pass 2: Hint linked stem pairs
    let k: usize = 0;
    while (k < n) : (k += 1) {
        if (edges[k].isDone()) continue;
        if (!edges[k].hasLink()) continue;
        const link = edges[k].linkIdx;
        if (link >= n) continue;

        if (edges[link].isDone()) {
            // Paired edge already anchored (e.g. via blue zone): place `k` at fitted stem width
            const origDist = edges[k].opos -% edges[link].opos;
            const fittedWidth = axisMetrics.computeStemWidth(origDist, false, true);
            edges[k].pos = edges[link].pos +% fittedWidth;
            edges[k].markDone();
        } else if (k < link) {
            // Neither edge anchored yet: round first edge to pixel grid, second by stem width
            const origDist = edges[link].opos -% edges[k].opos;
            const fittedWidth = axisMetrics.computeStemWidth(origDist, false, true);
            const mid = @divTrunc(edges[k].opos +% edges[link].opos, 2);
            const p1 = round26Dot6(mid -% @divTrunc(fittedWidth, 2));
            edges[k].pos = p1;
            edges[link].pos = p1 +% fittedWidth;
            edges[k].markDone();
            edges[link].markDone();
        }
    }

    // Pass 3: Hint serif edges relative to their base edge
    let s: usize = 0;
    while (s < n) : (s += 1) {
        if (edges[s].isDone()) continue;
        if (!edges[s].hasSerif()) continue;
        const base = edges[s].serifIdx;
        if (base < n and edges[base].isDone()) {
            const origDist = edges[s].opos -% edges[base].opos;
            const fittedDist = axisMetrics.computeStemWidth(origDist, true, false);
            edges[s].pos = edges[base].pos +% fittedDist;
            edges[s].markDone();
        }
    }

    // Pass 4: Hint remaining unanchored edges by interpolating between nearest done neighbors
    let u: usize = 0;
    while (u < n) : (u += 1) {
        if (edges[u].isDone()) continue;

        // Find nearest done edge before `u`
        let beforeOpt: usize? = null;
        let b = u;
        while (b > 0) {
            b -= 1;
            if (edges[b].isDone()) {
                beforeOpt = b;
                break;
            }
        }
        // Find nearest done edge after `u`
        let afterOpt: usize? = null;
        let a = u + 1;
        while (a < n) : (a += 1) {
            if (edges[a].isDone()) {
                afterOpt = a;
                break;
            }
        }

        if (bi := beforeOpt) {
            if (ai := afterOpt) {
                const origSpan = edges[ai].opos -% edges[bi].opos;
                if (origSpan > 0) {
                    const fittedSpan = edges[ai].pos -% edges[bi].pos;
                    const interp = edges[bi].pos +% mulDiv(edges[u].opos -% edges[bi].opos, fittedSpan, origSpan);
                    edges[u].pos = round26Dot6(interp);
                } else {
                    edges[u].pos = round26Dot6(edges[u].opos);
                }
            } else {
                const delta = edges[bi].pos -% edges[bi].opos;
                edges[u].pos = round26Dot6(edges[u].opos +% delta);
            }
        } else if (ai := afterOpt) {
            const delta = edges[ai].pos -% edges[ai].opos;
            edges[u].pos = round26Dot6(edges[u].opos +% delta);
        } else {
            edges[u].pos = round26Dot6(edges[u].opos);
        }
        edges[u].markDone();
    }
}

// ============================================================================
// Point Alignment (Edge Points, Strong Points, Weak Points)
// ============================================================================

/// Aligns all points belonging to segments of `axis` to their owning edge's
/// grid-fitted position (`af_glyph_hints_align_edge_points`).
pub fn alignEdgePoints(outline: *AutohintOutline, axis: AxisHints) {
    const dim = axis.dim;
    for (seg of axis.segments.items) {
        if (seg.edgeIdx == INVALID_INDEX or seg.edgeIdx >= axis.edges.items.len) continue;
        const edge = axis.edges.items[seg.edgeIdx];
        const delta = edge.pos -% edge.opos;

        let cur: usize = seg.firstIdx;
        let safety: usize = 0;
        const maxSteps = outline.points.items.len;
        while (safety < maxSteps) : (safety += 1) {
            const orig = outline.points.items[cur].scaledCoord(dim);
            outline.points.items[cur].setCurCoord(dim, orig +% delta);
            if (cur == seg.lastIdx) break;
            cur = outline.points.items[cur].next;
        }
    }
}

/// Aligns strong (non-weak) untouched points by interpolating them between
/// the nearest enclosing hinted edges (`af_glyph_hints_align_strong_points`).
pub fn alignStrongPoints(outline: *AutohintOutline, axis: AxisHints) {
    const dim = axis.dim;
    let edges = axis.edges.items;
    if (edges.len == 0) return;

    const touchMask: u16 = if (dim == 0) AutohintPointFlags.TOUCH_X else AutohintPointFlags.TOUCH_Y;
    let i: usize = 0;
    while (i < outline.points.items.len) : (i += 1) {
        const pt = outline.points.items[i];
        if ((pt.flags.bits & touchMask) != 0) continue;
        if (pt.flags.isWeak()) continue;

        const orig = pt.scaledCoord(dim);
        let newPos: i32 = orig;

        if (orig <= edges[0].opos) {
            newPos = orig +% (edges[0].pos -% edges[0].opos);
        } else if (orig >= edges[edges.len - 1].opos) {
            const last = edges[edges.len - 1];
            newPos = orig +% (last.pos -% last.opos);
        } else {
            // Find enclosing edge pair [lo, lo+1]
            let lo: usize = 0;
            let hi: usize = edges.len - 1;
            while (lo + 1 < hi) {
                const mid = lo + (hi - lo) / 2;
                if (edges[mid].opos <= orig) lo = mid else hi = mid;
            }
            const e1 = edges[lo];
            const e2 = edges[lo + 1];
            const span = e2.opos -% e1.opos;
            if (span > 0) {
                newPos = e1.pos +% mulDiv(orig -% e1.opos, e2.pos -% e1.pos, span);
            } else {
                newPos = e1.pos;
            }
        }
        outline.points.items[i].setCurCoord(dim, newPos);
    }
}

/// Interpolates all remaining untouched (weak) points along `dim` using
/// TrueType-style contour IUP (`af_glyph_hints_align_weak_points`).
pub fn alignWeakPoints(outline: *AutohintOutline, dim: u8) {
    const touchMask: u16 = if (dim == 0) AutohintPointFlags.TOUCH_X else AutohintPointFlags.TOUCH_Y;
    for (c of outline.contours.items) {
        // Locate first touched point in contour
        let firstOpt: usize? = null;
        let i = c.start;
        while (i < c.end) : (i += 1) {
            if ((outline.points.items[i].flags.bits & touchMask) != 0) {
                firstOpt = i;
                break;
            }
        }
        const first = firstOpt orelse continue;

        let cur = first;
        let next = first + 1;
        while (next < c.end) : (next += 1) {
            if ((outline.points.items[next].flags.bits & touchMask) != 0) {
                if (next > cur + 1) {
                    iupAutohintRange(outline, cur + 1, next, cur, next, dim);
                }
                cur = next;
            }
        }
        if (cur == first) {
            const delta = outline.points.items[first].curCoord(dim) -% outline.points.items[first].scaledCoord(dim);
            let k = c.start;
            while (k < c.end) : (k += 1) {
                if (k != first) {
                    const orig = outline.points.items[k].scaledCoord(dim);
                    outline.points.items[k].setCurCoord(dim, orig +% delta);
                }
            }
        } else {
            iupAutohintRange(outline, cur + 1, c.end, cur, first, dim);
            iupAutohintRange(outline, c.start, first, cur, first, dim);
        }
    }
}

fn iupAutohintRange(
    outline: *AutohintOutline,
    pStart: usize,
    pEnd: usize,
    ref1: usize,
    ref2: usize,
    dim: u8,
) {
    if (pStart >= pEnd) return;
    let o1 = outline.points.items[ref1].scaledCoord(dim);
    let o2 = outline.points.items[ref2].scaledCoord(dim);
    let c1 = outline.points.items[ref1].curCoord(dim);
    let c2 = outline.points.items[ref2].curCoord(dim);
    if (o1 > o2) {
        const to = o1;
        o1 = o2;
        o2 = to;
        const tc = c1;
        c1 = c2;
        c2 = tc;
    }
    const span = o2 -% o1;
    let p = pStart;
    while (p < pEnd) : (p += 1) {
        const orig = outline.points.items[p].scaledCoord(dim);
        let val: i32 = orig;
        if (orig <= o1) {
            val = orig +% (c1 -% o1);
        } else if (orig >= o2) {
            val = orig +% (c2 -% o2);
        } else if (span > 0) {
            val = c1 +% mulDiv(orig -% o1, c2 -% c1, span);
        }
        outline.points.items[p].setCurCoord(dim, val);
    }
}

// ============================================================================
// AutohintInstance
// ============================================================================

/// High-level autohinting instance caching font-level blue zones, standard stem
/// widths, and per-glyph script classification for a `(FontRef, Size, Target)`.
pub struct AutohintInstance {
    allocator: std.mem.Allocator,
    unitsPerEm: u16,
    scale: Scale,
    styleMetrics: ScaledStyleMetrics,
    styleMap: GlyphStyleMap,

    /// Creates a new `AutohintInstance` for `font` at `size` and `target`.
    pub static fn new(
        allocator: std.mem.Allocator,
        font: FontRef,
        size: Size,
        target: Target,
    ): AutohintInstance! {
        const upem = font.unitsPerEm();
        const actualUpem = if (upem != 0) upem else 1000;
        const sc = Scale.new(size, actualUpem, target.isLight());
        let styleMap = try GlyphStyleMap.build(allocator, font);
        errdefer styleMap.deinit();

        // Derive font-level blue zones from OS/2 or hhea metrics
        let bluesBuf: [4]ScaledBlue = std.mem.zeroes([4]ScaledBlue);
        let blueCount: usize = 0;

        // Baseline blue zone (always at y = 0)
        bluesBuf[blueCount] = ScaledBlue {
            .refOrg = 0,
            .refCur = 0,
            .refFit = 0,
            .shootOrg = -@divTrunc(@as(i32, actualUpem), 64),
            .shootCur = 0,
            .shootFit = 0,
            .properties = BlueProperty.NONE,
            .isActive = true,
        };
        blueCount += 1;

        const os2Opt: Os2? = font.os2() catch null;
        if (os2 := os2Opt) {
            if (xh := os2.sxHeight()) {
                if (xh > 0) {
                    bluesBuf[blueCount] = ScaledBlue {
                        .refOrg = @as(i32, xh),
                        .refCur = 0,
                        .refFit = 0,
                        .shootOrg = @as(i32, xh) +% @divTrunc(@as(i32, actualUpem), 64),
                        .shootCur = 0,
                        .shootFit = 0,
                        .properties = BlueProperty { .bits = BlueProperty.LATIN_TOP.bits | BlueProperty.LATIN_X_HEIGHT.bits },
                        .isActive = true,
                    };
                    blueCount += 1;
                }
            }
            if (ch := os2.sCapHeight()) {
                if (ch > 0) {
                    bluesBuf[blueCount] = ScaledBlue {
                        .refOrg = @as(i32, ch),
                        .refCur = 0,
                        .refFit = 0,
                        .shootOrg = @as(i32, ch) +% @divTrunc(@as(i32, actualUpem), 64),
                        .shootCur = 0,
                        .shootFit = 0,
                        .properties = BlueProperty.LATIN_TOP,
                        .isActive = true,
                    };
                    blueCount += 1;
                }
            }
        }

        // Standard default stem width estimate (~upem / 12)
        const estStem = @max(1, @divTrunc(@as(i32, actualUpem), 12));
        let widthsX: [1]i32 = .{ estStem };
        let widthsY: [1]i32 = .{ estStem };

        const sm = ScaledStyleMetrics.init(
            styleMap.defaultScript,
            sc,
            &widthsX,
            &widthsY,
            bluesBuf[0..blueCount],
        );

        return AutohintInstance {
            .allocator = allocator,
            .unitsPerEm = actualUpem,
            .scale = sm.scale,
            .styleMetrics = sm,
            .styleMap = styleMap,
        };
    }

    pub fn deinit(*_) {
        _.styleMap.deinit();
    }

    /// Runs the full autohint pipeline on an unscaled `OutlinePen` for `gid`
    /// and emits the hinted contours into `outPen`.
    pub fn hintOutline(gid: GlyphId, unscaledPen: OutlinePen, outPen: *OutlinePen): void! {
        * = _.styleMap.get(gid);
        let outline = AutohintOutline.init(_.allocator, _.unitsPerEm);
        defer outline.deinit();

        try outline.loadFromPen(unscaledPen, _.scale);
        if (outline.points.items.len == 0) return;

        const maxStemWidth: i32 = @max(1, @divTrunc(@as(i32, _.unitsPerEm), 2));

        // Hint horizontal axis (X coords / vertical stems) unless light mode
        if (_.scale.isHorizontalHinted()) {
            let axisX = AxisHints.init(_.allocator, 0);
            defer axisX.deinit();
            try axisX.computeSegments(outline);
            axisX.linkSegments(maxStemWidth);
            try axisX.computeEdges(_.styleMetrics.axes[0], _.styleMetrics);
            hintAxisEdges(&axisX, _.styleMetrics.axes[0]);
            alignEdgePoints(&outline, axisX);
            alignStrongPoints(&outline, axisX);
            alignWeakPoints(&outline, 0);
        }

        // Hint vertical axis (Y coords / horizontal stems + blue zones)
        if (_.scale.isVerticalHinted()) {
            let axisY = AxisHints.init(_.allocator, 1);
            defer axisY.deinit();
            try axisY.computeSegments(outline);
            axisY.linkSegments(maxStemWidth);
            try axisY.computeEdges(_.styleMetrics.axes[1], _.styleMetrics);
            hintAxisEdges(&axisY, _.styleMetrics.axes[1]);
            alignEdgePoints(&outline, axisY);
            alignStrongPoints(&outline, axisY);
            alignWeakPoints(&outline, 1);
        }

        try outline.emitToPen(outPen);
    }
}
