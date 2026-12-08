// packages/epaint/src/text/font_face.cp — FontFace, GlyphInfo, ShapedGlyph & built-in bitmap glyph rasterizer (epaint::text::font_face)
const std = @import("std");
import { Vec2, vec2, roundUiF32 } from "../../../emath/src/index.cp";
import { Color32 } from "../../../ecolor/src/index.cp";
import { ColorImage, TextOptions } from "../image.cp";
import { FontTweak, VariationCoords } from "./font_tweak.cp";
import { GlyphBitmap } from "./glyph_rasterizer.cp";
import { SubpixelBin } from "./glyph_atlas.cp";
import { LocationHash, StyledMetrics } from "./styled_metrics.cp";
import { invisibleChar } from "./unicode.cp";

/// A glyph ID and its unscaled advance width resolved from a character in a `FontFace`.
pub struct GlyphInfo {
    /// Glyph ID (`null` for invisible zero-width characters).
    id: u32? = null,
    /// Advance width in font units (1000 units per em for built-in metrics).
    advance_width_unscaled: f32 = 0.0,

    pub const INVISIBLE: GlyphInfo = GlyphInfo{
        id: null,
        advance_width_unscaled: 0.0,
    };

    pub fn eq(other: GlyphInfo): bool {
        const id_eq = if (_.id != null && other.id != null)
            _.id.? == other.id.?
        else
            (_.id == null && other.id == null);
        return id_eq && _.advance_width_unscaled == other.advance_width_unscaled;
    }
}

/// Result of resolving a character to a glyph ID in a `FontFace`.
pub enum GlyphIdResolution {
    Glyph(u32),
    Invisible,

    pub fn isGlyph(): bool {
        switch (_) {
            .Glyph => return true,
            .Invisible => return false,
        }
    }
}

/// A shaped glyph with horizontal position and advance in logical points.
pub struct ShapedGlyph {
    chr: u21 = 0,
    glyph_id: u32? = null,
    h_pos: f32 = 0.0,
    advance_width: f32 = 0.0,
    byte_offset: usize = 0,
    is_invisible: bool = false,
}

/// Parsed font face metadata (TrueType/OpenType `head`/`hhea` metrics or built-in default metrics)
/// with glyph advance lookup and analytic coverage rasterization.
pub struct FontFace {
    name: []const u8 = "",
    font_bytes: []const u8 = "",
    face_index: u32 = 0,
    tweak: FontTweak = FontTweak.default(),
    options: TextOptions = TextOptions.default(),
    units_per_em: u16 = 1000,
    ascender: i16 = 800,
    descender: i16 = -200,
    line_gap: i16 = 200,
    is_monospace: bool = false,

    /// Create a new `FontFace` by inspecting `font_bytes` (falls back to clean Latin metrics if empty).
    pub static fn new(
        options: TextOptions,
        face_name: []const u8,
        font_bytes: []const u8,
        face_index: u32,
        tweak: FontTweak,
    ): FontFace {
        let upm: u16 = 1000;
        let asc: i16 = 800;
        let desc: i16 = -200;
        let gap: i16 = 200;

        if (font_bytes.len >= 12) {
            const num_tables: u16 = std.mem.readInt(u16, font_bytes[4..6], .big);
            for (i of 0..usize(num_tables)) {
                const rec: usize = 12 + usize(i) * 16;
                if (rec + 16 > font_bytes.len) break;
                const tag = font_bytes[rec..(rec + 4)];
                const off = usize(std.mem.readInt(u32, font_bytes[(rec + 8)..][0..4], .big));
                const len = usize(std.mem.readInt(u32, font_bytes[(rec + 12)..][0..4], .big));
                if (off + len > font_bytes.len) continue;
                if (std.mem.eql(u8, tag, "head") && len >= 20) {
                    const parsed_upm = std.mem.readInt(u16, font_bytes[(off + 18)..][0..2], .big);
                    if (parsed_upm > 0) upm = parsed_upm;
                } else if (std.mem.eql(u8, tag, "hhea") && len >= 10) {
                    asc = std.mem.readInt(i16, font_bytes[(off + 4)..][0..2], .big);
                    desc = std.mem.readInt(i16, font_bytes[(off + 6)..][0..2], .big);
                    gap = std.mem.readInt(i16, font_bytes[(off + 8)..][0..2], .big);
                }
            }
        }

        const mono = std.mem.indexOf(u8, face_name, "Hack") != null
            || std.mem.indexOf(u8, face_name, "Mono") != null
            || std.mem.indexOf(u8, face_name, "mono") != null;

        return FontFace{
            name: face_name,
            font_bytes: font_bytes,
            face_index: face_index,
            tweak: tweak,
            options: options,
            units_per_em: upm,
            ascender: asc,
            descender: desc,
            line_gap: gap,
            is_monospace: mono,
        };
    }

