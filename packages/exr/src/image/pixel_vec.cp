// 2D pixel grid containers (PixelVec) for RGBA and RGB OpenEXR images.
// Ported from crates.io/exr@1.74.3 `src/image/pixel_vec.rs`.

const std = @import("std");
import { ExrError, checkedMulUsize } from "../error.cp";
import { Vec2Usize, F16 } from "../math.cp";
import { RgbF32, RgbaF32, RgbF16, RgbaF16 } from "./recursive.cp";

/// Row-major 2D grid of `RgbaF32` pixels (`resolution.x * resolution.y`).
pub struct PixelVecRgbaF32 {
    pub resolution: Vec2Usize,
    pub pixels: []RgbaF32,

    pub static fn init(allocator: std.mem.Allocator, resolution: Vec2Usize, fill: RgbaF32): PixelVecRgbaF32 ! ExrError {
        const count = checkedMulUsize(resolution.x, resolution.y) catch return ExrError.IntegerOverflow;
        let buf = unsafe { allocator.alloc(RgbaF32, count) } catch return ExrError.OutOfMemory;
        let i: usize = 0;
        while (i < count) : (i += 1) {
            buf[i] = fill;
        }
        return PixelVecRgbaF32 {
            resolution: resolution,
            pixels: buf,
        };
    }

    pub fn getPixel(x: usize, y: usize): RgbaF32 {
        return _.pixels[y * _.resolution.x + x];
    }

    pub fn setPixel(*_, x: usize, y: usize, pixel: RgbaF32) {
        _.pixels[y * _.resolution.x + x] = pixel;
    }

    pub fn pixelCount(): usize {
        return _.pixels.len;
    }

    pub fn clone(allocator: std.mem.Allocator): PixelVecRgbaF32 ! ExrError {
        const buf = unsafe { allocator.alloc(RgbaF32, _.pixels.len) } catch return ExrError.OutOfMemory;
        @memcpy(buf, _.pixels);
        return PixelVecRgbaF32 {
            resolution: _.resolution,
            pixels: buf,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.pixels.len > 0) unsafe { allocator.free(_.pixels); }
        _.pixels = &[];
        _.resolution = Vec2Usize.zero();
    }
}

/// Row-major 2D grid of `RgbF32` pixels (`resolution.x * resolution.y`).
pub struct PixelVecRgbF32 {
    pub resolution: Vec2Usize,
    pub pixels: []RgbF32,

    pub static fn init(allocator: std.mem.Allocator, resolution: Vec2Usize, fill: RgbF32): PixelVecRgbF32 ! ExrError {
        const count = checkedMulUsize(resolution.x, resolution.y) catch return ExrError.IntegerOverflow;
        let buf = unsafe { allocator.alloc(RgbF32, count) } catch return ExrError.OutOfMemory;
        let i: usize = 0;
        while (i < count) : (i += 1) {
            buf[i] = fill;
        }
        return PixelVecRgbF32 {
            resolution: resolution,
            pixels: buf,
        };
    }

    pub fn getPixel(x: usize, y: usize): RgbF32 {
        return _.pixels[y * _.resolution.x + x];
    }

    pub fn setPixel(*_, x: usize, y: usize, pixel: RgbF32) {
        _.pixels[y * _.resolution.x + x] = pixel;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.pixels.len > 0) unsafe { allocator.free(_.pixels); }
        _.pixels = &[];
        _.resolution = Vec2Usize.zero();
    }
}

/// Row-major 2D grid of `RgbaF16` pixels (`resolution.x * resolution.y`).
pub struct PixelVecRgbaF16 {
    pub resolution: Vec2Usize,
    pub pixels: []RgbaF16,

    pub static fn init(allocator: std.mem.Allocator, resolution: Vec2Usize, fill: RgbaF16): PixelVecRgbaF16 ! ExrError {
        const count = checkedMulUsize(resolution.x, resolution.y) catch return ExrError.IntegerOverflow;
        let buf = unsafe { allocator.alloc(RgbaF16, count) } catch return ExrError.OutOfMemory;
        let i: usize = 0;
        while (i < count) : (i += 1) {
            buf[i] = fill;
        }
        return PixelVecRgbaF16 {
            resolution: resolution,
            pixels: buf,
        };
    }

    pub fn getPixel(x: usize, y: usize): RgbaF16 {
        return _.pixels[y * _.resolution.x + x];
    }

    pub fn setPixel(*_, x: usize, y: usize, pixel: RgbaF16) {
        _.pixels[y * _.resolution.x + x] = pixel;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.pixels.len > 0) unsafe { allocator.free(_.pixels); }
        _.pixels = &[];
        _.resolution = Vec2Usize.zero();
    }
}

/// Row-major 2D grid of `RgbF16` pixels (`resolution.x * resolution.y`).
pub struct PixelVecRgbF16 {
    pub resolution: Vec2Usize,
    pub pixels: []RgbF16,

    pub static fn init(allocator: std.mem.Allocator, resolution: Vec2Usize, fill: RgbF16): PixelVecRgbF16 ! ExrError {
        const count = checkedMulUsize(resolution.x, resolution.y) catch return ExrError.IntegerOverflow;
        let buf = unsafe { allocator.alloc(RgbF16, count) } catch return ExrError.OutOfMemory;
        let i: usize = 0;
        while (i < count) : (i += 1) {
            buf[i] = fill;
        }
        return PixelVecRgbF16 {
            resolution: resolution,
            pixels: buf,
        };
    }

    pub fn getPixel(x: usize, y: usize): RgbF16 {
        return _.pixels[y * _.resolution.x + x];
    }

    pub fn setPixel(*_, x: usize, y: usize, pixel: RgbF16) {
        _.pixels[y * _.resolution.x + x] = pixel;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.pixels.len > 0) unsafe { allocator.free(_.pixels); }
        _.pixels = &[];
        _.resolution = Vec2Usize.zero();
    }
}
