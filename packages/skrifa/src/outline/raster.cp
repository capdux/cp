// Analytic anti-aliased glyph outline rasterizer (`AlphaMask`, `Rasterizer`)
// directly consuming `OutlinePen` paths with quadratic/cubic flattening and
// exact signed-area scanline coverage integration.

const std = @import("std");
import { BoundingBoxF32, PointF32 } from "../../../font-types/src/index.cp";
import { OutlinePen, PathCommandKind } from "./path.cp";
import { evalQuad, evalCubic } from "../scaler/truetype.cp";

// ============================================================================
// AlphaMask — 8-Bit Grayscale Coverage Bitmap
// ============================================================================

/// 8-bit alpha coverage mask produced by `Rasterizer.rasterize`.
pub struct AlphaMask {
    width: u32,
    height: u32,
    /// Placement offset of the mask's left edge in pixels.
    left: i32,
    /// Placement offset of the mask's top edge in pixels (Y-up font space).
    top: i32,
    pixels: []u8,
    allocator: std.mem.Allocator,

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.pixels); }
    }

    /// Returns the coverage byte `[0..255]` at `(x, y)` (top-down row order).
    pub fn coverageAt(x: u32, y: u32): u8 {
        if (x >= _.width or y >= _.height) return 0;
        return _.pixels[@as(usize, y) * @as(usize, _.width) + @as(usize, x)];
    }

    /// Counts the number of non-zero (covered) pixels in the mask.
    pub fn coveredPixelCount(): usize {
        let n: usize = 0;
        for (px of _.pixels) {
            if (px > 0) n += 1;
        }
        return n;
    }

    /// Computes total alpha coverage sum (useful for optical density / ink checks).
    pub fn totalCoverage(): u64 {
        let sum: u64 = 0;
        for (px of _.pixels) {
            sum += @as(u64, px);
        }
        return sum;
    }
}

// ============================================================================
// Rasterizer — Analytic Scanline Coverage Accumulator
// ============================================================================

/// Analytic scanline glyph rasterizer using non-zero winding rule (matching
/// `ab_glyph_rasterizer` / `fontdue` / `skrifa` companion rasterizers).
pub struct Rasterizer {
    allocator: std.mem.Allocator,
    width: usize,
    height: usize,
    accum: []f32,

