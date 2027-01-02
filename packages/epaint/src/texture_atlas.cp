// packages/epaint/src/texture_atlas.cp — Dynamic 2D font & disc texture atlas (epaint::TextureAtlas)
const std = @import("std");
import { Rect, pos2, remapClampF32 } from "../../emath/src/index.cp";
import { Color32 } from "../../ecolor/src/index.cp";
import { ColorImage, ImageData, ImageDelta, TextOptions, TextureOptions } from "./image.cp";
import { OwnedList } from "./util.cp";

/// Integer bounding box for dirty region tracking inside `TextureAtlas`.
struct Rectu {
    min_x: usize,
    min_y: usize,
    max_x: usize,
    max_y: usize,

    pub const NOTHING: Rectu = Rectu{
        min_x: std.math.maxInt(usize),
        min_y: std.math.maxInt(usize),
        max_x: 0,
        max_y: 0,
    };

    pub const EVERYTHING: Rectu = Rectu{
        min_x: 0,
        min_y: 0,
        max_x: std.math.maxInt(usize),
        max_y: std.math.maxInt(usize),
    };

    pub fn eq(other: Rectu): bool {
        return _.min_x == other.min_x
            && _.min_y == other.min_y
            && _.max_x == other.max_x
            && _.max_y == other.max_y;
    }
}

struct PrerasterizedDisc {
    r: f32,
    uv: Rectu,
}

/// A pre-rasterized disc (filled circle) located in the texture atlas.
pub struct PreparedDisc {
    /// Radius of this disc in texels.
    r: f32 = 0.0,
    /// Width in texels.
    w: f32 = 0.0,
    /// Normalized `[0, 1]` UV rectangle in the texture atlas.
    uv: Rect = Rect.ZERO,
}

/// Allocation result returned by `TextureAtlas.allocate`.
pub struct AtlasAllocation {
    pos: [2]usize,
}

/// Contains font glyphs and pre-rasterized anti-aliased discs packed into a single 2D RGBA atlas.
pub struct TextureAtlas {
    image: ColorImage,
    dirty: Rectu = Rectu.EVERYTHING,
    cursor_x: usize = 0,
    cursor_y: usize = 0,
    row_height: usize = 0,
    overflowed: bool = false,
    discs: OwnedList<PrerasterizedDisc> = OwnedList<PrerasterizedDisc>.init(),
    options: TextOptions = TextOptions.default(),

    /// Create a new `TextureAtlas` of `size = [width, height]` (width should be >= 256).
    /// Automatically allocates the white pixel at `(0, 0)` for `WHITE_UV` and pre-rasterized discs.
    pub static fn new(alloc: std.mem.Allocator, size: [2]usize, options: TextOptions): TextureAtlas! {
        let img = ColorImage.filled(alloc, size, Color32.TRANSPARENT)?;
        errdefer img.deinit(alloc);

        let atlas = TextureAtlas{
            image: img,
            dirty: Rectu.EVERYTHING,
            cursor_x: 0,
            cursor_y: 0,
            row_height: 0,
            overflowed: false,
            discs: OwnedList<PrerasterizedDisc>.init(),
            options: options,
        };
        errdefer atlas.discs.deinit(alloc);

        // Top-left pixel (0, 0) is fully white for WHITE_UV solid-color rendering.
        const white_pos = atlas.allocate(alloc, 1, 1)?;
        atlas.image.setPixel(white_pos[0], white_pos[1], Color32.WHITE);

        // Pre-rasterize anti-aliased discs of radii 2^(i*0.5 - 1) up to LARGEST_CIRCLE_RADIUS.
        const LARGEST_CIRCLE_RADIUS: f32 = 8.0;
        let i: i32 = 0;
        while (true) : (i += 1) {
            const r = std.math.pow(f32, 2.0, f32(i) * 0.5 - 1.0);
            if (r > LARGEST_CIRCLE_RADIUS) break;

            const hw: i32 = @intFromFloat(@ceil(r + 0.5));
            const w: usize = usize(2 * hw + 1);
            const pos = atlas.allocate(alloc, w, w)?;
            const px: i32 = i32(pos[0]);
            const py: i32 = i32(pos[1]);

            let dx: i32 = -hw;
            while (dx <= hw) : (dx += 1) {
                let dy: i32 = -hw;
                while (dy <= hw) : (dy += 1) {
                    const dist = @sqrt(f32(dx * dx + dy * dy));
                    const coverage = remapClampF32(dist, r - 0.5, r + 0.5, 1.0, 0.0);
                    const c = options.color_transfer_function.colorFromCoverage(coverage);
                    atlas.image.setPixel(usize(px + hw + dx), usize(py + hw + dy), c);
                }
            }

            atlas.discs.append(alloc, PrerasterizedDisc{
                r: r,
                uv: Rectu{
                    min_x: pos[0],
                    min_y: pos[1],
                    max_x: pos[0] + w,
                    max_y: pos[1] + w,
                },
            })?;
        }

        return atlas;
    }

