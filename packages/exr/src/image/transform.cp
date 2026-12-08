// HDR geometric transformations, window padding, and Porter-Duff compositing for OpenEXR images.

const std = @import("std");
import { ExrError, checkedMulUsize } from "../error.cp";
import { Vec2Usize, Vec2I32, minUsize } from "../math.cp";
import { IntegerBounds } from "../meta/attribute.cp";
import { RgbaF32, RgbF32 } from "./recursive.cp";
import { PixelVecRgbaF32 } from "./pixel_vec.cp";
import { sampleBilinearRgba } from "./envmap.cp";

/// Flip an `RgbaF32` pixel grid horizontally (left-to-right) in place.
pub fn flipHorizontalRgba(pixels: []RgbaF32, size: Vec2Usize) {
    if (size.x <= 1 || size.y == 0) return;
    let y: usize = 0;
    while (y < size.y) : (y += 1) {
        const row = y * size.x;
        let x: usize = 0;
        const half = size.x / 2;
        while (x < half) : (x += 1) {
            const opp = size.x - 1 - x;
            const tmp = pixels[row + x];
            pixels[row + x] = pixels[row + opp];
            pixels[row + opp] = tmp;
        }
    }
}

/// Flip an `RgbaF32` pixel grid vertically (top-to-bottom) in place.
pub fn flipVerticalRgba(pixels: []RgbaF32, size: Vec2Usize) {
    if (size.x == 0 || size.y <= 1) return;
    const half_y = size.y / 2;
    let y: usize = 0;
    while (y < half_y) : (y += 1) {
        const top_row = y * size.x;
        const bot_row = (size.y - 1 - y) * size.x;
        let x: usize = 0;
        while (x < size.x) : (x += 1) {
            const tmp = pixels[top_row + x];
            pixels[top_row + x] = pixels[bot_row + x];
            pixels[bot_row + x] = tmp;
        }
    }
}

/// Rotate an `RgbaF32` pixel grid 90 degrees clockwise, returning a new `PixelVecRgbaF32`.
pub fn rotate90CwRgba(
    allocator: std.mem.Allocator,
    src: PixelVecRgbaF32,
): PixelVecRgbaF32 ! ExrError {
    const dst_size = Vec2Usize.new(src.resolution.y, src.resolution.x);
    let dst = PixelVecRgbaF32.init(allocator, dst_size, RgbaF32.zero()) catch |e| return e;

    let y: usize = 0;
    while (y < src.resolution.y) : (y += 1) {
        let x: usize = 0;
        while (x < src.resolution.x) : (x += 1) {
            const nx = src.resolution.y - 1 - y;
            const ny = x;
            dst.setPixel(nx, ny, src.getPixel(x, y));
        }
    }
    return dst;
}

/// Rotate an `RgbaF32` pixel grid 90 degrees counter-clockwise.
pub fn rotate90CcwRgba(
    allocator: std.mem.Allocator,
    src: PixelVecRgbaF32,
): PixelVecRgbaF32 ! ExrError {
    const dst_size = Vec2Usize.new(src.resolution.y, src.resolution.x);
    let dst = PixelVecRgbaF32.init(allocator, dst_size, RgbaF32.zero()) catch |e| return e;

    let y: usize = 0;
    while (y < src.resolution.y) : (y += 1) {
        let x: usize = 0;
        while (x < src.resolution.x) : (x += 1) {
            const nx = y;
            const ny = src.resolution.x - 1 - x;
            dst.setPixel(nx, ny, src.getPixel(x, y));
        }
    }
    return dst;
}

/// Resize an `RgbaF32` pixel grid to `new_size` using bilinear interpolation in linear HDR space.
pub fn resizeBilinearRgba(
    allocator: std.mem.Allocator,
    src: PixelVecRgbaF32,
    new_size: Vec2Usize,
): PixelVecRgbaF32 ! ExrError {
    if (new_size.x == 0 || new_size.y == 0) return ExrError.InvalidBounds;
    let dst = PixelVecRgbaF32.init(allocator, new_size, RgbaF32.zero()) catch |e| return e;

    const sx_scale: f32 = if (new_size.x > 1) ((src.resolution.x - 1) as f32) / ((new_size.x - 1) as f32) else 0.0;
    const sy_scale: f32 = if (new_size.y > 1) ((src.resolution.y - 1) as f32) / ((new_size.y - 1) as f32) else 0.0;

    let y: usize = 0;
    while (y < new_size.y) : (y += 1) {
        let x: usize = 0;
        while (x < new_size.x) : (x += 1) {
            const p = sampleBilinearRgba(src.pixels, src.resolution, (x as f32) * sx_scale, (y as f32) * sy_scale, false);
            dst.setPixel(x, y, p);
        }
    }
    return dst;
}

/// Blend mode for HDR layer compositing.
pub enum BlendMode: u8 {
    /// Premultiplied Porter-Duff `over` (`fg + bg * (1 - fg.a)`).
    over = 0,
    /// Linear additive blend (`fg + bg`).
    add = 1,
    /// Component-wise multiply (`fg * bg`).
    multiply = 2,
    /// Replace destination with foreground.
    replace = 3,
}

/// Composite `fg` over `bg` at pixel offset `(offset_x, offset_y)` into `bg` in place.
pub fn compositeRgbaInPlace(
    bg: *PixelVecRgbaF32,
    fg: PixelVecRgbaF32,
    offset: Vec2I32,
    mode: BlendMode,
) {
    let fy: usize = 0;
    while (fy < fg.resolution.y) : (fy += 1) {
        const by_i32 = offset.y + (fy as i32);
        if (by_i32 < 0 || (by_i32 as usize) >= bg.resolution.y) continue;
        const by = by_i32 as usize;

        let fx: usize = 0;
        while (fx < fg.resolution.x) : (fx += 1) {
            const bx_i32 = offset.x + (fx as i32);
            if (bx_i32 < 0 || (bx_i32 as usize) >= bg.resolution.x) continue;
            const bx = bx_i32 as usize;

            const f = fg.getPixel(fx, fy);
            const b = bg.getPixel(bx, by);
            const out: RgbaF32 = switch (mode) {
                .over => blk: {
                    const inv_a = 1.0 - f.a;
                    break :blk RgbaF32.new(
                        f.r + b.r * inv_a,
                        f.g + b.g * inv_a,
                        f.b + b.b * inv_a,
                        f.a + b.a * inv_a,
                    );
                },
                .add => RgbaF32.new(f.r + b.r, f.g + b.g, f.b + b.b, f.a + b.a),
                .multiply => RgbaF32.new(f.r * b.r, f.g * b.g, f.b * b.b, f.a * b.a),
                .replace => f,
            };
            bg.setPixel(bx, by, out);
        }
    }
}

/// Expand or crop a `dataWindow` pixel grid to match a `displayWindow`, filling out-of-bounds
/// pixels with `fill_color` (standard OpenEXR data-window to display-window alignment).
pub fn alignDataWindowToDisplayWindow(
    allocator: std.mem.Allocator,
    data_pixels: PixelVecRgbaF32,
    data_window: IntegerBounds,
    display_window: IntegerBounds,
    fill_color: RgbaF32,
): PixelVecRgbaF32 ! ExrError {
    let out = PixelVecRgbaF32.init(allocator, display_window.size, fill_color) catch |e| return e;
    const rel_offset = Vec2I32.new(
        data_window.position.x - display_window.position.x,
        data_window.position.y - display_window.position.y,
    );
    compositeRgbaInPlace(&out, data_pixels, rel_offset, .replace);
    return out;
}
