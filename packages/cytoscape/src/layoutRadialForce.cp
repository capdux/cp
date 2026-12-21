// Cytoscape Radial Tree Layout & Stress Majorization (Kamada-Kawai / SMACOF) Layout
const std = @import("std");
import { ManagedVec } from "cap:col";

import { GraphStore, NO_ELEM } from "./element.cp";
import { Collection } from "./collection.cp";
import { Point, PI, TWO_PI } from "./math.cp";
import { floydWarshall, FloydWarshallOptions } from "./algorithmsShortestPath.cp";
import { LayoutRunStats, LayoutBounds, collectLayoutNodes, applyPositions, updateCompoundParentCenters } from "./layoutBase.cp";
import { Rng } from "./util.cp";

// ---------------------------------------------------------------------------
// 1. Radial Tree Layout (proportional angular wedge allocation by subtree size)
// ---------------------------------------------------------------------------

pub struct RadialTreeOptions {
    pub bounds: LayoutBounds = LayoutBounds{ x1: 0.0, y1: 0.0, w: 800.0, h: 800.0 },
    pub ringSpacing: f64 = 90.0,
    pub rootId: []const u8 = "",
}

pub fn runRadialTreeLayout(
    allocator: std.mem.Allocator,
    store: *GraphStore,
    scope: *const Collection,
    opts: RadialTreeOptions,
): !LayoutRunStats {
    const total = store.elements.items.len;
    let nodes = try collectLayoutNodes(allocator, store, scope, true);
    defer nodes.deinit(allocator);
    const n = nodes.items.len;
    if (n == 0) return LayoutRunStats{};

    const rootIdx: usize = if (opts.rootId.len > 0)
        (store.getIndexById(opts.rootId) orelse nodes.items[0])
    else
        nodes.items[0];

    let visited = try unsafe { allocator.alloc(bool, total) };
    defer { unsafe { allocator.free(visited); } }
    @memset(visited, false);

    let depth = try unsafe { allocator.alloc(usize, total) };
    defer { unsafe { allocator.free(depth); } }
    @memset(depth, 0);

    let children = try unsafe { allocator.alloc(std.ArrayListUnmanaged(usize), total) };
    defer {
        let k: usize = 0;
        while (k < total) {
            children[k].deinit(allocator);
            k += 1;
        }
        unsafe { allocator.free(children); }
    }
    let k: usize = 0;
    while (k < total) {
        children[k] = std.ArrayListUnmanaged(usize).empty;
        k += 1;
    }

    // Build BFS spanning tree from rootIdx
    let queue = ManagedVec<usize>.init(allocator);
    visited[rootIdx] = true;
    try queue.push(rootIdx);

    let head: usize = 0;
    while (head < queue.items.len) {
        const u = queue.items[head];
        head += 1;
        for (eIdx of store.elements.items[u].incidentEdges.items) {
            const edge = &store.elements.items[eIdx];
            if (edge.removed || !scope.contains(eIdx) || edge.isLoop()) continue;
            const v = if (edge.sourceIdx == u) edge.targetIdx else edge.sourceIdx;
            if (v == NO_ELEM || !scope.contains(v) || store.elements.items[v].isParent() || visited[v]) continue;
            visited[v] = true;
            depth[v] = depth[u] + 1;
            try children[u].append(allocator, v);
            try queue.push(v);
        }
    }

    // Compute subtree leaf counts bottom-up
    let weight = try unsafe { allocator.alloc(f64, total) };
    defer { unsafe { allocator.free(weight); } }
    @memset(weight, 1.0);
    let qi = queue.items.len;
    while (qi > 0) {
        qi -= 1;
        const u = queue.items[qi];
        if (children[u].items.len > 0) {
            let sum: f64 = 0.0;
            for (c of children[u].items) sum += weight[c];
            weight[u] = sum;
        }
    }

    let posMap = try unsafe { allocator.alloc(Point, total) };
    defer { unsafe { allocator.free(posMap); } }
    const center = opts.bounds.center();
    @memset(posMap, center);

    // Assign radial wedge angles top-down
    let angleStart = try unsafe { allocator.alloc(f64, total) };
    defer { unsafe { allocator.free(angleStart); } }
    let angleSpan = try unsafe { allocator.alloc(f64, total) };
    defer { unsafe { allocator.free(angleSpan); } }
    @memset(angleStart, 0.0);
    @memset(angleSpan, TWO_PI);

    for (u of queue.items) {
        if (u == rootIdx) {
            posMap[u] = center;
        } else {
            const r = @as(f64, @floatFromInt(depth[u])) * opts.ringSpacing;
            const midAngle = angleStart[u] + angleSpan[u] * 0.5;
            posMap[u] = Point{
                x: center.x + r * @cos(midAngle),
                y: center.y + r * @sin(midAngle),
            };
        }
        let cursor = angleStart[u];
        const totalW = @max(weight[u], 1.0);
        for (c of children[u].items) {
            const share = angleSpan[u] * (weight[c] / totalW);
            angleStart[c] = cursor;
            angleSpan[c] = share;
            cursor += share;
        }
    }

    let outPos = try unsafe { allocator.alloc(Point, n) };
    defer { unsafe { allocator.free(outPos); } }
    let i: usize = 0;
    while (i < n) {
        outPos[i] = posMap[nodes.items[i]];
        i += 1;
    }

    const stats = applyPositions(store, nodes.items, outPos);
    updateCompoundParentCenters(store, scope);
    return stats;
}

