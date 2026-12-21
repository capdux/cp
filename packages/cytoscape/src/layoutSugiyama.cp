// Cytoscape Sugiyama Layered Hierarchical DAG Layout:
// Longest-Path Layer Assignment, Barycenter Crossing Minimization, and Coordinate Assignment
const std = @import("std");
import { ManagedVec } from "cap:col";

import { GraphStore, NO_ELEM } from "./element.cp";
import { Collection } from "./collection.cp";
import { Point } from "./math.cp";
import { LayoutRunStats, LayoutBounds, collectLayoutNodes, applyPositions, updateCompoundParentCenters } from "./layoutBase.cp";
import { IndexedKey, sortIndexedKeysAsc } from "./util.cp";

pub enum RankDirection {
    TopBottom,
    BottomTop,
    LeftRight,
    RightLeft,
}

pub struct SugiyamaLayoutOptions {
    pub bounds: LayoutBounds = LayoutBounds{ x1: 0.0, y1: 0.0, w: 900.0, h: 600.0 },
    pub rankDir: RankDirection = RankDirection.TopBottom,
    pub nodeSep: f64 = 60.0,
    pub rankSep: f64 = 90.0,
    pub crossingSweeps: usize = 6,
    pub padding: f64 = 30.0,
}

/// Run a full Sugiyama layered DAG layout with barycenter crossing minimization.
pub fn runSugiyamaLayout(
    allocator: std.mem.Allocator,
    store: *GraphStore,
    scope: *const Collection,
    opts: SugiyamaLayoutOptions,
): !LayoutRunStats {
    const total = store.elements.items.len;
    let nodes = try collectLayoutNodes(allocator, store, scope, true);
    defer nodes.deinit(allocator);
    const n = nodes.items.len;
    if (n == 0) return LayoutRunStats{};

    // Step 1: Longest-path layering (handles cycles safely via iteration cap)
    let layer = try unsafe { allocator.alloc(usize, total) };
    defer { unsafe { allocator.free(layer); } }
    @memset(layer, 0);

    let pass: usize = 0;
    while (pass < n) {
        let changed = false;
        for (idx of scope.ids.items) {
            if (idx >= total || store.elements.items[idx].removed || !store.elements.items[idx].isEdge()) continue;
            const e = &store.elements.items[idx];
            if (e.isLoop() || e.sourceIdx == NO_ELEM || e.targetIdx == NO_ELEM) continue;
            if (!scope.contains(e.sourceIdx) || !scope.contains(e.targetIdx)) continue;
            if (store.elements.items[e.sourceIdx].isParent() || store.elements.items[e.targetIdx].isParent()) continue;
            if (layer[e.targetIdx] < layer[e.sourceIdx] + 1 && layer[e.sourceIdx] + 1 < n) {
                layer[e.targetIdx] = layer[e.sourceIdx] + 1;
                changed = true;
            }
        }
        if (!changed) break;
        pass += 1;
    }

    let maxLayer: usize = 0;
    for (u of nodes.items) {
        if (layer[u] > maxLayer) maxLayer = layer[u];
    }
    const numLayers = maxLayer + 1;

    // Step 2: Bucket nodes into layers
    let buckets = try unsafe { allocator.alloc(std.ArrayListUnmanaged(usize), numLayers) };
    defer {
        let li: usize = 0;
        while (li < numLayers) {
            buckets[li].deinit(allocator);
            li += 1;
        }
        unsafe { allocator.free(buckets); }
    }
    let li: usize = 0;
    while (li < numLayers) {
        buckets[li] = std.ArrayListUnmanaged(usize).empty;
        li += 1;
    }
    for (u of nodes.items) {
        try buckets[layer[u]].append(allocator, u);
    }

    // Track horizontal order index within each layer
    let orderInLayer = try unsafe { allocator.alloc(f64, total) };
    defer { unsafe { allocator.free(orderInLayer); } }
    @memset(orderInLayer, 0.0);

    // Step 3: Barycenter crossing minimization (alternating top-down and bottom-up sweeps)
    let sweep: usize = 0;
    while (sweep < opts.crossingSweeps) {
        // Refresh order indices
        li = 0;
        while (li < numLayers) {
            let pos: usize = 0;
            while (pos < buckets[li].items.len) {
                orderInLayer[buckets[li].items[pos]] = @as(f64, @floatFromInt(pos));
                pos += 1;
            }
            li += 1;
        }

        // Top-down pass
        let d: usize = 1;
        while (d < numLayers) {
            try reorderLayerByBarycenter(allocator, store, scope, &buckets[d], orderInLayer, true);
            d += 1;
        }
        // Bottom-up pass
        if (numLayers >= 2) {
            d = numLayers - 1;
            while (d > 0) {
                d -= 1;
                try reorderLayerByBarycenter(allocator, store, scope, &buckets[d], orderInLayer, false);
            }
        }
        sweep += 1;
    }

    // Step 4: Coordinate assignment
    let outIds = ManagedVec<usize>.init(allocator);
    let outPos = ManagedVec<Point>.init(allocator);

    const center = opts.bounds.center();
    const totalDepthSpan = @as(f64, @floatFromInt(maxLayer)) * opts.rankSep;

    li = 0;
    while (li < numLayers) {
        const lv = buckets[li].items;
        const rowSpan = if (lv.len > 1) @as(f64, @floatFromInt(lv.len - 1)) * opts.nodeSep else 0.0;
        let j: usize = 0;
        while (j < lv.len) {
            const along = -rowSpan * 0.5 + @as(f64, @floatFromInt(j)) * opts.nodeSep;
            const depthCoord = -totalDepthSpan * 0.5 + @as(f64, @floatFromInt(li)) * opts.rankSep;
            let pt = Point.zero();
            switch (opts.rankDir) {
                RankDirection.TopBottom => pt = Point{ x: center.x + along, y: center.y + depthCoord },
                RankDirection.BottomTop => pt = Point{ x: center.x + along, y: center.y - depthCoord },
                RankDirection.LeftRight => pt = Point{ x: center.x + depthCoord, y: center.y + along },
                RankDirection.RightLeft => pt = Point{ x: center.x - depthCoord, y: center.y + along },
            }
            try outIds.push(lv[j]);
            try outPos.push(pt);
            j += 1;
        }
        li += 1;
    }

    let stats = applyPositions(store, outIds.items, outPos.items);
    stats.iterations = opts.crossingSweeps;
    updateCompoundParentCenters(store, scope);
    return stats;
}

