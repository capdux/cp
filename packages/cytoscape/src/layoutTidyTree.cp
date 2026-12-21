// Cytoscape Reingold-Tilford Tidy Tree Layout (aesthetic symmetric tree placement with forest support)
const std = @import("std");
import { GraphStore, NO_ELEM } from "./element.cp";
import { Collection } from "./collection.cp";
import { Point } from "./math.cp";
import { LayoutRunStats, LayoutBounds, collectLayoutNodes, applyPositions, updateCompoundParentCenters } from "./layoutBase.cp";

pub enum TreeOrientation {
    TopDown,
    BottomUp,
    LeftRight,
    RightLeft,
}

pub struct TidyTreeOptions {
    pub bounds: LayoutBounds = LayoutBounds{ x1: 0.0, y1: 0.0, w: 900.0, h: 600.0 },
    pub orientation: TreeOrientation = TreeOrientation.TopDown,
    pub siblingSpacing: f64 = 55.0,
    pub subtreeSpacing: f64 = 75.0,
    pub levelHeight: f64 = 90.0,
    pub rootId: []const u8 = "",
}

struct TreeNodeInfo {
    elemIdx: usize = NO_ELEM,
    depth: usize = 0,
    prelimX: f64 = 0.0,
    finalX: f64 = 0.0,
    children: std.ArrayListUnmanaged(usize) = std.ArrayListUnmanaged(usize).empty,

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.children.deinit(allocator);
    }
}

fn assignLeafOrder(
    treeNodes: *std.ArrayListUnmanaged(TreeNodeInfo),
    idx: usize,
    nextLeafX: *f64,
    siblingSpacing: f64,
) {
    const childSlice = treeNodes.items[idx].children.items;
    if (childSlice.len == 0) {
        treeNodes.items[idx].prelimX = nextLeafX.*;
        nextLeafX.* += siblingSpacing;
        return;
    }
    for (c of childSlice) {
        assignLeafOrder(treeNodes, c, nextLeafX, siblingSpacing);
    }
    const firstX = treeNodes.items[childSlice[0]].prelimX;
    const lastX = treeNodes.items[childSlice[childSlice.len - 1]].prelimX;
    treeNodes.items[idx].prelimX = 0.5 * (firstX + lastX);
}

