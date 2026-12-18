// High-level Color Glyph APIs (`ColorGlyph`, `ColorGlyphCollection`, `Brush`,
// `Transform`, `ColorStop`, `ColorPainter`).
//
// Ported from `skrifa::color` (crates.io/skrifa@0.50.0).

const std = @import("std");
import {
    GlyphId,
    GlyphId16,
    BoundingBoxF32,
} from "../../../font-types/src/index.cp";
import {
    FontRef,
    Colr,
    Cpal,
    ColorRecord,
    Extend,
    CompositeMode,
    FOREGROUND_COLOR_INDEX,
    BaseGlyphRecord,
    Paint,
    ClipBox,
} from "../../../read-fonts/src/index.cp";
import { LocationRef } from "../instance.cp";
import { ColrInstance, ResolvedClipBox } from "./instance.cp";
import { traverseV0, traverseV1 } from "./traversal.cp";

// ============================================================================
// ColorError & ColorGlyphFormat
// ============================================================================

/// Error returned during color glyph traversal or painting.
pub const ColorError = error{
    MissingColrTable,
    InvalidPaintOffset,
    CycleDetected,
    DepthLimitExceeded,
    MalformedTable,
    OutOfMemory,
};

/// Format of a color glyph representation.
pub enum ColorGlyphFormat: u8 {
    /// COLRv0 flat layered solid-color glyphs.
    colrV0,
    /// COLRv1 full paint graph (gradients, transforms, compositing, clipping).
    colrV1,
}

// ============================================================================
// Transform — 2D Affine Transformation Matrix
// ============================================================================

/// 2D affine transformation matrix `[xx, yx, xy, yy, dx, dy]`.
///
/// Maps point `(x, y)` to:
/// `x' = xx * x + xy * y + dx`
/// `y' = yx * x + yy * y + dy`
pub struct Transform {
    xx: f32,
    yx: f32,
    xy: f32,
    yy: f32,
    dx: f32,
    dy: f32,

    pub const IDENTITY: Transform = .{
        .xx = 1.0,
        .yx = 0.0,
        .xy = 0.0,
        .yy = 1.0,
        .dx = 0.0,
        .dy = 0.0,
    };

    /// Creates a `Transform` from its six components.
    pub static fn new(xx: f32, yx: f32, xy: f32, yy: f32, dx: f32, dy: f32): Transform {
        return Transform {
            .xx = xx,
            .yx = yx,
            .xy = xy,
            .yy = yy,
            .dx = dx,
            .dy = dy,
        };
    }

    /// Creates a pure translation transform.
    pub static fn translate(dx: f32, dy: f32): Transform {
        return Transform {
            .xx = 1.0,
            .yx = 0.0,
            .xy = 0.0,
            .yy = 1.0,
            .dx = dx,
            .dy = dy,
        };
    }

    /// Creates a non-uniform scale transform.
    pub static fn scale(sx: f32, sy: f32): Transform {
        return Transform {
            .xx = sx,
            .yx = 0.0,
            .xy = 0.0,
            .yy = sy,
            .dx = 0.0,
            .dy = 0.0,
        };
    }

    /// Creates a scale transform around `(cx, cy)`.
    pub static fn scaleAroundCenter(sx: f32, sy: f32, cx: f32, cy: f32): Transform {
        return Transform {
            .xx = sx,
            .yx = 0.0,
            .xy = 0.0,
            .yy = sy,
            .dx = cx - sx * cx,
            .dy = cy - sy * cy,
        };
    }

    /// Creates a counter-clockwise rotation transform by `angleDeg` degrees.
    pub static fn rotateDegrees(angleDeg: f32): Transform {
        const rad = angleDeg * (std.math.pi / 180.0);
        const c = @cos(rad);
        const s = @sin(rad);
        return Transform {
            .xx = c,
            .yx = s,
            .xy = -s,
            .yy = c,
            .dx = 0.0,
            .dy = 0.0,
        };
    }