    pub static fn init(allocator: std.mem.Allocator, width: usize, height: usize): Rasterizer! {
        const w = @max(width, 1);
        const h = @max(height, 1);
        let buf = try unsafe { allocator.alloc(f32, w * h + 1) };
        @memset(buf, 0.0);
        return Rasterizer {
            .allocator = allocator,
            .width = w,
            .height = h,
            .accum = buf,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.accum); }
    }

    pub fn reset(*_) {
        @memset(_.accum, 0.0);
    }

    /// Draws a single directed line segment from `(x0, y0)` to `(x1, y1)` in
    /// top-down rasterizer coordinates `[0..width, 0..height]`.
    pub fn drawLine(*_, x0In: f32, y0In: f32, x1In: f32, y1In: f32) {
        if (y0In == y1In) return;
        let dir: f32 = 1.0;
        let x0 = x0In;
        let y0 = y0In;
        let x1 = x1In;
        let y1 = y1In;
        if (y0 > y1) {
            dir = -1.0;
            const tx = x0;
            x0 = x1;
            x1 = tx;
            const ty = y0;
            y0 = y1;
            y1 = ty;
        }

        const hF: f32 = @floatFromInt(_.height);
        if (y1 <= 0.0 or y0 >= hF) return;

        const dxdy = (x1 - x0) / (y1 - y0);
        let yCur = @max(y0, 0.0);
        const yEnd = @min(y1, hF);

        while (yCur < yEnd) {
            const rowF = @floor(yCur);
            const row: usize = @intFromFloat(rowF);
            if (row >= _.height) break;

            const yNext = @min(rowF + 1.0, yEnd);
            const dy = yNext - yCur;
            const yMid = (yCur + yNext) * 0.5;
            const xMid = x0 + (yMid - y0) * dxdy;

            const wF: f32 = @floatFromInt(_.width);
            if (xMid <= 0.0) {
                _.accum[row * _.width] += dir * dy;
            } else if (xMid < wF) {
                const colF = @floor(xMid);
                const col: usize = @intFromFloat(colF);
                const frac = xMid - colF;
                const area = dir * dy;
                _.accum[row * _.width + col] += area * (1.0 - frac);
                if (col + 1 < _.width) {
                    _.accum[row * _.width + col + 1] += area * frac;
                }
            }
            yCur = yNext;
        }
    }

    /// Draws a quadratic Bézier curve `(p0, p1, p2)` by adaptive subdivision.
    pub fn drawQuad(*_, p0: PointF32, p1: PointF32, p2: PointF32) {
        const steps: usize = 8;
        let prev = p0;
        let i: usize = 1;
        while (i <= steps) : (i += 1) {
            const t = @as(f32, @floatFromInt(i)) / @as(f32, @floatFromInt(steps));
            const next = evalQuad(p0, p1, p2, t);
            _.drawLine(prev.x, prev.y, next.x, next.y);
            prev = next;
        }
    }

    /// Draws a cubic Bézier curve `(p0, p1, p2, p3)` by subdivision.
    pub fn drawCubic(*_, p0: PointF32, p1: PointF32, p2: PointF32, p3: PointF32) {
        const steps: usize = 10;
        let prev = p0;
        let i: usize = 1;
        while (i <= steps) : (i += 1) {
            const t = @as(f32, @floatFromInt(i)) / @as(f32, @floatFromInt(steps));
            const next = evalCubic(p0, p1, p2, p3, t);
            _.drawLine(prev.x, prev.y, next.x, next.y);
            prev = next;
        }
    }

    /// Integrates accumulated row deltas into an 8-bit `pixels` buffer.
    pub fn finishToPixels(outPixels: *[]u8) {
        let y: usize = 0;
        while (y < _.height) : (y += 1) {
            let acc: f32 = 0.0;
            const rowOff = y * _.width;
            let x: usize = 0;
            while (x < _.width) : (x += 1) {
                acc += _.accum[rowOff + x];
                const cov = std.math.clamp(@abs(acc), 0.0, 1.0);
                outPixels[rowOff + x] = @intFromFloat(@round(cov * 255.0));
            }
        }
    }

    /// Rasterizes an `OutlinePen` (in Y-up font pixel space) into a tightly
    /// fitted `AlphaMask`.
    pub static fn rasterizePen(allocator: std.mem.Allocator, pen: OutlinePen): AlphaMask?! {
        const bbox = pen.bounds() orelse return null;
        const left: i32 = @intFromFloat(@floor(bbox.xMin));
        const bottom: i32 = @intFromFloat(@floor(bbox.yMin));
        const right: i32 = @intFromFloat(@ceil(bbox.xMax));
        const top: i32 = @intFromFloat(@ceil(bbox.yMax));
        if (right <= left or top <= bottom) return null;

        const w: usize = @intCast(right - left);
        const h: usize = @intCast(top - bottom);
        let rast = try Rasterizer.init(allocator, w, h);
        defer rast.deinit();

        const offX: f32 = @floatFromInt(left);
        const topF: f32 = @floatFromInt(top);

        let startPt = PointF32 { .x = 0.0, .y = 0.0 };
        let curPt = PointF32 { .x = 0.0, .y = 0.0 };
        let hasCur = false;

        for (cmd of pen.items()) {
            switch (cmd.kind) {
                .MoveTo => {
                    startPt = PointF32 { .x = cmd.x0 - offX, .y = topF - cmd.y0 };
                    curPt = startPt;
                    hasCur = true;
                },
                .LineTo => {
                    const nextPt = PointF32 { .x = cmd.x0 - offX, .y = topF - cmd.y0 };
                    if (hasCur) rast.drawLine(curPt.x, curPt.y, nextPt.x, nextPt.y);
                    curPt = nextPt;
                },
                .QuadTo => {
                    const c = PointF32 { .x = cmd.x0 - offX, .y = topF - cmd.y0 };
                    const e = PointF32 { .x = cmd.x1 - offX, .y = topF - cmd.y1 };
                    if (hasCur) rast.drawQuad(curPt, c, e);
                    curPt = e;
                },
                .CurveTo => {
                    const c0 = PointF32 { .x = cmd.x0 - offX, .y = topF - cmd.y0 };
                    const c1 = PointF32 { .x = cmd.x1 - offX, .y = topF - cmd.y1 };
                    const e = PointF32 { .x = cmd.x2 - offX, .y = topF - cmd.y2 };
                    if (hasCur) rast.drawCubic(curPt, c0, c1, e);
                    curPt = e;
                },
                .Close => {
                    if (hasCur) {
                        rast.drawLine(curPt.x, curPt.y, startPt.x, startPt.y);
                        curPt = startPt;
                    }
                },
            }
        }

        let pixels = try unsafe { allocator.alloc(u8, w * h) };
        rast.finishToPixels(pixels);
        return AlphaMask {
            .width = @intCast(w),
            .height = @intCast(h),
            .left = left,
            .top = top,
            .pixels = pixels,
            .allocator = allocator,
        };
    }
}
