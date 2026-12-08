// Autohinter scale, blue zone metrics, and stem width clustering.
//
// Ported from `skrifa::outline::autohint::metrics::{mod, blues, scale, widths}`
// (crates.io/skrifa@0.50.0).

const std = @import("std");
import { Fixed } from "../../../../font-types/src/index.cp";
import { Size } from "../../instance.cp";
import { mulFix, round26Dot6 } from "../glyf/hint/math.cp";
import { ScriptId, ScriptClass, BlueProperty } from "./style.cp";

// ============================================================================
// Constants
// ============================================================================

/// Maximum number of blue zones per style.
pub const MAX_AUTOHINT_BLUES: usize = 16;

/// Maximum number of standard stem widths per axis.
pub const MAX_AUTOHINT_WIDTHS: usize = 16;

// ============================================================================
// Scale — Autohinter Scaling Parameters
// ============================================================================

/// Scaling configuration for a single autohinted glyph/style instance.
pub struct Scale {
    /// 16.16 fixed-point horizontal scale factor (`xScale`).
    xScale: i32,
    /// 16.16 fixed-point vertical scale factor (`yScale`).
    yScale: i32,
    /// Horizontal subpixel delta (F26Dot6).
    xDelta: i32,
    /// Vertical subpixel delta (F26Dot6).
    yDelta: i32,
    /// Font units per em.
    unitsPerEm: u16,
    /// Pixel size (ppem).
    ppem: f32,
    /// Hinting flags: bit 0 = no horizontal hinting (light mode), bit 1 = no vertical hinting.
    flags: u32,

    pub const NO_HORIZONTAL: u32 = 1 << 0;
    pub const NO_VERTICAL: u32 = 1 << 1;
    pub const STEM_DARKENING: u32 = 1 << 2;

    pub static fn new(size: Size, unitsPerEm: u16, isLight: bool): Scale {
        const ppemVal = size.ppem() orelse @as(f32, @floatFromInt(unitsPerEm));
        const sc = size.fixedLinearScale(unitsPerEm).toBits();
        return Scale {
            .xScale = sc,
            .yScale = sc,
            .xDelta = 0,
            .yDelta = 0,
            .unitsPerEm = unitsPerEm,
            .ppem = ppemVal,
            .flags = if (isLight) NO_HORIZONTAL else 0,
        };
    }

    pub fn isHorizontalHinted(): bool {
        return (_.flags & NO_HORIZONTAL) == 0;
    }

    pub fn isVerticalHinted(): bool {
        return (_.flags & NO_VERTICAL) == 0;
    }

    /// Scales an X font-unit coordinate to F26Dot6.
    pub fn scaleX(val: i32): i32 {
        return mulFix(val, _.xScale) +% _.xDelta;
    }

    /// Scales a Y font-unit coordinate to F26Dot6.
    pub fn scaleY(val: i32): i32 {
        return mulFix(val, _.yScale) +% _.yDelta;
    }
}

// ============================================================================
// ScaledWidth & ScaledBlue
// ============================================================================

/// A standard stem width in both unscaled (font units) and scaled (`F26Dot6`) space.
pub struct ScaledWidth {
    /// Original unscaled width in font units.
    org: i32,
    /// Scaled width in `F26Dot6` pixels.
    cur: i32,
    /// Grid-fitted width in `F26Dot6` pixels.
    fit: i32,

    pub static fn zero(): ScaledWidth {
        return ScaledWidth { .org = 0, .cur = 0, .fit = 0 };
    }
}

/// A horizontal alignment (blue) zone in unscaled and scaled `F26Dot6` coordinates.
pub struct ScaledBlue {
    /// Reference (flat) position in unscaled font units.
    refOrg: i32,
    /// Reference position scaled to `F26Dot6`.
    refCur: i32,
    /// Grid-fitted reference position (`F26Dot6`).
    refFit: i32,
    /// Overshoot position in unscaled font units.
    shootOrg: i32,
    /// Overshoot position scaled to `F26Dot6`.
    shootCur: i32,
    /// Grid-fitted overshoot position (`F26Dot6`).
    shootFit: i32,
    /// Blue zone property flags (top, x-height, neutral, etc.).
    properties: BlueProperty,
    /// True if this blue zone is active at the current pixel size.
    isActive: bool,

    pub static fn zero(): ScaledBlue {
        return ScaledBlue {
            .refOrg = 0,
            .refCur = 0,
            .refFit = 0,
            .shootOrg = 0,
            .shootCur = 0,
            .shootFit = 0,
            .properties = BlueProperty.NONE,
            .isActive = false,
        };
    }
}

// ============================================================================
// ScaledAxisMetrics & ScaledStyleMetrics
// ============================================================================

