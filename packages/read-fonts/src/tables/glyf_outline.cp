// TrueType Unscaled & Scaled Outline Loader, Composite Resolver, GVAR/IUP
// Variation Applier, Phantom Point Calculator, and Quadratic Contour Path Emitter.
//
// Ported from `read_fonts::tables::glyf::outline` and `skrifa::outline::glyf`
// (crates.io/read-fonts@0.47.0).

const std = @import("std");
import {
    F2Dot14,
    Fixed,
    F26Dot6,
    GlyphId,
    GlyphId16,
    BoundingBoxI32,
    BoundingBoxF32,
    PointI32,
    PointF32,
    PointF26Dot6,
} from "../../../font-types/src/index.cp";
import {
    FontData,
    ReadError,
    Limits,
} from "../font_data.cp";
import {
    PHANTOM_POINT_COUNT,
    Loca,
    Glyf,
    Glyph,
    GlyphKind,
    PointFlags,
    PointMarker,
    SimpleGlyph,
    CompositeGlyph,
    CompositeGlyphFlags,
    ComponentAnchorKind,
    ComponentAnchor,
    ComponentTransform,
    Component,
} from "./loca_glyf.cp";
import {
    Gvar,
    GlyphVariationData,
    IupInterpolator,
    Hvar,
} from "./gvar_hvar_vvar_mvar.cp";
import {
    NOT_COMPUTED,
    FloatItemDelta,
} from "./variations.cp";
import {
    Hmtx,
    LongMetric,
} from "./metrics_tables.cp";
import {
    Head,
    Maxp,
} from "./head_maxp.cp";

// ============================================================================
// Constants & Errors
// ============================================================================

/// Safety and scaling constants for TrueType outline loading.
pub struct OutlineLimits {
    /// Maximum nested composite glyph recursion depth.
    pub const MAX_COMPOSITE_DEPTH: usize = Limits.MAX_COMPOSITE_DEPTH;
    /// Maximum total points permitted in a single resolved outline.
    pub const MAX_OUTLINE_POINTS: usize = 65536;
    /// Maximum total contours permitted in a single resolved outline.
    pub const MAX_OUTLINE_CONTOURS: usize = 32768;
    /// Maximum shared tuple scalars cached on the stack.
    pub const MAX_CACHED_SCALARS: usize = 256;
    /// Default units-per-em fallback when `head` is not supplied.
    pub const DEFAULT_UPEM: u16 = 1000;
}

/// Errors produced while loading, varying, scaling, or decomposing a TrueType outline.
pub err OutlineLoadError {
    /// Glyph has no outline data (e.g. space character; zero-length `loca` range).
    EmptyGlyph,
    /// Binary table slice was truncated or an index exceeded table bounds.
    OutOfBounds,
    /// Composite glyph recursion exceeded `Limits.MAX_COMPOSITE_DEPTH`.
    CompositeDepthExceeded,
    /// Requested glyph ID is invalid or out of range of `loca`/`maxp`.
    InvalidGlyph,
    /// Contour end-point array was malformed or out of bounds of the point array.
    InvalidContour,
    /// Component glyph reference or matched-point anchor index was invalid.
    InvalidComponent,
    /// Cyclic composite reference detected.
    CycleDetected,
    /// Total resolved points or contours exceeded `OutlineLimits`.
    LimitExceeded,
    /// Invalid scale parameters (e.g. `unitsPerEm == 0`).
    InvalidScale,
    /// Heap allocation failed while growing outline buffers.
    OutOfMemory,
}

/// Map a lower-level `ReadError` into `OutlineLoadError`.
pub fn mapReadError(e: ReadError): OutlineLoadError {
    switch (e) {
        ReadError.OutOfBounds => return OutlineLoadError.OutOfBounds,
        ReadError.OutOfMemory => return OutlineLoadError.OutOfMemory,
        ReadError.GlyphNotFound => return OutlineLoadError.InvalidGlyph,
        ReadError.NestingLimitExceeded => return OutlineLoadError.CompositeDepthExceeded,
        ReadError.CycleDetected => return OutlineLoadError.CycleDetected,
        else => return OutlineLoadError.InvalidGlyph,
    }
}

// ============================================================================
// UnscaledPoint & ScaledPoint
// ============================================================================

/// A TrueType outline point in unscaled font design units (FUnits) with flags.
pub struct UnscaledPoint {
    pub x: i32;
    pub y: i32;
    pub flags: PointFlags;

    pub const ZERO: UnscaledPoint = UnscaledPoint {
        x: 0,
        y: 0,
        flags: PointFlags.ON_CURVE,
    };

    pub static fn new(x: i32, y: i32, flags: PointFlags): UnscaledPoint {
        return UnscaledPoint { x: x, y: y, flags: flags };
    }

    pub static fn onCurve(x: i32, y: i32): UnscaledPoint {
        return UnscaledPoint { x: x, y: y, flags: PointFlags.onCurve() };
    }

    pub static fn offCurveQuad(x: i32, y: i32): UnscaledPoint {
        return UnscaledPoint { x: x, y: y, flags: PointFlags.offCurveQuad() };
    }

    pub static fn offCurveCubic(x: i32, y: i32): UnscaledPoint {
        return UnscaledPoint { x: x, y: y, flags: PointFlags.offCurveCubic() };
    }

    pub fn isOnCurve(): bool {
        return _.flags.isOnCurve();
    }

    pub fn isOffCurveQuad(): bool {
        return _.flags.isOffCurveQuad();
    }

    pub fn isOffCurveCubic(): bool {
        return _.flags.isOffCurveCubic();
    }

    pub fn toPointI32(): PointI32 {
        return PointI32.new(_.x, _.y);
    }

    pub fn toPointF32(): PointF32 {
        return PointF32.new(@as(f32, @floatFromInt(_.x)), @as(f32, @floatFromInt(_.y)));
    }

    pub fn midpoint(other: UnscaledPoint): PointF32 {
        return PointF32.new(
            (@as(f32, @floatFromInt(_.x)) + @as(f32, @floatFromInt(other.x))) * 0.5,
            (@as(f32, @floatFromInt(_.y)) + @as(f32, @floatFromInt(other.y))) * 0.5,
        );
    }

    pub fn translate(dx: i32, dy: i32): UnscaledPoint {
        return UnscaledPoint {
            x: _.x +% dx,
            y: _.y +% dy,
            flags: _.flags,
        };
    }

    pub fn eql(other: UnscaledPoint): bool {
        return _.x == other.x && _.y == other.y && _.flags.eql(other.flags);
    }
}

/// A TrueType outline point scaled to 26.6 fixed-point pixel coordinates (`F26Dot6`).
pub struct ScaledPoint {
    pub x: F26Dot6;
    pub y: F26Dot6;
    pub flags: PointFlags;

    pub const ZERO: ScaledPoint = ScaledPoint {
        x: F26Dot6.ZERO,
        y: F26Dot6.ZERO,
        flags: PointFlags.ON_CURVE,
    };

    pub static fn new(x: F26Dot6, y: F26Dot6, flags: PointFlags): ScaledPoint {
        return ScaledPoint { x: x, y: y, flags: flags };
    }

    pub static fn fromBits(xBits: i32, yBits: i32, flags: PointFlags): ScaledPoint {
        return ScaledPoint {
            x: F26Dot6.fromBits(xBits),
            y: F26Dot6.fromBits(yBits),
            flags: flags,
        };
    }

    pub static fn onCurve(x: F26Dot6, y: F26Dot6): ScaledPoint {
        return ScaledPoint { x: x, y: y, flags: PointFlags.onCurve() };
    }

    pub static fn offCurveQuad(x: F26Dot6, y: F26Dot6): ScaledPoint {
        return ScaledPoint { x: x, y: y, flags: PointFlags.offCurveQuad() };
    }

    pub fn isOnCurve(): bool {
        return _.flags.isOnCurve();
    }

    pub fn isOffCurveQuad(): bool {
        return _.flags.isOffCurveQuad();
    }

    pub fn isOffCurveCubic(): bool {
        return _.flags.isOffCurveCubic();
    }

    pub fn toPointF26Dot6(): PointF26Dot6 {
        return PointF26Dot6.new(_.x, _.y);
    }

    pub fn toPointF32(): PointF32 {
        return PointF32.new(_.x.toF32(), _.y.toF32());
    }

    /// Exact 26.6 midpoint `(self + other) / 2` with arithmetic rounding.
    pub fn midpointF26Dot6(other: ScaledPoint): PointF26Dot6 {
        const mx: i64 = @as(i64, _.x.bits) + @as(i64, other.x.bits);
        const my: i64 = @as(i64, _.y.bits) + @as(i64, other.y.bits);
        return PointF26Dot6.new(
            F26Dot6.fromBits(@as(i32, @truncate(@divTrunc(mx, 2)))),
            F26Dot6.fromBits(@as(i32, @truncate(@divTrunc(my, 2)))),
        );
    }

    pub fn midpointF32(other: ScaledPoint): PointF32 {
        return PointF32.new(
            (_.x.toF32() + other.x.toF32()) * 0.5,
            (_.y.toF32() + other.y.toF32()) * 0.5,
        );
    }

    pub fn translate(dx: F26Dot6, dy: F26Dot6): ScaledPoint {
        return ScaledPoint {
            x: _.x.wrappingAdd(dx),
            y: _.y.wrappingAdd(dy),
            flags: _.flags,
        };
    }

    pub fn eql(other: ScaledPoint): bool {
        return _.x.eql(other.x) && _.y.eql(other.y) && _.flags.eql(other.flags);
    }
}

// ============================================================================
// Path Commands (MoveTo / LineTo / QuadTo / CurveTo / Close)
// ============================================================================

/// Vector path command discriminant emitted by `ContourPathEmitter`.
pub enum PathCommandKind {
    MoveTo,
    LineTo,
    QuadTo,
    CurveTo,
    Close,
}

/// A single 2D vector path command in floating-point (`f32`) coordinates.
pub struct PathCommand {
    pub kind: PathCommandKind;
    /// Target X (for MoveTo/LineTo) or control point 1 X (for QuadTo/CurveTo).
    pub x0: f32;
    /// Target Y (for MoveTo/LineTo) or control point 1 Y (for QuadTo/CurveTo).
    pub y0: f32;
    /// Target X (for QuadTo) or control point 2 X (for CurveTo).
    pub x1: f32;
    /// Target Y (for QuadTo) or control point 2 Y (for CurveTo).
    pub y1: f32;
    /// Target X (for CurveTo).
    pub x2: f32;
    /// Target Y (for CurveTo).
    pub y2: f32;

