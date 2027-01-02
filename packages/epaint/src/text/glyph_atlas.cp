// packages/epaint/src/text/glyph_atlas.cp — UvRect, GlyphAllocation, SubpixelBin, GlyphAtlas (epaint::text::glyph_atlas)
const std = @import("std");
import { Vec2, vec2 } from "../../../emath/src/index.cp";
import { Color32 } from "../../../ecolor/src/index.cp";
import { ImageDelta, TextOptions } from "../image.cp";
import { TextureAtlas } from "../texture_atlas.cp";
import { FontFamily } from "./font_id.cp";
import { FontPriority } from "./font_definitions.cp";
import { GlyphBitmap } from "./glyph_rasterizer.cp";
import { StyledMetrics } from "./styled_metrics.cp";
import { OwnedList } from "../util.cp";

/// Maximum width or height of a single rasterized glyph in the atlas.
pub const MAX_GLYPH_SIZE: usize = 1024;

/// Where a glyph ended up in the font atlas, in texel UV coordinates.
pub struct UvRect {
    /// X/Y offset for nice rendering (unit: logical points).
    offset: Vec2 = Vec2.ZERO,
    /// Screen size (in logical points) of this glyph.
    size: Vec2 = Vec2.ZERO,
    /// Top-left corner UV in texture (in texels).
    min: [2]u16 = [0, 0],
    /// Bottom-right corner (exclusive, in texels).
    max: [2]u16 = [0, 0],

    pub const ZERO: UvRect = UvRect{
        offset: Vec2.ZERO,
        size: Vec2.ZERO,
        min: [0, 0],
        max: [0, 0],
    };

    pub static fn default(): UvRect {
        return UvRect.ZERO;
    }

    pub fn isNothing(): bool {
        return _.min[0] == _.max[0] && _.min[1] == _.max[1];
    }

    pub fn eq(other: UvRect): bool {
        return _.offset.eq(other.offset)
            && _.size.eq(other.size)
            && _.min[0] == other.min[0]
            && _.min[1] == other.min[1]
            && _.max[0] == other.max[0]
            && _.max[1] == other.max[1];
    }
}

/// Where a glyph is stored in the font atlas.
pub struct GlyphAllocation {
    /// UV rectangle for drawing.
    uv_rect: UvRect = UvRect.ZERO,
    /// True for color glyphs (e.g. emojis) that should not be tinted with text color.
    is_color: bool = false,

    pub const INVISIBLE: GlyphAllocation = GlyphAllocation{
        uv_rect: UvRect.ZERO,
        is_color: false,
    };

    pub static fn default(): GlyphAllocation {
        return GlyphAllocation.INVISIBLE;
    }

    pub fn eq(other: GlyphAllocation): bool {
        return _.uv_rect.eq(other.uv_rect) && _.is_color == other.is_color;
    }
}

/// An outline glyph in the atlas positioned for one shaped glyph.
pub struct OutlineGlyph {
    allocation: GlyphAllocation = GlyphAllocation.INVISIBLE,
    /// Left edge of the glyph's pixel grid, in physical pixels.
    x_px: i32 = 0,
}

/// A glyph from a `GlyphRasterizer`, allocated in the atlas.
pub struct RasterGlyphAllocation {
    allocation: GlyphAllocation,
    advance_px: f32,
}

/// Bin for subpixel horizontal positioning of glyphs (0.0, 0.25, 0.5, 0.75).
pub enum SubpixelBin {
    Zero,
    One,
    Two,
    Three,

    pub static fn default(): SubpixelBin {
        return .Zero;
    }

    /// Return the fractional subpixel offset in `[0.0, 0.75]`.
    pub fn asFloat(): f32 {
        switch (_) {
            .Zero => return 0.0,
            .One => return 0.25,
            .Two => return 0.5,
            .Three => return 0.75,
        }
    }

    pub fn toU8(): u8 {
        switch (_) {
            .Zero => return 0,
            .One => return 1,
            .Two => return 2,
            .Three => return 3,
        }
    }

