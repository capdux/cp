// Cytoscape Additional Geometric Layouts:
// Archimedean Spiral Layout, Hexagonal Grid Layout, Arc Diagram Layout, and Bipartite Two-Column Layout
const std = @import("std");
import { GraphStore, NO_ELEM } from "./element.cp";
import { Collection } from "./collection.cp";
import { Point, PI, TWO_PI } from "./math.cp";
import { LayoutRunStats, LayoutBounds, collectLayoutNodes, applyPositions, updateCompoundParentCenters } from "./layoutBase.cp";
import { checkBipartite } from "./algorithmsBfsDfs.cp";

/// Archimedean Spiral Layout (`r = a + b * theta`) — ideal for dense ordered sequences or time-series graphs.
pub struct SpiralLayoutOptions {
    pub bounds: LayoutBounds = LayoutBounds{ x1: 0.0, y1: 0.0, w: 800.0, h: 800.0 },
    pub startRadius: f64 = 20.0,
    pub spacing: f64 = 45.0,
    pub clockwise: bool = true,
}

pub fn runSpiralLayout(
    allocator: std.mem.Allocator,
    store: *GraphStore,
    scope: *const Collection,
    opts: SpiralLayoutOptions,
): !LayoutRunStats {
    let nodes = try collectLayoutNodes(allocator, store, scope, true);
    defer nodes.deinit(allocator);
    const n = nodes.items.len;
    if (n == 0) return LayoutRunStats{};

    let positions = try allocator.alloc(Point, n);
    defer allocator.free(positions);

    const center = opts.bounds.center();
    const b = opts.spacing / TWO_PI;
    let theta: f64 = 0.0;
    let i: usize = 0;
    while (i < n) {
        const r = opts.startRadius + b * theta;
        const ang = if (opts.clockwise) theta else -theta;
        positions[i] = Point{
            x: center.x + r * @cos(ang),
            y: center.y + r * @sin(ang),
        };
        // Advance arc length by approximately `opts.spacing`
        const dTheta = opts.spacing / @max(r, opts.spacing * 0.5);
        theta += dTheta;
        i += 1;
    }

    const stats = applyPositions(store, nodes.items, positions);
    updateCompoundParentCenters(store, scope);
    return stats;
}

/// Hexagonal Honeycomb Grid Layout (staggered even/odd rows for compact packing).
pub struct HexGridOptions {
    pub bounds: LayoutBounds = LayoutBounds{ x1: 0.0, y1: 0.0, w: 800.0, h: 600.0 },
    pub hexRadius: f64 = 40.0,
    pub cols: usize? = null,
}

pub fn runHexGridLayout(
    allocator: std.mem.Allocator,
    store: *GraphStore,
    scope: *const Collection,
    opts: HexGridOptions,
): !LayoutRunStats {
    let nodes = try collectLayoutNodes(allocator, store, scope, true);
    defer nodes.deinit(allocator);
    const n = nodes.items.len;
    if (n == 0) return LayoutRunStats{};

    const cols = opts.cols orelse @max(@as(usize, @intFromFloat(@ceil(@sqrt(@as(f64, @floatFromInt(n)))))), @as(usize, 1));
    const horizStep = opts.hexRadius * 1.7320508075688772;
    const vertStep = opts.hexRadius * 1.5;

    let positions = try allocator.alloc(Point, n);
    defer allocator.free(positions);

    let i: usize = 0;
    while (i < n) {
        const r = i / cols;
        const c = i % cols;
        const oddOffset: f64 = if (r % 2 == 1) horizStep * 0.5 else 0.0;
        positions[i] = Point{
            x: opts.bounds.x1 + @as(f64, @floatFromInt(c)) * horizStep + oddOffset,
            y: opts.bounds.y1 + @as(f64, @floatFromInt(r)) * vertStep,
        };
        i += 1;
    }

    const stats = applyPositions(store, nodes.items, positions);
    updateCompoundParentCenters(store, scope);
    return stats;
}

/// 1D Arc Diagram Layout (arranges nodes linearly along a horizontal or vertical baseline).
pub fn runArcDiagramLayout(
    allocator: std.mem.Allocator,
    store: *GraphStore,
    scope: *const Collection,
    bounds: LayoutBounds,
    spacing: f64,
    horizontal: bool,
): !LayoutRunStats {
    let nodes = try collectLayoutNodes(allocator, store, scope, true);
    defer nodes.deinit(allocator);
    const n = nodes.items.len;
    if (n == 0) return LayoutRunStats{};

    let positions = try allocator.alloc(Point, n);
    defer allocator.free(positions);

    const center = bounds.center();
    const totalSpan = if (n > 1) @as(f64, @floatFromInt(n - 1)) * spacing else 0.0;

    let i: usize = 0;
    while (i < n) {
        const offset = -totalSpan * 0.5 + @as(f64, @floatFromInt(i)) * spacing;
        if (horizontal) {
            positions[i] = Point{ x: center.x + offset, y: center.y };
        } else {
            positions[i] = Point{ x: center.x, y: center.y + offset };
        }
        i += 1;
    }

    const stats = applyPositions(store, nodes.items, positions);
    updateCompoundParentCenters(store, scope);
    return stats;
}

/// Bipartite Two-Column Layout (auto-detects bipartite partitions and places them in two aligned columns).
pub fn runBipartiteLayout(
    allocator: std.mem.Allocator,
    store: *GraphStore,
    scope: *const Collection,
    bounds: LayoutBounds,
    columnGap: f64,
    rowSpacing: f64,
): !LayoutRunStats {
    let bp = try checkBipartite(allocator, store, scope);
    defer bp.deinit(allocator);

    let outIds = std.ArrayListUnmanaged(usize).empty;
    defer outIds.deinit(allocator);
    let outPos = std.ArrayListUnmanaged(Point).empty;
    defer outPos.deinit(allocator);

    const center = bounds.center();
    const leftX = center.x - columnGap * 0.5;
    const rightX = center.x + columnGap * 0.5;

    const leftH = if (bp.left.len() > 1) @as(f64, @floatFromInt(bp.left.len() - 1)) * rowSpacing else 0.0;
    let i: usize = 0;
    while (i < bp.left.ids.items.len) {
        try outIds.append(allocator, bp.left.ids.items[i]);
        try outPos.append(allocator, Point{
            x: leftX,
            y: center.y - leftH * 0.5 + @as(f64, @floatFromInt(i)) * rowSpacing,
        });
        i += 1;
    }

    const rightH = if (bp.right.len() > 1) @as(f64, @floatFromInt(bp.right.len() - 1)) * rowSpacing else 0.0;
    i = 0;
    while (i < bp.right.ids.items.len) {
        try outIds.append(allocator, bp.right.ids.items[i]);
        try outPos.append(allocator, Point{
            x: rightX,
            y: center.y - rightH * 0.5 + @as(f64, @floatFromInt(i)) * rowSpacing,
        });
        i += 1;
    }

    const stats = applyPositions(store, outIds.items, outPos.items);
    updateCompoundParentCenters(store, scope);
    return stats;
}
