// Glyph outlines (`OutlineCurve`, `Outline`, `OutlineCurveBuilder`, `OutlinedGlyph`)
// and analytical rasterization backed by `ab-glyph-rasterizer`.
// Ported 1:1 from `ab_glyph/src/outlined.rs` and `ab_glyph/src/ttfp/outliner.rs`.

const std = @import("std");
import {
    Point,
    point,
    Rasterizer,
    floorF32,
    ceilF32,
} from "ab-glyph-rasterizer";
import {
    PxScaleFactor,
    Rect,
    Glyph,
    truncF32,
    fractF32,
} from "./types.cp";

/// Straight line segment from `p0` to `p1`.
export struct LineCurve {
    pub p0: Point,
    pub p1: Point,
}

/// Quadratic Bezier curve from `p0` to `p2` with control point `p1`.
export struct QuadCurve {
    pub p0: Point,
    pub p1: Point,
    pub p2: Point,
}

/// Cubic Bezier curve from `p0` to `p3` with control points `p1` and `p2`.
export struct CubicCurve {
    pub p0: Point,
    pub p1: Point,
    pub p2: Point,
    pub p3: Point,
}

/// Glyph outline primitives.
/// Mirrors `ab_glyph::OutlineCurve`.
export union(enum) OutlineCurve {
    line: LineCurve,
    quad: QuadCurve,
    cubic: CubicCurve,
}

/// A raw collection of unscaled, unpositioned outline curves for a glyph.
/// Mirrors `ab_glyph::Outline`.
export struct Outline {
    pub bounds: Rect,
    pub curves: std.ArrayList(OutlineCurve),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.curves.deinit(alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): !Outline {
        let copy: std.ArrayList(OutlineCurve) = .empty;
        try copy.appendSlice(alloc, _.curves.items);
        return Outline {
            bounds: _.bounds,
            curves: copy,
        };
    }

    /// Convert unscaled bounds into pixel bounds at a given `scale_factor` and `position`.
    /// Mirrors `Outline::px_bounds`.
    pub fn pxBounds(scale_factor: PxScaleFactor, position: Point): Rect {
        const x_trunc = truncF32(position.x);
        const x_fract = fractF32(position.x);
        const y_trunc = truncF32(position.y);
        const y_fract = fractF32(position.y);

        return Rect {
            min: point(
                floorF32(_.bounds.min.x * scale_factor.horizontal + x_fract) + x_trunc,
                floorF32(_.bounds.min.y * -scale_factor.vertical + y_fract) + y_trunc,
            ),
            max: point(
                ceilF32(_.bounds.max.x * scale_factor.horizontal + x_fract) + x_trunc,
                ceilF32(_.bounds.max.y * -scale_factor.vertical + y_fract) + y_trunc,
            ),
        };
    }
}

/// Builder collecting contour drawing commands into `OutlineCurve`s.
/// Mirrors `ab_glyph::ttfp::outliner::OutlineCurveBuilder`.
export struct OutlineCurveBuilder {
    pub last: Point,
    pub last_move: Point?,
    pub curves: std.ArrayList(OutlineCurve),

