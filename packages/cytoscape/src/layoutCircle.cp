// Cytoscape Circle Layout: arranges nodes evenly around a circle
// Ported from cytoscape/src/extensions/layout/circle.mjs
const std = @import("std");
import { GraphStore } from "./element.cp";
import { Collection } from "./collection.cp";
import { Point, PI, TWO_PI } from "./math.cp";
import { nodeLayoutDimensions } from "./collectionDimensions.cp";
import { LayoutRunStats, LayoutBounds, collectLayoutNodes, applyPositions, updateCompoundParentCenters } from "./layoutBase.cp";

pub struct CircleLayoutOptions {
    pub bounds: LayoutBounds = LayoutBounds{ x1: 0.0, y1: 0.0, w: 800.0, h: 600.0 },
    pub padding: f64 = 30.0,
    pub radius: f64? = null,
    pub startAngle: f64 = 1.5 * PI, // top (3/2 * PI)
    pub sweep: f64? = null,
    pub clockwise: bool = true,
    pub avoidOverlap: bool = true,
    pub spacingFactor: f64 = 1.0,
    pub includeLabels: bool = false,
}

pub fn runCircleLayout(
    allocator: std.mem.Allocator,
    store: *GraphStore,
    scope: *const Collection,
    opts: CircleLayoutOptions,
): !LayoutRunStats {
    let nodes = try collectLayoutNodes(allocator, store, scope, true);
    defer nodes.deinit(allocator);

    const n = nodes.items.len;
    if (n == 0) return LayoutRunStats{};

    const center = opts.bounds.center();
    let positions = try unsafe { allocator.alloc(Point, n) };
    defer { unsafe { allocator.free(positions); } }

    if (n == 1) {
        positions[0] = center;
        const stats = applyPositions(store, nodes.items, positions);
        updateCompoundParentCenters(store, scope);
        return stats;
    }

    const sweep = opts.sweep orelse (TWO_PI - TWO_PI / @as(f64, @floatFromInt(n)));
    const dTheta = sweep / @as(f64, @floatFromInt(@max(n - 1, @as(usize, 1))));

    let maxDiam: f64 = 30.0;
    for (idx of nodes.items) {
        const dim = nodeLayoutDimensions(store, idx, opts.includeLabels);
        const diag = @sqrt(dim.w * dim.w + dim.h * dim.h);
        if (diag > maxDiam) maxDiam = diag;
    }

    let r = opts.radius orelse (@min(opts.bounds.w, opts.bounds.h) * 0.5 - opts.padding);
    if (r < 10.0) r = 10.0;

    if (opts.avoidOverlap && opts.radius == null) {
        const minChord = maxDiam * 1.1;
        const halfSin = @sin(@min(dTheta * 0.5, PI * 0.5));
        if (halfSin > 1e-6) {
            const minR = minChord / (2.0 * halfSin);
            if (minR > r) r = minR;
        }
    }
    r *= opts.spacingFactor;

    let i: usize = 0;
    while (i < n) {
        const step = @as(f64, @floatFromInt(i)) * dTheta;
        const theta = if (opts.clockwise) opts.startAngle + step else opts.startAngle - step;
        positions[i] = Point{
            x: center.x + r * @cos(theta),
            y: center.y + r * @sin(theta),
        };
        i += 1;
    }

    const stats = applyPositions(store, nodes.items, positions);
    updateCompoundParentCenters(store, scope);
    return stats;
}
