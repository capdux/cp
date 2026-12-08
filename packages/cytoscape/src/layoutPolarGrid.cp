// Cytoscape Hive Plot Layout & Polar Coordinate Layout
const std = @import("std");
import { GraphStore } from "./element.cp";
import { Collection } from "./collection.cp";
import { Point, PI, TWO_PI } from "./math.cp";
import { IndexedKey, sortIndexedKeysAsc } from "./util.cp";
import { LayoutRunStats, LayoutBounds, collectLayoutNodes, applyPositions, updateCompoundParentCenters } from "./layoutBase.cp";

pub struct HivePlotOptions {
    pub bounds: LayoutBounds = LayoutBounds{ x1: 0.0, y1: 0.0, w: 800.0, h: 800.0 },
    pub numAxes: usize = 3,
    pub innerRadius: f64 = 50.0,
    pub outerRadius: f64 = 320.0,
}

/// Hive Plot Layout: partitions nodes onto `numAxes` radial axes by degree bucket and orders along each axis.
pub fn runHivePlotLayout(
    allocator: std.mem.Allocator,
    store: *GraphStore,
    scope: *const Collection,
    opts: HivePlotOptions,
): !LayoutRunStats {
    let nodes = try collectLayoutNodes(allocator, store, scope, true);
    defer nodes.deinit(allocator);
    const n = nodes.items.len;
    if (n == 0) return LayoutRunStats{};

    const numAxes = @max(opts.numAxes, @as(usize, 2));
    let axes = try allocator.alloc(std.ArrayListUnmanaged(IndexedKey), numAxes);
    defer {
        let a: usize = 0;
        while (a < numAxes) {
            axes[a].deinit(allocator);
            a += 1;
        }
        allocator.free(axes);
    }
    let a: usize = 0;
    while (a < numAxes) {
        axes[a] = std.ArrayListUnmanaged(IndexedKey).empty;
        a += 1;
    }

    // Assign each node to an axis by (degree % numAxes), ordered along axis by degree
    for (idx of nodes.items) {
        const deg = store.nodeDegree(idx, false);
        const axisIdx = deg % numAxes;
        try axes[axisIdx].append(allocator, IndexedKey{
            index: idx,
            key: @as(f64, @floatFromInt(deg)),
        });
    }

    let outIds = std.ArrayListUnmanaged(usize).empty;
    defer outIds.deinit(allocator);
    let outPos = std.ArrayListUnmanaged(Point).empty;
    defer outPos.deinit(allocator);

    const center = opts.bounds.center();
    const angleStep = TWO_PI / @as(f64, @floatFromInt(numAxes));

    a = 0;
    while (a < numAxes) {
        sortIndexedKeysAsc(axes[a].items);
        const theta = -PI * 0.5 + @as(f64, @floatFromInt(a)) * angleStep;
        const cnt = axes[a].items.len;
        let j: usize = 0;
        while (j < cnt) {
            const t = if (cnt > 1) @as(f64, @floatFromInt(j)) / @as(f64, @floatFromInt(cnt - 1)) else 0.5;
            const r = opts.innerRadius + t * (opts.outerRadius - opts.innerRadius);
            try outIds.append(allocator, axes[a].items[j].index);
            try outPos.append(allocator, Point{
                x: center.x + r * @cos(theta),
                y: center.y + r * @sin(theta),
            });
            j += 1;
        }
        a += 1;
    }

    const stats = applyPositions(store, outIds.items, outPos.items);
    updateCompoundParentCenters(store, scope);
    return stats;
}

/// Convert polar `(radius, angleRad)` around `center` to Cartesian `Point`.
pub fn polarToCartesian(center: Point, radius: f64, angleRad: f64): Point {
    return Point{
        x: center.x + radius * @cos(angleRad),
        y: center.y + radius * @sin(angleRad),
    };
}

/// Convert Cartesian `Point` relative to `center` into `{ radius, angleRad }`.
pub struct PolarCoord {
    pub radius: f64,
    pub angleRad: f64,
}

pub fn cartesianToPolar(center: Point, p: Point): PolarCoord {
    const dx = p.x - center.x;
    const dy = p.y - center.y;
    return PolarCoord{
        radius: @sqrt(dx * dx + dy * dy),
        angleRad: std.math.atan2(dy, dx),
    };
}
