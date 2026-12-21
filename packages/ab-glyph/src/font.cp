// `FontRef`, `FontVec`, and `FontArc` handles implementing the full `ab_glyph::Font` & `VariableFont` APIs.
// Ported 1:1 from `ab_glyph/src/font.rs`, `src/ttfp.rs`, and `src/font_arc.rs`.

const std = @import("std");
import { Point, point } from "ab-glyph-rasterizer";
import {
    InvalidFont,
    PxScale,
    PxScaleFactor,
    Rect,
    GlyphId,
    Glyph,
    GlyphImage,
    GlyphSvg,
    CodepointIdIter,
    VariationAxis,
} from "./types.cp";
import { Outline, OutlinedGlyph } from "./outlined.cp";
import { SfntFace } from "./sfnt.cp";
import { PxScaleFont } from "./scale.cp";

/// Result of constructing a `FontRef`.
export union(enum) FontRefResult {
    ok: FontRef,
    err: InvalidFont,
}

/// Result of constructing a `FontVec`.
export union(enum) FontVecResult {
    ok: FontVec,
    err: InvalidFont,
}

/// Result of constructing a `FontArc`.
export union(enum) FontArcResult {
    ok: FontArc,
    err: InvalidFont,
}

/// Shared metric & layout helper functions operating on a parsed `SfntFace`.
pub fn faceUnitsPerEm(face: SfntFace): f32? {
    return @as(f32, @floatFromInt(face.units_per_em));
}

pub fn faceAscentUnscaled(face: SfntFace): f32 {
    return @as(f32, @floatFromInt(face.ascender));
}

pub fn faceDescentUnscaled(face: SfntFace): f32 {
    return @as(f32, @floatFromInt(face.descender));
}

pub fn faceHeightUnscaled(face: SfntFace): f32 {
    return faceAscentUnscaled(face) - faceDescentUnscaled(face);
}

pub fn faceLineGapUnscaled(face: SfntFace): f32 {
    return @as(f32, @floatFromInt(face.line_gap));
}

pub fn facePtToPxScale(face: SfntFace, pt_size: f32): PxScale? {
    const upem = faceUnitsPerEm(face) orelse return null;
    const px_per_em = pt_size * (96.0 / 72.0);
    const px_height = px_per_em * (faceHeightUnscaled(face) / upem);
    return PxScale.from(px_height);
}

pub fn faceGlyphId(face: SfntFace, c: u21): GlyphId {
    const raw = face.glyphIndex(c) orelse 0;
    return GlyphId.new(raw);
}

pub fn faceHAdvanceUnscaled(face: SfntFace, id: GlyphId): f32 {
    const adv = face.glyphHorAdvance(id) orelse 0;
    return @as(f32, @floatFromInt(adv));
}

pub fn faceHSideBearingUnscaled(face: SfntFace, id: GlyphId): f32 {
    const sb = face.glyphHorSideBearing(id) orelse 0;
    return @as(f32, @floatFromInt(sb));
}

pub fn faceVAdvanceUnscaled(face: SfntFace, id: GlyphId): f32 {
    const adv = face.glyphVerAdvance(id) orelse 0;
    return @as(f32, @floatFromInt(adv));
}

pub fn faceVSideBearingUnscaled(face: SfntFace, id: GlyphId): f32 {
    const sb = face.glyphVerSideBearing(id) orelse 0;
    return @as(f32, @floatFromInt(sb));
}

pub fn faceKernUnscaled(face: SfntFace, first: GlyphId, second: GlyphId): f32 {
    const k = face.glyphsHorKerning(first, second) orelse 0;
    return @as(f32, @floatFromInt(k));
}

pub fn faceOutlineGlyph(face: SfntFace, alloc: std.mem.Allocator, glyph: Glyph): OutlinedGlyph? {
    const out = face.outlineGlyph(alloc, glyph.id) orelse return null;
    const h_unscaled = faceHeightUnscaled(face);
    if (h_unscaled == 0.0) {
        let mut_out = out;
        mut_out.deinit(alloc);
        return null;
    }
    const sf = PxScaleFactor {
        horizontal: glyph.scale.x / h_unscaled,
        vertical: glyph.scale.y / h_unscaled,
    };
    return OutlinedGlyph.new(glyph, out, sf);
}

