// Type definitions for CP

export { Point, point } from "ab-glyph-rasterizer";
export enum InvalidFont {
    InvalidFontData,
    InvalidCollectionIndex,
    MissingRequiredTable,
    CorruptTable,
    OutOfMemory
}

export fn truncF32(v: f32): f32;
export fn fractF32(v: f32): f32;
export fn roundF32(v: f32): f32;
export class PxScale {
    x: f32,
    y: f32,
    fn uniform(s: f32): PxScale;
    fn from(s: f32): PxScale;
    fn round(): PxScale;
    fn eql(other: PxScale): bool;
}

export class PxScaleFactor {
    horizontal: f32,
    vertical: f32,
    fn eql(other: PxScaleFactor): bool;
}

export class Rect {
    min: Point,
    max: Point,
    fn zero(): Rect;
    fn width(): f32;
    fn height(): f32;
    fn eql(other: Rect): bool;
}

export class GlyphId {
    id: u16,
    fn new(raw: u16): GlyphId;
    fn withScaleAndPosition(scale: PxScale, position: Point): Glyph;
    fn withUniformScaleAndPosition(scale: f32, position: Point): Glyph;
    fn withScale(scale: PxScale): Glyph;
    fn withUniformScale(scale: f32): Glyph;
    fn eql(other: GlyphId): bool;
}

export class Glyph {
    id: GlyphId,
    scale: PxScale,
    position: Point,
    fn eql(other: Glyph): bool;
}

export enum GlyphImageFormat {
    Png,
    BitmapMono,
    BitmapMonoPacked,
    BitmapGray2,
    BitmapGray2Packed,
    BitmapGray4,
    BitmapGray4Packed,
    BitmapGray8,
    BitmapPremulBgra32
}

export class GlyphImage {
    origin: Point,
    width: u16,
    height: u16,
    pixels_per_em: u16,
    data: &[]u8,
    format: GlyphImageFormat,
}

export class GlyphSvg {
    data: &[]u8,
    start_glyph_id: GlyphId,
    end_glyph_id: GlyphId,
}

export class CodepointIdPair {
    glyph_id: GlyphId,
    codepoint: u21,
}

export class CodepointIdIter {
    pairs: std.ArrayList(CodepointIdPair),
    index: usize,
    fn empty(): CodepointIdIter;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn next(_: auto): CodepointIdPair?;
    fn len(): usize;
}

