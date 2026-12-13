// Type definitions for CP

export { FiniteF32, NonZeroPositiveF32, NormalizedF32, NormalizedF32Exclusive, Point, F32x2, Transform, IntSize, Size, IntRect, Rect, NonZeroRect, PathVerb, PathSegment, Path, PathSegmentsIter, PathBuilder, StrokeDash, dashPath, LineCap, LineJoin, Stroke, PathStroker, strokePath as buildStrokedPath } from "tiny-skia-path";
export enum BlendMode {
    Clear,
    Source,
    Destination,
    SourceOver,
    DestinationOver,
    SourceIn,
    DestinationIn,
    SourceOut,
    DestinationOut,
    SourceAtop,
    DestinationAtop,
    Xor,
    Plus,
    Modulate,
    Screen,
    Overlay,
    Darken,
    Lighten,
    ColorDodge,
    ColorBurn,
    HardLight,
    SoftLight,
    Difference,
    Exclusion,
    Multiply,
    Hue,
    Saturation,
    Color,
    Luminosity
}

export fn premultiplyU8(c: u8, a: u8): u8;
export class ColorU8 {
    bytes: [4]u8,
    fn fromRgba(r: u8, g: u8, b: u8, a: u8): ColorU8;
    fn red(): u8;
    fn green(): u8;
    fn blue(): u8;
    fn alpha(): u8;
    fn isOpaque(): bool;
    fn premultiply(): PremultipliedColorU8;
    fn eql(other: ColorU8): bool;
}

export class PremultipliedColorU8 {
    bytes: [4]u8,
    fn fromRgba(r: u8, g: u8, b: u8, a: u8): PremultipliedColorU8?;
    fn fromRgbaUnchecked(r: u8, g: u8, b: u8, a: u8): PremultipliedColorU8;
    fn fromU32(v: u32): PremultipliedColorU8;
    fn toU32(): u32;
    fn red(): u8;
    fn green(): u8;
    fn blue(): u8;
    fn alpha(): u8;
    fn isOpaque(): bool;
    fn demultiply(): ColorU8;
    fn eql(other: PremultipliedColorU8): bool;
}

export class Color {
    r: NormalizedF32,
    g: NormalizedF32,
    b: NormalizedF32,
    a: NormalizedF32,
    fn fromRgbaUnchecked(r: f32, g: f32, b: f32, a: f32): Color;
    fn fromRgba(r: f32, g: f32, b: f32, a: f32): Color?;
    fn fromRgba8(r: u8, g: u8, b: u8, a: u8): Color;
    fn red(): f32;
    fn green(): f32;
    fn blue(): f32;
    fn alpha(): f32;
    fn setRed(_: auto, c: f32);
    fn setGreen(_: auto, c: f32);
    fn setBlue(_: auto, c: f32);
    fn setAlpha(_: auto, c: f32);
    fn applyOpacity(_: auto, opacity: f32);
    fn isOpaque(): bool;
    fn premultiply(): PremultipliedColor;
    fn toColorU8(): ColorU8;
    fn eql(other: Color): bool;
}

export class PremultipliedColor {
    r: NormalizedF32,
    g: NormalizedF32,
    b: NormalizedF32,
    a: NormalizedF32,
    fn red(): f32;
    fn green(): f32;
    fn blue(): f32;
    fn alpha(): f32;
    fn demultiply(): Color;
    fn toColorU8(): PremultipliedColorU8;
    fn eql(other: PremultipliedColor): bool;
}

export enum ColorSpace {
    Linear,
    Gamma2,
    SimpleSRGB,
    FullSRGBGamma
}

export class ScreenIntRect {
    x_val: u32,
    y_val: u32,
    width_val: u32,
    height_val: u32,
    fn fromXywh(px: u32, py: u32, pw: u32, ph: u32): ScreenIntRect?;
    fn fromXywhSafe(px: u32, py: u32, pw: u32, ph: u32): ScreenIntRect;
    fn x(): u32;
    fn y(): u32;
    fn width(): u32;
    fn height(): u32;
    fn widthSafe(): u32;
    fn heightSafe(): u32;
    fn left(): u32;
    fn top(): u32;
    fn right(): u32;
    fn bottom(): u32;
    fn size(): IntSize;
    fn contains(other: ScreenIntRect): bool;
    fn eql(other: ScreenIntRect): bool;
    fn toIntRect(): IntRect;
    fn toRect(): Rect;
}

