// packages/ico/src/image.cp — Decoded RGBA icon image with BMP and PNG codecs
const std = @import("std");
import { ColorType, PngImage, encode as pngEncode, decode as pngDecode } from "../../../lib/png/png.cp";
import { BmpDepth } from "./bmpdepth.cp";
import { IcoError, ByteReader, ByteWriter } from "./errors.cp";

// Size of a BITMAPINFOHEADER struct in bytes.
const BMP_HEADER_LEN: u32 = 40;

// Size limits for images in an ICO file.
const MIN_WIDTH: u32 = 1;
const MIN_HEIGHT: u32 = 1;
const MAX_PIXELS: u64 = 8192 * 8192;

const PNG_MAGIC: [8]u8 = [0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A];

/// Cursor hotspot coordinates (pixels right from left edge, pixels down from top edge).
pub struct Hotspot {
    pub x: u16,
    pub y: u16,
}

/// Image width and height pair.
pub struct Dimensions {
    pub width: u32,
    pub height: u32,
}

/// 24-bit RGB palette entry.
pub struct Rgb {
    pub r: u8,
    pub g: u8,
    pub b: u8,

    pub fn eql(other: Rgb): bool {
        return _.r == other.r && _.g == other.g && _.b == other.b;
    }

    pub fn lessThan(other: Rgb): bool {
        if (_.r != other.r) return _.r < other.r;
        if (_.g != other.g) return _.g < other.g;
        return _.b < other.b;
    }
}

/// Result of encoding an `IconImage` as BMP DIB data.
pub struct BmpEncodeResult {
    pub num_colors: u8,
    pub bits_per_pixel: u16,
    pub data: []u8,
}

/// Result of encoding an `IconImage` as PNG data.
pub struct PngEncodeResult {
    pub bits_per_pixel: u16,
    pub data: []u8,
}

/// Color and alpha statistics computed over an `IconImage`.
pub struct ImageStats {
    allocator: std.mem.Allocator,
    /// True if any pixel has alpha < 255.
    pub has_alpha: bool,
    /// True if any pixel has alpha strictly between 1 and 254.
    pub has_nonbinary_alpha: bool,
    /// Sorted unique RGB palette entries when `too_many_colors == false` (at most 256).
    pub colors: std.ArrayListUnmanaged(Rgb),
    /// True when the image contains more than 256 distinct RGB colors.
    pub too_many_colors: bool,

    pub fn deinit(*_) {
        _.colors.deinit(_.allocator);
    }

    fn findColorIndex(target: Rgb): usize? {
        // Binary search over sorted `colors` list.
        let lo: usize = 0;
        let hi: usize = _.colors.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const c = _.colors.items[mid];
            if (c.eql(target)) return mid;
            if (c.lessThan(target)) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return null;
    }

    fn insertColor(*_, target: Rgb): IcoError!void {
        if (_.too_many_colors) return;
        let lo: usize = 0;
        let hi: usize = _.colors.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const c = _.colors.items[mid];
            if (c.eql(target)) return;
            if (c.lessThan(target)) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        if (_.colors.items.len >= 256) {
            _.too_many_colors = true;
            _.colors.clearRetainingCapacity();
            return;
        }
        _.colors.insert(_.allocator, lo, target) catch return IcoError.OutOfMemory;
    }
}

fn divCeilU32(a: u32, b: u32): u32 {
    return (a + b - 1) / b;
}

fn divCeilUsize(a: usize, b: usize): usize {
    return (a + b - 1) / b;
}

/// A decoded icon or cursor image with row-major top-to-bottom 8-bit RGBA pixels.
pub struct IconImage {
    allocator: std.mem.Allocator,
    img_width: u32,
    img_height: u32,
    hotspot: Hotspot?,
    pixels: []u8,

