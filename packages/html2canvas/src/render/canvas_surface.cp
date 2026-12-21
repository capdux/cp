// Software RGBA Framebuffer Canvas2D & FontMetrics (pure CP rendering backend)
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { Color, Rgba, unpack, packBytes, isTransparent } from "../css/types/color.cp";
import { ColorStop } from "../css/types/image.cp";
import { Bounds } from "../css/layout/bounds.cp";
import { TransformMatrix } from "../css/property_descriptors.cp";
import { Vector, QuadPath, PathType, PathSegment } from "./geometry.cp";

pub struct FontMetricResult {
    pub baseline: f64,
    pub middle: f64,
}

pub struct FontMetrics {
    pub scale: f64 = 1.0,

    pub static fn init(): FontMetrics {
        return FontMetrics { scale: 1.0 };
    }

    pub fn getMetrics(font_size: f64): FontMetricResult {
        return FontMetricResult {
            baseline: font_size * 0.8,
            middle: font_size * 0.5,
        };
    }
}

pub struct CanvasState {
    pub global_alpha: f64 = 1.0,
    pub clip_bounds: Bounds? = null,
    pub transform: TransformMatrix = TransformMatrix.identity(),
}

pub struct Canvas2D {
    pub width: u32,
    pub height: u32,
    pub scale: f64,
    pub pixels: []u8,
    pub state: CanvasState,
    pub state_stack: std.ArrayListUnmanaged(CanvasState),
    pub draw_ops: usize = 0,
    pub alloc: std.mem.Allocator,

    pub static fn init(alloc: std.mem.Allocator, width: u32, height: u32, scale: f64): !Canvas2D {
        const safe_w: u32 = if (width == 0) 1 else width;
        const safe_h: u32 = if (height == 0) 1 else height;
        const byte_len: usize = (safe_w as usize) * (safe_h as usize) * 4;
        const buf = try unsafe { alloc.alloc(u8, byte_len) };
        @memset(buf, 0);
        return Canvas2D {
            width: safe_w,
            height: safe_h,
            scale: if (scale > 0.0) scale else 1.0,
            pixels: buf,
            state: CanvasState {},
            state_stack: std.ArrayListUnmanaged(CanvasState).empty,
            alloc: alloc,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.alloc.free(_.pixels); }
        _.state_stack.deinit(_.alloc);
    }

    pub fn save(*_): !void {
        try _.state_stack.append(_.alloc, _.state);
    }

    pub fn restore(*_) {
        if (_.state_stack.items.len > 0) {
            if (prev := _.state_stack.pop()) {
                _.state = prev;
            }
        }
    }

    pub fn setGlobalAlpha(*_, alpha: f64) {
        let a = alpha;
        if (a < 0.0) a = 0.0;
        if (a > 1.0) a = 1.0;
        _.state.global_alpha = a;
    }

    pub fn setClipRect(*_, rect: Bounds) {
        if (existing := _.state.clip_bounds) {
            _.state.clip_bounds = existing.intersect(rect);
        } else {
            _.state.clip_bounds = rect;
        }
    }

    pub fn applyTransform(*_, mat: TransformMatrix) {
        _.state.transform = _.state.transform.multiply(mat);
    }

    pub fn translate(*_, dx: f64, dy: f64) {
        _.applyTransform(TransformMatrix { m: [1.0, 0.0, 0.0, 1.0, dx, dy] });
    }

    pub fn getPixel(x: u32, y: u32): Color {
        if (x >= _.width || y >= _.height) return 0;
        const off: usize = ((y as usize) * (_.width as usize) + (x as usize)) * 4;
        return packBytes(_.pixels[off], _.pixels[off + 1], _.pixels[off + 2], _.pixels[off + 3]);
    }

