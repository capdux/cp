// packages/epaint/src/text/fonts_impl.cp — Core font resolution, glyph rasterization & atlas management (epaint::text::fonts)
const std = @import("std");
import { roundUiF32 } from "../../../emath/src/index.cp";
import { ImageDelta, TextOptions } from "../image.cp";
import { TextureAtlas } from "../texture_atlas.cp";
import { FontFamily, FontId } from "./font_id.cp";
import { FontDefinitions, FontInsert, FontPriority } from "./font_definitions.cp";
import { VariationCoords } from "./font_tweak.cp";
import { StyledMetrics } from "./styled_metrics.cp";
import { FaceStore, FontFaceKey } from "./face_store.cp";
import { FontProvider, FontProviders } from "./font_provider.cp";
import { Family, FamilyKey } from "./family.cp";
import { GlyphRasterizer, GlyphRasterizerRequest } from "./glyph_rasterizer.cp";
import { GlyphAtlas, GlyphAllocation, OutlineGlyph, SubpixelBin, binSubpixelPos } from "./glyph_atlas.cp";
import { MissingGlyphPolicy } from "./galley_cache.cp";
import { nextCodepoint } from "./unicode.cp";
import { OwnedList } from "../util.cp";

/// Core font state shared across all viewports (faces, families, glyph atlas, custom rasterizers).
pub struct FontsImpl {
    definitions: FontDefinitions,
    faces: FaceStore,
    providers: FontProviders,
    families: OwnedList<Family> = OwnedList<Family>.init(),
    glyphs: GlyphAtlas,
    rasterizers: OwnedList<GlyphRasterizer> = OwnedList<GlyphRasterizer>.init(),
    missing_glyph_policy: MissingGlyphPolicy = .Tofu,
    pixels_per_point: f32 = 1.0,
    max_texture_side: usize = 2048,

    /// Create a new `FontsImpl` from `TextOptions` and `FontDefinitions`.
    pub static fn new(
        alloc: std.mem.Allocator,
        pixels_per_point: f32,
        max_texture_side: usize,
        text_options: TextOptions,
        definitions: FontDefinitions,
    ): FontsImpl! {
        let faces = FaceStore.new(text_options);
        errdefer faces.deinit(alloc);
        let providers = FontProviders.default();
        errdefer providers.deinit(alloc);
        let glyphs = GlyphAtlas.new(alloc, max_texture_side, text_options)?;
        errdefer glyphs.deinit(alloc);

        let impl_val = FontsImpl{
            definitions: definitions,
            faces: faces,
            providers: providers,
            families: OwnedList<Family>.init(),
            glyphs: glyphs,
            rasterizers: OwnedList<GlyphRasterizer>.init(),
            missing_glyph_policy: .Tofu,
            pixels_per_point: pixels_per_point,
            max_texture_side: max_texture_side,
        };
        errdefer impl_val.deinit(alloc);

        // Pre-initialize all configured families in `definitions`.
        for (fam_list of impl_val.definitions.families.items) {
            const fam = Family.new(alloc, fam_list.family, &impl_val.definitions, &impl_val.faces, &impl_val.providers)?;
            impl_val.families.append(alloc, fam)?;
        }
        return impl_val;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.definitions.deinit(alloc);
        _.faces.deinit(alloc);
        _.providers.deinit(alloc);
        for (*fam of _.families.items) {
            fam.deinit(alloc);
        }
        _.families.deinit(alloc);
        _.glyphs.deinit(alloc);
        _.rasterizers.deinit(alloc);
    }

    pub fn options(): TextOptions {
        return _.glyphs.options();
    }

    pub fn setOptions(*_, alloc: std.mem.Allocator, opts: TextOptions): ! {
        _.faces.setOptions(opts);
        _.glyphs.deinit(alloc);
        _.glyphs = GlyphAtlas.new(alloc, _.max_texture_side, opts)?;
    }

