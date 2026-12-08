// Cytoscape Common Layout Options, Bounding Box Normalization, and Layout Lifecycle Helpers
// Ported from cytoscape/src/collection/layout.mjs & src/core/layout.mjs
const std = @import("std");
import { GraphStore, NO_ELEM } from "./element.cp";
import { Collection } from "./collection.cp";
import { Point, BoundingBox } from "./math.cp";
import { setNodePosition } from "./collectionDimensions.cp";

pub enum LayoutKind {
    Null,
    Preset,
    Random,
    Grid,
    Circle,
    Concentric,
    Breadthfirst,
    Cose,
}

pub struct LayoutBounds {
    pub x1: f64 = 0.0,
    pub y1: f64 = 0.0,
    pub w: f64 = 800.0,
    pub h: f64 = 600.0,

    pub static fn fromBoundingBox(bb: BoundingBox): LayoutBounds {
        return LayoutBounds{ x1: bb.x1, y1: bb.y1, w: bb.w, h: bb.h };
    }

    pub fn x2(): f64 {
        return _.x1 + _.w;
    }

    pub fn y2(): f64 {
        return _.y1 + _.h;
    }

    pub fn center(): Point {
        return Point{ x: _.x1 + _.w * 0.5, y: _.y1 + _.h * 0.5 };
    }
}

pub struct LayoutRunStats {
    pub nodesPositioned: usize = 0,
    pub iterations: usize = 0,
    pub converged: bool = true,
    pub boundingBox: BoundingBox = BoundingBox.empty(),
}

/// Extract all unlocked active nodes in `scope` (excluding compound parents if `leafOnly` is true).
pub fn collectLayoutNodes(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    leafOnly: bool,
): !std.ArrayListUnmanaged(usize) {
    let nodes = std.ArrayListUnmanaged(usize).empty;
    errdefer nodes.deinit(allocator);
    for (idx of scope.ids.items) {
        if (idx >= store.elements.items.len || store.elements.items[idx].removed) continue;
        const elem = &store.elements.items[idx];
        if (!elem.isNode()) continue;
        if (leafOnly && elem.isParent()) continue;
        try nodes.append(allocator, idx);
    }
    return nodes;
}

/// Apply computed positions to unlocked nodes and return resulting bounding box.
pub fn applyPositions(
    store: *GraphStore,
    nodeIds: []const usize,
    positions: []const Point,
): LayoutRunStats {
    let stats = LayoutRunStats{};
    const count = @min(nodeIds.len, positions.len);
    let i: usize = 0;
    while (i < count) {
        const idx = nodeIds[i];
        if (idx < store.elements.items.len && !store.elements.items[idx].removed && !store.elements.items[idx].locked) {
            setNodePosition(store, idx, positions[i]);
            stats.nodesPositioned += 1;
            stats.boundingBox.includePoint(positions[i].x, positions[i].y);
        }
        i += 1;
    }
    return stats;
}

/// Scale and translate `positions` to fit inside `bounds` with `padding`.
pub fn fitPositionsToBounds(positions: []Point, bounds: LayoutBounds, padding: f64) {
    if (positions.len == 0) return;
    let bb = BoundingBox.empty();
    for (p of positions) {
        bb.includePoint(p.x, p.y);
    }
    if (bb.isEmpty()) return;
    const availW = @max(bounds.w - 2.0 * padding, 1.0);
    const availH = @max(bounds.h - 2.0 * padding, 1.0);
    const scaleX = if (bb.w > 1e-6) availW / bb.w else 1.0;
    const scaleY = if (bb.h > 1e-6) availH / bb.h else 1.0;
    const scale = @min(scaleX, scaleY);
    const cx = (bb.x1 + bb.x2) * 0.5;
    const cy = (bb.y1 + bb.y2) * 0.5;
    const targetC = bounds.center();
    let i: usize = 0;
    while (i < positions.len) {
        positions[i] = Point{
            x: targetC.x + (positions[i].x - cx) * scale,
            y: targetC.y + (positions[i].y - cy) * scale,
        };
        i += 1;
    }
}

/// Update compound parent node positions to the center of their children's bounding boxes.
pub fn updateCompoundParentCenters(store: *GraphStore, scope: *const Collection) {
    for (idx of scope.ids.items) {
        if (idx >= store.elements.items.len || store.elements.items[idx].removed) continue;
        if (store.elements.items[idx].isParent()) {
            const bb = store.elementBoundingBox(idx);
            if (!bb.isEmpty()) {
                store.elements.items[idx].position = bb.center();
                store.elements.items[idx].width = bb.w;
                store.elements.items[idx].height = bb.h;
            }
        }
    }
}
