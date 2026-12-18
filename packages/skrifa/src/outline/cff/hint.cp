// Adobe CFF / CFF2 PostScript stem-hinting engine (`HintParams`, `BlueZone`,
// `StemHint`, `HintMask`, `HintEdge`, `HintMap`, `HintState`, `HintingSink`).
//
// Ported from `skrifa::outline::cff::hint` (crates.io/skrifa@0.50.0), implementing
// the Adobe CFF2 rasterizer hinting model (cf2blues / cf2hints / cf2intrp).

const std = @import("std");
import {
    Fixed,
    F2Dot14,
} from "../../../../font-types/src/index.cp";
import {
    PrivateDict,
    CharStringCommand,
    CharStringCommandKind,
    CharStringSink,
} from "../../../../read-fonts/src/index.cp";
import { OutlinePen } from "../path.cp";

// ============================================================================
// Constants (Adobe cf2fixed / cf2blues / cf2hints)
// ============================================================================

/// Maximum number of horizontal or vertical stem hints in a single glyph.
pub const MAX_STEM_HINTS: usize = 96;

/// Maximum number of blue zones (7 bottom/top pairs in BlueValues + 5 in OtherBlues).
pub const MAX_BLUE_ZONES: usize = 12;

/// Maximum number of mapped edges in a `HintMap` (2 edges per stem hint).
pub const MAX_HINT_EDGES: usize = MAX_STEM_HINTS * 2;

/// Fixed-point 16.16 representation of 0.5.
pub const FIXED_HALF: i32 = 0x0000_8000;

/// Fixed-point 16.16 representation of 1.0.
pub const FIXED_ONE: i32 = 0x0001_0000;

/// Fixed-point 16.16 representation of 1/64 (0x0400).
pub const FIXED_EPSILON: i32 = 0x0000_0400;

/// Default Adobe `BlueScale` (0.039625 in 16.16 Fixed).
pub const DEFAULT_BLUE_SCALE: i32 = 2597;

/// Default Adobe `BlueShift` (7 font units).
pub const DEFAULT_BLUE_SHIFT: i32 = 7;

/// Default Adobe `BlueFuzz` (1 font unit).
pub const DEFAULT_BLUE_FUZZ: i32 = 1;

// ============================================================================
// Fixed-Point 16.16 Arithmetic Helpers for CFF Hinting
// ============================================================================

/// Multiplies two 16.16 fixed-point numbers with rounding (`(a * b + 0x8000) >> 16`).
pub fn fixedMul(a: i32, b: i32): i32 {
    const prod: i64 = @as(i64, a) * @as(i64, b);
    const rounded: i64 = if (prod >= 0) @divTrunc(prod + 0x8000, 0x10000) else @divTrunc(prod - 0x8000, 0x10000);
    return @intCast(std.math.clamp(rounded, std.math.minInt(i32), std.math.maxInt(i32)));
}

/// Divides two 16.16 fixed-point numbers (`(a << 16) / b`).
pub fn fixedDiv(a: i32, b: i32): i32 {
    if (b == 0) return if (a >= 0) std.math.maxInt(i32) else std.math.minInt(i32);
    const num: i64 = @as(i64, a) << 16;
    const q: i64 = @divTrunc(num, @as(i64, b));
    return @intCast(std.math.clamp(q, std.math.minInt(i32), std.math.maxInt(i32)));
}

/// Rounds a 16.16 fixed-point coordinate to the nearest integer pixel (multiple of `FIXED_ONE`).
pub fn fixedRound(v: i32): i32 {
    if (v >= 0) {
        return (v +% FIXED_HALF) & ~@as(i32, 0xFFFF);
    }
    return -(((-v) +% FIXED_HALF) & ~@as(i32, 0xFFFF));
}

/// Floors a 16.16 fixed-point coordinate to an integer pixel.
pub fn fixedFloor(v: i32): i32 {
    return v & ~@as(i32, 0xFFFF);
}

/// Ceilings a 16.16 fixed-point coordinate to an integer pixel.
pub fn fixedCeil(v: i32): i32 {
    return (v +% 0xFFFF) & ~@as(i32, 0xFFFF);
}