    /// Creates a new zero-initialized RGBA image with the given nonzero dimensions.
    pub static fn init(allocator: std.mem.Allocator, w: u32, h: u32): IcoError!IconImage {
        if (w < MIN_WIDTH || h < MIN_HEIGHT) return IcoError.InvalidInput;
        const num_pixels = @as(u64, w) * @as(u64, h);
        if (num_pixels > MAX_PIXELS) return IcoError.ImageTooLarge;
        const byte_len: usize = @intCast(num_pixels * 4);
        let buf = unsafe { allocator.alloc(u8, byte_len) } catch return IcoError.OutOfMemory;
        @memset(buf, 0);
        return IconImage {
            allocator: allocator,
            img_width: w,
            img_height: h,
            hotspot: null,
            pixels: buf,
        };
    }

    /// Creates a new image by copying `rgba_bytes` (`4 * w * h` bytes, row-major top-to-bottom).
    pub static fn fromRgbaData(allocator: std.mem.Allocator, w: u32, h: u32, rgba_bytes: []const u8): IcoError!IconImage {
        if (w < MIN_WIDTH || h < MIN_HEIGHT) return IcoError.InvalidInput;
        const expected: u64 = @as(u64, w) * @as(u64, h) * 4;
        if (@as(u64, rgba_bytes.len) != expected) return IcoError.InvalidInput;
        const dup = unsafe { allocator.dupe(u8, rgba_bytes) } catch return IcoError.OutOfMemory;
        return IconImage {
            allocator: allocator,
            img_width: w,
            img_height: h,
            hotspot: null,
            pixels: dup,
        };
    }

    /// Creates a new image taking ownership of `owned_rgba` (must have been allocated with `allocator`).
    pub static fn fromOwnedRgbaData(allocator: std.mem.Allocator, w: u32, h: u32, owned_rgba: []u8): IcoError!IconImage {
        if (w < MIN_WIDTH || h < MIN_HEIGHT) return IcoError.InvalidInput;
        const expected: u64 = @as(u64, w) * @as(u64, h) * 4;
        if (@as(u64, owned_rgba.len) != expected) return IcoError.InvalidInput;
        return IconImage {
            allocator: allocator,
            img_width: w,
            img_height: h,
            hotspot: null,
            pixels: owned_rgba,
        };
    }

    /// Frees the underlying RGBA pixel buffer.
    pub fn deinit(*_) {
        if (_.pixels.len > 0) {
            unsafe { _.allocator.free(_.pixels); }
            _.pixels = &.{};
        }
    }

    /// Clones this `IconImage` using the same allocator.
    pub fn clone(): IcoError!IconImage {
        let copy = try IconImage.fromRgbaData(_.allocator, _.img_width, _.img_height, _.pixels);
        copy.hotspot = _.hotspot;
        return copy;
    }

    /// Returns the width of the image in pixels.
    pub fn width(): u32 {
        return _.img_width;
    }

    /// Returns the height of the image in pixels.
    pub fn height(): u32 {
        return _.img_height;
    }

    /// Returns the cursor hotspot coordinates, or `null` for icons.
    pub fn cursorHotspot(): Hotspot? {
        return _.hotspot;
    }

    /// Sets or clears the cursor hotspot coordinates.
    pub fn setCursorHotspot(*_, hs: Hotspot?) {
        _.hotspot = hs;
    }

    /// Returns a read-only slice of the RGBA pixels (row-major top-to-bottom).
    pub fn rgbaData(): []const u8 {
        return _.pixels;
    }

    /// Returns a mutable slice of the RGBA pixels (row-major top-to-bottom).
    pub fn rgbaDataMut(*_): []u8 {
        return _.pixels;
    }

    /// Transfers ownership of the RGBA buffer out of this `IconImage`.
    pub fn intoRgbaData(*_): []u8 {
        const out = _.pixels;
        _.pixels = &.{};
        return out;
    }

