// Source: cp/lib/gfx/raster2d.cp (Lightweight Anti-Aliased 2D Software Rasterizer, TrueType Outline Rasterizer & Text Shaper)
// Pure CP 2D RGBA8 software rasterizer with Porter-Duff source-over alpha blending,
// clip rect, Xiaolin Wu AA lines, SDF rounded rects/circles, scanline AA polygons,
// TrueType quadratic Bezier outline rasterization, built-in 8x8 fallback glyphs, and text shaping.

const std = @import("std");
import { ManagedVec } from "cap:col";
import {
    findSfntTable,
    parseTtfHead,
    parseTtfHhea,
    parseTtfNumGlyphs,
    parseTtfHmtx,
    lookupCmapGlyph,
} from "./ttf.cp";

/// Errors returned by 2D rasterization and text shaping operations.
pub err RasterError {
    InvalidDimensions,
    InvalidArgument,
    OutOfMemory,
    InvalidFont,
    GlyphNotFound,
}

/// 8-bit per channel straight-alpha RGBA color.
pub struct ColorRgba {
    r: u8 = 0,
    g: u8 = 0,
    b: u8 = 0,
    a: u8 = 255,

    pub static fn rgba(r: u8, g: u8, b: u8, a: u8): ColorRgba {
        return ColorRgba{ r: r, g: g, b: b, a: a };
    }

    pub static fn rgb(r: u8, g: u8, b: u8): ColorRgba {
        return ColorRgba{ r: r, g: g, b: b, a: 255 };
    }

    pub static fn black(): ColorRgba {
        return ColorRgba{ r: 0, g: 0, b: 0, a: 255 };
    }

    pub static fn white(): ColorRgba {
        return ColorRgba{ r: 255, g: 255, b: 255, a: 255 };
    }

    pub static fn transparent(): ColorRgba {
        return ColorRgba{ r: 0, g: 0, b: 0, a: 0 };
    }
}

/// Integer pixel clipping rectangle.
pub struct ClipRect {
    x: i32 = 0,
    y: i32 = 0,
    w: i32 = 0,
    h: i32 = 0,

    pub static fn init(x: i32, y: i32, w: i32, h: i32): ClipRect {
        return ClipRect{ x: x, y: y, w: w, h: h };
    }
}

/// Porter-Duff / W3C Compositing & Blending modes for `Canvas2D`.
pub enum BlendMode {
    Normal,
    Multiply,
    Screen,
    Overlay,
    Darken,
    Lighten,
}

fn blendChannel(mode: BlendMode, cb: f64, cs: f64): f64 {
    return switch (mode) {
        .Normal => cs,
        .Multiply => cb * cs,
        .Screen => cb + cs - cb * cs,
        .Overlay => if (cb <= 0.5) (2.0 * cb * cs) else (1.0 - 2.0 * (1.0 - cb) * (1.0 - cs)),
        .Darken => if (cb < cs) cb else cs,
        .Lighten => if (cb > cs) cb else cs,
    };
}

/// 2D floating-point coordinate.
pub struct Point2F {
    x: f64 = 0.0,
    y: f64 = 0.0,

    pub static fn init(x: f64, y: f64): Point2F {
        return Point2F{ x: x, y: y };
    }
}

/// Quadratic Bezier curve segment `(x0, y0) -> (cx, cy) -> (x1, y1)`.
pub struct QuadSegment {
    x0: f64 = 0.0,
    y0: f64 = 0.0,
    cx: f64 = 0.0,
    cy: f64 = 0.0,
    x1: f64 = 0.0,
    y1: f64 = 0.0,

    pub static fn line(x0: f64, y0: f64, x1: f64, y1: f64): QuadSegment {
        return QuadSegment{
            x0: x0,
            y0: y0,
            cx: (x0 + x1) * 0.5,
            cy: (y0 + y1) * 0.5,
            x1: x1,
            y1: y1,
        };
    }

    pub static fn quad(x0: f64, y0: f64, cx: f64, cy: f64, x1: f64, y1: f64): QuadSegment {
        return QuadSegment{
            x0: x0,
            y0: y0,
            cx: cx,
            cy: cy,
            x1: x1,
            y1: y1,
        };
    }
}

fn clamp01(v: f64): f64 {
    if (v <= 0.0) return 0.0;
    if (v >= 1.0) return 1.0;
    return v;
}

fn clampU8(v: f64): u8 {
    if (v <= 0.0) return 0;
    if (v >= 255.0) return 255;
    return @as(u8, @intFromFloat(v + 0.5));
}

fn floorI32(v: f64): i32 {
    return @as(i32, @intFromFloat(std.math.floor(v)));
}

fn ceilI32(v: f64): i32 {
    return @as(i32, @intFromFloat(std.math.ceil(v)));
}

fn fpart(x: f64): f64 {
    return x - std.math.floor(x);
}

fn rfpart(x: f64): f64 {
    return 1.0 - fpart(x);
}

fn absF64(x: f64): f64 {
    return if (x < 0.0) -x else x;
}

fn maxF64(a: f64, b: f64): f64 {
    return if (a > b) a else b;
}

fn minF64(a: f64, b: f64): f64 {
    return if (a < b) a else b;
}

fn readU16BE(data: []const u8, off: usize): u16 {
    return ((data[off] as u16) << 8) | (data[off + 1] as u16);
}

fn readI16BE(data: []const u8, off: usize): i16 {
    const raw = readU16BE(data, off);
    if (raw >= 0x8000) {
        return ((raw as i32) - 65536) as i16;
    }
    return raw as i16;
}

fn readU32BE(data: []const u8, off: usize): u32 {
    return ((data[off] as u32) << 24)
        | ((data[off + 1] as u32) << 16)
        | ((data[off + 2] as u32) << 8)
        | (data[off + 3] as u32);
}

// ============================================================================
// 1. Canvas2D — RGBA8 Software Rasterizer with AA, Alpha Blending & Clipping
// ============================================================================

/// Straight-alpha RGBA8 2D software canvas with clipping stack, blend modes and anti-aliased primitives.
pub struct Canvas2D {
    allocator: std.mem.Allocator = undefined,
    width: u32 = 0,
    height: u32 = 0,
    pixels: []u8 = [],
    clip: ClipRect = ClipRect{},
    clip_stack: [16]ClipRect = [ClipRect{}; 16],
    clip_depth: usize = 0,
    blend_mode: BlendMode = BlendMode.Normal,

    /// Allocates a new RGBA8 canvas initialized to transparent black (`0, 0, 0, 0`).
    pub static fn init(alloc: std.mem.Allocator, width: u32, height: u32): Canvas2D ! RasterError {
        if (width == 0 || height == 0) {
            return RasterError.InvalidDimensions;
        }
        const total_pixels = (@as(usize, width)) * (@as(usize, height));
        const byte_len = total_pixels * 4;
        const buf = unsafe { alloc.alloc(u8, byte_len) } catch return RasterError.OutOfMemory;
        @memset(buf, 0);
        return Canvas2D{
            allocator: alloc,
            width: width,
            height: height,
            pixels: buf,
            clip: ClipRect{
                x: 0,
                y: 0,
                w: width as i32,
                h: height as i32,
            },
            clip_stack: [ClipRect{}; 16],
            clip_depth: 0,
            blend_mode: BlendMode.Normal,
        };
    }

    /// Releases the underlying pixel buffer.
    pub fn deinit(*_) {
        if (_.pixels.len > 0) {
            unsafe {
                _.allocator.free(_.pixels);
            }
            _.pixels = [];
        }
        _.width = 0;
        _.height = 0;
    }

    /// Returns a read-only view of the tightly packed RGBA8 pixel buffer.
    pub fn bytes(): []const u8 {
        return _.pixels;
    }

    /// Returns the pixel at `(x, y)`, or transparent black if out of bounds.
    pub fn pixel(x: i32, y: i32): ColorRgba {
        if (x < 0 || y < 0 || x >= (_.width as i32) || y >= (_.height as i32)) {
            return ColorRgba.transparent();
        }
        const idx = ((y as usize) * (_.width as usize) + (x as usize)) * 4;
        return ColorRgba{
            r: _.pixels[idx],
            g: _.pixels[idx + 1],
            b: _.pixels[idx + 2],
            a: _.pixels[idx + 3],
        };
    }

    /// Sets the active clipping rectangle, clamped to canvas bounds.
    pub fn setClip(*_, x: i32, y: i32, w: i32, h: i32) {
        let x0 = x;
        let y0 = y;
        let x1 = x + w;
        let y1 = y + h;
        const max_w = _.width as i32;
        const max_h = _.height as i32;
        if (x0 < 0) x0 = 0;
        if (y0 < 0) y0 = 0;
        if (x1 > max_w) x1 = max_w;
        if (y1 > max_h) y1 = max_h;
        if (x1 < x0) x1 = x0;
        if (y1 < y0) y1 = y0;
        _.clip = ClipRect{
            x: x0,
            y: y0,
            w: x1 - x0,
            h: y1 - y0,
        };
    }

    /// Resets the clipping rectangle to the entire canvas and clears the clip stack.
    pub fn resetClip(*_) {
        _.clip_depth = 0;
        _.clip = ClipRect{
            x: 0,
            y: 0,
            w: _.width as i32,
            h: _.height as i32,
        };
    }

    /// Pushes the current clip rectangle onto the clip stack (up to 16 nested levels)
    /// and sets the active clip to the intersection of the current clip and `rect`.
    pub fn pushClip(*_, rect: ClipRect): bool {
        if (_.clip_depth >= 16) return false;
        _.clip_stack[_.clip_depth] = _.clip;
        _.clip_depth += 1;

        let x0 = rect.x;
        let y0 = rect.y;
        let x1 = rect.x + rect.w;
        let y1 = rect.y + rect.h;

        const cur_x0 = _.clip.x;
        const cur_y0 = _.clip.y;
        const cur_x1 = _.clip.x + _.clip.w;
        const cur_y1 = _.clip.y + _.clip.h;

        if (x0 < cur_x0) x0 = cur_x0;
        if (y0 < cur_y0) y0 = cur_y0;
        if (x1 > cur_x1) x1 = cur_x1;
        if (y1 > cur_y1) y1 = cur_y1;
        if (x1 < x0) x1 = x0;
        if (y1 < y0) y1 = y0;

        _.clip = ClipRect{
            x: x0,
            y: y0,
            w: x1 - x0,
            h: y1 - y0,
        };
        return true;
    }

    /// Pops the top clipping rectangle from the clip stack and restores it.
    pub fn popClip(*_): bool {
        if (_.clip_depth == 0) return false;
        _.clip_depth -= 1;
        _.clip = _.clip_stack[_.clip_depth];
        return true;
    }

    /// Returns the current nesting depth of the clip stack.
    pub fn clipDepth(): usize {
        return _.clip_depth;
    }

    /// Sets the active pixel blending mode (`Normal`, `Multiply`, `Screen`, `Overlay`, `Darken`, `Lighten`).
    pub fn setBlendMode(*_, mode: BlendMode) {
        _.blend_mode = mode;
    }

    /// Returns the active pixel blending mode.
    pub fn getBlendMode(): BlendMode {
        return _.blend_mode;
    }

    /// Clears the entire canvas buffer to `color` (ignoring clip).
    pub fn clear(*_, color: ColorRgba) {
        let i: usize = 0;
        while (i + 3 < _.pixels.len) : (i += 4) {
            _.pixels[i] = color.r;
            _.pixels[i + 1] = color.g;
            _.pixels[i + 2] = color.b;
            _.pixels[i + 3] = color.a;
        }
    }

