// Cytoscape Breadthfirst Layout: hierarchical BFS tree/DAG layering (grid or concentric circle mode)
// Ported from cytoscape/src/extensions/layout/breadthfirst.mjs
const std = @import("std");
import { GraphStore, NO_ELEM } from "./element.cp";
import { Collection } from "./collection.cp";
import { roots as findRoots } from "./collectionTraversing.cp";
import { Point, PI, TWO_PI } from "./math.cp";
import { nodeLayoutDimensions } from "./collectionDimensions.cp";
import { LayoutRunStats, LayoutBounds, collectLayoutNodes, applyPositions, updateCompoundParentCenters } from "./layoutBase.cp";

pub struct BreadthfirstLayoutOptions {
    pub bounds: LayoutBounds = LayoutBounds{ x1: 0.0, y1: 0.0, w: 800.0, h: 600.0 },
    pub padding: f64 = 30.0,
    pub directed: bool = false,
    pub circle: bool = false,
    pub grid: bool = false,
    pub spacingFactor: f64 = 1.75,
    pub maximal: bool = false,
    pub avoidOverlap: bool = true,
    pub rootIds: []const []const u8 = &.{},
}

pub fn runBreadthfirstLayout(
    allocator: std.mem.Allocator,
    store: *GraphStore,
    scope: *const Collection,
    opts: BreadthfirstLayoutOptions,
): !LayoutRunStats {
    const total = store.elements.items.len;
    let nodes = try collectLayoutNodes(allocator, store, scope, true);
    defer nodes.deinit(allocator);
    const n = nodes.items.len;
    if (n == 0) return LayoutRunStats{};

    let depth = try allocator.alloc(usize, total);
    defer allocator.free(depth);
    @memset(depth, NO_ELEM);

    let queue = std.ArrayListUnmanaged(usize).empty;
    defer queue.deinit(allocator);

    // Seed roots
    if (opts.rootIds.len > 0) {
        for (rid of opts.rootIds) {
            if (idx := store.getIndexById(rid)) {
                if (scope.contains(idx) && store.elements.items[idx].isNode() && depth[idx] == NO_ELEM) {
                    depth[idx] = 0;
                    try queue.append(allocator, idx);
                }
            }
        }
    } else if (opts.directed) {
        let rCol = try findRoots(allocator, store, scope);
        defer rCol.deinit(allocator);
        for (idx of rCol.ids.items) {
            if (!store.elements.items[idx].isParent() && depth[idx] == NO_ELEM) {
                depth[idx] = 0;
                try queue.append(allocator, idx);
            }
        }
    }

    if (queue.items.len == 0) {
        depth[nodes.items[0]] = 0;
        try queue.append(allocator, nodes.items[0]);
    }

    // BFS across all components
    let maxDepth: usize = 0;
    let head: usize = 0;
    while (true) {
        while (head < queue.items.len) {
            const u = queue.items[head];
            head += 1;
            const dU = depth[u];
            if (dU > maxDepth) maxDepth = dU;

            for (eIdx of store.elements.items[u].incidentEdges.items) {
                const edge = &store.elements.items[eIdx];
                if (edge.removed || !scope.contains(eIdx) || edge.isLoop()) continue;
                if (opts.directed && edge.sourceIdx != u) continue;
                const v = if (edge.sourceIdx == u) edge.targetIdx else edge.sourceIdx;
                if (v == NO_ELEM || !scope.contains(v) || store.elements.items[v].isParent()) continue;

                if (depth[v] == NO_ELEM) {
                    depth[v] = dU + 1;
                    try queue.append(allocator, v);
                } else if (opts.maximal && dU + 1 > depth[v] && dU + 1 < n) {
                    // Push node deeper for maximal acyclic layering
                    depth[v] = dU + 1;
                    if (depth[v] > maxDepth) maxDepth = depth[v];
                }
            }
        }

        // Check for any unvisited disconnected component
        let nextUnvisited: usize = NO_ELEM;
        for (u of nodes.items) {
            if (depth[u] == NO_ELEM) {
                nextUnvisited = u;
                break;
            }
        }
        if (nextUnvisited == NO_ELEM) break;
        depth[nextUnvisited] = 0;
        try queue.append(allocator, nextUnvisited);
    }

    // Bucket nodes by depth
    const numLayers = maxDepth + 1;
    let layers = try allocator.alloc(std.ArrayListUnmanaged(usize), numLayers);
    defer {
        let li: usize = 0;
        while (li < numLayers) {
            layers[li].deinit(allocator);
            li += 1;
        }
        allocator.free(layers);
    }
    let li: usize = 0;
    while (li < numLayers) {
        layers[li] = std.ArrayListUnmanaged(usize).empty;
        li += 1;
    }

    let maxNodeSize: f64 = 30.0;
    for (u of nodes.items) {
        const d = if (depth[u] < numLayers) depth[u] else 0;
        try layers[d].append(allocator, u);
        const dim = nodeLayoutDimensions(store, u, false);
        const s = @max(dim.w, dim.h);
        if (s > maxNodeSize) maxNodeSize = s;
    }

    let orderedIds = std.ArrayListUnmanaged(usize).empty;
    defer orderedIds.deinit(allocator);
    let positions = std.ArrayListUnmanaged(Point).empty;
    defer positions.deinit(allocator);

    const minDist = maxNodeSize * opts.spacingFactor;
    const center = opts.bounds.center();

    if (opts.circle) {
        let d: usize = 0;
        while (d < numLayers) {
            const lv = layers[d].items;
            if (d == 0 && lv.len == 1) {
                try orderedIds.append(allocator, lv[0]);
                try positions.append(allocator, center);
            } else {
                const r = @as(f64, @floatFromInt(d + 1)) * minDist;
                const dTheta = TWO_PI / @as(f64, @floatFromInt(@max(lv.len, @as(usize, 1))));
                let j: usize = 0;
                while (j < lv.len) {
                    const theta = 1.5 * PI + @as(f64, @floatFromInt(j)) * dTheta;
                    try orderedIds.append(allocator, lv[j]);
                    try positions.append(allocator, Point{
                        x: center.x + r * @cos(theta),
                        y: center.y + r * @sin(theta),
                    });
                    j += 1;
                }
            }
            d += 1;
        }
    } else {
        const availW = @max(opts.bounds.w - 2.0 * opts.padding, minDist);
        const availH = @max(opts.bounds.h - 2.0 * opts.padding, minDist);
        let rowStep = availH / @as(f64, @floatFromInt(@max(numLayers, @as(usize, 1))));
        if (opts.avoidOverlap && rowStep < minDist) rowStep = minDist;

        let d: usize = 0;
        while (d < numLayers) {
            const lv = layers[d].items;
            const cnt = @max(lv.len, @as(usize, 1));
            let colStep = availW / @as(f64, @floatFromInt(cnt));
            if (opts.avoidOverlap && colStep < minDist) colStep = minDist;
            const totalRowW = colStep * @as(f64, @floatFromInt(lv.len));
            const startX = center.x - totalRowW * 0.5 + colStep * 0.5;
            const y = opts.bounds.y1 + opts.padding + (@as(f64, @floatFromInt(d)) + 0.5) * rowStep;

            let j: usize = 0;
            while (j < lv.len) {
                try orderedIds.append(allocator, lv[j]);
                try positions.append(allocator, Point{
                    x: startX + @as(f64, @floatFromInt(j)) * colStep,
                    y: y,
                });
                j += 1;
            }
            d += 1;
        }
    }

    const stats = applyPositions(store, orderedIds.items, positions.items);
    updateCompoundParentCenters(store, scope);
    return stats;
}
