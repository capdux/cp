// packages/epaint/src/image.cp — ColorImage, FontImage, ImageData, ImageDelta, FontColorTransferFunction, TextureOptions (epaint::image)
const std = @import("std");
import { Vec2, Rect, clampF32 } from "../../emath/src/index.cp";
import { Color32, Hsva, linearF32FromLinearU8, linearU8FromLinearF32 } from "../../ecolor/src/index.cp";

/// How texture texels are filtered when magnifying or minifying.
pub enum TextureFilter {
    /// Show the nearest pixel value (sharp, square pixels).
    Nearest,
    /// Linearly interpolate the nearest neighbors (smooth).
    Linear,

    pub fn eq(other: TextureFilter): bool {
        return _ == other;
    }
}

/// Defines how textures are wrapped when texture coordinates fall outside `[0, 1]`.
pub enum TextureWrapMode {
    /// Stretches edge pixels to fill beyond the texture's bounds (default for GUI).
    ClampToEdge,
    /// Tiles the texture across the surface.
    Repeat,
    /// Mirrors the texture with each repetition.
    MirroredRepeat,

    pub static fn default(): TextureWrapMode {
        return .ClampToEdge;
    }

    pub fn eq(other: TextureWrapMode): bool {
        return _ == other;
    }
}

/// How texture texels are filtered and wrapped.
pub struct TextureOptions {
    /// Filter when magnifying (texels larger than pixels).
    magnification: TextureFilter = .Linear,
    /// Filter when minifying (texels smaller than pixels).
    minification: TextureFilter = .Linear,
    /// Wrapping mode outside `[0, 1]`.
    wrap_mode: TextureWrapMode = .ClampToEdge,
    /// Optional mipmap filtering mode.
    mipmap_mode: TextureFilter? = null,

    /// Linear magnification and minification.
    pub const LINEAR: TextureOptions = TextureOptions{
        magnification: .Linear,
        minification: .Linear,
        wrap_mode: .ClampToEdge,
        mipmap_mode: null,
    };

    /// Nearest magnification and minification.
    pub const NEAREST: TextureOptions = TextureOptions{
        magnification: .Nearest,
        minification: .Nearest,
        wrap_mode: .ClampToEdge,
        mipmap_mode: null,
    };

    /// Linear magnification and minification, repeated.
    pub const LINEAR_REPEAT: TextureOptions = TextureOptions{
        magnification: .Linear,
        minification: .Linear,
        wrap_mode: .Repeat,
        mipmap_mode: null,
    };

    /// Linear magnification and minification, mirrored repeat.
    pub const LINEAR_MIRRORED_REPEAT: TextureOptions = TextureOptions{
        magnification: .Linear,
        minification: .Linear,
        wrap_mode: .MirroredRepeat,
        mipmap_mode: null,
    };

    /// Nearest magnification and minification, repeated.
    pub const NEAREST_REPEAT: TextureOptions = TextureOptions{
        magnification: .Nearest,
        minification: .Nearest,
        wrap_mode: .Repeat,
        mipmap_mode: null,
    };

    /// Nearest magnification and minification, mirrored repeat.
    pub const NEAREST_MIRRORED_REPEAT: TextureOptions = TextureOptions{
        magnification: .Nearest,
        minification: .Nearest,
        wrap_mode: .MirroredRepeat,
        mipmap_mode: null,
    };

    pub static fn default(): TextureOptions {
        return TextureOptions.LINEAR;
    }

    pub fn withMipmapMode(mode: TextureFilter?): TextureOptions {
        return TextureOptions{
            magnification: _.magnification,
            minification: _.minification,
            wrap_mode: _.wrap_mode,
            mipmap_mode: mode,
        };
    }

    pub fn eq(other: TextureOptions): bool {
        const mip_eq = if (_.mipmap_mode != null && other.mipmap_mode != null)
            _.mipmap_mode.? == other.mipmap_mode.?
        else
            (_.mipmap_mode == null && other.mipmap_mode == null);
        return _.magnification == other.magnification
            && _.minification == other.minification
            && _.wrap_mode == other.wrap_mode
            && mip_eq;
    }
}

/// How to convert font coverage values into alpha and color values in the font atlas.
pub enum FontColorTransferFunction {
    /// Use raw RGBA values from the rasterizer without conversion (good for light mode / emojis).
    Off,
    /// `alpha = coverage^gamma`.
    Gamma(f32),
    /// `alpha = 2 * coverage - coverage^2` (sharp dark-mode default).
    TwoCoverageMinusCoverageSq,