    /// Creates a rotation transform around `(cx, cy)` by `angleDeg` degrees.
    pub static fn rotateAroundCenter(angleDeg: f32, cx: f32, cy: f32): Transform {
        const t1 = Transform.translate(cx, cy);
        const r = Transform.rotateDegrees(angleDeg);
        const t2 = Transform.translate(-cx, -cy);
        return t1.multiply(r).multiply(t2);
    }

    /// Creates a skew transform with `xSkewDeg` and `ySkewDeg` in degrees.
    /// Per COLRv1 spec: `xy = tan(-xSkew)`, `yx = tan(ySkew)`.
    pub static fn skewDegrees(xSkewDeg: f32, ySkewDeg: f32): Transform {
        const xRad = xSkewDeg * (std.math.pi / 180.0);
        const yRad = ySkewDeg * (std.math.pi / 180.0);
        return Transform {
            .xx = 1.0,
            .yx = @tan(yRad),
            .xy = @tan(-xRad),
            .yy = 1.0,
            .dx = 0.0,
            .dy = 0.0,
        };
    }

    /// Creates a skew transform around `(cx, cy)`.
    pub static fn skewAroundCenter(xSkewDeg: f32, ySkewDeg: f32, cx: f32, cy: f32): Transform {
        const t1 = Transform.translate(cx, cy);
        const sk = Transform.skewDegrees(xSkewDeg, ySkewDeg);
        const t2 = Transform.translate(-cx, -cy);
        return t1.multiply(sk).multiply(t2);
    }

    /// Multiplies `self * other`.
    pub fn multiply(other: Transform): Transform {
        return Transform {
            .xx = _.xx * other.xx + _.xy * other.yx,
            .yx = _.yx * other.xx + _.yy * other.yx,
            .xy = _.xx * other.xy + _.xy * other.yy,
            .yy = _.yx * other.xy + _.yy * other.yy,
            .dx = _.xx * other.dx + _.xy * other.dy + _.dx,
            .dy = _.yx * other.dx + _.yy * other.dy + _.dy,
        };
    }

    /// Applies this transform to point `(x, y)`.
    pub fn transformPoint(x: f32, y: f32): [2]f32 {
        return .{
            _.xx * x + _.xy * y + _.dx,
            _.yx * x + _.yy * y + _.dy,
        };
    }

    /// Transforms an axis-aligned bounding box and returns its enclosing AABB.
    pub fn transformBox(box: BoundingBoxF32): BoundingBoxF32 {
        const p0 = _.transformPoint(box.xMin, box.yMin);
        const p1 = _.transformPoint(box.xMax, box.yMin);
        const p2 = _.transformPoint(box.xMin, box.yMax);
        const p3 = _.transformPoint(box.xMax, box.yMax);
        return BoundingBoxF32 {
            .xMin = @min(@min(p0[0], p1[0]), @min(p2[0], p3[0])),
            .yMin = @min(@min(p0[1], p1[1]), @min(p2[1], p3[1])),
            .xMax = @max(@max(p0[0], p1[0]), @max(p2[0], p3[0])),
            .yMax = @max(@max(p0[1], p1[1]), @max(p2[1], p3[1])),
        };
    }

    /// Returns true if this transform is the identity matrix.
    pub fn isIdentity(): bool {
        return _.xx == 1.0 and _.yx == 0.0 and _.xy == 0.0 and
            _.yy == 1.0 and _.dx == 0.0 and _.dy == 0.0;
    }

    /// Returns true if the determinant is near zero (singular/degenerate).
    pub fn isDegenerate(): bool {
        const det = _.xx * _.yy - _.xy * _.yx;
        return @abs(det) < 1e-12;
    }

    /// Exact equality check.
    pub fn eql(other: Transform): bool {
        return _.xx == other.xx and _.yx == other.yx and _.xy == other.xy and
            _.yy == other.yy and _.dx == other.dx and _.dy == other.dy;
    }
}

// ============================================================================
// ColorStop & Brush
// ============================================================================