    pub fn putPixelRaw(*_, x: i32, y: i32, color: Color) {
        if (x < 0 || y < 0) return;
        const ux: u32 = x as u32;
        const uy: u32 = y as u32;
        if (ux >= _.width || uy >= _.height) return;

        if (clip := _.state.clip_bounds) {
            const fx: f64 = ux as f64;
            const fy: f64 = uy as f64;
            if (fx < clip.left || fx >= clip.right() || fy < clip.top || fy >= clip.bottom()) {
                return;
            }
        }

        const src = unpack(color);
        const eff_alpha: f64 = ((src.a as f64) / 255.0) * _.state.global_alpha;
        if (eff_alpha <= 0.0) return;

        const off: usize = ((uy as usize) * (_.width as usize) + (ux as usize)) * 4;
        if (eff_alpha >= 0.999) {
            _.pixels[off] = src.r;
            _.pixels[off + 1] = src.g;
            _.pixels[off + 2] = src.b;
            _.pixels[off + 3] = 255;
            return;
        }

        const dst_a: f64 = (_.pixels[off + 3] as f64) / 255.0;
        const out_a = eff_alpha + dst_a * (1.0 - eff_alpha);
        if (out_a <= 0.0) return;

        const dst_r: f64 = _.pixels[off] as f64;
        const dst_g: f64 = _.pixels[off + 1] as f64;
        const dst_b: f64 = _.pixels[off + 2] as f64;

        const out_r = ((src.r as f64) * eff_alpha + dst_r * dst_a * (1.0 - eff_alpha)) / out_a;
        const out_g = ((src.g as f64) * eff_alpha + dst_g * dst_a * (1.0 - eff_alpha)) / out_a;
        const out_b = ((src.b as f64) * eff_alpha + dst_b * dst_a * (1.0 - eff_alpha)) / out_a;

        _.pixels[off] = clampU8(out_r);
        _.pixels[off + 1] = clampU8(out_g);
        _.pixels[off + 2] = clampU8(out_b);
        _.pixels[off + 3] = clampU8(out_a * 255.0);
    }

    pub fn fillRect(*_, x: f64, y: f64, w: f64, h: f64, color: Color) {
        if (w <= 0.0 || h <= 0.0 || isTransparent(color)) return;
        _.draw_ops += 1;
        const p0 = _.state.transform.applyPoint(x, y);
        const p1 = _.state.transform.applyPoint(x + w, y + h);
        const sx0 = p0[0] * _.scale;
        const sy0 = p0[1] * _.scale;
        const sx1 = p1[0] * _.scale;
        const sy1 = p1[1] * _.scale;

        let min_x: i32 = (@floor(if (sx0 < sx1) sx0 else sx1)) as i32;
        let min_y: i32 = (@floor(if (sy0 < sy1) sy0 else sy1)) as i32;
        let max_x: i32 = (@ceil(if (sx0 > sx1) sx0 else sx1)) as i32;
        let max_y: i32 = (@ceil(if (sy0 > sy1) sy0 else sy1)) as i32;

        if (min_x < 0) min_x = 0;
        if (min_y < 0) min_y = 0;
        if (max_x > (_.width as i32)) max_x = _.width as i32;
        if (max_y > (_.height as i32)) max_y = _.height as i32;

        let py = min_y;
        while (py < max_y) {
            let px = min_x;
            while (px < max_x) {
                _.putPixelRaw(px, py, color);
                px += 1;
            }
            py += 1;
        }
    }

    pub fn drawLine(*_, x0: f64, y0: f64, x1: f64, y1: f64, color: Color, thickness: f64) {
        if (isTransparent(color)) return;
        _.draw_ops += 1;
        const p0 = _.state.transform.applyPoint(x0, y0);
        const p1 = _.state.transform.applyPoint(x1, y1);
        const sx0 = p0[0] * _.scale;
        const sy0 = p0[1] * _.scale;
        const sx1 = p1[0] * _.scale;
        const sy1 = p1[1] * _.scale;

        const dx = sx1 - sx0;
        const dy = sy1 - sy0;
        const steps_f = @max(@abs(dx), @abs(dy));
        const steps: i32 = if (steps_f < 1.0) 1 else (@ceil(steps_f)) as i32;
        const half_t: i32 = (@max(0.0, (thickness * _.scale - 1.0) * 0.5)) as i32;

        let s: i32 = 0;
        while (s <= steps) {
            const t: f64 = (s as f64) / (steps as f64);
            const cx: i32 = (@round(sx0 + dx * t)) as i32;
            const cy: i32 = (@round(sy0 + dy * t)) as i32;
            let oy: i32 = -half_t;
            while (oy <= half_t) {
                let ox: i32 = -half_t;
                while (ox <= half_t) {
                    _.putPixelRaw(cx + ox, cy + oy, color);
                    ox += 1;
                }
                oy += 1;
            }
            s += 1;
        }
    }

    pub fn fillQuadPath(*_, path: QuadPath, color: Color) {
        if (isTransparent(color)) return;
        const b = boundsOfQuadPath(path);
        _.fillRect(b.left, b.top, b.width, b.height, color);
    }

