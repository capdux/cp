// Source: crates.io/epaint@0.38.0 (https://github.com/emilk/egui/tree/main/crates/epaint, MIT OR Apache-2.0) | Upstream LOC: 16777 -> CP LOC: 14367 (85.6%)
// Minimal 2D graphics library for turning 2D shapes and text into textured triangles (pure-CP port of epaint@0.38.0).

const std = @import("std");

// Re-export core math & color foundations from workspace packages
pub import {
    Align,
    Align2,
    Pos2,
    pos2,
    Rangef,
    Rect,
    Rot2,
    TSTransform,
    Vec2,
    vec2,
} from "../../emath/src/index.cp";
pub import { Color32, Hsva, Rgba } from "../../ecolor/src/index.cp";

// Core geometry & style primitives
pub import { Brush } from "./brush.cp";
pub import { ColorMode, ColorUvFn } from "./color.cp";
pub import { CornerRadius, f32ToU8Clamped, f32ToU8Trunc } from "./corner_radius.cp";
pub import { CornerRadiusF32 } from "./corner_radius_f32.cp";
pub import { Direction } from "./direction.cp";
pub import {
    ColorImage,
    FontColorTransferFunction,
    FontImage,
    ImageData,
    ImageDelta,
    TextOptions,
    TextureFilter,
    TextureOptions,
    TextureWrapMode,
} from "./image.cp";
pub import { Margin, f32ToI8Clamped, rectAddMargin, rectSubMargin } from "./margin.cp";
pub import { MarginF32, rectAddMarginF32, rectSubMarginF32 } from "./margin_f32.cp";
pub import { Mesh, Mesh16, TextureId, Vertex, WHITE_UV } from "./mesh.cp";
pub import {
    DEADLOCK_DURATION_SECS,
    Mutex,
    MutexGuard,
    RwLock,
    RwLockReadGuard,
    RwLockWriteGuard,
} from "./mutex.cp";
pub import { RoundedRect, RoundedRectParts } from "./rounded_rect.cp";
pub import { Shadow } from "./shadow.cp";
pub import { AdjustColorFn, adjustColors, multiplyOpacity } from "./shape_transform.cp";
pub import { AllocInfo, ElementSize, PaintStats } from "./stats.cp";
pub import {
    PathStroke,
    Stroke,
    StrokeKind,
    isNearestIntegerOdd,
    roundCoordToPixelCenter,
} from "./stroke.cp";
pub import { AtlasAllocation, PreparedDisc, TextureAtlas } from "./texture_atlas.cp";
pub import { TextureHandle } from "./texture_handle.cp";
pub import {
    TextureDeltaEntry,
    TextureManager,
    TextureMeta,
    TextureRecord,
    TexturesDelta,
} from "./textures.cp";
pub import { hashBytes, hashCombine, hashF32, hashU64 } from "./util.cp";
pub import { ViewportInPixels } from "./viewport.cp";