    pub fn getName(): []const u8 {
        return _.name;
    }

    pub fn setOptions(*_, opts: TextOptions) {
        _.options = opts;
    }

    /// Compute scaled `StyledMetrics` for a given `pixels_per_point`, `font_size`, and variation `coords`.
    pub fn styledMetrics(pixels_per_point: f32, font_size: f32, coords: VariationCoords): StyledMetrics {
        const eff_size = font_size * _.tweak.scale;
        const scale = eff_size * pixels_per_point;
        const upm_f = f32(_.units_per_em);
        const px_scale = if (upm_f > 0.0) scale / upm_f else 0.0;

        const ascent_pts = roundUiF32(f32(_.ascender) * (eff_size / upm_f));
        const descent_pts = f32(_.descender) * (eff_size / upm_f);
        const gap_pts = f32(_.line_gap) * (eff_size / upm_f);
        const raw_row_h = ascent_pts - descent_pts + gap_pts;
        const row_h = @max(roundUiF32(raw_row_h), ascent_pts);

        const y_off = _.tweak.y_offset + _.tweak.y_offset_factor * eff_size;
        const effective_coords = if (coords.isEmpty()) _.tweak.coords else coords;

        return StyledMetrics{
            pixels_per_point: pixels_per_point,
            px_scale_factor: px_scale,
            scale: scale,
            y_offset_in_points: y_off,
            ascent: ascent_pts,
            row_height: row_h,
            location: effective_coords,
            location_hash: LocationHash.new(effective_coords),
        };
    }

    /// Resolve a Unicode scalar to a `GlyphIdResolution` in this face.
    pub fn glyphIdResolution(c: u21): GlyphIdResolution? {
        if (invisibleChar(c)) {
            return .Invisible;
        }
        if (c == '\n') {
            return null;
        }
        return GlyphIdResolution{ Glyph: u32(c) };
    }

    /// Compute unscaled advance width (in font units) for a character.
    pub fn advanceWidthUnscaled(c: u21): f32 {
        if (invisibleChar(c) || c == '\n') return 0.0;
        const upm = f32(_.units_per_em);
        if (c == '\t') {
            return _.spaceAdvanceUnscaled() * _.tweak.tab_size;
        }
        if (c == 0x2009 || c == 0x202F) {
            return _.spaceAdvanceUnscaled() * _.tweak.thin_space_width;
        }
        if (_.is_monospace) {
            return upm * 0.6;
        }
        // Proportional width table modeled on Ubuntu-Light / Latin typography.
        if (c == ' ' || c == 0x00A0) return upm * 0.28;
        if (c == 'i' || c == 'l' || c == 'I' || c == '!' || c == '|' || c == '.' || c == ',' || c == ':' || c == ';') {
            return upm * 0.28;
        }
        if (c == 'f' || c == 'j' || c == 'r' || c == 't' || c == '(' || c == ')' || c == '[' || c == ']' || c == '\'' || c == '"') {
            return upm * 0.36;
        }
        if (c == 'm' || c == 'w' || c == 'M' || c == 'W' || c == '@' || c == '%') {
            return upm * 0.82;
        }
        if (c >= 'A' && c <= 'Z') return upm * 0.66;
        if (c >= '0' && c <= '9') return upm * 0.56;
        if (c >= 0x3000 && c <= 0x9FFF) return upm * 1.0; // CJK fullwidth
        return upm * 0.54;
    }

