// Cytoscape Collection Dimensions, Positions, Rendered Positions, and Bounding Boxes
// Ported from cytoscape/src/collection/dimensions/{bounds.mjs, position.mjs, width-height.mjs, edge-points.mjs}
const std = @import("std");
import { GraphStore, NO_ELEM } from "./element.cp";
import { Collection } from "./collection.cp";
import { Point, BoundingBox, modelToRenderedPosition, renderedToModelPosition } from "./math.cp";

pub struct BoundingBoxOptions {
    pub includeNodes: bool = true,
    pub includeEdges: bool = true,
    pub includeLabels: bool = false,
    pub includeMainLabels: bool = false,
    pub includeOverlays: bool = false,
}

/// Compute aggregate model-space bounding box of all elements in `col`.
pub fn collectionBoundingBox(store: *const GraphStore, col: *const Collection, opts: BoundingBoxOptions): BoundingBox {
    let bb = BoundingBox.empty();
    for (idx of col.ids.items) {
        if (idx >= store.elements.items.len || store.elements.items[idx].removed) continue;
        const elem = &store.elements.items[idx];
        if (elem.isNode() && !opts.includeNodes) continue;
        if (elem.isEdge() && !opts.includeEdges) continue;
        bb.includeBox(store.elementBoundingBox(idx));
    }
    return bb;
}

/// Compute aggregate rendered-space bounding box of `col` given viewport `zoom` and `pan`.
pub fn collectionRenderedBoundingBox(
    store: *const GraphStore,
    col: *const Collection,
    zoom: f64,
    pan: Point,
    opts: BoundingBoxOptions,
): BoundingBox {
    const mbb = collectionBoundingBox(store, col, opts);
    if (mbb.isEmpty()) return BoundingBox.empty();
    const p1 = modelToRenderedPosition(Point{ x: mbb.x1, y: mbb.y1 }, zoom, pan);
    const p2 = modelToRenderedPosition(Point{ x: mbb.x2, y: mbb.y2 }, zoom, pan);
    return BoundingBox.fromCoords(p1.x, p1.y, p2.x, p2.y);
}

/// Shift all unlocked nodes in `col` by `(dx, dy)` in model coordinates.
pub fn shiftCollection(store: *GraphStore, col: *const Collection, dx: f64, dy: f64) {
    for (idx of col.ids.items) {
        if (idx >= store.elements.items.len || store.elements.items[idx].removed) continue;
        if (!store.elements.items[idx].isNode() || store.elements.items[idx].locked) continue;
        store.elements.items[idx].position.x += dx;
        store.elements.items[idx].position.y += dy;
    }
}

/// Set model position of a single node (if not locked), recursively shifting descendants if compound.
pub fn setNodePosition(store: *GraphStore, nodeIdx: usize, newPos: Point) {
    if (nodeIdx >= store.elements.items.len || store.elements.items[nodeIdx].removed) return;
    if (!store.elements.items[nodeIdx].isNode() || store.elements.items[nodeIdx].locked) return;
    const dx = newPos.x - store.elements.items[nodeIdx].position.x;
    const dy = newPos.y - store.elements.items[nodeIdx].position.y;
    store.elements.items[nodeIdx].position = newPos;
    shiftDescendantsRecursive(store, nodeIdx, dx, dy);
}

fn shiftDescendantsRecursive(store: *GraphStore, parentIdx: usize, dx: f64, dy: f64) {
    const childCount = store.elements.items[parentIdx].children.items.len;
    let i: usize = 0;
    while (i < childCount) {
        const cIdx = store.elements.items[parentIdx].children.items[i];
        if (!store.elements.items[cIdx].removed && !store.elements.items[cIdx].locked) {
            store.elements.items[cIdx].position.x += dx;
            store.elements.items[cIdx].position.y += dy;
            shiftDescendantsRecursive(store, cIdx, dx, dy);
        }
        i += 1;
    }
}

/// Get rendered position of a node given viewport `zoom` and `pan`.
pub fn nodeRenderedPosition(store: *const GraphStore, nodeIdx: usize, zoom: f64, pan: Point): Point {
    if (nodeIdx >= store.elements.items.len) return Point.zero();
    return modelToRenderedPosition(store.elements.items[nodeIdx].position, zoom, pan);
}

/// Set node position from rendered coordinates.
pub fn setNodeRenderedPosition(store: *GraphStore, nodeIdx: usize, rendered: Point, zoom: f64, pan: Point) {
    const model = renderedToModelPosition(rendered, zoom, pan);
    setNodePosition(store, nodeIdx, model);
}

/// Outer width of a node (width + border-width).
pub fn nodeOuterWidth(store: *const GraphStore, nodeIdx: usize): f64 {
    if (nodeIdx >= store.elements.items.len) return 0.0;
    const elem = &store.elements.items[nodeIdx];
    return elem.width + elem.style.borderWidth;
}

/// Outer height of a node (height + border-width).
pub fn nodeOuterHeight(store: *const GraphStore, nodeIdx: usize): f64 {
    if (nodeIdx >= store.elements.items.len) return 0.0;
    const elem = &store.elements.items[nodeIdx];
    return elem.height + elem.style.borderWidth;
}

/// Edge midpoint in model coordinates.
pub fn edgeMidpoint(store: *const GraphStore, edgeIdx: usize): Point {
    if (edgeIdx >= store.elements.items.len) return Point.zero();
    const edge = &store.elements.items[edgeIdx];
    if (!edge.isEdge() || edge.sourceIdx == NO_ELEM || edge.targetIdx == NO_ELEM) return Point.zero();
    const sp = store.elements.items[edge.sourceIdx].position;
    const tp = store.elements.items[edge.targetIdx].position;
    return Point{ x: (sp.x + tp.x) * 0.5, y: (sp.y + tp.y) * 0.5 };
}

/// Layout dimensions of a node (`{ w, h }`).
pub struct LayoutDim {
    pub w: f64,
    pub h: f64,
}

pub fn nodeLayoutDimensions(store: *const GraphStore, nodeIdx: usize, includeLabels: bool): LayoutDim {
    if (nodeIdx >= store.elements.items.len) return LayoutDim{ w: 0.0, h: 0.0 };
    const elem = &store.elements.items[nodeIdx];
    let w = elem.width + elem.style.borderWidth;
    let h = elem.height + elem.style.borderWidth;
    if (includeLabels && elem.style.label.len > 0) {
        const labelW = @as(f64, @floatFromInt(elem.style.label.len)) * elem.style.fontSize * 0.6;
        const labelH = elem.style.fontSize * 1.2;
        if (labelW > w) w = labelW;
        h += labelH;
    }
    return LayoutDim{ w: w, h: h };
}