export fn intSizeToScreenIntRect(sz: IntSize, x: u32, y: u32): ScreenIntRect;
export fn intRectToScreenIntRect(r: IntRect): ScreenIntRect?;
export fn approxPowf(x_in: f32, y: f32): f32;
export class U32x4 {
    data: [4]u32,
    fn default(): U32x4;
    fn new(a: [4]u32): U32x4;
    fn splat(n: u32): U32x4;
    fn asArray(): [4]u32;
    fn add(rhs: U32x4): U32x4;
    fn sub(rhs: U32x4): U32x4;
    fn mul(rhs: U32x4): U32x4;
    fn bitAnd(rhs: U32x4): U32x4;
    fn bitOr(rhs: U32x4): U32x4;
    fn bitXor(rhs: U32x4): U32x4;
    fn bitNot(): U32x4;
    fn cmpEq(rhs: U32x4): U32x4;
    fn shl(shift: u5): U32x4;
    fn shr(shift: u5): U32x4;
    fn blend(t: U32x4, f: U32x4): U32x4;
    fn eql(rhs: U32x4): bool;
}

export class U32x8 {
    data: [8]u32,
    fn default(): U32x8;
    fn new(a: [8]u32): U32x8;
    fn fromHalves(lo_v: U32x4, hi_v: U32x4): U32x8;
    fn splat(n: u32): U32x8;
    fn asArray(): [8]u32;
    fn lo(): U32x4;
    fn hi(): U32x4;
    fn add(rhs: U32x8): U32x8;
    fn sub(rhs: U32x8): U32x8;
    fn mul(rhs: U32x8): U32x8;
    fn bitAnd(rhs: U32x8): U32x8;
    fn bitOr(rhs: U32x8): U32x8;
    fn bitXor(rhs: U32x8): U32x8;
    fn bitNot(): U32x8;
    fn cmpEq(rhs: U32x8): U32x8;
    fn shl(shift: u5): U32x8;
    fn shr(shift: u5): U32x8;
    fn blend(t: U32x8, f: U32x8): U32x8;
    fn eql(rhs: U32x8): bool;
}

export class I32x4 {
    data: [4]i32,
    fn default(): I32x4;
    fn new(a: [4]i32): I32x4;
    fn splat(n: i32): I32x4;
    fn fromU32x4Bitcast(v: U32x4): I32x4;
    fn toU32x4Bitcast(): U32x4;
    fn asArray(): [4]i32;
    fn add(rhs: I32x4): I32x4;
    fn sub(rhs: I32x4): I32x4;
    fn mul(rhs: I32x4): I32x4;
    fn bitAnd(rhs: I32x4): I32x4;
    fn bitOr(rhs: I32x4): I32x4;
    fn bitXor(rhs: I32x4): I32x4;
    fn bitNot(): I32x4;
    fn cmpEq(rhs: I32x4): I32x4;
    fn cmpGt(rhs: I32x4): I32x4;
    fn cmpLt(rhs: I32x4): I32x4;
    fn blend(t: I32x4, f: I32x4): I32x4;
    fn max(rhs: I32x4): I32x4;
    fn min(rhs: I32x4): I32x4;
    fn eql(rhs: I32x4): bool;
}

