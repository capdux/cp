// CJK & Indic autohinting support (blue zones, horizontal/vertical stem
// linking, and edge grid-fitting for East Asian & South Asian scripts).
//
// Ported from `skrifa::outline::autohint::{metrics/blues, topo, hint}` CJK/Indic paths
// (crates.io/skrifa@0.50.0).

const std = @import("std");
import { mulFix, mulDiv, round26Dot6 } from "../glyf/hint/math.cp";
import { ScriptGroup, ScriptId, BlueProperty } from "./style.cp";
import { ScaledBlue, ScaledAxisMetrics, ScaledStyleMetrics } from "./metrics.cp";
import { AutohintOutline, Direction } from "./outline.cp";
import { AxisHints, Edge, Segment, INVALID_INDEX, SEGMENT_FLAG_DONE } from "./topo.cp";

// ============================================================================
// CJK Blue Zone & Metric Constants
// ============================================================================

/// Standard CJK vertical blue zone indices:
/// 0 = CJK top horizontal strokes, 1 = CJK bottom horizontal strokes,
/// 2 = CJK left vertical strokes (optional), 3 = CJK right vertical strokes (optional).
pub const CJK_BLUE_TOP_INDEX: usize = 0;
pub const CJK_BLUE_BOTTOM_INDEX: usize = 1;
pub const CJK_BLUE_LEFT_INDEX: usize = 2;
pub const CJK_BLUE_RIGHT_INDEX: usize = 3;

/// Maximum stem width ratio for CJK glyphs (relative to `unitsPerEm`).
pub const CJK_MAX_STEM_RATIO_DENOM: i32 = 8;

// ============================================================================
// CJK Segment Linking & Stem Detection
// ============================================================================

/// Links opposite-direction segments for CJK ideographs using tighter stem
/// width bounds and overlap weighting tuned for dense Han/Hangul strokes
/// (matching FreeType `af_cjk_hints_link_segments`).
pub fn linkCjkSegments(axis: *AxisHints, unitsPerEm: u16) {
    let segs = axis.segments.items;
    const n = segs.len;
    if (n < 2) return;

    const maxWidth: i32 = @max(1, @divTrunc(@as(i32, unitsPerEm), CJK_MAX_STEM_RATIO_DENOM));
    const minOverlap: i32 = @max(1, @divTrunc(@as(i32, unitsPerEm), 32));

    let i: usize = 0;
    while (i < n) : (i += 1) {
        let j = i + 1;
        while (j < n) : (j += 1) {
            if (!segs[i].dir.isOpposite(segs[j].dir)) continue;

            const overlapMin = @max(@as(i32, segs[i].minCoord), @as(i32, segs[j].minCoord));
            const overlapMax = @min(@as(i32, segs[i].maxCoord), @as(i32, segs[j].maxCoord));
            const overlap = overlapMax -% overlapMin;
            if (overlap < minOverlap) continue;

            const rawDist = @as(i32, segs[j].pos) -% @as(i32, segs[i].pos);
            const absDist = if (rawDist < 0) -rawDist else rawDist;
            if (absDist == 0 or absDist > maxWidth) continue;

            // CJK scoring penalizes distance strongly and rewards long parallel strokes
            const score = absDist *% 128 -% overlap *% 4;
            if (score < segs[i].score) {
                segs[i].score = score;
                segs[i].linkIdx = @intCast(j);
            }
            if (score < segs[j].score) {
                segs[j].score = score;
                segs[j].linkIdx = @intCast(i);
            }
        }
    }

    // Symmetrize links; non-mutual links become serif references
    let k: usize = 0;
    while (k < n) : (k += 1) {
        const link = segs[k].linkIdx;
        if (link == INVALID_INDEX) continue;
        if (segs[link].linkIdx != @as(u16, @intCast(k))) {
            segs[k].serifIdx = link;
            segs[k].linkIdx = INVALID_INDEX;
        }
    }
}

// ============================================================================
// CJK Edge Grid-Fitting (FreeType af_cjk_hint_edges)
// ============================================================================

