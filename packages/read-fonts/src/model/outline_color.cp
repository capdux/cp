// Source: crates.io/read-fonts@0.47.0/src/model/glyph/{outline,color,bitmap}.rs
// (https://github.com/googlefonts/fontations, MIT OR Apache-2.0)
//
// High-level glyph outline, color (COLR v0/v1), and bitmap (sbix/CBDT/EBDT) models:
// - Outline Path & Drawing Model: `PathElementKind`, `PathElement`, `OutlinePath`,
//   `OutlineGlyphFormat`, `HintingMode`, `DrawSize`, `DrawSettings`, `DrawError`,
//   `AdjustedMetrics`, `OutlineGlyph`, `OutlineGlyphCollection`
// - Color Glyph & COLR v0/v1 Traversal Model: `ColorGlyphFormat`, `ColorBrushKind`,
//   `ColorStopModel`, `ColorBrush`, `PaintCommandKind`, `PaintCommand`,
//   `ColorPainterBuffer`, `CycleDetector`, `ColorGlyph`, `ColorGlyphCollection`
// - Bitmap Glyph Model: `BitmapFormat`, `BitmapOrigin`, `BitmapSourceKind`,
//   `BitmapGlyph`, `BitmapStrike`, `BitmapStrikes`

const std = @import("std");
import {
    GlyphId,
    GlyphId16,
    F2Dot14,
    Fixed,
    BoundingBoxF32,
    PointF32,
    MatrixF32,
} from "../../../font-types/src/index.cp";
import {
    FontData,
    Limits,
    ReadError,
} from "../font_data.cp";
import {
    Loca,
    Glyf,
    GlyphKind,
    SimpleGlyph,
    CompositeGlyph,
    OutlineSegment,
    OutlineSegmentKind,
    simpleGlyphToSegments,
} from "../tables/loca_glyf.cp";
import {
    FOREGROUND_COLOR_INDEX,
    ColorRecord,
    Cpal,
    BaseGlyphRecord,
    ClipBox,
    Extend,
    CompositeMode,
    ColorLine,
    VarColorLine,
    PaintFormat,
    Paint,
    Colr,
} from "../tables/colr_cpal.cp";
import {
    GraphicType,
    SbixGlyph,
    SbixStrike,
    Sbix,
    BitmapContentKind,
    BitmapData,
    Cblc,
    Cbdt,
    Eblc,
    Ebdt,
} from "../tables/bitmap_svg.cp";
import {
    NO_VARIATION_INDEX,
    DeltaSetIndex,
    DeltaSetIndexMap,
    ItemVariationStore,
} from "../tables/variations.cp";
import {
    BlendState,
    PsError,
} from "../ps/cff_core.cp";
import {
    Cff,
    Cff2,
    CffFontRef,
} from "../ps/cff_tables.cp";
import {
    CharStringCommandKind,
    CharStringSink,
    CharStringEvaluator,
} from "../ps/charstring.cp";
import {
    Type1Font,
    Type1CharString,
} from "../ps/type1.cp";

// ============================================================================
// Internal Constants & Math Utilities
// ============================================================================

const EMPTY_F2DOT14: [0]F2Dot14 = [];
const EMPTY_U8: [0]u8 = [];
const EMPTY_SUBRS: [0][]const u8 = [];

const DEG_TO_RAD: f64 = std.math.pi / 180.0;
const F2DOT14_SCALE: f32 = 1.0 / 16384.0;
const FIXED_SCALE: f32 = 1.0 / 65536.0;

fn clampF32(v: f32, lo: f32, hi: f32): f32 {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

fn minF32(a: f32, b: f32): f32 {
    return if (a < b) a else b;
}

fn maxF32(a: f32, b: f32): f32 {
    return if (a > b) a else b;
}

fn matrixTranslate(dx: f32, dy: f32): MatrixF32 {
    return MatrixF32 { xx: 1.0, yx: 0.0, xy: 0.0, yy: 1.0, dx: dx, dy: dy };
}

fn matrixScale(sx: f32, sy: f32): MatrixF32 {
    return MatrixF32 { xx: sx, yx: 0.0, xy: 0.0, yy: sy, dx: 0.0, dy: 0.0 };
}

fn matrixScaleAroundCenter(sx: f32, sy: f32, cx: f32, cy: f32): MatrixF32 {
    return MatrixF32 { xx: sx, yx: 0.0, xy: 0.0, yy: sy, dx: cx - sx * cx, dy: cy - sy * cy };
}

fn matrixRotateDegrees(angleDeg: f32): MatrixF32 {
    const rad: f64 = @as(f64, angleDeg) * DEG_TO_RAD;
    const c: f32 = @floatCast(std.math.cos(rad));
    const s: f32 = @floatCast(std.math.sin(rad));
    return MatrixF32 { xx: c, yx: s, xy: -s, yy: c, dx: 0.0, dy: 0.0 };
}

fn matrixRotateAroundCenter(angleDeg: f32, cx: f32, cy: f32): MatrixF32 {
    return matrixTranslate(cx, cy).mul(matrixRotateDegrees(angleDeg)).mul(matrixTranslate(-cx, -cy));
}

fn matrixSkewDegrees(xSkewDeg: f32, ySkewDeg: f32): MatrixF32 {
    const rx: f64 = @as(f64, xSkewDeg) * DEG_TO_RAD;
    const ry: f64 = @as(f64, ySkewDeg) * DEG_TO_RAD;
    const tx: f32 = @floatCast(std.math.tan(rx));
    const ty: f32 = @floatCast(std.math.tan(ry));
    return MatrixF32 { xx: 1.0, yx: ty, xy: -tx, yy: 1.0, dx: 0.0, dy: 0.0 };
}

fn matrixSkewAroundCenter(xSkewDeg: f32, ySkewDeg: f32, cx: f32, cy: f32): MatrixF32 {
    return matrixTranslate(cx, cy).mul(matrixSkewDegrees(xSkewDeg, ySkewDeg)).mul(matrixTranslate(-cx, -cy));
}

fn appendSvgNumber(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), value: f32): void! {
    let v = value;
    if (v == 0.0) {
        out.append(allocator, '0') catch return DrawError.OutOfMemory;
        return;
    }
    if (v < 0.0) {
        out.append(allocator, '-') catch return DrawError.OutOfMemory;
        v = -v;
    }
    // Scale by 1000 and round to nearest thousandth for compact, deterministic SVG output.
    const scaledF64: f64 = @as(f64, v) * 1000.0 + 0.5;
    if (scaledF64 >= 9007199254740991.0) {
        out.appendSlice(allocator, "999999") catch return DrawError.OutOfMemory;
        return;
    }
    const scaled: u64 = @intFromFloat(scaledF64);
    const intPart: u64 = scaled / 1000;
    let fracPart: u64 = scaled % 1000;

    // Emit integer digits
    let digits: [24]u8 = [0; 24];
    let dLen: usize = 0;
    if (intPart == 0) {
        digits[0] = '0';
        dLen = 1;
    } else {
        let rem = intPart;
        while (rem > 0 && dLen < 24) {
            digits[dLen] = @as(u8, @intCast(rem % 10)) + '0';
            rem = rem / 10;
            dLen += 1;
        }
    }
    let idx = dLen;
    while (idx > 0) {
        idx -= 1;
        out.append(allocator, digits[idx]) catch return DrawError.OutOfMemory;
    }

    if (fracPart > 0) {
        out.append(allocator, '.') catch return DrawError.OutOfMemory;
        let fBuf: [3]u8 = [
            @as(u8, @intCast((fracPart / 100) % 10)) + '0',
            @as(u8, @intCast((fracPart / 10) % 10)) + '0',
            @as(u8, @intCast(fracPart % 10)) + '0',
        ];
        let fLen: usize = 3;
        while (fLen > 0 && fBuf[fLen - 1] == '0') {
            fLen -= 1;
        }
        out.appendSlice(allocator, fBuf[0..fLen]) catch return DrawError.OutOfMemory;
    }
}

fn appendSvgPair(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    x: f32,
    y: f32,
): void! {
    try appendSvgNumber(allocator, out, x);
    out.append(allocator, ' ') catch return DrawError.OutOfMemory;
    try appendSvgNumber(allocator, out, y);
}

// ============================================================================
// PART 1: Outline Path & Drawing Model
// ============================================================================

/// Error set returned by outline drawing, metrics computation, and path builders.
pub err DrawError {
    /// Requested glyph ID is out of range or absent from the outline table.
    GlyphNotFound,
    /// Underlying font table bytes could not be read or were malformed.
    ReadFailed,
    /// Outline geometry or contour structure was invalid.
    InvalidOutline,
    /// Composite TrueType glyph recursion exceeded `Limits.MAX_COMPOSITE_DEPTH`.
    CompositeDepthExceeded,
    /// CFF/CFF2 subfont index or Private DICT could not be resolved.
    InvalidSubfont,
    /// PostScript CharString evaluation failed.
    CharStringEvalFailed,
    /// Outline format is not supported by this drawer.
    UnsupportedFormat,
    /// Dynamic allocation failed while building path or temporary buffers.
    OutOfMemory,
    /// Requested font size (ppem) was negative or non-finite.
    InvalidSize,
    /// Variation delta evaluation failed.
    VariationError,
}

/// Hinting strategy for glyph outline extraction.
pub enum HintingMode {
    /// No hinting; emit unhinted (or smoothly scaled) outlines.
    None,
    /// Full TrueType / CFF stem hinting.
    Full,
    /// Light vertical-only hinting.
    Light,
    /// Monochrome / bi-level grid-fitting.
    Mono,
}

/// Target rendering size for outline extraction (`unscaled` font units or `ppem`).
pub struct DrawSize {
    /// Pixels per em (`0.0` when `isUnscaled` is `true`).
    pub ppem: f32;
    /// When `true`, coordinates remain in raw font design units.
    pub isUnscaled: bool;

    pub static fn unscaled(): DrawSize { return DrawSize { ppem: 0.0, isUnscaled: true }; }
    pub static fn new(ppemArg: f32): DrawSize { return DrawSize { ppem: ppemArg, isUnscaled: false }; }

    /// Return the coordinate scale factor `ppem / unitsPerEm`, or `1.0` if unscaled.
    pub fn scaleFactor(unitsPerEm: u16): f32 {
        if (_.isUnscaled || unitsPerEm == 0) return 1.0;
        return _.ppem / @as(f32, @floatFromInt(unitsPerEm));
    }

    /// Validate that the size is usable (unscaled or positive finite ppem).
    pub fn validate(): void! {
        if (_.isUnscaled) return;
        if (_.ppem < 0.0 || std.math.isNan(_.ppem) || std.math.isInf(_.ppem)) return DrawError.InvalidSize;
    }

    pub fn eql(other: DrawSize): bool {
        if (_.isUnscaled && other.isUnscaled) return true;
        return _.isUnscaled == other.isUnscaled && _.ppem == other.ppem;
    }
}

/// Configuration for drawing a glyph outline (size, variation coordinates, hinting).
pub struct DrawSettings {
    pub size: DrawSize;
    pub coords: []const F2Dot14;
    pub hinting: HintingMode;
    pub memoryLimit: usize;
    pub isHarfBuzzCompatible: bool;

    /// Unscaled settings with default coordinates and no hinting.
    pub static fn unscaled(): DrawSettings {
        return DrawSettings { size: DrawSize.unscaled(), coords: &EMPTY_F2DOT14, hinting: HintingMode.None, memoryLimit: 0, isHarfBuzzCompatible: false };
    }

    /// Scaled settings at `ppemArg` pixels per em with no hinting.
    pub static fn scaled(ppemArg: f32): DrawSettings {
        return DrawSettings { size: DrawSize.new(ppemArg), coords: &EMPTY_F2DOT14, hinting: HintingMode.None, memoryLimit: 0, isHarfBuzzCompatible: false };
    }

    /// Return a copy of these settings with `newCoords` applied.
    pub fn withCoords(newCoords: []const F2Dot14): DrawSettings {
        return DrawSettings { size: _.size, coords: newCoords, hinting: _.hinting, memoryLimit: _.memoryLimit, isHarfBuzzCompatible: _.isHarfBuzzCompatible };
    }

    /// Return a copy of these settings with `mode` hinting enabled.
    pub fn withHinting(mode: HintingMode): DrawSettings {
        return DrawSettings { size: _.size, coords: _.coords, hinting: mode, memoryLimit: _.memoryLimit, isHarfBuzzCompatible: _.isHarfBuzzCompatible };
    }

    /// Return a copy of these settings with a temporary buffer memory limit.
    pub fn withMemoryLimit(limitBytes: usize): DrawSettings {
        return DrawSettings { size: _.size, coords: _.coords, hinting: _.hinting, memoryLimit: limitBytes, isHarfBuzzCompatible: _.isHarfBuzzCompatible };
    }
}

/// Metrics returned after drawing a glyph outline (optional hinting/variation adjustments).
pub struct AdjustedMetrics {
    /// True if the glyph's hinting program requested dropout control.
    pub hasDropouts: bool;
    /// Adjusted left side bearing in output units, if computed.
    pub lsb: f32?;
    /// Adjusted horizontal advance width in output units, if computed.
    pub advanceWidth: f32?;
    /// Control-point bounding box of the emitted outline, if non-empty.
    pub bounds: BoundingBoxF32?;

