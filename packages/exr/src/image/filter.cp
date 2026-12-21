// Linear-HDR image filters, sanitization, bright-pass bloom extraction, and gradient utilities.

const std = @import("std");
import { ExrError } from "../error.cp";
import { Vec2Usize, clampF32 } from "../math.cp";
import { RgbaF32 } from "./recursive.cp";
import { PixelVecRgbaF32 } from "./pixel_vec.cp";

/// Replace any NaN or infinite component in `pixels` with `replacement` (returns count of sanitized pixels).
pub fn sanitizeNonFiniteRgba(pixels: []RgbaF32, replacement: f32): usize {
    let fixed: usize = 0;
    let i: usize = 0;
    while (i < pixels.len) : (i += 1) {
        const p = pixels[i];
        const r = if (std.math.isFinite(p.r)) p.r else replacement;
        const g = if (std.math.isFinite(p.g)) p.g else replacement;
        const b = if (std.math.isFinite(p.b)) p.b else replacement;
        const a = if (std.math.isFinite(p.a)) p.a else replacement;
        if (!std.math.isFinite(p.r) || !std.math.isFinite(p.g) || !std.math.isFinite(p.b) || !std.math.isFinite(p.a)) {
            pixels[i] = RgbaF32.new(r, g, b, a);
            fixed += 1;
        }
    }
    return fixed;
}

/// Clamp all RGB components of `pixels` to `[min_val, max_val]` (preserving alpha).
pub fn clampRgbRange(pixels: []RgbaF32, min_val: f32, max_val: f32) {
    let i: usize = 0;
    while (i < pixels.len) : (i += 1) {
        const p = pixels[i];
        pixels[i] = RgbaF32.new(
            clampF32(p.r, min_val, max_val),
            clampF32(p.g, min_val, max_val),
            clampF32(p.b, min_val, max_val),
            p.a,
        );
    }
}

/// Extract pixels whose luminance exceeds `threshold` (for HDR bloom / glare pipelines).
pub fn extractBrightPassRgba(
    allocator: std.mem.Allocator,
    src: PixelVecRgbaF32,
    threshold: f32,
): PixelVecRgbaF32 ! ExrError {
    let out = PixelVecRgbaF32.init(allocator, src.resolution, RgbaF32.zero()) catch |e| return e;
    let i: usize = 0;
    while (i < src.pixels.len) : (i += 1) {
        const p = src.pixels[i];
        const lum = p.rgb().luminance();
        if (lum > threshold) {
            const scale = (lum - threshold) / lum;
            out.pixels[i] = RgbaF32.new(p.r * scale, p.g * scale, p.b * scale, p.a);
        }
    }
    return out;
}

/// Apply a separable 1D-then-1D box blur of radius `radius` in linear HDR space.
pub fn boxBlurRgba(
    allocator: std.mem.Allocator,
    src: PixelVecRgbaF32,
    radius: usize,
): PixelVecRgbaF32 ! ExrError {
    if (radius == 0 || src.resolution.x == 0 || src.resolution.y == 0) {
        return src.clone(allocator);
    }

    const w = src.resolution.x;
    const h = src.resolution.y;
    let temp = PixelVecRgbaF32.init(allocator, src.resolution, RgbaF32.zero()) catch |e| return e;
    defer temp.deinit(allocator);
    let out = PixelVecRgbaF32.init(allocator, src.resolution, RgbaF32.zero()) catch |e| return e;

    const r_i32 = radius as i32;

    // Horizontal pass
    let y: usize = 0;
    while (y < h) : (y += 1) {
        let x: usize = 0;
        while (x < w) : (x += 1) {
            let sr: f32 = 0.0;
            let sg: f32 = 0.0;
            let sb: f32 = 0.0;
            let sa: f32 = 0.0;
            let cnt: usize = 0;
            let dx: i32 = -r_i32;
            while (dx <= r_i32) : (dx += 1) {
                const nx = clampCoord((x as i32) + dx, w);
                const p = src.getPixel(nx, y);
                sr += p.r;
                sg += p.g;
                sb += p.b;
                sa += p.a;
                cnt += 1;
            }
            const inv = 1.0 / (cnt as f32);
            temp.setPixel(x, y, RgbaF32.new(sr * inv, sg * inv, sb * inv, sa * inv));
        }
    }

    // Vertical pass
    y = 0;
    while (y < h) : (y += 1) {
        let x: usize = 0;
        while (x < w) : (x += 1) {
            let sr: f32 = 0.0;
            let sg: f32 = 0.0;
            let sb: f32 = 0.0;
            let sa: f32 = 0.0;
            let cnt: usize = 0;
            let dy: i32 = -r_i32;
            while (dy <= r_i32) : (dy += 1) {
                const ny = clampCoord((y as i32) + dy, h);
                const p = temp.getPixel(x, ny);
                sr += p.r;
                sg += p.g;
                sb += p.b;
                sa += p.a;
                cnt += 1;
            }
            const inv = 1.0 / (cnt as f32);
            out.setPixel(x, y, RgbaF32.new(sr * inv, sg * inv, sb * inv, sa * inv));
        }
    }

    return out;
}