/// Returns the fractional part of a 16.16 fixed-point number in `[0, FIXED_ONE)`.
pub fn fixedFrac(v: i32): i32 {
    return v & 0xFFFF;
}

/// Converts a 16.16 fixed-point pixel value to `f32`.
pub fn fixedToF32(v: i32): f32 {
    return @as(f32, @floatFromInt(v)) / 65536.0;
}

/// Converts an `f32` value to 16.16 fixed-point.
pub fn f32ToFixed(v: f32): i32 {
    const scaled: f64 = @as(f64, v) * 65536.0;
    const clamped = std.math.clamp(scaled, @as(f64, @floatFromInt(std.math.minInt(i32))), @as(f64, @floatFromInt(std.math.maxInt(i32))));
    return @intFromFloat(@round(clamped));
}

// ============================================================================
// BlueZone & BlueZones (cf2blues)
// ============================================================================

/// A single PostScript horizontal alignment zone (from `BlueValues` or `OtherBlues`).
pub struct BlueZone {
    /// True if this is a bottom alignment zone (flat edge is `csTopEdge`),
    /// false if top alignment zone (flat edge is `csBottomEdge`).
    isBottom: bool,
    /// Bottom edge in character space (16.16 Fixed, font units).
    csBottomEdge: i32,
    /// Top edge in character space (16.16 Fixed, font units).
    csTopEdge: i32,
    /// Flat (reference) edge in character space.
    csFlatEdge: i32,
    /// Aligned flat edge in device space (16.16 Fixed, pixels).
    dsFlatEdge: i32,

    pub static fn zero(): BlueZone {
        return BlueZone {
            .isBottom = false,
            .csBottomEdge = 0,
            .csTopEdge = 0,
            .csFlatEdge = 0,
            .dsFlatEdge = 0,
        };
    }

    /// Returns true if `csCoord` falls inside `[csBottomEdge - fuzzVal, csTopEdge + fuzzVal]`.
    pub fn contains(csCoord: i32, fuzzVal: i32): bool {
        return csCoord >= (_.csBottomEdge -% fuzzVal) and csCoord <= (_.csTopEdge +% fuzzVal);
    }
}

/// Collection of PostScript alignment zones (`BlueValues` + `OtherBlues`),
/// with overshoot suppression and pixel-grid snapping.
pub struct BlueZones {
    zones: [MAX_BLUE_ZONES]BlueZone,
    count: usize,
    /// True when point size is below `BlueScale` threshold (overshoots suppressed).
    suppressOvershoot: bool,
    /// BlueScale threshold in 16.16 Fixed.
    blueScale: i32,
    /// BlueShift in character space (16.16 Fixed).
    blueShift: i32,
    /// BlueFuzz in character space (16.16 Fixed).
    blueFuzz: i32,
    /// Vertical scale factor (`ppem / upem` in 16.16 Fixed).
    scaleY: i32,
    /// Stem darkening amount in Y (character space, 16.16 Fixed).
    darkenY: i32,

    pub static fn empty(): BlueZones {
        return BlueZones {
            .zones = std.mem.zeroes([MAX_BLUE_ZONES]BlueZone),
            .count = 0,
            .suppressOvershoot = false,
            .blueScale = DEFAULT_BLUE_SCALE,
            .blueShift = DEFAULT_BLUE_SHIFT * FIXED_ONE,
            .blueFuzz = DEFAULT_BLUE_FUZZ * FIXED_ONE,
            .scaleY = FIXED_ONE,
            .darkenY = 0,
        };
    }