    /// Good default for light mode (black-on-white text).
    pub const LIGHT_MODE_DEFAULT: FontColorTransferFunction = FontColorTransferFunction.Off;
    /// Good default for dark mode (white-on-black text).
    pub const DARK_MODE_DEFAULT: FontColorTransferFunction = FontColorTransferFunction.TwoCoverageMinusCoverageSq;

    pub static fn default(): FontColorTransferFunction {
        return .TwoCoverageMinusCoverageSq;
    }

    /// Convert a white color written by the font rasterizer into a font atlas color.
    pub fn toAtlasColor(input_color: Color32): Color32 {
        switch (_) {
            .Off => return input_color,
            .Gamma gamma => {
                if (gamma == 1.0) return input_color;
                const coverage = linearF32FromLinearU8(input_color.a());
                const alpha = std.math.pow(f32, coverage, gamma);
                return Color32.fromWhiteAlpha(linearU8FromLinearF32(alpha));
            },
            .TwoCoverageMinusCoverageSq => {
                const coverage = linearF32FromLinearU8(input_color.a());
                const alpha = 2.0 * coverage - coverage * coverage;
                return Color32.fromWhiteAlpha(linearU8FromLinearF32(alpha));
            },
        }
    }

    /// Convert coverage in `[0, 1]` to alpha in `[0, 1]`.
    pub fn alphaFromCoverage(coverage_in: f32): f32 {
        const coverage = clampF32(coverage_in, 0.0, 1.0);
        switch (_) {
            .Off => return coverage,
            .Gamma gamma => {
                if (gamma == 1.0) return coverage;
                return std.math.pow(f32, coverage, gamma);
            },
            .TwoCoverageMinusCoverageSq => return 2.0 * coverage - coverage * coverage,
        }
    }

    /// Convert coverage in `[0, 1]` to white premultiplied `Color32`.
    pub fn colorFromCoverage(coverage: f32): Color32 {
        const alpha = _.alphaFromCoverage(coverage);
        return Color32.fromWhiteAlpha(linearU8FromLinearF32(alpha));
    }

    /// Convert this transfer function into the closest gamma exponent.
    pub fn toGamma(): f32 {
        switch (_) {
            .Off => return 1.0,
            .Gamma gamma => return gamma,
            .TwoCoverageMinusCoverageSq => return 0.5,
        }
    }

    pub fn eq(other: FontColorTransferFunction): bool {
        switch (_) {
            .Off => {
                switch (other) {
                    .Off => return true,
                    else => return false,
                }
            },
            .Gamma a => {
                switch (other) {
                    .Gamma b => return a == b,
                    else => return false,
                }
            },
            .TwoCoverageMinusCoverageSq => {
                switch (other) {
                    .TwoCoverageMinusCoverageSq => return true,
                    else => return false,
                }
            },
        }
    }
}

/// Options controlling text rasterization and atlas rendering.
pub struct TextOptions {
    /// Controls how glyph coverage is converted to alpha in the font atlas.
    color_transfer_function: FontColorTransferFunction = .TwoCoverageMinusCoverageSq,
    /// Minimum font size in points.
    min_font_size: f32 = 1.0,
    /// Maximum font size in points.
    max_font_size: f32 = 256.0,
    /// Whether to snap glyphs to pixel boundaries horizontally.
    subpixel_binning: bool = true,
    /// Whether to use hinting when rasterizing glyphs.
    hinting: bool = true,

    pub static fn default(): TextOptions {
        return TextOptions{
            color_transfer_function: .TwoCoverageMinusCoverageSq,
            min_font_size: 1.0,
            max_font_size: 256.0,
            subpixel_binning: true,
            hinting: true,
        };
    }

    pub fn eq(other: TextOptions): bool {
        return _.color_transfer_function.eq(other.color_transfer_function)
            && _.min_font_size == other.min_font_size
            && _.max_font_size == other.max_font_size
            && _.subpixel_binning == other.subpixel_binning
            && _.hinting == other.hinting;
    }
}

/// A 2D single-channel coverage font image (legacy/convenience representation alongside `ColorImage`).
pub struct FontImage {
    /// `[width, height]` in texels.
    size: [2]usize = [0, 0],
    /// Coverage values in `[0.0, 1.0]`, row-major from top to bottom.
    pixels: std.ArrayListUnmanaged(f32) = .empty,