    /// Reads PNG header dimensions from raw PNG bytes without full decompression.
    pub static fn readPngSize(png_bytes: []const u8): IcoError!Dimensions {
        // 8-byte signature + 4-byte length + 4-byte "IHDR" + 13-byte IHDR payload = 29 bytes minimum.
        if (png_bytes.len < 29) return IcoError.InvalidData;
        if (!std.mem.eql(u8, png_bytes[0..8], &PNG_MAGIC)) return IcoError.InvalidData;
        if (!std.mem.eql(u8, png_bytes[12..16], "IHDR")) return IcoError.InvalidData;
        const w = std.mem.readInt(u32, png_bytes[16..20][0..4], .big);
        const h = std.mem.readInt(u32, png_bytes[20..24][0..4], .big);
        const bit_depth = png_bytes[24];
        if (w < MIN_WIDTH || h < MIN_HEIGHT) return IcoError.InvalidData;
        if (bit_depth != 8) return IcoError.UnsupportedFormat;
        return Dimensions { width: w, height: h };
    }

    /// Decodes an image from PNG bytes using `cap:png`.
    pub static fn readPng(allocator: std.mem.Allocator, png_bytes: []const u8): IcoError!IconImage {
        * = try IconImage.readPngSize(png_bytes);
        let decoded = pngDecode(allocator, png_bytes) catch return IcoError.InvalidData;
        defer decoded.deinit(allocator);

        if (decoded.width < MIN_WIDTH || decoded.height < MIN_HEIGHT) return IcoError.InvalidData;
        if (decoded.bit_depth != 8) return IcoError.UnsupportedFormat;

        const num_pixels: usize = @as(usize, decoded.width) * @as(usize, decoded.height);
        let rgba = unsafe { allocator.alloc(u8, num_pixels * 4) } catch return IcoError.OutOfMemory;
        errdefer { unsafe { allocator.free(rgba); } }

        switch (decoded.color_type) {
            ColorType.Rgba => {
                if (decoded.pixels.len != num_pixels * 4) return IcoError.InvalidData;
                @memcpy(rgba, decoded.pixels);
            },
            ColorType.Rgb => {
                if (decoded.pixels.len != num_pixels * 3) return IcoError.InvalidData;
                for (i of 0..num_pixels) {
                    rgba[i * 4] = decoded.pixels[i * 3];
                    rgba[i * 4 + 1] = decoded.pixels[i * 3 + 1];
                    rgba[i * 4 + 2] = decoded.pixels[i * 3 + 2];
                    rgba[i * 4 + 3] = 255;
                }
            },
            ColorType.GrayscaleAlpha => {
                if (decoded.pixels.len != num_pixels * 2) return IcoError.InvalidData;
                for (i of 0..num_pixels) {
                    const g = decoded.pixels[i * 2];
                    const a = decoded.pixels[i * 2 + 1];
                    rgba[i * 4] = g;
                    rgba[i * 4 + 1] = g;
                    rgba[i * 4 + 2] = g;
                    rgba[i * 4 + 3] = a;
                }
            },
            ColorType.Grayscale => {
                if (decoded.pixels.len != num_pixels) return IcoError.InvalidData;
                for (i of 0..num_pixels) {
                    const g = decoded.pixels[i];
                    rgba[i * 4] = g;
                    rgba[i * 4 + 1] = g;
                    rgba[i * 4 + 2] = g;
                    rgba[i * 4 + 3] = 255;
                }
            },
            ColorType.Indexed => {
                return IcoError.UnsupportedFormat;
            },
        }
        return IconImage.fromOwnedRgbaData(allocator, decoded.width, decoded.height, rgba);
    }

    /// Encodes the image as a PNG byte slice using `cap:png`.
    pub fn writePng(allocator: std.mem.Allocator): IcoError![]u8 {
        let stats = try _.computeStats(allocator);
        defer stats.deinit();
        const res = try _.writePngInternal(allocator, &stats);
        return res.data;
    }