    pub static fn empty(): AdjustedMetrics {
        return AdjustedMetrics {
            hasDropouts: false,
            lsb: null,
            advanceWidth: null,
            bounds: null,
        };
    }

    pub static fn fromBounds(bboxOpt: BoundingBoxF32?): AdjustedMetrics {
        return AdjustedMetrics {
            hasDropouts: false,
            lsb: null,
            advanceWidth: null,
            bounds: bboxOpt,
        };
    }

    pub fn eql(other: AdjustedMetrics): bool {
        if (_.hasDropouts != other.hasDropouts) return false;
        if (a := _.lsb) {
            if (b := other.lsb) {
                if (a != b) return false;
            } else {
                return false;
            }
        } else if (other.lsb != null) {
            return false;
        }
        if (a := _.advanceWidth) {
            if (b := other.advanceWidth) {
                if (a != b) return false;
            } else {
                return false;
            }
        } else if (other.advanceWidth != null) {
            return false;
        }
        if (a := _.bounds) {
            if (b := other.bounds) {
                return a.eql(b);
            }
            return false;
        }
        return other.bounds == null;
    }
}

/// Kind of 2D vector path command in `OutlinePath`.
pub enum PathElementKind {
    /// Start a new contour at `(x0, y0)`.
    MoveTo,
    /// Straight line segment to `(x0, y0)`.
    LineTo,
    /// Quadratic Bezier curve with control point `(x0, y0)` and endpoint `(x1, y1)`.
    QuadTo,
    /// Cubic Bezier curve with control points `(x0, y0)`, `(x1, y1)` and endpoint `(x2, y2)`.
    CurveTo,
    /// Close the current contour back to its initial `MoveTo` point.
    Close,
}

/// A single vector drawing command emitted into an `OutlinePath`.
pub struct PathElement {
    pub kind: PathElementKind;
    pub x0: f32;
    pub y0: f32;
    pub x1: f32;
    pub y1: f32;
    pub x2: f32;
    pub y2: f32;

    pub static fn moveTo(x: f32, y: f32): PathElement {
        return PathElement { kind: PathElementKind.MoveTo, x0: x, y0: y, x1: 0.0, y1: 0.0, x2: 0.0, y2: 0.0 };
    }

    pub static fn lineTo(x: f32, y: f32): PathElement {
        return PathElement { kind: PathElementKind.LineTo, x0: x, y0: y, x1: 0.0, y1: 0.0, x2: 0.0, y2: 0.0 };
    }

    pub static fn quadTo(cx: f32, cy: f32, x: f32, y: f32): PathElement {
        return PathElement { kind: PathElementKind.QuadTo, x0: cx, y0: cy, x1: x, y1: y, x2: 0.0, y2: 0.0 };
    }

    pub static fn curveTo(cx0: f32, cy0: f32, cx1: f32, cy1: f32, x: f32, y: f32): PathElement {
        return PathElement { kind: PathElementKind.CurveTo, x0: cx0, y0: cy0, x1: cx1, y1: cy1, x2: x, y2: y };
    }

    pub static fn close(): PathElement {
        return PathElement { kind: PathElementKind.Close, x0: 0.0, y0: 0.0, x1: 0.0, y1: 0.0, x2: 0.0, y2: 0.0 };
    }

    /// Return a new `PathElement` transformed by affine matrix `mat`.
    pub fn transform(mat: MatrixF32): PathElement {
        if (_.kind == PathElementKind.MoveTo) {
            const p = mat.transformPoint(PointF32.new(_.x0, _.y0));
            return PathElement.moveTo(p.x, p.y);
        }
        if (_.kind == PathElementKind.LineTo) {
            const p = mat.transformPoint(PointF32.new(_.x0, _.y0));
            return PathElement.lineTo(p.x, p.y);
        }
        if (_.kind == PathElementKind.QuadTo) {
            const c = mat.transformPoint(PointF32.new(_.x0, _.y0));
            const p = mat.transformPoint(PointF32.new(_.x1, _.y1));
            return PathElement.quadTo(c.x, c.y, p.x, p.y);
        }
        if (_.kind == PathElementKind.CurveTo) {
            const c0 = mat.transformPoint(PointF32.new(_.x0, _.y0));
            const c1 = mat.transformPoint(PointF32.new(_.x1, _.y1));
            const p = mat.transformPoint(PointF32.new(_.x2, _.y2));
            return PathElement.curveTo(c0.x, c0.y, c1.x, c1.y, p.x, p.y);
        }
        return PathElement.close();
    }

    /// Return a uniformly scaled copy of this element.
    pub fn scale(factor: f32): PathElement {
        return switch (_.kind) {
            PathElementKind.MoveTo => PathElement.moveTo(_.x0 * factor, _.y0 * factor),
            PathElementKind.LineTo => PathElement.lineTo(_.x0 * factor, _.y0 * factor),
            PathElementKind.QuadTo => PathElement.quadTo(_.x0 * factor, _.y0 * factor, _.x1 * factor, _.y1 * factor),
            PathElementKind.CurveTo => PathElement.curveTo(_.x0 * factor, _.y0 * factor, _.x1 * factor, _.y1 * factor, _.x2 * factor, _.y2 * factor),
            PathElementKind.Close => PathElement.close(),
        };
    }

    /// Return a translated copy of this element.
    pub fn translate(dx: f32, dy: f32): PathElement {
        return switch (_.kind) {
            PathElementKind.MoveTo => PathElement.moveTo(_.x0 + dx, _.y0 + dy),
            PathElementKind.LineTo => PathElement.lineTo(_.x0 + dx, _.y0 + dy),
            PathElementKind.QuadTo => PathElement.quadTo(_.x0 + dx, _.y0 + dy, _.x1 + dx, _.y1 + dy),
            PathElementKind.CurveTo => PathElement.curveTo(_.x0 + dx, _.y0 + dy, _.x1 + dx, _.y1 + dy, _.x2 + dx, _.y2 + dy),
            PathElementKind.Close => PathElement.close(),
        };
    }

    pub fn eql(other: PathElement): bool {
        if (_.kind != other.kind) return false;
        return switch (_.kind) {
            PathElementKind.MoveTo, PathElementKind.LineTo => _.x0 == other.x0 && _.y0 == other.y0,
            PathElementKind.QuadTo => _.x0 == other.x0 && _.y0 == other.y0 && _.x1 == other.x1 && _.y1 == other.y1,
            PathElementKind.CurveTo => _.x0 == other.x0 && _.y0 == other.y0 &&
                _.x1 == other.x1 && _.y1 == other.y1 &&
                _.x2 == other.x2 && _.y2 == other.y2,
            PathElementKind.Close => true,
        };
    }
}

/// Owned sequence of 2D vector path elements backed by `std.ArrayListUnmanaged(PathElement)`.
pub struct OutlinePath {
    pub elements: std.ArrayListUnmanaged(PathElement);

    pub static fn init(): OutlinePath {
        return OutlinePath {
            elements: std.ArrayListUnmanaged(PathElement).empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.elements.deinit(allocator);
    }

    pub fn clear(*_) {
        _.elements.clearRetainingCapacity();
    }

    pub fn len(): usize {
        return _.elements.items.len;
    }

    pub fn isEmpty(): bool {
        return _.elements.items.len == 0;
    }

    pub fn items(): []const PathElement {
        return _.elements.items;
    }

    pub fn get(index: usize): PathElement? {
        if (index >= _.elements.items.len) return null;
        return _.elements.items[index];
    }

    /// Append a `MoveTo(x, y)` command.
    pub fn moveTo(*_, allocator: std.mem.Allocator, x: f32, y: f32): void! {
        _.elements.append(allocator, PathElement.moveTo(x, y)) catch return DrawError.OutOfMemory;
    }

    /// Append a `LineTo(x, y)` command.
    pub fn lineTo(*_, allocator: std.mem.Allocator, x: f32, y: f32): void! {
        _.elements.append(allocator, PathElement.lineTo(x, y)) catch return DrawError.OutOfMemory;
    }

    /// Append a `QuadTo(cx, cy, x, y)` command.
    pub fn quadTo(*_, allocator: std.mem.Allocator, cx: f32, cy: f32, x: f32, y: f32): void! {
        _.elements.append(allocator, PathElement.quadTo(cx, cy, x, y)) catch return DrawError.OutOfMemory;
    }

    /// Append a `CurveTo(cx0, cy0, cx1, cy1, x, y)` command.
    pub fn curveTo(
        *_,
        allocator: std.mem.Allocator,
        cx0: f32,
        cy0: f32,
        cx1: f32,
        cy1: f32,
        x: f32,
        y: f32,
    ): void! {
        _.elements.append(allocator, PathElement.curveTo(cx0, cy0, cx1, cy1, x, y)) catch return DrawError.OutOfMemory;
    }

    /// Append a `Close` command.
    pub fn close(*_, allocator: std.mem.Allocator): void! {
        _.elements.append(allocator, PathElement.close()) catch return DrawError.OutOfMemory;
    }

    /// Count the number of contours (`MoveTo` commands) in this path.
    pub fn contourCount(): usize {
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.elements.items.len) {
            if (_.elements.items[i].kind == PathElementKind.MoveTo) {
                count += 1;
            }
            i += 1;
        }
        return count;
    }

    /// Apply affine matrix `mat` in-place to every element in the path.
    pub fn transformInPlace(*_, mat: MatrixF32) {
        let i: usize = 0;
        while (i < _.elements.items.len) {
            _.elements.items[i] = _.elements.items[i].transform(mat);
            i += 1;
        }
    }

    /// Uniformly scale every element in-place by `factor`.
    pub fn scaleInPlace(*_, factor: f32) {
        if (factor == 1.0) return;
        let i: usize = 0;
        while (i < _.elements.items.len) {
            _.elements.items[i] = _.elements.items[i].scale(factor);
            i += 1;
        }
    }

    /// Translate every element in-place by `(dx, dy)`.
    pub fn translateInPlace(*_, dx: f32, dy: f32) {
        if (dx == 0.0 && dy == 0.0) return;
        let i: usize = 0;
        while (i < _.elements.items.len) {
            _.elements.items[i] = _.elements.items[i].translate(dx, dy);
            i += 1;
        }
    }

    /// Compute the control-point bounding box of all commands in this path,
    /// or `null` if the path contains no coordinates.
    pub fn boundingBox(): BoundingBoxF32? {
        let hasAny = false;
        let xMin: f32 = 0.0;
        let yMin: f32 = 0.0;
        let xMax: f32 = 0.0;
        let yMax: f32 = 0.0;

        let i: usize = 0;
        while (i < _.elements.items.len) {
            const el = _.elements.items[i];
            if (el.kind == PathElementKind.MoveTo || el.kind == PathElementKind.LineTo) {
                if (!hasAny) {
                    xMin = el.x0;
                    yMin = el.y0;
                    xMax = el.x0;
                    yMax = el.y0;
                    hasAny = true;
                } else {
                    xMin = minF32(xMin, el.x0);
                    yMin = minF32(yMin, el.y0);
                    xMax = maxF32(xMax, el.x0);
                    yMax = maxF32(yMax, el.y0);
                }
            } else if (el.kind == PathElementKind.QuadTo) {
                if (!hasAny) {
                    xMin = minF32(el.x0, el.x1);
                    yMin = minF32(el.y0, el.y1);
                    xMax = maxF32(el.x0, el.x1);
                    yMax = maxF32(el.y0, el.y1);
                    hasAny = true;
                } else {
                    xMin = minF32(xMin, minF32(el.x0, el.x1));
                    yMin = minF32(yMin, minF32(el.y0, el.y1));
                    xMax = maxF32(xMax, maxF32(el.x0, el.x1));
                    yMax = maxF32(yMax, maxF32(el.y0, el.y1));
                }
            } else if (el.kind == PathElementKind.CurveTo) {
                const loX = minF32(el.x0, minF32(el.x1, el.x2));
                const loY = minF32(el.y0, minF32(el.y1, el.y2));
                const hiX = maxF32(el.x0, maxF32(el.x1, el.x2));
                const hiY = maxF32(el.y0, maxF32(el.y1, el.y2));
                if (!hasAny) {
                    xMin = loX;
                    yMin = loY;
                    xMax = hiX;
                    yMax = hiY;
                    hasAny = true;
                } else {
                    xMin = minF32(xMin, loX);
                    yMin = minF32(yMin, loY);
                    xMax = maxF32(xMax, hiX);
                    yMax = maxF32(yMax, hiY);
                }
            }
            i += 1;
        }

        if (!hasAny) return null;
        return BoundingBoxF32.new(xMin, yMin, xMax, yMax);
    }