    /// Initializes `BlueZones` from a `PrivateDict`, vertical scale `scaleY`,
    /// and optional stem darkening `darkenY`.
    pub static fn fromPrivateDict(
        pd: PrivateDict,
        scaleY: i32,
        darkenY: i32,
    ): BlueZones {
        let bz = BlueZones.empty();
        bz.scaleY = scaleY;
        bz.darkenY = darkenY;
        bz.blueScale = pd.blueScale.toBits();
        bz.blueShift = pd.blueShift.toBits();
        bz.blueFuzz = pd.blueFuzz.toBits();

        // Determine overshoot suppression: scaleY < blueScale
        bz.suppressOvershoot = (scaleY < bz.blueScale);

        // Load BlueValues pairs: pair 0 is a bottom zone, pairs 1..N are top zones
        const bvCount = pd.blueValues.len;
        let i: usize = 0;
        while (i + 1 < bvCount and bz.count < MAX_BLUE_ZONES) : (i += 2) {
            const bottom = pd.blueValues.values[i].toBits();
            const top = pd.blueValues.values[i + 1].toBits();
            const isBottom = (i == 0);
            bz.addZone(bottom, top, isBottom);
        }

        // Load OtherBlues pairs: all are bottom zones
        const obCount = pd.otherBlues.len;
        let j: usize = 0;
        while (j + 1 < obCount and bz.count < MAX_BLUE_ZONES) : (j += 2) {
            const bottom = pd.otherBlues.values[j].toBits();
            const top = pd.otherBlues.values[j + 1].toBits();
            bz.addZone(bottom, top, true);
        }

        return bz;
    }

    /// Adds a single blue zone and snaps its flat edge to the device pixel grid.
    pub fn addZone(*_, csBottom: i32, csTop: i32, isBottom: bool) {
        if (_.count >= MAX_BLUE_ZONES) return;
        let lo = csBottom;
        let hi = csTop;
        if (lo > hi) {
            const tmp = lo;
            lo = hi;
            hi = tmp;
        }
        const flat = if (isBottom) hi else lo;
        // Map flat edge to device space and round to nearest pixel
        const dsUnrounded = fixedMul(flat, _.scaleY);
        const dsFlat = fixedRound(dsUnrounded);
        _.zones[_.count] = BlueZone {
            .isBottom = isBottom,
            .csBottomEdge = lo,
            .csTopEdge = hi,
            .csFlatEdge = flat,
            .dsFlatEdge = dsFlat,
        };
        _.count += 1;
    }

    /// Captures a horizontal stem hint against the blue zones.
    ///
    /// If the bottom edge matches a bottom zone or the top edge matches a top zone,
    /// returns the snapped device-space coordinate and sets `matchedBottom`/`matchedTop`.
    pub fn captureStem(
        csBottom: i32,
        csTop: i32,
        outDsBottom: *i32,
        outDsTop: *i32,
        outBottomLocked: *bool,
        outTopLocked: *bool,
    ) {
        outBottomLocked.* = false;
        outTopLocked.* = false;
        const fuzzVal = _.blueFuzz;

        let i: usize = 0;
        while (i < _.count) : (i += 1) {
            const z = _.zones[i];
            if (z.isBottom and !outBottomLocked.*) {
                if (z.contains(csBottom, fuzzVal)) {
                    outDsBottom.* = _.snapToZone(z, csBottom);
                    outBottomLocked.* = true;
                }
            } else if (!z.isBottom and !outTopLocked.*) {
                if (z.contains(csTop, fuzzVal)) {
                    outDsTop.* = _.snapToZone(z, csTop);
                    outTopLocked.* = true;
                }
            }
        }
    }

    fn snapToZone(z: BlueZone, csCoord: i32): i32 {
        if (_.suppressOvershoot) {
            return z.dsFlatEdge;
        }
        const diff = csCoord -% z.csFlatEdge;
        const absDiff = if (diff < 0) -diff else diff;
        if (absDiff < _.blueShift) {
            return z.dsFlatEdge;
        }
        // Allow 1-pixel overshoot beyond flat edge
        const dsDiff = fixedMul(diff, _.scaleY);
        const roundedDiff = fixedRound(dsDiff);
        if (roundedDiff == 0) {
            return if (diff > 0) z.dsFlatEdge +% FIXED_ONE else z.dsFlatEdge -% FIXED_ONE;
        }
        return z.dsFlatEdge +% roundedDiff;
    }
}

// ============================================================================
// StemHint & HintMask
// ============================================================================

/// A single horizontal or vertical stem hint defined by a CharString
/// (`hstem`, `vstem`, `hstemhm`, `vstemhm`).
pub struct StemHint {
    /// True if this is a ghost stem (width == -20 or -21 in Type 2 CharStrings).
    isGhost: bool,
    /// Minimum (bottom/left) edge in character space (16.16 Fixed).
    minCoord: i32,
    /// Maximum (top/right) edge in character space (16.16 Fixed).
    maxCoord: i32,
    /// True if this stem is currently active in the active `HintMask`.
    isActive: bool,
    /// True if this stem has already been locked to a device coordinate.
    isUsed: bool,

