// Source: crates.io/tiny-skia@0.12.0 (https://github.com/linebender/tiny-skia, BSD-3-Clause) | Upstream LOC: 15183 -> CP LOC: 12652 (83.3%)
//
// `tiny-skia` is a tiny Skia subset ported to CP (100% pure CP 2D CPU rasterizer).

// Re-export core geometry & path primitives from tiny-skia-path
export {
    FiniteF32,
    NonZeroPositiveF32,
    NormalizedF32,
    NormalizedF32Exclusive,
    Point,
    F32x2,
    Transform,
    IntSize,
    Size,
    IntRect,
    Rect,
    NonZeroRect,
    PathVerb,
    PathSegment,
    Path,
    PathSegmentsIter,
    PathBuilder,
    StrokeDash,
    dashPath,
    LineCap,
    LineJoin,
    Stroke,
    PathStroker,
    strokePath as buildStrokedPath,
} from "tiny-skia-path";

// BlendMode
export { BlendMode } from "./blend_mode.cp";

// Color & ColorSpace
export {
    AlphaU8,
    ALPHA_U8_TRANSPARENT,
    ALPHA_U8_OPAQUE,
    ALPHA_TRANSPARENT,
    ALPHA_OPAQUE,
    premultiplyU8,
    ColorU8,
    PremultipliedColorU8,
    Color,
    PremultipliedColor,
    ColorSpace,
} from "./color.cp";

// Geometry extensions & Fixed-point
export { ScreenIntRect, intSizeToScreenIntRect, intRectToScreenIntRect } from "./geom.cp";
export { FDot6, FDot8, FDot16, fdot6, fdot8, fdot16 } from "./fixed_point.cp";
export { approxPowf } from "./math.cp";

// SIMD-style wide math primitives
export { U32x4, U32x8, I32x4, I32x8, F32x4, F32x8, F32x16, U16x16 } from "./wide/mod.cp";

// Pixmap & Mask
export { BYTES_PER_PIXEL, Pixmap, PixmapRef, PixmapMut, SubPixmapMut, SubMaskRef } from "./pixmap.cp";
export { Mask, MaskType } from "./mask.cp";

// Shaders
export {
    SpreadMode,
    GradientStop,
    LinearGradient,
    RadialGradient,
    SweepGradient,
    FilterQuality,
    PixmapPaint,
    Pattern,
    Shader,
} from "./shaders/mod.cp";

// Paint, FillRule & Raster Pipeline
export { FillRule, Paint } from "./paint.cp";
export {
    Stage,
    AAMaskCtx,
    MaskCtx,
    SamplerCtx,
    UniformColorCtx,
    GradientColor,
    EvenlySpaced2StopGradientCtx,
    GradientCtx,
    TwoPointConicalGradientCtx,
    TileCtx,
    Context,
    RasterPipelineBuilder,
    RasterPipelineKind,
    RasterPipeline,
} from "./pipeline/mod.cp";
export { RasterPipelineBlitter } from "./pipeline/blitter.cp";

// Drawing operations & Tiler
export {
    DrawTiler,
    fillRect,
    fillPath,
    strokePath,
    drawPixmap,
    applyMask,
    pixmapFillRect,
    pixmapFillPath,
    pixmapStrokePath,
    pixmapDrawPixmap,
    pixmapApplyMask,
} from "./painter.cp";

// PNG encode/decode (Pixmap & Mask)
export {
    PNG_SIGNATURE,
    PngError,
    encodePixmapPng,
    decodePixmapPng,
    encodeMaskPng,
    decodeMaskPng,
} from "./png_codec.cp";

// High-level 2D Canvas & Path shape builders
export {
    buildRoundedRectPath,
    buildEllipsePath,
    buildCirclePath,
    buildPolygonPath,
    buildRegularPolygonPath,
    buildStarPath,
    buildLinePath,
    Canvas,
} from "./canvas.cp";