    /// Format this outline path as an SVG `<path d="...">` data string.
    /// Caller owns the returned slice and must free it with `allocator`.
    pub fn toSvgPath(allocator: std.mem.Allocator): ([]u8)! {
        let buf = std.ArrayListUnmanaged(u8).empty;
        errdefer buf.deinit(allocator);

        let i: usize = 0;
        while (i < _.elements.items.len) {
            if (i > 0) {
                buf.append(allocator, ' ') catch return DrawError.OutOfMemory;
            }
            const el = _.elements.items[i];
            switch (el.kind) {
                PathElementKind.MoveTo => {
                    buf.append(allocator, 'M') catch return DrawError.OutOfMemory;
                    try appendSvgPair(allocator, &buf, el.x0, el.y0);
                },
                PathElementKind.LineTo => {
                    buf.append(allocator, 'L') catch return DrawError.OutOfMemory;
                    try appendSvgPair(allocator, &buf, el.x0, el.y0);
                },
                PathElementKind.QuadTo => {
                    buf.append(allocator, 'Q') catch return DrawError.OutOfMemory;
                    try appendSvgPair(allocator, &buf, el.x0, el.y0);
                    buf.append(allocator, ' ') catch return DrawError.OutOfMemory;
                    try appendSvgPair(allocator, &buf, el.x1, el.y1);
                },
                PathElementKind.CurveTo => {
                    buf.append(allocator, 'C') catch return DrawError.OutOfMemory;
                    try appendSvgPair(allocator, &buf, el.x0, el.y0);
                    buf.append(allocator, ' ') catch return DrawError.OutOfMemory;
                    try appendSvgPair(allocator, &buf, el.x1, el.y1);
                    buf.append(allocator, ' ') catch return DrawError.OutOfMemory;
                    try appendSvgPair(allocator, &buf, el.x2, el.y2);
                },
                PathElementKind.Close => {
                    buf.append(allocator, 'Z') catch return DrawError.OutOfMemory;
                },
            }
            i += 1;
        }

        return buf.toOwnedSlice(allocator) catch return DrawError.OutOfMemory;
    }

    /// Append all commands from a `CharStringSink`, transforming each point by `mat`.
    pub fn appendFromCharStringSink(
        *_,
        allocator: std.mem.Allocator,
        sink: CharStringSink,
        mat: MatrixF32,
    ): void! {
        const cmds = sink.commands();
        let i: usize = 0;
        while (i < cmds.len) {
            const c = cmds[i];
            switch (c.kind) {
                CharStringCommandKind.MoveTo => {
                    const p = mat.transformPoint(c.p0());
                    try _.moveTo(allocator, p.x, p.y);
                },
                CharStringCommandKind.LineTo => {
                    const p = mat.transformPoint(c.p0());
                    try _.lineTo(allocator, p.x, p.y);
                },
                CharStringCommandKind.CurveTo => {
                    const p0 = mat.transformPoint(c.p0());
                    const p1 = mat.transformPoint(c.p1());
                    const p2 = mat.transformPoint(c.p2());
                    try _.curveTo(allocator, p0.x, p0.y, p1.x, p1.y, p2.x, p2.y);
                },
                CharStringCommandKind.Close => {
                    try _.close(allocator);
                },
            }
            i += 1;
        }
    }
}

/// Source format backing an `OutlineGlyph` or `OutlineGlyphCollection`.
pub enum OutlineGlyphFormat {
    /// TrueType quadratic outlines (`glyf` + `loca`).
    Glyf,
    /// PostScript CFF version 1 cubic outlines (`CFF `).
    Cff,
    /// PostScript CFF version 2 variable cubic outlines (`CFF2`).
    Cff2,
    /// Standalone Adobe PostScript Type 1 outlines (`.pfb` / `.pfa`).
    Type1,
    /// OpenType Variable Composites (`VARC`).
    Varc,
}

/// A single glyph outline handle that can draw itself into an `OutlinePath`.
pub struct OutlineGlyph {
    pub outlineFormat: OutlineGlyphFormat;
    pub gid: GlyphId;
    pub unitsPerEm: u16;
    pub glyfTable: Glyf?;
    pub locaTable: Loca?;
    pub cffFont: CffFontRef?;
    pub type1Font: (*const Type1Font)?;
    pub type1GlyphIndex: usize;

    /// Format of the underlying outline source.
    pub fn format(): OutlineGlyphFormat {
        return _.outlineFormat;
    }

    /// Glyph identifier.
    pub fn glyphId(): GlyphId {
        return _.gid;
    }

    /// Returns `true` if this glyph is known to have no outline contours (e.g. space).
    pub fn isEmpty(): bool {
        if (_.outlineFormat == OutlineGlyphFormat.Glyf) {
            const g = _.glyfTable orelse return true;
            const l = _.locaTable orelse return true;
            const parsed = g.glyphForId(_.gid, l) catch return true;
            return parsed.kind == GlyphKind.Empty;
        }
        if (_.outlineFormat == OutlineGlyphFormat.Cff || _.outlineFormat == OutlineGlyphFormat.Cff2) {
            const cf = _.cffFont orelse return true;
            const cs = cf.charstringData(_.gid) catch return true;
            return cs.len == 0;
        }
        if (_.outlineFormat == OutlineGlyphFormat.Type1) {
            const t1 = _.type1Font orelse return true;
            return _.type1GlyphIndex >= t1.glyphCount();
        }
        return true;
    }

    /// Draw this glyph's outline into `outPath` using `settings`, returning `AdjustedMetrics`.
    pub fn draw(
        allocator: std.mem.Allocator,
        settings: DrawSettings,
        outPath: *OutlinePath,
    ): AdjustedMetrics! {
        try settings.size.validate();
        const scale = settings.size.scaleFactor(_.unitsPerEm);
        const startLen = outPath.len();

        switch (_.outlineFormat) {
            OutlineGlyphFormat.Glyf => {
                const glyfT = _.glyfTable orelse return DrawError.ReadFailed;
                const locaT = _.locaTable orelse return DrawError.ReadFailed;
                const rootMat = matrixScale(scale, scale);
                try drawGlyfRecursive(allocator, glyfT, locaT, _.gid, rootMat, 0, outPath);
            },
            OutlineGlyphFormat.Cff, OutlineGlyphFormat.Cff2 => {
                const cf = _.cffFont orelse return DrawError.ReadFailed;
                try drawCffOutline(allocator, cf, _.gid, settings.coords, scale, outPath);
            },
            OutlineGlyphFormat.Type1 => {
                const t1 = _.type1Font orelse return DrawError.ReadFailed;
                try drawType1Outline(allocator, t1, _.type1GlyphIndex, scale, outPath);
            },
            OutlineGlyphFormat.Varc => {
                return DrawError.UnsupportedFormat;
            },
        }

        if (outPath.len() == startLen) {
            return AdjustedMetrics.empty();
        }
        return AdjustedMetrics.fromBounds(outPath.boundingBox());
    }

    /// Compute the bounding box of this glyph at `settings` by drawing into a temporary path.
    pub fn bounds(allocator: std.mem.Allocator, settings: DrawSettings): BoundingBoxF32?! {
        let tmp = OutlinePath.init();
        defer tmp.deinit(allocator);
        const metrics = try _.draw(allocator, settings, &tmp);
        return metrics.bounds;
    }
}

fn drawSimpleGlyf(
    allocator: std.mem.Allocator,
    simple: SimpleGlyph,
    mat: MatrixF32,
    outPath: *OutlinePath,
): void! {
    let segs = std.ArrayList(OutlineSegment).empty;
    defer segs.deinit(allocator);

    simpleGlyphToSegments(allocator, simple, &segs) catch return DrawError.InvalidOutline;

    let i: usize = 0;
    while (i < segs.items.len) {
        const s = segs.items[i];
        switch (s.kind) {
            OutlineSegmentKind.MoveTo => {
                const p = mat.transformPoint(PointF32.new(s.x0, s.y0));
                try outPath.moveTo(allocator, p.x, p.y);
            },
            OutlineSegmentKind.LineTo => {
                const p = mat.transformPoint(PointF32.new(s.x0, s.y0));
                try outPath.lineTo(allocator, p.x, p.y);
            },
            OutlineSegmentKind.QuadTo => {
                const c = mat.transformPoint(PointF32.new(s.x0, s.y0));
                const p = mat.transformPoint(PointF32.new(s.x1, s.y1));
                try outPath.quadTo(allocator, c.x, c.y, p.x, p.y);
            },
            OutlineSegmentKind.CurveTo => {
                const c0 = mat.transformPoint(PointF32.new(s.x0, s.y0));
                const c1 = mat.transformPoint(PointF32.new(s.x1, s.y1));
                const p = mat.transformPoint(PointF32.new(s.x2, s.y2));
                try outPath.curveTo(allocator, c0.x, c0.y, c1.x, c1.y, p.x, p.y);
            },
            OutlineSegmentKind.Close => {
                try outPath.close(allocator);
            },
        }
        i += 1;
    }
}

fn drawGlyfRecursive(
    allocator: std.mem.Allocator,
    glyfT: Glyf,
    locaT: Loca,
    gid: GlyphId,
    parentMat: MatrixF32,
    depth: usize,
    outPath: *OutlinePath,
): void! {
    if (depth >= Limits.MAX_COMPOSITE_DEPTH) {
        return DrawError.CompositeDepthExceeded;
    }
    const parsed = glyfT.glyphForId(gid, locaT) catch return DrawError.ReadFailed;
    switch (parsed.kind) {
        GlyphKind.Empty => {
            return;
        },
        GlyphKind.Simple => {
            try drawSimpleGlyf(allocator, parsed.simple, parentMat, outPath);
        },
        GlyphKind.Composite => {
            let iter = parsed.composite.components();
            while (comp := iter.next()) {
                const xx = comp.transform.xx.toF32();
                const yx = comp.transform.yx.toF32();
                const xy = comp.transform.xy.toF32();
                const yy = comp.transform.yy.toF32();
                let dx: f32 = 0.0;
                let dy: f32 = 0.0;
                if (comp.anchor.isOffset()) {
                    const ox: f32 = @floatFromInt(comp.anchor.arg1);
                    const oy: f32 = @floatFromInt(comp.anchor.arg2);
                    if (comp.flags.scaledComponentOffset()) {
                        dx = xx * ox + xy * oy;
                        dy = yx * ox + yy * oy;
                    } else {
                        dx = ox;
                        dy = oy;
                    }
                }
                const localMat = MatrixF32 {
                    xx: xx,
                    yx: yx,
                    xy: xy,
                    yy: yy,
                    dx: dx,
                    dy: dy,
                };
                const combined = parentMat.mul(localMat);
                try drawGlyfRecursive(allocator, glyfT, locaT, comp.glyph, combined, depth + 1, outPath);
            }
        },
    }
}

fn drawCffOutline(
    allocator: std.mem.Allocator,
    cf: CffFontRef,
    gid: GlyphId,
    coords: []const F2Dot14,
    scale: f32,
    outPath: *OutlinePath,
): void! {
    const csBytes = cf.charstringData(gid) catch return DrawError.GlyphNotFound;
    if (csBytes.len == 0) return;

    const sfIdx = cf.subfontIndex(gid);
    const sf = cf.subfont(sfIdx, coords) catch return DrawError.InvalidSubfont;
    const blend = cf.blendState(coords, sf.storeIndex) catch return DrawError.VariationError;

    let sink = CharStringSink.init(allocator);
    defer sink.deinit();

    const evaluator = CharStringEvaluator.new(cf.isCff2, cf.globalSubrs, sf.localSubrs, blend);
    * = evaluator.evaluate(csBytes, &sink) catch return DrawError.CharStringEvalFailed;

    const scaleMat = matrixScale(scale, scale);
    try outPath.appendFromCharStringSink(allocator, sink, scaleMat);
}

fn drawType1Outline(
    allocator: std.mem.Allocator,
    t1: *const Type1Font,
    glyphIndex: usize,
    scale: f32,
    outPath: *OutlinePath,
): void! {
    if (glyphIndex >= t1.glyphCount()) {
        return DrawError.GlyphNotFound;
    }
    const entry = t1.glyphs.items[glyphIndex];
    const decrypted = t1.decryptGlyph(allocator, entry.name) catch return DrawError.CharStringEvalFailed;
    defer allocator.free(decrypted);

    let sink = CharStringSink.init(allocator);
    defer sink.deinit();

    const cs = Type1CharString.new(decrypted);
    * = cs.evaluate(&EMPTY_SUBRS, &sink) catch return DrawError.CharStringEvalFailed;

    const scaleMat = matrixScale(scale, scale);
    try outPath.appendFromCharStringSink(allocator, sink, scaleMat);
}

/// Unified collection of outline glyphs backed by TrueType `glyf`/`loca`, `CFF`, `CFF2`, or `Type1`.
pub struct OutlineGlyphCollection {
    pub outlineFormat: OutlineGlyphFormat;
    pub unitsPerEmVal: u16;
    pub glyphCount: u32;
    pub glyfTable: Glyf?;
    pub locaTable: Loca?;
    pub cffFont: CffFontRef?;
    pub type1Font: (*const Type1Font)?;

    /// Create an outline collection backed by TrueType `glyf` and `loca` tables.
    pub static fn fromGlyfLoca(glyfT: Glyf, locaT: Loca, upem: u16, numGlyphs: u32): OutlineGlyphCollection {
        return OutlineGlyphCollection {
            outlineFormat: OutlineGlyphFormat.Glyf, unitsPerEmVal: upem, glyphCount: numGlyphs,
            glyfTable: glyfT, locaTable: locaT, cffFont: null, type1Font: null,
        };
    }

    /// Create an outline collection backed by a `CFF` (v1) table.
    pub static fn fromCff(cffT: Cff, topDictIndex: usize, upem: u16): OutlineGlyphCollection! {
        const cf = CffFontRef.fromCff(cffT, topDictIndex) catch return DrawError.ReadFailed;
        return OutlineGlyphCollection {
            outlineFormat: OutlineGlyphFormat.Cff, unitsPerEmVal: if (upem > 0) upem else cf.unitsPerEm(),
            glyphCount: cf.numGlyphs(), glyfTable: null, locaTable: null, cffFont: cf, type1Font: null,
        };
    }