    pub static fn new(minCoord: i32, maxCoord: i32, isGhost: bool): StemHint {
        return StemHint {
            .isGhost = isGhost,
            .minCoord = minCoord,
            .maxCoord = maxCoord,
            .isActive = true,
            .isUsed = false,
        };
    }

    pub fn width(): i32 {
        return _.maxCoord -% _.minCoord;
    }
}

/// Bitmask of active stem hints (up to 96 bits = 12 bytes, matching CFF spec).
pub struct HintMask {
    bytes: [12]u8,
    bitCount: usize,
    isValid: bool,

    pub static fn allActive(count: usize): HintMask {
        let mask = HintMask {
            .bytes = std.mem.zeroes([12]u8),
            .bitCount = @min(count, MAX_STEM_HINTS),
            .isValid = true,
        };
        let i: usize = 0;
        while (i < 12) : (i += 1) {
            mask.bytes[i] = 0xFF;
        }
        return mask;
    }

    pub static fn fromBytes(src: []const u8, count: usize): HintMask {
        let mask = HintMask {
            .bytes = std.mem.zeroes([12]u8),
            .bitCount = @min(count, MAX_STEM_HINTS),
            .isValid = true,
        };
        const n = @min(src.len, 12);
        @memcpy(mask.bytes[0..n], src[0..n]);
        return mask;
    }

    /// Returns true if hint bit `index` (MSB-first per CFF spec) is set.
    pub fn isSet(index: usize): bool {
        if (index >= _.bitCount or index >= MAX_STEM_HINTS) return false;
        const byteIdx = index / 8;
        const bitIdx: u3 = @intCast(7 - (index % 8));
        return (_.bytes[byteIdx] & (@as(u8, 1) << bitIdx)) != 0;
    }

    /// Sets or clears hint bit `index`.
    pub fn setBit(*_, index: usize, value: bool) {
        if (index >= MAX_STEM_HINTS) return;
        const byteIdx = index / 8;
        const bitIdx: u3 = @intCast(7 - (index % 8));
        if (value) {
            _.bytes[byteIdx] |= (@as(u8, 1) << bitIdx);
        } else {
            _.bytes[byteIdx] &= ~(@as(u8, 1) << bitIdx);
        }
    }
}

// ============================================================================
// HintEdge & HintMap (Piecewise-Linear CS -> DS Mapping)
// ============================================================================

/// A single mapped edge in a `HintMap`, pairing a character-space coordinate
/// with its grid-fitted device-space coordinate.
pub struct HintEdge {
    /// Character-space coordinate (16.16 Fixed).
    csCoord: i32,
    /// Grid-fitted device-space coordinate (16.16 Fixed, pixels).
    dsCoord: i32,
    /// Local linear scale factor for points between this edge and the next edge.
    scale: i32,
    /// True if this edge is locked (snapped to a blue zone or stem pair).
    isLocked: bool,
    /// True if this is a ghost edge.
    isGhost: bool,
    /// True if this is the bottom/left edge of a stem pair.
    isBottom: bool,
    /// Original stem index.
    stemIndex: u16,

    pub static fn zero(): HintEdge {
        return HintEdge {
            .csCoord = 0,
            .dsCoord = 0,
            .scale = FIXED_ONE,
            .isLocked = false,
            .isGhost = false,
            .isBottom = false,
            .stemIndex = 0,
        };
    }
}

/// Piecewise-linear mapping from character-space coordinates to hinted
/// device-space coordinates, built from active `StemHint`s and `BlueZones`.
pub struct HintMap {
    edges: [MAX_HINT_EDGES]HintEdge,
    edgeCount: usize,
    /// Default linear scale (`ppem / upem` in 16.16 Fixed).
    scale: i32,
    /// Stem darkening amount in character space (16.16 Fixed).
    darkenAmount: i32,
    /// True if the map has been built and is valid.
    isValid: bool,

    pub static fn init(scale: i32, darkenAmount: i32): HintMap {
        return HintMap {
            .edges = std.mem.zeroes([MAX_HINT_EDGES]HintEdge),
            .edgeCount = 0,
            .scale = scale,
            .darkenAmount = darkenAmount,
            .isValid = false,
        };
    }