    pub static fn new(size: [2]usize, alloc: std.mem.Allocator): FontImage! {
        let pixels: std.ArrayListUnmanaged(f32) = .empty;
        const total = size[0] * size[1];
        pixels.resize(alloc, total)?;
        @memset(pixels.items, 0.0);
        return FontImage{
            size: size,
            pixels: pixels,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.pixels.deinit(alloc);
    }

    pub fn width(): usize { return _.size[0]; }
    pub fn height(): usize { return _.size[1]; }

    pub fn get(x: usize, y: usize): f32 {
        return _.pixels.items[y * _.size[0] + x];
    }

    pub fn set(*_, x: usize, y: usize, coverage: f32) {
        _.pixels.items[y * _.size[0] + x] = coverage;
    }

    /// Convert to a `ColorImage` using a `FontColorTransferFunction`.
    pub fn toColorImage(alloc: std.mem.Allocator, tf: FontColorTransferFunction): ColorImage! {
        let out = ColorImage.filled(alloc, _.size, Color32.TRANSPARENT)?;
        for (i of 0.._.pixels.items.len) {
            out.pixels.items[i] = tf.colorFromCoverage(_.pixels.items[i]);
        }
        return out;
    }
}

/// A 2D RGBA color image in RAM.
pub struct ColorImage {
    /// `[width, height]` in texels.
    resolution: [2]usize = [0, 0],
    /// Size of the original SVG image (if any), or the texel resolution of the image.
    source_size: Vec2 = Vec2.ZERO,
    /// Pixels in row-major order from top to bottom.
    pixels: std.ArrayListUnmanaged(Color32) = .empty,

    /// Empty default image.
    pub static fn default(): ColorImage {
        return ColorImage{
            resolution: [0, 0],
            source_size: Vec2.ZERO,
            pixels: .empty,
        };
    }

    /// Create an image from owned pixels. Returns `err.InvalidPixelCount` if lengths disagree.
    pub static fn new(res: [2]usize, pixels_in: std.ArrayListUnmanaged(Color32)): ColorImage! {
        if (res[0] * res[1] != pixels_in.items.len) {
            return err.InvalidPixelCount;
        }
        return ColorImage{
            resolution: res,
            source_size: Vec2.new(f32(res[0]), f32(res[1])),
            pixels: pixels_in,
        };
    }

    /// Create an image filled with a uniform `color`.
    pub static fn filled(alloc: std.mem.Allocator, res: [2]usize, color: Color32): ColorImage! {
        const count = res[0] * res[1];
        let pixels: std.ArrayListUnmanaged(Color32) = .empty;
        errdefer pixels.deinit(alloc);
        pixels.resize(alloc, count)?;
        for (*p of pixels.items) {
            p = color;
        }
        return ColorImage{
            resolution: res,
            source_size: Vec2.new(f32(res[0]), f32(res[1])),
            pixels: pixels,
        };
    }

    /// Create a `ColorImage` from flat unmultiplied RGBA bytes (`len == w * h * 4`).
    pub static fn fromRgbaUnmultiplied(alloc: std.mem.Allocator, res: [2]usize, rgba: []const u8): ColorImage! {
        const count = res[0] * res[1];
        if (count * 4 != rgba.len) {
            return err.InvalidByteLength;
        }
        let pixels: std.ArrayListUnmanaged(Color32) = .empty;
        errdefer pixels.deinit(alloc);
        pixels.ensureTotalCapacity(alloc, count)?;
        let i: usize = 0;
        while (i < count) : (i += 1) {
            const o = i * 4;
            pixels.appendAssumeCapacity(Color32.fromRgbaUnmultiplied(rgba[o], rgba[o + 1], rgba[o + 2], rgba[o + 3]));
        }
        return ColorImage{
            resolution: res,
            source_size: Vec2.new(f32(res[0]), f32(res[1])),
            pixels: pixels,
        };
    }

    /// Create a `ColorImage` from flat premultiplied RGBA bytes (`len == w * h * 4`).
    pub static fn fromRgbaPremultiplied(alloc: std.mem.Allocator, res: [2]usize, rgba: []const u8): ColorImage! {
        const count = res[0] * res[1];
        if (count * 4 != rgba.len) {
            return err.InvalidByteLength;
        }
        let pixels: std.ArrayListUnmanaged(Color32) = .empty;
        errdefer pixels.deinit(alloc);
        pixels.ensureTotalCapacity(alloc, count)?;
        let i: usize = 0;
        while (i < count) : (i += 1) {
            const o = i * 4;
            pixels.appendAssumeCapacity(Color32.fromRgbaPremultiplied(rgba[o], rgba[o + 1], rgba[o + 2], rgba[o + 3]));
        }
        return ColorImage{
            resolution: res,
            source_size: Vec2.new(f32(res[0]), f32(res[1])),
            pixels: pixels,
        };
    }