    /// Create an outline collection backed by a `CFF2` table.
    pub static fn fromCff2(cff2T: Cff2, upem: u16): OutlineGlyphCollection! {
        const cf = CffFontRef.fromCff2(cff2T) catch return DrawError.ReadFailed;
        return OutlineGlyphCollection {
            outlineFormat: OutlineGlyphFormat.Cff2, unitsPerEmVal: if (upem > 0) upem else cf.unitsPerEm(),
            glyphCount: cf.numGlyphs(), glyfTable: null, locaTable: null, cffFont: cf, type1Font: null,
        };
    }

    /// Create an outline collection backed by a parsed standalone `Type1Font`.
    pub static fn fromType1(fontPtr: *const Type1Font, upem: u16): OutlineGlyphCollection {
        return OutlineGlyphCollection {
            outlineFormat: OutlineGlyphFormat.Type1, unitsPerEmVal: if (upem > 0) upem else 1000,
            glyphCount: @intCast(fontPtr.glyphCount()), glyfTable: null, locaTable: null, cffFont: null, type1Font: fontPtr,
        };
    }

    pub fn format(): OutlineGlyphFormat { return _.outlineFormat; }
    pub fn len(): usize { return @as(usize, _.glyphCount); }
    pub fn isEmpty(): bool { return _.glyphCount == 0; }
    pub fn unitsPerEm(): u16 { return _.unitsPerEmVal; }

    /// Look up an `OutlineGlyph` by `GlyphId`, or `null` if out of range.
    pub fn get(gid: GlyphId): OutlineGlyph? {
        const raw = gid.toU32();
        if (raw >= _.glyphCount) return null;
        return OutlineGlyph {
            outlineFormat: _.outlineFormat, gid: gid, unitsPerEm: _.unitsPerEmVal,
            glyfTable: _.glyfTable, locaTable: _.locaTable, cffFont: _.cffFont,
            type1Font: _.type1Font, type1GlyphIndex: @as(usize, raw),
        };
    }

    /// Convenience helper to draw `gid` directly into `outPath`.
    pub fn drawGlyph(
        allocator: std.mem.Allocator,
        gid: GlyphId,
        settings: DrawSettings,
        outPath: *OutlinePath,
    ): AdjustedMetrics! {
        const glyph = _.get(gid) orelse return DrawError.GlyphNotFound;
        return glyph.draw(allocator, settings, outPath);
    }
}

// ============================================================================
// PART 2: Color Glyph & COLR v0 / v1 Traversal Model
// ============================================================================

/// Format of a color glyph entry inside the `COLR` table.
pub enum ColorGlyphFormat {
    /// Layered solid-color glyph format (COLR version 0).
    ColrV0,
    /// Full paint-graph format with gradients, transforms, and compositing (COLR version 1).
    ColrV1,
}

/// Kind of fill brush emitted during COLR paint traversal.
pub enum ColorBrushKind {
    /// Uniform solid color fill.
    Solid,
    /// Linear gradient defined by 3 control points `(p0, p1, p2)`.
    LinearGradient,
    /// Two-circle radial gradient `(p0, r0)` -> `(p1, r1)`.
    RadialGradient,
    /// Conical / sweep gradient centered at `p0` from `startAngleDeg` to `endAngleDeg`.
    SweepGradient,
}

/// A resolved gradient color stop with palette color, offset, and alpha.
pub struct ColorStopModel {
    /// Normalized stop position along the color line (may extend outside `[0, 1]`).
    pub offset: f32;
    /// Original CPAL palette entry index (`0xFFFF` = foreground color).
    pub paletteIndex: u16;
    /// Opacity multiplier in `[0.0, 1.0]`.
    pub alpha: f32;
    /// Resolved RGBA color from `CPAL` (or foreground color if `usesForeground`).
    pub color: ColorRecord;
    /// True when `paletteIndex == FOREGROUND_COLOR_INDEX`.
    pub usesForeground: bool;

    /// Resolve a `ColorStopModel` against an optional `Cpal` table and `foreground` color.
    pub static fn resolve(
        stopOffset: f32,
        palEntryIdx: u16,
        alphaVal: f32,
        cpalOpt: Cpal?,
        paletteIdx: u16,
        foreground: ColorRecord,
    ): ColorStopModel {
        const isFg = palEntryIdx == FOREGROUND_COLOR_INDEX;
        let resolvedColor = foreground;
        if (!isFg) {
            if (cpalT := cpalOpt) {
                resolvedColor = cpalT.paletteEntry(paletteIdx, palEntryIdx) orelse ColorRecord.new(0, 0, 0, 255);
            } else {
                resolvedColor = ColorRecord.new(0, 0, 0, 255);
            }
        }
        return ColorStopModel {
            offset: stopOffset,
            paletteIndex: palEntryIdx,
            alpha: clampF32(alphaVal, 0.0, 1.0),
            color: resolvedColor,
            usesForeground: isFg,
        };
    }

    pub fn eql(other: ColorStopModel): bool {
        return _.offset == other.offset &&
            _.paletteIndex == other.paletteIndex &&
            _.alpha == other.alpha &&
            _.usesForeground == other.usesForeground &&
            _.color.toRgbaU32() == other.color.toRgbaU32();
    }
}

/// Resolved paint fill brush (solid color or gradient with slice range into `ColorPainterBuffer.stops`).
pub struct ColorBrush {
    pub kind: ColorBrushKind;
    /// Solid fill palette index (`0xFFFF` = foreground).
    pub paletteIndex: u16;
    /// Solid fill alpha multiplier (`[0.0, 1.0]`).
    pub alpha: f32;
    /// Resolved solid fill RGBA color.
    pub color: ColorRecord;
    /// True if solid fill uses the text foreground color.
    pub usesForeground: bool;
    /// Gradient control point 0 (linear start, radial start circle center, sweep center).
    pub p0: PointF32;
    /// Gradient control point 1 (linear end, radial end circle center).
    pub p1: PointF32;
    /// Gradient control point 2 (linear rotation point).
    pub p2: PointF32;
    /// Radial gradient start circle radius.
    pub r0: f32;
    /// Radial gradient end circle radius.
    pub r1: f32;
    /// Sweep gradient start angle in degrees.
    pub startAngleDeg: f32;
    /// Sweep gradient end angle in degrees.
    pub endAngleDeg: f32;
    /// Gradient extend mode (`Pad`, `Repeat`, `Reflect`).
    pub extend: Extend;
    /// Starting index in `ColorPainterBuffer.stops`.
    pub stopStart: usize;
    /// Number of stops in `ColorPainterBuffer.stops`.
    pub stopCount: usize;

    pub static fn solid(palEntryIdx: u16, alphaVal: f32, resolvedColor: ColorRecord): ColorBrush {
        return ColorBrush {
            kind: ColorBrushKind.Solid, paletteIndex: palEntryIdx, alpha: clampF32(alphaVal, 0.0, 1.0),
            color: resolvedColor, usesForeground: palEntryIdx == FOREGROUND_COLOR_INDEX,
            p0: PointF32.new(0.0, 0.0), p1: PointF32.new(0.0, 0.0), p2: PointF32.new(0.0, 0.0),
            r0: 0.0, r1: 0.0, startAngleDeg: 0.0, endAngleDeg: 0.0,
            extend: Extend.Pad, stopStart: 0, stopCount: 0,
        };
    }

    pub static fn linearGradient(pt0: PointF32, pt1: PointF32, pt2: PointF32, ext: Extend, stopStartIdx: usize, stopCnt: usize): ColorBrush {
        return ColorBrush {
            kind: ColorBrushKind.LinearGradient, paletteIndex: 0, alpha: 1.0,
            color: ColorRecord.new(0, 0, 0, 255), usesForeground: false,
            p0: pt0, p1: pt1, p2: pt2,
            r0: 0.0, r1: 0.0, startAngleDeg: 0.0, endAngleDeg: 0.0,
            extend: ext, stopStart: stopStartIdx, stopCount: stopCnt,
        };
    }

    pub static fn radialGradient(c0: PointF32, rad0: f32, c1: PointF32, rad1: f32, ext: Extend, stopStartIdx: usize, stopCnt: usize): ColorBrush {
        return ColorBrush {
            kind: ColorBrushKind.RadialGradient, paletteIndex: 0, alpha: 1.0,
            color: ColorRecord.new(0, 0, 0, 255), usesForeground: false,
            p0: c0, p1: c1, p2: PointF32.new(0.0, 0.0),
            r0: rad0, r1: rad1, startAngleDeg: 0.0, endAngleDeg: 0.0,
            extend: ext, stopStart: stopStartIdx, stopCount: stopCnt,
        };
    }

    pub static fn sweepGradient(center: PointF32, startDeg: f32, endDeg: f32, ext: Extend, stopStartIdx: usize, stopCnt: usize): ColorBrush {
        return ColorBrush {
            kind: ColorBrushKind.SweepGradient, paletteIndex: 0, alpha: 1.0,
            color: ColorRecord.new(0, 0, 0, 255), usesForeground: false,
            p0: center, p1: PointF32.new(0.0, 0.0), p2: PointF32.new(0.0, 0.0),
            r0: 0.0, r1: 0.0, startAngleDeg: startDeg, endAngleDeg: endDeg,
            extend: ext, stopStart: stopStartIdx, stopCount: stopCnt,
        };
    }
}

/// Discriminant for recorded commands in `ColorPainterBuffer`.
pub enum PaintCommandKind {
    PushTransform,
    PopTransform,
    PushClipGlyph,
    PushClipBox,
    PopClip,
    Fill,
    PushLayer,
    PopLayer,
}

/// A single recorded paint command from COLRv0 / COLRv1 evaluation.
pub struct PaintCommand {
    pub kind: PaintCommandKind;
    pub transform: MatrixF32;
    pub glyphId: GlyphId;
    pub clipBox: BoundingBoxF32;
    pub brush: ColorBrush;
    pub compositeMode: CompositeMode;

    static fn blank(k: PaintCommandKind): PaintCommand {
        return PaintCommand {
            kind: k, transform: MatrixF32.IDENTITY, glyphId: GlyphId.NOTDEF,
            clipBox: BoundingBoxF32.new(0.0, 0.0, 0.0, 0.0),
            brush: ColorBrush.solid(0, 1.0, ColorRecord.new(0, 0, 0, 255)),
            compositeMode: CompositeMode.SrcOver,
        };
    }

    pub static fn pushTransform(mat: MatrixF32): PaintCommand {
        let cmd = PaintCommand.blank(PaintCommandKind.PushTransform);
        cmd.transform = mat;
        return cmd;
    }

    pub static fn popTransform(): PaintCommand {
        return PaintCommand.blank(PaintCommandKind.PopTransform);
    }

    pub static fn pushClipGlyph(gid: GlyphId): PaintCommand {
        let cmd = PaintCommand.blank(PaintCommandKind.PushClipGlyph);
        cmd.glyphId = gid;
        return cmd;
    }

    pub static fn pushClipBox(box: BoundingBoxF32): PaintCommand {
        let cmd = PaintCommand.blank(PaintCommandKind.PushClipBox);
        cmd.clipBox = box;
        return cmd;
    }

    pub static fn popClip(): PaintCommand {
        return PaintCommand.blank(PaintCommandKind.PopClip);
    }

    pub static fn fill(brushVal: ColorBrush): PaintCommand {
        let cmd = PaintCommand.blank(PaintCommandKind.Fill);
        cmd.brush = brushVal;
        return cmd;
    }

    pub static fn pushLayer(mode: CompositeMode): PaintCommand {
        let cmd = PaintCommand.blank(PaintCommandKind.PushLayer);
        cmd.compositeMode = mode;
        return cmd;
    }

    pub static fn popLayer(): PaintCommand {
        return PaintCommand.blank(PaintCommandKind.PopLayer);
    }
}

/// Command recorder implementing the COLR v0/v1 `ColorPainter` protocol.
pub struct ColorPainterBuffer {
    pub commands: std.ArrayListUnmanaged(PaintCommand);
    pub stops: std.ArrayListUnmanaged(ColorStopModel);