    pub static fn moveTo(x: f32, y: f32): PathCommand {
        return PathCommand { kind: PathCommandKind.MoveTo, x0: x, y0: y, x1: 0.0, y1: 0.0, x2: 0.0, y2: 0.0 };
    }

    pub static fn lineTo(x: f32, y: f32): PathCommand {
        return PathCommand { kind: PathCommandKind.LineTo, x0: x, y0: y, x1: 0.0, y1: 0.0, x2: 0.0, y2: 0.0 };
    }

    pub static fn quadTo(cx: f32, cy: f32, x: f32, y: f32): PathCommand {
        return PathCommand { kind: PathCommandKind.QuadTo, x0: cx, y0: cy, x1: x, y1: y, x2: 0.0, y2: 0.0 };
    }

    pub static fn curveTo(cx0: f32, cy0: f32, cx1: f32, cy1: f32, x: f32, y: f32): PathCommand {
        return PathCommand { kind: PathCommandKind.CurveTo, x0: cx0, y0: cy0, x1: cx1, y1: cy1, x2: x, y2: y };
    }

    pub static fn close(): PathCommand {
        return PathCommand { kind: PathCommandKind.Close, x0: 0.0, y0: 0.0, x1: 0.0, y1: 0.0, x2: 0.0, y2: 0.0 };
    }

    pub fn eql(other: PathCommand): bool {
        return _.kind == other.kind &&
            _.x0 == other.x0 && _.y0 == other.y0 &&
            _.x1 == other.x1 && _.y1 == other.y1 &&
            _.x2 == other.x2 && _.y2 == other.y2;
    }
}

/// A single 2D vector path command in exact `F26Dot6` fixed-point coordinates.
pub struct PathCommandF26Dot6 {
    pub kind: PathCommandKind;
    pub x0: F26Dot6;
    pub y0: F26Dot6;
    pub x1: F26Dot6;
    pub y1: F26Dot6;
    pub x2: F26Dot6;
    pub y2: F26Dot6;

    pub static fn moveTo(x: F26Dot6, y: F26Dot6): PathCommandF26Dot6 {
        return PathCommandF26Dot6 {
            kind: PathCommandKind.MoveTo,
            x0: x, y0: y, x1: F26Dot6.ZERO, y1: F26Dot6.ZERO, x2: F26Dot6.ZERO, y2: F26Dot6.ZERO,
        };
    }

    pub static fn lineTo(x: F26Dot6, y: F26Dot6): PathCommandF26Dot6 {
        return PathCommandF26Dot6 {
            kind: PathCommandKind.LineTo,
            x0: x, y0: y, x1: F26Dot6.ZERO, y1: F26Dot6.ZERO, x2: F26Dot6.ZERO, y2: F26Dot6.ZERO,
        };
    }

    pub static fn quadTo(cx: F26Dot6, cy: F26Dot6, x: F26Dot6, y: F26Dot6): PathCommandF26Dot6 {
        return PathCommandF26Dot6 {
            kind: PathCommandKind.QuadTo,
            x0: cx, y0: cy, x1: x, y1: y, x2: F26Dot6.ZERO, y2: F26Dot6.ZERO,
        };
    }

    pub static fn curveTo(
        cx0: F26Dot6, cy0: F26Dot6, cx1: F26Dot6, cy1: F26Dot6, x: F26Dot6, y: F26Dot6,
    ): PathCommandF26Dot6 {
        return PathCommandF26Dot6 {
            kind: PathCommandKind.CurveTo,
            x0: cx0, y0: cy0, x1: cx1, y1: cy1, x2: x, y2: y,
        };
    }

    pub static fn close(): PathCommandF26Dot6 {
        return PathCommandF26Dot6 {
            kind: PathCommandKind.Close,
            x0: F26Dot6.ZERO, y0: F26Dot6.ZERO, x1: F26Dot6.ZERO, y1: F26Dot6.ZERO,
            x2: F26Dot6.ZERO, y2: F26Dot6.ZERO,
        };
    }

    pub fn toF32(): PathCommand {
        return PathCommand {
            kind: _.kind,
            x0: _.x0.toF32(), y0: _.y0.toF32(),
            x1: _.x1.toF32(), y1: _.y1.toF32(),
            x2: _.x2.toF32(), y2: _.y2.toF32(),
        };
    }
}

// ============================================================================
// OutlineBuffers — Reusable Heap Scratch Buffers Across Glyph Loads
// ============================================================================

/// Reusable `ArrayListUnmanaged` scratch buffers owned by the caller to avoid
/// per-glyph heap churn when loading many TrueType outlines in sequence.
pub struct OutlineBuffers {
    /// Final accumulated unscaled points (including composite components).
    pub points: std.ArrayListUnmanaged(UnscaledPoint);
    /// Final accumulated scaled points (`F26Dot6`).
    pub scaledPoints: std.ArrayListUnmanaged(ScaledPoint);
    /// Final contour end-point indices (`endPtsOfContours`), shifted for composites.
    pub contours: std.ArrayListUnmanaged(u16);
    /// Unscaled/original `PointI32` coordinates (+4 phantoms) for `gvar` / IUP.
    pub unscaledPoints: std.ArrayListUnmanaged(PointI32);
    /// Temporary `PointFlags` buffer for `SimpleGlyph.readPointsFast`.
    pub tempFlags: std.ArrayListUnmanaged(PointFlags);
    /// Temporary `u16` contour end-points for a single simple glyph before shifting.
    pub tempContours: std.ArrayListUnmanaged(u16);
    /// Accumulated `gvar` point/component deltas (+4 phantoms).
    pub deltas: std.ArrayListUnmanaged(PointI32);
    /// Scratch buffer for per-tuple IUP interpolation.
    pub iupScratch: std.ArrayListUnmanaged(PointI32);
    /// Scratch touched-point flags for per-tuple IUP interpolation.
    pub touchedScratch: std.ArrayListUnmanaged(bool);
    /// Output floating-point path commands emitted by `ContourPathEmitter`.
    pub commands: std.ArrayListUnmanaged(PathCommand);
    /// Output fixed-point `F26Dot6` path commands emitted by `ContourPathEmitter`.
    pub commandsF26Dot6: std.ArrayListUnmanaged(PathCommandF26Dot6);

    pub static fn init(): OutlineBuffers {
        return OutlineBuffers {
            points: std.ArrayListUnmanaged(UnscaledPoint).empty,
            scaledPoints: std.ArrayListUnmanaged(ScaledPoint).empty,
            contours: std.ArrayListUnmanaged(u16).empty,
            unscaledPoints: std.ArrayListUnmanaged(PointI32).empty,
            tempFlags: std.ArrayListUnmanaged(PointFlags).empty,
            tempContours: std.ArrayListUnmanaged(u16).empty,
            deltas: std.ArrayListUnmanaged(PointI32).empty,
            iupScratch: std.ArrayListUnmanaged(PointI32).empty,
            touchedScratch: std.ArrayListUnmanaged(bool).empty,
            commands: std.ArrayListUnmanaged(PathCommand).empty,
            commandsF26Dot6: std.ArrayListUnmanaged(PathCommandF26Dot6).empty,
        };
    }

    /// Release all heap memory held by these buffers.
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.points.deinit(allocator);
        _.scaledPoints.deinit(allocator);
        _.contours.deinit(allocator);
        _.unscaledPoints.deinit(allocator);
        _.tempFlags.deinit(allocator);
        _.tempContours.deinit(allocator);
        _.deltas.deinit(allocator);
        _.iupScratch.deinit(allocator);
        _.touchedScratch.deinit(allocator);
        _.commands.deinit(allocator);
        _.commandsF26Dot6.deinit(allocator);
    }

    /// Reset lengths to zero while retaining allocated capacities for reuse.
    pub fn clearRetainingCapacity(*_) {
        _.points.clearRetainingCapacity();
        _.scaledPoints.clearRetainingCapacity();
        _.contours.clearRetainingCapacity();
        _.unscaledPoints.clearRetainingCapacity();
        _.tempFlags.clearRetainingCapacity();
        _.tempContours.clearRetainingCapacity();
        _.deltas.clearRetainingCapacity();
        _.iupScratch.clearRetainingCapacity();
        _.touchedScratch.clearRetainingCapacity();
        _.commands.clearRetainingCapacity();
        _.commandsF26Dot6.clearRetainingCapacity();
    }

    /// Pre-allocate capacities based on `maxp` metrics for zero-reallocation loading.
    pub fn reserveFromMaxp(*_, allocator: std.mem.Allocator, maxp: Maxp): void! {
        const simplePts = @as(usize, maxp.maxPoints() orelse 64);
        const compPts = @as(usize, maxp.maxCompositePoints() orelse simplePts);
        const maxPts = (if (compPts > simplePts) compPts else simplePts) + PHANTOM_POINT_COUNT;
        const simpleCnt = @as(usize, maxp.maxContours() orelse 16);
        const compCnt = @as(usize, maxp.maxCompositeContours() orelse simpleCnt);
        const maxCnt = if (compCnt > simpleCnt) compCnt else simpleCnt;

        _.points.ensureTotalCapacity(allocator, maxPts) catch return OutlineLoadError.OutOfMemory;
        _.scaledPoints.ensureTotalCapacity(allocator, maxPts) catch return OutlineLoadError.OutOfMemory;
        _.contours.ensureTotalCapacity(allocator, maxCnt) catch return OutlineLoadError.OutOfMemory;
        _.unscaledPoints.ensureTotalCapacity(allocator, maxPts) catch return OutlineLoadError.OutOfMemory;
        _.tempFlags.ensureTotalCapacity(allocator, maxPts) catch return OutlineLoadError.OutOfMemory;
        _.tempContours.ensureTotalCapacity(allocator, maxCnt) catch return OutlineLoadError.OutOfMemory;
        _.deltas.ensureTotalCapacity(allocator, maxPts) catch return OutlineLoadError.OutOfMemory;
        _.iupScratch.ensureTotalCapacity(allocator, maxPts) catch return OutlineLoadError.OutOfMemory;
        _.touchedScratch.ensureTotalCapacity(allocator, maxPts) catch return OutlineLoadError.OutOfMemory;
    }
}

// ============================================================================
// GlyphOutlineResult — Loaded Outline Metadata, Points, Phantoms & Metrics
// ============================================================================