    /// Create a `ColorImage` from flat opaque grayscale bytes (`len == w * h`).
    pub static fn fromGray(alloc: std.mem.Allocator, res: [2]usize, gray: []const u8): ColorImage! {
        const count = res[0] * res[1];
        if (count != gray.len) {
            return err.InvalidByteLength;
        }
        let pixels: std.ArrayListUnmanaged(Color32) = .empty;
        errdefer pixels.deinit(alloc);
        pixels.ensureTotalCapacity(alloc, count)?;
        for (g of gray) {
            pixels.appendAssumeCapacity(Color32.fromGray(g));
        }
        return ColorImage{
            resolution: res,
            source_size: Vec2.new(f32(res[0]), f32(res[1])),
            pixels: pixels,
        };
    }

    /// Create a `ColorImage` from flat opaque RGB bytes (`len == w * h * 3`).
    pub static fn fromRgb(alloc: std.mem.Allocator, res: [2]usize, rgb: []const u8): ColorImage! {
        const count = res[0] * res[1];
        if (count * 3 != rgb.len) {
            return err.InvalidByteLength;
        }
        let pixels: std.ArrayListUnmanaged(Color32) = .empty;
        errdefer pixels.deinit(alloc);
        pixels.ensureTotalCapacity(alloc, count)?;
        let i: usize = 0;
        while (i < count) : (i += 1) {
            const o = i * 3;
            pixels.appendAssumeCapacity(Color32.fromRgb(rgb[o], rgb[o + 1], rgb[o + 2]));
        }
        return ColorImage{
            resolution: res,
            source_size: Vec2.new(f32(res[0]), f32(res[1])),
            pixels: pixels,
        };
    }

    /// An example 128x64 HSV gradient color image, useful for tests.
    pub static fn example(alloc: std.mem.Allocator): ColorImage! {
        const w: usize = 128;
        const h: usize = 64;
        let img = ColorImage.filled(alloc, [w, h], Color32.TRANSPARENT)?;
        for (y of 0..h) {
            for (x of 0..w) {
                const hue = f32(x) / f32(w);
                const alpha = f32(y) / f32(h);
                const hsva = Hsva{ h: hue, s: 1.0, v: 1.0, a: alpha };
                img.setPixel(x, y, hsva.toColor32());
            }
        }
        return img;
    }

    /// Free heap-allocated pixels.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.pixels.deinit(alloc);
    }

    /// Deep-clone this image.
    pub fn clone(alloc: std.mem.Allocator): ColorImage! {
        let pixels: std.ArrayListUnmanaged(Color32) = .empty;
        errdefer pixels.deinit(alloc);
        pixels.appendSlice(alloc, _.pixels.items)?;
        return ColorImage{
            resolution: _.resolution,
            source_size: _.source_size,
            pixels: pixels,
        };
    }

    /// Set the original source size (e.g. SVG dimensions).
    pub fn withSourceSize(*_, sz: Vec2) {
        _.source_size = sz;
    }

    pub fn getResolution(): [2]usize { return _.resolution; }
    pub fn width(): usize { return _.resolution[0]; }
    pub fn height(): usize { return _.resolution[1]; }
    pub fn getSourceSize(): Vec2 { return _.source_size; }

    pub fn getPixels(): []const Color32 { return _.pixels.items; }
    pub fn getPixelsMut(*_): []Color32 { return _.pixels.items; }

    /// Get pixel at `(x, y)`.
    pub fn getPixel(x: usize, y: usize): Color32 {
        return _.pixels.items[y * _.resolution[0] + x];
    }

    /// Set pixel at `(x, y)`.
    pub fn setPixel(*_, x: usize, y: usize, color: Color32) {
        _.pixels.items[y * _.resolution[0] + x] = color;
    }

    /// Double the height until strictly greater than `required_height`, filling new rows with transparent pixels.
    /// Returns true if the image grew.
    pub fn growToMinHeight(*_, alloc: std.mem.Allocator, required_height: usize): bool! {
        if (_.resolution[1] == 0) {
            _.resolution[1] = 1;
        }
        while (required_height >= _.resolution[1]) {
            _.resolution[1] *= 2;
        }
        const num_pixels = _.resolution[0] * _.resolution[1];
        if (_.pixels.items.len < num_pixels) {
            const old_len = _.pixels.items.len;
            _.pixels.resize(alloc, num_pixels)?;
            let idx: usize = old_len;
            while (idx < num_pixels) {
                _.pixels.items[idx] = Color32.TRANSPARENT;
                idx += 1;
            }
            return true;
        }
        return false;
    }