export class I32x8 {
    data: [8]i32,
    fn default(): I32x8;
    fn new(a: [8]i32): I32x8;
    fn fromHalves(lo: I32x4, hi: I32x4): I32x8;
    fn splat(n: i32): I32x8;
    fn fromU32x8Bitcast(v: U32x8): I32x8;
    fn toU32x8Bitcast(): U32x8;
    fn asArray(): [8]i32;
    fn add(rhs: I32x8): I32x8;
    fn sub(rhs: I32x8): I32x8;
    fn mul(rhs: I32x8): I32x8;
    fn bitAnd(rhs: I32x8): I32x8;
    fn bitOr(rhs: I32x8): I32x8;
    fn bitXor(rhs: I32x8): I32x8;
    fn bitNot(): I32x8;
    fn cmpEq(rhs: I32x8): I32x8;
    fn cmpGt(rhs: I32x8): I32x8;
    fn cmpLt(rhs: I32x8): I32x8;
    fn blend(t: I32x8, f: I32x8): I32x8;
    fn max(rhs: I32x8): I32x8;
    fn min(rhs: I32x8): I32x8;
    fn eql(rhs: I32x8): bool;
}

export class F32x4 {
    data: [4]f32,
    fn default(): F32x4;
    fn new(a: [4]f32): F32x4;
    fn splat(n: f32): F32x4;
    fn fromI32x4(v: I32x4): F32x4;
    fn fromI32x4Bitcast(v: I32x4): F32x4;
    fn fromU32x4Bitcast(v: U32x4): F32x4;
    fn toI32x4Bitcast(): I32x4;
    fn toU32x4Bitcast(): U32x4;
    fn asArray(): [4]f32;
    fn add(rhs: F32x4): F32x4;
    fn sub(rhs: F32x4): F32x4;
    fn mul(rhs: F32x4): F32x4;
    fn div(rhs: F32x4): F32x4;
    fn neg(): F32x4;
    fn floor(): F32x4;
    fn abs(): F32x4;
    fn max(rhs: F32x4): F32x4;
    fn min(rhs: F32x4): F32x4;
    fn cmpEq(rhs: F32x4): F32x4;
    fn cmpNe(rhs: F32x4): F32x4;
    fn cmpGe(rhs: F32x4): F32x4;
    fn cmpGt(rhs: F32x4): F32x4;
    fn cmpLe(rhs: F32x4): F32x4;
    fn cmpLt(rhs: F32x4): F32x4;
    fn bitAnd(rhs: F32x4): F32x4;
    fn bitOr(rhs: F32x4): F32x4;
    fn bitXor(rhs: F32x4): F32x4;
    fn blend(t: F32x4, f: F32x4): F32x4;
    fn round(): F32x4;
    fn roundInt(): I32x4;
    fn truncInt(): I32x4;
    fn recipFast(): F32x4;
    fn recipSqrt(): F32x4;
    fn sqrt(): F32x4;
}

export class F32x8 {
    data: [8]f32,
    fn default(): F32x8;
    fn new(a: [8]f32): F32x8;
    fn fromHalves(lo: F32x4, hi: F32x4): F32x8;
    fn splat(n: f32): F32x8;
    fn fromI32x8(v: I32x8): F32x8;
    fn fromI32x8Bitcast(v: I32x8): F32x8;
    fn fromU32x8Bitcast(v: U32x8): F32x8;
    fn toI32x8Bitcast(): I32x8;
    fn toU32x8Bitcast(): U32x8;
    fn asArray(): [8]f32;
    fn add(rhs: F32x8): F32x8;
    fn sub(rhs: F32x8): F32x8;
    fn mul(rhs: F32x8): F32x8;
    fn div(rhs: F32x8): F32x8;
    fn neg(): F32x8;
    fn floor(): F32x8;
    fn fract(): F32x8;
    fn normalize(): F32x8;
    fn abs(): F32x8;
    fn max(rhs: F32x8): F32x8;
    fn min(rhs: F32x8): F32x8;
    fn cmpEq(rhs: F32x8): F32x8;
    fn cmpNe(rhs: F32x8): F32x8;
    fn cmpGe(rhs: F32x8): F32x8;
    fn cmpGt(rhs: F32x8): F32x8;
    fn cmpLe(rhs: F32x8): F32x8;
    fn cmpLt(rhs: F32x8): F32x8;
    fn bitAnd(rhs: F32x8): F32x8;
    fn bitOr(rhs: F32x8): F32x8;
    fn bitXor(rhs: F32x8): F32x8;
    fn blend(t: F32x8, f: F32x8): F32x8;
    fn isFinite(): F32x8;
    fn round(): F32x8;
    fn roundInt(): I32x8;
    fn truncInt(): I32x8;
    fn recipFast(): F32x8;
    fn recipSqrt(): F32x8;
    fn sqrt(): F32x8;
    fn powf(exp: f32): F32x8;
}

