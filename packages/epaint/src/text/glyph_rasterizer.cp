// packages/epaint/src/text/glyph_rasterizer.cp — Custom glyph rasterizer interface & emoji presentation detection (epaint::text::glyph_rasterizer)
const std = @import("std");
import { Vec2 } from "../../../emath/src/index.cp";
import { ColorImage } from "../image.cp";
import { FontFamily } from "./font_id.cp";
import { FontPriority } from "./font_definitions.cp";
import { nextCodepoint } from "./unicode.cp";
import { OwnedList } from "../util.cp";

/// Input request to a `GlyphRasterizer`.
pub struct GlyphRasterizerRequest {
    /// The grapheme cluster to rasterize.
    cluster: []const u8,
    /// The requested font family.
    family: FontFamily,
    /// Requested font size in physical pixels.
    font_size_px: f32,
    /// Horizontal offset from the pixel grid in physical pixels.
    subpixel_offset_px: f32,
}

/// A glyph bitmap, ready to be copied into the glyph atlas.
pub struct GlyphBitmap {
    /// Pixels in physical pixels (coverage glyphs are white with alpha; color glyphs retain RGB).
    image: ColorImage,
    /// Offset from the glyph origin to the image top-left, in physical pixels.
    offset_px: Vec2 = Vec2.ZERO,
    /// True if this is a color glyph (e.g. emoji) that must not be tinted with text color.
    is_color: bool = false,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.image.deinit(alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): GlyphBitmap! {
        return GlyphBitmap{
            image: _.image.clone(alloc)?,
            offset_px: _.offset_px,
            is_color: _.is_color,
        };
    }
}

/// A glyph rasterized by a `GlyphRasterizer`.
pub struct RasterizedGlyph {
    bitmap: GlyphBitmap,
    /// Horizontal advance in physical pixels.
    advance_px: f32 = 0.0,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.bitmap.deinit(alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): RasterizedGlyph! {
        return RasterizedGlyph{
            bitmap: _.bitmap.clone(alloc)?,
            advance_px: _.advance_px,
        };
    }
}

/// Function pointer signature for a custom glyph rasterizer callback.
pub type RasterizeFn = fn (alloc: std.mem.Allocator, req: *const GlyphRasterizerRequest) RasterizedGlyph?;

/// Rasterizes grapheme clusters using a custom backend (e.g. system/browser glyphs or custom icons).
pub struct GlyphRasterizer {
    /// Unique identifier key for idempotent installation.
    key: []const u8,
    /// Callback function to rasterize one grapheme cluster.
    rasterize_fn: RasterizeFn,
    /// Whether this rasterizer runs before (`Highest`) or after (`Lowest`) installed fonts.
    priority: FontPriority = .Lowest,

    pub static fn new(key: []const u8, rasterize_fn: RasterizeFn): GlyphRasterizer {
        return GlyphRasterizer{
            key: key,
            rasterize_fn: rasterize_fn,
            priority: .Lowest,
        };
    }

    pub fn withPriority(priority: FontPriority): GlyphRasterizer {
        return GlyphRasterizer{
            key: _.key,
            rasterize_fn: _.rasterize_fn,
            priority: priority,
        };
    }

    /// Invoke the rasterizer callback on a request.
    pub fn rasterize(alloc: std.mem.Allocator, req: *const GlyphRasterizerRequest): RasterizedGlyph? {
        return _.rasterize_fn(alloc, req);
    }

    /// Insert into a list unless a rasterizer with the same `key` is already present.
    /// Returns true if inserted.
    pub fn insertInto(alloc: std.mem.Allocator, list: *OwnedList<GlyphRasterizer>): bool! {
        for (existing of list.items) {
            if (std.mem.eql(u8, existing.key, _.key)) {
                return false;
            }
        }
        list.append(alloc, _)?;
        return true;
    }
}

/// Returns true if the grapheme cluster has emoji presentation per Unicode UTS #51.
pub fn hasEmojiPresentation(cluster: []const u8): bool {
    let all_ascii = true;
    for (b of cluster) {
        if (b >= 0x80) {
            all_ascii = false;
            break;
        }
    }
    if (all_ascii) return false;

    let has_emoji = false;
    let idx: usize = 0;
    while (cp := nextCodepoint(cluster, &idx)) {
        if (cp == 0xFE0E) {
            // Explicit text presentation selector wins.
            return false;
        }
        if (cp == 0xFE0F) {
            has_emoji = true;
        } else if (isDefaultEmojiPresentation(cp)) {
            has_emoji = true;
        }
    }
    return has_emoji;
}

/// Helper: check common Unicode default emoji presentation blocks.
fn isDefaultEmojiPresentation(cp: u21): bool {
    return (cp >= 0x1F300 && cp <= 0x1F9FF)
        || (cp >= 0x1FA70 && cp <= 0x1FAFF)
        || (cp >= 0x1F1E6 && cp <= 0x1F1FF)
        || (cp >= 0x2600 && cp <= 0x26FF && (cp == 0x2614 || cp == 0x2615 || cp == 0x26A1 || cp == 0x26AA || cp == 0x26AB || cp == 0x26BD || cp == 0x26BE || cp == 0x26C4 || cp == 0x26C5 || cp == 0x26D4 || cp == 0x26EA || cp == 0x26F2 || cp == 0x26F3 || cp == 0x26F5 || cp == 0x26FA || cp == 0x26FD))
        || (cp >= 0x2705 && cp <= 0x2705)
        || (cp >= 0x2728 && cp <= 0x2728)
        || (cp >= 0x274C && cp <= 0x274C)
        || (cp >= 0x2753 && cp <= 0x2755)
        || (cp >= 0x2757 && cp <= 0x2757)
        || (cp >= 0x2795 && cp <= 0x2797)
        || (cp >= 0x27B0 && cp <= 0x27B0)
        || (cp >= 0x2B50 && cp <= 0x2B50)
        || (cp >= 0x2B55 && cp <= 0x2B55);
}