/// Result of loading a glyph outline via `GlyfOutlineLoader`.
///
/// The slice fields (`points`, `scaledPoints`, `contours`) borrow directly from
/// the caller-provided `OutlineBuffers` and remain valid until the next load or
/// `buffers.deinit()`.
pub struct GlyphOutlineResult {
    /// Glyph ID that was loaded.
    pub glyphId: GlyphId;
    /// Unscaled points in design units (after gvar deltas & composite resolution).
    pub points: []const UnscaledPoint;
    /// Scaled points in `F26Dot6` pixel coordinates (populated by scaled loads).
    pub scaledPoints: []const ScaledPoint;
    /// Contour end-point indices (`endPtsOfContours`).
    pub contours: []const u16;
    /// 4 TrueType phantom points in unscaled FUnits: `[left, right, top, bottom]`.
    pub phantomPoints: [4]PointI32;
    /// 4 TrueType phantom points scaled to `F26Dot6`: `[left, right, top, bottom]`.
    pub scaledPhantomPoints: [4]PointF26Dot6;
    /// Tight bounding box computed over the resolved unscaled points.
    pub bbox: BoundingBoxI32;
    /// Horizontal advance width in FUnits (with `Hvar` or phantom delta applied).
    pub advanceWidth: i32;
    /// Horizontal left side bearing in FUnits (with `Hvar` or phantom delta applied).
    pub lsb: i32;
    /// Scaled horizontal advance width in `F26Dot6`.
    pub scaledAdvanceWidth: F26Dot6;
    /// Scaled left side bearing in `F26Dot6`.
    pub scaledLsb: F26Dot6;
    /// Scale factor applied (`Fixed.ZERO` for unscaled loads).
    pub scaleFixed: Fixed;
    /// `true` if the glyph had no contours (e.g., space).
    pub isEmpty: bool;
    /// `true` if the glyph was resolved from a composite glyph.
    pub isComposite: bool;
    /// `true` if `gvar` or `Hvar` variation deltas were applied.
    pub hasVariations: bool;

    pub fn pointCount(): usize {
        return _.points.len;
    }

    pub fn contourCount(): usize {
        return _.contours.len;
    }

    pub fn isScaled(): bool {
        return _.scaledPoints.len > 0 || _.scaleFixed.bits != 0;
    }

    /// Compute the scaled `BoundingBoxF32` from `scaledPoints` (or unscaled if not scaled).
    pub fn scaledBboxF32(): BoundingBoxF32 {
        if (_.scaledPoints.len > 0) {
            let minX = _.scaledPoints[0].x.toF32();
            let minY = _.scaledPoints[0].y.toF32();
            let maxX = minX;
            let maxY = minY;
            let i: usize = 1;
            while (i < _.scaledPoints.len) {
                const px = _.scaledPoints[i].x.toF32();
                const py = _.scaledPoints[i].y.toF32();
                if (px < minX) minX = px;
                if (px > maxX) maxX = px;
                if (py < minY) minY = py;
                if (py > maxY) maxY = py;
                i += 1;
            }
            return BoundingBoxF32.new(minX, minY, maxX, maxY);
        }
        return BoundingBoxF32.new(
            @as(f32, @floatFromInt(_.bbox.xMin)),
            @as(f32, @floatFromInt(_.bbox.yMin)),
            @as(f32, @floatFromInt(_.bbox.xMax)),
            @as(f32, @floatFromInt(_.bbox.yMax)),
        );
    }
}

// ============================================================================
// Scaling Math & Phantom Point Utilities
// ============================================================================

/// Compute the FreeType-compatible `Fixed` (16.16) scale factor for `ppem`
/// pixels-per-em and `unitsPerEm`.
///
/// Mirrors FreeType's `FT_DivFix(ppem_26_6, unitsPerEm)`:
/// `scale = round((ppem * 64 * 65536) / unitsPerEm)`.
pub fn computeScaleFixed(ppem: f32, unitsPerEm: u16): Fixed! {
    if (unitsPerEm == 0) return OutlineLoadError.InvalidScale;
    if (ppem <= 0.0) return Fixed.ZERO;
    const upemF64 = @as(f64, @floatFromInt(unitsPerEm));
    const ppemF64 = @as(f64, ppem);
    // 26.6 ppem -> Fixed 16.16 scale per FUnit: (ppem * 64) / upem * 65536 / 64 = ppem * 65536 / upem
    // Wait: F26Dot6 coordinate = FUnit * (ppem * 64 / upem).
    // In FreeType, `scale = (ppem * 64 * 65536) / upem`, then `F26Dot6 = (FUnit * scale + 0x8000) >> 16`.
    const raw = (ppemF64 * 64.0 * 65536.0) / upemF64;
    const rounded = if (raw >= 0.0) raw + 0.5 else raw - 0.5;
    if (rounded > 2147483647.0 || rounded < -2147483648.0) {
        return OutlineLoadError.InvalidScale;
    }
    return Fixed.fromBits(@as(i32, @intFromFloat(rounded)));
}

/// Scale a single unscaled FUnit coordinate `val` by `scaleFixed` into `F26Dot6`
/// using FreeType's `FT_MulFix` rounding convention.
pub fn scaleCoordToF26Dot6(val: i32, scaleFixed: Fixed): F26Dot6 {
    const prod: i64 = @as(i64, val) * @as(i64, scaleFixed.bits);
    const adj: i64 = if (prod < 0) -32768 else 32768;
    const shifted: i64 = @divTrunc(prod + adj, 65536);
    return F26Dot6.fromBits(@as(i32, @truncate(shifted)));
}

/// Scale a single `UnscaledPoint` to a `ScaledPoint` (`F26Dot6`).
pub fn scalePointToF26Dot6(pt: UnscaledPoint, scaleFixed: Fixed): ScaledPoint {
    return ScaledPoint {
        x: scaleCoordToF26Dot6(pt.x, scaleFixed),
        y: scaleCoordToF26Dot6(pt.y, scaleFixed),
        flags: pt.flags,
    };
}

/// Scale a `PointI32` to a `PointF26Dot6`.
pub fn scalePointI32ToF26Dot6(pt: PointI32, scaleFixed: Fixed): PointF26Dot6 {
    return PointF26Dot6.new(
        scaleCoordToF26Dot6(pt.x, scaleFixed),
        scaleCoordToF26Dot6(pt.y, scaleFixed),
    );
}

/// Compute tight `BoundingBoxI32` across a slice of `UnscaledPoint`s.
pub fn computePointsBbox(points: []const UnscaledPoint): BoundingBoxI32 {
    if (points.len == 0) {
        return BoundingBoxI32.new(0, 0, 0, 0);
    }
    let minX = points[0].x;
    let minY = points[0].y;
    let maxX = minX;
    let maxY = minY;
    let i: usize = 1;
    while (i < points.len) {
        const pt = points[i];
        if (pt.x < minX) minX = pt.x;
        if (pt.x > maxX) maxX = pt.x;
        if (pt.y < minY) minY = pt.y;
        if (pt.y > maxY) maxY = pt.y;
        i += 1;
    }
    return BoundingBoxI32.new(minX, minY, maxX, maxY);
}

/// Compute initial 4 TrueType phantom points in FUnits from `bbox`, `advanceWidth`, and `lsb`.
///
/// Per the OpenType TrueType specification:
/// - `phantom[0] = (bbox.xMin - lsb, 0)` (left origin)
/// - `phantom[1] = (phantom[0].x + advanceWidth, 0)` (right advance)
/// - `phantom[2] = (0, bbox.yMax)` (top origin placeholder)
/// - `phantom[3] = (0, bbox.yMin)` (bottom advance placeholder)
pub fn computeInitialPhantomPoints(bbox: BoundingBoxI32, advanceWidth: i32, lsb: i32): [4]PointI32 {
    const pp0x = bbox.xMin -% lsb;
    const pp1x = pp0x +% advanceWidth;
    return [
        PointI32.new(pp0x, 0),
        PointI32.new(pp1x, 0),
        PointI32.new(0, bbox.yMax),
        PointI32.new(0, bbox.yMin),
    ];
}

/// Apply `ComponentTransform` 2x2 matrix to an unscaled `(x, y)` coordinate pair
/// with FreeType-style rounding.
pub fn transformUnscaledPoint(pt: UnscaledPoint, xform: ComponentTransform): UnscaledPoint {
    if (xform.isIdentity()) return pt;
    const rx: i64 = @as(i64, pt.x) * @as(i64, xform.xx.bits) + @as(i64, pt.y) * @as(i64, xform.xy.bits);
    const ry: i64 = @as(i64, pt.x) * @as(i64, xform.yx.bits) + @as(i64, pt.y) * @as(i64, xform.yy.bits);
    const adjX: i64 = if (rx < 0) -8192 else 8192;
    const adjY: i64 = if (ry < 0) -8192 else 8192;
    const nx: i32 = @as(i32, @truncate(@divTrunc(rx + adjX, 16384)));
    const ny: i32 = @as(i32, @truncate(@divTrunc(ry + adjY, 16384)));
    return UnscaledPoint { x: nx, y: ny, flags: pt.flags };
}

/// Compute component translation `(dx, dy)` in FUnits, honoring
/// `SCALED_COMPONENT_OFFSET` vs `UNSCALED_COMPONENT_OFFSET` and `gvar` offset delta.
pub fn computeComponentOffset(
    comp: Component,
    gvarDelta: PointI32,
): PointI32 {
    let dx: i32 = @as(i32, comp.anchor.x) +% gvarDelta.x;
    let dy: i32 = @as(i32, comp.anchor.y) +% gvarDelta.y;
    if (comp.flags.scaledComponentOffset() && !comp.flags.unscaledComponentOffset() && !comp.transform.isIdentity()) {
        const factors = comp.transform.scaleFactors();
        const fx = @as(f32, @floatFromInt(dx)) * factors[0];
        const fy = @as(f32, @floatFromInt(dy)) * factors[1];
        dx = if (fx >= 0.0) @as(i32, @intFromFloat(fx + 0.5)) else @as(i32, @intFromFloat(fx - 0.5));
        dy = if (fy >= 0.0) @as(i32, @intFromFloat(fy + 0.5)) else @as(i32, @intFromFloat(fy - 0.5));
    }
    return PointI32.new(dx, dy);
}

// ============================================================================
// GlyfOutlineLoader — Simple/Composite Loader with GVAR, IUP, HMTX, HVAR
// ============================================================================

/// Internal metrics state propagated during recursive composite resolution.
struct ResolvedMetrics {
    pub advanceWidth: i32;
    pub lsb: i32;
    pub phantoms: [4]PointI32;
    pub hasUseMyMetrics: bool;
    pub appliedVariations: bool;
}

