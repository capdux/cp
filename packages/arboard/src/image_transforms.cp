// arboard::image_transforms — Clipboard RGBA image transforms (crop, resize, RGB24, grayscale, FNV hash)
const std = @import("std");
import { ArboardError, ImageData } from "./common.cp";

/// Pixel format descriptor for clipboard image conversion pipelines.
pub const PixelFormat = enum {
    Rgba8,
    Bgra8,
    Rgb8,
    Bgr8,
    Gray8,

    pub fn bytesPerPixel(): usize {
        return switch (_) {
            .Rgba8, .Bgra8 => 4,
            .Rgb8, .Bgr8 => 3,
            .Gray8 => 1,
        };
    }

    pub fn hasAlpha(): bool {
        return _ == .Rgba8 or _ == .Bgra8;
    }

    pub fn label(): []const u8 {
        return switch (_) {
            .Rgba8 => "rgba8",
            .Bgra8 => "bgra8",
            .Rgb8 => "rgb8",
            .Bgr8 => "bgr8",
            .Gray8 => "gray8",
        };
    }
};

/// Rectangular crop region within an `ImageData`.
pub struct ImageRect {
    pub x: usize,
    pub y: usize,
    pub width: usize,
    pub height: usize,

    pub fn fitsIn(img_w: usize, img_h: usize): bool {
        if (_.width == 0 or _.height == 0) return false;
        return _.x + _.width <= img_w and _.y + _.height <= img_h;
    }
}

/// Crop a rectangular sub-region out of an `ImageData`.
pub fn cropImage(allocator: std.mem.Allocator, img: ImageData, rect: ImageRect): !ImageData {
    if (!rect.fitsIn(img.width, img.height)) return ArboardError.InvalidImageData;
    const row_bytes = rect.width * 4;
    let out = try unsafe { allocator.alloc(u8, rect.height * row_bytes) };
    let y: usize = 0;
    while (y < rect.height) : (y += 1) {
        const src_off = ((rect.y + y) * img.width + rect.x) * 4;
        const dst_off = y * row_bytes;
        @memcpy(out[dst_off .. dst_off + row_bytes], img.bytes[src_off .. src_off + row_bytes]);
    }
    return .{ .width = rect.width, .height = rect.height, .bytes = out };
}

/// Resize an `ImageData` using nearest-neighbor sampling.
pub fn resizeNearest(allocator: std.mem.Allocator, img: ImageData, new_w: usize, new_h: usize): !ImageData {
    if (new_w == 0 or new_h == 0 or img.width == 0 or img.height == 0) return ArboardError.InvalidImageData;
    let out = try unsafe { allocator.alloc(u8, new_w * new_h * 4) };
    let y: usize = 0;
    while (y < new_h) : (y += 1) {
        const sy = (y * img.height) / new_h;
        let x: usize = 0;
        while (x < new_w) : (x += 1) {
            const sx = (x * img.width) / new_w;
            const src_off = (sy * img.width + sx) * 4;
            const dst_off = (y * new_w + x) * 4;
            out[dst_off + 0] = img.bytes[src_off + 0];
            out[dst_off + 1] = img.bytes[src_off + 1];
            out[dst_off + 2] = img.bytes[src_off + 2];
            out[dst_off + 3] = img.bytes[src_off + 3];
        }
    }
    return .{ .width = new_w, .height = new_h, .bytes = out };
}

/// Convert packed 24-bit RGB888 pixels into an opaque RGBA8888 `ImageData`.
pub fn imageFromRgb24(allocator: std.mem.Allocator, width: usize, height: usize, rgb: []const u8): !ImageData {
    const pixels = width * height;
    if (width == 0 or height == 0 or rgb.len != pixels * 3) return ArboardError.InvalidImageData;
    let out = try unsafe { allocator.alloc(u8, pixels * 4) };
    let i: usize = 0;
    while (i < pixels) : (i += 1) {
        out[i * 4 + 0] = rgb[i * 3 + 0];
        out[i * 4 + 1] = rgb[i * 3 + 1];
        out[i * 4 + 2] = rgb[i * 3 + 2];
        out[i * 4 + 3] = 255;
    }
    return .{ .width = width, .height = height, .bytes = out };
}

/// Convert an RGBA8888 `ImageData` into packed 24-bit RGB888 (dropping alpha).
pub fn imageToRgb24(allocator: std.mem.Allocator, img: ImageData): ![]u8 {
    const pixels = img.pixelCount();
    let out = try unsafe { allocator.alloc(u8, pixels * 3) };
    let i: usize = 0;
    while (i < pixels) : (i += 1) {
        out[i * 3 + 0] = img.bytes[i * 4 + 0];
        out[i * 3 + 1] = img.bytes[i * 4 + 1];
        out[i * 3 + 2] = img.bytes[i * 4 + 2];
    }
    return out;
}

/// Convert an RGBA8888 `ImageData` to 8-bit luma grayscale using BT.709 integer weights.
pub fn imageToGrayscale(allocator: std.mem.Allocator, img: ImageData): ![]u8 {
    const pixels = img.pixelCount();
    let out = try unsafe { allocator.alloc(u8, pixels) };
    let i: usize = 0;
    while (i < pixels) : (i += 1) {
        const r = @as(u32, img.bytes[i * 4 + 0]);
        const g = @as(u32, img.bytes[i * 4 + 1]);
        const b = @as(u32, img.bytes[i * 4 + 2]);
        out[i] = @intCast((r * 54 + g * 183 + b * 19) >> 8);
    }
    return out;
}

/// Composite an RGBA8888 `ImageData` over a solid background RGB color (flattening alpha).
pub fn flattenOverBackground(allocator: std.mem.Allocator, img: ImageData, bg_r: u8, bg_g: u8, bg_b: u8): !ImageData {
    let out = try unsafe { allocator.alloc(u8, img.bytes.len) };
    let i: usize = 0;
    while (i + 3 < img.bytes.len) : (i += 4) {
        const a = @as(u32, img.bytes[i + 3]);
        const inv = 255 - a;
        out[i + 0] = @intCast((@as(u32, img.bytes[i + 0]) * a + @as(u32, bg_r) * inv + 127) / 255);
        out[i + 1] = @intCast((@as(u32, img.bytes[i + 1]) * a + @as(u32, bg_g) * inv + 127) / 255);
        out[i + 2] = @intCast((@as(u32, img.bytes[i + 2]) * a + @as(u32, bg_b) * inv + 127) / 255);
        out[i + 3] = 255;
    }
    return .{ .width = img.width, .height = img.height, .bytes = out };
}

/// Compute a 64-bit FNV-1a content hash over an `ImageData` (dimensions + RGBA bytes) for dedup.
pub fn computeImageFingerprint(img: ImageData): u64 {
    let h: u64 = 0xcbf29ce484222325;
    h = (h ^ @as(u64, img.width)) *% 0x100000001b3;
    h = (h ^ @as(u64, img.height)) *% 0x100000001b3;
    for (b of img.bytes) {
        h = (h ^ @as(u64, b)) *% 0x100000001b3;
    }
    return h;
}