    pub static fn init(): ColorPainterBuffer {
        return ColorPainterBuffer {
            commands: std.ArrayListUnmanaged(PaintCommand).empty,
            stops: std.ArrayListUnmanaged(ColorStopModel).empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.commands.deinit(allocator);
        _.stops.deinit(allocator);
    }

    pub fn clear(*_) {
        _.commands.clearRetainingCapacity();
        _.stops.clearRetainingCapacity();
    }

    pub fn commandCount(): usize {
        return _.commands.items.len;
    }

    pub fn stopCount(): usize {
        return _.stops.items.len;
    }

    pub fn commandSlice(): []const PaintCommand {
        return _.commands.items;
    }

    pub fn stopSlice(): []const ColorStopModel {
        return _.stops.items;
    }

    /// Return the slice of resolved color stops belonging to `brush`.
    pub fn stopsForBrush(brush: ColorBrush): []const ColorStopModel {
        if (brush.stopStart > _.stops.items.len) return _.stops.items[0..0];
        const end = brush.stopStart + brush.stopCount;
        if (end > _.stops.items.len) return _.stops.items[brush.stopStart.._.stops.items.len];
        return _.stops.items[brush.stopStart..end];
    }

    pub fn pushTransform(*_, allocator: std.mem.Allocator, mat: MatrixF32): void! {
        _.commands.append(allocator, PaintCommand.pushTransform(mat)) catch return ReadError.OutOfMemory;
    }

    pub fn popTransform(*_, allocator: std.mem.Allocator): void! {
        _.commands.append(allocator, PaintCommand.popTransform()) catch return ReadError.OutOfMemory;
    }

    pub fn pushClipGlyph(*_, allocator: std.mem.Allocator, gid: GlyphId): void! {
        _.commands.append(allocator, PaintCommand.pushClipGlyph(gid)) catch return ReadError.OutOfMemory;
    }

    pub fn pushClipBox(*_, allocator: std.mem.Allocator, box: BoundingBoxF32): void! {
        _.commands.append(allocator, PaintCommand.pushClipBox(box)) catch return ReadError.OutOfMemory;
    }

    pub fn popClip(*_, allocator: std.mem.Allocator): void! {
        _.commands.append(allocator, PaintCommand.popClip()) catch return ReadError.OutOfMemory;
    }

    pub fn fill(*_, allocator: std.mem.Allocator, brush: ColorBrush): void! {
        _.commands.append(allocator, PaintCommand.fill(brush)) catch return ReadError.OutOfMemory;
    }

    pub fn pushLayer(*_, allocator: std.mem.Allocator, mode: CompositeMode): void! {
        _.commands.append(allocator, PaintCommand.pushLayer(mode)) catch return ReadError.OutOfMemory;
    }

    pub fn popLayer(*_, allocator: std.mem.Allocator): void! {
        _.commands.append(allocator, PaintCommand.popLayer()) catch return ReadError.OutOfMemory;
    }

    pub fn appendStop(*_, allocator: std.mem.Allocator, stop: ColorStopModel): void! {
        _.stops.append(allocator, stop) catch return ReadError.OutOfMemory;
    }
}

/// Guards COLRv1 paint graph traversal against cycles, excessive recursion depth,
/// and exponential DAG expansion (`Limits.MAX_COLR_DEPTH` and `Limits.MAX_COLR_VISITS`).
pub struct CycleDetector {
    pub activeOffsets: [64]usize;
    pub depth: usize;
    pub totalVisits: usize;
    pub maxDepth: usize;
    pub maxVisits: usize;

    pub static fn init(): CycleDetector {
        return CycleDetector {
            activeOffsets: [0; 64],
            depth: 0,
            totalVisits: 0,
            maxDepth: Limits.MAX_COLR_DEPTH,
            maxVisits: Limits.MAX_COLR_VISITS,
        };
    }

    pub static fn withLimits(depthLimit: usize, visitLimit: usize): CycleDetector {
        const cappedDepth = if (depthLimit > 64) 64 else depthLimit;
        return CycleDetector {
            activeOffsets: [0; 64],
            depth: 0,
            totalVisits: 0,
            maxDepth: cappedDepth,
            maxVisits: visitLimit,
        };
    }

    /// Returns `true` if `offsetKey` is currently active on the traversal stack.
    pub fn contains(offsetKey: usize): bool {
        let i: usize = 0;
        while (i < _.depth) {
            if (_.activeOffsets[i] == offsetKey) return true;
            i += 1;
        }
        return false;
    }

    /// Enter a paint node identified by `offsetKey`.
    /// Returns `ReadError.CycleDetected` on cycle, depth overflow, or visit budget exhaustion.
    pub fn enter(*_, offsetKey: usize): void! {
        if (_.totalVisits >= _.maxVisits) {
            return ReadError.CycleDetected;
        }
        if (_.depth >= _.maxDepth || _.depth >= 64) {
            return ReadError.CycleDetected;
        }
        if (_.contains(offsetKey)) {
            return ReadError.CycleDetected;
        }
        _.activeOffsets[_.depth] = offsetKey;
        _.depth += 1;
        _.totalVisits += 1;
    }

    /// Leave the most recently entered paint node.
    pub fn leave(*_) {
        if (_.depth > 0) {
            _.depth -= 1;
        }
    }

    pub fn currentDepth(): usize {
        return _.depth;
    }

    pub fn visits(): usize {
        return _.totalVisits;
    }
}

/// Internal helper that evaluates COLRv1 `ItemVariationStore` deltas using optional `DeltaSetIndexMap`.
struct ColrVarEvaluator {
    store: ItemVariationStore?;
    indexMap: DeltaSetIndexMap?;
    coords: []const F2Dot14;

    static fn fromColr(colrT: Colr, coordsArg: []const F2Dot14): ColrVarEvaluator {
        if (coordsArg.len == 0) {
            return ColrVarEvaluator {
                store: null,
                indexMap: null,
                coords: coordsArg,
            };
        }
        let storeOpt: ItemVariationStore? = null;
        if (ivsDataOpt := colrT.itemVariationStoreData() catch null) {
            if (ivsData := ivsDataOpt) {
                storeOpt = ItemVariationStore.read(ivsData) catch null;
            }
        }
        let mapOpt: DeltaSetIndexMap? = null;
        if (mapDataOpt := colrT.varIndexMapData() catch null) {
            if (mapData := mapDataOpt) {
                mapOpt = DeltaSetIndexMap.read(mapData) catch null;
            }
        }
        return ColrVarEvaluator {
            store: storeOpt,
            indexMap: mapOpt,
            coords: coordsArg,
        };
    }

    fn deltaRawF32(varIndexBase: u32, fieldIndex: u32): f32 {
        if (varIndexBase == NO_VARIATION_INDEX || _.coords.len == 0) {
            return 0.0;
        }
        const st = _.store orelse return 0.0;
        const logicalIdx = varIndexBase +% fieldIndex;
        let dsIdx = DeltaSetIndex.fromU32(logicalIdx);
        if (idxMap := _.indexMap) {
            dsIdx = idxMap.get(logicalIdx) catch return 0.0;
        }
        const delta = st.computeDelta(dsIdx, _.coords) orelse return 0.0;
        return delta.toF32();
    }

    fn deltaF2Dot14(varIndexBase: u32, fieldIndex: u32): f32 {
        return _.deltaRawF32(varIndexBase, fieldIndex) * F2DOT14_SCALE;
    }

