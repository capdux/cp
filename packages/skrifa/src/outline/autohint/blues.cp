// Outline-driven blue zone computation & standard stem width measurement
// for the FreeType-compatible autohinter.
//
// Ported from `skrifa::outline::autohint::metrics::{blues, widths, scale}`
// (crates.io/skrifa@0.50.0).

const std = @import("std");
import { GlyphId } from "../../../../font-types/src/index.cp";
import { FontRef } from "../../../../read-fonts/src/index.cp";
import { Charmap } from "../../charmap.cp";
import { Size, LocationRef } from "../../instance.cp";
import { OutlinePen } from "../path.cp";
import { GlyfOutlines } from "../glyf/mod.cp";
import { CffOutlines } from "../cff/mod.cp";
import { ScriptId, ScriptClass, BlueProperty, BlueZoneSpec } from "./style.cp";
import { fullBlueZoneSpecs } from "./scripts.cp";
import { Scale, ScaledBlue, MAX_AUTOHINT_BLUES, MAX_AUTOHINT_WIDTHS, clusterWidths } from "./metrics.cp";
import { AutohintOutline, AutohintPointFlags } from "./outline.cp";
import { AxisHints } from "./topo.cp";

// ============================================================================
// Extremum Measurement (Flat vs Round Contour Classification)
// ============================================================================

/// Result of measuring the top or bottom vertical extremum of a single glyph outline.
pub struct BlueMeasurement {
    /// Measured Y coordinate in unscaled font units.
    y: i32,
    /// True if the extremum lies on a curved (round / overshoot) segment,
    /// false if it lies on a flat horizontal segment.
    isRound: bool,
    /// True if the glyph had a valid non-empty outline.
    valid: bool,
}

/// Measures the vertical extremum (`findTop == true` for maximum Y, `false` for
/// minimum Y) of `outline` and classifies whether the extremum is flat or round
/// (matching FreeType `af_latin_metrics_init_blues`).
pub fn measureOutlineBlueExtremum(outline: AutohintOutline, findTop: bool): BlueMeasurement {
    const pts = outline.points.items;
    if (pts.len == 0) {
        return BlueMeasurement { .y = 0, .isRound = false, .valid = false };
    }

    let bestIdx: usize = 0;
    let bestY: i32 = pts[0].fy;
    let i: usize = 1;
    while (i < pts.len) : (i += 1) {
        if (findTop) {
            if (pts[i].fy > bestY) {
                bestY = pts[i].fy;
                bestIdx = i;
            }
        } else {
            if (pts[i].fy < bestY) {
                bestY = pts[i].fy;
                bestIdx = i;
            }
        }
    }

    // Determine whether the extremum is round or flat by inspecting neighbors
    const bestPt = pts[bestIdx];
    let isRound = bestPt.flags.isOffCurve();
    if (!isRound) {
        const prevPt = pts[bestPt.prev];
        const nextPt = pts[bestPt.next];
        if (prevPt.flags.isOffCurve() or nextPt.flags.isOffCurve()) {
            // Check if there is a flat horizontal neighbor at the same Y
            const flatPrev = (!prevPt.flags.isOffCurve() and prevPt.fy == bestY and prevPt.fx != bestPt.fx);
            const flatNext = (!nextPt.flags.isOffCurve() and nextPt.fy == bestY and nextPt.fx != bestPt.fx);
            if (!flatPrev and !flatNext) {
                isRound = true;
            }
        }
    }

    return BlueMeasurement {
        .y = bestY,
        .isRound = isRound,
        .valid = true,
    };
}