/// Scaled autohinter metrics for one axis (horizontal = 0, vertical = 1).
pub struct ScaledAxisMetrics {
    /// Axis dimension (`0` = horizontal / X, `1` = vertical / Y).
    dim: u8,
    /// 16.16 fixed-point scale factor (may be adjusted by blue zone x-height snapping).
    scale: i32,
    /// Subpixel offset (`F26Dot6`).
    delta: i32,
    /// Standard stem widths for this axis (sorted ascending).
    widths: [MAX_AUTOHINT_WIDTHS]ScaledWidth,
    widthCount: usize,
    /// Edge distance threshold (`F26Dot6`) below which edges merge.
    edgeDistanceThreshold: i32,
    /// Standard stem width (`F26Dot6`).
    standardWidth: i32,
    /// True if extra light mode (do not thicken thin stems).
    extraLight: bool,

    pub static fn init(dim: u8, scale: i32): ScaledAxisMetrics {
        return ScaledAxisMetrics {
            .dim = dim,
            .scale = scale,
            .delta = 0,
            .widths = std.mem.zeroes([MAX_AUTOHINT_WIDTHS]ScaledWidth),
            .widthCount = 0,
            .edgeDistanceThreshold = 16,
            .standardWidth = 64,
            .extraLight = false,
        };
    }

    /// Snaps a scaled stem width `width` (`F26Dot6`) to the closest standard
    /// width in this axis, matching FreeType's `af_latin_snap_width`.
    pub fn snapWidth(width: i32): i32 {
        let bestDist: i32 = 64 + 32 + 2; // 1.53 px tolerance
        let bestWidth: i32 = width;
        let i: usize = 0;
        while (i < _.widthCount) : (i += 1) {
            const w = _.widths[i].fit;
            const diff = width -% w;
            const dist = if (diff < 0) -diff else diff;
            if (dist < bestDist) {
                bestDist = dist;
                bestWidth = w;
            }
        }
        return bestWidth;
    }

    /// Computes grid-fitted stem width from a raw scaled distance `dist`,
    /// preserving minimum 1-pixel visibility and applying stem snapping.
    pub fn computeStemWidth(dist: i32, isSerif: bool, isBase: bool): i32 {
        const sign: i32 = if (dist < 0) -1 else 1;
        let absDist = if (dist < 0) -dist else dist;
        if (isSerif and !isBase) {
            // Serifs can stay thinner than main stems
            absDist = round26Dot6(absDist);
            if (absDist < 32) absDist = 32;
            return absDist * sign;
        }
        absDist = _.snapWidth(absDist);
        if (_.extraLight) {
            return absDist * sign;
        }
        // Standard FreeType stem rounding with 1px floor
        if (absDist < 64) {
            absDist = 64;
        } else {
            absDist = round26Dot6(absDist);
        }
        return absDist * sign;
    }
}

/// Complete scaled metrics for a script style at a given `Size`.
pub struct ScaledStyleMetrics {
    scriptId: ScriptId,
    scale: Scale,
    /// Horizontal axis (`axes[0]`: vertical stems, X coords) and
    /// Vertical axis (`axes[1]`: horizontal stems, Y coords).
    axes: [2]ScaledAxisMetrics,
    /// Scaled blue zones (vertical axis).
    blues: [MAX_AUTOHINT_BLUES]ScaledBlue,
    blueCount: usize,
    /// True if blue zones should be snapped.
    hasBlues: bool,

    /// Initializes `ScaledStyleMetrics` from `scriptId`, `scale`, unscaled
    /// blue zone `(refOrg, shootOrg, prop)` specs, and unscaled stem widths.
    pub static fn init(
        scriptId: ScriptId,
        scale: Scale,
        unscaledWidthsX: []const i32,
        unscaledWidthsY: []const i32,
        unscaledBlues: []const ScaledBlue,
    ): ScaledStyleMetrics {
        let m = ScaledStyleMetrics {
            .scriptId = scriptId,
            .scale = scale,
            .axes = .{
                ScaledAxisMetrics.init(0, scale.xScale),
                ScaledAxisMetrics.init(1, scale.yScale),
            },
            .blues = std.mem.zeroes([MAX_AUTOHINT_BLUES]ScaledBlue),
            .blueCount = 0,
            .hasBlues = false,
        };

        // 1. Copy and scale blue zones; apply x-height vertical scale adjustment
        const nb = @min(unscaledBlues.len, MAX_AUTOHINT_BLUES);
        let i: usize = 0;
        while (i < nb) : (i += 1) {
            m.blues[i] = unscaledBlues[i];
        }
        m.blueCount = nb;
        m.scaleBlues();

        // 2. Scale stem widths for X and Y axes
        m.scaleAxisWidths(0, unscaledWidthsX);
        m.scaleAxisWidths(1, unscaledWidthsY);

        return m;
    }