    /// Porter-Duff `source-over` straight-alpha blend of `color` modulated by `coverage` (`0.0..=1.0`),
    /// respecting the active `BlendMode`.
    pub fn blendPixel(*_, x: i32, y: i32, color: ColorRgba, coverage: f64) {
        if (x < _.clip.x || y < _.clip.y || x >= _.clip.x + _.clip.w || y >= _.clip.y + _.clip.h) {
            return;
        }
        const cov = clamp01(coverage);
        if (cov <= 0.0 || color.a == 0) return;

        const idx = ((y as usize) * (_.width as usize) + (x as usize)) * 4;
        const src_a = ((color.a as f64) / 255.0) * cov;
        const dst_a = (_.pixels[idx + 3] as f64) / 255.0;

        if (_.blend_mode == BlendMode.Normal) {
            if (src_a >= 0.999999) {
                _.pixels[idx] = color.r;
                _.pixels[idx + 1] = color.g;
                _.pixels[idx + 2] = color.b;
                _.pixels[idx + 3] = 255;
                return;
            }
            const inv_src_a = 1.0 - src_a;
            const out_a = src_a + dst_a * inv_src_a;
            if (out_a <= 1e-7) {
                _.pixels[idx] = 0;
                _.pixels[idx + 1] = 0;
                _.pixels[idx + 2] = 0;
                _.pixels[idx + 3] = 0;
                return;
            }
            const dst_weight = dst_a * inv_src_a;
            const out_r = ((color.r as f64) * src_a + (_.pixels[idx] as f64) * dst_weight) / out_a;
            const out_g = ((color.g as f64) * src_a + (_.pixels[idx + 1] as f64) * dst_weight) / out_a;
            const out_b = ((color.b as f64) * src_a + (_.pixels[idx + 2] as f64) * dst_weight) / out_a;

            _.pixels[idx] = clampU8(out_r);
            _.pixels[idx + 1] = clampU8(out_g);
            _.pixels[idx + 2] = clampU8(out_b);
            _.pixels[idx + 3] = clampU8(out_a * 255.0);
            return;
        }

        // General W3C Compositing & Blending (source-over with separable blend function B(Cb, Cs))
        const inv_src_a = 1.0 - src_a;
        const out_a = src_a + dst_a * inv_src_a;
        if (out_a <= 1e-7) {
            _.pixels[idx] = 0;
            _.pixels[idx + 1] = 0;
            _.pixels[idx + 2] = 0;
            _.pixels[idx + 3] = 0;
            return;
        }
        const sr = (color.r as f64) / 255.0;
        const sg = (color.g as f64) / 255.0;
        const sb = (color.b as f64) / 255.0;
        const dr = (_.pixels[idx] as f64) / 255.0;
        const dg = (_.pixels[idx + 1] as f64) / 255.0;
        const db = (_.pixels[idx + 2] as f64) / 255.0;

        const br = blendChannel(_.blend_mode, dr, sr);
        const bg = blendChannel(_.blend_mode, dg, sg);
        const bb = blendChannel(_.blend_mode, db, sb);

        const w_dst = inv_src_a * dst_a;
        const w_src = (1.0 - dst_a) * src_a;
        const w_both = src_a * dst_a;

        const out_r = (w_dst * dr + w_src * sr + w_both * br) / out_a;
        const out_g = (w_dst * dg + w_src * sg + w_both * bg) / out_a;
        const out_b = (w_dst * db + w_src * sb + w_both * bb) / out_a;

        _.pixels[idx] = clampU8(out_r * 255.0);
        _.pixels[idx + 1] = clampU8(out_g * 255.0);
        _.pixels[idx + 2] = clampU8(out_b * 255.0);
        _.pixels[idx + 3] = clampU8(out_a * 255.0);
    }

    /// Fills an axis-aligned rectangle with sub-pixel edge anti-aliasing.
    pub fn fillRect(*_, x: f64, y: f64, w: f64, h: f64, color: ColorRgba) {
        if (w <= 0.0 || h <= 0.0 || color.a == 0) return;
        const x0 = x;
        const y0 = y;
        const x1 = x + w;
        const y1 = y + h;

        let min_x = floorI32(x0);
        let min_y = floorI32(y0);
        let max_x = ceilI32(x1);
        let max_y = ceilI32(y1);

        if (min_x < _.clip.x) min_x = _.clip.x;
        if (min_y < _.clip.y) min_y = _.clip.y;
        if (max_x > _.clip.x + _.clip.w) max_x = _.clip.x + _.clip.w;
        if (max_y > _.clip.y + _.clip.h) max_y = _.clip.y + _.clip.h;

        let py = min_y;
        while (py < max_y) : (py += 1) {
            const fy = py as f64;
            const cy = clamp01(minF64(fy + 1.0, y1) - maxF64(fy, y0));
            if (cy <= 0.0) continue;
            let px = min_x;
            while (px < max_x) : (px += 1) {
                const fx = px as f64;
                const cx = clamp01(minF64(fx + 1.0, x1) - maxF64(fx, x0));
                if (cx <= 0.0) continue;
                _.blendPixel(px, py, color, cx * cy);
            }
        }
    }

    /// Fills a rounded rectangle using a 2D signed distance field for smooth edge anti-aliasing.
    pub fn fillRoundedRect(*_, x: f64, y: f64, w: f64, h: f64, radius: f64, color: ColorRgba) {
        if (w <= 0.0 || h <= 0.0 || color.a == 0) return;
        let r = radius;
        if (r < 0.0) r = 0.0;
        const max_r = minF64(w, h) * 0.5;
        if (r > max_r) r = max_r;
        if (r <= 1e-6) {
            _.fillRect(x, y, w, h, color);
            return;
        }

        const cx = x + w * 0.5;
        const cy = y + h * 0.5;
        const hx = w * 0.5 - r;
        const hy = h * 0.5 - r;

        let min_x = floorI32(x - 1.0);
        let min_y = floorI32(y - 1.0);
        let max_x = ceilI32(x + w + 1.0);
        let max_y = ceilI32(y + h + 1.0);

        if (min_x < _.clip.x) min_x = _.clip.x;
        if (min_y < _.clip.y) min_y = _.clip.y;
        if (max_x > _.clip.x + _.clip.w) max_x = _.clip.x + _.clip.w;
        if (max_y > _.clip.y + _.clip.h) max_y = _.clip.y + _.clip.h;

        let py = min_y;
        while (py < max_y) : (py += 1) {
            const dy = absF64((py as f64) + 0.5 - cy) - hy;
            let px = min_x;
            while (px < max_x) : (px += 1) {
                const dx = absF64((px as f64) + 0.5 - cx) - hx;
                const ox = maxF64(dx, 0.0);
                const oy = maxF64(dy, 0.0);
                const outside = std.math.sqrt(ox * ox + oy * oy);
                const inside = minF64(maxF64(dx, dy), 0.0);
                const dist = outside + inside - r;
                const cov = clamp01(0.5 - dist);
                if (cov > 0.0) {
                    _.blendPixel(px, py, color, cov);
                }
            }
        }
    }

    /// Strokes an axis-aligned rectangle outline with `stroke_width` (centered on the border).
    pub fn strokeRect(*_, x: f64, y: f64, w: f64, h: f64, stroke_width: f64, color: ColorRgba) {
        if (w <= 0.0 || h <= 0.0 || stroke_width <= 0.0 || color.a == 0) return;
        const sw = stroke_width;
        if (sw * 2.0 >= w || sw * 2.0 >= h) {
            _.fillRect(x, y, w, h, color);
            return;
        }
        // Top and bottom bars span full width; left and right bars sit strictly between them
        // so corner pixels are never double-blended.
        _.fillRect(x, y, w, sw, color);
        _.fillRect(x, y + h - sw, w, sw, color);
        _.fillRect(x, y + sw, sw, h - sw * 2.0, color);
        _.fillRect(x + w - sw, y + sw, sw, h - sw * 2.0, color);
    }

    /// Draws an anti-aliased line segment using Xiaolin Wu's algorithm.
    pub fn drawLineAA(*_, x0_in: f64, y0_in: f64, x1_in: f64, y1_in: f64, color: ColorRgba) {
        if (color.a == 0) return;
        let x0 = x0_in;
        let y0 = y0_in;
        let x1 = x1_in;
        let y1 = y1_in;

        const steep = absF64(y1 - y0) > absF64(x1 - x0);
        if (steep) {
            const t0 = x0;
            x0 = y0;
            y0 = t0;
            const t1 = x1;
            x1 = y1;
            y1 = t1;
        }
        if (x0 > x1) {
            const tx = x0;
            x0 = x1;
            x1 = tx;
            const ty = y0;
            y0 = y1;
            y1 = ty;
        }

        const dx = x1 - x0;
        const dy = y1 - y0;
        const gradient = if (absF64(dx) < 1e-9) 1.0 else (dy / dx);

        // First endpoint
        const xend0 = std.math.floor(x0 + 0.5);
        const yend0 = y0 + gradient * (xend0 - x0);
        const xgap0 = rfpart(x0 + 0.5);
        const xpxl1 = @as(i32, @intFromFloat(xend0));
        const ypxl1 = floorI32(yend0);
        if (steep) {
            _.blendPixel(ypxl1, xpxl1, color, rfpart(yend0) * xgap0);
            _.blendPixel(ypxl1 + 1, xpxl1, color, fpart(yend0) * xgap0);
        } else {
            _.blendPixel(xpxl1, ypxl1, color, rfpart(yend0) * xgap0);
            _.blendPixel(xpxl1, ypxl1 + 1, color, fpart(yend0) * xgap0);
        }
        let intery = yend0 + gradient;

        // Second endpoint
        const xend1 = std.math.floor(x1 + 0.5);
        const yend1 = y1 + gradient * (xend1 - x1);
        const xgap1 = fpart(x1 + 0.5);
        const xpxl2 = @as(i32, @intFromFloat(xend1));
        const ypxl2 = floorI32(yend1);
        if (steep) {
            _.blendPixel(ypxl2, xpxl2, color, rfpart(yend1) * xgap1);
            _.blendPixel(ypxl2 + 1, xpxl2, color, fpart(yend1) * xgap1);
        } else {
            _.blendPixel(xpxl2, ypxl2, color, rfpart(yend1) * xgap1);
            _.blendPixel(xpxl2, ypxl2 + 1, color, fpart(yend1) * xgap1);
        }

        // Main loop
        let x = xpxl1 + 1;
        while (x < xpxl2) : (x += 1) {
            const iy = floorI32(intery);
            if (steep) {
                _.blendPixel(iy, x, color, rfpart(intery));
                _.blendPixel(iy + 1, x, color, fpart(intery));
            } else {
                _.blendPixel(x, iy, color, rfpart(intery));
                _.blendPixel(x, iy + 1, color, fpart(intery));
            }
            intery += gradient;
        }
    }

