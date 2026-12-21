// Coverage rasterizer for lines, quadratic & cubic beziers (mirrors `src/raster.rs`).
//
// Forked/repurposed from `font-rs` (Copyright 2015 Google Inc., Apache-2.0)
// and `ab_glyph_rasterizer` (Copyright 2020 Alex Butler, Apache-2.0).
// Cubic bezier drawing adapted from `stb_truetype`.

const std = @import("std");
import { ManagedVec } from "cap:col";

import { floorF32, ceilF32, sqrtF32, absF32, F32_EPSILON } from "./nostd_float.cp";
import { Point, point, lerp } from "./geometry.cp";

/// Rasterizer grid dimensions `(width, height)`.
pub struct Dimensions {
    pub width: usize,
    pub height: usize,

    pub fn eql(other: Dimensions): bool {
        return _.width == other.width and _.height == other.height;
    }
}

/// Line drawing callback signature (mirrors `DrawLineFn`).
pub type DrawLineFn = fn (*Rasterizer, Point, Point);

/// Flatness threshold for stb_truetype-style cubic subdivision.
pub const OBJSPACE_FLATNESS: f32 = 0.35;
/// Squared flatness threshold for cubic subdivision.
pub const OBJSPACE_FLATNESS_SQUARED: f32 = OBJSPACE_FLATNESS * OBJSPACE_FLATNESS;
/// Maximum recursion depth for cubic subdivision.
pub const MAX_RECURSION_DEPTH: u8 = 16;

/// Saturating conversion from `f32` to `usize`, matching Rust `as usize` semantics
/// where negative values clamp to `0`.
fn floatToUsizeSat(v: f32): usize {
    if (v <= 0.0 or std.math.isNan(v)) {
        return 0;
    }
    return @as(usize, @intFromFloat(v));
}

/// Coverage rasterizer for lines, quadratic & cubic beziers.
pub struct Rasterizer {
    pub alloc: std.mem.Allocator,
    pub width: usize,
    pub height: usize,
    pub a: std.ArrayList(f32),
    pub draw_line_fn: DrawLineFn,

    /// Allocates a new rasterizer that can draw onto a `width` x `height` alpha grid.
    ///
    /// ```cp
    /// let rasterizer = try Rasterizer.new(alloc, 14, 38);
    /// defer rasterizer.deinit();
    /// ```
    pub static fn new(alloc: std.mem.Allocator, width: usize, height: usize): Rasterizer! {
        const total = width * height + 4;
        let buf = ManagedVec<f32>.init(alloc);
        try buf.reserve(total);
        buf.items.len = total;
        @memset(buf.items, 0.0);
        return Rasterizer {
            alloc: alloc,
            width: width,
            height: height,
            a: buf,
            draw_line_fn: optimalDrawLineFn(),
        };
    }

    /// Releases the internal alpha grid buffer.
    pub fn deinit(*_) {
        _.a.deinit(_.alloc);
    }

    /// Resets the rasterizer to an empty `width` x `height` alpha grid. This method behaves as if
    /// the Rasterizer were re-created, with the advantage of not allocating if the total number of
    /// pixels of the grid does not increase.
    pub fn reset(*_, width: usize, height: usize): !void {
        _.width = width;
        _.height = height;
        const total = width * height + 4;
        _.a.items.len = 0;
        try _.a.ensureTotalCapacity(_.alloc, total);
        _.a.items.len = total;
        @memset(_.a.items, 0.0);
    }

    /// Clears the rasterizer. This method behaves as if the Rasterizer were re-created with the same
    /// dimensions, but does not perform an allocation.
    pub fn clear(*_) {
        @memset(_.a.items, 0.0);
    }

    /// Returns the dimensions the rasterizer was built to draw to.
    pub fn dimensions(): Dimensions {
        return Dimensions { width: _.width, height: _.height };
    }

    /// Helper implementing `add_assign_a_idx!`: adds `rhs` to `a[idx]` if in bounds.
    fn addAssignA(*_, idx_signed: i64, rhs: f32): bool {
        if (idx_signed < 0) {
            return false;
        }
        const idx: usize = @as(usize, @intCast(idx_signed));
        if (idx >= _.a.items.len) {
            return false;
        }
        _.a.items[idx] += rhs;
        return true;
    }

    /// Adds a straight line from `p0` to `p1` to the outline.
    pub fn drawLine(*_, p0: Point, p1: Point) {
        _.draw_line_fn(_, p0, p1);
    }