export class F32x16 {
    lo: F32x8,
    hi: F32x8,
    fn default(): F32x16;
    fn new(lo: F32x8, hi: F32x8): F32x16;
    fn splat(n: f32): F32x16;
    fn add(rhs: F32x16): F32x16;
    fn sub(rhs: F32x16): F32x16;
    fn mul(rhs: F32x16): F32x16;
    fn abs(): F32x16;
    fn cmpGt(rhs: F32x16): F32x16;
    fn blend(t: F32x16, f: F32x16): F32x16;
    fn normalize(): F32x16;
    fn floor(): F32x16;
    fn sqrt(): F32x16;
    fn round(): F32x16;
    fn saveToU16x16(dst: &mut U16x16);
}

export class U16x16 {
    data: [16]u16,
    fn default(): U16x16;
    fn new(a: [16]u16): U16x16;
    fn splat(n: u16): U16x16;
    fn asArray(): [16]u16;
    fn add(rhs: U16x16): U16x16;
    fn sub(rhs: U16x16): U16x16;
    fn mul(rhs: U16x16): U16x16;
    fn bitAnd(rhs: U16x16): U16x16;
    fn bitOr(rhs: U16x16): U16x16;
    fn bitXor(rhs: U16x16): U16x16;
    fn bitNot(): U16x16;
    fn shl(shift: u4): U16x16;
    fn shr(shift: u4): U16x16;
    fn min(rhs: U16x16): U16x16;
    fn max(rhs: U16x16): U16x16;
    fn cmpLe(rhs: U16x16): U16x16;
    fn cmpEq(rhs: U16x16): U16x16;
    fn blend(t: U16x16, e: U16x16): U16x16;
    fn div255Mul(rhs: U16x16): U16x16;
    fn inv(): U16x16;
    fn eql(rhs: U16x16): bool;
}

export class Pixmap {
    buf: std.ArrayListUnmanaged(u8),
    allocator: std.mem.Allocator,
    sz: IntSize,
    fn new(allocator: std.mem.Allocator, w: u32, h: u32): Pixmap?;
    fn fromSlice(allocator: std.mem.Allocator, src_data: &[]u8, sz_val: IntSize): Pixmap?;
    fn deinit(_: auto);
    fn asRef(): PixmapRef;
    fn asMut(_: auto): PixmapMut;
    fn width(): u32;
    fn height(): u32;
    fn size(): IntSize;
    fn fill(_: auto, color: Color);
    fn data(): &[]u8;
    fn dataMut(_: auto): []u8;
    fn pixel(x: u32, y: u32): PremultipliedColorU8?;
    fn setPixel(_: auto, x: u32, y: u32, c: PremultipliedColorU8);
    fn cloneRect(rect: IntRect): Pixmap?;
    fn demultiplyInPlace(_: auto);
    fn applyMaskData(_: auto, mask_data: &[]u8);
}

export class PixmapRef {
    bytes: &[]u8,
    sz: IntSize,
    fn fromBytes(src_data: &[]u8, w: u32, h: u32): PixmapRef?;
    fn toOwned(allocator: std.mem.Allocator): Pixmap?;
    fn width(): u32;
    fn height(): u32;
    fn size(): IntSize;
    fn rect(): ScreenIntRect;
    fn data(): &[]u8;
    fn pixel(x: u32, y: u32): PremultipliedColorU8?;
    fn pixelAtIndex(idx: usize): PremultipliedColorU8;
    fn gather(index: U32x8): [8]PremultipliedColorU8;
    fn cloneRect(allocator: std.mem.Allocator, rect_in: IntRect): Pixmap?;
}