    fn scaleBlues(*_) {
        if (_.blueCount == 0) return;
        let yScale = _.axes[1].scale;

        // X-height blue zone scale boost (FreeType af_latin_metrics_scale_dim):
        // If scaled x-height is close to an integer pixel, slightly adjust yScale
        // so that x-height lands squarely on an integer pixel.
        let i: usize = 0;
        while (i < _.blueCount) : (i += 1) {
            if (_.blues[i].properties.isXHeight() and _.blues[i].refOrg > 0) {
                const scaled = mulFix(_.blues[i].refOrg, yScale);
                const fitted = if (scaled < 48) 0 else round26Dot6(scaled);
                if (fitted > 0 and scaled > 0) {
                    const diff = fitted -% scaled;
                    if (diff > -16 and diff < 32) {
                        const newScale: i64 = @divTrunc(@as(i64, yScale) * @as(i64, fitted), @as(i64, scaled));
                        yScale = @intCast(std.math.clamp(newScale, 1, std.math.maxInt(i32)));
                        _.axes[1].scale = yScale;
                        _.scale.yScale = yScale;
                    }
                }
                break;
            }
        }

        // Compute scaled & fitted coordinates for every blue zone
        let k: usize = 0;
        while (k < _.blueCount) : (k += 1) {
            let b = &_.blues[k];
            b.refCur = mulFix(b.refOrg, yScale);
            b.refFit = round26Dot6(b.refCur);
            b.shootCur = mulFix(b.shootOrg, yScale);
            b.shootFit = round26Dot6(b.shootCur);
            // Suppress overshoot if |shoot - ref| < 0.75 px (48 in F26Dot6)
            const diff = b.shootCur -% b.refCur;
            const absDiff = if (diff < 0) -diff else diff;
            if (absDiff < 48) {
                b.shootFit = b.refFit;
            }
            b.isActive = true;
        }
        _.hasBlues = true;
    }

    fn scaleAxisWidths(*_, dim: usize, unscaledWidths: []const i32) {
        let axis = &_.axes[dim];
        const sc = axis.scale;
        const n = @min(unscaledWidths.len, MAX_AUTOHINT_WIDTHS);
        let i: usize = 0;
        while (i < n) : (i += 1) {
            const org = unscaledWidths[i];
            const cur = mulFix(org, sc);
            const fit = if (cur < 64) 64 else round26Dot6(cur);
            axis.widths[i] = ScaledWidth { .org = org, .cur = cur, .fit = fit };
        }
        axis.widthCount = n;
        if (n > 0) {
            axis.standardWidth = axis.widths[0].cur;
            axis.extraLight = (axis.widths[0].cur < 40);
            axis.edgeDistanceThreshold = @max(16, @divTrunc(axis.widths[0].cur, 4));
        }
    }

    /// Checks whether a vertical edge coordinate `orgY` (unscaled) falls within
    /// any active blue zone; if so, returns the snapped `F26Dot6` coordinate.
    pub fn snapToBlue(orgY: i32, isTopEdge: bool): i32? {
        if (!_.hasBlues) return null;
        const fuzzVal: i32 = @max(1, @divTrunc(_.scale.unitsPerEm, 40));
        let i: usize = 0;
        while (i < _.blueCount) : (i += 1) {
            const b = _.blues[i];
            if (!b.isActive) continue;
            if (b.properties.isTop() != isTopEdge and !b.properties.isNeutral()) continue;
            const lo = @min(b.refOrg, b.shootOrg) -% fuzzVal;
            const hi = @max(b.refOrg, b.shootOrg) +% fuzzVal;
            if (orgY >= lo and orgY <= hi) {
                return b.refFit;
            }
        }
        return null;
    }
}

// ============================================================================
// Stem Width Clustering Helper
// ============================================================================

/// Clusters raw stem width observations into at most `MAX_AUTOHINT_WIDTHS`
/// sorted representative widths (matching `skrifa::outline::autohint::metrics::widths`).
pub fn clusterWidths(rawWidths: []const i32, unitsPerEm: u16, out: *[MAX_AUTOHINT_WIDTHS]i32): usize {
    if (rawWidths.len == 0) return 0;
    let sorted: [64]i32 = std.mem.zeroes([64]i32);
    const n = @min(rawWidths.len, 64);
    let i: usize = 0;
    while (i < n) : (i += 1) {
        sorted[i] = rawWidths[i];
    }
    // Insertion sort ascending
    let a: usize = 1;
    while (a < n) : (a += 1) {
        const key = sorted[a];
        let b: usize = a;
        while (b > 0 and sorted[b - 1] > key) {
            sorted[b] = sorted[b - 1];
            b -= 1;
        }
        sorted[b] = key;
    }

    // Merge widths within threshold (upem / 32)
    const threshold: i32 = @max(1, @divTrunc(@as(i32, unitsPerEm), 32));
    let outCount: usize = 0;
    let k: usize = 0;
    while (k < n and outCount < MAX_AUTOHINT_WIDTHS) {
        let sum: i64 = sorted[k];
        let cnt: i64 = 1;
        let base = sorted[k];
        k += 1;
        while (k < n and (sorted[k] -% base) <= threshold) {
            sum += sorted[k];
            cnt += 1;
            k += 1;
        }
        out[outCount] = @intCast(@divTrunc(sum, cnt));
        outCount += 1;
    }
    return outCount;
}
