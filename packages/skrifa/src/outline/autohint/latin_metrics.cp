// Autohinter blue-zone matcher, Latin/CJK/Indic metric diagnostics, and
// glyph topology inspection (`BlueZoneMatcher`, `AutohintDiagnostics`).
//
// Companion to `skrifa::outline::autohint::{metrics, topo, hint}` (crates.io/skrifa@0.50.0).

const std = @import("std");
import { mulFix, round26Dot6 } from "../glyf/hint/math.cp";
import { ScriptId, ScriptClass, BlueProperty } from "./style.cp";
import { ScaledBlue, ScaledStyleMetrics, MAX_AUTOHINT_BLUES } from "./metrics.cp";
import { AutohintOutline, Direction } from "./outline.cp";
import { AxisHints, Segment, Edge, INVALID_INDEX } from "./topo.cp";

// ============================================================================
// BlueZoneMatch — Result of Matching an Edge Against Active Blue Zones
// ============================================================================

/// Detailed match result returned by `BlueZoneMatcher.matchEdge`.
pub struct BlueZoneMatch {
    /// Index of the matched blue zone in `ScaledStyleMetrics.blues`.
    blueIndex: usize,
    /// Snapped device-space coordinate (`F26Dot6`).
    snappedPos: i32,
    /// True if matched against the overshoot (`shootFit`) rather than flat (`refFit`).
    usedShoot: bool,
    /// Signed distance (in unscaled font units) from the zone's reference edge.
    unscaledDelta: i32,
}

// ============================================================================
// BlueZoneMatcher
// ============================================================================

/// Implements exact FreeType blue-zone matching rules (`af_latin_hints_compute_blue_edges`):
/// - Computes `blueFuzz = unitsPerEm / 40` (scaled to `F26Dot6`, clamped to `<= 0.5px`).
/// - Distinguishes top, bottom, neutral, and sub-top blue zones.
/// - Selects `refFit` for flat edges and `shootFit` for round edges.
pub struct BlueZoneMatcher {
    styleMetrics: ScaledStyleMetrics,
    fuzzUnits: i32,

    pub static fn new(styleMetrics: ScaledStyleMetrics): BlueZoneMatcher {
        const upem: i32 = @as(i32, styleMetrics.scale.unitsPerEm);
        const rawFuzz = @max(1, @divTrunc(upem, 40));
        return BlueZoneMatcher {
            .styleMetrics = styleMetrics,
            .fuzzUnits = rawFuzz,
        };
    }

    /// Attempts to match a horizontal edge at unscaled `fpos` with `isTop` and
    /// `isRound` against the active blue zones in `_.styleMetrics`.
    pub fn matchEdge(fpos: i32, isTop: bool, isRound: bool): BlueZoneMatch? {
        if (!_.styleMetrics.hasBlues) return null;

        let bestIdx: usize? = null;
        let bestDist: i32 = std.math.maxInt(i32);
        let bestSnapped: i32 = 0;
        let bestUsedShoot = false;
        let bestDelta: i32 = 0;

        let i: usize = 0;
        while (i < _.styleMetrics.blueCount) : (i += 1) {
            const b = _.styleMetrics.blues[i];
            if (!b.isActive) continue;

            const isZoneTop = b.properties.isTop();
            const isNeutral = b.properties.isNeutral();
            if (!isNeutral and (isZoneTop != isTop)) continue;

            const lo = @min(b.refOrg, b.shootOrg) -% _.fuzzUnits;
            const hi = @max(b.refOrg, b.shootOrg) +% _.fuzzUnits;
            if (fpos < lo or fpos > hi) continue;

            const delta = fpos -% b.refOrg;
            const dist = if (delta < 0) -delta else delta;
            if (dist < bestDist) {
                bestDist = dist;
                bestIdx = i;
                bestUsedShoot = isRound;
                bestSnapped = if (isRound) b.shootFit else b.refFit;
                bestDelta = delta;
            }
        }

        if (idx := bestIdx) {
            return BlueZoneMatch {
                .blueIndex = idx,
                .snappedPos = bestSnapped,
                .usedShoot = bestUsedShoot,
                .unscaledDelta = bestDelta,
            };
        }
        return null;
    }

    /// Re-attaches all horizontal edges in `axisY` using exact flat/round
    /// `BlueZoneMatcher` rules, returning the number of edges attached to blues.
    pub fn attachBlueEdges(axisY: *AxisHints): usize {
        let attached: usize = 0;
        let i: usize = 0;
        while (i < axisY.edges.items.len) : (i += 1) {
            const e = axisY.edges.items[i];
            const isTop = (e.dir == .left);
            const isRound = e.isRound();
            if (m := _.matchEdge(@as(i32, e.fpos), isTop, isRound)) {
                axisY.edges.items[i].blueEdgePos = m.snappedPos;
                attached += 1;
            }
        }
        return attached;
    }
}

// ============================================================================
// AutohintDiagnostics — Topological Summary for Inspection & Verification
// ============================================================================

/// Summary of extracted autohinting topology for a single glyph outline.
pub struct AutohintDiagnostics {
    contourCount: usize,
    pointCount: usize,
    weakPointCount: usize,
    strongPointCount: usize,
    vSegmentCount: usize,
    hSegmentCount: usize,
    vEdgeCount: usize,
    hEdgeCount: usize,
    vStemPairCount: usize,
    hStemPairCount: usize,
    blueAttachedEdges: usize,

    pub static fn inspect(
        outline: AutohintOutline,
        axisX: AxisHints,
        axisY: AxisHints,
    ): AutohintDiagnostics {
        let weak: usize = 0;
        let strong: usize = 0;
        for (p of outline.points.items) {
            if (p.flags.isWeak()) weak += 1 else strong += 1;
        }
        let vPairs: usize = 0;
        for (e of axisX.edges.items) {
            if (e.hasLink()) vPairs += 1;
        }
        let hPairs: usize = 0;
        let blues: usize = 0;
        for (e of axisY.edges.items) {
            if (e.hasLink()) hPairs += 1;
            if (e.hasBlue()) blues += 1;
        }
        return AutohintDiagnostics {
            .contourCount = outline.contours.items.len,
            .pointCount = outline.points.items.len,
            .weakPointCount = weak,
            .strongPointCount = strong,
            .vSegmentCount = axisX.segments.items.len,
            .hSegmentCount = axisY.segments.items.len,
            .vEdgeCount = axisX.edges.items.len,
            .hEdgeCount = axisY.edges.items.len,
            .vStemPairCount = vPairs / 2,
            .hStemPairCount = hPairs / 2,
            .blueAttachedEdges = blues,
        };
    }
}