    /// Fills an anti-aliased circle centered at `(cx, cy)` with `radius`.
    pub fn fillCircleAA(*_, cx: f64, cy: f64, radius: f64, color: ColorRgba) {
        if (radius <= 0.0 || color.a == 0) return;

        let min_x = floorI32(cx - radius - 1.0);
        let min_y = floorI32(cy - radius - 1.0);
        let max_x = ceilI32(cx + radius + 1.0);
        let max_y = ceilI32(cy + radius + 1.0);

        if (min_x < _.clip.x) min_x = _.clip.x;
        if (min_y < _.clip.y) min_y = _.clip.y;
        if (max_x > _.clip.x + _.clip.w) max_x = _.clip.x + _.clip.w;
        if (max_y > _.clip.y + _.clip.h) max_y = _.clip.y + _.clip.h;

        let py = min_y;
        while (py < max_y) : (py += 1) {
            const dy = (py as f64) + 0.5 - cy;
            const dy2 = dy * dy;
            let px = min_x;
            while (px < max_x) : (px += 1) {
                const dx = (px as f64) + 0.5 - cx;
                const dist = std.math.sqrt(dx * dx + dy2) - radius;
                const cov = clamp01(0.5 - dist);
                if (cov > 0.0) {
                    _.blendPixel(px, py, color, cov);
                }
            }
        }
    }

    /// Fills an arbitrary polygon using 4x vertical supersampled scanline anti-aliasing.
    pub fn fillPolygonAA(*_, points: []const Point2F, color: ColorRgba): void ! RasterError {
        if (points.len < 3 || color.a == 0) return;

        let min_xf = points[0].x;
        let max_xf = points[0].x;
        let min_yf = points[0].y;
        let max_yf = points[0].y;
        let pi: usize = 1;
        while (pi < points.len) : (pi += 1) {
            if (points[pi].x < min_xf) min_xf = points[pi].x;
            if (points[pi].x > max_xf) max_xf = points[pi].x;
            if (points[pi].y < min_yf) min_yf = points[pi].y;
            if (points[pi].y > max_yf) max_yf = points[pi].y;
        }

        let min_x = floorI32(min_xf);
        let max_x = ceilI32(max_xf);
        let min_y = floorI32(min_yf);
        let max_y = ceilI32(max_yf);

        if (min_x < _.clip.x) min_x = _.clip.x;
        if (min_y < _.clip.y) min_y = _.clip.y;
        if (max_x > _.clip.x + _.clip.w) max_x = _.clip.x + _.clip.w;
        if (max_y > _.clip.y + _.clip.h) max_y = _.clip.y + _.clip.h;
        if (min_x >= max_x || min_y >= max_y) return;

        const span_w = (max_x - min_x) as usize;
        let row_cov = unsafe { _.allocator.alloc(f64, span_w) } catch return RasterError.OutOfMemory;
        defer {
            unsafe {
                _.allocator.free(row_cov);
            }
        }

        let x_hits = ManagedVec<f64>.init(_.allocator);
        defer x_hits.deinit();

        const sub_samples: i32 = 4;
        const sub_weight: f64 = 1.0 / (sub_samples as f64);

        let py = min_y;
        while (py < max_y) : (py += 1) {
            @memset(row_cov, 0.0);

            let s: i32 = 0;
            while (s < sub_samples) : (s += 1) {
                const sy = (py as f64) + ((s as f64) + 0.5) * sub_weight;
                x_hits.clearRetainingCapacity();

                let i: usize = 0;
                while (i < points.len) : (i += 1) {
                    const a = points[i];
                    const b = points[(i + 1) % points.len];
                    if ((a.y <= sy && b.y > sy) || (b.y <= sy && a.y > sy)) {
                        const t = (sy - a.y) / (b.y - a.y);
                        const ix = a.x + t * (b.x - a.x);
                        x_hits.push(ix) catch return RasterError.OutOfMemory;
                    }
                }

                // Insertion sort intersections (typically 2..8 edges per scanline)
                let a_idx: usize = 1;
                while (a_idx < x_hits.items.len) : (a_idx += 1) {
                    const key = x_hits.items[a_idx];
                    let b_idx = a_idx;
                    while (b_idx > 0 && x_hits.items[b_idx - 1] > key) : (b_idx -= 1) {
                        x_hits.items[b_idx] = x_hits.items[b_idx - 1];
                    }
                    x_hits.items[b_idx] = key;
                }

                let hi: usize = 0;
                while (hi + 1 < x_hits.items.len) : (hi += 2) {
                    const lx = x_hits.items[hi];
                    const rx = x_hits.items[hi + 1];
                    if (rx <= lx) continue;

                    let px0 = floorI32(lx);
                    let px1 = ceilI32(rx);
                    if (px0 < min_x) px0 = min_x;
                    if (px1 > max_x) px1 = max_x;
                    let px = px0;
                    while (px < px1) : (px += 1) {
                        const fx = px as f64;
                        const c = clamp01(minF64(fx + 1.0, rx) - maxF64(fx, lx));
                        row_cov[(px - min_x) as usize] += c * sub_weight;
                    }
                }
            }

            let xi: usize = 0;
            while (xi < span_w) : (xi += 1) {
                const cov = row_cov[xi];
                if (cov > 0.0) {
                    _.blendPixel(min_x + (xi as i32), py, color, cov);
                }
            }
        }
    }

    /// Blits an 8-bit grayscale coverage mask onto the canvas tinted with `color`.
    pub fn blitAlphaMask(*_, dst_x: i32, dst_y: i32, mask_w: u32, mask_h: u32, mask: []const u8, color: ColorRgba) {
        if (mask_w == 0 || mask_h == 0 || color.a == 0) return;
        const needed = (@as(usize, mask_w)) * (@as(usize, mask_h));
        if (mask.len < needed) return;

        let my: u32 = 0;
        while (my < mask_h) : (my += 1) {
            let mx: u32 = 0;
            while (mx < mask_w) : (mx += 1) {
                const alpha = mask[(my as usize) * (mask_w as usize) + (mx as usize)];
                if (alpha > 0) {
                    _.blendPixel(
                        dst_x + (mx as i32),
                        dst_y + (my as i32),
                        color,
                        (alpha as f64) / 255.0,
                    );
                }
            }
        }
    }

    /// Blits a tightly packed RGBA8 image at `(dst_x, dst_y)` through `blendPixel`,
    /// automatically respecting active `clip` and `blend_mode`.
    pub fn blitRgba(*_, dst_x: i32, dst_y: i32, src_pixels: []const u8, src_w: u32, src_h: u32) {
        if (src_w == 0 || src_h == 0) return;
        const clip_x0 = _.clip.x;
        const clip_y0 = _.clip.y;
        const clip_x1 = _.clip.x + _.clip.w;
        const clip_y1 = _.clip.y + _.clip.h;
        if (clip_x0 >= clip_x1 || clip_y0 >= clip_y1) return;

        let sy: u32 = 0;
        while (sy < src_h) : (sy += 1) {
            const py = dst_y + (sy as i32);
            if (py < clip_y0 || py >= clip_y1) continue;
            let sx: u32 = 0;
            while (sx < src_w) : (sx += 1) {
                const px = dst_x + (sx as i32);
                if (px < clip_x0 || px >= clip_x1) continue;
                const s_idx = ((sy as usize) * (src_w as usize) + (sx as usize)) * 4;
                if (s_idx + 3 >= src_pixels.len) break;
                const a = src_pixels[s_idx + 3];
                if (a == 0) continue;
                _.blendPixel(
                    px,
                    py,
                    ColorRgba{
                        r: src_pixels[s_idx],
                        g: src_pixels[s_idx + 1],
                        b: src_pixels[s_idx + 2],
                        a: a,
                    },
                    1.0,
                );
            }
        }
    }

    /// Nearest-neighbor scaled RGBA8 blit into `(dst_x, dst_y, dst_w, dst_h)` through `blendPixel`,
    /// automatically respecting active `clip` and `blend_mode`.
    pub fn blitScaledRgba(*_, dst_x: i32, dst_y: i32, dst_w: u32, dst_h: u32, src_pixels: []const u8, src_w: u32, src_h: u32) {
        if (dst_w == 0 || dst_h == 0 || src_w == 0 || src_h == 0) return;
        if (dst_w == src_w && dst_h == src_h) {
            _.blitRgba(dst_x, dst_y, src_pixels, src_w, src_h);
            return;
        }
        const clip_x0 = _.clip.x;
        const clip_y0 = _.clip.y;
        const clip_x1 = _.clip.x + _.clip.w;
        const clip_y1 = _.clip.y + _.clip.h;
        if (clip_x0 >= clip_x1 || clip_y0 >= clip_y1) return;

        let dy: u32 = 0;
        while (dy < dst_h) : (dy += 1) {
            const py = dst_y + (dy as i32);
            if (py < clip_y0 || py >= clip_y1) continue;
            const sy = (((dy as u64) * (src_h as u64)) / (dst_h as u64)) as u32;
            let dx: u32 = 0;
            while (dx < dst_w) : (dx += 1) {
                const px = dst_x + (dx as i32);
                if (px < clip_x0 || px >= clip_x1) continue;
                const sx = (((dx as u64) * (src_w as u64)) / (dst_w as u64)) as u32;
                const s_idx = ((sy as usize) * (src_w as usize) + (sx as usize)) * 4;
                if (s_idx + 3 >= src_pixels.len) break;
                const a = src_pixels[s_idx + 3];
                if (a == 0) continue;
                _.blendPixel(
                    px,
                    py,
                    ColorRgba{
                        r: src_pixels[s_idx],
                        g: src_pixels[s_idx + 1],
                        b: src_pixels[s_idx + 2],
                        a: a,
                    },
                    1.0,
                );
            }
        }
    }

    /// Blits a sub-rectangle `[sx0, sx1) x [sy0, sy1)` of an RGBA8 image scaled into
    /// `(dst_x, dst_y, dst_w, dst_h)` through `blendPixel`, respecting active `clip` and `blend_mode`.
    pub fn blitSubScaledRgba(
        *_,
        dst_x: i32,
        dst_y: i32,
        dst_w: u32,
        dst_h: u32,
        src_pixels: []const u8,
        src_w: u32,
        src_h: u32,
        sx0: f64,
        sy0: f64,
        sx1: f64,
        sy1: f64,
    ) {
        const view_w = sx1 - sx0;
        const view_h = sy1 - sy0;
        if (dst_w == 0 || dst_h == 0 || src_w == 0 || src_h == 0 || view_w <= 0.0 || view_h <= 0.0) return;
        const clip_x0 = _.clip.x;
        const clip_y0 = _.clip.y;
        const clip_x1 = _.clip.x + _.clip.w;
        const clip_y1 = _.clip.y + _.clip.h;
        if (clip_x0 >= clip_x1 || clip_y0 >= clip_y1) return;

        const dst_wf = dst_w as f64;
        const dst_hf = dst_h as f64;
        const src_wi = src_w as i32;
        const src_hi = src_h as i32;

        let dy: u32 = 0;
        while (dy < dst_h) : (dy += 1) {
            const py = dst_y + (dy as i32);
            if (py < clip_y0 || py >= clip_y1) continue;
            const sy_f = sy0 + (((dy as f64) + 0.5) * view_h) / dst_hf;
            const sy_i = floorI32(sy_f);
            if (sy_i < 0 || sy_i >= src_hi) continue;
            const sy = sy_i as u32;
            let dx: u32 = 0;
            while (dx < dst_w) : (dx += 1) {
                const px = dst_x + (dx as i32);
                if (px < clip_x0 || px >= clip_x1) continue;
                const sx_f = sx0 + (((dx as f64) + 0.5) * view_w) / dst_wf;
                const sx_i = floorI32(sx_f);
                if (sx_i < 0 || sx_i >= src_wi) continue;
                const sx = sx_i as u32;
                const s_idx = ((sy as usize) * (src_w as usize) + (sx as usize)) * 4;
                if (s_idx + 3 >= src_pixels.len) break;
                const a = src_pixels[s_idx + 3];
                if (a == 0) continue;
                _.blendPixel(
                    px,
                    py,
                    ColorRgba{
                        r: src_pixels[s_idx],
                        g: src_pixels[s_idx + 1],
                        b: src_pixels[s_idx + 2],
                        a: a,
                    },
                    1.0,
                );
            }
        }
    }
}