// Tessellator pipeline
pub import {
    CIRCLE_8,
    CIRCLE_16,
    CIRCLE_32,
    CIRCLE_64,
    Path,
    PathPoint,
    PathType,
    TessellationOptions,
    addCircleQuadrant,
    cwSignedArea,
    ensureClockwise,
    roundedRectanglePath,
} from "./tessellator_core.cp";
pub import {
    UvFromPosFn,
    fillClosedPath,
    fillClosedPathWithUv,
    linearUvFromPos,
    strokeAndFillPath,
    strokePath,
    triangulateConvexPath,
} from "./tessellator_path.cp";
pub import { Tessellator } from "./tessellator_shapes.cp";
pub import {
    BandRun,
    BandStrokeProfile,
    bandBottomNormal,
    bandThickness,
    bandTopNormal,
    computeBandStrokeProfile,
    lerpBandPoint,
    miterNormalClamped,
    splitBandRuns,
    tessellateBandFull,
    tessellateBandRun,
} from "./tessellator_band.cp";
pub import {
    BlurShadowOptions,
    MeshReport,
    blurFalloffAlpha,
    clipMeshToRect,
    clipTriangleToRect,
    inspectMesh,
    tessellateBlurredRoundedRect,
    tessellateShadow,
} from "./tessellator_blur.cp";
pub import {
    ArrowOptions,
    DashSegment,
    LineCap,
    LineJoin,
    StyledStrokeOptions,
    arcPath,
    dashPolylinePattern,
    dashedLineSegments,
    dashedLineShapes,
    dottedLineShapes,
    pieSectorPath,
    regularPolygonPath,
    starPolygonPath,
    tessellateArrow,
    tessellateStyledPolyline,
} from "./tessellator_dashed.cp";
pub import {
    AtlasStats,
    ImageHistogram,
    blendPremultipliedOver,
    blitColorImage,
    blitColorImageAlpha,
    blitFontImage,
    colorImageFromRgb,
    colorImageFromRgbaPremultiplied,
    colorImageToGrayscale,
    computeAtlasStats,
    computeColorImageHistogram,
    cropColorImage,
    drawColorImageFilledCircle,
    drawColorImageLine,
    fillColorImageRect,
    flipColorImageHorizontal,
    flipColorImageVertical,
    fontImageToColorImage,
    resizeColorImageBilinear,
    resizeColorImageNearest,
    rotateColorImage90Ccw,
    rotateColorImage90Cw,
    sampleColorClamped,
} from "./image_ops.cp";

// Shapes
pub import { BandPoint, BandShape } from "./shapes/band_shape.cp";
pub import { CubicBezierShape, QuadraticBezierShape } from "./shapes/bezier_shape.cp";
pub import {
    ArcLengthLut,
    ClosestBezierPoint,
    CubicSplit,
    InflectionRoots,
    QuadraticSplit,
    buildCubicArcLut,
    buildQuadraticArcLut,
    closestPointOnCubic,
    closestPointOnQuadratic,
    cubicCurvature,
    cubicDerivative,
    cubicFlatnessSq,
    cubicInflectionPoints,
    cubicNormal,
    cubicSecondDerivative,
    cubicTangent,
    cubicToQuadratics,
    elevateQuadraticToCubic,
    evalCubic,
    evalQuadratic,
    flattenCubicAdaptive,
    flattenQuadraticAdaptive,
    lerpPos2,
    quadraticCurvature,
    quadraticDerivative,
    quadraticFlatnessSq,
    quadraticSecondDerivative,
    splitCubicAt,
    splitQuadraticAt,
    subCurveCubic,
    subCurveQuadratic,
    tightCubicBounds,
    tightQuadraticBounds,
} from "./shapes/bezier_math.cp";
pub import { CircleShape } from "./shapes/circle_shape.cp";
pub import { EllipseShape } from "./shapes/ellipse_shape.cp";
pub import { PaintCallback, PaintCallbackFn, PaintCallbackInfo } from "./shapes/paint_callback.cp";
pub import { PathShape } from "./shapes/path_shape.cp";
pub import { RectShape } from "./shapes/rect_shape.cp";
pub import {
    ClippedPrimitive,
    ClippedShape,
    LineSegmentShape,
    Primitive,
    Shape,
} from "./shapes/shape.cp";
pub import { TextShape } from "./shapes/text_shape.cp";