    pub fn fillLinearGradient(*_, area: Bounds, x0: f64, y0: f64, x1: f64, y1: f64, stops: []const ColorStop) {
        if (stops.len == 0 || area.isEmpty()) return;
        _.draw_ops += 1;
        const gdx = x1 - x0;
        const gdy = y1 - y0;
        const len_sq = gdx * gdx + gdy * gdy;

        let min_x: i32 = (@floor(area.left * _.scale)) as i32;
        let min_y: i32 = (@floor(area.top * _.scale)) as i32;
        let max_x: i32 = (@ceil(area.right() * _.scale)) as i32;
        let max_y: i32 = (@ceil(area.bottom() * _.scale)) as i32;
        if (min_x < 0) min_x = 0;
        if (min_y < 0) min_y = 0;
        if (max_x > (_.width as i32)) max_x = _.width as i32;
        if (max_y > (_.height as i32)) max_y = _.height as i32;

        let py = min_y;
        while (py < max_y) {
            const ly = ((py as f64) / _.scale) - area.top;
            let px = min_x;
            while (px < max_x) {
                const lx = ((px as f64) / _.scale) - area.left;
                let t: f64 = 0.0;
                if (len_sq > 0.0) {
                    t = ((lx - x0) * gdx + (ly - y0) * gdy) / len_sq;
                }
                const col = sampleGradientStops(stops, t);
                _.putPixelRaw(px, py, col);
                px += 1;
            }
            py += 1;
        }
    }

    pub fn fillRadialGradient(*_, area: Bounds, cx: f64, cy: f64, rx: f64, ry: f64, stops: []const ColorStop) {
        if (stops.len == 0 || area.isEmpty()) return;
        _.draw_ops += 1;
        const safe_rx = if (rx > 0.0) rx else 1.0;
        const safe_ry = if (ry > 0.0) ry else 1.0;

        let min_x: i32 = (@floor(area.left * _.scale)) as i32;
        let min_y: i32 = (@floor(area.top * _.scale)) as i32;
        let max_x: i32 = (@ceil(area.right() * _.scale)) as i32;
        let max_y: i32 = (@ceil(area.bottom() * _.scale)) as i32;
        if (min_x < 0) min_x = 0;
        if (min_y < 0) min_y = 0;
        if (max_x > (_.width as i32)) max_x = _.width as i32;
        if (max_y > (_.height as i32)) max_y = _.height as i32;

        let py = min_y;
        while (py < max_y) {
            const dy = (((py as f64) / _.scale) - area.top - cy) / safe_ry;
            let px = min_x;
            while (px < max_x) {
                const dx = (((px as f64) / _.scale) - area.left - cx) / safe_rx;
                const t = @sqrt(dx * dx + dy * dy);
                const col = sampleGradientStops(stops, t);
                _.putPixelRaw(px, py, col);
                px += 1;
            }
            py += 1;
        }
    }

    pub fn drawText(*_, text: []const u8, x: f64, y: f64, font_size: f64, color: Color, letter_spacing: f64) {
        if (text.len == 0 || isTransparent(color)) return;
        _.draw_ops += 1;
        const glyph_w = @max(1.0, font_size * 0.55);
        const glyph_h = @max(1.0, font_size * 0.75);
        const stroke = @max(1.0, font_size * 0.12);

        let cx = x;
        for (ch of text) {
            if (ch > 0x20) {
                // Render deterministic glyph bounding strokes for visible characters
                _.fillRect(cx, y, glyph_w, stroke, color);
                _.fillRect(cx, y + glyph_h - stroke, glyph_w, stroke, color);
                _.fillRect(cx, y, stroke, glyph_h, color);
                if ((ch & 1) == 1) {
                    _.fillRect(cx + glyph_w - stroke, y, stroke, glyph_h, color);
                }
            }
            cx += glyph_w + font_size * 0.08 + letter_spacing;
        }
    }