// ============================================================================
// 2. TrueType Outline Extraction & GlyphRasterizer (Quad Bezier + 8x8 Fallback)
// ============================================================================

/// 8-bit grayscale coverage bitmap produced by `GlyphRasterizer`.
pub struct GlyphBitmap {
    width: u32 = 0,
    height: u32 = 0,
    bearing_x: i32 = 0,
    bearing_y: i32 = 0,
    pixels: []u8 = [],

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.pixels.len > 0) {
            unsafe {
                alloc.free(_.pixels);
            }
            _.pixels = [];
        }
        _.width = 0;
        _.height = 0;
    }

    pub fn coverageAt(x: u32, y: u32): u8 {
        if (x >= _.width || y >= _.height) return 0;
        return _.pixels[(y as usize) * (_.width as usize) + (x as usize)];
    }
}

/// Vector glyph outline made of quadratic Bezier segments.
pub struct GlyphOutline {
    segments: ManagedVec<QuadSegment> = ManagedVec<QuadSegment>{
        alloc: undefined,
        buf: &.{},
        len: 0,
        items: &.{},
    },
    x_min: f64 = 0.0,
    y_min: f64 = 0.0,
    x_max: f64 = 0.0,
    y_max: f64 = 0.0,

    pub static fn init(): GlyphOutline {
        return GlyphOutline{};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.segments.alloc = alloc;
        _.segments.deinit();
    }

    pub fn addLine(*_, alloc: std.mem.Allocator, x0: f64, y0: f64, x1: f64, y1: f64): void ! RasterError {
        _.segments.alloc = alloc;
        _.segments.push(QuadSegment.line(x0, y0, x1, y1)) catch return RasterError.OutOfMemory;
    }

    pub fn addQuad(*_, alloc: std.mem.Allocator, x0: f64, y0: f64, cx: f64, cy: f64, x1: f64, y1: f64): void ! RasterError {
        _.segments.alloc = alloc;
        _.segments.push(QuadSegment.quad(x0, y0, cx, cy, x1, y1)) catch return RasterError.OutOfMemory;
    }
}

struct EdgeSeg {
    x0: f64,
    y0: f64,
    x1: f64,
    y1: f64,
}

fn readI8(data: []const u8, off: usize): i8 {
    const raw = data[off];
    if (raw >= 0x80) {
        return ((raw as i32) - 256) as i8;
    }
    return raw as i8;
}

fn readF2Dot14(data: []const u8, off: usize): f64 {
    return (readI16BE(data, off) as f64) / 16384.0;
}

fn extractTtfGlyphOutlineRecursive(
    alloc: std.mem.Allocator,
    ttf_data: []const u8,
    glyph_id: u16,
    depth: u32,
): GlyphOutline ! RasterError {
    if (depth > 16) return RasterError.InvalidFont;
    const head = parseTtfHead(ttf_data) ?? return RasterError.InvalidFont;
    const num_glyphs = parseTtfNumGlyphs(ttf_data) ?? return RasterError.InvalidFont;
    if (glyph_id >= num_glyphs) return RasterError.GlyphNotFound;

    const loca_rec = findSfntTable(ttf_data, "loca") ?? return RasterError.InvalidFont;
    const glyf_rec = findSfntTable(ttf_data, "glyf") ?? return RasterError.InvalidFont;
    const loca = loca_rec.slice(ttf_data) ?? return RasterError.InvalidFont;
    const glyf = glyf_rec.slice(ttf_data) ?? return RasterError.InvalidFont;

    let g_start: usize = 0;
    let g_end: usize = 0;
    const gid = glyph_id as usize;
    if (head.index_to_loc_format == 0) {
        if ((gid + 2) * 2 > loca.len) return RasterError.InvalidFont;
        g_start = (readU16BE(loca, gid * 2) as usize) * 2;
        g_end = (readU16BE(loca, (gid + 1) * 2) as usize) * 2;
    } else {
        if ((gid + 2) * 4 > loca.len) return RasterError.InvalidFont;
        g_start = readU32BE(loca, gid * 4) as usize;
        g_end = readU32BE(loca, (gid + 1) * 4) as usize;
    }

    let outline = GlyphOutline.init();
    errdefer outline.deinit(alloc);

    if (g_start == g_end) {
        return outline; // Empty glyph (e.g. space)
    }
    if (g_start > g_end || g_end > glyf.len || g_end - g_start < 10) {
        return RasterError.InvalidFont;
    }

    const gdata = glyf[g_start..g_end];
    const num_contours_i16 = readI16BE(gdata, 0);
    outline.x_min = readI16BE(gdata, 2) as f64;
    outline.y_min = readI16BE(gdata, 4) as f64;
    outline.x_max = readI16BE(gdata, 6) as f64;
    outline.y_max = readI16BE(gdata, 8) as f64;

    if (num_contours_i16 == 0) {
        return outline;
    }

    // TrueType Composite Glyph (numberOfContours < 0)
    if (num_contours_i16 < 0) {
        const ARG_1_AND_2_ARE_WORDS: u16 = 0x0001;
        const ARGS_ARE_XY_VALUES: u16 = 0x0002;
        const WE_HAVE_A_SCALE: u16 = 0x0008;
        const MORE_COMPONENTS: u16 = 0x0020;
        const WE_HAVE_AN_X_AND_Y_SCALE: u16 = 0x0040;
        const WE_HAVE_A_TWO_BY_TWO: u16 = 0x0080;

        let pos: usize = 10;
        let has_more = true;
        let comp_guard: u32 = 0;
        while (has_more && comp_guard < 128) : (comp_guard += 1) {
            if (pos + 4 > gdata.len) return RasterError.InvalidFont;
            const c_flags = readU16BE(gdata, pos);
            const comp_gid = readU16BE(gdata, pos + 2);
            pos += 4;

            let dx: f64 = 0.0;
            let dy: f64 = 0.0;
            if ((c_flags & ARG_1_AND_2_ARE_WORDS) != 0) {
                if (pos + 4 > gdata.len) return RasterError.InvalidFont;
                if ((c_flags & ARGS_ARE_XY_VALUES) != 0) {
                    dx = readI16BE(gdata, pos) as f64;
                    dy = readI16BE(gdata, pos + 2) as f64;
                }
                pos += 4;
            } else {
                if (pos + 2 > gdata.len) return RasterError.InvalidFont;
                if ((c_flags & ARGS_ARE_XY_VALUES) != 0) {
                    dx = readI8(gdata, pos) as f64;
                    dy = readI8(gdata, pos + 1) as f64;
                }
                pos += 2;
            }

            // 2x2 affine transform in TrueType layout:
            // x' = a * x + c * y + dx
            // y' = b * x + d * y + dy
            let a: f64 = 1.0;
            let b: f64 = 0.0;
            let c: f64 = 0.0;
            let d: f64 = 1.0;

            if ((c_flags & WE_HAVE_A_SCALE) != 0) {
                if (pos + 2 > gdata.len) return RasterError.InvalidFont;
                const sc = readF2Dot14(gdata, pos);
                a = sc;
                d = sc;
                pos += 2;
            } else if ((c_flags & WE_HAVE_AN_X_AND_Y_SCALE) != 0) {
                if (pos + 4 > gdata.len) return RasterError.InvalidFont;
                a = readF2Dot14(gdata, pos);
                d = readF2Dot14(gdata, pos + 2);
                pos += 4;
            } else if ((c_flags & WE_HAVE_A_TWO_BY_TWO) != 0) {
                if (pos + 8 > gdata.len) return RasterError.InvalidFont;
                a = readF2Dot14(gdata, pos);
                b = readF2Dot14(gdata, pos + 2);
                c = readF2Dot14(gdata, pos + 4);
                d = readF2Dot14(gdata, pos + 6);
                pos += 8;
            }

            let sub = extractTtfGlyphOutlineRecursive(alloc, ttf_data, comp_gid, depth + 1)?;
            defer sub.deinit(alloc);

            let si: usize = 0;
            while (si < sub.segments.items.len) : (si += 1) {
                const seg = sub.segments.items[si];
                const nx0 = a * seg.x0 + c * seg.y0 + dx;
                const ny0 = b * seg.x0 + d * seg.y0 + dy;
                const ncx = a * seg.cx + c * seg.cy + dx;
                const ncy = b * seg.cx + d * seg.cy + dy;
                const nx1 = a * seg.x1 + c * seg.y1 + dx;
                const ny1 = b * seg.x1 + d * seg.y1 + dy;
                outline.addQuad(alloc, nx0, ny0, ncx, ncy, nx1, ny1)?;
            }

            has_more = (c_flags & MORE_COMPONENTS) != 0;
        }

        // Update bounding box if header bbox was empty/degenerate
        if (outline.segments.items.len > 0 && outline.x_max <= outline.x_min && outline.y_max <= outline.y_min) {
            let min_x = outline.segments.items[0].x0;
            let max_x = outline.segments.items[0].x0;
            let min_y = outline.segments.items[0].y0;
            let max_y = outline.segments.items[0].y0;
            let bi: usize = 0;
            while (bi < outline.segments.items.len) : (bi += 1) {
                const s = outline.segments.items[bi];
                min_x = minF64(min_x, minF64(s.x0, minF64(s.cx, s.x1)));
                max_x = maxF64(max_x, maxF64(s.x0, maxF64(s.cx, s.x1)));
                min_y = minF64(min_y, minF64(s.y0, minF64(s.cy, s.y1)));
                max_y = maxF64(max_y, maxF64(s.y0, maxF64(s.cy, s.y1)));
            }
            outline.x_min = min_x;
            outline.x_max = max_x;
            outline.y_min = min_y;
            outline.y_max = max_y;
        }
        return outline;
    }

    const num_contours = num_contours_i16 as usize;
    let pos: usize = 10;
    if (pos + num_contours * 2 + 2 > gdata.len) return RasterError.InvalidFont;

    let end_pts = unsafe { alloc.alloc(u16, num_contours) } catch return RasterError.OutOfMemory;
    defer {
        unsafe {
            alloc.free(end_pts);
        }
    }

    let ci: usize = 0;
    while (ci < num_contours) : (ci += 1) {
        end_pts[ci] = readU16BE(gdata, pos);
        pos += 2;
    }
    const num_pts = (end_pts[num_contours - 1] as usize) + 1;
    const instr_len = readU16BE(gdata, pos) as usize;
    pos += 2 + instr_len;
    if (pos > gdata.len) return RasterError.InvalidFont;

    let flags = unsafe { alloc.alloc(u8, num_pts) } catch return RasterError.OutOfMemory;
    defer {
        unsafe {
            alloc.free(flags);
        }
    }

    let fi: usize = 0;
    while (fi < num_pts) {
        if (pos >= gdata.len) return RasterError.InvalidFont;
        const fl = gdata[pos];
        pos += 1;
        flags[fi] = fl;
        fi += 1;
        if ((fl & 0x08) != 0) {
            if (pos >= gdata.len) return RasterError.InvalidFont;
            let rep = gdata[pos] as usize;
            pos += 1;
            while (rep > 0 && fi < num_pts) : (rep -= 1) {
                flags[fi] = fl;
                fi += 1;
            }
        }
    }

    let xs = unsafe { alloc.alloc(f64, num_pts) } catch return RasterError.OutOfMemory;
    defer {
        unsafe {
            alloc.free(xs);
        }
    }
    let ys = unsafe { alloc.alloc(f64, num_pts) } catch return RasterError.OutOfMemory;
    defer {
        unsafe {
            alloc.free(ys);
        }
    }

    let cur_x: i32 = 0;
    let pi: usize = 0;
    while (pi < num_pts) : (pi += 1) {
        const fl = flags[pi];
        if ((fl & 0x02) != 0) {
            if (pos >= gdata.len) return RasterError.InvalidFont;
            const dx = gdata[pos] as i32;
            pos += 1;
            if ((fl & 0x10) != 0) {
                cur_x += dx;
            } else {
                cur_x -= dx;
            }
        } else if ((fl & 0x10) == 0) {
            if (pos + 2 > gdata.len) return RasterError.InvalidFont;
            cur_x += readI16BE(gdata, pos) as i32;
            pos += 2;
        }
        xs[pi] = cur_x as f64;
    }

    let cur_y: i32 = 0;
    pi = 0;
    while (pi < num_pts) : (pi += 1) {
        const fl = flags[pi];
        if ((fl & 0x04) != 0) {
            if (pos >= gdata.len) return RasterError.InvalidFont;
            const dy = gdata[pos] as i32;
            pos += 1;
            if ((fl & 0x20) != 0) {
                cur_y += dy;
            } else {
                cur_y -= dy;
            }
        } else if ((fl & 0x20) == 0) {
            if (pos + 2 > gdata.len) return RasterError.InvalidFont;
            cur_y += readI16BE(gdata, pos) as i32;
            pos += 2;
        }
        ys[pi] = cur_y as f64;
    }

    // Reconstruct quadratic Bezier contours
    let start_idx: usize = 0;
    ci = 0;
    while (ci < num_contours) : (ci += 1) {
        const end_idx = end_pts[ci] as usize;
        if (end_idx < start_idx || end_idx >= num_pts) break;
        const count = end_idx - start_idx + 1;
        if (count < 2) {
            start_idx = end_idx + 1;
            continue;
        }

        // Find starting on-curve point (or implied midpoint if first is off-curve)
        const first_on = (flags[start_idx] & 0x01) != 0;
        const last_on = (flags[end_idx] & 0x01) != 0;
        let sx: f64 = 0.0;
        let sy: f64 = 0.0;
        let iter_start: usize = 0;

        if (first_on) {
            sx = xs[start_idx];
            sy = ys[start_idx];
            iter_start = 1;
        } else if (last_on) {
            sx = xs[end_idx];
            sy = ys[end_idx];
            iter_start = 0;
        } else {
            sx = (xs[start_idx] + xs[end_idx]) * 0.5;
            sy = (ys[start_idx] + ys[end_idx]) * 0.5;
            iter_start = 0;
        }

        let prev_x = sx;
        let prev_y = sy;
        let has_ctrl = false;
        let ctrl_x: f64 = 0.0;
        let ctrl_y: f64 = 0.0;

        let step: usize = iter_start;
        while (step < count) : (step += 1) {
            const idx = start_idx + step;
            const px = xs[idx];
            const py = ys[idx];
            const on_curve = (flags[idx] & 0x01) != 0;

            if (on_curve) {
                if (has_ctrl) {
                    outline.addQuad(alloc, prev_x, prev_y, ctrl_x, ctrl_y, px, py)?;
                    has_ctrl = false;
                } else {
                    outline.addLine(alloc, prev_x, prev_y, px, py)?;
                }
                prev_x = px;
                prev_y = py;
            } else {
                if (has_ctrl) {
                    const mx = (ctrl_x + px) * 0.5;
                    const my = (ctrl_y + py) * 0.5;
                    outline.addQuad(alloc, prev_x, prev_y, ctrl_x, ctrl_y, mx, my)?;
                    prev_x = mx;
                    prev_y = my;
                }
                ctrl_x = px;
                ctrl_y = py;
                has_ctrl = true;
            }
        }

        // Close contour back to (sx, sy)
        if (has_ctrl) {
            outline.addQuad(alloc, prev_x, prev_y, ctrl_x, ctrl_y, sx, sy)?;
        } else if (absF64(prev_x - sx) > 1e-6 || absF64(prev_y - sy) > 1e-6) {
            outline.addLine(alloc, prev_x, prev_y, sx, sy)?;
        }

        start_idx = end_idx + 1;
    }

    return outline;
}