/// A resolved color stop in a gradient color line.
pub struct ColorStop {
    /// Normalized stop position (typically in `[0.0, 1.0]`).
    offset: f32,
    /// Alpha multiplier in `[0.0, 1.0]`.
    alpha: f32,
    /// Index into the `CPAL` palette, or `0xFFFF` (`FOREGROUND_COLOR_INDEX`).
    paletteIndex: u16,

    /// Returns true if this stop uses the foreground text color (`0xFFFF`).
    pub fn isForeground(): bool {
        return _.paletteIndex == FOREGROUND_COLOR_INDEX;
    }

    /// Exact equality check.
    pub fn eql(other: ColorStop): bool {
        return _.offset == other.offset and _.alpha == other.alpha and _.paletteIndex == other.paletteIndex;
    }
}

/// Kind of fill brush emitted to a `ColorPainter`.
pub enum BrushKind: u8 {
    solid,
    linearGradient,
    radialGradient,
    sweepGradient,
}

/// Maximum inline color stops carried on a `Brush` without extra indirection.
pub const MAX_INLINE_COLOR_STOPS: usize = 32;

/// Fill brush describing a solid color or gradient.
pub struct Brush {
    kind: BrushKind,
    /// For `.solid`: palette index & alpha.
    paletteIndex: u16,
    alpha: f32,
    /// For gradients: geometry parameters.
    /// - linear: `(x0, y0)` to `(x1, y1)`
    /// - radial: circle 0 `(x0, y0, r0)` to circle 1 `(x1, y1, r1)`
    /// - sweep: center `(x0, y0)`, angles `startAngle`..`endAngle` (degrees)
    x0: f32,
    y0: f32,
    x1: f32,
    y1: f32,
    r0: f32,
    r1: f32,
    startAngle: f32,
    endAngle: f32,
    extend: Extend,
    stops: [MAX_INLINE_COLOR_STOPS]ColorStop,
    stopCount: usize,

    /// Creates a solid-color brush.
    pub static fn solid(paletteIndex: u16, alpha: f32): Brush {
        return Brush {
            .kind = .solid,
            .paletteIndex = paletteIndex,
            .alpha = alpha,
            .x0 = 0.0,
            .y0 = 0.0,
            .x1 = 0.0,
            .y1 = 0.0,
            .r0 = 0.0,
            .r1 = 0.0,
            .startAngle = 0.0,
            .endAngle = 0.0,
            .extend = .Pad,
            .stops = std.mem.zeroes([MAX_INLINE_COLOR_STOPS]ColorStop),
            .stopCount = 0,
        };
    }

    /// Creates a linear gradient brush.
    pub static fn linearGradient(
        x0: f32,
        y0: f32,
        x1: f32,
        y1: f32,
        extend: Extend,
        stopsSlice: []const ColorStop,
    ): Brush {
        let b = Brush.solid(0, 1.0);
        b.kind = .linearGradient;
        b.x0 = x0;
        b.y0 = y0;
        b.x1 = x1;
        b.y1 = y1;
        b.extend = extend;
        const n = @min(stopsSlice.len, MAX_INLINE_COLOR_STOPS);
        @memcpy(b.stops[0..n], stopsSlice[0..n]);
        b.stopCount = n;
        return b;
    }

    /// Creates a radial gradient brush.
    pub static fn radialGradient(
        x0: f32,
        y0: f32,
        r0: f32,
        x1: f32,
        y1: f32,
        r1: f32,
        extend: Extend,
        stopsSlice: []const ColorStop,
    ): Brush {
        let b = Brush.solid(0, 1.0);
        b.kind = .radialGradient;
        b.x0 = x0;
        b.y0 = y0;
        b.r0 = r0;
        b.x1 = x1;
        b.y1 = y1;
        b.r1 = r1;
        b.extend = extend;
        const n = @min(stopsSlice.len, MAX_INLINE_COLOR_STOPS);
        @memcpy(b.stops[0..n], stopsSlice[0..n]);
        b.stopCount = n;
        return b;
    }