    pub static fn init(): OutlineCurveBuilder {
        return OutlineCurveBuilder {
            last: point(0.0, 0.0),
            last_move: null,
            curves: .empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.curves.deinit(alloc);
    }

    pub fn moveTo(*_, x: f32, y: f32) {
        _.last = point(x, y);
        _.last_move = _.last;
    }

    pub fn lineTo(*_, alloc: std.mem.Allocator, x1: f32, y1: f32): !void {
        const p1 = point(x1, y1);
        try _.curves.append(alloc, OutlineCurve {
            line: LineCurve { p0: _.last, p1: p1 },
        });
        _.last = p1;
    }

    pub fn quadTo(*_, alloc: std.mem.Allocator, x1: f32, y1: f32, x2: f32, y2: f32): !void {
        const p1 = point(x1, y1);
        const p2 = point(x2, y2);
        try _.curves.append(alloc, OutlineCurve {
            quad: QuadCurve { p0: _.last, p1: p1, p2: p2 },
        });
        _.last = p2;
    }

    pub fn curveTo(*_, alloc: std.mem.Allocator, x1: f32, y1: f32, x2: f32, y2: f32, x3: f32, y3: f32): !void {
        const p1 = point(x1, y1);
        const p2 = point(x2, y2);
        const p3 = point(x3, y3);
        try _.curves.append(alloc, OutlineCurve {
            cubic: CubicCurve { p0: _.last, p1: p1, p2: p2, p3: p3 },
        });
        _.last = p3;
    }

    pub fn close(*_, alloc: std.mem.Allocator): !void {
        if (m := _.last_move) {
            _.last_move = null;
            try _.curves.append(alloc, OutlineCurve {
                line: LineCurve { p0: _.last, p1: m },
            });
            _.last = m;
        }
    }

    /// Close any open contour and take ownership of the accumulated curves list.
    pub fn takeOutline(*_, alloc: std.mem.Allocator): !std.ArrayList(OutlineCurve) {
        try _.close(alloc);
        const out = _.curves;
        _.curves = .empty;
        return out;
    }
}

/// Callback signature invoked by `OutlinedGlyph.draw` for each pixel `(x, y, coverage)`.
export type DrawPixelFn = fn (*anyopaque, u32, u32, f32): void;

/// A glyph that has been outlined at a specific pixel scale and position.
/// Mirrors `ab_glyph::OutlinedGlyph`.
export struct OutlinedGlyph {
    pub glyph_val: Glyph,
    pub px_bounds_val: Rect,
    pub scale_factor: PxScaleFactor,
    pub outline: Outline,

    /// Construct an `OutlinedGlyph` from `glyph`, `outline`, and `scale_factor`.
    pub static fn new(glyph_in: Glyph, outline_in: Outline, scale_factor: PxScaleFactor): OutlinedGlyph {
        const px_b = outline_in.pxBounds(scale_factor, glyph_in.position);
        return OutlinedGlyph {
            glyph_val: glyph_in,
            px_bounds_val: px_b,
            scale_factor: scale_factor,
            outline: outline_in,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.outline.deinit(alloc);
    }

    /// Returns the source `Glyph`.
    pub fn glyph(): Glyph {
        return _.glyph_val;
    }

    /// Conservative whole-number pixel bounding box for rasterization.
    pub fn pxBounds(): Rect {
        return _.px_bounds_val;
    }

    /// Rasterize this glyph outline using `ab-glyph-rasterizer::Rasterizer` and invoke `draw_fn(ctx, x, y, alpha)`.
    pub fn draw(alloc: std.mem.Allocator, ctx: *anyopaque, draw_fn: DrawPixelFn): !void {
        const w_f = _.px_bounds_val.width();
        const h_f = _.px_bounds_val.height();
        if (w_f <= 0.0 || h_f <= 0.0) return;

        const w: usize = @as(usize, @intFromFloat(w_f));
        const h: usize = @as(usize, @intFromFloat(h_f));
        if (w == 0 || h == 0) return;

        const h_factor = _.scale_factor.horizontal;
        const v_factor = -_.scale_factor.vertical;
        const off_x = _.glyph_val.position.x - _.px_bounds_val.min.x;
        const off_y = _.glyph_val.position.y - _.px_bounds_val.min.y;

        let rast = try Rasterizer.new(alloc, w, h);
        defer rast.deinit();

        for (curve of _.outline.curves.items) {
            switch (curve) {
                .line => |l| {
                    rast.drawLine(
                        point(l.p0.x * h_factor + off_x, l.p0.y * v_factor + off_y),
                        point(l.p1.x * h_factor + off_x, l.p1.y * v_factor + off_y),
                    );
                },
                .quad => |q| {
                    rast.drawQuad(
                        point(q.p0.x * h_factor + off_x, q.p0.y * v_factor + off_y),
                        point(q.p1.x * h_factor + off_x, q.p1.y * v_factor + off_y),
                        point(q.p2.x * h_factor + off_x, q.p2.y * v_factor + off_y),
                    );
                },
                .cubic => |c| {
                    rast.drawCubic(
                        point(c.p0.x * h_factor + off_x, c.p0.y * v_factor + off_y),
                        point(c.p1.x * h_factor + off_x, c.p1.y * v_factor + off_y),
                        point(c.p2.x * h_factor + off_x, c.p2.y * v_factor + off_y),
                        point(c.p3.x * h_factor + off_x, c.p3.y * v_factor + off_y),
                    );
                },
            }
        }

        rast.forEachPixel2d(@TypeOf(ctx), ctx, draw_fn);
    }
}