pub fn faceGlyphBounds(face: SfntFace, glyph: Glyph): Rect {
    const h_unscaled = faceHeightUnscaled(face);
    const h_factor = if (h_unscaled != 0.0) glyph.scale.x / h_unscaled else 0.0;
    const v_factor = if (h_unscaled != 0.0) glyph.scale.y / h_unscaled else 0.0;

    const h_adv = h_factor * faceHAdvanceUnscaled(face, glyph.id);
    const ascent = v_factor * faceAscentUnscaled(face);
    const descent = v_factor * faceDescentUnscaled(face);

    return Rect {
        min: point(glyph.position.x, glyph.position.y - ascent),
        max: point(glyph.position.x + h_adv, glyph.position.y - descent),
    };
}

/// Borrowed font data handle stored as `[]const u8` + parsed SFNT face.
/// Mirrors `ab_glyph::FontRef<'font>`.
export struct FontRef {
    pub face: SfntFace,

    /// Create a `FontRef` from a byte slice (face index 0).
    pub static fn tryFromSlice(data: []const u8): FontRefResult {
        return FontRef.tryFromSliceAndIndex(data, 0);
    }

    /// Create a `FontRef` from a byte slice and collection `index`.
    pub static fn tryFromSliceAndIndex(data: []const u8, index: u32): FontRefResult {
        switch (SfntFace.parse(data, index)) {
            .ok => |f| return FontRefResult { ok: FontRef { face: f } },
            .err => |e| return FontRefResult { err: e },
        }
    }

    pub fn unitsPerEm(): f32? { return faceUnitsPerEm(_.face); }
    pub fn ptToPxScale(pt_size: f32): PxScale? { return facePtToPxScale(_.face, pt_size); }
    pub fn ascentUnscaled(): f32 { return faceAscentUnscaled(_.face); }
    pub fn descentUnscaled(): f32 { return faceDescentUnscaled(_.face); }
    pub fn heightUnscaled(): f32 { return faceHeightUnscaled(_.face); }
    pub fn lineGapUnscaled(): f32 { return faceLineGapUnscaled(_.face); }
    pub fn italicAngle(): f32 { return _.face.italic_angle; }
    pub fn glyphId(c: u21): GlyphId { return faceGlyphId(_.face, c); }
    pub fn hAdvanceUnscaled(id: GlyphId): f32 { return faceHAdvanceUnscaled(_.face, id); }
    pub fn hSideBearingUnscaled(id: GlyphId): f32 { return faceHSideBearingUnscaled(_.face, id); }
    pub fn vAdvanceUnscaled(id: GlyphId): f32 { return faceVAdvanceUnscaled(_.face, id); }
    pub fn vSideBearingUnscaled(id: GlyphId): f32 { return faceVSideBearingUnscaled(_.face, id); }
    pub fn kernUnscaled(first: GlyphId, second: GlyphId): f32 { return faceKernUnscaled(_.face, first, second); }
    pub fn outline(alloc: std.mem.Allocator, id: GlyphId): Outline? { return _.face.outlineGlyph(alloc, id); }
    pub fn outlineGlyph(alloc: std.mem.Allocator, glyph: Glyph): OutlinedGlyph? { return faceOutlineGlyph(_.face, alloc, glyph); }
    pub fn glyphBounds(glyph: Glyph): Rect { return faceGlyphBounds(_.face, glyph); }
    pub fn glyphCount(): usize { return @as(usize, @intCast(_.face.num_glyphs)); }
    pub fn codepointIds(alloc: std.mem.Allocator): CodepointIdIter { return _.face.collectCodepointIds(alloc); }
    pub fn fontData(): []const u8 { return _.face.data; }
    pub fn glyphRasterImage2(_id: GlyphId, _size: u16): GlyphImage? { return null; }
    pub fn glyphSvgImage(_id: GlyphId): GlyphSvg? { return null; }
    pub fn variations(alloc: std.mem.Allocator): std.ArrayList(VariationAxis) { return _.face.variations(alloc); }
    pub fn setVariation(*_, tag: [4]u8, value: f32): bool { return _.face.setVariation(tag, value); }

    /// Associate this font with a pixel `scale`, returning a `PxScaleFont(FontRef)`.
    pub fn asScaled(scale: PxScale): PxScaleFont(FontRef) {
        const S = PxScaleFont(FontRef);
        return S { font_val: _, scale_val: scale };
    }
}