    /// Creates a sweep (conic) gradient brush.
    pub static fn sweepGradient(
        cx: f32,
        cy: f32,
        startAngle: f32,
        endAngle: f32,
        extend: Extend,
        stopsSlice: []const ColorStop,
    ): Brush {
        let b = Brush.solid(0, 1.0);
        b.kind = .sweepGradient;
        b.x0 = cx;
        b.y0 = cy;
        b.startAngle = startAngle;
        b.endAngle = endAngle;
        b.extend = extend;
        const n = @min(stopsSlice.len, MAX_INLINE_COLOR_STOPS);
        @memcpy(b.stops[0..n], stopsSlice[0..n]);
        b.stopCount = n;
        return b;
    }

    /// Returns the slice of color stops for gradient brushes.
    pub fn colorStops(): []const ColorStop {
        return _.stops[0.._.stopCount];
    }
}

// ============================================================================
// ColorPainter — Command Stream Recorder
// ============================================================================

/// Kind of paint operation recorded by `ColorPainter`.
pub enum ColorOpKind: u8 {
    pushTransform,
    popTransform,
    pushClipGlyph,
    pushClipBox,
    popClip,
    fill,
    pushLayer,
    popLayer,
    fillGlyph,
}

/// Single paint operation emitted during `ColorGlyph.paint`.
pub struct ColorOp {
    kind: ColorOpKind,
    transform: Transform,
    glyphId: GlyphId,
    clipBox: BoundingBoxF32,
    brush: Brush,
    compositeMode: CompositeMode,
}

/// Concrete `ColorPainter` implementation that records paint operations into
/// an owned `ArrayListUnmanaged(ColorOp)` for inspection, replay, or rendering.
pub struct ColorPainter {
    ops: std.ArrayListUnmanaged(ColorOp),
    allocator: std.mem.Allocator,
    transformDepth: usize,
    clipDepth: usize,
    layerDepth: usize,

    /// Creates a new `ColorPainter`.
    pub static fn init(allocator: std.mem.Allocator): ColorPainter {
        return ColorPainter {
            .ops = std.ArrayListUnmanaged(ColorOp).empty,
            .allocator = allocator,
            .transformDepth = 0,
            .clipDepth = 0,
            .layerDepth = 0,
        };
    }

    /// Releases recorded operation memory.
    pub fn deinit(*_) {
        _.ops.deinit(_.allocator);
    }

    /// Clears recorded operations while retaining capacity.
    pub fn clear(*_) {
        _.ops.clearRetainingCapacity();
        _.transformDepth = 0;
        _.clipDepth = 0;
        _.layerDepth = 0;
    }

    /// Returns the slice of recorded `ColorOp`s.
    pub fn items(): []const ColorOp {
        return _.ops.items;
    }

    /// Returns the number of recorded operations.
    pub fn len(): usize {
        return _.ops.items.len;
    }

    /// Pushes an affine transform onto the transform stack.
    pub fn pushTransform(*_, transform: Transform): void! {
        _.transformDepth += 1;
        try _.ops.append(_.allocator, ColorOp {
            .kind = .pushTransform,
            .transform = transform,
            .glyphId = GlyphId.NOTDEF,
            .clipBox = BoundingBoxF32.new(0.0, 0.0, 0.0, 0.0),
            .brush = Brush.solid(0, 1.0),
            .compositeMode = .SrcOver,
        });
    }

    /// Pops the top transform from the transform stack.
    pub fn popTransform(*_): void! {
        if (_.transformDepth > 0) _.transformDepth -= 1;
        try _.ops.append(_.allocator, ColorOp {
            .kind = .popTransform,
            .transform = Transform.IDENTITY,
            .glyphId = GlyphId.NOTDEF,
            .clipBox = BoundingBoxF32.new(0.0, 0.0, 0.0, 0.0),
            .brush = Brush.solid(0, 1.0),
            .compositeMode = .SrcOver,
        });
    }

