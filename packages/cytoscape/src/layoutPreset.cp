// Cytoscape Preset Layout: places nodes at explicit user-supplied coordinates
// Ported from cytoscape/src/extensions/layout/preset.mjs
const std = @import("std");
import { ManagedVec } from "cap:col";

import { GraphStore } from "./element.cp";
import { Collection } from "./collection.cp";
import { Point } from "./math.cp";
import { LayoutRunStats, LayoutBounds, fitPositionsToBounds, applyPositions, updateCompoundParentCenters } from "./layoutBase.cp";

pub struct PresetPositionEntry {
    pub id: []const u8,
    pub position: Point,
}

pub struct PresetLayoutOptions {
    pub positions: []const PresetPositionEntry = &.{},
    pub fit: bool = false,
    pub padding: f64 = 30.0,
    pub bounds: LayoutBounds = LayoutBounds{},
}

pub fn runPresetLayout(
    allocator: std.mem.Allocator,
    store: *GraphStore,
    scope: *const Collection,
    opts: PresetLayoutOptions,
): !LayoutRunStats {
    let nodeIds = ManagedVec<usize>.init(allocator);
    let posList = ManagedVec<Point>.init(allocator);

    for (entry of opts.positions) {
        if (idx := store.getIndexById(entry.id)) {
            if (scope.contains(idx) && store.elements.items[idx].isNode()) {
                try nodeIds.push(idx);
                try posList.push(entry.position);
            }
        }
    }

    if (opts.fit && posList.items.len > 0) {
        fitPositionsToBounds(posList.items, opts.bounds, opts.padding);
    }

    const stats = applyPositions(store, nodeIds.items, posList.items);
    updateCompoundParentCenters(store, scope);
    return stats;
}
