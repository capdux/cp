// Cytoscape Concentric Layout: arranges nodes in concentric circles ordered by metric (default: degree)
// Ported from cytoscape/src/extensions/layout/concentric.mjs
const std = @import("std");
import { GraphStore } from "./element.cp";
import { Collection } from "./collection.cp";
import { Point, PI, TWO_PI } from "./math.cp";
import { IndexedKey, sortIndexedKeysDesc } from "./util.cp";
import { nodeLayoutDimensions } from "./collectionDimensions.cp";
import { LayoutRunStats, LayoutBounds, collectLayoutNodes, applyPositions, updateCompoundParentCenters } from "./layoutBase.cp";

pub type ConcentricMetricFn = *const fn (store: *const GraphStore, nodeIdx: usize): f64;

pub fn defaultConcentricMetric(store: *const GraphStore, nodeIdx: usize): f64 {
    return @as(f64, @floatFromInt(store.nodeDegree(nodeIdx, true)));
}

pub struct ConcentricLayoutOptions {
    pub bounds: LayoutBounds = LayoutBounds{ x1: 0.0, y1: 0.0, w: 800.0, h: 600.0 },
    pub startAngle: f64 = 1.5 * PI,
    pub sweep: f64? = null,
    pub clockwise: bool = true,
    pub equidistant: bool = false,
    pub minNodeSpacing: f64 = 10.0,
    pub avoidOverlap: bool = true,
    pub spacingFactor: f64 = 1.0,
    pub levelWidth: f64? = null,
    pub metricFn: ConcentricMetricFn = defaultConcentricMetric,
}

pub fn runConcentricLayout(
    allocator: std.mem.Allocator,
    store: *GraphStore,
    scope: *const Collection,
    opts: ConcentricLayoutOptions,
): !LayoutRunStats {
    let nodes = try collectLayoutNodes(allocator, store, scope, true);
    defer nodes.deinit(allocator);

    const n = nodes.items.len;
    if (n == 0) return LayoutRunStats{};

    let scored = try allocator.alloc(IndexedKey, n);
    defer allocator.free(scored);

    let maxVal: f64 = 0.0;
    let maxNodeSize: f64 = 30.0;
    let i: usize = 0;
    while (i < n) {
        const idx = nodes.items[i];
        const v = opts.metricFn(store, idx);
        scored[i] = IndexedKey{ index: idx, key: v };
        if (v > maxVal) maxVal = v;
        const dim = nodeLayoutDimensions(store, idx, false);
        const s = @max(dim.w, dim.h);
        if (s > maxNodeSize) maxNodeSize = s;
        i += 1;
    }

    sortIndexedKeysDesc(scored);

    const levelW = opts.levelWidth orelse @max(maxVal / 4.0, 1.0);

    // Group sorted nodes into concentric levels
    let levels = std.ArrayListUnmanaged(std.ArrayListUnmanaged(usize)).empty;
    defer {
        for (lv of levels.items) {
            let m = lv;
            m.deinit(allocator);
        }
        levels.deinit(allocator);
    }

    for (sk of scored) {
        if (levels.items.len == 0) {
            let lv = std.ArrayListUnmanaged(usize).empty;
            try lv.append(allocator, sk.index);
            try levels.append(allocator, lv);
        } else {
            const lastLv = &levels.items[levels.items.len - 1];
            const firstInLv = lastLv.items[0];
            const firstScore = opts.metricFn(store, firstInLv);
            if (firstScore - sk.key <= levelW) {
                try lastLv.append(allocator, sk.index);
            } else {
                let lv = std.ArrayListUnmanaged(usize).empty;
                try lv.append(allocator, sk.index);
                try levels.append(allocator, lv);
            }
        }
    }

    const center = opts.bounds.center();
    let orderedIds = std.ArrayListUnmanaged(usize).empty;
    defer orderedIds.deinit(allocator);
    let positions = std.ArrayListUnmanaged(Point).empty;
    defer positions.deinit(allocator);

    let r: f64 = 0.0;
    const minDist = (maxNodeSize + opts.minNodeSpacing) * opts.spacingFactor;
    let li: usize = 0;
    while (li < levels.items.len) {
        const lv = levels.items[li].items;
        const count = lv.len;
        if (li == 0 && count == 1) {
            try orderedIds.append(allocator, lv[0]);
            try positions.append(allocator, center);
        } else {
            const sweep = opts.sweep orelse TWO_PI;
            const dTheta = sweep / @as(f64, @floatFromInt(@max(count, @as(usize, 1))));
            let levelR = r + minDist;
            if (opts.avoidOverlap && count > 1) {
                const halfSin = @sin(@min(dTheta * 0.5, PI * 0.5));
                if (halfSin > 1e-6) {
                    const neededR = minDist / (2.0 * halfSin);
                    if (neededR > levelR) levelR = neededR;
                }
            }
            if (opts.equidistant && li > 0) {
                levelR = @as(f64, @floatFromInt(li)) * minDist;
            }
            r = levelR;

            let j: usize = 0;
            while (j < count) {
                const step = @as(f64, @floatFromInt(j)) * dTheta;
                const theta = if (opts.clockwise) opts.startAngle + step else opts.startAngle - step;
                try orderedIds.append(allocator, lv[j]);
                try positions.append(allocator, Point{
                    x: center.x + r * @cos(theta),
                    y: center.y + r * @sin(theta),
                });
                j += 1;
            }
        }
        li += 1;
    }

    const stats = applyPositions(store, orderedIds.items, positions.items);
    updateCompoundParentCenters(store, scope);
    return stats;
}