    /// Pushes a glyph outline clip path onto the clip stack.
    pub fn pushClipGlyph(*_, glyphId: GlyphId): void! {
        _.clipDepth += 1;
        try _.ops.append(_.allocator, ColorOp {
            .kind = .pushClipGlyph,
            .transform = Transform.IDENTITY,
            .glyphId = glyphId,
            .clipBox = BoundingBoxF32.new(0.0, 0.0, 0.0, 0.0),
            .brush = Brush.solid(0, 1.0),
            .compositeMode = .SrcOver,
        });
    }

    /// Pushes a rectangular clip box onto the clip stack.
    pub fn pushClipBox(*_, clipBox: BoundingBoxF32): void! {
        _.clipDepth += 1;
        try _.ops.append(_.allocator, ColorOp {
            .kind = .pushClipBox,
            .transform = Transform.IDENTITY,
            .glyphId = GlyphId.NOTDEF,
            .clipBox = clipBox,
            .brush = Brush.solid(0, 1.0),
            .compositeMode = .SrcOver,
        });
    }

    /// Pops the top clip region from the clip stack.
    pub fn popClip(*_): void! {
        if (_.clipDepth > 0) _.clipDepth -= 1;
        try _.ops.append(_.allocator, ColorOp {
            .kind = .popClip,
            .transform = Transform.IDENTITY,
            .glyphId = GlyphId.NOTDEF,
            .clipBox = BoundingBoxF32.new(0.0, 0.0, 0.0, 0.0),
            .brush = Brush.solid(0, 1.0),
            .compositeMode = .SrcOver,
        });
    }

    /// Fills the current clip region with `brush`.
    pub fn fill(*_, brush: Brush): void! {
        try _.ops.append(_.allocator, ColorOp {
            .kind = .fill,
            .transform = Transform.IDENTITY,
            .glyphId = GlyphId.NOTDEF,
            .clipBox = BoundingBoxF32.new(0.0, 0.0, 0.0, 0.0),
            .brush = brush,
            .compositeMode = .SrcOver,
        });
    }

    /// Convenience operation: fills a single glyph outline with `brush` (used by COLRv0 and simple PaintGlyph).
    pub fn fillGlyph(*_, glyphId: GlyphId, brush: Brush): void! {
        try _.ops.append(_.allocator, ColorOp {
            .kind = .fillGlyph,
            .transform = Transform.IDENTITY,
            .glyphId = glyphId,
            .clipBox = BoundingBoxF32.new(0.0, 0.0, 0.0, 0.0),
            .brush = brush,
            .compositeMode = .SrcOver,
        });
    }

    /// Pushes a compositing layer with the specified `CompositeMode`.
    pub fn pushLayer(*_, mode: CompositeMode): void! {
        _.layerDepth += 1;
        try _.ops.append(_.allocator, ColorOp {
            .kind = .pushLayer,
            .transform = Transform.IDENTITY,
            .glyphId = GlyphId.NOTDEF,
            .clipBox = BoundingBoxF32.new(0.0, 0.0, 0.0, 0.0),
            .brush = Brush.solid(0, 1.0),
            .compositeMode = mode,
        });
    }

    /// Pops and composites the top layer.
    pub fn popLayer(*_): void! {
        if (_.layerDepth > 0) _.layerDepth -= 1;
        try _.ops.append(_.allocator, ColorOp {
            .kind = .popLayer,
            .transform = Transform.IDENTITY,
            .glyphId = GlyphId.NOTDEF,
            .clipBox = BoundingBoxF32.new(0.0, 0.0, 0.0, 0.0),
            .brush = Brush.solid(0, 1.0),
            .compositeMode = .SrcOver,
        });
    }

    /// Counts how many operations of `kind` have been recorded.
    pub fn countKind(kind: ColorOpKind): usize {
        let n: usize = 0;
        for (op of _.ops.items) {
            if (op.kind == kind) n += 1;
        }
        return n;
    }
}

// ============================================================================
// ColorGlyph & ColorGlyphCollection
// ============================================================================