/// High-level TrueType outline loader supporting simple glyphs, arbitrarily nested
/// composite glyphs (up to `Limits.MAX_COMPOSITE_DEPTH`), `gvar` + `IupInterpolator`
/// variable font deltas, `hmtx` / `Hvar` metrics & phantom points, and `F26Dot6` scaling.
pub struct GlyfOutlineLoader {
    pub glyf: Glyf;
    pub loca: Loca;
    pub hmtx: Hmtx?;
    pub gvar: Gvar?;
    pub hvar: Hvar?;
    pub head: Head?;
    pub maxp: Maxp?;
    pub unitsPerEm: u16;
    pub numGlyphs: u16;

    /// Construct a `GlyfOutlineLoader` from required (`glyf`, `loca`) and optional tables.
    pub static fn init(
        glyf: Glyf,
        loca: Loca,
        hmtx: Hmtx?,
        gvar: Gvar?,
        hvar: Hvar?,
        head: Head?,
        maxp: Maxp?,
    ): GlyfOutlineLoader {
        let upem: u16 = OutlineLimits.DEFAULT_UPEM;
        if (h := head) {
            const u = h.unitsPerEm();
            if (u > 0) upem = u;
        }
        let nGlyphs: u16 = @as(u16, @truncate(loca.len()));
        if (m := maxp) {
            nGlyphs = m.numGlyphs();
        }
        return GlyfOutlineLoader {
            glyf: glyf,
            loca: loca,
            hmtx: hmtx,
            gvar: gvar,
            hvar: hvar,
            head: head,
            maxp: maxp,
            unitsPerEm: upem,
            numGlyphs: nGlyphs,
        };
    }

    /// Construct a minimal loader with only `glyf`, `loca`, and `unitsPerEm`.
    pub static fn initMinimal(glyf: Glyf, loca: Loca, unitsPerEm: u16): GlyfOutlineLoader {
        return GlyfOutlineLoader {
            glyf: glyf,
            loca: loca,
            hmtx: null,
            gvar: null,
            hvar: null,
            head: null,
            maxp: null,
            unitsPerEm: if (unitsPerEm > 0) unitsPerEm else OutlineLimits.DEFAULT_UPEM,
            numGlyphs: @as(u16, @truncate(loca.len())),
        };
    }

    /// Look up base `(advanceWidth, lsb)` for `gid` from `hmtx`, applying `Hvar`
    /// deltas when `coords` are non-empty.
    pub fn horizontalMetrics(gid: GlyphId, coords: []const F2Dot14): [2]i32 {
        let adv: i32 = 0;
        let lsb: i32 = 0;
        if (hm := _.hmtx) {
            if (m := hm.metric(gid)) {
                adv = @as(i32, m.advance);
                lsb = @as(i32, m.sideBearing);
            }
        }
        if (coords.len > 0) {
            if (hv := _.hvar) {
                if (advDelta := hv.advanceWidthDelta(gid, coords)) {
                    adv = adv +% advDelta.toI32();
                }
                if (lsbDelta := hv.lsbDelta(gid, coords)) {
                    lsb = lsb +% lsbDelta.toI32();
                }
            }
        }
        return [adv, lsb];
    }

    /// Compute the 4 phantom points for `gid` given its `bbox` and variation `coords`.
    pub fn computePhantoms(gid: GlyphId, bbox: BoundingBoxI32, coords: []const F2Dot14): [4]PointI32 {
        const metrics = _.horizontalMetrics(gid, coords);
        return computeInitialPhantomPoints(bbox, metrics[0], metrics[1]);
    }

    /// Load an unscaled glyph outline (in FUnits) at normalized variation `coords`.
    pub fn loadUnscaled(
        gid: GlyphId,
        coords: []const F2Dot14,
        allocator: std.mem.Allocator,
        buffers: *OutlineBuffers,
    ): GlyphOutlineResult! {
        return _.loadInternal(gid, coords, null, allocator, buffers);
    }

    /// Load a scaled glyph outline at `ppem` pixels-per-em and variation `coords`.
    pub fn loadScaled(
        gid: GlyphId,
        ppem: f32,
        coords: []const F2Dot14,
        allocator: std.mem.Allocator,
        buffers: *OutlineBuffers,
    ): GlyphOutlineResult! {
        const scaleFixed = try computeScaleFixed(ppem, _.unitsPerEm);
        return _.loadInternal(gid, coords, scaleFixed, allocator, buffers);
    }

    /// Load a glyph outline and emit its quadratic/cubic vector path commands
    /// directly into `buffers.commands` (floating-point `f32`).
    pub fn loadAndEmitPath(
        gid: GlyphId,
        ppem: f32?,
        coords: []const F2Dot14,
        allocator: std.mem.Allocator,
        buffers: *OutlineBuffers,
    ): GlyphOutlineResult! {
        let scaleOpt: Fixed? = null;
        if (p := ppem) {
            scaleOpt = try computeScaleFixed(p, _.unitsPerEm);
        }
        const res = try _.loadInternal(gid, coords, scaleOpt, allocator, buffers);
        buffers.commands.clearRetainingCapacity();
        if (!res.isEmpty) {
            if (res.scaledPoints.len > 0) {
                try ContourPathEmitter.emitScaledF32(
                    res.scaledPoints,
                    res.contours,
                    allocator,
                    &buffers.commands,
                );
            } else {
                try ContourPathEmitter.emitUnscaledF32(
                    res.points,
                    res.contours,
                    allocator,
                    &buffers.commands,
                );
            }
        }
        return res;
    }

    /// Load a glyph outline scaled at `ppem` and emit exact `F26Dot6` path commands
    /// into `buffers.commandsF26Dot6`.
    pub fn loadAndEmitPathF26Dot6(
        gid: GlyphId,
        ppem: f32,
        coords: []const F2Dot14,
        allocator: std.mem.Allocator,
        buffers: *OutlineBuffers,
    ): GlyphOutlineResult! {
        const scaleFixed = try computeScaleFixed(ppem, _.unitsPerEm);
        const res = try _.loadInternal(gid, coords, scaleFixed, allocator, buffers);
        buffers.commandsF26Dot6.clearRetainingCapacity();
        if (!res.isEmpty && res.scaledPoints.len > 0) {
            try ContourPathEmitter.emitScaledF26Dot6(
                res.scaledPoints,
                res.contours,
                allocator,
                &buffers.commandsF26Dot6,
            );
        }
        return res;
    }

    /// Core loader shared by `loadUnscaled`, `loadScaled`, and `loadAndEmitPath`.
    fn loadInternal(
        gid: GlyphId,
        coords: []const F2Dot14,
        scaleFixedOpt: Fixed?,
        allocator: std.mem.Allocator,
        buffers: *OutlineBuffers,
    ): GlyphOutlineResult! {
        buffers.clearRetainingCapacity();

        if (@as(usize, gid.toU32()) >= _.loca.len()) {
            return OutlineLoadError.InvalidGlyph;
        }

        // Precompute shared tuple scalars once if gvar & variation coords are active.
        let cachedScalars: [OutlineLimits.MAX_CACHED_SCALARS]Fixed = undefined;
        let scalarCount: usize = 0;
        let hasActiveCoords = false;
        let ci: usize = 0;
        while (ci < coords.len) {
            if (coords[ci].bits != 0) {
                hasActiveCoords = true;
                break;
            }
            ci += 1;
        }
        if (hasActiveCoords) {
            if (gv := _.gvar) {
                let scalarSlice: []Fixed = &cachedScalars;
                scalarCount = gv.computeScalars(coords, &scalarSlice);
            }
        }
        const scalarsSlice: []const Fixed = cachedScalars[0..scalarCount];

        let glyph = _.loca.getGlyf(gid, _.glyf) catch return OutlineLoadError.InvalidGlyph;
        if (glyph == null) {
            // Empty glyph (e.g. space): still compute phantom points & metrics.
            const baseMetrics = _.horizontalMetrics(gid, coords);
            const emptyBbox = BoundingBoxI32.new(0, 0, 0, 0);
            const phantoms = computeInitialPhantomPoints(emptyBbox, baseMetrics[0], baseMetrics[1]);
            let scaledPhantoms: [4]PointF26Dot6 = [
                PointF26Dot6.ZERO, PointF26Dot6.ZERO, PointF26Dot6.ZERO, PointF26Dot6.ZERO,
            ];
            let sAdv = F26Dot6.ZERO;
            let sLsb = F26Dot6.ZERO;
            let sf = Fixed.ZERO;
            if (scale := scaleFixedOpt) {
                sf = scale;
                let k: usize = 0;
                while (k < 4) {
                    scaledPhantoms[k] = scalePointI32ToF26Dot6(phantoms[k], scale);
                    k += 1;
                }
                sAdv = scaleCoordToF26Dot6(baseMetrics[0], scale);
                sLsb = scaleCoordToF26Dot6(baseMetrics[1], scale);
            }
            return GlyphOutlineResult {
                glyphId: gid,
                points: buffers.points.items,
                scaledPoints: buffers.scaledPoints.items,
                contours: buffers.contours.items,
                phantomPoints: phantoms,
                scaledPhantomPoints: scaledPhantoms,
                bbox: emptyBbox,
                advanceWidth: baseMetrics[0],
                lsb: baseMetrics[1],
                scaledAdvanceWidth: sAdv,
                scaledLsb: sLsb,
                scaleFixed: sf,
                isEmpty: true,
                isComposite: false,
                hasVariations: hasActiveCoords && (_.gvar != null || _.hvar != null),
            };
        }

        const g = glyph orelse return OutlineLoadError.EmptyGlyph;
        const isComp = g.isComposite();
        let metrics = ResolvedMetrics {
            advanceWidth: 0,
            lsb: 0,
            phantoms: [PointI32.ZERO, PointI32.ZERO, PointI32.ZERO, PointI32.ZERO],
            hasUseMyMetrics: false,
            appliedVariations: false,
        };

        try _.loadGlyphRecursive(
            gid,
            g,
            coords,
            scalarsSlice,
            hasActiveCoords,
            0,
            allocator,
            buffers,
            &metrics,
        );

        const finalBbox = computePointsBbox(buffers.points.items);
        if (metrics.advanceWidth == 0 && metrics.lsb == 0 && !metrics.hasUseMyMetrics) {
            const hm = _.horizontalMetrics(gid, coords);
            metrics.advanceWidth = hm[0];
            metrics.lsb = hm[1];
            if (metrics.phantoms[0].x == 0 && metrics.phantoms[1].x == 0) {
                metrics.phantoms = computeInitialPhantomPoints(finalBbox, hm[0], hm[1]);
            }
        }

        // Shift outline so that phantom[0].x aligns with origin if Hvar was absent and gvar moved pp0.
        let scaledPhantoms: [4]PointF26Dot6 = [
            PointF26Dot6.ZERO, PointF26Dot6.ZERO, PointF26Dot6.ZERO, PointF26Dot6.ZERO,
        ];
        let sAdv = F26Dot6.ZERO;
        let sLsb = F26Dot6.ZERO;
        let sf = Fixed.ZERO;

        if (scale := scaleFixedOpt) {
            sf = scale;
            buffers.scaledPoints.ensureTotalCapacity(allocator, buffers.points.items.len) catch return OutlineLoadError.OutOfMemory;
            let pi: usize = 0;
            while (pi < buffers.points.items.len) {
                buffers.scaledPoints.appendAssumeCapacity(scalePointToF26Dot6(buffers.points.items[pi], scale));
                pi += 1;
            }
            let k: usize = 0;
            while (k < 4) {
                scaledPhantoms[k] = scalePointI32ToF26Dot6(metrics.phantoms[k], scale);
                k += 1;
            }
            sAdv = scaleCoordToF26Dot6(metrics.advanceWidth, scale);
            sLsb = scaleCoordToF26Dot6(metrics.lsb, scale);
        }

        return GlyphOutlineResult {
            glyphId: gid,
            points: buffers.points.items,
            scaledPoints: buffers.scaledPoints.items,
            contours: buffers.contours.items,
            phantomPoints: metrics.phantoms,
            scaledPhantomPoints: scaledPhantoms,
            bbox: finalBbox,
            advanceWidth: metrics.advanceWidth,
            lsb: metrics.lsb,
            scaledAdvanceWidth: sAdv,
            scaledLsb: sLsb,
            scaleFixed: sf,
            isEmpty: buffers.points.items.len == 0,
            isComposite: isComp,
            hasVariations: metrics.appliedVariations,
        };
    }

