// packages/epaint/src/text/fonts.cp — High-level Fonts & FontsView API with per-viewport GalleyCache (epaint::text::fonts)
const std = @import("std");
import { Color32 } from "../../../ecolor/src/index.cp";
import { ColorImage, ImageDelta, TextOptions } from "../image.cp";
import { TextureAtlas } from "../texture_atlas.cp";
import { FontFamily, FontId } from "./font_id.cp";
import { FontDefinitions, FontInsert } from "./font_definitions.cp";
import { FontProvider } from "./font_provider.cp";
import { GlyphRasterizer } from "./glyph_rasterizer.cp";
import { LayoutJob } from "./layout_job.cp";
import { Galley } from "./galley.cp";
import { GalleyCache, ViewportKey, MissingGlyphPolicy } from "./galley_cache.cp";
import { FontsImpl } from "./fonts_impl.cp";
import { layout } from "./text_layout.cp";
import { OwnedList } from "../util.cp";

struct ViewportCacheEntry {
    key: ViewportKey,
    cache: GalleyCache,
    used_since_begin_pass: bool = false,
}

/// The top-level font manager used by `epaint`.
///
/// Shares font faces and the glyph atlas across all viewports while maintaining
/// independent per-viewport `GalleyCache` instances.
pub struct Fonts {
    fonts: FontsImpl,
    viewport_caches: OwnedList<ViewportCacheEntry> = OwnedList<ViewportCacheEntry>.init(),