/// Representation of a single color glyph in a font (COLRv0 or COLRv1).
pub struct ColorGlyph {
    colr: Colr,
    glyphId: GlyphId,
    formatVal: ColorGlyphFormat,
    v0Record: BaseGlyphRecord?,
    v1Paint: Paint?,

    /// Returns the `ColorGlyphFormat` (`.colrV0` or `.colrV1`).
    pub fn format(): ColorGlyphFormat {
        return _.formatVal;
    }

    /// Returns the `GlyphId` of this color glyph.
    pub fn glyph(): GlyphId {
        return _.glyphId;
    }

    /// Returns the optional resolved COLRv1 clip box for this glyph at `location`.
    pub fn clipBox(location: LocationRef): BoundingBoxF32? {
        if (_.formatVal != .colrV1) return null;
        const gid16 = _.glyphId.tryToGlyphId16() catch null orelse return null;
        const inst = ColrInstance.new(_.colr, location);
        if (cb := inst.clipBox(gid16)) {
            return cb.toBoundingBox();
        }
        return null;
    }

    /// Evaluates the color glyph at `location` and emits drawing commands to `painter`.
    pub fn paint(location: LocationRef, painter: *ColorPainter): void! {
        switch (_.formatVal) {
            .colrV0 => {
                const rec = _.v0Record orelse return;
                try traverseV0(_.colr, rec, painter);
            },
            .colrV1 => {
                const rootPaint = _.v1Paint orelse return;
                const inst = ColrInstance.new(_.colr, location);
                const gid16 = _.glyphId.tryToGlyphId16() catch null orelse return;
                try traverseV1(inst, gid16, rootPaint, painter);
            },
        }
    }
}

/// Collection of color glyphs in a font (`COLR` v0 and/or v1).
pub struct ColorGlyphCollection {
    colrOpt: Colr?,
    cpalOpt: Cpal?,

    /// Creates a new `ColorGlyphCollection` from `font`.
    pub static fn new(font: FontRef): ColorGlyphCollection {
        return ColorGlyphCollection {
            .colrOpt = font.colr() catch null,
            .cpalOpt = font.cpal() catch null,
        };
    }

    /// Returns true if the font has a `COLR` table.
    pub fn hasColorGlyphs(): bool {
        return _.colrOpt != null;
    }

    /// Returns the `CPAL` color palette table if present.
    pub fn cpal(): Cpal? {
        return _.cpalOpt;
    }

    /// Looks up a color glyph by `GlyphId`, preferring COLRv1 over COLRv0.
    pub fn get(gid: GlyphId): ColorGlyph? {
        if (g := _.getWithFormat(gid, .colrV1)) return g;
        return _.getWithFormat(gid, .colrV0);
    }

    /// Looks up a color glyph by `GlyphId` restricting to a specific `ColorGlyphFormat`.
    pub fn getWithFormat(gid: GlyphId, fmt: ColorGlyphFormat): ColorGlyph? {
        const colr = _.colrOpt orelse return null;
        const gid16 = gid.tryToGlyphId16() catch null orelse return null;
        switch (fmt) {
            .colrV1 => {
                if (!colr.isV1()) return null;
                const pOpt = colr.v1Paint(gid16) catch return null;
                const p = pOpt orelse return null;
                return ColorGlyph {
                    .colr = colr,
                    .glyphId = gid,
                    .formatVal = .colrV1,
                    .v0Record = null,
                    .v1Paint = p,
                };
            },
            .colrV0 => {
                const rec = colr.findV0BaseGlyph(gid16) orelse return null;
                return ColorGlyph {
                    .colr = colr,
                    .glyphId = gid,
                    .formatVal = .colrV0,
                    .v0Record = rec,
                    .v1Paint = null,
                };
            },
        }
    }

    /// Resolves a palette color record for `(paletteIndex, entryIndex)` from `CPAL`.
    pub fn resolveColor(paletteIndex: u16, entryIndex: u16): ColorRecord? {
        const cpalTable = _.cpalOpt orelse return null;
        return cpalTable.paletteEntry(paletteIndex, entryIndex);
    }
}