    /// Recursively load either a simple or composite glyph into `buffers.points` & `buffers.contours`.
    fn loadGlyphRecursive(
        gid: GlyphId,
        glyph: Glyph,
        coords: []const F2Dot14,
        cachedScalars: []const Fixed,
        hasActiveCoords: bool,
        depth: usize,
        allocator: std.mem.Allocator,
        buffers: *OutlineBuffers,
        outMetrics: *ResolvedMetrics,
    ): void! {
        if (depth > OutlineLimits.MAX_COMPOSITE_DEPTH) {
            return OutlineLoadError.CompositeDepthExceeded;
        }
        if (simple := glyph.asSimple()) {
            try _.loadSimpleGlyph(
                gid,
                simple,
                coords,
                cachedScalars,
                hasActiveCoords,
                allocator,
                buffers,
                outMetrics,
            );
            return;
        }
        if (comp := glyph.asComposite()) {
            try _.loadCompositeGlyph(
                gid,
                comp,
                coords,
                cachedScalars,
                hasActiveCoords,
                depth,
                allocator,
                buffers,
                outMetrics,
            );
            return;
        }
        // Empty glyph at recursion level: populate metrics only.
        const hm = _.horizontalMetrics(gid, coords);
        outMetrics.advanceWidth = hm[0];
        outMetrics.lsb = hm[1];
        outMetrics.phantoms = computeInitialPhantomPoints(BoundingBoxI32.new(0, 0, 0, 0), hm[0], hm[1]);
    }

    /// Decode a `SimpleGlyph`, apply `gvar` + `IupInterpolator` deltas (if active),
    /// update phantom points & metrics, and append points/contours to `buffers`.
    fn loadSimpleGlyph(
        gid: GlyphId,
        simple: SimpleGlyph,
        coords: []const F2Dot14,
        cachedScalars: []const Fixed,
        hasActiveCoords: bool,
        allocator: std.mem.Allocator,
        buffers: *OutlineBuffers,
        outMetrics: *ResolvedMetrics,
    ): void! {
        const nPoints = simple.numPoints();
        const nContours = simple.contourCount();
        const basePointOffset = buffers.points.items.len;

        if (basePointOffset + nPoints > OutlineLimits.MAX_OUTLINE_POINTS) {
            return OutlineLoadError.LimitExceeded;
        }
        if (buffers.contours.items.len + nContours > OutlineLimits.MAX_OUTLINE_CONTOURS) {
            return OutlineLoadError.LimitExceeded;
        }

        const totalWithPhantoms = nPoints + PHANTOM_POINT_COUNT;
        buffers.unscaledPoints.clearRetainingCapacity();
        buffers.tempFlags.clearRetainingCapacity();
        buffers.tempContours.clearRetainingCapacity();

        buffers.unscaledPoints.resize(allocator, totalWithPhantoms) catch return OutlineLoadError.OutOfMemory;
        buffers.tempFlags.resize(allocator, nPoints) catch return OutlineLoadError.OutOfMemory;
        buffers.tempContours.resize(allocator, nContours) catch return OutlineLoadError.OutOfMemory;

        // Decode contour end points.
        const endPtsArr = simple.endPtsOfContours();
        let c: usize = 0;
        while (c < nContours) {
            const ep = endPtsArr.get(c) orelse return OutlineLoadError.InvalidContour;
            if (@as(usize, ep) >= nPoints) return OutlineLoadError.InvalidContour;
            if (c > 0 && ep < buffers.tempContours.items[c - 1]) {
                return OutlineLoadError.InvalidContour;
            }
            buffers.tempContours.items[c] = ep;
            c += 1;
        }

        // Decode raw simple points & flags.
        if (nPoints > 0) {
            let ptSlice = buffers.unscaledPoints.items[0..nPoints];
            let flgSlice = buffers.tempFlags.items[0..nPoints];
            simple.readPointsFast(&ptSlice, &flgSlice) catch return OutlineLoadError.OutOfBounds;
        }

        // Initialize the 4 phantom points at indices [nPoints .. nPoints + 4].
        const baseMetrics = _.horizontalMetrics(gid, coords);
        const headerBbox = simple.bbox();
        let phantoms = computeInitialPhantomPoints(headerBbox, baseMetrics[0], baseMetrics[1]);
        buffers.unscaledPoints.items[nPoints] = phantoms[0];
        buffers.unscaledPoints.items[nPoints + 1] = phantoms[1];
        buffers.unscaledPoints.items[nPoints + 2] = phantoms[2];
        buffers.unscaledPoints.items[nPoints + 3] = phantoms[3];

        // Apply gvar deltas + IUP interpolation when variation coordinates are active.
        if (hasActiveCoords) {
            if (gv := _.gvar) {
                const maybeGvd = gv.glyphVariationData(gid) catch null;
                if (gvd := maybeGvd) {
                    buffers.deltas.resize(allocator, totalWithPhantoms) catch return OutlineLoadError.OutOfMemory;
                    buffers.iupScratch.resize(allocator, totalWithPhantoms) catch return OutlineLoadError.OutOfMemory;
                    buffers.touchedScratch.resize(allocator, totalWithPhantoms) catch return OutlineLoadError.OutOfMemory;

                    gvd.computeSimpleDeltas(
                        coords,
                        cachedScalars,
                        buffers.unscaledPoints.items[0..totalWithPhantoms],
                        buffers.tempContours.items[0..nContours],
                        buffers.deltas.items[0..totalWithPhantoms],
                        buffers.iupScratch.items[0..totalWithPhantoms],
                        buffers.touchedScratch.items[0..totalWithPhantoms],
                    ) catch return OutlineLoadError.OutOfBounds;

                    let k: usize = 0;
                    while (k < totalWithPhantoms) {
                        buffers.unscaledPoints.items[k].x = buffers.unscaledPoints.items[k].x +% buffers.deltas.items[k].x;
                        buffers.unscaledPoints.items[k].y = buffers.unscaledPoints.items[k].y +% buffers.deltas.items[k].y;
                        k += 1;
                    }
                    phantoms[0] = buffers.unscaledPoints.items[nPoints];
                    phantoms[1] = buffers.unscaledPoints.items[nPoints + 1];
                    phantoms[2] = buffers.unscaledPoints.items[nPoints + 2];
                    phantoms[3] = buffers.unscaledPoints.items[nPoints + 3];
                    outMetrics.appliedVariations = true;
                }
            }
        }

        // Append resolved points into `buffers.points`.
        buffers.points.ensureUnusedCapacity(allocator, nPoints) catch return OutlineLoadError.OutOfMemory;
        let i: usize = 0;
        while (i < nPoints) {
            const pt = buffers.unscaledPoints.items[i];
            const fl = buffers.tempFlags.items[i];
            buffers.points.appendAssumeCapacity(UnscaledPoint.new(pt.x, pt.y, fl));
            i += 1;
        }

        // Append shifted contour end-point indices into `buffers.contours`.
        buffers.contours.ensureUnusedCapacity(allocator, nContours) catch return OutlineLoadError.OutOfMemory;
        c = 0;
        while (c < nContours) {
            const shifted = @as(usize, buffers.tempContours.items[c]) + basePointOffset;
            if (shifted > 0xFFFF) return OutlineLoadError.LimitExceeded;
            buffers.contours.appendAssumeCapacity(@as(u16, @truncate(shifted)));
            c += 1;
        }

        // Update metrics from phantom points (if Hvar was absent, phantom[1].x - phantom[0].x carries gvar advance).
        outMetrics.phantoms = phantoms;
        if (_.hvar != null) {
            outMetrics.advanceWidth = baseMetrics[0];
            outMetrics.lsb = baseMetrics[1];
        } else {
            outMetrics.advanceWidth = phantoms[1].x -% phantoms[0].x;
            outMetrics.lsb = baseMetrics[1];
        }
    }

