// Bounding-box detection and margin cropping for OpenEXR images (e.g. cropping transparent/zero borders).
// Ported from crates.io/exr@1.74.3 `src/image/crop.rs`.

const std = @import("std");
import { ExrError } from "../error.cp";
import { Vec2Usize, Vec2I32, F16 } from "../math.cp";
import { IntegerBounds } from "../meta/attribute.cp";
import { RgbaF32 } from "./recursive.cp";

/// Policy deciding whether a pixel may be discarded during border cropping.
pub enum CropMode: u8 {
    /// Crop pixels where all channels equal zero.
    zero = 0,
    /// Crop pixels where alpha equals zero.
    transparent = 1,
    /// Crop pixels matching a custom epsilon threshold near zero.
    near_zero = 2,
}

/// Computed crop rectangle relative to the source image `(0, 0)..(width, height)`.
pub struct CropWindow {
    pub min_x: usize,
    pub min_y: usize,
    pub width: usize,
    pub height: usize,

    pub fn isEmpty(): bool {
        return _.width == 0 || _.height == 0;
    }

    pub fn toIntegerBounds(source_origin: Vec2I32): IntegerBounds {
        return IntegerBounds {
            position: Vec2I32.new(
                source_origin.x + (_.min_x as i32),
                source_origin.y + (_.min_y as i32),
            ),
            size: Vec2Usize.new(_.width, _.height),
        };
    }
}

/// Detect the tightest non-discardable bounding box over an `RgbaF32` pixel grid.
/// Returns `null` if every pixel in the image is discardable.
pub fn detectCropWindowRgbaF32(
    pixels: []const RgbaF32,
    size: Vec2Usize,
    mode: CropMode,
    epsilon: f32,
): CropWindow? {
    if (size.x == 0 || size.y == 0 || pixels.len < size.area()) return null;

    let min_x: usize = size.x;
    let min_y: usize = size.y;
    let max_x: usize = 0;
    let max_y: usize = 0;
    let found = false;

    let y: usize = 0;
    while (y < size.y) : (y += 1) {
        let x: usize = 0;
        while (x < size.x) : (x += 1) {
            const p = pixels[y * size.x + x];
            const discard = switch (mode) {
                .zero => p.isZero(),
                .transparent => p.isTransparent(),
                .near_zero => @abs(p.r) <= epsilon && @abs(p.g) <= epsilon && @abs(p.b) <= epsilon && @abs(p.a) <= epsilon,
            };
            if (!discard) {
                found = true;
                if (x < min_x) min_x = x;
                if (y < min_y) min_y = y;
                if (x > max_x) max_x = x;
                if (y > max_y) max_y = y;
            }
        }
    }

    if (!found) return null;
    return CropWindow {
        min_x: min_x,
        min_y: min_y,
        width: max_x - min_x + 1,
        height: max_y - min_y + 1,
    };
}

/// Detect the tightest non-zero bounding box over a single `f32` channel.
pub fn detectCropWindowF32(
    samples: []const f32,
    size: Vec2Usize,
    epsilon: f32,
): CropWindow? {
    if (size.x == 0 || size.y == 0 || samples.len < size.area()) return null;

    let min_x: usize = size.x;
    let min_y: usize = size.y;
    let max_x: usize = 0;
    let max_y: usize = 0;
    let found = false;

    let y: usize = 0;
    while (y < size.y) : (y += 1) {
        let x: usize = 0;
        while (x < size.x) : (x += 1) {
            const v = samples[y * size.x + x];
            if (@abs(v) > epsilon) {
                found = true;
                if (x < min_x) min_x = x;
                if (y < min_y) min_y = y;
                if (x > max_x) max_x = x;
                if (y > max_y) max_y = y;
            }
        }
    }

    if (!found) return null;
    return CropWindow {
        min_x: min_x,
        min_y: min_y,
        width: max_x - min_x + 1,
        height: max_y - min_y + 1,
    };
}

/// Crop an `f32` sample plane to `window`, returning a newly allocated buffer of `window.width * window.height`.
pub fn cropSamplesF32(
    allocator: std.mem.Allocator,
    src: []const f32,
    src_size: Vec2Usize,
    window: CropWindow,
): ([]f32) ! ExrError {
    if (window.min_x + window.width > src_size.x || window.min_y + window.height > src_size.y) {
        return ExrError.InvalidBounds;
    }
    let out = unsafe { allocator.alloc(f32, window.width * window.height) } catch return ExrError.OutOfMemory;
    let dy: usize = 0;
    while (dy < window.height) : (dy += 1) {
        const src_row = (window.min_y + dy) * src_size.x + window.min_x;
        const dst_row = dy * window.width;
        @memcpy(out[dst_row .. dst_row + window.width], src[src_row .. src_row + window.width]);
    }
    return out;
}

/// Crop an `F16` sample plane to `window`.
pub fn cropSamplesF16(
    allocator: std.mem.Allocator,
    src: []const F16,
    src_size: Vec2Usize,
    window: CropWindow,
): ([]F16) ! ExrError {
    if (window.min_x + window.width > src_size.x || window.min_y + window.height > src_size.y) {
        return ExrError.InvalidBounds;
    }
    let out = unsafe { allocator.alloc(F16, window.width * window.height) } catch return ExrError.OutOfMemory;
    let dy: usize = 0;
    while (dy < window.height) : (dy += 1) {
        const src_row = (window.min_y + dy) * src_size.x + window.min_x;
        const dst_row = dy * window.width;
        @memcpy(out[dst_row .. dst_row + window.width], src[src_row .. src_row + window.width]);
    }
    return out;
}

/// Crop a `u32` sample plane to `window`.
pub fn cropSamplesU32(
    allocator: std.mem.Allocator,
    src: []const u32,
    src_size: Vec2Usize,
    window: CropWindow,
): ([]u32) ! ExrError {
    if (window.min_x + window.width > src_size.x || window.min_y + window.height > src_size.y) {
        return ExrError.InvalidBounds;
    }
    let out = unsafe { allocator.alloc(u32, window.width * window.height) } catch return ExrError.OutOfMemory;
    let dy: usize = 0;
    while (dy < window.height) : (dy += 1) {
        const src_row = (window.min_y + dy) * src_size.x + window.min_x;
        const dst_row = dy * window.width;
        @memcpy(out[dst_row .. dst_row + window.width], src[src_row .. src_row + window.width]);
    }
    return out;
}

/// Crop an `RgbaF32` pixel buffer to `window`.
pub fn cropRgbaF32(
    allocator: std.mem.Allocator,
    src: []const RgbaF32,
    src_size: Vec2Usize,
    window: CropWindow,
): ([]RgbaF32) ! ExrError {
    if (window.min_x + window.width > src_size.x || window.min_y + window.height > src_size.y) {
        return ExrError.InvalidBounds;
    }
    let out = unsafe { allocator.alloc(RgbaF32, window.width * window.height) } catch return ExrError.OutOfMemory;
    let dy: usize = 0;
    while (dy < window.height) : (dy += 1) {
        const src_row = (window.min_y + dy) * src_size.x + window.min_x;
        const dst_row = dy * window.width;
        @memcpy(out[dst_row .. dst_row + window.width], src[src_row .. src_row + window.width]);
    }
    return out;
}