    pub fn eq(other: SubpixelBin): bool {
        return _ == other;
    }
}

/// Result of binning a floating-point pixel position into an integer pixel + `SubpixelBin`.
pub struct BinnedPos {
    px: i32,
    bin: SubpixelBin,
}

/// Bin a floating-point pixel position into an integer pixel coordinate and a 4-way subpixel bin.
pub fn binSubpixelPos(pos: f32): BinnedPos {
    const trunc: i32 = pos as i32;
    const fract = pos - f32(trunc);

    if (pos < 0.0) {
        if (fract > -0.125) {
            return BinnedPos{ px: trunc, bin: .Zero };
        } else if (fract > -0.375) {
            return BinnedPos{ px: trunc - 1, bin: .Three };
        } else if (fract > -0.625) {
            return BinnedPos{ px: trunc - 1, bin: .Two };
        } else if (fract > -0.875) {
            return BinnedPos{ px: trunc - 1, bin: .One };
        } else {
            return BinnedPos{ px: trunc - 1, bin: .Zero };
        }
    } else {
        if (fract < 0.125) {
            return BinnedPos{ px: trunc, bin: .Zero };
        } else if (fract < 0.375) {
            return BinnedPos{ px: trunc, bin: .One };
        } else if (fract < 0.625) {
            return BinnedPos{ px: trunc, bin: .Two };
        } else if (fract < 0.875) {
            return BinnedPos{ px: trunc, bin: .Three };
        } else {
            return BinnedPos{ px: trunc + 1, bin: .Zero };
        }
    }
}

/// Cache entry for outline glyphs in `GlyphAtlas`.
struct OutlineGlyphEntry {
    key: u64,
    allocation: GlyphAllocation,
}

/// Cache entry for custom rasterized glyphs in `GlyphAtlas`.
struct RasterGlyphEntry {
    key: u64,
    allocation: RasterGlyphAllocation?,
}

/// The font atlas plus all glyph caches pointing into it.
pub struct GlyphAtlas {
    atlas: TextureAtlas,
    outline_glyphs: OwnedList<OutlineGlyphEntry> = OwnedList<OutlineGlyphEntry>.init(),
    raster_glyphs: OwnedList<RasterGlyphEntry> = OwnedList<RasterGlyphEntry>.init(),