    fn deltaFixed(varIndexBase: u32, fieldIndex: u32): f32 {
        return _.deltaRawF32(varIndexBase, fieldIndex) * FIXED_SCALE;
    }
}

fn paintOffsetKey(colrData: FontData, paintData: FontData): usize {
    const basePtr = unsafe { @intFromPtr(colrData.bytes.ptr) };
    const nodePtr = unsafe { @intFromPtr(paintData.bytes.ptr) };
    if (nodePtr >= basePtr) {
        return nodePtr - basePtr;
    }
    return nodePtr;
}

fn resolvePaletteColor(cpalOpt: Cpal?, paletteIdx: u16, entryIdx: u16, foreground: ColorRecord): ColorRecord {
    if (entryIdx == FOREGROUND_COLOR_INDEX) {
        return foreground;
    }
    if (cpalT := cpalOpt) {
        return cpalT.paletteEntry(paletteIdx, entryIdx) orelse ColorRecord.new(0, 0, 0, 255);
    }
    return ColorRecord.new(0, 0, 0, 255);
}

fn collectStaticStops(
    allocator: std.mem.Allocator,
    line: ColorLine,
    cpalOpt: Cpal?,
    paletteIdx: u16,
    foreground: ColorRecord,
    painter: *ColorPainterBuffer,
): [2]usize! {
    const startIdx = painter.stopCount();
    const n = line.len();
    let i: usize = 0;
    while (i < n) {
        if (st := line.stop(i)) {
            const model = ColorStopModel.resolve(
                st.stopOffsetF32(),
                st.paletteIndex,
                st.alphaF32(),
                cpalOpt,
                paletteIdx,
                foreground,
            );
            try painter.appendStop(allocator, model);
        }
        i += 1;
    }
    return [startIdx, painter.stopCount() - startIdx];
}

fn collectVarStops(
    allocator: std.mem.Allocator,
    line: VarColorLine,
    cpalOpt: Cpal?,
    paletteIdx: u16,
    foreground: ColorRecord,
    varEval: ColrVarEvaluator,
    painter: *ColorPainterBuffer,
): [2]usize! {
    const startIdx = painter.stopCount();
    const n = line.len();
    let i: usize = 0;
    while (i < n) {
        if (st := line.stop(i)) {
            const off = st.stopOffsetF32() + varEval.deltaF2Dot14(st.varIndexBase, 0);
            const alphaVal = st.alphaF32() + varEval.deltaF2Dot14(st.varIndexBase, 1);
            const model = ColorStopModel.resolve(
                off,
                st.paletteIndex,
                alphaVal,
                cpalOpt,
                paletteIdx,
                foreground,
            );
            try painter.appendStop(allocator, model);
        }
        i += 1;
    }
    return [startIdx, painter.stopCount() - startIdx];
}

fn evalClipBox(box: ClipBox, varEval: ColrVarEvaluator, scale: f32): BoundingBoxF32 {
    let xMin: f32 = @floatFromInt(box.xMin.toI16());
    let yMin: f32 = @floatFromInt(box.yMin.toI16());
    let xMax: f32 = @floatFromInt(box.xMax.toI16());
    let yMax: f32 = @floatFromInt(box.yMax.toI16());
    if (box.isVariable) {
        xMin += varEval.deltaRawF32(box.varIndexBase, 0);
        yMin += varEval.deltaRawF32(box.varIndexBase, 1);
        xMax += varEval.deltaRawF32(box.varIndexBase, 2);
        yMax += varEval.deltaRawF32(box.varIndexBase, 3);
    }
    return BoundingBoxF32.new(xMin * scale, yMin * scale, xMax * scale, yMax * scale);
}

fn traversePaintNode(
    allocator: std.mem.Allocator,
    colrT: Colr,
    cpalOpt: Cpal?,
    paletteIdx: u16,
    foreground: ColorRecord,
    varEval: ColrVarEvaluator,
    detector: *CycleDetector,
    paintNode: Paint,
    painter: *ColorPainterBuffer,
): void! {
    const nodeKey = paintOffsetKey(colrT.data, paintNode.data);
    try detector.enter(nodeKey);
    defer detector.leave();

    switch (paintNode.format) {
        PaintFormat.ColrLayers => {
            const layersPaint = try paintNode.asColrLayers();
            const layerListOpt = try colrT.layerList();
            const layerList = layerListOpt orelse return ReadError.NullOffset;
            let idx: usize = @as(usize, layersPaint.firstLayerIndex);
            const endIdx = layersPaint.endLayerIndex();
            while (idx < endIdx) {
                const child = try layerList.paint(idx);
                try traversePaintNode(allocator, colrT, cpalOpt, paletteIdx, foreground, varEval, detector, child, painter);
                idx += 1;
            }
        },
        PaintFormat.Solid => {
            const p = try paintNode.asSolid();
            const col = resolvePaletteColor(cpalOpt, paletteIdx, p.paletteIndex, foreground);
            try painter.fill(allocator, ColorBrush.solid(p.paletteIndex, p.alphaF32(), col));
        },
        PaintFormat.VarSolid => {
            const p = try paintNode.asVarSolid();
            const col = resolvePaletteColor(cpalOpt, paletteIdx, p.paletteIndex, foreground);
            const alphaVal = p.alphaF32() + varEval.deltaF2Dot14(p.varIndexBase, 0);
            try painter.fill(allocator, ColorBrush.solid(p.paletteIndex, alphaVal, col));
        },
        PaintFormat.LinearGradient => {
            const p = try paintNode.asLinearGradient();
            const line = try p.colorLine();
            const r = try collectStaticStops(allocator, line, cpalOpt, paletteIdx, foreground, painter);
            try painter.fill(allocator, ColorBrush.linearGradient(
                PointF32.new(@floatFromInt(p.x0.toI16()), @floatFromInt(p.y0.toI16())),
                PointF32.new(@floatFromInt(p.x1.toI16()), @floatFromInt(p.y1.toI16())),
                PointF32.new(@floatFromInt(p.x2.toI16()), @floatFromInt(p.y2.toI16())),
                line.extend, r[0], r[1],
            ));
        },
        PaintFormat.VarLinearGradient => {
            const p = try paintNode.asVarLinearGradient();
            const line = try p.colorLine();
            const r = try collectVarStops(allocator, line, cpalOpt, paletteIdx, foreground, varEval, painter);
            const x0 = @as(f32, @floatFromInt(p.x0.toI16())) + varEval.deltaRawF32(p.varIndexBase, 0);
            const y0 = @as(f32, @floatFromInt(p.y0.toI16())) + varEval.deltaRawF32(p.varIndexBase, 1);
            const x1 = @as(f32, @floatFromInt(p.x1.toI16())) + varEval.deltaRawF32(p.varIndexBase, 2);
            const y1 = @as(f32, @floatFromInt(p.y1.toI16())) + varEval.deltaRawF32(p.varIndexBase, 3);
            const x2 = @as(f32, @floatFromInt(p.x2.toI16())) + varEval.deltaRawF32(p.varIndexBase, 4);
            const y2 = @as(f32, @floatFromInt(p.y2.toI16())) + varEval.deltaRawF32(p.varIndexBase, 5);
            try painter.fill(allocator, ColorBrush.linearGradient(PointF32.new(x0, y0), PointF32.new(x1, y1), PointF32.new(x2, y2), line.extend, r[0], r[1]));
        },
        PaintFormat.RadialGradient => {
            const p = try paintNode.asRadialGradient();
            const line = try p.colorLine();
            const r = try collectStaticStops(allocator, line, cpalOpt, paletteIdx, foreground, painter);
            try painter.fill(allocator, ColorBrush.radialGradient(
                PointF32.new(@floatFromInt(p.x0.toI16()), @floatFromInt(p.y0.toI16())), @floatFromInt(p.radius0.toU16()),
                PointF32.new(@floatFromInt(p.x1.toI16()), @floatFromInt(p.y1.toI16())), @floatFromInt(p.radius1.toU16()),
                line.extend, r[0], r[1],
            ));
        },
        PaintFormat.VarRadialGradient => {
            const p = try paintNode.asVarRadialGradient();
            const line = try p.colorLine();
            const r = try collectVarStops(allocator, line, cpalOpt, paletteIdx, foreground, varEval, painter);
            const x0 = @as(f32, @floatFromInt(p.x0.toI16())) + varEval.deltaRawF32(p.varIndexBase, 0);
            const y0 = @as(f32, @floatFromInt(p.y0.toI16())) + varEval.deltaRawF32(p.varIndexBase, 1);
            const r0 = @as(f32, @floatFromInt(p.radius0.toU16())) + varEval.deltaRawF32(p.varIndexBase, 2);
            const x1 = @as(f32, @floatFromInt(p.x1.toI16())) + varEval.deltaRawF32(p.varIndexBase, 3);
            const y1 = @as(f32, @floatFromInt(p.y1.toI16())) + varEval.deltaRawF32(p.varIndexBase, 4);
            const r1 = @as(f32, @floatFromInt(p.radius1.toU16())) + varEval.deltaRawF32(p.varIndexBase, 5);
            try painter.fill(allocator, ColorBrush.radialGradient(PointF32.new(x0, y0), r0, PointF32.new(x1, y1), r1, line.extend, r[0], r[1]));
        },
        PaintFormat.SweepGradient => {
            const p = try paintNode.asSweepGradient();
            const line = try p.colorLine();
            const r = try collectStaticStops(allocator, line, cpalOpt, paletteIdx, foreground, painter);
            try painter.fill(allocator, ColorBrush.sweepGradient(
                PointF32.new(@floatFromInt(p.centerX.toI16()), @floatFromInt(p.centerY.toI16())),
                p.startAngleDegrees(), p.endAngleDegrees(), line.extend, r[0], r[1],
            ));
        },
        PaintFormat.VarSweepGradient => {
            const p = try paintNode.asVarSweepGradient();
            const line = try p.colorLine();
            const r = try collectVarStops(allocator, line, cpalOpt, paletteIdx, foreground, varEval, painter);
            const cx = @as(f32, @floatFromInt(p.centerX.toI16())) + varEval.deltaRawF32(p.varIndexBase, 0);
            const cy = @as(f32, @floatFromInt(p.centerY.toI16())) + varEval.deltaRawF32(p.varIndexBase, 1);
            const startDeg = p.startAngleDegrees() + varEval.deltaF2Dot14(p.varIndexBase, 2) * 180.0;
            const endDeg = p.endAngleDegrees() + varEval.deltaF2Dot14(p.varIndexBase, 3) * 180.0;
            try painter.fill(allocator, ColorBrush.sweepGradient(PointF32.new(cx, cy), startDeg, endDeg, line.extend, r[0], r[1]));
        },
        PaintFormat.Glyph => {
            const p = try paintNode.asGlyph();
            try painter.pushClipGlyph(allocator, p.glyphId.toGlyphId());
            const child = try p.paint();
            try traversePaintNode(allocator, colrT, cpalOpt, paletteIdx, foreground, varEval, detector, child, painter);
            try painter.popClip(allocator);
        },
        PaintFormat.ColrGlyph => {
            const p = try paintNode.asColrGlyph();
            const targetOpt = try colrT.v1Paint(p.glyphId);
            if (target := targetOpt) {
                try traversePaintNode(allocator, colrT, cpalOpt, paletteIdx, foreground, varEval, detector, target, painter);
            }
        },
        PaintFormat.Transform => {
            const p = try paintNode.asTransform();
            const aff = try p.transform();
            try painter.pushTransform(allocator, MatrixF32.fromElements(aff.toF32Array()));
            try traversePaintNode(allocator, colrT, cpalOpt, paletteIdx, foreground, varEval, detector, try p.paint(), painter);
            try painter.popTransform(allocator);
        },
        PaintFormat.VarTransform => {
            const p = try paintNode.asVarTransform();
            const aff = try p.transform();
            const mat = MatrixF32 {
                xx: aff.xx.toF32() + varEval.deltaFixed(aff.varIndexBase, 0),
                yx: aff.yx.toF32() + varEval.deltaFixed(aff.varIndexBase, 1),
                xy: aff.xy.toF32() + varEval.deltaFixed(aff.varIndexBase, 2),
                yy: aff.yy.toF32() + varEval.deltaFixed(aff.varIndexBase, 3),
                dx: aff.dx.toF32() + varEval.deltaFixed(aff.varIndexBase, 4),
                dy: aff.dy.toF32() + varEval.deltaFixed(aff.varIndexBase, 5),
            };
            try painter.pushTransform(allocator, mat);
            try traversePaintNode(allocator, colrT, cpalOpt, paletteIdx, foreground, varEval, detector, try p.paint(), painter);
            try painter.popTransform(allocator);
        },
        PaintFormat.Translate => {
            const p = try paintNode.asTranslate();
            try painter.pushTransform(allocator, matrixTranslate(@floatFromInt(p.dx.toI16()), @floatFromInt(p.dy.toI16())));
            try traversePaintNode(allocator, colrT, cpalOpt, paletteIdx, foreground, varEval, detector, try p.paint(), painter);
            try painter.popTransform(allocator);
        },
        PaintFormat.VarTranslate => {
            const p = try paintNode.asVarTranslate();
            const dx = @as(f32, @floatFromInt(p.dx.toI16())) + varEval.deltaRawF32(p.varIndexBase, 0);
            const dy = @as(f32, @floatFromInt(p.dy.toI16())) + varEval.deltaRawF32(p.varIndexBase, 1);
            try painter.pushTransform(allocator, matrixTranslate(dx, dy));
            try traversePaintNode(allocator, colrT, cpalOpt, paletteIdx, foreground, varEval, detector, try p.paint(), painter);
            try painter.popTransform(allocator);
        },
        PaintFormat.Scale => {
            const p = try paintNode.asScale();
            try painter.pushTransform(allocator, matrixScale(p.scaleX.toF32(), p.scaleY.toF32()));
            try traversePaintNode(allocator, colrT, cpalOpt, paletteIdx, foreground, varEval, detector, try p.paint(), painter);
            try painter.popTransform(allocator);
        },
        PaintFormat.VarScale => {
            const p = try paintNode.asVarScale();
            const sx = p.scaleX.toF32() + varEval.deltaF2Dot14(p.varIndexBase, 0);
            const sy = p.scaleY.toF32() + varEval.deltaF2Dot14(p.varIndexBase, 1);
            try painter.pushTransform(allocator, matrixScale(sx, sy));
            try traversePaintNode(allocator, colrT, cpalOpt, paletteIdx, foreground, varEval, detector, try p.paint(), painter);
            try painter.popTransform(allocator);
        },
        PaintFormat.ScaleAroundCenter => {
            const p = try paintNode.asScaleAroundCenter();
            const mat = matrixScaleAroundCenter(p.scaleX.toF32(), p.scaleY.toF32(), @floatFromInt(p.centerX.toI16()), @floatFromInt(p.centerY.toI16()));
            try painter.pushTransform(allocator, mat);
            try traversePaintNode(allocator, colrT, cpalOpt, paletteIdx, foreground, varEval, detector, try p.paint(), painter);
            try painter.popTransform(allocator);
        },
        PaintFormat.VarScaleAroundCenter => {
            const p = try paintNode.asVarScaleAroundCenter();
            const sx = p.scaleX.toF32() + varEval.deltaF2Dot14(p.varIndexBase, 0);
            const sy = p.scaleY.toF32() + varEval.deltaF2Dot14(p.varIndexBase, 1);
            const cx = @as(f32, @floatFromInt(p.centerX.toI16())) + varEval.deltaRawF32(p.varIndexBase, 2);
            const cy = @as(f32, @floatFromInt(p.centerY.toI16())) + varEval.deltaRawF32(p.varIndexBase, 3);
            try painter.pushTransform(allocator, matrixScaleAroundCenter(sx, sy, cx, cy));
            try traversePaintNode(allocator, colrT, cpalOpt, paletteIdx, foreground, varEval, detector, try p.paint(), painter);
            try painter.popTransform(allocator);
        },
        PaintFormat.ScaleUniform => {
            const p = try paintNode.asScaleUniform();
            const s = p.scale.toF32();
            try painter.pushTransform(allocator, matrixScale(s, s));
            try traversePaintNode(allocator, colrT, cpalOpt, paletteIdx, foreground, varEval, detector, try p.paint(), painter);
            try painter.popTransform(allocator);
        },
        PaintFormat.VarScaleUniform => {
            const p = try paintNode.asVarScaleUniform();
            const s = p.scale.toF32() + varEval.deltaF2Dot14(p.varIndexBase, 0);
            try painter.pushTransform(allocator, matrixScale(s, s));
            try traversePaintNode(allocator, colrT, cpalOpt, paletteIdx, foreground, varEval, detector, try p.paint(), painter);
            try painter.popTransform(allocator);
        },
        PaintFormat.ScaleUniformAroundCenter => {
            const p = try paintNode.asScaleUniformAroundCenter();
            const s = p.scale.toF32();
            const mat = matrixScaleAroundCenter(s, s, @floatFromInt(p.centerX.toI16()), @floatFromInt(p.centerY.toI16()));
            try painter.pushTransform(allocator, mat);
            try traversePaintNode(allocator, colrT, cpalOpt, paletteIdx, foreground, varEval, detector, try p.paint(), painter);
            try painter.popTransform(allocator);
        },
        PaintFormat.VarScaleUniformAroundCenter => {
            const p = try paintNode.asVarScaleUniformAroundCenter();
            const s = p.scale.toF32() + varEval.deltaF2Dot14(p.varIndexBase, 0);
            const cx = @as(f32, @floatFromInt(p.centerX.toI16())) + varEval.deltaRawF32(p.varIndexBase, 1);
            const cy = @as(f32, @floatFromInt(p.centerY.toI16())) + varEval.deltaRawF32(p.varIndexBase, 2);
            try painter.pushTransform(allocator, matrixScaleAroundCenter(s, s, cx, cy));
            try traversePaintNode(allocator, colrT, cpalOpt, paletteIdx, foreground, varEval, detector, try p.paint(), painter);
            try painter.popTransform(allocator);
        },
        PaintFormat.Rotate => {
            const p = try paintNode.asRotate();
            try painter.pushTransform(allocator, matrixRotateDegrees(p.angleDegrees()));
            try traversePaintNode(allocator, colrT, cpalOpt, paletteIdx, foreground, varEval, detector, try p.paint(), painter);
            try painter.popTransform(allocator);
        },
        PaintFormat.VarRotate => {
            const p = try paintNode.asVarRotate();
            const deg = p.angleDegrees() + varEval.deltaF2Dot14(p.varIndexBase, 0) * 180.0;
            try painter.pushTransform(allocator, matrixRotateDegrees(deg));
            try traversePaintNode(allocator, colrT, cpalOpt, paletteIdx, foreground, varEval, detector, try p.paint(), painter);
            try painter.popTransform(allocator);
        },
        PaintFormat.RotateAroundCenter => {
            const p = try paintNode.asRotateAroundCenter();
            const mat = matrixRotateAroundCenter(p.angleDegrees(), @floatFromInt(p.centerX.toI16()), @floatFromInt(p.centerY.toI16()));
            try painter.pushTransform(allocator, mat);
            try traversePaintNode(allocator, colrT, cpalOpt, paletteIdx, foreground, varEval, detector, try p.paint(), painter);
            try painter.popTransform(allocator);
        },
        PaintFormat.VarRotateAroundCenter => {
            const p = try paintNode.asVarRotateAroundCenter();
            const deg = p.angleDegrees() + varEval.deltaF2Dot14(p.varIndexBase, 0) * 180.0;
            const cx = @as(f32, @floatFromInt(p.centerX.toI16())) + varEval.deltaRawF32(p.varIndexBase, 1);
            const cy = @as(f32, @floatFromInt(p.centerY.toI16())) + varEval.deltaRawF32(p.varIndexBase, 2);
            try painter.pushTransform(allocator, matrixRotateAroundCenter(deg, cx, cy));
            try traversePaintNode(allocator, colrT, cpalOpt, paletteIdx, foreground, varEval, detector, try p.paint(), painter);
            try painter.popTransform(allocator);
        },
        PaintFormat.Skew => {
            const p = try paintNode.asSkew();
            try painter.pushTransform(allocator, matrixSkewDegrees(p.xSkewDegrees(), p.ySkewDegrees()));
            try traversePaintNode(allocator, colrT, cpalOpt, paletteIdx, foreground, varEval, detector, try p.paint(), painter);
            try painter.popTransform(allocator);
        },
        PaintFormat.VarSkew => {
            const p = try paintNode.asVarSkew();
            const sx = p.xSkewDegrees() + varEval.deltaF2Dot14(p.varIndexBase, 0) * 180.0;
            const sy = p.ySkewDegrees() + varEval.deltaF2Dot14(p.varIndexBase, 1) * 180.0;
            try painter.pushTransform(allocator, matrixSkewDegrees(sx, sy));
            try traversePaintNode(allocator, colrT, cpalOpt, paletteIdx, foreground, varEval, detector, try p.paint(), painter);
            try painter.popTransform(allocator);
        },
        PaintFormat.SkewAroundCenter => {
            const p = try paintNode.asSkewAroundCenter();
            const mat = matrixSkewAroundCenter(p.xSkewDegrees(), p.ySkewDegrees(), @floatFromInt(p.centerX.toI16()), @floatFromInt(p.centerY.toI16()));
            try painter.pushTransform(allocator, mat);
            try traversePaintNode(allocator, colrT, cpalOpt, paletteIdx, foreground, varEval, detector, try p.paint(), painter);
            try painter.popTransform(allocator);
        },
        PaintFormat.VarSkewAroundCenter => {
            const p = try paintNode.asVarSkewAroundCenter();
            const sx = p.xSkewDegrees() + varEval.deltaF2Dot14(p.varIndexBase, 0) * 180.0;
            const sy = p.ySkewDegrees() + varEval.deltaF2Dot14(p.varIndexBase, 1) * 180.0;
            const cx = @as(f32, @floatFromInt(p.centerX.toI16())) + varEval.deltaRawF32(p.varIndexBase, 2);
            const cy = @as(f32, @floatFromInt(p.centerY.toI16())) + varEval.deltaRawF32(p.varIndexBase, 3);
            try painter.pushTransform(allocator, matrixSkewAroundCenter(sx, sy, cx, cy));
            try traversePaintNode(allocator, colrT, cpalOpt, paletteIdx, foreground, varEval, detector, try p.paint(), painter);
            try painter.popTransform(allocator);
        },
        PaintFormat.Composite => {
            const p = try paintNode.asComposite();
            const backdrop = try p.backdropPaint();
            const source = try p.sourcePaint();
            try painter.pushLayer(allocator, CompositeMode.SrcOver);
            try traversePaintNode(allocator, colrT, cpalOpt, paletteIdx, foreground, varEval, detector, backdrop, painter);
            try painter.pushLayer(allocator, p.compositeMode);
            try traversePaintNode(allocator, colrT, cpalOpt, paletteIdx, foreground, varEval, detector, source, painter);
            try painter.popLayer(allocator);
            try painter.popLayer(allocator);
        },
    }
}

/// High-level handle for a single COLRv0 or COLRv1 color glyph.
pub struct ColorGlyph {
    pub colorFormat: ColorGlyphFormat;
    pub gid: GlyphId;
    pub colr: Colr;
    pub cpal: Cpal?;
    pub unitsPerEmVal: u16;
    pub v0Record: BaseGlyphRecord?;