    pub fn drawImageRgba(*_, src_w: u32, src_h: u32, src_pixels: []const u8, dst_x: f64, dst_y: f64, dst_w: f64, dst_h: f64) {
        if (src_w == 0 || src_h == 0 || dst_w <= 0.0 || dst_h <= 0.0) return;
        if (src_pixels.len < (src_w as usize) * (src_h as usize) * 4) return;
        _.draw_ops += 1;

        const sx0: i32 = (@floor(dst_x * _.scale)) as i32;
        const sy0: i32 = (@floor(dst_y * _.scale)) as i32;
        const sw: i32 = (@ceil(dst_w * _.scale)) as i32;
        const sh: i32 = (@ceil(dst_h * _.scale)) as i32;
        if (sw <= 0 || sh <= 0) return;

        let dy: i32 = 0;
        while (dy < sh) {
            const src_y: u32 = (((dy as f64) / (sh as f64)) * (src_h as f64)) as u32;
            const cy = if (src_y < src_h) src_y else src_h - 1;
            let dx: i32 = 0;
            while (dx < sw) {
                const src_x: u32 = (((dx as f64) / (sw as f64)) * (src_w as f64)) as u32;
                const cx = if (src_x < src_w) src_x else src_w - 1;
                const off: usize = ((cy as usize) * (src_w as usize) + (cx as usize)) * 4;
                const col = packBytes(src_pixels[off], src_pixels[off + 1], src_pixels[off + 2], src_pixels[off + 3]);
                _.putPixelRaw(sx0 + dx, sy0 + dy, col);
                dx += 1;
            }
            dy += 1;
        }
    }

    pub fn countNonZeroPixels(): usize {
        let count: usize = 0;
        let i: usize = 3;
        while (i < _.pixels.len) {
            if (_.pixels[i] > 0) count += 1;
            i += 4;
        }
        return count;
    }

    pub fn toPpm(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        const header = try std.fmt.allocPrint(alloc, "P6\n{d} {d}\n255\n", .{ _.width, _.height });
        defer { unsafe { alloc.free(header); } }
        try out.appendSlice(header);

        let i: usize = 0;
        while (i + 3 < _.pixels.len) {
            try out.appendByte(_.pixels[i]);
            try out.appendByte(_.pixels[i + 1]);
            try out.appendByte(_.pixels[i + 2]);
            i += 4;
        }
        return try out.toOwnedSlice();
    }
}

fn clampU8(v: f64): u8 {
    if (v <= 0.0) return 0;
    if (v >= 255.0) return 255;
    return (@round(v)) as u8;
}

pub fn sampleGradientStops(stops: []const ColorStop, t_in: f64): Color {
    if (stops.len == 0) return 0;
    if (stops.len == 1 || t_in <= stops[0].stop) return stops[0].color;
    if (t_in >= stops[stops.len - 1].stop) return stops[stops.len - 1].color;

    let i: usize = 0;
    while (i + 1 < stops.len) {
        const s0 = stops[i];
        const s1 = stops[i + 1];
        if (t_in >= s0.stop && t_in <= s1.stop) {
            const span = s1.stop - s0.stop;
            const f = if (span > 0.0) (t_in - s0.stop) / span else 0.0;
            const c0 = unpack(s0.color);
            const c1 = unpack(s1.color);
            const r = clampU8((c0.r as f64) + ((c1.r as f64) - (c0.r as f64)) * f);
            const g = clampU8((c0.g as f64) + ((c1.g as f64) - (c0.g as f64)) * f);
            const b = clampU8((c0.b as f64) + ((c1.b as f64) - (c0.b as f64)) * f);
            const a = clampU8((c0.a as f64) + ((c1.a as f64) - (c0.a as f64)) * f);
            return packBytes(r, g, b, a);
        }
        i += 1;
    }
    return stops[stops.len - 1].color;
}

pub fn boundsOfQuadPath(path: QuadPath): Bounds {
    let min_x: f64 = 1e18;
    let min_y: f64 = 1e18;
    let max_x: f64 = -1e18;
    let max_y: f64 = -1e18;

    for (seg of path.segments) {
        if (seg.kind == PathType.Vector) {
            if (seg.vec.x < min_x) min_x = seg.vec.x;
            if (seg.vec.y < min_y) min_y = seg.vec.y;
            if (seg.vec.x > max_x) max_x = seg.vec.x;
            if (seg.vec.y > max_y) max_y = seg.vec.y;
        } else {
            const pts: [4]Vector = [seg.curve.start, seg.curve.start_control, seg.curve.end_control, seg.curve.end];
            for (pt of pts) {
                if (pt.x < min_x) min_x = pt.x;
                if (pt.y < min_y) min_y = pt.y;
                if (pt.x > max_x) max_x = pt.x;
                if (pt.y > max_y) max_y = pt.y;
            }
        }
    }
    if (max_x <= min_x || max_y <= min_y) return Bounds.empty();
    return Bounds.init(min_x, min_y, max_x - min_x, max_y - min_y);
}