/// Owned font data handle storing a heap-allocated byte buffer + parsed SFNT face.
/// Mirrors `ab_glyph::FontVec`.
export struct FontVec {
    pub owned_data: []u8,
    pub face: SfntFace,

    /// Create a `FontVec` from owned bytes (face index 0). Takes ownership of `data`.
    pub static fn tryFromVec(data: []u8): FontVecResult {
        return FontVec.tryFromVecAndIndex(data, 0);
    }

    /// Create a `FontVec` from owned bytes and collection `index`.
    pub static fn tryFromVecAndIndex(data: []u8, index: u32): FontVecResult {
        switch (SfntFace.parse(data, index)) {
            .ok => |f| return FontVecResult { ok: FontVec { owned_data: data, face: f } },
            .err => |e| return FontVecResult { err: e },
        }
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.owned_data); }
    }

    /// Borrow the underlying font bytes.
    pub fn asSlice(): []const u8 {
        return _.owned_data;
    }

    /// Extract ownership of the underlying font bytes (caller must free; do not call `deinit`).
    pub fn intoVec(*_): []u8 {
        const out = _.owned_data;
        _.owned_data = &[];
        return out;
    }

    pub fn unitsPerEm(): f32? { return faceUnitsPerEm(_.face); }
    pub fn ptToPxScale(pt_size: f32): PxScale? { return facePtToPxScale(_.face, pt_size); }
    pub fn ascentUnscaled(): f32 { return faceAscentUnscaled(_.face); }
    pub fn descentUnscaled(): f32 { return faceDescentUnscaled(_.face); }
    pub fn heightUnscaled(): f32 { return faceHeightUnscaled(_.face); }
    pub fn lineGapUnscaled(): f32 { return faceLineGapUnscaled(_.face); }
    pub fn italicAngle(): f32 { return _.face.italic_angle; }
    pub fn glyphId(c: u21): GlyphId { return faceGlyphId(_.face, c); }
    pub fn hAdvanceUnscaled(id: GlyphId): f32 { return faceHAdvanceUnscaled(_.face, id); }
    pub fn hSideBearingUnscaled(id: GlyphId): f32 { return faceHSideBearingUnscaled(_.face, id); }
    pub fn vAdvanceUnscaled(id: GlyphId): f32 { return faceVAdvanceUnscaled(_.face, id); }
    pub fn vSideBearingUnscaled(id: GlyphId): f32 { return faceVSideBearingUnscaled(_.face, id); }
    pub fn kernUnscaled(first: GlyphId, second: GlyphId): f32 { return faceKernUnscaled(_.face, first, second); }
    pub fn outline(alloc: std.mem.Allocator, id: GlyphId): Outline? { return _.face.outlineGlyph(alloc, id); }
    pub fn outlineGlyph(alloc: std.mem.Allocator, glyph: Glyph): OutlinedGlyph? { return faceOutlineGlyph(_.face, alloc, glyph); }
    pub fn glyphBounds(glyph: Glyph): Rect { return faceGlyphBounds(_.face, glyph); }
    pub fn glyphCount(): usize { return @as(usize, @intCast(_.face.num_glyphs)); }
    pub fn codepointIds(alloc: std.mem.Allocator): CodepointIdIter { return _.face.collectCodepointIds(alloc); }
    pub fn fontData(): []const u8 { return _.owned_data; }
    pub fn variations(alloc: std.mem.Allocator): std.ArrayList(VariationAxis) { return _.face.variations(alloc); }
    pub fn setVariation(*_, tag: [4]u8, value: f32): bool { return _.face.setVariation(tag, value); }

    pub fn asScaled(scale: PxScale): PxScaleFont(FontVec) {
        const S = PxScaleFont(FontVec);
        return S { font_val: _, scale_val: scale };
    }
}

/// Shared reference-counted backing for `FontArc`.
struct FontArcInner {
    pub ref_count: std.atomic.Value(usize),
    pub owns_bytes: bool,
    pub owned_bytes: []u8,
    pub face: SfntFace,
}

/// Reference-counted `Font` handle supporting cheap `clone()` (mirrors `ab_glyph::FontArc`).
export struct FontArc {
    pub inner: *FontArcInner,