    pub fn setPixelsPerPoint(*_, alloc: std.mem.Allocator, ppp: f32): ! {
        if (_.pixels_per_point != ppp && ppp > 0.0) {
            _.pixels_per_point = ppp;
            _.glyphs.clear(alloc)?;
        }
    }

    pub fn getPixelsPerPoint(): f32 {
        return _.pixels_per_point;
    }

    pub fn addGlyphRasterizer(*_, alloc: std.mem.Allocator, rasterizer: GlyphRasterizer): bool! {
        return rasterizer.insertInto(alloc, &_.rasterizers);
    }

    pub fn setGlyphRasterizers(*_, alloc: std.mem.Allocator, list: []const GlyphRasterizer): ! {
        _.rasterizers.clearRetainingCapacity();
        _.rasterizers.appendSlice(alloc, list)?;
    }

    pub fn addFontProvider(*_, alloc: std.mem.Allocator, provider: FontProvider): ! {
        _.providers.addProvider(alloc, provider)?;
    }

    pub fn discoveredFonts(): []const FontInsert {
        return _.providers.discoveredFonts();
    }

    pub fn textureAtlas(*_): *const TextureAtlas! {
        return _.glyphs.getAtlas();
    }

    pub fn takeDelta(*_, alloc: std.mem.Allocator): (ImageDelta?)! {
        return _.glyphs.takeDelta(alloc);
    }

    pub fn fillRatio(): f32 {
        return _.glyphs.fillRatio();
    }

    pub fn clearAtlas(*_, alloc: std.mem.Allocator): ! {
        _.glyphs.clear(alloc)?;
    }

    /// Find or lazily create the `FamilyKey` for `family`.
    pub fn familyKey(*_, alloc: std.mem.Allocator, family: FontFamily): FamilyKey! {
        for (i of 0.._.families.items.len) {
            if (_.families.items[i].getFamily().eq(family)) {
                return FamilyKey.new(usize(i));
            }
        }
        const fam = Family.new(alloc, family, &_.definitions, &_.faces, &_.providers)?;
        const idx = _.families.items.len;
        _.families.append(alloc, fam)?;
        return FamilyKey.new(idx);
    }

    /// Compute `StyledMetrics` for a `FontId` and variation `coords`.
    pub fn styledMetrics(*_, alloc: std.mem.Allocator, font_id: FontId, coords: VariationCoords): StyledMetrics! {
        const fkey = _.familyKey(alloc, font_id.family)?;
        if (primary := _.families.items[fkey.index].primary()) {
            if (face := _.faces.get(primary)) {
                return face.styledMetrics(_.pixels_per_point, font_id.size, coords);
            }
        }
        return StyledMetrics.withoutFont(_.pixels_per_point, font_id.size);
    }

    /// Row height in logical points for `font_id`.
    pub fn rowHeight(*_, alloc: std.mem.Allocator, font_id: FontId): f32! {
        const m = _.styledMetrics(alloc, font_id, VariationCoords.default())?;
        return m.row_height;
    }

    /// Ascent in logical points for `font_id`.
    pub fn ascent(*_, alloc: std.mem.Allocator, font_id: FontId): f32! {
        const m = _.styledMetrics(alloc, font_id, VariationCoords.default())?;
        return m.ascent;
    }

    /// Advance width of a single character `c` in `font_id`.
    pub fn glyphWidth(*_, alloc: std.mem.Allocator, font_id: FontId, c: u21): f32! {
        const fkey = _.familyKey(alloc, font_id.family)?;
        const face_key = _.families.items[fkey.index].resolve(alloc, &_.faces, &_.providers, c)?;
        if (face := _.faces.get(face_key)) {
            const m = face.styledMetrics(_.pixels_per_point, font_id.size, VariationCoords.default());
            return face.glyphWidth(c, m);
        }
        return roundUiF32(font_id.size * 0.55);
    }