export class PixmapMut {
    bytes: []u8,
    sz: IntSize,
    fn fromBytes(src_data: []u8, w: u32, h: u32): PixmapMut?;
    fn toOwned(allocator: std.mem.Allocator): Pixmap?;
    fn asRef(): PixmapRef;
    fn width(): u32;
    fn height(): u32;
    fn size(): IntSize;
    fn fill(_: auto, color: Color);
    fn dataMut(_: auto): []u8;
    fn asSubpixmap(_: auto): SubPixmapMut;
    fn subpixmap(_: auto, rect_in: IntRect): SubPixmapMut?;
}

export class SubPixmapMut {
    data: []u8,
    size: IntSize,
    real_width: usize,
    fn offset(dx: usize, dy: usize): usize;
    fn getPixel(dx: usize, dy: usize): PremultipliedColorU8;
    fn setPixel(_: auto, dx: usize, dy: usize, c: PremultipliedColorU8);
    fn getMask(dx: usize, dy: usize): u8;
    fn setMask(_: auto, dx: usize, dy: usize, v: u8);
}

export class SubMaskRef {
    data: &[]u8,
    size: IntSize,
    real_width: u32,
    fn offset(dx: usize, dy: usize): usize;
    fn getAlpha(dx: usize, dy: usize): u8;
}

export enum MaskType {
    Alpha,
    Luminance
}

export class Mask {
    buf: std.ArrayListUnmanaged(u8),
    allocator: std.mem.Allocator,
    sz: IntSize,
    fn new(allocator: std.mem.Allocator, w: u32, h: u32): Mask?;
    fn fromPixmap(allocator: std.mem.Allocator, pixmap: PixmapRef, mask_type: MaskType): Mask?;
    fn fromSlice(allocator: std.mem.Allocator, src_data: &[]u8, sz_val: IntSize): Mask?;
    fn deinit(_: auto);
    fn width(): u32;
    fn height(): u32;
    fn size(): IntSize;
    fn data(): &[]u8;
    fn dataMut(_: auto): []u8;
    fn asSubmask(): SubMaskRef;
    fn submask(rect_in: IntRect): SubMaskRef?;
    fn asSubpixmap(_: auto): SubPixmapMut;
    fn subpixmap(_: auto, rect_in: IntRect): SubPixmapMut?;
    fn fillPath(_: auto, path: &Path, fill_rule: FillRule, anti_alias: bool, transform: Transform);
    fn intersectPath(_: auto, path: &Path, fill_rule: FillRule, anti_alias: bool, transform: Transform);
    fn invert(_: auto);
    fn clear(_: auto);
}

export { SpreadMode, GradientStop, LinearGradient, RadialGradient, SweepGradient, FilterQuality, PixmapPaint, Pattern };
export union Shader {
    SolidColor: Color,
    LinearGradient: LinearGradient,
    RadialGradient: RadialGradient,
    SweepGradient: SweepGradient,
    Pattern: Pattern,
    fn solidColor(c: Color): Shader;
    fn linearGradient(start: Point, end: Point, stops: &[]GradientStop, mode: SpreadMode, ts: Transform): Shader?;
    fn radialGradient(start_point: Point, start_radius: f32, end_point: Point, end_radius: f32, stops: &[]GradientStop, mode: SpreadMode, ts: Transform): Shader?;
    fn sweepGradient(center: Point, start_angle: f32, end_angle: f32, stops: &[]GradientStop, mode: SpreadMode, ts: Transform): Shader?;
    fn pattern(pixmap: PixmapRef, spread_mode: SpreadMode, quality: FilterQuality, opacity: f32, ts: Transform): Shader;
    fn isOpaque(): bool;
    fn isSolidColor(): bool;
    fn pushStages(cs: ColorSpace, p: &mut RasterPipelineBuilder): bool;
    fn transform(_: auto, ts: Transform);
    fn applyOpacity(_: auto, opacity: f32);
}

export enum FillRule {
    Winding,
    EvenOdd
}

export class Paint {
    shader: Shader,
    blend_mode: BlendMode,
    anti_alias: bool,
    force_hq_pipeline: bool,
    colorspace: ColorSpace,
    fn default(): Paint;
    fn setColor(_: auto, color: Color);
    fn setColorRgba8(_: auto, r: u8, g: u8, b: u8, a: u8);
    fn isSolidColor(): bool;
}