    /// Scalar implementation of analytical coverage line rasterization.
    pub fn drawLineScalar(*_, raw_p0: Point, raw_p1: Point) {
        if (absF32(raw_p0.y - raw_p1.y) <= F32_EPSILON) {
            return;
        }
        let dir: f32 = 1.0;
        let p0 = raw_p0;
        let p1 = raw_p1;
        if (raw_p0.y >= raw_p1.y) {
            dir = -1.0;
            p0 = raw_p1;
            p1 = raw_p0;
        }
        const dxdy = (p1.x - p0.x) / (p1.y - p0.y);
        let x = p0.x;
        const y0 = floatToUsizeSat(p0.y);
        if (p0.y < 0.0) {
            x -= p0.y * dxdy;
        }
        const y1_ceil = floatToUsizeSat(ceilF32(p1.y));
        const y_end = if (_.height < y1_ceil) _.height else y1_ceil;
        let y = y0;
        while (y < y_end) {
            const linestart = y * _.width;
            const y_f = @as(f32, @floatFromInt(y));
            const y_next_f = @as(f32, @floatFromInt(y + 1));
            const top = if (y_next_f < p1.y) y_next_f else p1.y;
            const bot = if (y_f > p0.y) y_f else p0.y;
            const dy = top - bot;
            const xnext = x + dxdy * dy;
            const d = dy * dir;
            const x0 = if (x < xnext) x else xnext;
            const x1 = if (x < xnext) xnext else x;
            const x0floor = floorF32(x0);
            const x0i = @as(i32, @intFromFloat(x0floor));
            const x1ceil = ceilF32(x1);
            const x1i = @as(i32, @intFromFloat(x1ceil));
            const linestart_i64 = @as(i64, @intCast(linestart));
            const linestart_x0i = linestart_i64 + @as(i64, x0i);
            if (linestart_x0i < 0) {
                y += 1;
                continue;
            }
            let oob = false;
            if (x1i <= x0i + 1) {
                const xmf = 0.5 * (x + xnext) - x0floor;
                if (!_.addAssignA(linestart_x0i, d - d * xmf)) {
                    oob = true;
                } else if (!_.addAssignA(linestart_x0i + 1, d * xmf)) {
                    oob = true;
                }
            } else {
                const s = 1.0 / (x1 - x0);
                const x0f = x0 - x0floor;
                const a0 = 0.5 * s * (1.0 - x0f) * (1.0 - x0f);
                const x1f = x1 - x1ceil + 1.0;
                const am = 0.5 * s * x1f * x1f;
                if (!_.addAssignA(linestart_x0i, d * a0)) {
                    oob = true;
                } else if (x1i == x0i + 2) {
                    if (!_.addAssignA(linestart_x0i + 1, d * (1.0 - a0 - am))) {
                        oob = true;
                    }
                } else {
                    const a1 = s * (1.5 - x0f);
                    if (!_.addAssignA(linestart_x0i + 1, d * (a1 - a0))) {
                        oob = true;
                    } else {
                        let xi = x0i + 2;
                        while (xi < x1i - 1) {
                            if (!_.addAssignA(linestart_i64 + @as(i64, xi), d * s)) {
                                oob = true;
                                break;
                            }
                            xi += 1;
                        }
                        if (!oob) {
                            const a2 = a1 + @as(f32, @floatFromInt(x1i - x0i - 3)) * s;
                            if (!_.addAssignA(linestart_i64 + @as(i64, x1i - 1), d * (1.0 - a2 - am))) {
                                oob = true;
                            }
                        }
                    }
                }
                if (!oob) {
                    if (!_.addAssignA(linestart_i64 + @as(i64, x1i), d * am)) {
                        oob = true;
                    }
                }
            }
            if (!oob) {
                x = xnext;
            }
            y += 1;
        }
    }

    /// Adds a quadratic Bezier curve from `p0` to `p2` to the outline using `p1` as the control.
    pub fn drawQuad(*_, p0: Point, p1: Point, p2: Point) {
        const devx = p0.x - 2.0 * p1.x + p2.x;
        const devy = p0.y - 2.0 * p1.y + p2.y;
        const devsq = devx * devx + devy * devy;
        if (devsq < 0.333) {
            _.drawLine(p0, p2);
            return;
        }
        const tol: f32 = 3.0;
        const n = 1 + floatToUsizeSat(floorF32(sqrtF32(sqrtF32(tol * devsq))));
        let p = p0;
        const nrecip = 1.0 / @as(f32, @floatFromInt(n));
        let t: f32 = 0.0;
        let i: usize = 0;
        while (i + 1 < n) {
            t += nrecip;
            const pn = lerp(t, lerp(t, p0, p1), lerp(t, p1, p2));
            _.drawLine(p, pn);
            p = pn;
            i += 1;
        }
        _.drawLine(p, p2);
    }