    /// Recursively resolve a `CompositeGlyph`, applying per-component 2x2 transforms,
    /// `gvar` component offset deltas, offset or matched-point anchoring, and
    /// `USE_MY_METRICS` propagation.
    fn loadCompositeGlyph(
        gid: GlyphId,
        comp: CompositeGlyph,
        coords: []const F2Dot14,
        cachedScalars: []const Fixed,
        hasActiveCoords: bool,
        depth: usize,
        allocator: std.mem.Allocator,
        buffers: *OutlineBuffers,
        outMetrics: *ResolvedMetrics,
    ): void! {
        if (depth >= OutlineLimits.MAX_COMPOSITE_DEPTH) {
            return OutlineLoadError.CompositeDepthExceeded;
        }

        // Count components and compute composite gvar deltas (one per component + 4 phantoms).
        const compCount = comp.componentCount();
        let compDeltas = std.ArrayListUnmanaged(PointI32).empty;
        defer compDeltas.deinit(allocator);

        const deltaLen = compCount + PHANTOM_POINT_COUNT;
        compDeltas.resize(allocator, deltaLen) catch return OutlineLoadError.OutOfMemory;
        let di: usize = 0;
        while (di < deltaLen) {
            compDeltas.items[di] = PointI32.ZERO;
            di += 1;
        }

        if (hasActiveCoords) {
            if (gv := _.gvar) {
                const maybeGvd = gv.glyphVariationData(gid) catch null;
                if (gvd := maybeGvd) {
                    let cdSlice = compDeltas.items;
                    gvd.computeCompositeDeltas(coords, cachedScalars, &cdSlice);
                    outMetrics.appliedVariations = true;
                }
            }
        }

        // Base metrics & phantom points for this composite glyph.
        const baseMetrics = _.horizontalMetrics(gid, coords);
        let phantoms = computeInitialPhantomPoints(comp.bbox(), baseMetrics[0], baseMetrics[1]);
        phantoms[0].x = phantoms[0].x +% compDeltas.items[compCount].x;
        phantoms[0].y = phantoms[0].y +% compDeltas.items[compCount].y;
        phantoms[1].x = phantoms[1].x +% compDeltas.items[compCount + 1].x;
        phantoms[1].y = phantoms[1].y +% compDeltas.items[compCount + 1].y;
        phantoms[2].x = phantoms[2].x +% compDeltas.items[compCount + 2].x;
        phantoms[2].y = phantoms[2].y +% compDeltas.items[compCount + 2].y;
        phantoms[3].x = phantoms[3].x +% compDeltas.items[compCount + 3].x;
        phantoms[3].y = phantoms[3].y +% compDeltas.items[compCount + 3].y;

        outMetrics.phantoms = phantoms;
        outMetrics.advanceWidth = if (_.hvar != null) baseMetrics[0] else (phantoms[1].x -% phantoms[0].x);
        outMetrics.lsb = baseMetrics[1];
        outMetrics.hasUseMyMetrics = false;

        const parentPointBase = buffers.points.items.len;

        let iter = comp.components();
        let compIdx: usize = 0;
        while (item := iter.next()) {
            // Prevent trivial self-cycle.
            if (item.glyph.eql(gid)) {
                return OutlineLoadError.CycleDetected;
            }
            const compStartPt = buffers.points.items.len;
            const childGlyphOpt = _.loca.getGlyf(item.glyph, _.glyf) catch return OutlineLoadError.InvalidComponent;

            let childMetrics = ResolvedMetrics {
                advanceWidth: 0,
                lsb: 0,
                phantoms: [PointI32.ZERO, PointI32.ZERO, PointI32.ZERO, PointI32.ZERO],
                hasUseMyMetrics: false,
                appliedVariations: false,
            };

            if (childGlyph := childGlyphOpt) {
                try _.loadGlyphRecursive(
                    item.glyph,
                    childGlyph,
                    coords,
                    cachedScalars,
                    hasActiveCoords,
                    depth + 1,
                    allocator,
                    buffers,
                    &childMetrics,
                );
                if (childMetrics.appliedVariations) {
                    outMetrics.appliedVariations = true;
                }
            }

            const compEndPt = buffers.points.items.len;

            // Step 1: Apply 2x2 component transform to the newly appended child points.
            if (!item.transform.isIdentity()) {
                let p = compStartPt;
                while (p < compEndPt) {
                    buffers.points.items[p] = transformUnscaledPoint(buffers.points.items[p], item.transform);
                    p += 1;
                }
            }

            // Step 2: Compute translation from either Offset or Matched-Point anchor.
            let tx: i32 = 0;
            let ty: i32 = 0;
            const gvarDelta = if (compIdx < compCount) compDeltas.items[compIdx] else PointI32.ZERO;

            if (item.anchor.isOffset()) {
                const off = computeComponentOffset(item, gvarDelta);
                tx = off.x;
                ty = off.y;
            } else {
                // Matched-point anchoring: align child point `component` onto parent point `base`.
                const baseIdx = parentPointBase + @as(usize, item.anchor.base);
                const childIdx = compStartPt + @as(usize, item.anchor.component);
                if (baseIdx < compStartPt && childIdx < compEndPt) {
                    const basePt = buffers.points.items[baseIdx];
                    const childPt = buffers.points.items[childIdx];
                    tx = basePt.x -% childPt.x;
                    ty = basePt.y -% childPt.y;
                }
            }

            // Step 3: Translate all points of this component by `(tx, ty)`.
            if (tx != 0 || ty != 0) {
                let p = compStartPt;
                while (p < compEndPt) {
                    buffers.points.items[p].x = buffers.points.items[p].x +% tx;
                    buffers.points.items[p].y = buffers.points.items[p].y +% ty;
                    p += 1;
                }
            }

            // Step 4: Honor USE_MY_METRICS if set on this component.
            if (item.flags.useMyMetrics() && !outMetrics.hasUseMyMetrics) {
                outMetrics.advanceWidth = childMetrics.advanceWidth;
                outMetrics.lsb = childMetrics.lsb;
                outMetrics.phantoms = childMetrics.phantoms;
                outMetrics.hasUseMyMetrics = true;
            }

            compIdx += 1;
        }
    }
}

// ============================================================================
// ContourPathEmitter — Quadratic & Cubic TrueType Contour Decomposition
// ============================================================================

/// Converts TrueType point contours (`UnscaledPoint` or `ScaledPoint`) into
/// `MoveTo` / `LineTo` / `QuadTo` / `CurveTo` / `Close` path commands.
///
/// Cleanly handles all 4 TrueType quadratic start/wrap configurations:
/// - Case 1: `first` on-curve, `last` on-curve
/// - Case 2: `first` on-curve, `last` off-curve (wraps final quadratic back to `first`)
/// - Case 3: `first` off-curve, `last` on-curve (starts contour at `last`)
/// - Case 4: `first` off-curve, `last` off-curve (starts contour at implied midpoint of `last` and `first`)
///
/// Also supports consecutive off-curve quadratic points (inserting implied
/// on-curve midpoints) and OpenType/TrueType cubic off-curve points.
pub struct ContourPathEmitter {
    /// Emit floating-point `PathCommand`s for all contours of a scaled `ScaledPoint` outline.
    pub static fn emitScaledF32(
        points: []const ScaledPoint,
        contours: []const u16,
        allocator: std.mem.Allocator,
        out: *std.ArrayListUnmanaged(PathCommand),
    ): void! {
        let start: usize = 0;
        let c: usize = 0;
        while (c < contours.len) {
            const endExclusive = @as(usize, contours[c]) + 1;
            if (endExclusive > points.len || endExclusive < start) {
                return OutlineLoadError.InvalidContour;
            }
            if (endExclusive > start) {
                try ContourPathEmitter.emitScaledContourF32(points[start..endExclusive], allocator, out);
            }
            start = endExclusive;
            c += 1;
        }
    }

    /// Emit exact `F26Dot6` `PathCommandF26Dot6`s for all contours of a scaled outline.
    pub static fn emitScaledF26Dot6(
        points: []const ScaledPoint,
        contours: []const u16,
        allocator: std.mem.Allocator,
        out: *std.ArrayListUnmanaged(PathCommandF26Dot6),
    ): void! {
        let start: usize = 0;
        let c: usize = 0;
        while (c < contours.len) {
            const endExclusive = @as(usize, contours[c]) + 1;
            if (endExclusive > points.len || endExclusive < start) {
                return OutlineLoadError.InvalidContour;
            }
            if (endExclusive > start) {
                try ContourPathEmitter.emitScaledContourF26Dot6(points[start..endExclusive], allocator, out);
            }
            start = endExclusive;
            c += 1;
        }
    }

    /// Emit floating-point `PathCommand`s for all contours of an unscaled `UnscaledPoint` outline.
    pub static fn emitUnscaledF32(
        points: []const UnscaledPoint,
        contours: []const u16,
        allocator: std.mem.Allocator,
        out: *std.ArrayListUnmanaged(PathCommand),
    ): void! {
        let start: usize = 0;
        let c: usize = 0;
        while (c < contours.len) {
            const endExclusive = @as(usize, contours[c]) + 1;
            if (endExclusive > points.len || endExclusive < start) {
                return OutlineLoadError.InvalidContour;
            }
            if (endExclusive > start) {
                try ContourPathEmitter.emitUnscaledContourF32(points[start..endExclusive], allocator, out);
            }
            start = endExclusive;
            c += 1;
        }
    }

