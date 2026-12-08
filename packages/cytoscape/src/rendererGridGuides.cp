// Cytoscape Grid Snapping, Smart Alignment Guides, Node Alignment/Distribution, and Minimap Projection
const std = @import("std");
import { GraphStore, NO_ELEM } from "./element.cp";
import { Collection } from "./collection.cp";
import { Point, BoundingBox } from "./math.cp";
import { IndexedKey, sortIndexedKeysAsc, absF64 } from "./util.cp";

pub enum AlignMode {
    Left,
    CenterX,
    Right,
    Top,
    CenterY,
    Bottom,
}

/// Snap a point to the nearest grid intersection `(gridSpacing, gridSpacing)`.
pub fn snapPointToGrid(p: Point, gridSpacing: f64): Point {
    if (gridSpacing <= 1e-6) return p;
    return Point{
        x: @round(p.x / gridSpacing) * gridSpacing,
        y: @round(p.y / gridSpacing) * gridSpacing,
    };
}

/// Snap all unlocked nodes in `col` to a uniform grid.
pub fn snapCollectionToGrid(store: *GraphStore, col: *const Collection, gridSpacing: f64) {
    if (gridSpacing <= 1e-6) return;
    for (idx of col.ids.items) {
        if (idx < store.elements.items.len && !store.elements.items[idx].removed &&
            store.elements.items[idx].isNode() && !store.elements.items[idx].locked) {
            store.elements.items[idx].position = snapPointToGrid(store.elements.items[idx].position, gridSpacing);
        }
    }
}

/// Align all unlocked nodes in `col` along a shared horizontal or vertical axis.
pub fn alignNodes(store: *GraphStore, col: *const Collection, mode: AlignMode) {
    let bb = BoundingBox.empty();
    for (idx of col.ids.items) {
        if (idx < store.elements.items.len && !store.elements.items[idx].removed && store.elements.items[idx].isNode()) {
            const p = store.elements.items[idx].position;
            bb.includePoint(p.x, p.y);
        }
    }
    if (bb.isEmpty()) return;
    const c = bb.center();

    for (idx of col.ids.items) {
        if (idx >= store.elements.items.len || store.elements.items[idx].removed) continue;
        if (!store.elements.items[idx].isNode() || store.elements.items[idx].locked) continue;
        switch (mode) {
            AlignMode.Left => store.elements.items[idx].position.x = bb.x1,
            AlignMode.CenterX => store.elements.items[idx].position.x = c.x,
            AlignMode.Right => store.elements.items[idx].position.x = bb.x2,
            AlignMode.Top => store.elements.items[idx].position.y = bb.y1,
            AlignMode.CenterY => store.elements.items[idx].position.y = c.y,
            AlignMode.Bottom => store.elements.items[idx].position.y = bb.y2,
        }
    }
}

/// Evenly distribute unlocked nodes in `col` horizontally or vertically between their extreme positions.
pub fn distributeNodes(allocator: std.mem.Allocator, store: *GraphStore, col: *const Collection, horizontal: bool): !void {
    let items = std.ArrayListUnmanaged(IndexedKey).empty;
    defer items.deinit(allocator);

    for (idx of col.ids.items) {
        if (idx < store.elements.items.len && !store.elements.items[idx].removed &&
            store.elements.items[idx].isNode() && !store.elements.items[idx].locked) {
            const coord = if (horizontal) store.elements.items[idx].position.x else store.elements.items[idx].position.y;
            try items.append(allocator, IndexedKey{ index: idx, key: coord });
        }
    }
    if (items.items.len <= 2) return;
    sortIndexedKeysAsc(items.items);

    const firstCoord = items.items[0].key;
    const lastCoord = items.items[items.items.len - 1].key;
    const step = (lastCoord - firstCoord) / @as(f64, @floatFromInt(items.items.len - 1));

    let i: usize = 1;
    while (i + 1 < items.items.len) {
        const target = firstCoord + @as(f64, @floatFromInt(i)) * step;
        if (horizontal) {
            store.elements.items[items.items[i].index].position.x = target;
        } else {
            store.elements.items[items.items[i].index].position.y = target;
        }
        i += 1;
    }
}

/// Smart magnetic alignment guide result while dragging a node.
pub struct SnapGuideResult {
    pub snappedPos: Point,
    pub snappedX: bool = false,
    pub snappedY: bool = false,
    pub guideX: f64 = 0.0,
    pub guideY: f64 = 0.0,
}

pub fn computeSmartGuides(
    store: *const GraphStore,
    movingNodeIdx: usize,
    proposedPos: Point,
    threshold: f64,
): SnapGuideResult {
    let res = SnapGuideResult{ snappedPos: proposedPos };
    let bestDx = threshold;
    let bestDy = threshold;

    let i: usize = 0;
    while (i < store.elements.items.len) {
        if (i != movingNodeIdx && !store.elements.items[i].removed && store.elements.items[i].isNode()) {
            const p = store.elements.items[i].position;
            const dx = absF64(proposedPos.x - p.x);
            if (dx <= bestDx) {
                bestDx = dx;
                res.snappedX = true;
                res.guideX = p.x;
                res.snappedPos.x = p.x;
            }
            const dy = absF64(proposedPos.y - p.y);
            if (dy <= bestDy) {
                bestDy = dy;
                res.snappedY = true;
                res.guideY = p.y;
                res.snappedPos.y = p.y;
            }
        }
        i += 1;
    }
    return res;
}

/// Minimap / Navigator projection converting model bounding box & active viewport rect into thumbnail pixels.
pub struct MinimapProjection {
    pub thumbWidth: f64,
    pub thumbHeight: f64,
    pub graphBounds: BoundingBox,
    pub scale: f64,
    pub offsetX: f64,
    pub offsetY: f64,

    pub static fn init(graphBounds: BoundingBox, thumbW: f64, thumbH: f64, pad: f64): MinimapProjection {
        const availW = @max(thumbW - 2.0 * pad, 1.0);
        const availH = @max(thumbH - 2.0 * pad, 1.0);
        const sx = if (!graphBounds.isEmpty() && graphBounds.w > 1e-6) availW / graphBounds.w else 1.0;
        const sy = if (!graphBounds.isEmpty() && graphBounds.h > 1e-6) availH / graphBounds.h else 1.0;
        const sc = @min(sx, sy);
        const c = graphBounds.center();
        return MinimapProjection{
            thumbWidth: thumbW,
            thumbHeight: thumbH,
            graphBounds: graphBounds,
            scale: sc,
            offsetX: thumbW * 0.5 - c.x * sc,
            offsetY: thumbH * 0.5 - c.y * sc,
        };
    }

    pub fn modelToThumb(p: Point): Point {
        return Point{
            x: p.x * _.scale + _.offsetX,
            y: p.y * _.scale + _.offsetY,
        };
    }

    pub fn viewportExtentToThumbRect(extent: BoundingBox): BoundingBox {
        const p1 = _.modelToThumb(Point{ x: extent.x1, y: extent.y1 });
        const p2 = _.modelToThumb(Point{ x: extent.x2, y: extent.y2 });
        return BoundingBox.fromCoords(p1.x, p1.y, p2.x, p2.y);
    }
}