pub fn runTidyTreeLayout(
    allocator: std.mem.Allocator,
    store: *GraphStore,
    scope: *const Collection,
    opts: TidyTreeOptions,
): !LayoutRunStats {
    const total = store.elements.items.len;
    let nodes = try collectLayoutNodes(allocator, store, scope, true);
    defer nodes.deinit(allocator);
    const n = nodes.items.len;
    if (n == 0) return LayoutRunStats{};

    let visited = try unsafe { allocator.alloc(bool, total) };
    defer { unsafe { allocator.free(visited); } }
    @memset(visited, false);

    let elemToTree = try unsafe { allocator.alloc(usize, total) };
    defer { unsafe { allocator.free(elemToTree); } }
    @memset(elemToTree, NO_ELEM);

    let treeNodes = std.ArrayListUnmanaged(TreeNodeInfo).empty;
    defer {
        let i: usize = 0;
        while (i < treeNodes.items.len) {
            treeNodes.items[i].deinit(allocator);
            i += 1;
        }
        treeNodes.deinit(allocator);
    }

    let rootsList = std.ArrayListUnmanaged(usize).empty;
    defer rootsList.deinit(allocator);

    // Preferred root first
    if (opts.rootId.len > 0) {
        if (rIdx := store.getIndexById(opts.rootId)) {
            if (scope.contains(rIdx) && store.elements.items[rIdx].isNode() && !store.elements.items[rIdx].isParent()) {
                try buildTreeComponent(allocator, store, scope, rIdx, visited, elemToTree, &treeNodes, &rootsList);
            }
        }
    }

    // Remaining roots (indegree == 0 first, then any unvisited)
    for (u of nodes.items) {
        if (!visited[u] && store.nodeIndegree(u, false) == 0) {
            try buildTreeComponent(allocator, store, scope, u, visited, elemToTree, &treeNodes, &rootsList);
        }
    }
    for (u of nodes.items) {
        if (!visited[u]) {
            try buildTreeComponent(allocator, store, scope, u, visited, elemToTree, &treeNodes, &rootsList);
        }
    }

    // Assign preliminary X across all forest components
    let nextLeafX: f64 = 0.0;
    for (rTreeIdx of rootsList.items) {
        assignLeafOrder(&treeNodes, rTreeIdx, &nextLeafX, opts.siblingSpacing);
        nextLeafX += opts.subtreeSpacing;
    }

    // Center tree coordinates inside bounds
    let minX: f64 = std.math.inf(f64);
    let maxX: f64 = -std.math.inf(f64);
    let maxDepth: usize = 0;
    for (tn of treeNodes.items) {
        if (tn.prelimX < minX) minX = tn.prelimX;
        if (tn.prelimX > maxX) maxX = tn.prelimX;
        if (tn.depth > maxDepth) maxDepth = tn.depth;
    }
    const midX = 0.5 * (minX + maxX);
    const totalDepthH = @as(f64, @floatFromInt(maxDepth)) * opts.levelHeight;
    const center = opts.bounds.center();

    let outIds = try unsafe { allocator.alloc(usize, treeNodes.items.len) };
    defer { unsafe { allocator.free(outIds); } }
    let outPos = try unsafe { allocator.alloc(Point, treeNodes.items.len) };
    defer { unsafe { allocator.free(outPos); } }

    let i: usize = 0;
    while (i < treeNodes.items.len) {
        const tn = &treeNodes.items[i];
        outIds[i] = tn.elemIdx;
        const along = tn.prelimX - midX;
        const depthCoord = @as(f64, @floatFromInt(tn.depth)) * opts.levelHeight - totalDepthH * 0.5;
        switch (opts.orientation) {
            TreeOrientation.TopDown => outPos[i] = Point{ x: center.x + along, y: center.y + depthCoord },
            TreeOrientation.BottomUp => outPos[i] = Point{ x: center.x + along, y: center.y - depthCoord },
            TreeOrientation.LeftRight => outPos[i] = Point{ x: center.x + depthCoord, y: center.y + along },
            TreeOrientation.RightLeft => outPos[i] = Point{ x: center.x - depthCoord, y: center.y + along },
        }
        i += 1;
    }

    const stats = applyPositions(store, outIds, outPos);
    updateCompoundParentCenters(store, scope);
    return stats;
}

fn buildTreeComponent(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    rootElem: usize,
    visited: []bool,
    elemToTree: []usize,
    treeNodes: *std.ArrayListUnmanaged(TreeNodeInfo),
    rootsList: *std.ArrayListUnmanaged(usize),
): !void {
    const rootTreeIdx = treeNodes.items.len;
    visited[rootElem] = true;
    elemToTree[rootElem] = rootTreeIdx;
    try treeNodes.append(allocator, TreeNodeInfo{ elemIdx: rootElem, depth: 0 });
    try rootsList.append(allocator, rootTreeIdx);

    let queue = std.ArrayListUnmanaged(usize).empty;
    defer queue.deinit(allocator);
    try queue.append(allocator, rootTreeIdx);

    let head: usize = 0;
    while (head < queue.items.len) {
        const uTree = queue.items[head];
        head += 1;
        const uElem = treeNodes.items[uTree].elemIdx;
        const uDepth = treeNodes.items[uTree].depth;

        for (eIdx of store.elements.items[uElem].incidentEdges.items) {
            const edge = &store.elements.items[eIdx];
            if (edge.removed || !scope.contains(eIdx) || edge.isLoop()) continue;
            const vElem = if (edge.sourceIdx == uElem) edge.targetIdx else edge.sourceIdx;
            if (vElem == NO_ELEM || !scope.contains(vElem) || store.elements.items[vElem].isParent() || visited[vElem]) continue;

            visited[vElem] = true;
            const vTree = treeNodes.items.len;
            elemToTree[vElem] = vTree;
            try treeNodes.append(allocator, TreeNodeInfo{ elemIdx: vElem, depth: uDepth + 1 });
            try treeNodes.items[uTree].children.append(allocator, vTree);
            try queue.append(allocator, vTree);
        }
    }
}
