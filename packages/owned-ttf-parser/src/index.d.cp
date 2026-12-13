// Type definitions for CP

export { Tag, GlyphId } from "font-types";
export enum FaceParsingError {
    MalformedFont,
    UnknownMagic,
    FaceIndexOutOfBounds,
    NoHeadTable,
    NoHheaTable,
    NoMaxpTable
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

export class FaceResult {
    ok: bool,
    value: Face,
    err: FaceParsingError,
}

export class Face {
    data: &[]u8,
    units_per_em: u16,
    ascender_val: i16,
    descender_val: i16,
    line_gap_val: i16,
    num_glyphs: u16,
    cmap: TableSlice?,
    kern: TableSlice?,
    fvar: TableSlice?,
    variations: [8]VariationCoord,
    variation_count: usize,
    fn empty(): Face;
    fn parse(data: &[]u8, index: u32): FaceResult;
    fn asFaceRef(_: auto): &Face;
    fn unitsPerEm(): u16;
    fn ascender(): i16;
    fn descender(): i16;
    fn lineGap(): i16;
    fn numberOfGlyphs(): u16;
    fn rawData(): &[]u8;
    fn setVariation(_: auto, axis: Tag, value: f32): bool;
}

export trait AsFaceRef {
    fn asFaceRef(_: auto): &Face;
}

export trait FaceMut {
    fn setVariation(_: auto, axis: Tag, value: f32): bool;
}

export fn tagFromBytes(bytes: [4]u8): Tag;
export class OwnedFaceResult {
    ok: bool,
    value: OwnedFace,
    err: FaceParsingError,
}

export class OwnedFace {
    alloc: std.mem.Allocator,
    data: []u8,
    face: Face,
    owns_data: bool,
    fn empty(alloc: std.mem.Allocator): OwnedFace;
    fn fromOwnedSlice(alloc: std.mem.Allocator, data: []u8, index: u32): OwnedFaceResult;
    fn fromVec(alloc: std.mem.Allocator, list: &mut std.ArrayList(u8), index: u32): OwnedFaceResult;
    fn fromSliceCopy(alloc: std.mem.Allocator, src: &[]u8, index: u32): OwnedFaceResult;
    fn asFaceRef(_: auto): &Face;
    fn asFaceMut(_: auto): &mut Face;
    fn asSlice(): &[]u8;
    fn intoVec(_: auto): []u8;
    fn setVariation(_: auto, axis: Tag, value: f32): bool;
    fn deinit(_: auto);
}

export enum GlyphVariationKind {
    Found,
    UseDefault
}

export class GlyphVariationResult {
    kind: GlyphVariationKind,
    glyph: GlyphId,
}

export class CmapSubtable {
    platform_id: u16,
    encoding_id: u16,
    format: u16,
    data: &[]u8,
    fn isUnicode(): bool;
    fn glyphIndex(cp: u32): GlyphId?;
    fn glyphVariationIndex(cp: u32, vs: u32): GlyphVariationResult?;
}

export class KernSubtable {
    horizontal: bool,
    variable: bool,
    n_pairs: u16,
    pairs_data: &[]u8,
    fn glyphsKerning(first: GlyphId, second: GlyphId): i16?;
}

export class FaceSubtables {
    alloc: std.mem.Allocator,
    cmap: std.ArrayList(CmapSubtable),
    h_kern: std.ArrayList(KernSubtable),
    fn fromFace(alloc: std.mem.Allocator, face: &Face): FaceSubtables;
    fn deinit(_: auto);
}

export class PreParsedSubtables {
    face: F,
    subtables: FaceSubtables,
    fn fromFace(alloc: std.mem.Allocator, face: Face): PreParsedSubtables<Face>;
    fn fromOwnedFace(alloc: std.mem.Allocator, owned: OwnedFace): PreParsedSubtables<OwnedFace>;
    fn glyphIndex(c: u21): GlyphId?;
    fn glyphVariationIndex(c: u21, v: u21): GlyphId?;
    fn glyphsHorKerning(first: GlyphId, second: GlyphId): i16?;
    fn asFaceRef(_: auto): &Face;
    fn setVariation(_: auto, axis: Tag, value: f32): bool;
    fn deinitSubtables(_: auto);
}