    /// Create a new `GlyphAtlas` with width up to `max_texture_side` (default 2048) and initial height 32.
    pub static fn new(alloc: std.mem.Allocator, max_texture_side: usize, text_options: TextOptions): GlyphAtlas! {
        const clamped_w = @min(@max(max_texture_side, 256), 16 * 1024);
        const atlas_sz: [2]usize = [clamped_w, 32];
        const atlas = TextureAtlas.new(alloc, atlas_sz, text_options)?;
        return GlyphAtlas{
            atlas: atlas,
            outline_glyphs: OwnedList<OutlineGlyphEntry>.init(),
            raster_glyphs: OwnedList<RasterGlyphEntry>.init(),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.atlas.deinit(alloc);
        _.outline_glyphs.deinit(alloc);
        _.raster_glyphs.deinit(alloc);
    }

    pub fn options(): TextOptions {
        return _.atlas.getOptions();
    }

    pub fn getAtlas(*_): *const TextureAtlas! {
        return &_.atlas;
    }

    pub fn takeDelta(*_, alloc: std.mem.Allocator): (ImageDelta?)! {
        return _.atlas.takeDelta(alloc);
    }

    pub fn fillRatio(): f32 {
        return _.atlas.fillRatio();
    }

    /// Clear all cached glyph entries and recreate a fresh empty atlas of the same width.
    pub fn clear(*_, alloc: std.mem.Allocator): ! {
        const w = _.atlas.resolution()[0];
        const opts = _.atlas.getOptions();
        _.atlas.deinit(alloc);
        const clear_sz: [2]usize = [w, 32];
        _.atlas = TextureAtlas.new(alloc, clear_sz, opts)?;
        _.outline_glyphs.clearRetainingCapacity();
        _.raster_glyphs.clearRetainingCapacity();
    }

    /// Look up a cached outline glyph allocation by key.
    pub fn getOutlineGlyph(key: u64): GlyphAllocation? {
        for (entry of _.outline_glyphs.items) {
            if (entry.key == key) return entry.allocation;
        }
        return null;
    }

    /// Insert a cached outline glyph allocation.
    pub fn putOutlineGlyph(*_, alloc: std.mem.Allocator, key: u64, allocation: GlyphAllocation): ! {
        _.outline_glyphs.append(alloc, OutlineGlyphEntry{ key: key, allocation: allocation })?;
    }

    /// Blit a `GlyphBitmap` into the underlying `TextureAtlas` and return its `GlyphAllocation`.
    pub fn allocateBitmap(
        *_,
        alloc: std.mem.Allocator,
        bitmap: *const GlyphBitmap,
        pixels_per_point: f32,
        y_offset_in_points: f32,
    ): GlyphAllocation! {
        const w = bitmap.image.width();
        const h = bitmap.image.height();
        if (w == 0 || h == 0 || w > MAX_GLYPH_SIZE || h > MAX_GLYPH_SIZE) {
            return GlyphAllocation.INVISIBLE;
        }

        const pos = _.atlas.allocate(alloc, w, h)?;
        const tf = _.atlas.getOptions().color_transfer_function;
        let img = _.atlas.getImageMut();

        for (y of 0..h) {
            const yu = usize(y);
            for (x of 0..w) {
                const xu = usize(x);
                const src = bitmap.image.getPixel(xu, yu);
                const dst = if (bitmap.is_color) src else tf.toAtlasColor(src);
                img.setPixel(pos[0] + xu, pos[1] + yu, dst);
            }
        }

        const inv_ppp = 1.0 / pixels_per_point;
        const uv_rect = UvRect{
            offset: vec2(bitmap.offset_px.x * inv_ppp, bitmap.offset_px.y * inv_ppp + y_offset_in_points),
            size: vec2(@as(f32, @floatFromInt(w)) * inv_ppp, @as(f32, @floatFromInt(h)) * inv_ppp),
            min: [u16(pos[0]), u16(pos[1])],
            max: [u16(pos[0] + w), u16(pos[1] + h)],
        };

        return GlyphAllocation{
            uv_rect: uv_rect,
            is_color: bitmap.is_color,
        };
    }

    /// Compute a stable 64-bit hash key for an outline glyph lookup.
    pub static fn makeOutlineKey(face_key: u64, glyph_id: u32, metrics: StyledMetrics, bin: SubpixelBin): u64 {
        let h: u64 = 14695981039346656037;
        h ^= face_key;
        h *%= 1099511628211;
        h ^= u64(glyph_id);
        h *%= 1099511628211;
        h ^= u64(@as(u32, @bitCast(metrics.pixels_per_point)));
        h *%= 1099511628211;
        h ^= u64(@as(u32, @bitCast(metrics.scale)));
        h *%= 1099511628211;
        h ^= u64(bin.toU8());
        h *%= 1099511628211;
        h ^= metrics.location_hash.value;
        return h;
    }

    /// Compute a stable 64-bit hash key for a custom rasterizer glyph lookup.
    pub static fn makeRasterKey(priority: FontPriority, cluster: []const u8, family: FontFamily, pixels_per_point: f32, font_size: f32): u64 {
        let h: u64 = 14695981039346656037;
        h ^= if (priority == .Highest) 1 else 2;
        h *%= 1099511628211;
        for (b of cluster) {
            h ^= u64(b);
            h *%= 1099511628211;
        }
        h ^= family.hash();
        h *%= 1099511628211;
        h ^= u64(@as(u32, @bitCast(pixels_per_point)));
        h *%= 1099511628211;
        h ^= u64(@as(u32, @bitCast(font_size)));
        return h;
    }
}