    /// Adds a cubic Bezier curve from `p0` to `p3` to the outline using `p1` as the control
    /// at the beginning of the curve and `p2` at the end of the curve.
    pub fn drawCubic(*_, p0: Point, p1: Point, p2: Point, p3: Point) {
        _.tessellateCubic(p0, p1, p2, p3, 0);
    }

    /// `stb_truetype`-style cubic approximation by recursive subdivision into line segments.
    fn tessellateCubic(*_, p0: Point, p1: Point, p2: Point, p3: Point, n: u8) {
        const longlen = p0.distanceTo(p1) + p1.distanceTo(p2) + p2.distanceTo(p3);
        const shortlen = p0.distanceTo(p3);
        const flatness_squared = longlen * longlen - shortlen * shortlen;

        if (n < MAX_RECURSION_DEPTH and flatness_squared > OBJSPACE_FLATNESS_SQUARED) {
            const p01 = lerp(0.5, p0, p1);
            const p12 = lerp(0.5, p1, p2);
            const p23 = lerp(0.5, p2, p3);

            const pa = lerp(0.5, p01, p12);
            const pb = lerp(0.5, p12, p23);

            const mp = lerp(0.5, pa, pb);

            _.tessellateCubic(p0, p01, pa, mp, n + 1);
            _.tessellateCubic(mp, pb, p23, p3, n + 1);
        } else {
            _.drawLine(p0, p3);
        }
    }

    /// Run a callback for each pixel `index` & `alpha`, with indices in `0..width * height`.
    ///
    /// An `alpha` coverage value of `0.0` means the pixel is not covered at all by the glyph,
    /// whereas a value of `1.0` (or greater) means the pixel is totally covered.
    pub fn forEachPixel(comptime Ctx: type, ctx: Ctx, px_fn: fn (Ctx, usize, f32)) {
        let acc: f32 = 0.0;
        const limit = _.width * _.height;
        let idx: usize = 0;
        while (idx < limit) {
            acc += _.a.items[idx];
            px_fn(ctx, idx, absF32(acc));
            idx += 1;
        }
    }

    /// Run a callback for each pixel `(x, y)` position & `alpha`.
    ///
    /// Convenience wrapper for `Rasterizer.forEachPixel`.
    pub fn forEachPixel2d(comptime Ctx: type, ctx: Ctx, px_fn: fn (Ctx, u32, u32, f32)) {
        if (_.width == 0) {
            return;
        }
        const width32 = @as(u32, @intCast(_.width));
        let acc: f32 = 0.0;
        const limit = _.width * _.height;
        let idx: usize = 0;
        while (idx < limit) {
            acc += _.a.items[idx];
            const idx32 = @as(u32, @intCast(idx));
            px_fn(ctx, idx32 % width32, idx32 / width32, absF32(acc));
            idx += 1;
        }
    }

    /// Materializes all pixel coverage alphas into a newly allocated `[]f32` slice of length `width * height`.
    pub fn toAlphaSlice(alloc: std.mem.Allocator): ([]f32)! {
        const limit = _.width * _.height;
        let out = try unsafe { alloc.alloc(f32, limit) };
        let acc: f32 = 0.0;
        let idx: usize = 0;
        while (idx < limit) {
            acc += _.a.items[idx];
            out[idx] = absF32(acc);
            idx += 1;
        }
        return out;
    }

    /// Formats the rasterizer as `Rasterizer { width: W, height: H }` (mirrors `core::fmt::Debug`).
    pub fn formatDebug(alloc: std.mem.Allocator): ([]u8)! {
        return std.fmt.allocPrint(alloc, "Rasterizer {{ width: {d}, height: {d} }}", .{ _.width, _.height });
    }
}

/// Scalar dispatch target for `optimalDrawLineFn`.
fn drawLineScalarDispatch(rast: *Rasterizer, p0: Point, p1: Point) {
    rast.drawLineScalar(p0, p1);
}

/// Returns the optimal `DrawLineFn` implementation for the current target.
pub fn optimalDrawLineFn(): DrawLineFn {
    return drawLineScalarDispatch;
}
