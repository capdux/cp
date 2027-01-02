// Cytoscape Visual Effects, Edge Gradients, Selection Marquee Geometry, and Curved Path Text Sampling
const std = @import("std");
import { ManagedVec } from "cap:col";
import { Point, BoundingBox, qbezierPtAt, qbezierTangentAt, angleBetween } from "./math.cp";
import { RgbaColor, lerpColor } from "./colors.cp";
import { clampF64 } from "./util.cp";

pub struct GradientStop {
    pub offset: f64, // [0.0, 1.0]
    pub color: RgbaColor,
}

pub struct LinearGradient {
    pub stops: ManagedVec<GradientStop> = ManagedVec<GradientStop>.init(std.heap.page_allocator),

    pub static fn init(): LinearGradient {
        return LinearGradient{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.stops.deinit();
    }

    pub fn addStop(*_, allocator: std.mem.Allocator, offset: f64, color: RgbaColor): !void {
        const clamped = clampF64(offset, 0.0, 1.0);
        if (_.stops.capacity() == 0 && _.stops.length() == 0) _.stops.alloc = allocator;
        try _.stops.push(GradientStop{ offset: clamped, color: color });
        // Keep sorted ascending by offset
        let i = _.stops.items.len - 1;
        while (i > 0 && _.stops.items[i - 1].offset > _.stops.items[i].offset) {
            const tmp = _.stops.items[i];
            _.stops.items[i] = _.stops.items[i - 1];
            _.stops.items[i - 1] = tmp;
            i -= 1;
        }
    }

    /// Sample interpolated RGBA color at position `t` in [0.0, 1.0].
    pub fn sample(tIn: f64): RgbaColor {
        if (_.stops.items.len == 0) return RgbaColor{};
        if (_.stops.items.len == 1) return _.stops.items[0].color;
        const t = clampF64(tIn, 0.0, 1.0);
        if (t <= _.stops.items[0].offset) return _.stops.items[0].color;
        const last = _.stops.items[_.stops.items.len - 1];
        if (t >= last.offset) return last.color;

        let i: usize = 0;
        while (i + 1 < _.stops.items.len) {
            const a = _.stops.items[i];
            const b = _.stops.items[i + 1];
            if (t >= a.offset && t <= b.offset) {
                const span = b.offset - a.offset;
                const localT = if (span > 1e-9) (t - a.offset) / span else 0.0;
                return lerpColor(a.color, b.color, localT);
            }
            i += 1;
        }
        return last.color;
    }
}

/// Overlay / Underlay halo geometry around a node or edge (matching Cytoscape `overlay-padding`, `underlay-padding`).
pub struct OverlayHalo {
    pub bounds: BoundingBox,
    pub color: RgbaColor,
    pub cornerRadius: f64,
}

pub fn computeNodeOverlayHalo(center: Point, w: f64, h: f64, padding: f64, color: RgbaColor, opacity: f64): OverlayHalo {
    const pad = @max(padding, 0.0);
    return OverlayHalo{
        bounds: BoundingBox.fromCenter(center.x, center.y, w + 2.0 * pad, h + 2.0 * pad),
        color: RgbaColor{ r: color.r, g: color.g, b: color.b, a: clampF64(opacity, 0.0, 1.0) },
        cornerRadius: @min(w, h) * 0.25 + pad * 0.5,
    };
}

/// Character placement along a quadratic Bezier edge curve (for curved edge labels).
pub struct CurvedGlyphPlacement {
    pub ch: u8,
    pub position: Point,
    pub angleRad: f64,
}

pub fn placeTextAlongQuadraticEdge(
    allocator: std.mem.Allocator,
    text: []const u8,
    p0: Point,
    cp: Point,
    p2: Point,
): !ManagedVec<CurvedGlyphPlacement> {
    let out = ManagedVec<CurvedGlyphPlacement>.init(allocator);
    errdefer out.deinit();
    if (text.len == 0) return out;

    const span = @min(0.8, 0.06 * @as(f64, @floatFromInt(text.len)));
    const startT = 0.5 - span * 0.5;
    const stepT = if (text.len > 1) span / @as(f64, @floatFromInt(text.len - 1)) else 0.0;

    let i: usize = 0;
    while (i < text.len) {
        const t = clampF64(startT + @as(f64, @floatFromInt(i)) * stepT, 0.05, 0.95);
        const pos = qbezierPtAt(p0, cp, p2, t);
        const tan = qbezierTangentAt(p0, cp, p2, t);
        const ang = std.math.atan2(tan.y, tan.x);
        try out.push(CurvedGlyphPlacement{
            ch: text[i],
            position: pos,
            angleRad: ang,
        });
        i += 1;
    }
    return out;
}

/// Compute the 8 resize/selection corner & edge handle points around a bounding box.
pub fn boundingBoxHandles(bb: BoundingBox): [8]Point {
    const cx = (bb.x1 + bb.x2) * 0.5;
    const cy = (bb.y1 + bb.y2) * 0.5;
    return .{
        Point{ x: bb.x1, y: bb.y1 }, // NW
        Point{ x: cx, y: bb.y1 },    // N
        Point{ x: bb.x2, y: bb.y1 }, // NE
        Point{ x: bb.x2, y: cy },    // E
        Point{ x: bb.x2, y: bb.y2 }, // SE
        Point{ x: cx, y: bb.y2 },    // S
        Point{ x: bb.x1, y: bb.y2 }, // SW
        Point{ x: bb.x1, y: cy },    // W
    };
}