    /// Encodes the image as PNG using precomputed `ImageStats`, returning bytes and bpp.
    pub fn writePngInternal(allocator: std.mem.Allocator, stats: *const ImageStats): IcoError!PngEncodeResult {
        if (stats.has_alpha) {
            const bytes = pngEncode(allocator, _.img_width, _.img_height, ColorType.Rgba, _.pixels) catch return IcoError.InvalidInput;
            return PngEncodeResult { bits_per_pixel: 32, data: bytes };
        }
        const num_pixels: usize = _.pixels.len / 4;
        let rgb = unsafe { allocator.alloc(u8, num_pixels * 3) } catch return IcoError.OutOfMemory;
        defer { unsafe { allocator.free(rgb); } }
        for (i of 0..num_pixels) {
            rgb[i * 3] = _.pixels[i * 4];
            rgb[i * 3 + 1] = _.pixels[i * 4 + 1];
            rgb[i * 3 + 2] = _.pixels[i * 4 + 2];
        }
        const bytes = pngEncode(allocator, _.img_width, _.img_height, ColorType.Rgb, rgb) catch return IcoError.InvalidInput;
        return PngEncodeResult { bits_per_pixel: 24, data: bytes };
    }

    /// Reads the dimensions from a BMP BITMAPINFOHEADER (height is stored doubled for color + mask).
    pub static fn readBmpSize(reader: *ByteReader): IcoError!Dimensions {
        const header_size = try reader.readU32Le();
        if (header_size != BMP_HEADER_LEN) return IcoError.InvalidData;

        const raw_width = try reader.readI32Le();
        if (raw_width < @as(i32, @intCast(MIN_WIDTH))) return IcoError.InvalidData;
        const w: u32 = @intCast(raw_width);

        const raw_height = try reader.readI32Le();
        if (@rem(raw_height, 2) != 0) return IcoError.InvalidData;
        const half_height = @divTrunc(raw_height, 2);
        if (half_height < @as(i32, @intCast(MIN_HEIGHT))) return IcoError.InvalidData;
        const h: u32 = @intCast(half_height);

        return Dimensions { width: w, height: h };
    }