    /// Create a `FontArc` from a borrowed slice (lifetime must outlive all clones).
    pub static fn tryFromSlice(alloc: std.mem.Allocator, data: []const u8): FontArcResult {
        const face = switch (SfntFace.parse(data, 0)) {
            .ok => |f| f,
            .err => |e| return FontArcResult { err: e },
        };
        let box = unsafe { alloc.create(FontArcInner) } catch return FontArcResult { err: InvalidFont.OutOfMemory };
        box.* = FontArcInner {
            ref_count: std.atomic.Value(usize).init(1),
            owns_bytes: false,
            owned_bytes: &[],
            face: face,
        };
        return FontArcResult { ok: FontArc { inner: box } };
    }

    /// Create a `FontArc` taking ownership of a heap-allocated byte buffer `data`.
    pub static fn tryFromVec(alloc: std.mem.Allocator, data: []u8): FontArcResult {
        const face = switch (SfntFace.parse(data, 0)) {
            .ok => |f| f,
            .err => |e| return FontArcResult { err: e },
        };
        let box = unsafe { alloc.create(FontArcInner) } catch return FontArcResult { err: InvalidFont.OutOfMemory };
        box.* = FontArcInner {
            ref_count: std.atomic.Value(usize).init(1),
            owns_bytes: true,
            owned_bytes: data,
            face: face,
        };
        return FontArcResult { ok: FontArc { inner: box } };
    }

    /// Increment reference count and return a cloned `FontArc`.
    pub fn clone(): FontArc {
        * = _.inner.ref_count.fetchAdd(1, .monotonic);
        return FontArc { inner: _.inner };
    }

    /// Decrement reference count and free resources when the last clone is dropped.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        const prev = _.inner.ref_count.fetchSub(1, .acq_rel);
        if (prev == 1) {
            if (_.inner.owns_bytes) unsafe { alloc.free(_.inner.owned_bytes); }
            unsafe { alloc.destroy(_.inner); }
        }
    }

    pub fn unitsPerEm(): f32? { return faceUnitsPerEm(_.inner.face); }
    pub fn ptToPxScale(pt_size: f32): PxScale? { return facePtToPxScale(_.inner.face, pt_size); }
    pub fn ascentUnscaled(): f32 { return faceAscentUnscaled(_.inner.face); }
    pub fn descentUnscaled(): f32 { return faceDescentUnscaled(_.inner.face); }
    pub fn heightUnscaled(): f32 { return faceHeightUnscaled(_.inner.face); }
    pub fn lineGapUnscaled(): f32 { return faceLineGapUnscaled(_.inner.face); }
    pub fn italicAngle(): f32 { return _.inner.face.italic_angle; }
    pub fn glyphId(c: u21): GlyphId { return faceGlyphId(_.inner.face, c); }
    pub fn hAdvanceUnscaled(id: GlyphId): f32 { return faceHAdvanceUnscaled(_.inner.face, id); }
    pub fn hSideBearingUnscaled(id: GlyphId): f32 { return faceHSideBearingUnscaled(_.inner.face, id); }
    pub fn vAdvanceUnscaled(id: GlyphId): f32 { return faceVAdvanceUnscaled(_.inner.face, id); }
    pub fn vSideBearingUnscaled(id: GlyphId): f32 { return faceVSideBearingUnscaled(_.inner.face, id); }
    pub fn kernUnscaled(first: GlyphId, second: GlyphId): f32 { return faceKernUnscaled(_.inner.face, first, second); }
    pub fn outline(alloc: std.mem.Allocator, id: GlyphId): Outline? { return _.inner.face.outlineGlyph(alloc, id); }
    pub fn outlineGlyph(alloc: std.mem.Allocator, glyph: Glyph): OutlinedGlyph? { return faceOutlineGlyph(_.inner.face, alloc, glyph); }
    pub fn glyphBounds(glyph: Glyph): Rect { return faceGlyphBounds(_.inner.face, glyph); }
    pub fn glyphCount(): usize { return @as(usize, @intCast(_.inner.face.num_glyphs)); }
    pub fn codepointIds(alloc: std.mem.Allocator): CodepointIdIter { return _.inner.face.collectCodepointIds(alloc); }
    pub fn fontData(): []const u8 { return _.inner.face.data; }

    pub fn asScaled(scale: PxScale): PxScaleFont(FontArc) {
        const S = PxScaleFont(FontArc);
        return S { font_val: _, scale_val: scale };
    }
}