    /// Decompose a single `ScaledPoint` contour into `f32` `PathCommand`s.
    pub static fn emitScaledContourF32(
        contour: []const ScaledPoint,
        allocator: std.mem.Allocator,
        out: *std.ArrayListUnmanaged(PathCommand),
    ): void! {
        const n = contour.len;
        if (n == 0) return;

        // Degenerate 1-point contour: emit MoveTo + Close.
        if (n == 1) {
            const p0 = contour[0].toPointF32();
            out.append(allocator, PathCommand.moveTo(p0.x, p0.y)) catch return OutlineLoadError.OutOfMemory;
            out.append(allocator, PathCommand.close()) catch return OutlineLoadError.OutOfMemory;
            return;
        }

        const first = contour[0];
        const last = contour[n - 1];

        let startX: f32 = 0.0;
        let startY: f32 = 0.0;
        let idx: usize = 0;
        let endIdx: usize = n;

        // Handle all 4 start/wrap combinations of (first.isOnCurve, last.isOnCurve).
        if (first.isOnCurve()) {
            // Case 1 (first on, last on) & Case 2 (first on, last off):
            // Start at contour[0], walk indices 1..n.
            startX = first.x.toF32();
            startY = first.y.toF32();
            idx = 1;
            endIdx = n;
        } else if (last.isOnCurve()) {
            // Case 3 (first off, last on):
            // Start at contour[n - 1], walk indices 0..(n - 1).
            startX = last.x.toF32();
            startY = last.y.toF32();
            idx = 0;
            endIdx = n - 1;
        } else {
            // Case 4 (first off, last off):
            // Start at implied on-curve midpoint of last and first, walk indices 0..n.
            const mid = last.midpointF32(first);
            startX = mid.x;
            startY = mid.y;
            idx = 0;
            endIdx = n;
        }

        out.append(allocator, PathCommand.moveTo(startX, startY)) catch return OutlineLoadError.OutOfMemory;

        let hasPendingQuad = false;
        let qx: f32 = 0.0;
        let qy: f32 = 0.0;
        let cubicCount: u8 = 0;
        let c0x: f32 = 0.0;
        let c0y: f32 = 0.0;
        let c1x: f32 = 0.0;
        let c1y: f32 = 0.0;

        while (idx < endIdx) {
            const pt = contour[idx];
            const px = pt.x.toF32();
            const py = pt.y.toF32();

            if (pt.isOnCurve()) {
                if (hasPendingQuad) {
                    out.append(allocator, PathCommand.quadTo(qx, qy, px, py)) catch return OutlineLoadError.OutOfMemory;
                    hasPendingQuad = false;
                } else if (cubicCount == 2) {
                    out.append(allocator, PathCommand.curveTo(c0x, c0y, c1x, c1y, px, py)) catch return OutlineLoadError.OutOfMemory;
                    cubicCount = 0;
                } else if (cubicCount == 1) {
                    out.append(allocator, PathCommand.quadTo(c0x, c0y, px, py)) catch return OutlineLoadError.OutOfMemory;
                    cubicCount = 0;
                } else {
                    out.append(allocator, PathCommand.lineTo(px, py)) catch return OutlineLoadError.OutOfMemory;
                }
            } else if (pt.isOffCurveCubic()) {
                if (hasPendingQuad) {
                    const midX = (qx + px) * 0.5;
                    const midY = (qy + py) * 0.5;
                    out.append(allocator, PathCommand.quadTo(qx, qy, midX, midY)) catch return OutlineLoadError.OutOfMemory;
                    hasPendingQuad = false;
                }
                if (cubicCount == 0) {
                    c0x = px;
                    c0y = py;
                    cubicCount = 1;
                } else if (cubicCount == 1) {
                    c1x = px;
                    c1y = py;
                    cubicCount = 2;
                } else {
                    // Three consecutive cubic controls: split at implied midpoint between c1 and pt.
                    const midX = (c1x + px) * 0.5;
                    const midY = (c1y + py) * 0.5;
                    out.append(allocator, PathCommand.curveTo(c0x, c0y, c1x, c1y, midX, midY)) catch return OutlineLoadError.OutOfMemory;
                    c0x = px;
                    c0y = py;
                    cubicCount = 1;
                }
            } else {
                // Quadratic off-curve control point.
                if (hasPendingQuad) {
                    // Consecutive off-curve quad points: implied on-curve midpoint!
                    const midX = (qx + px) * 0.5;
                    const midY = (qy + py) * 0.5;
                    out.append(allocator, PathCommand.quadTo(qx, qy, midX, midY)) catch return OutlineLoadError.OutOfMemory;
                }
                qx = px;
                qy = py;
                hasPendingQuad = true;
            }
            idx += 1;
        }

        // Close contour back to (startX, startY), flushing any trailing off-curve control points.
        if (hasPendingQuad) {
            out.append(allocator, PathCommand.quadTo(qx, qy, startX, startY)) catch return OutlineLoadError.OutOfMemory;
        } else if (cubicCount == 2) {
            out.append(allocator, PathCommand.curveTo(c0x, c0y, c1x, c1y, startX, startY)) catch return OutlineLoadError.OutOfMemory;
        } else if (cubicCount == 1) {
            out.append(allocator, PathCommand.quadTo(c0x, c0y, startX, startY)) catch return OutlineLoadError.OutOfMemory;
        }
        out.append(allocator, PathCommand.close()) catch return OutlineLoadError.OutOfMemory;
    }

    /// Decompose a single `ScaledPoint` contour into exact `F26Dot6` `PathCommandF26Dot6`s.
    pub static fn emitScaledContourF26Dot6(
        contour: []const ScaledPoint,
        allocator: std.mem.Allocator,
        out: *std.ArrayListUnmanaged(PathCommandF26Dot6),
    ): void! {
        const n = contour.len;
        if (n == 0) return;

        if (n == 1) {
            out.append(allocator, PathCommandF26Dot6.moveTo(contour[0].x, contour[0].y)) catch return OutlineLoadError.OutOfMemory;
            out.append(allocator, PathCommandF26Dot6.close()) catch return OutlineLoadError.OutOfMemory;
            return;
        }

        const first = contour[0];
        const last = contour[n - 1];

        let startX = F26Dot6.ZERO;
        let startY = F26Dot6.ZERO;
        let idx: usize = 0;
        let endIdx: usize = n;

        if (first.isOnCurve()) {
            startX = first.x;
            startY = first.y;
            idx = 1;
            endIdx = n;
        } else if (last.isOnCurve()) {
            startX = last.x;
            startY = last.y;
            idx = 0;
            endIdx = n - 1;
        } else {
            const mid = last.midpointF26Dot6(first);
            startX = mid.x;
            startY = mid.y;
            idx = 0;
            endIdx = n;
        }

        out.append(allocator, PathCommandF26Dot6.moveTo(startX, startY)) catch return OutlineLoadError.OutOfMemory;

        let hasPendingQuad = false;
        let qx = F26Dot6.ZERO;
        let qy = F26Dot6.ZERO;
        let cubicCount: u8 = 0;
        let c0x = F26Dot6.ZERO;
        let c0y = F26Dot6.ZERO;
        let c1x = F26Dot6.ZERO;
        let c1y = F26Dot6.ZERO;

        while (idx < endIdx) {
            const pt = contour[idx];
            if (pt.isOnCurve()) {
                if (hasPendingQuad) {
                    out.append(allocator, PathCommandF26Dot6.quadTo(qx, qy, pt.x, pt.y)) catch return OutlineLoadError.OutOfMemory;
                    hasPendingQuad = false;
                } else if (cubicCount == 2) {
                    out.append(allocator, PathCommandF26Dot6.curveTo(c0x, c0y, c1x, c1y, pt.x, pt.y)) catch return OutlineLoadError.OutOfMemory;
                    cubicCount = 0;
                } else if (cubicCount == 1) {
                    out.append(allocator, PathCommandF26Dot6.quadTo(c0x, c0y, pt.x, pt.y)) catch return OutlineLoadError.OutOfMemory;
                    cubicCount = 0;
                } else {
                    out.append(allocator, PathCommandF26Dot6.lineTo(pt.x, pt.y)) catch return OutlineLoadError.OutOfMemory;
                }
            } else if (pt.isOffCurveCubic()) {
                if (hasPendingQuad) {
                    const mid = midpointF26Dot6Coords(qx, qy, pt.x, pt.y);
                    out.append(allocator, PathCommandF26Dot6.quadTo(qx, qy, mid.x, mid.y)) catch return OutlineLoadError.OutOfMemory;
                    hasPendingQuad = false;
                }
                if (cubicCount == 0) {
                    c0x = pt.x;
                    c0y = pt.y;
                    cubicCount = 1;
                } else if (cubicCount == 1) {
                    c1x = pt.x;
                    c1y = pt.y;
                    cubicCount = 2;
                } else {
                    const mid = midpointF26Dot6Coords(c1x, c1y, pt.x, pt.y);
                    out.append(allocator, PathCommandF26Dot6.curveTo(c0x, c0y, c1x, c1y, mid.x, mid.y)) catch return OutlineLoadError.OutOfMemory;
                    c0x = pt.x;
                    c0y = pt.y;
                    cubicCount = 1;
                }
            } else {
                if (hasPendingQuad) {
                    const mid = midpointF26Dot6Coords(qx, qy, pt.x, pt.y);
                    out.append(allocator, PathCommandF26Dot6.quadTo(qx, qy, mid.x, mid.y)) catch return OutlineLoadError.OutOfMemory;
                }
                qx = pt.x;
                qy = pt.y;
                hasPendingQuad = true;
            }
            idx += 1;
        }

        if (hasPendingQuad) {
            out.append(allocator, PathCommandF26Dot6.quadTo(qx, qy, startX, startY)) catch return OutlineLoadError.OutOfMemory;
        } else if (cubicCount == 2) {
            out.append(allocator, PathCommandF26Dot6.curveTo(c0x, c0y, c1x, c1y, startX, startY)) catch return OutlineLoadError.OutOfMemory;
        } else if (cubicCount == 1) {
            out.append(allocator, PathCommandF26Dot6.quadTo(c0x, c0y, startX, startY)) catch return OutlineLoadError.OutOfMemory;
        }
        out.append(allocator, PathCommandF26Dot6.close()) catch return OutlineLoadError.OutOfMemory;
    }