// Text subsystem
pub import { CCursor, LayoutCursor } from "./text/cursor.cp";
pub import { FaceStore, FontFaceKey } from "./text/face_store.cp";
pub import { Family, FamilyKey } from "./text/family.cp";
pub import { FontData, FontVariationAxis } from "./text/font_data.cp";
pub import {
    FamilyFontList,
    FontDefinitions,
    FontInsert,
    FontPriority,
    InsertFontFamily,
    NamedFontData,
} from "./text/font_definitions.cp";
pub import { FontFace, GlyphIdResolution, GlyphInfo, ShapedGlyph } from "./text/font_face.cp";
pub import { FontFamily, FontId } from "./text/font_id.cp";
pub import { DiscoverFontFn, FontProvider, FontProviders } from "./text/font_provider.cp";
pub import {
    FontTweak,
    HintingTarget,
    SmoothHinting,
    Tag,
    VariationCoords,
    VariationSetting,
} from "./text/font_tweak.cp";
pub import { Fonts, FontsView } from "./text/fonts.cp";
pub import { FontsImpl } from "./text/fonts_impl.cp";
pub import {
    CursorMoveResult,
    Galley,
    Glyph,
    PlacedRow,
    Row,
    RowVisuals,
    VertexRange,
} from "./text/galley.cp";
pub import { GalleyCache, MissingGlyphPolicy, ViewportKey } from "./text/galley_cache.cp";
pub import {
    BinnedPos,
    GlyphAllocation,
    GlyphAtlas,
    MAX_GLYPH_SIZE,
    OutlineGlyph,
    RasterGlyphAllocation,
    SubpixelBin,
    UvRect,
    binSubpixelPos,
} from "./text/glyph_atlas.cp";
pub import {
    GlyphBitmap,
    GlyphRasterizer,
    GlyphRasterizerRequest,
    RasterizeFn,
    RasterizedGlyph,
    hasEmojiPresentation,
} from "./text/glyph_rasterizer.cp";
pub import { ByteIndex, ByteRange, CharIndex, CharRange } from "./text/index.cp";
pub import {
    LayoutJob,
    LayoutSection,
    TextFormat,
    TextWrapMode,
    TextWrapping,
} from "./text/layout_job.cp";
pub import { LocationHash, StyledMetrics } from "./text/styled_metrics.cp";
pub import { layout } from "./text/text_layout.cp";
pub import {
    BreakKind,
    BreakOpportunity,
    ElideMode,
    SelectionRect,
    TabStopConfig,
    TextMetricsSummary,
    TextSelectionRange,
    appendSolidRectQuad,
    caretRectFromLayoutCursor,
    computeGalleyMetrics,
    computeSelectionRects,
    elideTextToChars,
    expandTabsToColumns,
    findBreakOpportunities,
    generateSelectionMesh,
    generateTextDecorationMesh,
    layoutCursorFromPos,
    lineRangeAt,
    moveCursorWordLeft,
    moveCursorWordRight,
    wordRangeAt,
} from "./text/text_layout_ext.cp";
pub import {
    countChars,
    invisibleChar,
    isBreakingSpace,
    isCjk,
    isCjkBreakAllowed,
    isCjkIdeograph,
    isCombiningMark,
    isKana,
    isWhitespace,
    nextCodepoint,
} from "./text/unicode.cp";

/// Upstream `epaint::EPSILON` constant for floating-point geometry comparisons.
pub const EPSILON: f32 = 1.0e-5;

/// Convenience wrapper matching upstream `epaint::tessellate_shapes`:
/// creates a `Tessellator`, tessellates `shapes` into `ClippedPrimitive`s, and frees the tessellator.
pub fn tessellateShapes(
    alloc: std.mem.Allocator,
    pixels_per_point: f32,
    options: TessellationOptions,
    font_tex_size: [2]usize,
    prepared_discs: []const PreparedDisc,
    shapes: []const ClippedShape,
): std.ArrayListUnmanaged(ClippedPrimitive)! {
    let tess = try Tessellator.new(alloc, pixels_per_point, options, font_tex_size, prepared_discs);
    defer tess.deinit(alloc);
    return try tess.tessellateShapes(alloc, shapes);
}

/// Free a list of `ClippedPrimitive`s returned by `tessellateShapes`.
pub fn freeClippedPrimitives(alloc: std.mem.Allocator, prims: *std.ArrayListUnmanaged(ClippedPrimitive)) {
    for (*p of prims.items) {
        p.deinit(alloc);
    }
    prims.deinit(alloc);
}