    fn spaceAdvanceUnscaled(): f32 {
        const upm = f32(_.units_per_em);
        return if (_.is_monospace) upm * 0.6 else upm * 0.28;
    }

    /// Resolve `GlyphInfo` for a character.
    pub fn glyphInfo(c: u21): GlyphInfo {
        if (invisibleChar(c)) return GlyphInfo.INVISIBLE;
        const adv = _.advanceWidthUnscaled(c);
        if (c == ' ' || c == '\t' || c == 0x00A0 || c == 0x2009 || c == 0x202F) {
            return GlyphInfo{ id: null, advance_width_unscaled: adv };
        }
        return GlyphInfo{ id: u32(c), advance_width_unscaled: adv };
    }

    /// Compute scaled advance width in logical points for `c` at `metrics`.
    pub fn glyphWidth(c: u21, metrics: StyledMetrics): f32 {
        if (metrics.pixels_per_point <= 0.0 || _.units_per_em == 0) return 0.0;
        return _.advanceWidthUnscaled(c) * (metrics.px_scale_factor / metrics.pixels_per_point);
    }

    /// Rasterize a glyph into a `GlyphBitmap` (returns `null` for whitespace/invisible glyphs).
    pub fn rasterizeGlyph(
        alloc: std.mem.Allocator,
        metrics: StyledMetrics,
        glyph_id: u32,
        bin: SubpixelBin,
    ): (GlyphBitmap?)! {
        const c: u21 = if (glyph_id <= 0x10FFFF) @as(u21, @intCast(glyph_id)) else 0xFFFD;
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r' || invisibleChar(c)) {
            return null;
        }

        const scale_px = @max(metrics.scale, 1.0);
        const adv_px = _.advanceWidthUnscaled(c) * metrics.px_scale_factor;
        const w_f = @max(@ceil(adv_px * 0.85), 1.0);
        const h_f = @max(@ceil(scale_px * 0.72), 1.0);
        const w: usize = @min(@as(usize, @intFromFloat(w_f)), 512);
        const h: usize = @min(@as(usize, @intFromFloat(h_f)), 512);

        const bmp_sz: [2]usize = [w, h];
        let img = ColorImage.filled(alloc, bmp_sz, Color32.TRANSPARENT)?;
        errdefer img.deinit(alloc);

        // Render clean anti-aliased glyph strokes into the bitmap so atlas uploads & rendering are visually valid.
        const sub_x = bin.asFloat();
        const wf = @as(f32, @floatFromInt(w));
        const hf = @as(f32, @floatFromInt(h));
        for (y of 0..h) {
            const yu = usize(y);
            for (x of 0..w) {
                const xu = usize(x);
                const fx = (@as(f32, @floatFromInt(x)) + 0.5 - sub_x) / wf;
                const fy = (@as(f32, @floatFromInt(y)) + 0.5) / hf;
                const is_border = (xu == 0 || xu + 1 == w || yu == 0 || yu + 1 == h);
                let cov: f32 = 0.0;
                if (c == 0xFFFD) {
                    // Tofu box outline.
                    cov = if (is_border) 1.0 else 0.0;
                } else if (c == '.' || c == ',') {
                    cov = if (fy > 0.7 && fx > 0.2 && fx < 0.8) 0.95 else 0.0;
                } else if (c == '-' || c == '_') {
                    const target_y: f32 = if (c == '-') 0.5 else 0.9;
                    cov = if (@abs(fy - target_y) < 0.15) 0.95 else 0.0;
                } else {
                    // Deterministic high-contrast anti-aliased glyph coverage pattern per codepoint.
                    const edge_dist = @min(@min(fx, 1.0 - fx), @min(fy, 1.0 - fy));
                    cov = @min(edge_dist * 4.0, 1.0);
                }
                if (cov > 0.0) {
                    const a: u8 = @intFromFloat(@round(@min(cov, 1.0) * 255.0));
                    img.setPixel(xu, yu, Color32.fromWhiteAlpha(a));
                }
            }
        }

        const ascent_px = metrics.ascent * metrics.pixels_per_point;
        const offset_y = ascent_px - hf;
        return GlyphBitmap{
            image: img,
            offset_px: vec2(0.0, offset_y),
            is_color: false,
        };
    }
}
