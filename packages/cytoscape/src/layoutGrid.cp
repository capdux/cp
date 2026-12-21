// Cytoscape Grid Layout: arranges nodes in a well-spaced rectangular grid with optional overlap avoidance
// Ported from cytoscape/src/extensions/layout/grid.mjs
const std = @import("std");
import { GraphStore } from "./element.cp";
import { Collection } from "./collection.cp";
import { Point } from "./math.cp";
import { nodeLayoutDimensions } from "./collectionDimensions.cp";
import { LayoutRunStats, LayoutBounds, collectLayoutNodes, applyPositions, updateCompoundParentCenters } from "./layoutBase.cp";

pub struct GridLayoutOptions {
    pub bounds: LayoutBounds = LayoutBounds{ x1: 0.0, y1: 0.0, w: 800.0, h: 600.0 },
    pub padding: f64 = 30.0,
    pub rows: usize? = null,
    pub cols: usize? = null,
    pub condense: bool = false,
    pub avoidOverlap: bool = true,
    pub avoidOverlapPadding: f64 = 10.0,
    pub spacingFactor: f64 = 1.0,
    pub includeLabels: bool = false,
}

pub fn runGridLayout(
    allocator: std.mem.Allocator,
    store: *GraphStore,
    scope: *const Collection,
    opts: GridLayoutOptions,
): !LayoutRunStats {
    let nodes = try collectLayoutNodes(allocator, store, scope, true);
    defer nodes.deinit(allocator);

    const n = nodes.items.len;
    if (n == 0) return LayoutRunStats{};

    // Compute rows & cols matching Cytoscape's aspect-ratio heuristic
    const nf = @as(f64, @floatFromInt(n));
    const aspect = if (opts.bounds.h > 1e-6) opts.bounds.w / opts.bounds.h else 1.0;

    let rows: usize = 1;
    let cols: usize = n;
    if (rOpt := opts.rows) {
        rows = @max(rOpt, @as(usize, 1));
        if (cOpt := opts.cols) {
            cols = @max(cOpt, @as(usize, 1));
        } else {
            cols = @as(usize, @intFromFloat(@ceil(nf / @as(f64, @floatFromInt(rows)))));
        }
    } else if (cOpt := opts.cols) {
        cols = @max(cOpt, @as(usize, 1));
        rows = @as(usize, @intFromFloat(@ceil(nf / @as(f64, @floatFromInt(cols)))));
    } else {
        const splits = @sqrt(nf * opts.bounds.h / @max(opts.bounds.w, 1.0));
        rows = @max(@as(usize, @intFromFloat(@round(splits))), @as(usize, 1));
        cols = @max(@as(usize, @intFromFloat(@ceil(nf / @as(f64, @floatFromInt(rows))))), @as(usize, 1));
        if (rows * cols < n) {
            if (aspect >= 1.0) cols += 1 else rows += 1;
        }
    }

    // Compute cell dimensions
    let maxNodeW: f64 = 0.0;
    let maxNodeH: f64 = 0.0;
    for (idx of nodes.items) {
        const dim = nodeLayoutDimensions(store, idx, opts.includeLabels);
        if (dim.w > maxNodeW) maxNodeW = dim.w;
        if (dim.h > maxNodeH) maxNodeH = dim.h;
    }

    let cellW: f64 = if (opts.condense) 0.0 else (opts.bounds.w - 2.0 * opts.padding) / @as(f64, @floatFromInt(cols));
    let cellH: f64 = if (opts.condense) 0.0 else (opts.bounds.h - 2.0 * opts.padding) / @as(f64, @floatFromInt(rows));

    if (opts.avoidOverlap) {
        const minW = maxNodeW + opts.avoidOverlapPadding;
        const minH = maxNodeH + opts.avoidOverlapPadding;
        if (cellW < minW) cellW = minW;
        if (cellH < minH) cellH = minH;
    }

    cellW *= opts.spacingFactor;
    cellH *= opts.spacingFactor;

    let positions = try unsafe { allocator.alloc(Point, n) };
    defer { unsafe { allocator.free(positions); } }

    let i: usize = 0;
    while (i < n) {
        const r = i / cols;
        const c = i % cols;
        positions[i] = Point{
            x: opts.bounds.x1 + opts.padding + (@as(f64, @floatFromInt(c)) + 0.5) * cellW,
            y: opts.bounds.y1 + opts.padding + (@as(f64, @floatFromInt(r)) + 0.5) * cellH,
        };
        i += 1;
    }

    const stats = applyPositions(store, nodes.items, positions);
    updateCompoundParentCenters(store, scope);
    return stats;
}