    /// Decodes a BMP DIB entry (BITMAPINFOHEADER + optional palette + bottom-up pixels + 1-bpp AND mask).
    pub static fn readBmp(allocator: std.mem.Allocator, bmp_bytes: []const u8): IcoError!IconImage {
        let reader = ByteReader.init(bmp_bytes);
        const dims = try IconImage.readBmpSize(&reader);
        const w = dims.width;
        const h = dims.height;

        * = try reader.readU16Le(); // planes
        const bits_per_pixel = try reader.readU16Le();
        * = try reader.readU32Le(); // compression
        * = try reader.readU32Le(); // image_size
        * = try reader.readI32Le(); // horz_ppm
        * = try reader.readI32Le(); // vert_ppm
        const colors_used = try reader.readU32Le();
        * = try reader.readU32Le(); // colors_important

        const depth = BmpDepth.fromBitsPerPixel(bits_per_pixel) orelse return IcoError.UnsupportedFormat;
        const max_colors = depth.maxNumColors();
        const num_colors: usize = if (colors_used == 0 || @as(usize, colors_used) > max_colors) max_colors else @as(usize, colors_used);

        // Read BGRA color table entries.
        let color_table = unsafe { allocator.alloc(Rgb, num_colors) } catch return IcoError.OutOfMemory;
        defer { unsafe { allocator.free(color_table); } }
        for (i of 0..num_colors) {
            const blue = try reader.readU8();
            const green = try reader.readU8();
            const red = try reader.readU8();
            * = try reader.readU8(); // reserved
            color_table[i] = Rgb { r: red, g: green, b: blue };
        }

        const num_pixels_u64 = @as(u64, w) * @as(u64, h);
        if (num_pixels_u64 > MAX_PIXELS) return IcoError.ImageTooLarge;
        const num_pixels: usize = @intCast(num_pixels_u64);

        let rgba = unsafe { allocator.alloc(u8, num_pixels * 4) } catch return IcoError.OutOfMemory;
        errdefer { unsafe { allocator.free(rgba); } }
        @memset(rgba, 255);

        const row_data_size: u32 = divCeilU32(w * @as(u32, bits_per_pixel), 8);
        const row_padding_size: usize = @intCast(divCeilU32(row_data_size, 4) * 4 - row_data_size);

        // Read color data bottom-up.
        for (row of 0..h) {
            let start: usize = @as(usize, 4 * (h - row - 1) * w);
            switch (depth) {
                .One => {
                    let col: u32 = 0;
                    for (_b of 0..row_data_size) {
                        const byte = try reader.readU8();
                        for (bit of 0..8) {
                            const shift: u3 = @intCast(7 - bit);
                            const idx: usize = @as(usize, (byte >> shift) & 0x1);
                            if (idx >= color_table.len) return IcoError.InvalidData;
                            const c = color_table[idx];
                            rgba[start] = c.r;
                            rgba[start + 1] = c.g;
                            rgba[start + 2] = c.b;
                            col += 1;
                            if (col == w) break;
                            start += 4;
                        }
                    }
                },
                .Four => {
                    let col: u32 = 0;
                    for (_b of 0..row_data_size) {
                        const byte = try reader.readU8();
                        for (nibble of 0..2) {
                            const shift: u3 = @intCast(4 * (1 - nibble));
                            const idx: usize = @as(usize, (byte >> shift) & 0xF);
                            if (idx >= color_table.len) return IcoError.InvalidData;
                            const c = color_table[idx];
                            rgba[start] = c.r;
                            rgba[start + 1] = c.g;
                            rgba[start + 2] = c.b;
                            col += 1;
                            if (col == w) break;
                            start += 4;
                        }
                    }
                },
                .Eight => {
                    for (_x of 0..w) {
                        const idx: usize = @as(usize, try reader.readU8());
                        if (idx >= color_table.len) return IcoError.InvalidData;
                        const c = color_table[idx];
                        rgba[start] = c.r;
                        rgba[start + 1] = c.g;
                        rgba[start + 2] = c.b;
                        start += 4;
                    }
                },
                .Sixteen => {
                    for (_x of 0..w) {
                        const color = try reader.readU16Le();
                        const red: u32 = @as(u32, (color >> 10) & 0x1F);
                        const green: u32 = @as(u32, (color >> 5) & 0x1F);
                        const blue: u32 = @as(u32, color & 0x1F);
                        rgba[start] = @intCast((red * 255 + 15) / 31);
                        rgba[start + 1] = @intCast((green * 255 + 15) / 31);
                        rgba[start + 2] = @intCast((blue * 255 + 15) / 31);
                        start += 4;
                    }
                },
                .TwentyFour => {
                    for (_x of 0..w) {
                        const blue = try reader.readU8();
                        const green = try reader.readU8();
                        const red = try reader.readU8();
                        rgba[start] = red;
                        rgba[start + 1] = green;
                        rgba[start + 2] = blue;
                        start += 4;
                    }
                },
                .ThirtyTwo => {
                    for (_x of 0..w) {
                        const blue = try reader.readU8();
                        const green = try reader.readU8();
                        const red = try reader.readU8();
                        const alpha = try reader.readU8();
                        rgba[start] = red;
                        rgba[start + 1] = green;
                        rgba[start + 2] = blue;
                        rgba[start + 3] = alpha;
                        start += 4;
                    }
                },
            }
            try reader.skip(row_padding_size);
        }

        // Read 1-bpp AND alpha mask for non-32bpp BMPs (bottom-up, 4-byte aligned rows).
        if (depth != BmpDepth.ThirtyTwo) {
            const row_mask_size = divCeilU32(w, 8);
            const mask_pad: usize = @intCast(divCeilU32(row_mask_size, 4) * 4 - row_mask_size);
            for (row of 0..h) {
                let start: usize = @as(usize, 4 * (h - row - 1) * w);
                let col: u32 = 0;
                for (_b of 0..row_mask_size) {
                    const byte = try reader.readU8();
                    for (bit of 0..8) {
                        const shift: u3 = @intCast(7 - bit);
                        if (((byte >> shift) & 0x1) == 1) {
                            rgba[start + 3] = 0;
                        }
                        col += 1;
                        if (col == w) break;
                        start += 4;
                    }
                }
                try reader.skip(mask_pad);
            }
        }

        return IconImage.fromOwnedRgbaData(allocator, w, h, rgba);
    }