    pub fn clear(*_) {
        _.edgeCount = 0;
        _.isValid = false;
    }

    pub fn len(): usize {
        return _.edgeCount;
    }

    /// Builds the piecewise-linear `HintMap` from a list of horizontal `StemHint`s,
    /// an active `HintMask`, and `BlueZones`.
    pub fn build(
        *_,
        stems: []const StemHint,
        mask: HintMask,
        blues: BlueZones,
    ) {
        _.edgeCount = 0;
        _.isValid = true;

        // 1. Insert all active non-overlapping stem pairs
        let i: usize = 0;
        while (i < stems.len) : (i += 1) {
            if (!mask.isSet(i)) continue;
            const st = stems[i];
            _.insertStem(st, @intCast(i), blues);
        }

        if (_.edgeCount == 0) return;

        // 2. Sort edges by ascending csCoord (insertion sort — small N <= 192)
        let a: usize = 1;
        while (a < _.edgeCount) : (a += 1) {
            const key = _.edges[a];
            let b: usize = a;
            while (b > 0 and _.edges[b - 1].csCoord > key.csCoord) {
                _.edges[b] = _.edges[b - 1];
                b -= 1;
            }
            _.edges[b] = key;
        }

        // 3. Enforce monotonic device-space coordinates and compute segment scales
        _.adjustEdges();
    }

    fn insertStem(*_, st: StemHint, stemIndex: u16, blues: BlueZones) {
        if (_.edgeCount + 2 > MAX_HINT_EDGES) return;

        let dsBottom: i32 = 0;
        let dsTop: i32 = 0;
        let bottomLocked = false;
        let topLocked = false;

        // Check blue zones first
        blues.captureStem(
            st.minCoord,
            st.maxCoord,
            &dsBottom,
            &dsTop,
            &bottomLocked,
            &topLocked,
        );

        const csWidth = st.width();
        let dsWidth = fixedMul(csWidth +% _.darkenAmount, _.scale);
        // Minimum quantized stem width is 1 pixel unless ghost stem
        let roundedWidth = fixedRound(dsWidth);
        if (!st.isGhost and roundedWidth < FIXED_ONE) {
            roundedWidth = FIXED_ONE;
        }

        if (bottomLocked and topLocked) {
            // Both edges locked by blue zones — keep as-is
        } else if (bottomLocked) {
            dsTop = dsBottom +% roundedWidth;
        } else if (topLocked) {
            dsBottom = dsTop -% roundedWidth;
        } else {
            // Neither edge in blue zone: snap bottom to nearest pixel, top = bottom + roundedWidth
            dsBottom = fixedRound(fixedMul(st.minCoord, _.scale));
            dsTop = dsBottom +% roundedWidth;
        }

        if (st.isGhost) {
            // Ghost stem emits only a single edge
            const edgeCoord = if (st.width() == -21 * FIXED_ONE) st.minCoord else st.maxCoord;
            const edgeDs = if (bottomLocked) dsBottom else if (topLocked) dsTop else fixedRound(fixedMul(edgeCoord, _.scale));
            _.edges[_.edgeCount] = HintEdge {
                .csCoord = edgeCoord,
                .dsCoord = edgeDs,
                .scale = _.scale,
                .isLocked = bottomLocked or topLocked,
                .isGhost = true,
                .isBottom = bottomLocked,
                .stemIndex = stemIndex,
            };
            _.edgeCount += 1;
            return;
        }

        _.edges[_.edgeCount] = HintEdge {
            .csCoord = st.minCoord,
            .dsCoord = dsBottom,
            .scale = _.scale,
            .isLocked = bottomLocked,
            .isGhost = false,
            .isBottom = true,
            .stemIndex = stemIndex,
        };
        _.edges[_.edgeCount + 1] = HintEdge {
            .csCoord = st.maxCoord,
            .dsCoord = dsTop,
            .scale = _.scale,
            .isLocked = topLocked,
            .isGhost = false,
            .isBottom = false,
            .stemIndex = stemIndex,
        };
        _.edgeCount += 2;
    }