/// Computes the median of a slice of `i32` values (sorts a small local copy).
pub fn medianI32(values: []const i32): i32 {
    if (values.len == 0) return 0;
    let buf: [64]i32 = std.mem.zeroes([64]i32);
    const n = @min(values.len, 64);
    let i: usize = 0;
    while (i < n) : (i += 1) {
        buf[i] = values[i];
    }
    let a: usize = 1;
    while (a < n) : (a += 1) {
        const key = buf[a];
        let b = a;
        while (b > 0 and buf[b - 1] > key) {
            buf[b] = buf[b - 1];
            b -= 1;
        }
        buf[b] = key;
    }
    return buf[n / 2];
}

// ============================================================================
// UnscaledStyleMetrics — Font-Level Measured Blues & Standard Widths
// ============================================================================

/// Unscaled blue zones and standard stem widths measured directly from a font's
/// glyph outlines for a specific `ScriptId`.
pub struct UnscaledStyleMetrics {
    scriptId: ScriptId,
    blues: [MAX_AUTOHINT_BLUES]ScaledBlue,
    blueCount: usize,
    widthsX: [MAX_AUTOHINT_WIDTHS]i32,
    widthCountX: usize,
    widthsY: [MAX_AUTOHINT_WIDTHS]i32,
    widthCountY: usize,

    pub static fn empty(scriptId: ScriptId): UnscaledStyleMetrics {
        return UnscaledStyleMetrics {
            .scriptId = scriptId,
            .blues = std.mem.zeroes([MAX_AUTOHINT_BLUES]ScaledBlue),
            .blueCount = 0,
            .widthsX = std.mem.zeroes([MAX_AUTOHINT_WIDTHS]i32),
            .widthCountX = 0,
            .widthsY = std.mem.zeroes([MAX_AUTOHINT_WIDTHS]i32),
            .widthCountY = 0,
        };
    }

