// Cytoscape DSATUR (Degree of Saturation) Graph Coloring & Coloring Verification Utilities
const std = @import("std");
import { ManagedVec } from "cap:col";

import { GraphStore, NO_ELEM } from "./element.cp";
import { Collection } from "./collection.cp";
import { ColoringResult } from "./algorithmsSubgraph.cp";

/// DSATUR graph coloring: always colors the uncolored vertex with highest saturation degree (number of distinct neighbor colors).
pub fn dsaturGraphColoring(allocator: std.mem.Allocator, store: *const GraphStore, scope: *const Collection): !ColoringResult {
    const n = store.elements.items.len;
    let colors = try unsafe { allocator.alloc(usize, n) };
    errdefer { unsafe { allocator.free(colors); } }
    @memset(colors, NO_ELEM);

    let nodes = ManagedVec<usize>.init(allocator);
    for (idx of scope.ids.items) {
        if (idx < n && !store.elements.items[idx].removed && store.elements.items[idx].isNode()) {
            try nodes.push(idx);
        }
    }

    const numNodes = nodes.items.len;
    if (numNodes == 0) return ColoringResult{ colors: colors, numColors: 0 };

    let used = try unsafe { allocator.alloc(bool, numNodes + 1) };
    defer { unsafe { allocator.free(used); } }

    let coloredCount: usize = 0;
    let maxColor: usize = 0;

    while (coloredCount < numNodes) {
        // Pick uncolored node with maximum saturation degree, tie-breaking by node degree
        let bestU: usize = NO_ELEM;
        let bestSat: usize = 0;
        let bestDeg: usize = 0;

        for (u of nodes.items) {
            if (colors[u] != NO_ELEM) continue;
            @memset(used, false);
            let sat: usize = 0;
            for (eIdx of store.elements.items[u].incidentEdges.items) {
                const edge = &store.elements.items[eIdx];
                if (edge.removed || !scope.contains(eIdx) || edge.isLoop()) continue;
                const v = if (edge.sourceIdx == u) edge.targetIdx else edge.sourceIdx;
                if (v != NO_ELEM && scope.contains(v) && colors[v] != NO_ELEM && colors[v] < used.len) {
                    if (!used[colors[v]]) {
                        used[colors[v]] = true;
                        sat += 1;
                    }
                }
            }
            const deg = store.nodeDegree(u, false);
            if (bestU == NO_ELEM || sat > bestSat || (sat == bestSat && deg > bestDeg)) {
                bestU = u;
                bestSat = sat;
                bestDeg = deg;
            }
        }

        if (bestU == NO_ELEM) break;

        // Assign smallest available color to bestU
        @memset(used, false);
        for (eIdx of store.elements.items[bestU].incidentEdges.items) {
            const edge = &store.elements.items[eIdx];
            if (edge.removed || !scope.contains(eIdx) || edge.isLoop()) continue;
            const v = if (edge.sourceIdx == bestU) edge.targetIdx else edge.sourceIdx;
            if (v != NO_ELEM && scope.contains(v) && colors[v] != NO_ELEM && colors[v] < used.len) {
                used[colors[v]] = true;
            }
        }

        let c: usize = 0;
        while (c < used.len && used[c]) c += 1;
        colors[bestU] = c;
        if (c + 1 > maxColor) maxColor = c + 1;
        coloredCount += 1;
    }

    return ColoringResult{ colors: colors, numColors: maxColor };
}

/// Verify that a coloring is proper (no two adjacent nodes in `scope` share the same color).
pub fn isProperColoring(store: *const GraphStore, scope: *const Collection, colors: []const usize): bool {
    for (idx of scope.ids.items) {
        if (idx >= store.elements.items.len || store.elements.items[idx].removed || !store.elements.items[idx].isEdge()) continue;
        const e = &store.elements.items[idx];
        if (e.isLoop() || e.sourceIdx == NO_ELEM || e.targetIdx == NO_ELEM) continue;
        if (!scope.contains(e.sourceIdx) || !scope.contains(e.targetIdx)) continue;
        if (e.sourceIdx >= colors.len || e.targetIdx >= colors.len) return false;
        if (colors[e.sourceIdx] == NO_ELEM || colors[e.targetIdx] == NO_ELEM) return false;
        if (colors[e.sourceIdx] == colors[e.targetIdx]) return false;
    }
    return true;
}

/// Extract each color class (independent set) as a separate `Collection`.
pub fn colorClasses(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    res: *const ColoringResult,
): !std.ArrayListUnmanaged(Collection) {
    let classes = std.ArrayListUnmanaged(Collection).empty;
    errdefer {
        let i: usize = 0;
        while (i < classes.items.len) {
            classes.items[i].deinit(allocator);
            i += 1;
        }
        classes.deinit(allocator);
    }

    let c: usize = 0;
    while (c < res.numColors) {
        try classes.append(allocator, Collection.empty());
        c += 1;
    }

    for (idx of scope.ids.items) {
        if (idx < store.elements.items.len && !store.elements.items[idx].removed && store.elements.items[idx].isNode()) {
            const col = res.colorOf(idx);
            if (col < classes.items.len) {
                * = try classes.items[col].addIndex(allocator, idx);
            }
        }
    }
    return classes;
}