export class VariationAxis {
    tag: [4]u8,
    name: ([]u8)?,
    min_value: f32,
    default_value: f32,
    max_value: f32,
    hidden: bool,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn tagEql(a: [4]u8, b: [4]u8): bool;
export class LineCurve {
    p0: Point,
    p1: Point,
}

export class QuadCurve {
    p0: Point,
    p1: Point,
    p2: Point,
}

export class CubicCurve {
    p0: Point,
    p1: Point,
    p2: Point,
    p3: Point,
}

export union OutlineCurve {
    line: LineCurve,
    quad: QuadCurve,
    cubic: CubicCurve,
}

export class Outline {
    bounds: Rect,
    curves: std.ArrayList(OutlineCurve),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !Outline;
    fn pxBounds(scale_factor: PxScaleFactor, position: Point): Rect;
}

export class OutlineCurveBuilder {
    last: Point,
    last_move: Point?,
    curves: std.ArrayList(OutlineCurve),
    fn init(): OutlineCurveBuilder;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn moveTo(_: auto, x: f32, y: f32);
    fn lineTo(_: auto, alloc: std.mem.Allocator, x1: f32, y1: f32): !void;
    fn quadTo(_: auto, alloc: std.mem.Allocator, x1: f32, y1: f32, x2: f32, y2: f32): !void;
    fn curveTo(_: auto, alloc: std.mem.Allocator, x1: f32, y1: f32, x2: f32, y2: f32, x3: f32, y3: f32): !void;
    fn close(_: auto, alloc: std.mem.Allocator): !void;
    fn takeOutline(_: auto, alloc: std.mem.Allocator): !std.ArrayList(OutlineCurve);
}

export class OutlinedGlyph {
    glyph_val: Glyph,
    px_bounds_val: Rect,
    scale_factor: PxScaleFactor,
    outline: Outline,
    fn new(glyph_in: Glyph, outline_in: Outline, scale_factor: PxScaleFactor): OutlinedGlyph;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn glyph(): Glyph;
    fn pxBounds(): Rect;
    fn draw(alloc: std.mem.Allocator, ctx: &mut anyopaque, draw_fn: DrawPixelFn): !void;
}

export class TableSlice {
    offset: usize,
    length: usize,
    fn bytes(data: &[]u8): &[]u8;
}

export class VariationCoord {
    tag: [4]u8,
    value: f32,
}

export union SfntFaceResult {
    ok: SfntFace,
    err: InvalidFont,
}

export class SfntFace {
    data: &[]u8,
    units_per_em: u16,
    index_to_loc_format: i16,
    ascender: i16,
    descender: i16,
    line_gap: i16,
    num_h_metrics: u16,
    num_v_metrics: u16,
    num_glyphs: u16,
    italic_angle: f32,
    hmtx: TableSlice?,
    vmtx: TableSlice?,
    cmap: TableSlice?,
    loca: TableSlice?,
    glyf: TableSlice?,
    kern: TableSlice?,
    fvar: TableSlice?,
    variations_set: [8]VariationCoord,
    variations_len: usize,
    fn parse(data: &[]u8, index: u32): SfntFaceResult;
    fn glyphIndex(cp: u21): u16?;
    fn glyphHorAdvance(id: GlyphId): u16?;
    fn glyphHorSideBearing(id: GlyphId): i16?;
    fn glyphVerAdvance(id: GlyphId): u16?;
    fn glyphVerSideBearing(id: GlyphId): i16?;
    fn glyphsHorKerning(first: GlyphId, second: GlyphId): i16?;
    fn outlineGlyph(alloc: std.mem.Allocator, id: GlyphId): Outline?;
    fn collectCodepointIds(alloc: std.mem.Allocator): CodepointIdIter;
    fn variations(alloc: std.mem.Allocator): std.ArrayList(VariationAxis);
    fn setVariation(_: auto, tag: [4]u8, value: f32): bool;
}

export union FontRefResult {
    ok: FontRef,
    err: InvalidFont,
}

export union FontVecResult {
    ok: FontVec,
    err: InvalidFont,
}

export union FontArcResult {
    ok: FontArc,
    err: InvalidFont,
}

export class FontRef {
    face: SfntFace,
    fn tryFromSlice(data: &[]u8): FontRefResult;
    fn tryFromSliceAndIndex(data: &[]u8, index: u32): FontRefResult;
    fn unitsPerEm(): f32?;
    fn ptToPxScale(pt_size: f32): PxScale?;
    fn ascentUnscaled(): f32;
    fn descentUnscaled(): f32;
    fn heightUnscaled(): f32;
    fn lineGapUnscaled(): f32;
    fn italicAngle(): f32;
    fn glyphId(c: u21): GlyphId;
    fn hAdvanceUnscaled(id: GlyphId): f32;
    fn hSideBearingUnscaled(id: GlyphId): f32;
    fn vAdvanceUnscaled(id: GlyphId): f32;
    fn vSideBearingUnscaled(id: GlyphId): f32;
    fn kernUnscaled(first: GlyphId, second: GlyphId): f32;
    fn outline(alloc: std.mem.Allocator, id: GlyphId): Outline?;
    fn outlineGlyph(alloc: std.mem.Allocator, glyph: Glyph): OutlinedGlyph?;
    fn glyphBounds(glyph: Glyph): Rect;
    fn glyphCount(): usize;
    fn codepointIds(alloc: std.mem.Allocator): CodepointIdIter;
    fn fontData(): &[]u8;
    fn glyphRasterImage2(_id: GlyphId, _size: u16): GlyphImage?;
    fn glyphSvgImage(_id: GlyphId): GlyphSvg?;
    fn variations(alloc: std.mem.Allocator): std.ArrayList(VariationAxis);
    fn setVariation(_: auto, tag: [4]u8, value: f32): bool;
    fn asScaled(scale: PxScale): PxScaleFont(FontRef);
}

export class FontVec {
    owned_data: []u8,
    face: SfntFace,
    fn tryFromVec(data: []u8): FontVecResult;
    fn tryFromVecAndIndex(data: []u8, index: u32): FontVecResult;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn asSlice(): &[]u8;
    fn intoVec(_: auto): []u8;
    fn unitsPerEm(): f32?;
    fn ptToPxScale(pt_size: f32): PxScale?;
    fn ascentUnscaled(): f32;
    fn descentUnscaled(): f32;
    fn heightUnscaled(): f32;
    fn lineGapUnscaled(): f32;
    fn italicAngle(): f32;
    fn glyphId(c: u21): GlyphId;
    fn hAdvanceUnscaled(id: GlyphId): f32;
    fn hSideBearingUnscaled(id: GlyphId): f32;
    fn vAdvanceUnscaled(id: GlyphId): f32;
    fn vSideBearingUnscaled(id: GlyphId): f32;
    fn kernUnscaled(first: GlyphId, second: GlyphId): f32;
    fn outline(alloc: std.mem.Allocator, id: GlyphId): Outline?;
    fn outlineGlyph(alloc: std.mem.Allocator, glyph: Glyph): OutlinedGlyph?;
    fn glyphBounds(glyph: Glyph): Rect;
    fn glyphCount(): usize;
    fn codepointIds(alloc: std.mem.Allocator): CodepointIdIter;
    fn fontData(): &[]u8;
    fn variations(alloc: std.mem.Allocator): std.ArrayList(VariationAxis);
    fn setVariation(_: auto, tag: [4]u8, value: f32): bool;
    fn asScaled(scale: PxScale): PxScaleFont(FontVec);
}

export class FontArc {
    inner: &mut FontArcInner,
    fn tryFromSlice(alloc: std.mem.Allocator, data: &[]u8): FontArcResult;
    fn tryFromVec(alloc: std.mem.Allocator, data: []u8): FontArcResult;
    fn clone(): FontArc;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn unitsPerEm(): f32?;
    fn ptToPxScale(pt_size: f32): PxScale?;
    fn ascentUnscaled(): f32;
    fn descentUnscaled(): f32;
    fn heightUnscaled(): f32;
    fn lineGapUnscaled(): f32;
    fn italicAngle(): f32;
    fn glyphId(c: u21): GlyphId;
    fn hAdvanceUnscaled(id: GlyphId): f32;
    fn hSideBearingUnscaled(id: GlyphId): f32;
    fn vAdvanceUnscaled(id: GlyphId): f32;
    fn vSideBearingUnscaled(id: GlyphId): f32;
    fn kernUnscaled(first: GlyphId, second: GlyphId): f32;
    fn outline(alloc: std.mem.Allocator, id: GlyphId): Outline?;
    fn outlineGlyph(alloc: std.mem.Allocator, glyph: Glyph): OutlinedGlyph?;
    fn glyphBounds(glyph: Glyph): Rect;
    fn glyphCount(): usize;
    fn codepointIds(alloc: std.mem.Allocator): CodepointIdIter;
    fn fontData(): &[]u8;
    fn asScaled(scale: PxScale): PxScaleFont(FontArc);
}

export fn PxScaleFont(comptime F: type): type;