    fn adjustEdges(*_) {
        if (_.edgeCount < 2) return;
        // Ensure non-decreasing dsCoord across sorted csCoord edges
        let i: usize = 1;
        while (i < _.edgeCount) : (i += 1) {
            if (_.edges[i].dsCoord < _.edges[i - 1].dsCoord) {
                _.edges[i].dsCoord = _.edges[i - 1].dsCoord;
            }
        }
        // Compute piecewise linear interpolation scale between adjacent edges
        let k: usize = 0;
        while (k + 1 < _.edgeCount) : (k += 1) {
            const dCs = _.edges[k + 1].csCoord -% _.edges[k].csCoord;
            const dDs = _.edges[k + 1].dsCoord -% _.edges[k].dsCoord;
            if (dCs > 0) {
                _.edges[k].scale = fixedDiv(dDs, dCs);
            } else {
                _.edges[k].scale = _.scale;
            }
        }
        _.edges[_.edgeCount - 1].scale = _.scale;
    }

    /// Maps a character-space coordinate `csCoord` (16.16 Fixed) to a hinted
    /// device-space coordinate (16.16 Fixed, pixels).
    pub fn map(csCoord: i32): i32 {
        if (_.edgeCount == 0) {
            return fixedMul(csCoord, _.scale);
        }
        // Below first edge: extrapolate linearly from first edge using default scale
        if (csCoord <= _.edges[0].csCoord) {
            return _.edges[0].dsCoord +% fixedMul(csCoord -% _.edges[0].csCoord, _.scale);
        }
        // Above last edge: extrapolate linearly from last edge using default scale
        const last = _.edgeCount - 1;
        if (csCoord >= _.edges[last].csCoord) {
            return _.edges[last].dsCoord +% fixedMul(csCoord -% _.edges[last].csCoord, _.scale);
        }
        // Binary search for enclosing interval [lo, lo+1]
        let lo: usize = 0;
        let hi: usize = last;
        while (lo + 1 < hi) {
            const mid = lo + (hi - lo) / 2;
            if (_.edges[mid].csCoord <= csCoord) {
                lo = mid;
            } else {
                hi = mid;
            }
        }
        return _.edges[lo].dsCoord +% fixedMul(csCoord -% _.edges[lo].csCoord, _.edges[lo].scale);
    }
}

// ============================================================================
// HintParams & HintState
// ============================================================================

/// Parameters configuring CFF/CFF2 stem hinting for a subfont at a given size.
pub struct HintParams {
    scaleX: i32,
    scaleY: i32,
    darkenX: i32,
    darkenY: i32,
    blues: BlueZones,
    isHinted: bool,

    pub static fn fromPrivateDict(
        pd: PrivateDict,
        scaleX: i32,
        scaleY: i32,
        isHinted: bool,
    ): HintParams {
        let darkenX: i32 = 0;
        let darkenY: i32 = 0;
        if (isHinted and scaleY > 0) {
            // Compute subtle stem darkening for small sizes (Adobe CFF2 formula)
            darkenX = computeDarkeningAmount(scaleX, if (pd.stdHw != null) pd.stdHw.?.toBits() else 0);
            darkenY = computeDarkeningAmount(scaleY, if (pd.stdVw != null) pd.stdVw.?.toBits() else 0);
        }
        const blues = BlueZones.fromPrivateDict(pd, scaleY, darkenY);
        return HintParams {
            .scaleX = scaleX,
            .scaleY = scaleY,
            .darkenX = darkenX,
            .darkenY = darkenY,
            .blues = blues,
            .isHinted = isHinted,
        };
    }

    pub static fn unhinted(scaleX: i32, scaleY: i32): HintParams {
        return HintParams {
            .scaleX = scaleX,
            .scaleY = scaleY,
            .darkenX = 0,
            .darkenY = 0,
            .blues = BlueZones.empty(),
            .isHinted = false,
        };
    }
}

/// Computes Adobe CFF2 stem darkening amount in character-space 16.16 Fixed units.
pub fn computeDarkeningAmount(scale: i32, stdWidth: i32): i32 {
    if (scale <= 0 or stdWidth <= 0) return 0;
    const scaledStem = fixedMul(stdWidth, scale);
    // Only darken when scaled stem is below 2.333 pixels
    const threshold: i32 = 2 * FIXED_ONE + FIXED_ONE / 3;
    if (scaledStem >= threshold) return 0;
    const ratio = fixedDiv(threshold -% scaledStem, threshold);
    const maxDarkenDs: i32 = FIXED_ONE / 4; // 0.25 px max
    const darkenDs = fixedMul(maxDarkenDs, ratio);
    return fixedDiv(darkenDs, scale);
}