/// Extracts quadratic Bezier outline segments from a TrueType glyph (`loca` + `glyf`),
/// supporting both simple glyphs (`numberOfContours > 0`) and composite glyphs (`numberOfContours < 0`).
pub fn extractTtfGlyphOutline(alloc: std.mem.Allocator, ttf_data: []const u8, glyph_id: u16): GlyphOutline ! RasterError {
    return extractTtfGlyphOutlineRecursive(alloc, ttf_data, glyph_id, 0);
}

/// Backwards-compatible alias for `extractTtfGlyphOutline` (now also resolves composite glyphs).
pub fn extractTtfSimpleGlyphOutline(alloc: std.mem.Allocator, ttf_data: []const u8, glyph_id: u16): GlyphOutline ! RasterError {
    return extractTtfGlyphOutlineRecursive(alloc, ttf_data, glyph_id, 0);
}

/// Built-in compact 8x8 monochrome bitmap font rows for ASCII fallback rendering.
fn g8(a: u8, b: u8, c: u8, d: u8, e: u8, f: u8, g: u8, h: u8): [8]u8 {
    const out: [8]u8 = [a, b, c, d, e, f, g, h];
    return out;
}

fn fallbackGlyph8x8(cp: u32): [8]u8 {
    return switch (cp) {
        ' ' => g8(0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00),
        '!' => g8(0x18, 0x18, 0x18, 0x18, 0x18, 0x00, 0x18, 0x00),
        '"' => g8(0x66, 0x66, 0x24, 0x00, 0x00, 0x00, 0x00, 0x00),
        '-' => g8(0x00, 0x00, 0x00, 0x7E, 0x00, 0x00, 0x00, 0x00),
        '.' => g8(0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x18, 0x00),
        ',' => g8(0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x18, 0x30),
        ':' => g8(0x00, 0x18, 0x18, 0x00, 0x00, 0x18, 0x18, 0x00),
        '/' => g8(0x06, 0x0C, 0x18, 0x30, 0x60, 0xC0, 0x00, 0x00),
        '0' => g8(0x3C, 0x66, 0x6E, 0x76, 0x66, 0x66, 0x3C, 0x00),
        '1' => g8(0x18, 0x38, 0x18, 0x18, 0x18, 0x18, 0x7E, 0x00),
        '2' => g8(0x3C, 0x66, 0x06, 0x1C, 0x30, 0x60, 0x7E, 0x00),
        '3' => g8(0x3C, 0x66, 0x06, 0x1C, 0x06, 0x66, 0x3C, 0x00),
        '4' => g8(0x0C, 0x1C, 0x3C, 0x6C, 0x7E, 0x0C, 0x0C, 0x00),
        '5' => g8(0x7E, 0x60, 0x7C, 0x06, 0x06, 0x66, 0x3C, 0x00),
        '6' => g8(0x3C, 0x60, 0x7C, 0x66, 0x66, 0x66, 0x3C, 0x00),
        '7' => g8(0x7E, 0x06, 0x0C, 0x18, 0x30, 0x30, 0x30, 0x00),
        '8' => g8(0x3C, 0x66, 0x66, 0x3C, 0x66, 0x66, 0x3C, 0x00),
        '9' => g8(0x3C, 0x66, 0x66, 0x3E, 0x06, 0x0C, 0x38, 0x00),
        'A' => g8(0x18, 0x3C, 0x66, 0x66, 0x7E, 0x66, 0x66, 0x00),
        'B' => g8(0x7C, 0x66, 0x66, 0x7C, 0x66, 0x66, 0x7C, 0x00),
        'C' => g8(0x3C, 0x66, 0x60, 0x60, 0x60, 0x66, 0x3C, 0x00),
        'D' => g8(0x78, 0x6C, 0x66, 0x66, 0x66, 0x6C, 0x78, 0x00),
        'E' => g8(0x7E, 0x60, 0x60, 0x7C, 0x60, 0x60, 0x7E, 0x00),
        'F' => g8(0x7E, 0x60, 0x60, 0x7C, 0x60, 0x60, 0x60, 0x00),
        'G' => g8(0x3C, 0x66, 0x60, 0x6E, 0x66, 0x66, 0x3E, 0x00),
        'H' => g8(0x66, 0x66, 0x66, 0x7E, 0x66, 0x66, 0x66, 0x00),
        'I' => g8(0x3C, 0x18, 0x18, 0x18, 0x18, 0x18, 0x3C, 0x00),
        'J' => g8(0x1E, 0x0C, 0x0C, 0x0C, 0x6C, 0x6C, 0x38, 0x00),
        'K' => g8(0x66, 0x6C, 0x78, 0x70, 0x78, 0x6C, 0x66, 0x00),
        'L' => g8(0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x7E, 0x00),
        'M' => g8(0x63, 0x77, 0x7F, 0x6B, 0x63, 0x63, 0x63, 0x00),
        'N' => g8(0x66, 0x76, 0x7E, 0x7E, 0x6E, 0x66, 0x66, 0x00),
        'O' => g8(0x3C, 0x66, 0x66, 0x66, 0x66, 0x66, 0x3C, 0x00),
        'P' => g8(0x7C, 0x66, 0x66, 0x7C, 0x60, 0x60, 0x60, 0x00),
        'Q' => g8(0x3C, 0x66, 0x66, 0x66, 0x6A, 0x6C, 0x36, 0x00),
        'R' => g8(0x7C, 0x66, 0x66, 0x7C, 0x6C, 0x66, 0x66, 0x00),
        'S' => g8(0x3C, 0x66, 0x60, 0x3C, 0x06, 0x66, 0x3C, 0x00),
        'T' => g8(0x7E, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x00),
        'U' => g8(0x66, 0x66, 0x66, 0x66, 0x66, 0x66, 0x3C, 0x00),
        'V' => g8(0x66, 0x66, 0x66, 0x66, 0x66, 0x3C, 0x18, 0x00),
        'W' => g8(0x63, 0x63, 0x63, 0x6B, 0x7F, 0x77, 0x63, 0x00),
        'X' => g8(0x66, 0x66, 0x3C, 0x18, 0x3C, 0x66, 0x66, 0x00),
        'Y' => g8(0x66, 0x66, 0x66, 0x3C, 0x18, 0x18, 0x18, 0x00),
        'Z' => g8(0x7E, 0x06, 0x0C, 0x18, 0x30, 0x60, 0x7E, 0x00),
        'a' => g8(0x00, 0x00, 0x3C, 0x06, 0x3E, 0x66, 0x3E, 0x00),
        'b' => g8(0x60, 0x60, 0x7C, 0x66, 0x66, 0x66, 0x7C, 0x00),
        'c' => g8(0x00, 0x00, 0x3C, 0x60, 0x60, 0x60, 0x3C, 0x00),
        'd' => g8(0x06, 0x06, 0x3E, 0x66, 0x66, 0x66, 0x3E, 0x00),
        'e' => g8(0x00, 0x00, 0x3C, 0x66, 0x7E, 0x60, 0x3C, 0x00),
        'f' => g8(0x1C, 0x30, 0x7C, 0x30, 0x30, 0x30, 0x30, 0x00),
        'g' => g8(0x00, 0x00, 0x3E, 0x66, 0x66, 0x3E, 0x06, 0x3C),
        'h' => g8(0x60, 0x60, 0x7C, 0x66, 0x66, 0x66, 0x66, 0x00),
        'i' => g8(0x18, 0x00, 0x38, 0x18, 0x18, 0x18, 0x3C, 0x00),
        'j' => g8(0x0C, 0x00, 0x1C, 0x0C, 0x0C, 0x0C, 0x6C, 0x38),
        'k' => g8(0x60, 0x60, 0x66, 0x6C, 0x78, 0x6C, 0x66, 0x00),
        'l' => g8(0x38, 0x18, 0x18, 0x18, 0x18, 0x18, 0x3C, 0x00),
        'm' => g8(0x00, 0x00, 0x76, 0x7F, 0x6B, 0x63, 0x63, 0x00),
        'n' => g8(0x00, 0x00, 0x7C, 0x66, 0x66, 0x66, 0x66, 0x00),
        'o' => g8(0x00, 0x00, 0x3C, 0x66, 0x66, 0x66, 0x3C, 0x00),
        'p' => g8(0x00, 0x00, 0x7C, 0x66, 0x66, 0x7C, 0x60, 0x60),
        'q' => g8(0x00, 0x00, 0x3E, 0x66, 0x66, 0x3E, 0x06, 0x06),
        'r' => g8(0x00, 0x00, 0x6C, 0x76, 0x60, 0x60, 0x60, 0x00),
        's' => g8(0x00, 0x00, 0x3E, 0x60, 0x3C, 0x06, 0x7C, 0x00),
        't' => g8(0x30, 0x30, 0x7C, 0x30, 0x30, 0x30, 0x1C, 0x00),
        'u' => g8(0x00, 0x00, 0x66, 0x66, 0x66, 0x66, 0x3E, 0x00),
        'v' => g8(0x00, 0x00, 0x66, 0x66, 0x66, 0x3C, 0x18, 0x00),
        'w' => g8(0x00, 0x00, 0x63, 0x63, 0x6B, 0x7F, 0x36, 0x00),
        'x' => g8(0x00, 0x00, 0x66, 0x3C, 0x18, 0x3C, 0x66, 0x00),
        'y' => g8(0x00, 0x00, 0x66, 0x66, 0x66, 0x3E, 0x06, 0x3C),
        'z' => g8(0x00, 0x00, 0x7E, 0x0C, 0x18, 0x30, 0x7E, 0x00),
        else => g8(0x7E, 0x42, 0x5A, 0x5A, 0x5A, 0x42, 0x7E, 0x00), // .notdef box
    };
}