    /// Create a new image from a rectangular patch specified in logical points.
    pub fn region(alloc: std.mem.Allocator, reg: Rect, pixels_per_point_opt: f32?): ColorImage! {
        const ppp = pixels_per_point_opt ?? 1.0;
        const min_x: usize = @intFromFloat(@max(0.0, reg.min.x * ppp));
        const max_x: usize = @intFromFloat(@max(0.0, reg.max.x * ppp));
        const min_y: usize = @intFromFloat(@max(0.0, reg.min.y * ppp));
        const max_y: usize = @intFromFloat(@max(0.0, reg.max.y * ppp));
        if (min_x > max_x || min_y > max_y || max_x > _.width() || max_y > _.height()) {
            return err.InvalidRegion;
        }
        return _.regionByPixels(alloc, [min_x, min_y], [max_x - min_x, max_y - min_y]);
    }

    /// Clone a sub-region `[x..x+w, y..y+h]` in pixel coordinates as a new `ColorImage`.
    pub fn regionByPixels(alloc: std.mem.Allocator, pos: [2]usize, size: [2]usize): ColorImage! {
        const x = pos[0];
        const y = pos[1];
        const w = size[0];
        const h = size[1];
        if (x + w > _.width() || y + h > _.height()) {
            return err.OutOfBounds;
        }
        let pixels: std.ArrayListUnmanaged(Color32) = .empty;
        errdefer pixels.deinit(alloc);
        pixels.ensureTotalCapacity(alloc, w * h)?;
        for (row of y..(y + h)) {
            const offset = row * _.width() + x;
            pixels.appendSliceAssumeCapacity(_.pixels.items[offset..(offset + w)]);
        }
        return ColorImage{
            resolution: [w, h],
            source_size: Vec2.new(f32(w), f32(h)),
            pixels: pixels,
        };
    }

    /// Equality comparison.
    pub fn eq(other: *const ColorImage): bool {
        if (_.resolution[0] != other.resolution[0] || _.resolution[1] != other.resolution[1]) return false;
        if (_.pixels.items.len != other.pixels.items.len) return false;
        for (i of 0.._.pixels.items.len) {
            if (!_.pixels.items[i].eql(other.pixels.items[i])) return false;
        }
        return true;
    }
}

/// An image stored in RAM (currently RGBA `ColorImage`).
pub enum ImageData {
    Color(ColorImage),

    pub static fn fromColor(img: ColorImage): ImageData {
        return ImageData{ Color: img };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_) {
            .Color *img => img.deinit(alloc),
        }
    }

    pub fn clone(alloc: std.mem.Allocator): ImageData! {
        switch (_) {
            .Color img => return ImageData{ Color: img.clone(alloc)? },
        }
    }

    pub fn resolution(): [2]usize {
        switch (_) {
            .Color img => return img.resolution,
        }
    }

    pub fn width(): usize { return _.resolution()[0]; }
    pub fn height(): usize { return _.resolution()[1]; }

    pub fn bytesPerPixel(): usize {
        switch (_) {
            .Color => return 4,
        }
    }
}

/// A change to a texture image: either a full replacement or a partial sub-region update.
pub struct ImageDelta {
    /// Image data to upload.
    image: ImageData,
    /// Texture filtering and wrapping options.
    options: TextureOptions = TextureOptions.LINEAR,
    /// If `null`, replace the whole texture; if `[x, y]`, update a sub-region starting at `(x, y)`.
    pos: ([2]usize)? = null,

    /// Update the whole texture.
    pub static fn full(image: ImageData, options: TextureOptions): ImageDelta {
        return ImageDelta{
            image: image,
            options: options,
            pos: null,
        };
    }

    /// Update a sub-region of an existing texture.
    pub static fn partial(pos: [2]usize, image: ImageData, options: TextureOptions): ImageDelta {
        return ImageDelta{
            image: image,
            options: options,
            pos: pos,
        };
    }

    /// Free owned image data.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.image.deinit(alloc);
    }

    /// Clone this delta.
    pub fn clone(alloc: std.mem.Allocator): ImageDelta! {
        return ImageDelta{
            image: _.image.clone(alloc)?,
            options: _.options,
            pos: _.pos,
        };
    }

    /// True if this delta replaces the whole texture (`pos == null`).
    pub fn isWhole(): bool {
        return _.pos == null;
    }
}