/// Complete per-glyph CFF hinting state holding horizontal/vertical stems and
/// the active `HintMap`.
pub struct HintState {
    params: HintParams,
    hStems: [MAX_STEM_HINTS]StemHint,
    hStemCount: usize,
    vStems: [MAX_STEM_HINTS]StemHint,
    vStemCount: usize,
    hMap: HintMap,

    pub static fn init(params: HintParams): HintState {
        return HintState {
            .params = params,
            .hStems = std.mem.zeroes([MAX_STEM_HINTS]StemHint),
            .hStemCount = 0,
            .vStems = std.mem.zeroes([MAX_STEM_HINTS]StemHint),
            .vStemCount = 0,
            .hMap = HintMap.init(params.scaleY, params.darkenY),
        };
    }

    /// Adds a horizontal stem hint (`csMin`, `csMax` in 16.16 Fixed font units).
    pub fn addHStem(*_, csMin: i32, csMax: i32) {
        if (_.hStemCount >= MAX_STEM_HINTS) return;
        const w = csMax -% csMin;
        const isGhost = (w == -20 * FIXED_ONE or w == -21 * FIXED_ONE);
        _.hStems[_.hStemCount] = StemHint.new(csMin, csMax, isGhost);
        _.hStemCount += 1;
    }

    /// Adds a vertical stem hint (`csMin`, `csMax` in 16.16 Fixed font units).
    pub fn addVStem(*_, csMin: i32, csMax: i32) {
        if (_.vStemCount >= MAX_STEM_HINTS) return;
        const w = csMax -% csMin;
        const isGhost = (w == -20 * FIXED_ONE or w == -21 * FIXED_ONE);
        _.vStems[_.vStemCount] = StemHint.new(csMin, csMax, isGhost);
        _.vStemCount += 1;
    }

    /// Rebuilds the horizontal `HintMap` with all stems active (or a specific `HintMask`).
    pub fn rebuildMap(*_, maskOpt: HintMask?) {
        const mask = maskOpt orelse HintMask.allActive(_.hStemCount);
        _.hMap.build(_.hStems[0.._.hStemCount], mask, _.params.blues);
    }

    /// Hints a 2D point `(csX, csY)` in 16.16 Fixed font units and returns
    /// `(pxX, pxY)` in floating-point device pixels.
    pub fn hintPoint(csX: i32, csY: i32): [2]f32 {
        const dsX = fixedMul(csX, _.params.scaleX);
        const dsY = if (_.params.isHinted) _.hMap.map(csY) else fixedMul(csY, _.params.scaleY);
        return .{ fixedToF32(dsX), fixedToF32(dsY) };
    }

    /// Transforms and emits a `CharStringSink` command stream through this
    /// `HintState` into an `OutlinePen`.
    pub fn emitToPen(*_, sink: CharStringSink, pen: *OutlinePen): void! {
        if (_.params.isHinted and !_.hMap.isValid) {
            _.rebuildMap(null);
        }
        for (cmd of sink.commands()) {
            switch (cmd.kind) {
                .MoveTo => {
                    const p = _.hintPoint(cmd.x0.toBits(), cmd.y0.toBits());
                    try pen.moveTo(p[0], p[1]);
                },
                .LineTo => {
                    const p = _.hintPoint(cmd.x0.toBits(), cmd.y0.toBits());
                    try pen.lineTo(p[0], p[1]);
                },
                .CurveTo => {
                    const p0 = _.hintPoint(cmd.x0.toBits(), cmd.y0.toBits());
                    const p1 = _.hintPoint(cmd.x1.toBits(), cmd.y1.toBits());
                    const p2 = _.hintPoint(cmd.x2.toBits(), cmd.y2.toBits());
                    try pen.curveTo(p0[0], p0[1], p1[0], p1[1], p2[0], p2[1]);
                },
                .Close => {
                    try pen.close();
                },
            }
        }
    }
}