/// Anti-aliased TrueType quadratic Bezier outline & fallback bitmap glyph rasterizer.
pub struct GlyphRasterizer {
    subdivisions: u32 = 8,
    supersample_y: u32 = 4,

    pub static fn init(): GlyphRasterizer {
        return GlyphRasterizer{
            subdivisions: 8,
            supersample_y: 4,
        };
    }

    /// Rasterizes a slice of quadratic Bezier outline segments into an 8-bit coverage bitmap
    /// using supersampled scanline coverage.
    pub fn rasterizeOutline(
        alloc: std.mem.Allocator,
        segments: []const QuadSegment,
        width: u32,
        height: u32,
        scale: f64,
        offset_x: f64,
        offset_y: f64,
    ): GlyphBitmap ! RasterError {
        if (width == 0 || height == 0) {
            return GlyphBitmap{
                width: 0,
                height: 0,
                bearing_x: 0,
                bearing_y: 0,
                pixels: [],
            };
        }

        const byte_len = (@as(usize, width)) * (@as(usize, height));
        let pixels = unsafe { alloc.alloc(u8, byte_len) } catch return RasterError.OutOfMemory;
        errdefer {
            unsafe {
                alloc.free(pixels);
            }
        }
        @memset(pixels, 0);

        if (segments.len == 0) {
            return GlyphBitmap{
                width: width,
                height: height,
                bearing_x: 0,
                bearing_y: height as i32,
                pixels: pixels,
            };
        }

        // Flatten quadratic Bezier segments into polyline edges
        const steps: usize = if (_.subdivisions > 0) (_.subdivisions as usize) else 8;
        let edges = ManagedVec<EdgeSeg>.init(alloc);
        defer edges.deinit();

        let si: usize = 0;
        while (si < segments.len) : (si += 1) {
            const seg = segments[si];
            let prev_x = seg.x0 * scale + offset_x;
            let prev_y = seg.y0 * scale + offset_y;
            let k: usize = 1;
            while (k <= steps) : (k += 1) {
                const t = (k as f64) / (steps as f64);
                const it = 1.0 - t;
                const qx = it * it * seg.x0 + 2.0 * it * t * seg.cx + t * t * seg.x1;
                const qy = it * it * seg.y0 + 2.0 * it * t * seg.cy + t * t * seg.y1;
                const nx = qx * scale + offset_x;
                const ny = qy * scale + offset_y;
                if (absF64(ny - prev_y) > 1e-9 || absF64(nx - prev_x) > 1e-9) {
                    edges.push(EdgeSeg{
                        x0: prev_x,
                        y0: prev_y,
                        x1: nx,
                        y1: ny,
                    }) catch return RasterError.OutOfMemory;
                }
                prev_x = nx;
                prev_y = ny;
            }
        }

        let row_cov = unsafe { alloc.alloc(f64, width as usize) } catch return RasterError.OutOfMemory;
        defer {
            unsafe {
                alloc.free(row_cov);
            }
        }

        let x_hits = ManagedVec<f64>.init(alloc);
        defer x_hits.deinit();

        const ss: u32 = if (_.supersample_y > 0) _.supersample_y else 4;
        const ss_weight = 1.0 / (ss as f64);

        let py: u32 = 0;
        while (py < height) : (py += 1) {
            @memset(row_cov, 0.0);

            let s: u32 = 0;
            while (s < ss) : (s += 1) {
                const sy = (py as f64) + ((s as f64) + 0.5) * ss_weight;
                x_hits.clearRetainingCapacity();

                let ei: usize = 0;
                while (ei < edges.items.len) : (ei += 1) {
                    const e = edges.items[ei];
                    if ((e.y0 <= sy && e.y1 > sy) || (e.y1 <= sy && e.y0 > sy)) {
                        const t = (sy - e.y0) / (e.y1 - e.y0);
                        const ix = e.x0 + t * (e.x1 - e.x0);
                        x_hits.push(ix) catch return RasterError.OutOfMemory;
                    }
                }

                // Sort x intersections
                let a_idx: usize = 1;
                while (a_idx < x_hits.items.len) : (a_idx += 1) {
                    const key = x_hits.items[a_idx];
                    let b_idx = a_idx;
                    while (b_idx > 0 && x_hits.items[b_idx - 1] > key) : (b_idx -= 1) {
                        x_hits.items[b_idx] = x_hits.items[b_idx - 1];
                    }
                    x_hits.items[b_idx] = key;
                }

                let hi: usize = 0;
                while (hi + 1 < x_hits.items.len) : (hi += 2) {
                    const lx = x_hits.items[hi];
                    const rx = x_hits.items[hi + 1];
                    if (rx <= lx) continue;

                    let px0 = floorI32(lx);
                    let px1 = ceilI32(rx);
                    if (px0 < 0) px0 = 0;
                    if (px1 > (width as i32)) px1 = width as i32;
                    let px = px0;
                    while (px < px1) : (px += 1) {
                        const fx = px as f64;
                        const c = clamp01(minF64(fx + 1.0, rx) - maxF64(fx, lx));
                        row_cov[px as usize] += c * ss_weight;
                    }
                }
            }

            let px: u32 = 0;
            while (px < width) : (px += 1) {
                pixels[(py as usize) * (width as usize) + (px as usize)] = clampU8(clamp01(row_cov[px as usize]) * 255.0);
            }
        }

        return GlyphBitmap{
            width: width,
            height: height,
            bearing_x: 0,
            bearing_y: height as i32,
            pixels: pixels,
        };
    }

    /// Extracts and rasterizes a TrueType glyph from raw TTF bytes at `pixel_size`.
    pub fn rasterizeTtfGlyph(
        alloc: std.mem.Allocator,
        ttf_data: []const u8,
        glyph_id: u16,
        pixel_size: f64,
    ): GlyphBitmap ! RasterError {
        if (pixel_size <= 0.0) return RasterError.InvalidArgument;
        const head = parseTtfHead(ttf_data) ?? return RasterError.InvalidFont;
        if (head.units_per_em == 0) return RasterError.InvalidFont;

        let outline = extractTtfSimpleGlyphOutline(alloc, ttf_data, glyph_id)?;
        defer outline.deinit(alloc);

        if (outline.segments.items.len == 0) {
            return GlyphBitmap{
                width: 0,
                height: 0,
                bearing_x: 0,
                bearing_y: 0,
                pixels: [],
            };
        }

        const upem: u16 = head.units_per_em;
        const scale = pixel_size / (upem as f64);
        // Flip Y from font space (Y-up) to bitmap space (Y-down)
        let flipped = unsafe { alloc.alloc(QuadSegment, outline.segments.items.len) } catch return RasterError.OutOfMemory;
        defer {
            unsafe {
                alloc.free(flipped);
            }
        }

        const y_top = outline.y_max * scale;
        const x_left = outline.x_min * scale;
        let i: usize = 0;
        while (i < outline.segments.items.len) : (i += 1) {
            const s = outline.segments.items[i];
            flipped[i] = QuadSegment{
                x0: s.x0 * scale - x_left + 1.0,
                y0: y_top - s.y0 * scale + 1.0,
                cx: s.cx * scale - x_left + 1.0,
                cy: y_top - s.cy * scale + 1.0,
                x1: s.x1 * scale - x_left + 1.0,
                y1: y_top - s.y1 * scale + 1.0,
            };
        }

        const bw = @as(u32, @intFromFloat(std.math.ceil((outline.x_max - outline.x_min) * scale))) + 2;
        const bh = @as(u32, @intFromFloat(std.math.ceil((outline.y_max - outline.y_min) * scale))) + 2;

        let bmp = _.rasterizeOutline(alloc, flipped, bw, bh, 1.0, 0.0, 0.0)?;
        bmp.bearing_x = floorI32(x_left) - 1;
        bmp.bearing_y = ceilI32(y_top) + 1;
        return bmp;
    }