export { Stage, STAGES_COUNT, SpreadMode, AAMaskCtx, MaskCtx, SamplerCtx, UniformColorCtx, GradientColor, EvenlySpaced2StopGradientCtx, GradientCtx, TwoPointConicalGradientCtx, TileCtx, Context, RasterPipelineBuilder };
export enum RasterPipelineKind {
    High,
    Low
}

export class RasterPipeline {
    kind: RasterPipelineKind,
    stages: [32]Stage,
    stage_len: usize,
    ctx: Context,
    fn compile(builder: RasterPipelineBuilder): RasterPipeline;
    fn isEmpty(): bool;
    fn run(_: auto, rect: ScreenIntRect, aa_mask_ctx: AAMaskCtx, mask_ctx: MaskCtx, pixmap_src: PixmapRef, pixmap_dst: &mut SubPixmapMut);
}

export class RasterPipelineBlitter {
    mask: SubMaskRef?,
    pixmap_src: PixmapRef,
    pixmap: &mut SubPixmapMut,
    memset2d_color: PremultipliedColorU8?,
    blit_anti_h_rp: RasterPipeline,
    blit_rect_rp: RasterPipeline,
    blit_mask_rp: RasterPipeline,
    is_mask: bool,
    fn new(paint: &Paint, mask: SubMaskRef?, pixmap: &mut SubPixmapMut): RasterPipelineBlitter?;
    fn newMask(pixmap: &mut SubPixmapMut): RasterPipelineBlitter;
    fn blitH(_: auto, x: u32, y: u32, width: u32);
    fn blitAntiH(_: auto, x_in: u32, y: u32, aa: []u8, runs: []u16);
    fn blitV(_: auto, x: u32, y: u32, height: u32, alpha: u8);
    fn blitAntiH2(_: auto, x: u32, y: u32, alpha0: u8, alpha1: u8);
    fn blitAntiV2(_: auto, x: u32, y: u32, alpha0: u8, alpha1: u8);
    fn blitRect(_: auto, rect: ScreenIntRect);
    fn blitMask(_: auto, mask: &BlitMask, clip: ScreenIntRect);
}

export { FillRule, Paint, DrawTiler };
export fn fillRect(allocator: std.mem.Allocator, pixmap: &mut PixmapMut, rect: Rect, paint: &Paint, transform: Transform, mask: (&Mask)?);
export fn fillPath(allocator: std.mem.Allocator, pixmap: &mut PixmapMut, path: &Path, paint: &Paint, fill_rule: FillRule, transform: Transform, mask: (&Mask)?);
export fn strokePath(allocator: std.mem.Allocator, pixmap: &mut PixmapMut, path: &Path, paint: &Paint, stroke: &Stroke, transform: Transform, mask: (&Mask)?);
export fn drawPixmap(allocator: std.mem.Allocator, pixmap: &mut PixmapMut, x: i32, y: i32, src: PixmapRef, paint: &PixmapPaint, transform: Transform, mask: (&Mask)?);
export fn applyMask(pixmap: &mut PixmapMut, mask: &Mask);
export fn pixmapFillRect(pixmap: &mut Pixmap, rect: Rect, paint: &Paint, transform: Transform, mask: (&Mask)?);
export fn pixmapFillPath(pixmap: &mut Pixmap, path: &Path, paint: &Paint, fill_rule: FillRule, transform: Transform, mask: (&Mask)?);
export fn pixmapStrokePath(pixmap: &mut Pixmap, path: &Path, paint: &Paint, stroke: &Stroke, transform: Transform, mask: (&Mask)?);
export fn pixmapDrawPixmap(pixmap: &mut Pixmap, x: i32, y: i32, src: PixmapRef, paint: &PixmapPaint, transform: Transform, mask: (&Mask)?);
export fn pixmapApplyMask(pixmap: &mut Pixmap, mask: &Mask);
export error PngError { InvalidSignature, TruncatedData, InvalidChunk, CrcMismatch, UnsupportedBitDepth, UnsupportedColorType, UnsupportedCompression, UnsupportedFilter, UnsupportedInterlace, InvalidDimensions, DecompressionFailed, CompressionFailed, OutOfMemory }

