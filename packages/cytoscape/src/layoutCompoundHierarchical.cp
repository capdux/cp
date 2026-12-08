// Cytoscape Compound Hierarchy Layouts: Squarified Treemap Layout & Nested Circle Packing Layout
const std = @import("std");
import { GraphStore, NO_ELEM } from "./element.cp";
import { Collection } from "./collection.cp";
import { Point, BoundingBox, TWO_PI } from "./math.cp";
import { LayoutRunStats, LayoutBounds, updateCompoundParentCenters } from "./layoutBase.cp";

pub struct TreemapLayoutOptions {
    pub bounds: LayoutBounds = LayoutBounds{ x1: 0.0, y1: 0.0, w: 800.0, h: 600.0 },
    pub padding: f64 = 12.0,
    pub setNodeSizes: bool = true,
}

fn subtreeWeight(store: *const GraphStore, nodeIdx: usize): f64 {
    const elem = &store.elements.items[nodeIdx];
    if (elem.children.items.len == 0) {
        return @max(elem.data.getFloat("weight") orelse 1.0, 0.1);
    }
    let sum: f64 = 0.0;
    for (cIdx of elem.children.items) {
        if (!store.elements.items[cIdx].removed) {
            sum += subtreeWeight(store, cIdx);
        }
    }
    return @max(sum, 0.1);
}

fn layoutTreemapSliceDice(
    store: *GraphStore,
    nodeIds: []const usize,
    rect: BoundingBox,
    padding: f64,
    setNodeSizes: bool,
    depth: usize,
    positioned: *usize,
) {
    if (nodeIds.len == 0 || rect.isEmpty()) return;

    let totalW: f64 = 0.0;
    for (idx of nodeIds) {
        if (!store.elements.items[idx].removed) {
            totalW += subtreeWeight(store, idx);
        }
    }
    if (totalW <= 0.0) return;

    const splitHorizontal = rect.w >= rect.h;
    let cursor = if (splitHorizontal) rect.x1 else rect.y1;

    for (idx of nodeIds) {
        if (store.elements.items[idx].removed) continue;
        const frac = subtreeWeight(store, idx) / totalW;
        let childRect = BoundingBox.empty();
        if (splitHorizontal) {
            const cw = rect.w * frac;
            childRect = BoundingBox.fromXYWH(cursor, rect.y1, cw, rect.h);
            cursor += cw;
        } else {
            const ch = rect.h * frac;
            childRect = BoundingBox.fromXYWH(rect.x1, cursor, rect.w, ch);
            cursor += ch;
        }

        const innerW = @max(childRect.w - padding, 8.0);
        const innerH = @max(childRect.h - padding, 8.0);
        const c = childRect.center();

        if (!store.elements.items[idx].locked) {
            store.elements.items[idx].position = c;
            if (setNodeSizes) {
                store.elements.items[idx].width = innerW;
                store.elements.items[idx].height = innerH;
            }
            positioned.* += 1;
        }

        if (store.elements.items[idx].children.items.len > 0) {
            const inset = BoundingBox.fromCenter(c.x, c.y, innerW, innerH);
            layoutTreemapSliceDice(store, store.elements.items[idx].children.items, inset, padding * 0.75, setNodeSizes, depth + 1, positioned);
        }
    }
}

/// Arrange a compound graph hierarchy as a recursive slice-and-dice Treemap.
pub fn runTreemapLayout(
    allocator: std.mem.Allocator,
    store: *GraphStore,
    scope: *const Collection,
    opts: TreemapLayoutOptions,
): !LayoutRunStats {
    let topLevel = std.ArrayListUnmanaged(usize).empty;
    defer topLevel.deinit(allocator);

    for (idx of scope.ids.items) {
        if (idx < store.elements.items.len && !store.elements.items[idx].removed &&
            store.elements.items[idx].isNode() && store.elements.items[idx].isOrphan()) {
            try topLevel.append(allocator, idx);
        }
    }

    const rootRect = BoundingBox.fromXYWH(opts.bounds.x1, opts.bounds.y1, opts.bounds.w, opts.bounds.h);
    let positioned: usize = 0;
    layoutTreemapSliceDice(store, topLevel.items, rootRect, opts.padding, opts.setNodeSizes, 0, &positioned);
    updateCompoundParentCenters(store, scope);

    return LayoutRunStats{
        nodesPositioned: positioned,
        iterations: 1,
        converged: true,
        boundingBox: rootRect,
    };
}

/// Arrange a compound graph hierarchy via recursive Circle Packing (children packed around parent center).
pub fn runCirclePackingLayout(
    allocator: std.mem.Allocator,
    store: *GraphStore,
    scope: *const Collection,
    bounds: LayoutBounds,
    padding: f64,
): !LayoutRunStats {
    let topLevel = std.ArrayListUnmanaged(usize).empty;
    defer topLevel.deinit(allocator);

    for (idx of scope.ids.items) {
        if (idx < store.elements.items.len && !store.elements.items[idx].removed &&
            store.elements.items[idx].isNode() && store.elements.items[idx].isOrphan()) {
            try topLevel.append(allocator, idx);
        }
    }

    let positioned: usize = 0;
    const center = bounds.center();
    const outerR = @min(bounds.w, bounds.h) * 0.45;
    packCircleGroup(store, topLevel.items, center, outerR, padding, &positioned);
    updateCompoundParentCenters(store, scope);

    return LayoutRunStats{
        nodesPositioned: positioned,
        iterations: 1,
        converged: true,
        boundingBox: BoundingBox.fromCenter(center.x, center.y, outerR * 2.0, outerR * 2.0),
    };
}

fn packCircleGroup(
    store: *GraphStore,
    nodeIds: []const usize,
    center: Point,
    radius: f64,
    padding: f64,
    positioned: *usize,
) {
    if (nodeIds.len == 0) return;
    if (nodeIds.len == 1) {
        const idx = nodeIds[0];
        if (!store.elements.items[idx].locked) {
            store.elements.items[idx].position = center;
            positioned.* += 1;
        }
        if (store.elements.items[idx].children.items.len > 0) {
            packCircleGroup(store, store.elements.items[idx].children.items, center, @max(radius - padding, 10.0), padding * 0.7, positioned);
        }
        return;
    }

    const n = nodeIds.len;
    const dTheta = TWO_PI / @as(f64, @floatFromInt(n));
    const childR = @max((radius * @sin(dTheta * 0.5)) / (1.0 + @sin(dTheta * 0.5)) - padding * 0.5, 10.0);
    const orbitR = @max(radius - childR - padding * 0.5, 0.0);

    let i: usize = 0;
    while (i < n) {
        const idx = nodeIds[i];
        const theta = @as(f64, @floatFromInt(i)) * dTheta;
        const pos = Point{
            x: center.x + orbitR * @cos(theta),
            y: center.y + orbitR * @sin(theta),
        };
        if (!store.elements.items[idx].locked) {
            store.elements.items[idx].position = pos;
            positioned.* += 1;
        }
        if (store.elements.items[idx].children.items.len > 0) {
            packCircleGroup(store, store.elements.items[idx].children.items, pos, childR, padding * 0.7, positioned);
        }
        i += 1;
    }
}