    /// Rasterizes a built-in 8x8 fallback glyph scaled to `pixel_size` with bilinear anti-aliasing.
    pub fn rasterizeFallbackGlyph(
        alloc: std.mem.Allocator,
        codepoint: u32,
        pixel_size: f64,
    ): GlyphBitmap ! RasterError {
        if (pixel_size <= 0.0) return RasterError.InvalidArgument;
        const rows = fallbackGlyph8x8(codepoint);
        if (codepoint == ' ') {
            return GlyphBitmap{
                width: 0,
                height: 0,
                bearing_x: 0,
                bearing_y: 0,
                pixels: [],
            };
        }

        let target_h = @as(u32, @intFromFloat(std.math.ceil(pixel_size)));
        if (target_h < 4) target_h = 4;
        let target_w = @as(u32, @intFromFloat(std.math.ceil(pixel_size * 0.75)));
        if (target_w < 3) target_w = 3;

        const byte_len = (@as(usize, target_w)) * (@as(usize, target_h));
        let pixels = unsafe { alloc.alloc(u8, byte_len) } catch return RasterError.OutOfMemory;

        let py: u32 = 0;
        while (py < target_h) : (py += 1) {
            const sy = (((py as f64) + 0.5) / (target_h as f64)) * 8.0 - 0.5;
            const y0 = floorI32(sy);
            const fy = sy - (y0 as f64);

            let px: u32 = 0;
            while (px < target_w) : (px += 1) {
                const sx = (((px as f64) + 0.5) / (target_w as f64)) * 8.0 - 0.5;
                const x0 = floorI32(sx);
                const fx = sx - (x0 as f64);

                const s00 = sample8x8(rows, x0, y0);
                const s10 = sample8x8(rows, x0 + 1, y0);
                const s01 = sample8x8(rows, x0, y0 + 1);
                const s11 = sample8x8(rows, x0 + 1, y0 + 1);

                const top = s00 * (1.0 - fx) + s10 * fx;
                const bot = s01 * (1.0 - fx) + s11 * fx;
                const val = top * (1.0 - fy) + bot * fy;
                pixels[(py as usize) * (target_w as usize) + (px as usize)] = clampU8(val * 255.0);
            }
        }

        return GlyphBitmap{
            width: target_w,
            height: target_h,
            bearing_x: 0,
            bearing_y: @as(i32, @intFromFloat(std.math.ceil(pixel_size * 0.8))),
            pixels: pixels,
        };
    }
}

fn sample8x8(rows: [8]u8, x: i32, y: i32): f64 {
    if (x < 0 || x >= 8 || y < 0 || y >= 8) return 0.0;
    const shift: u3 = @as(u3, @intCast(7 - x));
    return if (((rows[y as usize] >> shift) & 1) != 0) 1.0 else 0.0;
}

// ============================================================================
// 3. TextShaper — Glyph Advance, Kerning, ShapedRun, Measure & Draw
// ============================================================================

/// A single positioned glyph inside a `ShapedRun`.
pub struct ShapedGlyph {
    codepoint: u32 = 0,
    glyph_id: u16 = 0,
    x_offset: f64 = 0.0,
    y_offset: f64 = 0.0,
    x_advance: f64 = 0.0,
    x_pos: f64 = 0.0,
    y_pos: f64 = 0.0,
}

/// Complete shaped text run with positioned glyphs and vertical line metrics.
pub struct ShapedRun {
    glyphs: ManagedVec<ShapedGlyph> = ManagedVec<ShapedGlyph>{
        alloc: undefined,
        buf: &.{},
        len: 0,
        items: &.{},
    },
    total_width: f64 = 0.0,
    ascent: f64 = 0.0,
    descent: f64 = 0.0,
    line_height: f64 = 0.0,
    font_size: f64 = 0.0,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.glyphs.alloc = alloc;
        _.glyphs.deinit();
    }
}

/// Summary text measurement returned by `TextShaper.measureText`.
pub struct TextMetrics {
    width: f64 = 0.0,
    height: f64 = 0.0,
    ascent: f64 = 0.0,
    descent: f64 = 0.0,
    glyph_count: usize = 0,
}

/// A single wrapped text line referencing a byte slice `[start..end)` of the input UTF-8 string.
pub struct WrappedLine {
    start: usize = 0,
    end: usize = 0,
    width: f64 = 0.0,

    pub fn slice(text: []const u8): []const u8 {
        if (_.start >= text.len || _.end <= _.start) return "";
        const clamped_end = if (_.end > text.len) text.len else _.end;
        return text[_.start..clamped_end];
    }
}

/// Multi-line text layout result returned by `TextShaper.wrapText`.
pub struct WrappedText {
    lines: ManagedVec<WrappedLine> = ManagedVec<WrappedLine>{
        alloc: undefined,
        buf: &.{},
        len: 0,
        items: &.{},
    },
    max_line_width: f64 = 0.0,
    total_height: f64 = 0.0,
    line_height: f64 = 0.0,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.lines.alloc = alloc;
        _.lines.deinit();
    }
}

fn isCjkCodepoint(cp: u32): bool {
    if (cp >= 0x4E00 && cp <= 0x9FFF) return true; // CJK Unified Ideographs
    if (cp >= 0x3400 && cp <= 0x4DBF) return true; // CJK Extension A
    if (cp >= 0x3000 && cp <= 0x303F) return true; // CJK Symbols & Punctuation
    if (cp >= 0x3040 && cp <= 0x30FF) return true; // Hiragana & Katakana
    if (cp >= 0xAC00 && cp <= 0xD7AF) return true; // Hangul Syllables
    if (cp >= 0xFF00 && cp <= 0xFFEF) return true; // Fullwidth Forms
    if (cp >= 0x20000 && cp <= 0x2A6DF) return true; // CJK Extension B
    return false;
}

/// Explicit kerning pair adjustment in em fractions (e.g., `-0.08` for `"AV"`).
pub struct KernPair {
    left: u32 = 0,
    right: u32 = 0,
    adjustment_em: f64 = 0.0,
}

struct Utf8Next {
    cp: u32,
    next_idx: usize,
}

fn decodeUtf8Next(s: []const u8, idx: usize): Utf8Next {
    const b0 = s[idx];
    if (b0 < 0x80) {
        return Utf8Next{ cp: b0 as u32, next_idx: idx + 1 };
    } else if ((b0 & 0xE0) == 0xC0 && idx + 1 < s.len) {
        const cp = (((b0 & 0x1F) as u32) << 6) | ((s[idx + 1] & 0x3F) as u32);
        return Utf8Next{ cp: cp, next_idx: idx + 2 };
    } else if ((b0 & 0xF0) == 0xE0 && idx + 2 < s.len) {
        const cp = (((b0 & 0x0F) as u32) << 12)
            | (((s[idx + 1] & 0x3F) as u32) << 6)
            | ((s[idx + 2] & 0x3F) as u32);
        return Utf8Next{ cp: cp, next_idx: idx + 3 };
    } else if ((b0 & 0xF8) == 0xF0 && idx + 3 < s.len) {
        const cp = (((b0 & 0x07) as u32) << 18)
            | (((s[idx + 1] & 0x3F) as u32) << 12)
            | (((s[idx + 2] & 0x3F) as u32) << 6)
            | ((s[idx + 3] & 0x3F) as u32);
        return Utf8Next{ cp: cp, next_idx: idx + 4 };
    }
    return Utf8Next{ cp: 0xFFFD, next_idx: idx + 1 };
}

/// Looks up a glyph pair in a TrueType `kern` Format 0 subtable.
fn lookupTtfKern(ttf_data: []const u8, left_gid: u16, right_gid: u16): i16 {
    const rec = findSfntTable(ttf_data, "kern") ?? return 0;
    const tbl = rec.slice(ttf_data) ?? return 0;
    if (tbl.len < 4) return 0;
    const n_tables = readU16BE(tbl, 2) as usize;
    let off: usize = 4;
    let ti: usize = 0;
    while (ti < n_tables) : (ti += 1) {
        if (off + 6 > tbl.len) break;
        const length = readU16BE(tbl, off + 2) as usize;
        const coverage = readU16BE(tbl, off + 4);
        const format = coverage >> 8;
        if (length < 6 || off + length > tbl.len) break;
        if (format == 0 && length >= 14) {
            const n_pairs = readU16BE(tbl, off + 6) as usize;
            const pairs_off = off + 14;
            if (pairs_off + n_pairs * 6 <= off + length) {
                const target: u32 = ((left_gid as u32) << 16) | (right_gid as u32);
                let lo: usize = 0;
                let hi: usize = n_pairs;
                while (lo < hi) {
                    const mid = lo + (hi - lo) / 2;
                    const p_off = pairs_off + mid * 6;
                    const key = readU32BE(tbl, p_off);
                    if (key == target) {
                        return readI16BE(tbl, p_off + 4);
                    } else if (key < target) {
                        lo = mid + 1;
                    } else {
                        hi = mid;
                    }
                }
            }
        }
        off += length;
    }
    return 0;
}

/// Lightweight text shaper supporting TrueType metrics/kerning with built-in fallback metrics.
pub struct TextShaper {
    allocator: std.mem.Allocator = undefined,
    ttf_data: ([]const u8)? = null,
    kerning_pairs: ManagedVec<KernPair>,
    fallback_advance_ratio: f64 = 0.62,

    /// Initializes a text shaper using built-in fallback metrics & 8x8 fallback glyphs.
    pub static fn init(alloc: std.mem.Allocator): TextShaper {
        return TextShaper{
            allocator: alloc,
            ttf_data: null,
            kerning_pairs: ManagedVec<KernPair>.init(alloc),
            fallback_advance_ratio: 0.62,
        };
    }

    /// Initializes a text shaper backed by a TrueType font byte slice (borrowed).
    pub static fn initWithTtf(alloc: std.mem.Allocator, ttf_data: []const u8): TextShaper {
        return TextShaper{
            allocator: alloc,
            ttf_data: ttf_data,
            kerning_pairs: ManagedVec<KernPair>.init(alloc),
            fallback_advance_ratio: 0.62,
        };
    }

    /// Releases kerning overrides owned by the shaper.
    pub fn deinit(*_) {
        _.kerning_pairs.deinit();
    }

    /// Registers a manual kerning adjustment (in em units, e.g., `-0.08` for `'A','V'`).
    pub fn addKerning(*_, left: u32, right: u32, adjustment_em: f64): void ! RasterError {
        _.kerning_pairs.push(KernPair{
            left: left,
            right: right,
            adjustment_em: adjustment_em,
        }) catch return RasterError.OutOfMemory;
    }

    fn customKerning(left: u32, right: u32): f64 {
        let i: usize = 0;
        while (i < _.kerning_pairs.items.len) : (i += 1) {
            const kp = _.kerning_pairs.items[i];
            if (kp.left == left && kp.right == right) {
                return kp.adjustment_em;
            }
        }
        return 0.0;
    }

    fn glyphAdvance(cp: u32, gid: u16, font_size: f64): f64 {
        if (ttf := _.ttf_data) {
            if (head := parseTtfHead(ttf)) {
                if (head.units_per_em > 0) {
                    if (hmtx := parseTtfHmtx(ttf, gid)) {
                        const adv: u16 = hmtx.advance_width;
                        const upem: u16 = head.units_per_em;
                        return ((adv as f64) / (upem as f64)) * font_size;
                    }
                }
            }
        }
        if (cp == ' ') return font_size * 0.35;
        if (cp == 'i' || cp == 'l' || cp == 'I' || cp == '.' || cp == ',' || cp == '!' || cp == ':') {
            return font_size * 0.38;
        }
        if (cp == 'm' || cp == 'w' || cp == 'M' || cp == 'W') {
            return font_size * 0.78;
        }
        if (isCjkCodepoint(cp)) {
            return font_size * 1.0;
        }
        return font_size * _.fallback_advance_ratio;
    }