    /// Measures blue zones and standard stem widths for `scriptId` by loading
    /// the representative sample glyphs from `font` at `location`.
    pub static fn compute(
        allocator: std.mem.Allocator,
        font: FontRef,
        scriptId: ScriptId,
        location: LocationRef,
    ): UnscaledStyleMetrics! {
        let res = UnscaledStyleMetrics.empty(scriptId);
        const cmap = Charmap.new(font);
        const glyfOpt = GlyfOutlines.new(font);
        const cffOpt = CffOutlines.new(font);
        const upem = font.unitsPerEm();
        const actualUpem = if (upem != 0) upem else 1000;
        const unitScale = Scale.new(Size.unscaled(), actualUpem, false);

        // 1. Measure blue zones from script blue specs
        const specs = fullBlueZoneSpecs(scriptId);
        let pen = OutlinePen.init(allocator);
        defer pen.deinit();
        let outline = AutohintOutline.init(allocator, actualUpem);
        defer outline.deinit();

        for (spec of specs) {
            if (res.blueCount >= MAX_AUTOHINT_BLUES) break;
            let flats: [32]i32 = std.mem.zeroes([32]i32);
            let flatCount: usize = 0;
            let rounds: [32]i32 = std.mem.zeroes([32]i32);
            let roundCount: usize = 0;
            const isTop = spec.properties.isTop();

            for (ch of spec.chars) {
                const gid = cmap.map(@as(u32, ch)) orelse continue;
                pen.clear();
                const ok = drawUnscaledGlyph(allocator, glyfOpt, cffOpt, gid, location, &pen);
                if (!ok or pen.isEmpty()) continue;

                try outline.loadFromPen(pen, unitScale);
                const m = measureOutlineBlueExtremum(outline, isTop);
                if (!m.valid) continue;
                if (m.isRound) {
                    if (roundCount < rounds.len) {
                        rounds[roundCount] = m.y;
                        roundCount += 1;
                    }
                } else {
                    if (flatCount < flats.len) {
                        flats[flatCount] = m.y;
                        flatCount += 1;
                    }
                }
            }

            if (flatCount == 0 and roundCount == 0) continue;

            let refVal: i32 = 0;
            let shootVal: i32 = 0;
            if (flatCount > 0 and roundCount > 0) {
                refVal = medianI32(flats[0..flatCount]);
                shootVal = medianI32(rounds[0..roundCount]);
            } else if (flatCount > 0) {
                refVal = medianI32(flats[0..flatCount]);
                shootVal = refVal;
            } else {
                refVal = medianI32(rounds[0..roundCount]);
                shootVal = refVal;
            }

            // Ensure shoot is on the outer side of ref (top: shoot >= ref, bottom: shoot <= ref)
            if (isTop) {
                if (shootVal < refVal) shootVal = refVal;
            } else {
                if (shootVal > refVal) shootVal = refVal;
            }

            res.blues[res.blueCount] = ScaledBlue {
                .refOrg = refVal,
                .refCur = 0,
                .refFit = 0,
                .shootOrg = shootVal,
                .shootCur = 0,
                .shootFit = 0,
                .properties = spec.properties,
                .isActive = true,
            };
            res.blueCount += 1;
        }

        // 2. Measure standard stem widths from script's standardChars
        const sc = ScriptClass.forId(scriptId);
        let rawWidthsX: [64]i32 = std.mem.zeroes([64]i32);
        let rawCountX: usize = 0;
        let rawWidthsY: [64]i32 = std.mem.zeroes([64]i32);
        let rawCountY: usize = 0;
        const maxStem = @max(1, @divTrunc(@as(i32, actualUpem), 2));

        let axisX = AxisHints.init(allocator, 0);
        defer axisX.deinit();
        let axisY = AxisHints.init(allocator, 1);
        defer axisY.deinit();

        for (stdCh of sc.standardChars) {
            if (stdCh == 0) continue;
            const gid = cmap.map(@as(u32, stdCh)) orelse continue;
            pen.clear();
            const ok = drawUnscaledGlyph(allocator, glyfOpt, cffOpt, gid, location, &pen);
            if (!ok or pen.isEmpty()) continue;

            try outline.loadFromPen(pen, unitScale);

            try axisX.computeSegments(outline);
            axisX.linkSegments(maxStem);
            for (seg of axisX.segments.items) {
                if (seg.hasLink() and seg.linkIdx < axisX.segments.items.len) {
                    const other = axisX.segments.items[seg.linkIdx];
                    const d = @as(i32, other.pos) -% @as(i32, seg.pos);
                    const absD = if (d < 0) -d else d;
                    if (absD > 0 and rawCountX < rawWidthsX.len) {
                        rawWidthsX[rawCountX] = absD;
                        rawCountX += 1;
                    }
                }
            }

            try axisY.computeSegments(outline);
            axisY.linkSegments(maxStem);
            for (seg of axisY.segments.items) {
                if (seg.hasLink() and seg.linkIdx < axisY.segments.items.len) {
                    const other = axisY.segments.items[seg.linkIdx];
                    const d = @as(i32, other.pos) -% @as(i32, seg.pos);
                    const absD = if (d < 0) -d else d;
                    if (absD > 0 and rawCountY < rawWidthsY.len) {
                        rawWidthsY[rawCountY] = absD;
                        rawCountY += 1;
                    }
                }
            }
        }

        res.widthCountX = clusterWidths(rawWidthsX[0..rawCountX], actualUpem, &res.widthsX);
        res.widthCountY = clusterWidths(rawWidthsY[0..rawCountY], actualUpem, &res.widthsY);

        return res;
    }
}

fn drawUnscaledGlyph(
    allocator: std.mem.Allocator,
    glyfOpt: GlyfOutlines?,
    cffOpt: CffOutlines?,
    gid: GlyphId,
    location: LocationRef,
    pen: *OutlinePen,
): bool {
    if (glyf := glyfOpt) {
        * = glyf.draw(allocator, gid, Size.unscaled(), location, null, pen) catch return false;
        return true;
    }
    if (cff := cffOpt) {
        * = cff.draw(allocator, gid, Size.unscaled(), location, false, pen) catch return false;
        return true;
    }
    return false;
}