    /// Encodes the image as a BMP DIB (BITMAPINFOHEADER + palette + pixels + AND mask).
    pub fn writeBmpInternal(allocator: std.mem.Allocator, stats: *const ImageStats): IcoError!BmpEncodeResult {
        const w = _.img_width;
        const h = _.img_height;
        const rgba = _.pixels;

        const depth: BmpDepth = if (stats.has_nonbinary_alpha)
            BmpDepth.ThirtyTwo
        else if (!stats.too_many_colors) blk: {
            const n = stats.colors.items.len;
            if (n <= 2) break :blk BmpDepth.One;
            if (n <= 16) break :blk BmpDepth.Four;
            if (w * h < 512) break :blk BmpDepth.TwentyFour;
            break :blk BmpDepth.Eight;
        } else BmpDepth.TwentyFour;

        const bits_per_pixel = depth.bitsPerPixel();
        const num_colors = depth.maxNumColors();
        const use_palette = (depth == BmpDepth.One || depth == BmpDepth.Four || depth == BmpDepth.Eight);

        const rgb_row_data_size = divCeilUsize(@as(usize, w) * @as(usize, bits_per_pixel), 8);
        const rgb_row_size = divCeilUsize(rgb_row_data_size, 4) * 4;
        const rgb_pad = rgb_row_size - rgb_row_data_size;

        const mask_row_data_size = divCeilUsize(@as(usize, w), 8);
        const mask_row_size = divCeilUsize(mask_row_data_size, 4) * 4;
        const mask_pad = mask_row_size - mask_row_data_size;

        const total_size = @as(usize, BMP_HEADER_LEN) + 4 * num_colors + @as(usize, h) * (rgb_row_size + mask_row_size);
        let writer = ByteWriter.init(allocator);
        errdefer writer.deinit();
        try writer.ensureCapacity(total_size);

        // Write BITMAPINFOHEADER (40 bytes).
        try writer.writeU32Le(BMP_HEADER_LEN);
        try writer.writeI32Le(@intCast(w));
        try writer.writeI32Le(@intCast(2 * h));
        try writer.writeU16Le(1); // planes
        try writer.writeU16Le(bits_per_pixel);
        try writer.writeU32Le(0); // compression
        try writer.writeU32Le(0); // image size
        try writer.writeI32Le(0); // horz ppm
        try writer.writeI32Le(0); // vert ppm
        try writer.writeU32Le(0); // colors used
        try writer.writeU32Le(0); // colors important

        // Write BGRA palette entries for indexed depths.
        if (use_palette) {
            for (c of stats.colors.items) {
                try writer.writeU8(c.b);
                try writer.writeU8(c.g);
                try writer.writeU8(c.r);
                try writer.writeU8(0);
            }
            const pad_colors = num_colors - stats.colors.items.len;
            try writer.writeZeros(pad_colors * 4);
        }

        // Write bottom-up color rows.
        for (row of 0..h) {
            let start: usize = @as(usize, 4 * (h - row - 1) * w);
            switch (depth) {
                .One => {
                    let col: u32 = 0;
                    for (_b of 0..rgb_row_data_size) {
                        let byte: u8 = 0;
                        for (bit of 0..8) {
                            const c = Rgb { r: rgba[start], g: rgba[start + 1], b: rgba[start + 2] };
                            const idx = stats.findColorIndex(c) orelse 0;
                            const shift: u3 = @intCast(7 - bit);
                            byte |= @as(u8, @intCast(idx & 0x1)) << shift;
                            col += 1;
                            if (col == w) break;
                            start += 4;
                        }
                        try writer.writeU8(byte);
                    }
                },
                .Four => {
                    let col: u32 = 0;
                    for (_b of 0..rgb_row_data_size) {
                        let byte: u8 = 0;
                        for (nibble of 0..2) {
                            const c = Rgb { r: rgba[start], g: rgba[start + 1], b: rgba[start + 2] };
                            const idx = stats.findColorIndex(c) orelse 0;
                            const shift: u3 = @intCast(4 * (1 - nibble));
                            byte |= @as(u8, @intCast(idx & 0xF)) << shift;
                            col += 1;
                            if (col == w) break;
                            start += 4;
                        }
                        try writer.writeU8(byte);
                    }
                },
                .Eight => {
                    for (_x of 0..w) {
                        const c = Rgb { r: rgba[start], g: rgba[start + 1], b: rgba[start + 2] };
                        const idx = stats.findColorIndex(c) orelse 0;
                        try writer.writeU8(@intCast(idx));
                        start += 4;
                    }
                },
                .Sixteen => {
                    return IcoError.UnsupportedFormat;
                },
                .TwentyFour => {
                    for (_x of 0..w) {
                        try writer.writeU8(rgba[start + 2]);
                        try writer.writeU8(rgba[start + 1]);
                        try writer.writeU8(rgba[start]);
                        start += 4;
                    }
                },
                .ThirtyTwo => {
                    for (_x of 0..w) {
                        try writer.writeU8(rgba[start + 2]);
                        try writer.writeU8(rgba[start + 1]);
                        try writer.writeU8(rgba[start]);
                        try writer.writeU8(rgba[start + 3]);
                        start += 4;
                    }
                },
            }
            if (rgb_pad > 0) try writer.writeZeros(rgb_pad);
        }

        // Write bottom-up 1-bpp AND mask rows.
        for (row of 0..h) {
            let start: usize = @as(usize, 4 * (h - row - 1) * w);
            let col: u32 = 0;
            for (_b of 0..mask_row_data_size) {
                let byte: u8 = 0;
                for (bit of 0..8) {
                    if (rgba[start + 3] == 0) {
                        const shift: u3 = @intCast(7 - bit);
                        byte |= @as(u8, 1) << shift;
                    }
                    col += 1;
                    if (col == w) break;
                    start += 4;
                }
                try writer.writeU8(byte);
            }
            if (mask_pad > 0) try writer.writeZeros(mask_pad);
        }

        const out_data = try writer.toOwnedSlice();
        const num_colors_u8: u8 = if (num_colors >= 256) 0 else @intCast(num_colors);
        return BmpEncodeResult {
            num_colors: num_colors_u8,
            bits_per_pixel: bits_per_pixel,
            data: out_data,
        };
    }

    /// Computes alpha and unique-color statistics used to pick optimal BMP/PNG encoding.
    pub fn computeStats(allocator: std.mem.Allocator): IcoError!ImageStats {
        let stats = ImageStats {
            allocator: allocator,
            has_alpha: false,
            has_nonbinary_alpha: false,
            colors: .empty,
            too_many_colors: false,
        };
        errdefer stats.deinit();

        let start: usize = 0;
        while (start + 3 < _.pixels.len) {
            const alpha = _.pixels[start + 3];
            if (alpha != 255) {
                stats.has_alpha = true;
                if (alpha != 0) {
                    stats.has_nonbinary_alpha = true;
                }
            }
            if (!stats.too_many_colors) {
                try stats.insertColor(Rgb {
                    r: _.pixels[start],
                    g: _.pixels[start + 1],
                    b: _.pixels[start + 2],
                });
            }
            start += 4;
        }
        return stats;
    }
}