    /// Create a new `Fonts` instance.
    pub static fn new(
        alloc: std.mem.Allocator,
        pixels_per_point: f32,
        max_texture_side: usize,
        text_options: TextOptions,
        definitions: FontDefinitions,
    ): Fonts! {
        const impl_val = FontsImpl.new(alloc, pixels_per_point, max_texture_side, text_options, definitions)?;
        return Fonts{
            fonts: impl_val,
            viewport_caches: OwnedList<ViewportCacheEntry>.init(),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.fonts.deinit(alloc);
        for (*vc of _.viewport_caches.items) {
            vc.cache.deinit(alloc);
        }
        _.viewport_caches.deinit(alloc);
    }

    pub fn addGlyphRasterizer(*_, alloc: std.mem.Allocator, rasterizer: GlyphRasterizer): bool! {
        const changed = _.fonts.addGlyphRasterizer(alloc, rasterizer)?;
        if (changed) {
            _.clearAllGalleyCaches(alloc);
        }
        return changed;
    }

    pub fn setGlyphRasterizers(*_, alloc: std.mem.Allocator, list: []const GlyphRasterizer): ! {
        _.fonts.setGlyphRasterizers(alloc, list)?;
        _.clearAllGalleyCaches(alloc);
    }

    pub fn addFontProvider(*_, alloc: std.mem.Allocator, provider: FontProvider): ! {
        _.fonts.addFontProvider(alloc, provider)?;
    }

    pub fn discoveredFonts(): []const FontInsert {
        return _.fonts.discoveredFonts();
    }

    pub fn setMissingGlyphPolicy(*_, alloc: std.mem.Allocator, policy: MissingGlyphPolicy) {
        if (_.fonts.missing_glyph_policy != policy) {
            _.fonts.missing_glyph_policy = policy;
            _.clearAllGalleyCaches(alloc);
        }
    }

    pub fn missingGlyphPolicy(): MissingGlyphPolicy {
        return _.fonts.missing_glyph_policy;
    }

    /// Begin a new viewport pass: reacts to `TextOptions` changes, clears atlas if >80% full,
    /// and flushes unused cached galleys for `viewport_key`.
    pub fn beginPass(*_, alloc: std.mem.Allocator, pixels_per_point: f32, text_options: TextOptions, viewport_key: ViewportKey): ! {
        if (!_.fonts.options().eq(text_options)) {
            _.fonts.setOptions(alloc, text_options)?;
            _.clearAllGalleyCaches(alloc);
        } else if (_.fonts.getPixelsPerPoint() != pixels_per_point) {
            _.fonts.setPixelsPerPoint(alloc, pixels_per_point)?;
            _.clearAllGalleyCaches(alloc);
        } else if (_.fonts.fillRatio() > 0.8) {
            _.fonts.clearAtlas(alloc)?;
            _.clearAllGalleyCaches(alloc);
        }

        const vc = _.getOrCreateViewportCache(alloc, viewport_key)?;
        vc.cache.flushCache(alloc);
        vc.used_since_begin_pass = false;
    }

    pub fn usedSinceBeginPass(viewport_key: ViewportKey): bool {
        for (vc of _.viewport_caches.items) {
            if (vc.key.eq(viewport_key)) return vc.used_since_begin_pass;
        }
        return false;
    }

    /// Take pending font atlas texture delta since last call.
    pub fn fontImageDelta(*_, alloc: std.mem.Allocator): (ImageDelta?)! {
        return _.fonts.takeDelta(alloc);
    }

    pub fn options(): TextOptions {
        return _.fonts.options();
    }

    pub fn textureAtlas(*_): *const TextureAtlas! {
        return _.fonts.textureAtlas();
    }

    pub fn fontImageResolution(*_): [2]usize {
        return _.fonts.textureAtlas().resolution();
    }

    pub fn hasGlyph(*_, alloc: std.mem.Allocator, font_id: FontId, c: u21): bool! {
        return _.fonts.hasGlyph(alloc, font_id.family, c);
    }

    pub fn hasGlyphs(*_, alloc: std.mem.Allocator, font_id: FontId, text: []const u8): bool! {
        return _.fonts.hasGlyphs(alloc, font_id.family, text);
    }

    pub fn glyphWidth(*_, alloc: std.mem.Allocator, font_id: FontId, c: u21): f32! {
        return _.fonts.glyphWidth(alloc, font_id, c);
    }

    pub fn rowHeight(*_, alloc: std.mem.Allocator, font_id: FontId): f32! {
        return _.fonts.rowHeight(alloc, font_id);
    }

    /// Lay out a `LayoutJob` with caching for `viewport_key`.
    pub fn layoutJob(*_, alloc: std.mem.Allocator, viewport_key: ViewportKey, job: LayoutJob): (*const Galley)! {
        const vc = _.getOrCreateViewportCache(alloc, viewport_key)?;
        vc.used_since_begin_pass = true;
        if (cached := vc.cache.get(&job)) {
            let owned = LayoutJob{
                text: job.text,
                sections: job.sections,
                wrap: job.wrap,
                first_row_min_height: job.first_row_min_height,
                break_on_newline: job.break_on_newline,
                halign: job.halign,
                justify: job.justify,
                round_output_to_gui: job.round_output_to_gui,
            };
            owned.deinit(alloc);
            return cached;
        }
        const g = layout(alloc, &_.fonts, job)?;
        return vc.cache.insert(alloc, g);
    }

    /// Lay out plain single-format text with wrapping at `wrap_width`.
    pub fn layoutSimple(
        *_,
        alloc: std.mem.Allocator,
        viewport_key: ViewportKey,
        text_in: []const u8,
        font_id: FontId,
        color: Color32,
        wrap_width: f32,
    ): (*const Galley)! {
        const job = LayoutJob.simple(alloc, text_in, font_id, color, wrap_width)?;
        return _.layoutJob(alloc, viewport_key, job);
    }

    /// Lay out plain single-format text without line wrapping.
    pub fn layoutNoWrap(
        *_,
        alloc: std.mem.Allocator,
        viewport_key: ViewportKey,
        text_in: []const u8,
        font_id: FontId,
        color: Color32,
    ): (*const Galley)! {
        return _.layoutSimple(alloc, viewport_key, text_in, font_id, color, std.math.inf(f32));
    }

    /// Create a scoped `FontsView` bound to `viewport_key`.
    pub fn view(*_, viewport_key: ViewportKey): FontsView {
        return FontsView{
            fonts: _,
            viewport_key: viewport_key,
        };
    }

    fn clearAllGalleyCaches(*_, alloc: std.mem.Allocator) {
        for (*vc of _.viewport_caches.items) {
            vc.cache.clear(alloc);
        }
    }

    fn getOrCreateViewportCache(*_, alloc: std.mem.Allocator, key: ViewportKey): (*ViewportCacheEntry)! {
        for (i of 0.._.viewport_caches.items.len) {
            if (_.viewport_caches.items[i].key.eq(key)) {
                return &_.viewport_caches.items[i];
            }
        }
        _.viewport_caches.append(alloc, ViewportCacheEntry{
            key: key,
            cache: GalleyCache.default(),
            used_since_begin_pass: false,
        })?;
        return &_.viewport_caches.items[_.viewport_caches.items.len - 1];
    }
}

/// Scoped view into `Fonts` bound to a specific `ViewportKey`.
pub struct FontsView {
    fonts: *Fonts,
    viewport_key: ViewportKey = ViewportKey.DEFAULT,

    pub fn layoutJob(*_, alloc: std.mem.Allocator, job: LayoutJob): (*const Galley)! {
        return _.fonts.layoutJob(alloc, _.viewport_key, job);
    }

    pub fn layoutSimple(
        *_,
        alloc: std.mem.Allocator,
        text_in: []const u8,
        font_id: FontId,
        color: Color32,
        wrap_width: f32,
    ): (*const Galley)! {
        return _.fonts.layoutSimple(alloc, _.viewport_key, text_in, font_id, color, wrap_width);
    }

    pub fn layoutNoWrap(
        *_,
        alloc: std.mem.Allocator,
        text_in: []const u8,
        font_id: FontId,
        color: Color32,
    ): (*const Galley)! {
        return _.fonts.layoutNoWrap(alloc, _.viewport_key, text_in, font_id, color);
    }

    pub fn rowHeight(*_, alloc: std.mem.Allocator, font_id: FontId): f32! {
        return _.fonts.rowHeight(alloc, font_id);
    }

    pub fn glyphWidth(*_, alloc: std.mem.Allocator, font_id: FontId, c: u21): f32! {
        return _.fonts.glyphWidth(alloc, font_id, c);
    }

    pub fn hasGlyph(*_, alloc: std.mem.Allocator, font_id: FontId, c: u21): bool! {
        return _.fonts.hasGlyph(alloc, font_id, c);
    }
}
