// Cytoscape Label Collision Avoidance (8-Position Greedy Placement) & Viewport Frustum Culling
const std = @import("std");
import { GraphStore } from "./element.cp";
import { Collection } from "./collection.cp";
import { Point, BoundingBox } from "./math.cp";
import { measureTextWidth } from "./rendererLabelLayout.cp";
import { IndexedKey, sortIndexedKeysDesc } from "./util.cp";

pub enum LabelAnchorSlot {
    Top,
    Bottom,
    Right,
    Left,
    TopRight,
    TopLeft,
    BottomRight,
    BottomLeft,
}

pub struct PlacedLabel {
    pub nodeIdx: usize,
    pub slot: LabelAnchorSlot,
    pub box: BoundingBox,
    pub hidden: bool = false,
}

fn candidateLabelBox(nodePos: Point, nodeW: f64, nodeH: f64, labelW: f64, labelH: f64, margin: f64, slot: LabelAnchorSlot): BoundingBox {
    const hw = nodeW * 0.5;
    const hh = nodeH * 0.5;
    switch (slot) {
        LabelAnchorSlot.Top => return BoundingBox.fromXYWH(nodePos.x - labelW * 0.5, nodePos.y - hh - margin - labelH, labelW, labelH),
        LabelAnchorSlot.Bottom => return BoundingBox.fromXYWH(nodePos.x - labelW * 0.5, nodePos.y + hh + margin, labelW, labelH),
        LabelAnchorSlot.Right => return BoundingBox.fromXYWH(nodePos.x + hw + margin, nodePos.y - labelH * 0.5, labelW, labelH),
        LabelAnchorSlot.Left => return BoundingBox.fromXYWH(nodePos.x - hw - margin - labelW, nodePos.y - labelH * 0.5, labelW, labelH),
        LabelAnchorSlot.TopRight => return BoundingBox.fromXYWH(nodePos.x + hw + margin, nodePos.y - hh - labelH, labelW, labelH),
        LabelAnchorSlot.TopLeft => return BoundingBox.fromXYWH(nodePos.x - hw - margin - labelW, nodePos.y - hh - labelH, labelW, labelH),
        LabelAnchorSlot.BottomRight => return BoundingBox.fromXYWH(nodePos.x + hw + margin, nodePos.y + hh, labelW, labelH),
        LabelAnchorSlot.BottomLeft => return BoundingBox.fromXYWH(nodePos.x - hw - margin - labelW, nodePos.y + hh, labelW, labelH),
    }
}

/// Greedy 8-position label placement prioritizing high-degree nodes and hiding unplaceable overlapping labels if `hideOnConflict` is true.
pub fn placeLabelsWithoutOverlap(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    margin: f64,
    hideOnConflict: bool,
): !std.ArrayListUnmanaged(PlacedLabel) {
    let placed = std.ArrayListUnmanaged(PlacedLabel).empty;
    errdefer placed.deinit(allocator);

    let ordered = std.ArrayListUnmanaged(IndexedKey).empty;
    defer ordered.deinit(allocator);
    for (idx of scope.ids.items) {
        if (idx < store.elements.items.len && !store.elements.items[idx].removed &&
            store.elements.items[idx].isNode() && store.elements.items[idx].style.label.len > 0) {
            try ordered.append(allocator, IndexedKey{
                index: idx,
                key: @as(f64, @floatFromInt(store.nodeDegree(idx, false))),
            });
        }
    }
    sortIndexedKeysDesc(ordered.items);

    const slots: [8]LabelAnchorSlot = .{
        LabelAnchorSlot.Top,
        LabelAnchorSlot.Bottom,
        LabelAnchorSlot.Right,
        LabelAnchorSlot.Left,
        LabelAnchorSlot.TopRight,
        LabelAnchorSlot.TopLeft,
        LabelAnchorSlot.BottomRight,
        LabelAnchorSlot.BottomLeft,
    };

    for (item of ordered.items) {
        const idx = item.index;
        const elem = &store.elements.items[idx];
        const lw = measureTextWidth(elem.style.label, elem.style.fontSize);
        const lh = elem.style.fontSize * 1.2;

        let chosenSlot = LabelAnchorSlot.Top;
        let chosenBox = candidateLabelBox(elem.position, elem.width, elem.height, lw, lh, margin, LabelAnchorSlot.Top);
        let foundClean = false;

        for (sl of slots) {
            const cand = candidateLabelBox(elem.position, elem.width, elem.height, lw, lh, margin, sl);
            let conflict = false;
            for (ex of placed.items) {
                if (!ex.hidden && ex.box.intersects(cand)) {
                    conflict = true;
                    break;
                }
            }
            if (!conflict) {
                chosenSlot = sl;
                chosenBox = cand;
                foundClean = true;
                break;
            }
        }

        try placed.append(allocator, PlacedLabel{
            nodeIdx: idx,
            slot: chosenSlot,
            box: chosenBox,
            hidden: !foundClean && hideOnConflict,
        });
    }
    return placed;
}

/// Cull active elements outside `viewportExtent` (expanded by `marginModel`) and return visible IDs prioritized for rendering.
pub fn frustumCullElements(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    viewportExtent: BoundingBox,
    marginModel: f64,
): !Collection {
    let visible = Collection.empty();
    errdefer visible.deinit(allocator);
    if (viewportExtent.isEmpty()) return visible;

    let padded = BoundingBox.fromCoords(viewportExtent.x1, viewportExtent.y1, viewportExtent.x2, viewportExtent.y2);
    if (marginModel > 0.0) padded.expand(marginModel);

    let i: usize = 0;
    while (i < store.elements.items.len) {
        if (!store.elements.items[i].removed && store.elements.items[i].isVisible()) {
            const bb = store.elementBoundingBox(i);
            if (!bb.isEmpty() && bb.intersects(padded)) {
                * = try visible.addIndex(allocator, i);
            }
        }
        i += 1;
    }
    return visible;
}