    /// Decompose a single `UnscaledPoint` contour into `f32` `PathCommand`s (in FUnits).
    pub static fn emitUnscaledContourF32(
        contour: []const UnscaledPoint,
        allocator: std.mem.Allocator,
        out: *std.ArrayListUnmanaged(PathCommand),
    ): void! {
        const n = contour.len;
        if (n == 0) return;

        if (n == 1) {
            const p0 = contour[0].toPointF32();
            out.append(allocator, PathCommand.moveTo(p0.x, p0.y)) catch return OutlineLoadError.OutOfMemory;
            out.append(allocator, PathCommand.close()) catch return OutlineLoadError.OutOfMemory;
            return;
        }

        const first = contour[0];
        const last = contour[n - 1];

        let startX: f32 = 0.0;
        let startY: f32 = 0.0;
        let idx: usize = 0;
        let endIdx: usize = n;

        if (first.isOnCurve()) {
            const pf = first.toPointF32();
            startX = pf.x;
            startY = pf.y;
            idx = 1;
            endIdx = n;
        } else if (last.isOnCurve()) {
            const pl = last.toPointF32();
            startX = pl.x;
            startY = pl.y;
            idx = 0;
            endIdx = n - 1;
        } else {
            const mid = last.midpoint(first);
            startX = mid.x;
            startY = mid.y;
            idx = 0;
            endIdx = n;
        }

        out.append(allocator, PathCommand.moveTo(startX, startY)) catch return OutlineLoadError.OutOfMemory;

        let hasPendingQuad = false;
        let qx: f32 = 0.0;
        let qy: f32 = 0.0;
        let cubicCount: u8 = 0;
        let c0x: f32 = 0.0;
        let c0y: f32 = 0.0;
        let c1x: f32 = 0.0;
        let c1y: f32 = 0.0;

        while (idx < endIdx) {
            const pt = contour[idx];
            const pf = pt.toPointF32();
            if (pt.isOnCurve()) {
                if (hasPendingQuad) {
                    out.append(allocator, PathCommand.quadTo(qx, qy, pf.x, pf.y)) catch return OutlineLoadError.OutOfMemory;
                    hasPendingQuad = false;
                } else if (cubicCount == 2) {
                    out.append(allocator, PathCommand.curveTo(c0x, c0y, c1x, c1y, pf.x, pf.y)) catch return OutlineLoadError.OutOfMemory;
                    cubicCount = 0;
                } else if (cubicCount == 1) {
                    out.append(allocator, PathCommand.quadTo(c0x, c0y, pf.x, pf.y)) catch return OutlineLoadError.OutOfMemory;
                    cubicCount = 0;
                } else {
                    out.append(allocator, PathCommand.lineTo(pf.x, pf.y)) catch return OutlineLoadError.OutOfMemory;
                }
            } else if (pt.isOffCurveCubic()) {
                if (hasPendingQuad) {
                    const midX = (qx + pf.x) * 0.5;
                    const midY = (qy + pf.y) * 0.5;
                    out.append(allocator, PathCommand.quadTo(qx, qy, midX, midY)) catch return OutlineLoadError.OutOfMemory;
                    hasPendingQuad = false;
                }
                if (cubicCount == 0) {
                    c0x = pf.x;
                    c0y = pf.y;
                    cubicCount = 1;
                } else if (cubicCount == 1) {
                    c1x = pf.x;
                    c1y = pf.y;
                    cubicCount = 2;
                } else {
                    const midX = (c1x + pf.x) * 0.5;
                    const midY = (c1y + pf.y) * 0.5;
                    out.append(allocator, PathCommand.curveTo(c0x, c0y, c1x, c1y, midX, midY)) catch return OutlineLoadError.OutOfMemory;
                    c0x = pf.x;
                    c0y = pf.y;
                    cubicCount = 1;
                }
            } else {
                if (hasPendingQuad) {
                    const midX = (qx + pf.x) * 0.5;
                    const midY = (qy + pf.y) * 0.5;
                    out.append(allocator, PathCommand.quadTo(qx, qy, midX, midY)) catch return OutlineLoadError.OutOfMemory;
                }
                qx = pf.x;
                qy = pf.y;
                hasPendingQuad = true;
            }
            idx += 1;
        }

        if (hasPendingQuad) {
            out.append(allocator, PathCommand.quadTo(qx, qy, startX, startY)) catch return OutlineLoadError.OutOfMemory;
        } else if (cubicCount == 2) {
            out.append(allocator, PathCommand.curveTo(c0x, c0y, c1x, c1y, startX, startY)) catch return OutlineLoadError.OutOfMemory;
        } else if (cubicCount == 1) {
            out.append(allocator, PathCommand.quadTo(c0x, c0y, startX, startY)) catch return OutlineLoadError.OutOfMemory;
        }
        out.append(allocator, PathCommand.close()) catch return OutlineLoadError.OutOfMemory;
    }
}

/// Compute exact 26.6 midpoint of two `(F26Dot6, F26Dot6)` coordinate pairs.
fn midpointF26Dot6Coords(x0: F26Dot6, y0: F26Dot6, x1: F26Dot6, y1: F26Dot6): PointF26Dot6 {
    const mx: i64 = @as(i64, x0.bits) + @as(i64, x1.bits);
    const my: i64 = @as(i64, y0.bits) + @as(i64, y1.bits);
    return PointF26Dot6.new(
        F26Dot6.fromBits(@as(i32, @truncate(@divTrunc(mx, 2)))),
        F26Dot6.fromBits(@as(i32, @truncate(@divTrunc(my, 2)))),
    );
}

// ============================================================================
// OutlinePathStats & PathCommand Geometry Utilities
// ============================================================================

/// Summary statistics over a sequence of emitted `PathCommand`s.
pub struct OutlinePathStats {
    pub moveCount: usize;
    pub lineCount: usize;
    pub quadCount: usize;
    pub curveCount: usize;
    pub closeCount: usize;

    pub static fn zero(): OutlinePathStats {
        return OutlinePathStats {
            moveCount: 0,
            lineCount: 0,
            quadCount: 0,
            curveCount: 0,
            closeCount: 0,
        };
    }

    pub fn totalCommands(): usize {
        return _.moveCount + _.lineCount + _.quadCount + _.curveCount + _.closeCount;
    }

    pub fn totalSegments(): usize {
        return _.lineCount + _.quadCount + _.curveCount;
    }
}

/// Geometry analysis and transformation helpers for emitted `PathCommand` slices.
pub struct OutlinePathUtils {
    /// Count command kinds across `commands`.
    pub static fn computeStats(commands: []const PathCommand): OutlinePathStats {
        let stats = OutlinePathStats.zero();
        let i: usize = 0;
        while (i < commands.len) {
            switch (commands[i].kind) {
                PathCommandKind.MoveTo => { stats.moveCount += 1; },
                PathCommandKind.LineTo => { stats.lineCount += 1; },
                PathCommandKind.QuadTo => { stats.quadCount += 1; },
                PathCommandKind.CurveTo => { stats.curveCount += 1; },
                PathCommandKind.Close => { stats.closeCount += 1; },
            }
            i += 1;
        }
        return stats;
    }

    /// Compute the control-point bounding box of `commands`, or `null` if empty.
    pub static fn controlBbox(commands: []const PathCommand): BoundingBoxF32? {
        let hasPoint = false;
        let minX: f32 = 0.0;
        let minY: f32 = 0.0;
        let maxX: f32 = 0.0;
        let maxY: f32 = 0.0;

        let i: usize = 0;
        while (i < commands.len) {
            const cmd = commands[i];
            switch (cmd.kind) {
                PathCommandKind.MoveTo, PathCommandKind.LineTo => {
                    updateBboxPoint(&hasPoint, &minX, &minY, &maxX, &maxY, cmd.x0, cmd.y0);
                },
                PathCommandKind.QuadTo => {
                    updateBboxPoint(&hasPoint, &minX, &minY, &maxX, &maxY, cmd.x0, cmd.y0);
                    updateBboxPoint(&hasPoint, &minX, &minY, &maxX, &maxY, cmd.x1, cmd.y1);
                },
                PathCommandKind.CurveTo => {
                    updateBboxPoint(&hasPoint, &minX, &minY, &maxX, &maxY, cmd.x0, cmd.y0);
                    updateBboxPoint(&hasPoint, &minX, &minY, &maxX, &maxY, cmd.x1, cmd.y1);
                    updateBboxPoint(&hasPoint, &minX, &minY, &maxX, &maxY, cmd.x2, cmd.y2);
                },
                PathCommandKind.Close => {},
            }
            i += 1;
        }
        if (!hasPoint) return null;
        return BoundingBoxF32.new(minX, minY, maxX, maxY);
    }

    /// Apply an in-place 2D affine transform `(xx, xy, yx, yy, dx, dy)` to `commands`.
    pub static fn transformCommands(
        commands: *[]PathCommand,
        xx: f32,
        xy: f32,
        yx: f32,
        yy: f32,
        dx: f32,
        dy: f32,
    ) {
        let i: usize = 0;
        while (i < commands.*.len) {
            const cmd = commands.*[i];
            switch (cmd.kind) {
                PathCommandKind.MoveTo, PathCommandKind.LineTo => {
                    commands.*[i].x0 = cmd.x0 * xx + cmd.y0 * xy + dx;
                    commands.*[i].y0 = cmd.x0 * yx + cmd.y0 * yy + dy;
                },
                PathCommandKind.QuadTo => {
                    commands.*[i].x0 = cmd.x0 * xx + cmd.y0 * xy + dx;
                    commands.*[i].y0 = cmd.x0 * yx + cmd.y0 * yy + dy;
                    commands.*[i].x1 = cmd.x1 * xx + cmd.y1 * xy + dx;
                    commands.*[i].y1 = cmd.x1 * yx + cmd.y1 * yy + dy;
                },
                PathCommandKind.CurveTo => {
                    commands.*[i].x0 = cmd.x0 * xx + cmd.y0 * xy + dx;
                    commands.*[i].y0 = cmd.x0 * yx + cmd.y0 * yy + dy;
                    commands.*[i].x1 = cmd.x1 * xx + cmd.y1 * xy + dx;
                    commands.*[i].y1 = cmd.x1 * yx + cmd.y1 * yy + dy;
                    commands.*[i].x2 = cmd.x2 * xx + cmd.y2 * xy + dx;
                    commands.*[i].y2 = cmd.x2 * yx + cmd.y2 * yy + dy;
                },
                PathCommandKind.Close => {},
            }
            i += 1;
        }
    }

    /// Translate all coordinates in `commands` by `(dx, dy)` in place.
    pub static fn translateCommands(commands: *[]PathCommand, dx: f32, dy: f32) {
        OutlinePathUtils.transformCommands(commands, 1.0, 0.0, 0.0, 1.0, dx, dy);
    }

    /// Flip Y coordinates (`y = -y`) in place for Y-down rasterizer coordinate spaces.
    pub static fn flipY(commands: *[]PathCommand) {
        OutlinePathUtils.transformCommands(commands, 1.0, 0.0, 0.0, -1.0, 0.0, 0.0);
    }

    /// Compute the signed polygon area (shoelace formula) of an unscaled contour
    /// to determine clockwise (< 0) vs counter-clockwise (> 0) TrueType winding.
    pub static fn contourSignedArea(contour: []const UnscaledPoint): f64 {
        const n = contour.len;
        if (n < 3) return 0.0;
        let area2: f64 = 0.0;
        let i: usize = 0;
        while (i < n) {
            const p0 = contour[i];
            const p1 = contour[(i + 1) % n];
            area2 += @as(f64, @floatFromInt(p0.x)) * @as(f64, @floatFromInt(p1.y)) -
                @as(f64, @floatFromInt(p1.x)) * @as(f64, @floatFromInt(p0.y));
            i += 1;
        }
        return area2 * 0.5;
    }

    /// Returns `true` if the contour has clockwise winding (outer contour in TrueType).
    pub static fn isClockwise(contour: []const UnscaledPoint): bool {
        return OutlinePathUtils.contourSignedArea(contour) < 0.0;
    }
}

fn updateBboxPoint(
    hasPoint: *bool,
    minX: *f32,
    minY: *f32,
    maxX: *f32,
    maxY: *f32,
    x: f32,
    y: f32,
) {
    if (!hasPoint.*) {
        hasPoint.* = true;
        minX.* = x;
        minY.* = y;
        maxX.* = x;
        maxY.* = y;
        return;
    }
    if (x < minX.*) minX.* = x;
    if (x > maxX.*) maxX.* = x;
    if (y < minY.*) minY.* = y;
    if (y > maxY.*) maxY.* = y;
}