fn reorderLayerByBarycenter(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    layerNodes: *std.ArrayListUnmanaged(usize),
    orderInLayer: []const f64,
    useIncoming: bool,
): !void {
    const k = layerNodes.items.len;
    if (k <= 1) return;

    let keys = try unsafe { allocator.alloc(IndexedKey, k) };
    defer { unsafe { allocator.free(keys); } }

    let i: usize = 0;
    while (i < k) {
        const u = layerNodes.items[i];
        let sum: f64 = 0.0;
        let count: f64 = 0.0;
        for (eIdx of store.elements.items[u].incidentEdges.items) {
            const edge = &store.elements.items[eIdx];
            if (edge.removed || !scope.contains(eIdx) || edge.isLoop()) continue;
            if (useIncoming && edge.targetIdx == u && edge.sourceIdx != NO_ELEM) {
                sum += orderInLayer[edge.sourceIdx];
                count += 1.0;
            } else if (!useIncoming && edge.sourceIdx == u && edge.targetIdx != NO_ELEM) {
                sum += orderInLayer[edge.targetIdx];
                count += 1.0;
            }
        }
        const bary = if (count > 0.0) sum / count else @as(f64, @floatFromInt(i));
        keys[i] = IndexedKey{ index: u, key: bary };
        i += 1;
    }

    sortIndexedKeysAsc(keys);
    i = 0;
    while (i < k) {
        layerNodes.items[i] = keys[i].index;
        i += 1;
    }
}