    /// Color glyph format (`ColrV0` or `ColrV1`).
    pub fn format(): ColorGlyphFormat {
        return _.colorFormat;
    }

    /// Base glyph identifier.
    pub fn glyphId(): GlyphId {
        return _.gid;
    }

    /// Evaluate the COLRv1 `ClipBox` for this glyph at `coords` and `scale`,
    /// returning `null` for COLRv0 glyphs or if no `ClipList` entry exists.
    pub fn boundingBox(coords: []const F2Dot14, scale: f32): BoundingBoxF32? {
        if (_.colorFormat != ColorGlyphFormat.ColrV1) return null;
        const gid16 = _.gid.tryToU16() orelse return null;
        const clipOpt = _.colr.v1ClipBox(gid16) catch return null;
        const clip = clipOpt orelse return null;
        const varEval = ColrVarEvaluator.fromColr(_.colr, coords);
        return evalClipBox(clip, varEval, scale);
    }

    /// Evaluate this color glyph's layers or paint graph and emit commands into `painter`.
    pub fn paint(
        allocator: std.mem.Allocator,
        coords: []const F2Dot14,
        paletteIndex: u16,
        foreground: ColorRecord,
        painter: *ColorPainterBuffer,
    ): void! {
        if (_.colorFormat == ColorGlyphFormat.ColrV0) {
            const rec = _.v0Record orelse return ReadError.MalformedData;
            let i: usize = 0;
            const n = @as(usize, rec.numLayers);
            while (i < n) {
                const layer = _.colr.v0GlyphLayer(rec, i) orelse return ReadError.OutOfBounds;
                const col = resolvePaletteColor(_.cpal, paletteIndex, layer.paletteIndex, foreground);
                try painter.pushClipGlyph(allocator, layer.glyphId.toGlyphId());
                try painter.fill(allocator, ColorBrush.solid(layer.paletteIndex, 1.0, col));
                try painter.popClip(allocator);
                i += 1;
            }
            return;
        }

        // COLRv1 traversal
        const gid16 = _.gid.tryToU16() orelse return ReadError.OutOfBounds;
        const rootPaintOpt = try _.colr.v1Paint(gid16);
        const rootPaint = rootPaintOpt orelse return ReadError.MalformedData;

        const varEval = ColrVarEvaluator.fromColr(_.colr, coords);
        let hasRootClip = false;
        const clipOpt = _.colr.v1ClipBox(gid16) catch null;
        if (clip := clipOpt) {
            const box = evalClipBox(clip, varEval, 1.0);
            try painter.pushClipBox(allocator, box);
            hasRootClip = true;
        }

        let detector = CycleDetector.init();
        try traversePaintNode(
            allocator,
            _.colr,
            _.cpal,
            paletteIndex,
            foreground,
            varEval,
            &detector,
            rootPaint,
            painter,
        );

        if (hasRootClip) {
            try painter.popClip(allocator);
        }
    }

    /// Paint this color glyph with an initial scale transform (`ppem / unitsPerEm`).
    pub fn paintScaled(
        allocator: std.mem.Allocator,
        coords: []const F2Dot14,
        ppem: f32,
        paletteIndex: u16,
        foreground: ColorRecord,
        painter: *ColorPainterBuffer,
    ): void! {
        const scale = if (_.unitsPerEmVal > 0 && ppem > 0.0)
            ppem / @as(f32, @floatFromInt(_.unitsPerEmVal))
        else
            1.0;
        if (scale != 1.0) {
            try painter.pushTransform(allocator, matrixScale(scale, scale));
        }
        try _.paint(allocator, coords, paletteIndex, foreground, painter);
        if (scale != 1.0) {
            try painter.popTransform(allocator);
        }
    }
}

/// Collection of COLRv0 and COLRv1 color glyphs with associated `CPAL` palette lookup.
pub struct ColorGlyphCollection {
    pub colr: Colr;
    pub cpal: Cpal?;
    pub unitsPerEmVal: u16;

    pub static fn new(colrT: Colr, cpalOpt: Cpal?, upem: u16): ColorGlyphCollection {
        return ColorGlyphCollection {
            colr: colrT,
            cpal: cpalOpt,
            unitsPerEmVal: upem,
        };
    }

    /// Look up a `ColorGlyph` for `gid`, preferring COLRv1 over COLRv0 when both exist.
    pub fn get(gid: GlyphId): ColorGlyph? {
        if (g1 := _.getWithFormat(gid, ColorGlyphFormat.ColrV1)) {
            return g1;
        }
        return _.getWithFormat(gid, ColorGlyphFormat.ColrV0);
    }

    /// Look up a `ColorGlyph` for `gid` restricted to a specific `ColorGlyphFormat`.
    pub fn getWithFormat(gid: GlyphId, fmt: ColorGlyphFormat): ColorGlyph? {
        const gid16 = gid.tryToU16() orelse return null;
        if (fmt == ColorGlyphFormat.ColrV1) {
            if (!_.colr.isV1()) return null;
            const paintOpt = _.colr.v1Paint(gid16) catch return null;
            if (paintOpt == null) return null;
            return ColorGlyph {
                colorFormat: ColorGlyphFormat.ColrV1,
                gid: gid,
                colr: _.colr,
                cpal: _.cpal,
                unitsPerEmVal: _.unitsPerEmVal,
                v0Record: null,
            };
        }
        const rec = _.colr.findV0BaseGlyph(gid16) orelse return null;
        return ColorGlyph {
            colorFormat: ColorGlyphFormat.ColrV0,
            gid: gid,
            colr: _.colr,
            cpal: _.cpal,
            unitsPerEmVal: _.unitsPerEmVal,
            v0Record: rec,
        };
    }

    /// Returns `true` if `gid` has either a COLRv1 or COLRv0 representation.
    pub fn contains(gid: GlyphId): bool {
        const gid16 = gid.tryToU16() orelse return false;
        return _.colr.containsGlyph(gid16);
    }

    /// Number of COLRv0 base glyph records.
    pub fn v0Count(): usize {
        return @as(usize, _.colr.numBaseGlyphRecords);
    }

    /// Number of COLRv1 base glyph paint records (`0` if COLR v0).
    pub fn v1Count(): usize {
        if (!_.colr.isV1()) return 0;
        const bglOpt = _.colr.baseGlyphList() catch return 0;
        const bgl = bglOpt orelse return 0;
        return bgl.len();
    }

    /// Number of palettes available in `CPAL`, or `0` if `CPAL` is absent.
    pub fn paletteCount(): u16 {
        if (c := _.cpal) return c.paletteCount();
        return 0;
    }
}

// ============================================================================
// PART 3: Bitmap Glyph Model (`sbix`, `CBLC`/`CBDT`, `EBLC`/`EBDT`)
// ============================================================================

/// Pixel or encoded image format of an extracted `BitmapGlyph`.
pub enum BitmapFormat {
    /// PNG-encoded image (color or grayscale).
    Png,
    /// JPEG-encoded image.
    Jpeg,
    /// TIFF-encoded image.
    Tiff,
    /// Uncompressed 8-bit grayscale raster.
    RawGray,
    /// Uncompressed 32-bit BGRA raster.
    RawBgra,
    /// Packed monochrome or multi-bit alpha mask (1/2/4/8 bpp).
    Mask,
}

/// Coordinate origin convention of a bitmap glyph's bearing/placement.
pub enum BitmapOrigin {
    /// Origin at top-left (CBDT / EBDT convention).
    TopLeft,
    /// Origin at bottom-left (sbix convention).
    BottomLeft,
}

/// Underlying OpenType bitmap table pair supplying a `BitmapStrike` / `BitmapStrikes`.
pub enum BitmapSourceKind {
    Sbix,
    Cbdt,
    Ebdt,
}

fn sniffPngDimensions(bytes: []const u8): [2]u32 {
    // PNG signature (8 bytes) + IHDR length (4) + "IHDR" (4) + width (4 BE) + height (4 BE) = 24 bytes
    if (bytes.len < 24) return [0, 0];
    if (bytes[0] != 0x89 || bytes[1] != 0x50 || bytes[2] != 0x4E || bytes[3] != 0x47) {
        return [0, 0];
    }
    if (bytes[12] != 'I' || bytes[13] != 'H' || bytes[14] != 'D' || bytes[15] != 'R') {
        return [0, 0];
    }
    const w: u32 = (@as(u32, bytes[16]) << 24) |
        (@as(u32, bytes[17]) << 16) |
        (@as(u32, bytes[18]) << 8) |
        @as(u32, bytes[19]);
    const h: u32 = (@as(u32, bytes[20]) << 24) |
        (@as(u32, bytes[21]) << 16) |
        (@as(u32, bytes[22]) << 8) |
        @as(u32, bytes[23]);
    return [w, h];
}

fn bitmapFormatFromSbixGraphic(gt: GraphicType): BitmapFormat {
    return switch (gt) {
        GraphicType.Png => BitmapFormat.Png,
        GraphicType.Jpg => BitmapFormat.Jpeg,
        GraphicType.Tiff => BitmapFormat.Tiff,
        GraphicType.Mask => BitmapFormat.Mask,
        GraphicType.Pdf, GraphicType.Dupe, GraphicType.Flip, GraphicType.Unknown => BitmapFormat.RawBgra,
    };
}

fn bitmapFormatFromContentKind(kind: BitmapContentKind, bitDepth: u8): BitmapFormat {
    if (kind == BitmapContentKind.Png) return BitmapFormat.Png;
    if (kind == BitmapContentKind.ByteAlignedMask || kind == BitmapContentKind.BitAlignedMask) {
        if (bitDepth == 32) return BitmapFormat.RawBgra;
        if (bitDepth == 8) return BitmapFormat.RawGray;
        return BitmapFormat.Mask;
    }
    return BitmapFormat.Mask;
}

/// Extracted bitmap glyph image and placement metrics from `sbix`, `CBDT`, or `EBDT`.
pub struct BitmapGlyph {
    pub gid: GlyphId;
    pub bitmapFormat: BitmapFormat;
    pub origin: BitmapOrigin;
    pub sourceKind: BitmapSourceKind;
    pub ppemX: f32;
    pub ppemY: f32;
    pub width: u32;
    pub height: u32;
    pub bearingX: f32;
    pub bearingY: f32;
    pub advance: f32;
    pub bitDepth: u8;
    pub innerBearingX: f32;
    pub innerBearingY: f32;
    pub data: []const u8;