/// Apply a separable Gaussian blur with standard deviation `sigma` in linear HDR space.
pub fn gaussianBlurRgba(
    allocator: std.mem.Allocator,
    src: PixelVecRgbaF32,
    sigma: f32,
): PixelVecRgbaF32 ! ExrError {
    if (sigma <= 0.0 || src.resolution.x == 0 || src.resolution.y == 0) {
        return src.clone(allocator);
    }

    const radius: usize = @intFromFloat(@ceil(sigma * 3.0));
    if (radius == 0) return src.clone(allocator);

    const klen = radius * 2 + 1;
    let kernel = unsafe { allocator.alloc(f32, klen) } catch return ExrError.OutOfMemory;
    defer { unsafe { allocator.free(kernel); } }

    const two_sigma_sq = 2.0 * sigma * sigma;
    let ksum: f32 = 0.0;
    let ki: usize = 0;
    while (ki < klen) : (ki += 1) {
        const d: f32 = (ki as f32) - (radius as f32);
        const w_val = @exp(-(d * d) / two_sigma_sq);
        kernel[ki] = w_val;
        ksum += w_val;
    }
    ki = 0;
    while (ki < klen) : (ki += 1) {
        kernel[ki] /= ksum;
    }

    const w = src.resolution.x;
    const h = src.resolution.y;
    let temp = PixelVecRgbaF32.init(allocator, src.resolution, RgbaF32.zero()) catch |e| return e;
    defer temp.deinit(allocator);
    let out = PixelVecRgbaF32.init(allocator, src.resolution, RgbaF32.zero()) catch |e| return e;

    const r_i32 = radius as i32;

    let y: usize = 0;
    while (y < h) : (y += 1) {
        let x: usize = 0;
        while (x < w) : (x += 1) {
            let sr: f32 = 0.0;
            let sg: f32 = 0.0;
            let sb: f32 = 0.0;
            let sa: f32 = 0.0;
            let dx: i32 = -r_i32;
            while (dx <= r_i32) : (dx += 1) {
                const kw = kernel[(dx + r_i32) as usize];
                const p = src.getPixel(clampCoord((x as i32) + dx, w), y);
                sr += p.r * kw;
                sg += p.g * kw;
                sb += p.b * kw;
                sa += p.a * kw;
            }
            temp.setPixel(x, y, RgbaF32.new(sr, sg, sb, sa));
        }
    }

    y = 0;
    while (y < h) : (y += 1) {
        let x: usize = 0;
        while (x < w) : (x += 1) {
            let sr: f32 = 0.0;
            let sg: f32 = 0.0;
            let sb: f32 = 0.0;
            let sa: f32 = 0.0;
            let dy: i32 = -r_i32;
            while (dy <= r_i32) : (dy += 1) {
                const kw = kernel[(dy + r_i32) as usize];
                const p = temp.getPixel(x, clampCoord((y as i32) + dy, h));
                sr += p.r * kw;
                sg += p.g * kw;
                sb += p.b * kw;
                sa += p.a * kw;
            }
            out.setPixel(x, y, RgbaF32.new(sr, sg, sb, sa));
        }
    }

    return out;
}

/// Compute Sobel luminance gradient magnitude map (`[]f32` of length `width * height`).
pub fn sobelLuminanceGradient(
    allocator: std.mem.Allocator,
    src: PixelVecRgbaF32,
): ([]f32) ! ExrError {
    const w = src.resolution.x;
    const h = src.resolution.y;
    let out = unsafe { allocator.alloc(f32, w * h) } catch return ExrError.OutOfMemory;

    let y: usize = 0;
    while (y < h) : (y += 1) {
        let x: usize = 0;
        while (x < w) : (x += 1) {
            const xm = clampCoord((x as i32) - 1, w);
            const xp = clampCoord((x as i32) + 1, w);
            const ym = clampCoord((y as i32) - 1, h);
            const yp = clampCoord((y as i32) + 1, h);

            const tl = src.getPixel(xm, ym).rgb().luminance();
            const tc = src.getPixel(x, ym).rgb().luminance();
            const tr = src.getPixel(xp, ym).rgb().luminance();
            const ml = src.getPixel(xm, y).rgb().luminance();
            const mr = src.getPixel(xp, y).rgb().luminance();
            const bl = src.getPixel(xm, yp).rgb().luminance();
            const bc = src.getPixel(x, yp).rgb().luminance();
            const br = src.getPixel(xp, yp).rgb().luminance();

            const gx = -tl + tr - 2.0 * ml + 2.0 * mr - bl + br;
            const gy = -tl - 2.0 * tc - tr + bl + 2.0 * bc + br;
            out[y * w + x] = @sqrt(gx * gx + gy * gy);
        }
    }
    return out;
}

fn clampCoord(c: i32, limit: usize): usize {
    if (c <= 0) return 0;
    if ((c as usize) >= limit) return limit - 1;
    return c as usize;
}