// ---------------------------------------------------------------------------
// 2. Stress Majorization (SMACOF / Kamada-Kawai Shortest-Path Distance Embedding)
// ---------------------------------------------------------------------------

pub struct StressMajorizationOptions {
    pub bounds: LayoutBounds = LayoutBounds{ x1: 0.0, y1: 0.0, w: 800.0, h: 600.0 },
    pub idealEdgeLength: f64 = 80.0,
    pub iterations: usize = 100,
    pub epsilon: f64 = 1e-4,
    pub seed: u64 = 7,
}

pub fn runStressMajorizationLayout(
    allocator: std.mem.Allocator,
    store: *GraphStore,
    scope: *const Collection,
    opts: StressMajorizationOptions,
): !LayoutRunStats {
    let fw = try floydWarshall(allocator, store, scope, FloydWarshallOptions{ directed: false });
    defer fw.deinit(allocator);

    const n = fw.numNodes;
    if (n == 0) return LayoutRunStats{};

    let positions = try unsafe { allocator.alloc(Point, n) };
    defer { unsafe { allocator.free(positions); } }
    let nextPos = try unsafe { allocator.alloc(Point, n) };
    defer { unsafe { allocator.free(nextPos); } }

    let rng = Rng.init(opts.seed);
    const center = opts.bounds.center();
    let i: usize = 0;
    while (i < n) {
        positions[i] = Point{
            x: center.x + rng.nextRangeF64(-150.0, 150.0),
            y: center.y + rng.nextRangeF64(-150.0, 150.0),
        };
        i += 1;
    }

    const maxFinite = @max(fw.diameter(), 1.0);
    let iter: usize = 0;
    while (iter < opts.iterations) {
        let maxDelta: f64 = 0.0;
        i = 0;
        while (i < n) {
            let sumW: f64 = 0.0;
            let accX: f64 = 0.0;
            let accY: f64 = 0.0;
            let j: usize = 0;
            while (j < n) {
                if (i != j) {
                    const rawD = fw.distMatrix[i * n + j];
                    const dij = (if (std.math.isInf(rawD)) maxFinite + 1.0 else rawD) * opts.idealEdgeLength;
                    const wij = 1.0 / @max(dij * dij, 1.0);
                    const dx = positions[i].x - positions[j].x;
                    const dy = positions[i].y - positions[j].y;
                    const curD = @sqrt(dx * dx + dy * dy);
                    if (curD > 1e-6) {
                        accX += wij * (positions[j].x + dij * (dx / curD));
                        accY += wij * (positions[j].y + dij * (dy / curD));
                    } else {
                        accX += wij * positions[j].x;
                        accY += wij * positions[j].y;
                    }
                    sumW += wij;
                }
                j += 1;
            }
            if (sumW > 1e-12) {
                nextPos[i] = Point{ x: accX / sumW, y: accY / sumW };
            } else {
                nextPos[i] = positions[i];
            }
            const dMove = positions[i].distTo(nextPos[i]);
            if (dMove > maxDelta) maxDelta = dMove;
            i += 1;
        }
        @memcpy(positions, nextPos);
        iter += 1;
        if (maxDelta < opts.epsilon) break;
    }

    let stats = applyPositions(store, fw.nodeIndices, positions);
    stats.iterations = iter;
    updateCompoundParentCenters(store, scope);
    return stats;
}