    fn kerningDelta(prev_cp: u32, prev_gid: u16, cur_cp: u32, cur_gid: u16, font_size: f64): f64 {
        let delta = _.customKerning(prev_cp, cur_cp) * font_size;
        if (ttf := _.ttf_data) {
            if (head := parseTtfHead(ttf)) {
                if (head.units_per_em > 0) {
                    const k_units = lookupTtfKern(ttf, prev_gid, cur_gid);
                    if (k_units != 0) {
                        const ku: i16 = k_units;
                        const upem: u16 = head.units_per_em;
                        delta += ((ku as f64) / (upem as f64)) * font_size;
                    }
                }
            }
        }
        return delta;
    }

    fn verticalMetrics(font_size: f64): [3]f64 {
        if (ttf := _.ttf_data) {
            if (head := parseTtfHead(ttf)) {
                if (head.units_per_em > 0) {
                    if (hhea := parseTtfHhea(ttf)) {
                        const upem: u16 = head.units_per_em;
                        const scale = font_size / (upem as f64);
                        const asc_i: i16 = hhea.ascender;
                        const desc_i: i16 = hhea.descender;
                        const gap_i: i16 = hhea.line_gap;
                        const asc = (asc_i as f64) * scale;
                        const desc = (desc_i as f64) * scale;
                        const gap = (gap_i as f64) * scale;
                        const out: [3]f64 = [asc, desc, asc - desc + gap];
                        return out;
                    }
                }
            }
        }
        const asc = font_size * 0.8;
        const desc = -font_size * 0.2;
        const out: [3]f64 = [asc, desc, font_size * 1.2];
        return out;
    }

    /// Shapes UTF-8 `text` at `font_size`, computing per-glyph positions with advance and kerning.
    pub fn shapeText(alloc: std.mem.Allocator, text: []const u8, font_size: f64): ShapedRun ! RasterError {
        if (font_size <= 0.0) return RasterError.InvalidArgument;
        const vm = _.verticalMetrics(font_size);
        let run = ShapedRun{
            glyphs: ManagedVec<ShapedGlyph>.init(alloc),
            total_width: 0.0,
            ascent: vm[0],
            descent: vm[1],
            line_height: vm[2],
            font_size: font_size,
        };
        errdefer run.deinit(alloc);

        let pen_x: f64 = 0.0;
        let has_prev = false;
        let prev_cp: u32 = 0;
        let prev_gid: u16 = 0;

        let idx: usize = 0;
        while (idx < text.len) {
            const decoded = decodeUtf8Next(text, idx);
            idx = decoded.next_idx;
            const cp = decoded.cp;

            let gid: u16 = 0;
            if (ttf := _.ttf_data) {
                gid = lookupCmapGlyph(ttf, cp) ?? 0;
            }

            if (has_prev) {
                pen_x += _.kerningDelta(prev_cp, prev_gid, cp, gid, font_size);
            }

            const adv = _.glyphAdvance(cp, gid, font_size);
            run.glyphs.push(ShapedGlyph{
                codepoint: cp,
                glyph_id: gid,
                x_offset: 0.0,
                y_offset: 0.0,
                x_advance: adv,
                x_pos: pen_x,
                y_pos: 0.0,
            }) catch return RasterError.OutOfMemory;

            pen_x += adv;
            prev_cp = cp;
            prev_gid = gid;
            has_prev = true;
        }

        run.total_width = pen_x;
        return run;
    }

    /// Measures `text` at `font_size` without allocating a `ShapedRun`.
    pub fn measureText(text: []const u8, font_size: f64): TextMetrics {
        if (font_size <= 0.0) return TextMetrics{};
        const vm = _.verticalMetrics(font_size);

        let pen_x: f64 = 0.0;
        let count: usize = 0;
        let has_prev = false;
        let prev_cp: u32 = 0;
        let prev_gid: u16 = 0;

        let idx: usize = 0;
        while (idx < text.len) {
            const decoded = decodeUtf8Next(text, idx);
            idx = decoded.next_idx;
            const cp = decoded.cp;

            let gid: u16 = 0;
            if (ttf := _.ttf_data) {
                gid = lookupCmapGlyph(ttf, cp) ?? 0;
            }

            if (has_prev) {
                pen_x += _.kerningDelta(prev_cp, prev_gid, cp, gid, font_size);
            }

            pen_x += _.glyphAdvance(cp, gid, font_size);
            prev_cp = cp;
            prev_gid = gid;
            has_prev = true;
            count += 1;
        }

        return TextMetrics{
            width: pen_x,
            height: vm[2],
            ascent: vm[0],
            descent: vm[1],
            glyph_count: count,
        };
    }

    /// Wraps UTF-8 `text` into lines fitting within `max_width` at `font_size`.
    /// Breaks at whitespace, hyphens (`'-'`), CJK character boundaries, and explicit newlines (`\n`),
    /// falling back to mid-word character wrapping when a single word exceeds `max_width`.
    pub fn wrapText(
        alloc: std.mem.Allocator,
        text: []const u8,
        max_width: f64,
        font_size: f64,
    ): WrappedText ! RasterError {
        if (font_size <= 0.0) return RasterError.InvalidArgument;
        const vm = _.verticalMetrics(font_size);
        let result = WrappedText{
            lines: ManagedVec<WrappedLine>.init(alloc),
            max_line_width: 0.0,
            total_height: 0.0,
            line_height: vm[2],
        };
        errdefer result.deinit(alloc);

        if (text.len == 0) {
            return result;
        }

        let para_start: usize = 0;
        while (para_start <= text.len) {
            let para_end = para_start;
            while (para_end < text.len && text[para_end] != '\n') : (para_end += 1) {}
            const next_para = if (para_end < text.len) (para_end + 1) else (text.len + 1);
            let trim_end = para_end;
            if (trim_end > para_start && text[trim_end - 1] == '\r') {
                trim_end -= 1;
            }

            if (trim_end == para_start) {
                result.lines.push(WrappedLine{
                    start: para_start,
                    end: para_start,
                    width: 0.0,
                }) catch return RasterError.OutOfMemory;
                para_start = next_para;
                continue;
            }

            let line_start = para_start;
            while (line_start < trim_end) {
                let idx = line_start;
                let pen_x: f64 = 0.0;
                let has_prev = false;
                let prev_cp: u32 = 0;
                let prev_gid: u16 = 0;

                let has_break = false;
                let break_end = line_start;
                let break_next = line_start;
                let break_width: f64 = 0.0;
                let last_non_space_end = line_start;
                let last_non_space_width: f64 = 0.0;
                let wrapped_line = false;

                while (idx < trim_end) {
                    const cur_pos = idx;
                    const decoded = decodeUtf8Next(text, idx);
                    const next_pos = if (decoded.next_idx > trim_end) trim_end else decoded.next_idx;
                    const cp = decoded.cp;

                    let gid: u16 = 0;
                    if (ttf := _.ttf_data) {
                        gid = lookupCmapGlyph(ttf, cp) ?? 0;
                    }

                    let step_w = _.glyphAdvance(cp, gid, font_size);
                    if (has_prev) {
                        step_w += _.kerningDelta(prev_cp, prev_gid, cp, gid, font_size);
                    }

                    const is_space = (cp == ' ' || cp == '\t');
                    const is_cjk = isCjkCodepoint(cp);

                    // Before a CJK character, if line already has content, that's a valid break opportunity
                    if (is_cjk && cur_pos > line_start && !is_space) {
                        has_break = true;
                        break_end = last_non_space_end;
                        break_next = cur_pos;
                        break_width = last_non_space_width;
                    }

                    const new_w = pen_x + step_w;
                    if (max_width > 0.0 && new_w > max_width && cur_pos > line_start && !is_space) {
                        let emit_end = cur_pos;
                        let emit_next = cur_pos;
                        let emit_w = pen_x;
                        if (has_break && break_end > line_start) {
                            emit_end = break_end;
                            emit_next = break_next;
                            emit_w = break_width;
                        }
                        result.lines.push(WrappedLine{
                            start: line_start,
                            end: emit_end,
                            width: emit_w,
                        }) catch return RasterError.OutOfMemory;
                        if (emit_w > result.max_line_width) {
                            result.max_line_width = emit_w;
                        }

                        // Skip leading spaces after a soft wrap
                        let next_start = emit_next;
                        while (next_start < trim_end && (text[next_start] == ' ' || text[next_start] == '\t')) : (next_start += 1) {}
                        line_start = next_start;
                        wrapped_line = true;
                        break;
                    }

                    pen_x = new_w;
                    prev_cp = cp;
                    prev_gid = gid;
                    has_prev = true;
                    idx = next_pos;

                    if (is_space) {
                        if (last_non_space_end > line_start) {
                            has_break = true;
                            break_end = last_non_space_end;
                            break_next = next_pos;
                            break_width = last_non_space_width;
                        }
                    } else {
                        last_non_space_end = next_pos;
                        last_non_space_width = pen_x;
                        if (cp == '-' || is_cjk) {
                            has_break = true;
                            break_end = next_pos;
                            break_next = next_pos;
                            break_width = pen_x;
                        }
                    }
                }

                if (!wrapped_line) {
                    const final_end = if (last_non_space_end > line_start) last_non_space_end else trim_end;
                    const final_w = if (last_non_space_end > line_start) last_non_space_width else pen_x;
                    result.lines.push(WrappedLine{
                        start: line_start,
                        end: final_end,
                        width: final_w,
                    }) catch return RasterError.OutOfMemory;
                    if (final_w > result.max_line_width) {
                        result.max_line_width = final_w;
                    }
                    break;
                }
            }

            para_start = next_para;
        }

        result.total_height = (result.lines.items.len as f64) * result.line_height;
        return result;
    }

    /// Shapes and renders `text` onto `canvas` at baseline `(x, y)` with `color`.
    pub fn drawText(
        canvas: *Canvas2D,
        x: f64,
        y: f64,
        text: []const u8,
        font_size: f64,
        color: ColorRgba,
    ): void ! RasterError {
        if (font_size <= 0.0 || text.len == 0 || color.a == 0) return;

        let run = _.shapeText(_.allocator, text, font_size)?;
        defer run.deinit(_.allocator);

        const rasterizer = GlyphRasterizer.init();
        let gi: usize = 0;
        while (gi < run.glyphs.items.len) : (gi += 1) {
            const g = run.glyphs.items[gi];
            let bmp = GlyphBitmap{};
            let used_ttf = false;

            if (ttf := _.ttf_data) {
                if (g.glyph_id != 0) {
                    const maybe_bmp: GlyphBitmap? = rasterizer.rasterizeTtfGlyph(_.allocator, ttf, g.glyph_id, font_size) catch null;
                    if (tbmp := maybe_bmp) {
                        bmp = tbmp;
                        used_ttf = true;
                    }
                }
            }

            if (!used_ttf) {
                bmp = rasterizer.rasterizeFallbackGlyph(_.allocator, g.codepoint, font_size)?;
            }
            defer bmp.deinit(_.allocator);

            if (bmp.width > 0 && bmp.height > 0) {
                const gx = floorI32(x + g.x_pos + g.x_offset) + bmp.bearing_x;
                const gy = floorI32(y + g.y_pos + g.y_offset) - bmp.bearing_y;
                canvas.blitAlphaMask(gx, gy, bmp.width, bmp.height, bmp.pixels, color);
            }
        }
    }
}