    /// Whether the installed fonts for `family` contain a glyph for `c`.
    pub fn hasGlyph(*_, alloc: std.mem.Allocator, family: FontFamily, c: u21): bool! {
        const fkey = _.familyKey(alloc, family)?;
        const face_key = _.families.items[fkey.index].resolve(alloc, &_.faces, &_.providers, c)?;
        if (face := _.faces.get(face_key)) {
            return face.glyphIdResolution(c) != null;
        }
        return false;
    }

    /// Whether the installed fonts for `family` contain glyphs for every character in `text`.
    pub fn hasGlyphs(*_, alloc: std.mem.Allocator, family: FontFamily, text: []const u8): bool! {
        let idx: usize = 0;
        while (cp := nextCodepoint(text, &idx)) {
            if (!_.hasGlyph(alloc, family, cp)?) return false;
        }
        return true;
    }

    /// Resolve, rasterize (on cache miss), and allocate a glyph in the atlas.
    pub fn allocateGlyph(
        *_,
        alloc: std.mem.Allocator,
        font_id: FontId,
        coords: VariationCoords,
        c: u21,
        h_pos_px: f32,
    ): OutlineGlyph! {
        const fkey = _.familyKey(alloc, font_id.family)?;
        const face_key = _.families.items[fkey.index].resolve(alloc, &_.faces, &_.providers, c)?;
        const face = _.faces.get(face_key) ?? {
            return OutlineGlyph{
                allocation: GlyphAllocation.INVISIBLE,
                x_px: @as(i32, @intFromFloat(@round(h_pos_px))),
            };
        };
        const metrics = face.styledMetrics(_.pixels_per_point, font_id.size, coords);
        const info = face.glyphInfo(c);
        const gid = info.id ?? {
            return OutlineGlyph{
                allocation: GlyphAllocation.INVISIBLE,
                x_px: @as(i32, @intFromFloat(@round(h_pos_px))),
            };
        };

        const use_subpixel = face.tweak.subpixel_binning ?? _.glyphs.options().subpixel_binning;
        const binned = if (use_subpixel)
            binSubpixelPos(h_pos_px)
        else
            binSubpixelPos(@round(h_pos_px));

        const cache_key = GlyphAtlas.makeOutlineKey(face_key.value, gid, metrics, binned.bin);
        if (cached := _.glyphs.getOutlineGlyph(cache_key)) {
            return OutlineGlyph{
                allocation: cached,
                x_px: binned.px,
            };
        }

        let allocation = GlyphAllocation.INVISIBLE;
        if (bmp := face.rasterizeGlyph(alloc, metrics, gid, binned.bin)?) {
            let bmp_mut = bmp;
            defer bmp_mut.deinit(alloc);
            allocation = _.glyphs.allocateBitmap(alloc, &bmp_mut, metrics.pixels_per_point, metrics.y_offset_in_points)?;
        }
        _.glyphs.putOutlineGlyph(alloc, cache_key, allocation)?;
        return OutlineGlyph{
            allocation: allocation,
            x_px: binned.px,
        };
    }

    /// Try custom `GlyphRasterizer`s of the given priority for a cluster.
    pub fn tryCustomRasterizers(
        *_,
        alloc: std.mem.Allocator,
        priority: FontPriority,
        cluster: []const u8,
        font_id: FontId,
        subpixel_offset_px: f32,
    ): (GlyphAllocation?)! {
        const req = GlyphRasterizerRequest{
            cluster: cluster,
            family: font_id.family,
            font_size_px: font_id.size * _.pixels_per_point,
            subpixel_offset_px: subpixel_offset_px,
        };
        for (r of _.rasterizers.items) {
            if (r.priority == priority) {
                if (res := r.rasterize(alloc, &req)) {
                    let res_mut = res;
                    defer res_mut.deinit(alloc);
                    return _.glyphs.allocateBitmap(alloc, &res_mut.bitmap, _.pixels_per_point, 0.0)?;
                }
            }
        }
        return null;
    }
}