/// Grid-fits edges for CJK glyphs with strict stroke-order preservation so
/// dense horizontal/vertical bars in Han characters never collide or invert.
pub fn hintCjkEdges(axis: *AxisHints, axisMetrics: ScaledAxisMetrics) {
    let edges = axis.edges.items;
    const n = edges.len;
    if (n == 0) return;

    // Pass 1: Snap blue-zone edges
    let i: usize = 0;
    while (i < n) : (i += 1) {
        if (bluePos := edges[i].blueEdgePos) {
            edges[i].pos = bluePos;
            edges[i].markDone();
        }
    }

    // Pass 2: Snap linked stems with minimum 1px thickness and non-collision guard
    let lastAnchorPos: i32 = std.math.minInt(i32);
    let k: usize = 0;
    while (k < n) : (k += 1) {
        if (edges[k].isDone()) {
            lastAnchorPos = edges[k].pos;
            continue;
        }
        if (edges[k].hasLink() and edges[k].linkIdx < n) {
            const link = edges[k].linkIdx;
            if (edges[link].isDone()) {
                const origDist = edges[k].opos -% edges[link].opos;
                const w = axisMetrics.computeStemWidth(origDist, false, true);
                edges[k].pos = edges[link].pos +% w;
                edges[k].markDone();
            } else if (k < link) {
                const origDist = edges[link].opos -% edges[k].opos;
                const w = axisMetrics.computeStemWidth(origDist, false, true);
                let p1 = round26Dot6(edges[k].opos);
                // Prevent collapsing onto previous stem if originally separated
                if (lastAnchorPos != std.math.minInt(i32) and p1 <= lastAnchorPos) {
                    p1 = lastAnchorPos +% 64;
                }
                edges[k].pos = p1;
                edges[link].pos = p1 +% w;
                edges[k].markDone();
                edges[link].markDone();
                lastAnchorPos = edges[link].pos;
            }
        }
    }

    // Pass 3: Snap remaining unlinked edges while preserving monotonic order
    let u: usize = 0;
    while (u < n) : (u += 1) {
        if (edges[u].isDone()) continue;
        let pos = round26Dot6(edges[u].opos);
        if (u > 0 and edges[u - 1].isDone() and pos < edges[u - 1].pos) {
            pos = edges[u - 1].pos;
        }
        edges[u].pos = pos;
        edges[u].markDone();
    }
}

// ============================================================================
// Indic Top-To-Bottom Edge Grid-Fitting
// ============================================================================

/// Grid-fits vertical edges for Indic scripts (Devanagari, Bengali, Gurmukhi)
/// from top to bottom so the hanging shirorekha headline anchors the glyph
/// cleanly on a pixel boundary before descending strokes are fitted.
pub fn hintIndicEdgesTopToBottom(axis: *AxisHints, axisMetrics: ScaledAxisMetrics) {
    let edges = axis.edges.items;
    const n = edges.len;
    if (n == 0) return;

    // Pass 1: Snap blue zones (top shirorekha bar first)
    let i: usize = n;
    while (i > 0) {
        i -= 1;
        if (bluePos := edges[i].blueEdgePos) {
            edges[i].pos = bluePos;
            edges[i].markDone();
        }
    }

    // Pass 2: Traverse top-to-bottom to anchor stems from the headline downwards
    let k: usize = n;
    while (k > 0) {
        k -= 1;
        if (edges[k].isDone()) continue;
        if (edges[k].hasLink() and edges[k].linkIdx < n) {
            const link = edges[k].linkIdx;
            if (edges[link].isDone()) {
                const origDist = edges[k].opos -% edges[link].opos;
                const w = axisMetrics.computeStemWidth(origDist, false, true);
                edges[k].pos = edges[link].pos +% w;
                edges[k].markDone();
            } else if (link < k) {
                const origDist = edges[k].opos -% edges[link].opos;
                const w = axisMetrics.computeStemWidth(origDist, false, true);
                const topPos = round26Dot6(edges[k].opos);
                edges[k].pos = topPos;
                edges[link].pos = topPos -% w;
                edges[k].markDone();
                edges[link].markDone();
            }
        } else {
            edges[k].pos = round26Dot6(edges[k].opos);
            edges[k].markDone();
        }
    }
}
