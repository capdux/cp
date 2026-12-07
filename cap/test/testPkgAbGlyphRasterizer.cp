// cap/test/testPkgAbGlyphRasterizer.cp — Tests for ab-glyph-rasterizer package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    F32_EPSILON,
    absF32,
    Point,
    point,
    lerp,
    Dimensions,
    Rasterizer,
} from "ab-glyph-rasterizer";

struct PixelSumCtx {
    pub total: f32,
    pub count: usize,
}

fn sumPixel(ctx: *PixelSumCtx, _idx: usize, alpha: f32) {
    ctx.total += alpha;
    ctx.count += 1;
}

struct Pixel2dCtx {
    pub max_x: u32,
    pub max_y: u32,
    pub covered: usize,
}

fn collect2d(ctx: *Pixel2dCtx, x: u32, y: u32, alpha: f32) {
    if (x > ctx.max_x) {
        ctx.max_x = x;
    }
    if (y > ctx.max_y) {
        ctx.max_y = y;
    }
    if (alpha > 0.5) {
        ctx.covered += 1;
    }
}

test("ab-glyph-rasterizer: Point arithmetic, distanceTo, lerp, formatDebug", () => {
    const alloc = std.testing.allocator;

    const dist = point(0.0, 0.0).distanceTo(point(3.0, 4.0));
    expect(absF32(dist - 5.0) <= F32_EPSILON).toBe(true);

    const sum = point(1.0, 2.0).add(point(2.0, 1.5));
    expect(absF32(sum.x - 3.0) <= F32_EPSILON).toBe(true);
    expect(absF32(sum.y - 3.5) <= F32_EPSILON).toBe(true);

    const diff = point(1.0, 2.0).sub(point(2.0, 1.5));
    expect(absF32(diff.x - (-1.0)) <= F32_EPSILON).toBe(true);
    expect(absF32(diff.y - 0.5) <= F32_EPSILON).toBe(true);

    let p = point(1.0, 2.0);
    p.addAssign(point(2.0, 1.5));
    expect(absF32(p.x - 3.0) <= F32_EPSILON).toBe(true);
    p.subAssign(point(2.0, 1.5));
    expect(absF32(p.x - 1.0) <= F32_EPSILON).toBe(true);

    const mid = lerp(0.5, point(0.0, 0.0), point(10.0, 20.0));
    expect(absF32(mid.x - 5.0) <= F32_EPSILON).toBe(true);
    expect(absF32(mid.y - 10.0) <= F32_EPSILON).toBe(true);

    const dbg = try point(1.0, 2.0).formatDebug(alloc);
    defer alloc.free(dbg);
    expect(std.mem.eql(u8, dbg, "point(1, 2)")).toBe(true);
});

test("ab-glyph-rasterizer: Rasterizer drawLine filled square coverage", () => {
    const alloc = std.testing.allocator;

    let rast = try Rasterizer.new(alloc, 4, 4);
    defer rast.deinit();

    expect(rast.dimensions().eql(Dimensions { width: 4, height: 4 })).toBe(true);

    // Draw closed 2x2 square from (1,1) to (3,3)
    rast.drawLine(point(1.0, 1.0), point(3.0, 1.0));
    rast.drawLine(point(3.0, 1.0), point(3.0, 3.0));
    rast.drawLine(point(3.0, 3.0), point(1.0, 3.0));
    rast.drawLine(point(1.0, 3.0), point(1.0, 1.0));

    let ctx = PixelSumCtx { total: 0.0, count: 0 };
    rast.forEachPixel(*PixelSumCtx, &ctx, sumPixel);
    expect(ctx.count == 16).toBe(true);
    // 2x2 square covers 4.0 pixels of area
    expect(absF32(ctx.total - 4.0) < 0.05).toBe(true);

    let ctx2d = Pixel2dCtx { max_x: 0, max_y: 0, covered: 0 };
    rast.forEachPixel2d(*Pixel2dCtx, &ctx2d, collect2d);
    expect(ctx2d.max_x == 3).toBe(true);
    expect(ctx2d.max_y == 3).toBe(true);
    expect(ctx2d.covered == 4).toBe(true);

    // Clear resets coverage to 0
    rast.clear();
    const alphas = try rast.toAlphaSlice(alloc);
    defer alloc.free(alphas);
    expect(alphas.len == 16).toBe(true);
    expect(alphas[5] == 0.0).toBe(true);
});

test("ab-glyph-rasterizer: drawQuad, drawCubic, reset, formatDebug", () => {
    const alloc = std.testing.allocator;

    let rast = try Rasterizer.new(alloc, 14, 38);
    defer rast.deinit();

    rast.drawQuad(point(6.2, 34.5), point(7.2, 34.5), point(9.2, 34.0));
    rast.drawCubic(
        point(10.3, 16.4),
        point(8.6, 16.9),
        point(7.7, 16.5),
        point(8.2, 15.2),
    );

    try rast.reset(3, 4);
    expect(rast.dimensions().eql(Dimensions { width: 3, height: 4 })).toBe(true);

    const dbg = try rast.formatDebug(alloc);
    defer alloc.free(dbg);
    expect(std.mem.eql(u8, dbg, "Rasterizer { width: 3, height: 4 }")).toBe(true);
});