export fn encodePixmapPng(allocator: std.mem.Allocator, pixmap: PixmapRef): []u8 ! PngError;
export fn decodePixmapPng(allocator: std.mem.Allocator, data: &[]u8): Pixmap ! PngError;
export fn encodeMaskPng(allocator: std.mem.Allocator, mask: &Mask): []u8 ! PngError;
export fn decodeMaskPng(allocator: std.mem.Allocator, data: &[]u8): Mask ! PngError;
export fn buildRoundedRectPath(allocator: std.mem.Allocator, rect: Rect, rx_in: f32, ry_in: f32): Path?;
export fn buildEllipsePath(allocator: std.mem.Allocator, cx: f32, cy: f32, rx: f32, ry: f32): Path?;
export fn buildCirclePath(allocator: std.mem.Allocator, cx: f32, cy: f32, r: f32): Path?;
export fn buildPolygonPath(allocator: std.mem.Allocator, pts: &[]Point): Path?;
export fn buildRegularPolygonPath(allocator: std.mem.Allocator, cx: f32, cy: f32, radius: f32, sides: u32, start_angle: f32): Path?;
export fn buildStarPath(allocator: std.mem.Allocator, cx: f32, cy: f32, outer_r: f32, inner_r: f32, points: u32, start_angle: f32): Path?;
export fn buildLinePath(allocator: std.mem.Allocator, x0: f32, y0: f32, x1: f32, y1: f32): Path?;
export class Canvas {
    allocator: std.mem.Allocator,
    pixmap: PixmapMut,
    transform: Transform,
    stack: [32]Transform,
    stack_len: usize,
    clip_mask: (&Mask)?,
    fn fromPixmap(pixmap: &mut Pixmap): Canvas;
    fn fromPixmapMut(allocator: std.mem.Allocator, pixmap: PixmapMut): Canvas;
    fn width(): u32;
    fn height(): u32;
    fn currentTransform(): Transform;
    fn save(_: auto);
    fn restore(_: auto);
    fn resetTransform(_: auto);
    fn setTransform(_: auto, ts: Transform);
    fn translate(_: auto, tx: f32, ty: f32);
    fn scale(_: auto, sx: f32, sy: f32);
    fn rotate(_: auto, degrees: f32);
    fn concat(_: auto, ts: Transform);
    fn setClipMask(_: auto, mask: (&Mask)?);
    fn clear(_: auto, color: Color);
    fn fillRect(_: auto, rect: Rect, paint: &Paint);
    fn fillPath(_: auto, path: &Path, paint: &Paint, fill_rule: FillRule);
    fn strokePath(_: auto, path: &Path, paint: &Paint, stroke: &Stroke);
    fn fillRoundedRect(_: auto, rect: Rect, rx: f32, ry: f32, paint: &Paint);
    fn strokeRoundedRect(_: auto, rect: Rect, rx: f32, ry: f32, paint: &Paint, stroke: &Stroke);
    fn fillCircle(_: auto, cx: f32, cy: f32, r: f32, paint: &Paint);
    fn strokeCircle(_: auto, cx: f32, cy: f32, r: f32, paint: &Paint, stroke: &Stroke);
    fn fillEllipse(_: auto, cx: f32, cy: f32, rx: f32, ry: f32, paint: &Paint);
    fn fillPolygon(_: auto, pts: &[]Point, paint: &Paint, fill_rule: FillRule);
    fn drawLine(_: auto, x0: f32, y0: f32, x1: f32, y1: f32, paint: &Paint, stroke: &Stroke);
    fn drawPixmap(_: auto, x: i32, y: i32, src: PixmapRef, paint: &PixmapPaint);
    fn applyMask(_: auto, mask: &Mask);
    fn pixel(x: u32, y: u32): PremultipliedColorU8?;
}