    /// Construct a `BitmapGlyph` from a resolved `SbixGlyph`.
    pub static fn fromSbixGlyph(gidArg: GlyphId, ppem: u16, sg: SbixGlyph): BitmapGlyph {
        const fmt = bitmapFormatFromSbixGraphic(sg.graphicType);
        const raw = sg.payloadBytes();
        const dims = if (fmt == BitmapFormat.Png) sniffPngDimensions(raw) else [0, 0];
        const ppemF: f32 = @floatFromInt(ppem);
        return BitmapGlyph {
            gid: gidArg,
            bitmapFormat: fmt,
            origin: BitmapOrigin.BottomLeft,
            sourceKind: BitmapSourceKind.Sbix,
            ppemX: ppemF,
            ppemY: ppemF,
            width: dims[0],
            height: dims[1],
            bearingX: @floatFromInt(sg.originOffsetX),
            bearingY: @floatFromInt(sg.originOffsetY),
            advance: 0.0,
            bitDepth: 32,
            innerBearingX: 0.0,
            innerBearingY: 0.0,
            data: raw,
        };
    }

    /// Construct a `BitmapGlyph` from a decoded `CBDT` / `EBDT` `BitmapData` record.
    pub static fn fromBitmapData(
        gidArg: GlyphId,
        source: BitmapSourceKind,
        ppemXVal: u8,
        ppemYVal: u8,
        bitDepthVal: u8,
        bd: BitmapData,
    ): BitmapGlyph {
        const fmt = bitmapFormatFromContentKind(bd.contentKind, bitDepthVal);
        const raw = bd.bytes();
        let w: u32 = @as(u32, bd.width());
        let h: u32 = @as(u32, bd.height());
        if ((w == 0 || h == 0) && fmt == BitmapFormat.Png) {
            const dims = sniffPngDimensions(raw);
            if (w == 0) w = dims[0];
            if (h == 0) h = dims[1];
        }
        const bx: f32 = if (bd.hasBigMetrics)
            @floatFromInt(bd.bigMetrics.horiBearingX)
        else
            @floatFromInt(bd.smallMetrics.bearingX);
        const by: f32 = if (bd.hasBigMetrics)
            @floatFromInt(bd.bigMetrics.horiBearingY)
        else
            @floatFromInt(bd.smallMetrics.bearingY);
        const adv: f32 = if (bd.hasBigMetrics)
            @floatFromInt(bd.bigMetrics.horiAdvance)
        else
            @floatFromInt(bd.smallMetrics.advance);

        return BitmapGlyph {
            gid: gidArg,
            bitmapFormat: fmt,
            origin: BitmapOrigin.TopLeft,
            sourceKind: source,
            ppemX: @floatFromInt(ppemXVal),
            ppemY: @floatFromInt(ppemYVal),
            width: w,
            height: h,
            bearingX: bx,
            bearingY: by,
            advance: adv,
            bitDepth: bitDepthVal,
            innerBearingX: bx,
            innerBearingY: by,
            data: raw,
        };
    }

    /// Format of the pixel / image payload.
    pub fn format(): BitmapFormat {
        return _.bitmapFormat;
    }

    /// Glyph identifier.
    pub fn glyphId(): GlyphId {
        return _.gid;
    }

    /// Raw image or raster payload bytes.
    pub fn bytes(): []const u8 {
        return _.data;
    }

    /// Returns `true` if the payload is empty.
    pub fn isEmpty(): bool {
        return _.data.len == 0;
    }

    /// Returns `true` if this bitmap carries color channels (PNG/JPEG/TIFF/BGRA).
    pub fn isColor(): bool {
        return switch (_.bitmapFormat) {
            BitmapFormat.Png, BitmapFormat.Jpeg, BitmapFormat.Tiff, BitmapFormat.RawBgra => true,
            BitmapFormat.RawGray, BitmapFormat.Mask => false,
        };
    }

    /// Returns `true` if this bitmap is an encoded image container (PNG, JPEG, or TIFF).
    pub fn isEncodedImage(): bool {
        return switch (_.bitmapFormat) {
            BitmapFormat.Png, BitmapFormat.Jpeg, BitmapFormat.Tiff => true,
            BitmapFormat.RawGray, BitmapFormat.RawBgra, BitmapFormat.Mask => false,
        };
    }

    /// Returns `true` if `data` starts with the 8-byte PNG signature.
    pub fn hasPngHeader(): bool {
        if (_.data.len < 8) return false;
        return _.data[0] == 0x89 && _.data[1] == 0x50 && _.data[2] == 0x4E && _.data[3] == 0x47 &&
            _.data[4] == 0x0D && _.data[5] == 0x0A && _.data[6] == 0x1A && _.data[7] == 0x0A;
    }

    /// Returns `true` if `data` starts with the 2-byte JPEG SOI marker.
    pub fn hasJpegHeader(): bool {
        if (_.data.len < 2) return false;
        return _.data[0] == 0xFF && _.data[1] == 0xD8;
    }
}

/// A single PPEM bitmap strike within `sbix`, `CBLC`/`CBDT`, or `EBLC`/`EBDT`.
pub struct BitmapStrike {
    pub sourceKind: BitmapSourceKind;
    pub strikeIndex: usize;
    pub ppemX: f32;
    pub ppemY: f32;
    pub bitDepth: u8;
    pub sbixStrike: SbixStrike?;
    pub cblc: Cblc?;
    pub cbdt: Cbdt?;
    pub eblc: Eblc?;
    pub ebdt: Ebdt?;

    /// Nominal vertical PPEM size of this strike.
    pub fn ppem(): f32 {
        return _.ppemY;
    }

    /// Source table kind (`Sbix`, `Cbdt`, or `Ebdt`).
    pub fn source(): BitmapSourceKind {
        return _.sourceKind;
    }

    /// Extract the `BitmapGlyph` for `gid` from this strike, or `null` if absent.
    pub fn get(gid: GlyphId): BitmapGlyph?! {
        const gid16 = gid.tryToU16() orelse return null;
        switch (_.sourceKind) {
            BitmapSourceKind.Sbix => {
                const st = _.sbixStrike orelse return null;
                const sgOpt = try st.glyphData(gid16);
                const sg = sgOpt orelse return null;
                return BitmapGlyph.fromSbixGlyph(gid, st.ppem, sg);
            },
            BitmapSourceKind.Cbdt => {
                const locT = _.cblc orelse return null;
                const datT = _.cbdt orelse return null;
                const locOpt = try locT.location(_.strikeIndex, gid16);
                const loc = locOpt orelse return null;
                const bd = try datT.dataForLocation(loc);
                const bs = locT.bitmapSize(_.strikeIndex) orelse return ReadError.OutOfBounds;
                return BitmapGlyph.fromBitmapData(
                    gid,
                    BitmapSourceKind.Cbdt,
                    bs.ppemX,
                    bs.ppemY,
                    bs.bitDepth,
                    bd,
                );
            },
            BitmapSourceKind.Ebdt => {
                const locT = _.eblc orelse return null;
                const datT = _.ebdt orelse return null;
                const locOpt = try locT.location(_.strikeIndex, gid16);
                const loc = locOpt orelse return null;
                const bd = try datT.dataForLocation(loc);
                const bs = locT.bitmapSize(_.strikeIndex) orelse return ReadError.OutOfBounds;
                return BitmapGlyph.fromBitmapData(
                    gid,
                    BitmapSourceKind.Ebdt,
                    bs.ppemX,
                    bs.ppemY,
                    bs.bitDepth,
                    bd,
                );
            },
        }
    }
}

/// Unified collection of bitmap strikes across `sbix`, `CBLC`/`CBDT`, and `EBLC`/`EBDT`.
pub struct BitmapStrikes {
    pub sourceKind: BitmapSourceKind;
    pub sbixTable: Sbix?;
    pub cblcTable: Cblc?;
    pub cbdtTable: Cbdt?;
    pub eblcTable: Eblc?;
    pub ebdtTable: Ebdt?;

    /// Create a `BitmapStrikes` facade backed by an `sbix` table.
    pub static fn fromSbix(sbixT: Sbix): BitmapStrikes {
        return BitmapStrikes {
            sourceKind: BitmapSourceKind.Sbix, sbixTable: sbixT,
            cblcTable: null, cbdtTable: null, eblcTable: null, ebdtTable: null,
        };
    }

    /// Create a `BitmapStrikes` facade backed by `CBLC` + `CBDT` tables.
    pub static fn fromCblcCbdt(cblcT: Cblc, cbdtT: Cbdt): BitmapStrikes {
        return BitmapStrikes {
            sourceKind: BitmapSourceKind.Cbdt, sbixTable: null,
            cblcTable: cblcT, cbdtTable: cbdtT, eblcTable: null, ebdtTable: null,
        };
    }

    /// Create a `BitmapStrikes` facade backed by `EBLC` + `EBDT` tables.
    pub static fn fromEblcEbdt(eblcT: Eblc, ebdtT: Ebdt): BitmapStrikes {
        return BitmapStrikes {
            sourceKind: BitmapSourceKind.Ebdt, sbixTable: null,
            cblcTable: null, cbdtTable: null, eblcTable: eblcT, ebdtTable: ebdtT,
        };
    }

    /// Underlying bitmap table source kind.
    pub fn format(): BitmapSourceKind {
        return _.sourceKind;
    }

    /// Number of available PPEM strikes.
    pub fn len(): usize {
        return switch (_.sourceKind) {
            BitmapSourceKind.Sbix => if (t := _.sbixTable) t.strikeCount() else 0,
            BitmapSourceKind.Cbdt => if (t := _.cblcTable) t.sizeCount() else 0,
            BitmapSourceKind.Ebdt => if (t := _.eblcTable) t.sizeCount() else 0,
        };
    }

    /// Returns `true` if there are zero strikes.
    pub fn isEmpty(): bool {
        return _.len() == 0;
    }

    /// Retrieve the `BitmapStrike` at `index`, or `null` if out of range.
    pub fn get(index: usize): BitmapStrike?! {
        if (index >= _.len()) return null;
        switch (_.sourceKind) {
            BitmapSourceKind.Sbix => {
                const t = _.sbixTable orelse return null;
                const st = try t.strike(index);
                const ppemF: f32 = @floatFromInt(st.ppem);
                return BitmapStrike {
                    sourceKind: BitmapSourceKind.Sbix, strikeIndex: index, ppemX: ppemF, ppemY: ppemF,
                    bitDepth: 32, sbixStrike: st, cblc: null, cbdt: null, eblc: null, ebdt: null,
                };
            },
            BitmapSourceKind.Cbdt => {
                const locT = _.cblcTable orelse return null;
                const datT = _.cbdtTable orelse return null;
                const bs = locT.bitmapSize(index) orelse return null;
                return BitmapStrike {
                    sourceKind: BitmapSourceKind.Cbdt, strikeIndex: index,
                    ppemX: @floatFromInt(bs.ppemX), ppemY: @floatFromInt(bs.ppemY), bitDepth: bs.bitDepth,
                    sbixStrike: null, cblc: locT, cbdt: datT, eblc: null, ebdt: null,
                };
            },
            BitmapSourceKind.Ebdt => {
                const locT = _.eblcTable orelse return null;
                const datT = _.ebdtTable orelse return null;
                const bs = locT.bitmapSize(index) orelse return null;
                return BitmapStrike {
                    sourceKind: BitmapSourceKind.Ebdt, strikeIndex: index,
                    ppemX: @floatFromInt(bs.ppemX), ppemY: @floatFromInt(bs.ppemY), bitDepth: bs.bitDepth,
                    sbixStrike: null, cblc: null, cbdt: null, eblc: locT, ebdt: datT,
                };
            },
        }
    }

    /// Select the best-matching strike for `targetPpem` (smallest strike with `ppem >= targetPpem`,
    /// or the largest available strike if all strikes are smaller).
    pub fn bestStrikeForPpem(targetPpem: f32): BitmapStrike?! {
        const count = _.len();
        if (count == 0) return null;

        let bestAboveIdx: usize? = null;
        let bestAbovePpem: f32 = 1e30;
        let largestIdx: usize = 0;
        let largestPpem: f32 = -1.0;

        let i: usize = 0;
        while (i < count) {
            const stOpt = try _.get(i);
            if (st := stOpt) {
                const p = st.ppem();
                if (p >= targetPpem && p < bestAbovePpem) {
                    bestAbovePpem = p;
                    bestAboveIdx = i;
                }
                if (p >= largestPpem) {
                    largestPpem = p;
                    largestIdx = i;
                }
            }
            i += 1;
        }

        const chosen = bestAboveIdx orelse largestIdx;
        return _.get(chosen);
    }

    /// Convenience helper: select the best strike for `targetPpem` and extract `gid`.
    pub fn glyphForSize(gid: GlyphId, targetPpem: f32): BitmapGlyph?! {
        const stOpt = try _.bestStrikeForPpem(targetPpem);
        const st = stOpt orelse return null;
        return st.get(gid);
    }
}