    /// Free allocated image and disc metadata.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.image.deinit(alloc);
        _.discs.deinit(alloc);
    }

    pub fn getOptions(): TextOptions {
        return _.options;
    }

    pub fn resolution(): [2]usize {
        return _.image.resolution;
    }

    pub fn getImage(*_): *const ColorImage! {
        return &_.image;
    }

    pub fn getImageMut(*_): *ColorImage! {
        return &_.image;
    }

    /// Texture options suitable for the font atlas.
    pub static fn textureOptions(): TextureOptions {
        return TextureOptions.LINEAR;
    }

    /// Returns normalized UV locations and sizes of pre-rasterized discs in this atlas.
    pub fn preparedDiscs(alloc: std.mem.Allocator): OwnedList<PreparedDisc>! {
        const res = _.resolution();
        const inv_w = 1.0 / f32(res[0]);
        const inv_h = 1.0 / f32(res[1]);

        let out = OwnedList<PreparedDisc>.init();
        errdefer out.deinit(alloc);
        out.ensureTotalCapacity(alloc, _.discs.items.len)?;

        for (disc of _.discs.items) {
            const w = disc.uv.max_x - disc.uv.min_x;
            const uv = Rect.fromMinMax(
                pos2(f32(disc.uv.min_x) * inv_w, f32(disc.uv.min_y) * inv_h),
                pos2(f32(disc.uv.max_x) * inv_w, f32(disc.uv.max_y) * inv_h),
            );
            out.appendAssumeCapacity(PreparedDisc{
                r: disc.r,
                w: f32(w),
                uv: uv,
            });
        }
        return out;
    }

    fn maxHeight(): usize {
        return @max(_.image.height(), _.image.width());
    }

    /// Fraction of atlas height currently used (`1.0` if overflowed).
    pub fn fillRatio(): f32 {
        if (_.overflowed) {
            return 1.0;
        }
        return f32(_.cursor_y + _.row_height) / f32(_.maxHeight());
    }

    /// Take the dirty change since the last call, returning `null` if nothing changed.
    pub fn takeDelta(*_, alloc: std.mem.Allocator): (ImageDelta?)! {
        const tex_opts = TextureAtlas.textureOptions();
        const dirty = _.dirty;
        _.dirty = Rectu.NOTHING;

        if (dirty.eq(Rectu.NOTHING)) {
            return null;
        } else if (dirty.eq(Rectu.EVERYTHING)) {
            const img_clone = _.image.clone(alloc)?;
            return ImageDelta.full(ImageData.fromColor(img_clone), tex_opts);
        } else {
            const pos: [2]usize = [dirty.min_x, dirty.min_y];
            const size: [2]usize = [dirty.max_x - dirty.min_x, dirty.max_y - dirty.min_y];
            const region = _.image.regionByPixels(alloc, pos, size)?;
            return ImageDelta.partial(pos, ImageData.fromColor(region), tex_opts);
        }
    }

    /// Allocate a `(w, h)` rectangle inside the atlas, returning its top-left `[x, y]` coordinate.
    pub fn allocate(*_, alloc: std.mem.Allocator, w: usize, h: usize): [2]usize! {
        const PADDING: usize = 1;
        if (w > _.image.width()) {
            return err.GlyphTooWideForAtlas;
        }

        if (_.cursor_x + w > _.image.width()) {
            _.cursor_x = 0;
            _.cursor_y += _.row_height + PADDING;
            _.row_height = 0;
        }

        if (h > _.row_height) {
            _.row_height = h;
        }

        const required_height = _.cursor_y + _.row_height;
        if (required_height > _.maxHeight()) {
            _.cursor_x = 0;
            _.cursor_y = _.image.height() / 3;
            _.overflowed = true;
        } else {
            const grew = _.image.growToMinHeight(alloc, required_height)?;
            if (grew) {
                _.dirty = Rectu.EVERYTHING;
            }
        }

        const pos: [2]usize = [_.cursor_x, _.cursor_y];
        _.cursor_x += w + PADDING;

        if (pos[0] < _.dirty.min_x) _.dirty.min_x = pos[0];
        if (pos[1] < _.dirty.min_y) _.dirty.min_y = pos[1];
        if (pos[0] + w > _.dirty.max_x) _.dirty.max_x = pos[0] + w;
        if (pos[1] + h > _.dirty.max_y) _.dirty.max_y = pos[1] + h;

        return pos;
    }
}
