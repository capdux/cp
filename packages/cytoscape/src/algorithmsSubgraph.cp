// Cytoscape Subgraph & Structural Algorithms:
// Bron-Kerbosch Maximal Cliques, Graph Coloring (Welsh-Powell / DSATUR), Bridges (Cut Edges),
// All Simple Paths, Graph Density, Vertex Cover, and Weisfeiler-Lehman 1-WL Structural Hash
const std = @import("std");
import { ManagedVec } from "cap:col";

import { GraphStore, NO_ELEM } from "./element.cp";
import { Collection } from "./collection.cp";
import { IndexedKey, sortIndexedKeysDesc, sortUsizeAsc } from "./util.cp";
import { hashIntsArray, hashInt } from "./hash.cp";

// ---------------------------------------------------------------------------
// 1. Bron-Kerbosch Maximal Cliques (with Tomita Pivoting)
// ---------------------------------------------------------------------------

pub struct CliquesResult {
    pub cliques: std.ArrayListUnmanaged(Collection) = std.ArrayListUnmanaged(Collection).empty,
    pub maxCliqueSize: usize = 0,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.cliques.items.len) {
            _.cliques.items[i].deinit(allocator);
            i += 1;
        }
        _.cliques.deinit(allocator);
    }
}

fn isAdjacentInScope(store: *const GraphStore, scope: *const Collection, u: usize, v: usize): bool {
    if (u == v) return false;
    for (eIdx of store.elements.items[u].incidentEdges.items) {
        const edge = &store.elements.items[eIdx];
        if (edge.removed || !scope.contains(eIdx)) continue;
        if ((edge.sourceIdx == u && edge.targetIdx == v) || (edge.sourceIdx == v && edge.targetIdx == u)) {
            return true;
        }
    }
    return false;
}

fn bronKerboschRecurse(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    r: *std.ArrayListUnmanaged(usize),
    pIn: []const usize,
    xIn: []const usize,
    out: *CliquesResult,
    maxCliques: usize,
): !void {
    if (out.cliques.items.len >= maxCliques) return;
    if (pIn.len == 0 && xIn.len == 0) {
        let col = try Collection.fromSlice(allocator, r.items);
        if (col.len() > out.maxCliqueSize) out.maxCliqueSize = col.len();
        try out.cliques.append(allocator, col);
        return;
    }

    // Choose pivot u in P U X maximizing |N(u) ∩ P|
    let pivot: usize = if (pIn.len > 0) pIn[0] else xIn[0];
    let bestDeg: usize = 0;
    for (cand of pIn) {
        let d: usize = 0;
        for (v of pIn) {
            if (isAdjacentInScope(store, scope, cand, v)) d += 1;
        }
        if (d > bestDeg) {
            bestDeg = d;
            pivot = cand;
        }
    }

    let pCur = std.ArrayListUnmanaged(usize).empty;
    defer pCur.deinit(allocator);
    try pCur.appendSlice(allocator, pIn);

    let xCur = std.ArrayListUnmanaged(usize).empty;
    defer xCur.deinit(allocator);
    try xCur.appendSlice(allocator, xIn);

    // Iterate over v in P \ N(pivot)
    let candidates = std.ArrayListUnmanaged(usize).empty;
    defer candidates.deinit(allocator);
    for (v of pIn) {
        if (!isAdjacentInScope(store, scope, pivot, v)) {
            try candidates.append(allocator, v);
        }
    }

    for (v of candidates.items) {
        if (out.cliques.items.len >= maxCliques) break;
        try r.append(allocator, v);

        let nextP = std.ArrayListUnmanaged(usize).empty;
        defer nextP.deinit(allocator);
        for (u of pCur.items) {
            if (isAdjacentInScope(store, scope, v, u)) try nextP.append(allocator, u);
        }

        let nextX = std.ArrayListUnmanaged(usize).empty;
        defer nextX.deinit(allocator);
        for (u of xCur.items) {
            if (isAdjacentInScope(store, scope, v, u)) try nextX.append(allocator, u);
        }

        try bronKerboschRecurse(allocator, store, scope, r, nextP.items, nextX.items, out, maxCliques);

        * = r.pop();

        // Remove v from pCur, add v to xCur
        let pi: usize = 0;
        while (pi < pCur.items.len) {
            if (pCur.items[pi] == v) {
                * = pCur.orderedRemove(pi);
                break;
            }
            pi += 1;
        }
        try xCur.append(allocator, v);
    }
}

pub fn bronKerboschCliques(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    maxCliques: usize,
): !CliquesResult {
    let out = CliquesResult{};
    errdefer out.deinit(allocator);

    let nodes = ManagedVec<usize>.init(allocator);
    for (idx of scope.ids.items) {
        if (idx < store.elements.items.len && !store.elements.items[idx].removed && store.elements.items[idx].isNode()) {
            try nodes.push(idx);
        }
    }

    let r = std.ArrayListUnmanaged(usize).empty;
    defer r.deinit(allocator);
    const limit = if (maxCliques > 0) maxCliques else 1024;
    try bronKerboschRecurse(allocator, store, scope, &r, nodes.items, &.{}, &out, limit);
    return out;
}

// ---------------------------------------------------------------------------
// 2. Greedy Graph Coloring (Welsh-Powell Degree-Ordered)
// ---------------------------------------------------------------------------

pub struct ColoringResult {
    pub colors: []usize = &.{},
    pub numColors: usize = 0,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.colors.len > 0) unsafe { allocator.free(_.colors); }
    }

    pub fn colorOf(nodeIdx: usize): usize {
        if (nodeIdx >= _.colors.len) return 0;
        return _.colors[nodeIdx];
    }
}

pub fn greedyGraphColoring(allocator: std.mem.Allocator, store: *const GraphStore, scope: *const Collection): !ColoringResult {
    const n = store.elements.items.len;
    let colors = try unsafe { allocator.alloc(usize, n) };
    errdefer { unsafe { allocator.free(colors); } }
    @memset(colors, NO_ELEM);

    let ordered = ManagedVec<IndexedKey>.init(allocator);
    for (idx of scope.ids.items) {
        if (idx < n && !store.elements.items[idx].removed && store.elements.items[idx].isNode()) {
            try ordered.push(IndexedKey{
                index: idx,
                key: @as(f64, @floatFromInt(store.nodeDegree(idx, false))),
            });
        }
    }
    sortIndexedKeysDesc(ordered.items);

    let used = try unsafe { allocator.alloc(bool, ordered.items.len + 1) };
    defer { unsafe { allocator.free(used); } }

    let maxColor: usize = 0;
    for (item of ordered.items) {
        const u = item.index;
        @memset(used, false);
        for (eIdx of store.elements.items[u].incidentEdges.items) {
            const edge = &store.elements.items[eIdx];
            if (edge.removed || !scope.contains(eIdx) || edge.isLoop()) continue;
            const v = if (edge.sourceIdx == u) edge.targetIdx else edge.sourceIdx;
            if (v != NO_ELEM && scope.contains(v) && colors[v] != NO_ELEM && colors[v] < used.len) {
                used[colors[v]] = true;
            }
        }
        let c: usize = 0;
        while (c < used.len && used[c]) c += 1;
        colors[u] = c;
        if (c + 1 > maxColor) maxColor = c + 1;
    }

    return ColoringResult{ colors: colors, numColors: maxColor };
}

// ---------------------------------------------------------------------------
// 3. Tarjan Bridges (Cut Edges)
// ---------------------------------------------------------------------------

struct BridgeState {
    disc: []usize,
    low: []usize,
    timer: usize = 0,
}

fn bridgeDfs(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    u: usize,
    parentEdge: usize,
    st: *BridgeState,
    bridges: *Collection,
): !void {
    st.timer += 1;
    st.disc[u] = st.timer;
    st.low[u] = st.timer;

    for (eIdx of store.elements.items[u].incidentEdges.items) {
        const edge = &store.elements.items[eIdx];
        if (edge.removed || !scope.contains(eIdx) || edge.isLoop() || eIdx == parentEdge) continue;
        const v = if (edge.sourceIdx == u) edge.targetIdx else edge.sourceIdx;
        if (v == NO_ELEM || !scope.contains(v)) continue;

        if (st.disc[v] == 0) {
            try bridgeDfs(allocator, store, scope, v, eIdx, st, bridges);
            if (st.low[v] < st.low[u]) st.low[u] = st.low[v];
            if (st.low[v] > st.disc[u]) {
                * = try bridges.addIndex(allocator, eIdx);
            }
        } else {
            if (st.disc[v] < st.low[u]) st.low[u] = st.disc[v];
        }
    }
}

pub fn findBridges(allocator: std.mem.Allocator, store: *const GraphStore, scope: *const Collection): !Collection {
    const n = store.elements.items.len;
    let bridges = Collection.empty();
    errdefer bridges.deinit(allocator);

    let disc = try unsafe { allocator.alloc(usize, n) };
    defer { unsafe { allocator.free(disc); } }
    @memset(disc, 0);
    let low = try unsafe { allocator.alloc(usize, n) };
    defer { unsafe { allocator.free(low); } }
    @memset(low, 0);

    let st = BridgeState{ disc: disc, low: low, timer: 0 };
    for (idx of scope.ids.items) {
        if (idx < n && !store.elements.items[idx].removed && store.elements.items[idx].isNode() && st.disc[idx] == 0) {
            try bridgeDfs(allocator, store, scope, idx, NO_ELEM, &st, &bridges);
        }
    }
    return bridges;
}

// ---------------------------------------------------------------------------
// 4. All Simple Paths (bounded by maxDepth and maxPaths)
// ---------------------------------------------------------------------------

pub struct SimplePathsResult {
    pub paths: std.ArrayListUnmanaged(std.ArrayListUnmanaged(usize)) = std.ArrayListUnmanaged(std.ArrayListUnmanaged(usize)).empty,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.paths.items.len) {
            _.paths.items[i].deinit(allocator);
            i += 1;
        }
        _.paths.deinit(allocator);
    }
}

fn simplePathsDfs(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    cur: usize,
    goal: usize,
    directed: bool,
    maxDepth: usize,
    maxPaths: usize,
    visited: []bool,
    curPath: *std.ArrayListUnmanaged(usize),
    out: *SimplePathsResult,
): !void {
    if (out.paths.items.len >= maxPaths) return;
    if (cur == goal) {
        let copy = std.ArrayListUnmanaged(usize).empty;
        try copy.appendSlice(allocator, curPath.items);
        try out.paths.append(allocator, copy);
        return;
    }
    if (curPath.items.len > maxDepth) return;

    for (eIdx of store.elements.items[cur].incidentEdges.items) {
        const edge = &store.elements.items[eIdx];
        if (edge.removed || !scope.contains(eIdx) || edge.isLoop()) continue;
        if (directed && edge.sourceIdx != cur) continue;
        const nxt = if (edge.sourceIdx == cur) edge.targetIdx else edge.sourceIdx;
        if (nxt == NO_ELEM || !scope.contains(nxt) || visited[nxt]) continue;

        visited[nxt] = true;
        try curPath.append(allocator, nxt);
        try simplePathsDfs(allocator, store, scope, nxt, goal, directed, maxDepth, maxPaths, visited, curPath, out);
        * = curPath.pop();
        visited[nxt] = false;
    }
}

pub fn allSimplePaths(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    srcIdx: usize,
    tgtIdx: usize,
    directed: bool,
    maxDepth: usize,
    maxPaths: usize,
): !SimplePathsResult {
    const n = store.elements.items.len;
    let out = SimplePathsResult{};
    errdefer out.deinit(allocator);
    if (srcIdx >= n || tgtIdx >= n || !scope.contains(srcIdx) || !scope.contains(tgtIdx)) return out;

    let visited = try unsafe { allocator.alloc(bool, n) };
    defer { unsafe { allocator.free(visited); } }
    @memset(visited, false);

    let curPath = std.ArrayListUnmanaged(usize).empty;
    defer curPath.deinit(allocator);
    visited[srcIdx] = true;
    try curPath.append(allocator, srcIdx);

    try simplePathsDfs(allocator, store, scope, srcIdx, tgtIdx, directed, maxDepth, maxPaths, visited, &curPath, &out);
    return out;
}

// ---------------------------------------------------------------------------
// 5. Weisfeiler-Lehman 1-WL Structural Graph Fingerprint (Isomorphism Hash)
// ---------------------------------------------------------------------------

pub fn weisfeilerLehmanHash(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    iterations: usize,
): !u32 {
    const n = store.elements.items.len;
    let colors = try unsafe { allocator.alloc(u32, n) };
    defer { unsafe { allocator.free(colors); } }
    let nextColors = try unsafe { allocator.alloc(u32, n) };
    defer { unsafe { allocator.free(nextColors); } }
    @memset(colors, 0);

    let nodes = ManagedVec<usize>.init(allocator);
    for (idx of scope.ids.items) {
        if (idx < n && !store.elements.items[idx].removed && store.elements.items[idx].isNode()) {
            try nodes.push(idx);
            colors[idx] = @as(u32, @truncate(store.nodeDegree(idx, false) + 1));
        }
    }
    if (nodes.items.len == 0) return 0;

    let nbrColors = ManagedVec<usize>.init(allocator);

    let iter: usize = 0;
    while (iter < iterations) {
        for (u of nodes.items) {
            nbrColors.clearRetainingCapacity();
            for (eIdx of store.elements.items[u].incidentEdges.items) {
                const edge = &store.elements.items[eIdx];
                if (edge.removed || !scope.contains(eIdx) || edge.isLoop()) continue;
                const v = if (edge.sourceIdx == u) edge.targetIdx else edge.sourceIdx;
                if (v != NO_ELEM && scope.contains(v)) {
                    try nbrColors.push(@as(usize, colors[v]));
                }
            }
            sortUsizeAsc(nbrColors.items);
            let h = hashInt(colors[u], 0x9e3779b9);
            for (nc of nbrColors.items) {
                h = hashInt(@as(u32, @truncate(nc)), h);
            }
            nextColors[u] = h;
        }
        for (u of nodes.items) {
            colors[u] = nextColors[u];
        }
        iter += 1;
    }

    let finalColors = try unsafe { allocator.alloc(usize, nodes.items.len) };
    defer { unsafe { allocator.free(finalColors); } }
    let i: usize = 0;
    while (i < nodes.items.len) {
        finalColors[i] = @as(usize, colors[nodes.items[i]]);
        i += 1;
    }
    sortUsizeAsc(finalColors);

    let graphHash: u32 = 0x811c9dc5;
    for (fc of finalColors) {
        graphHash = hashInt(@as(u32, @truncate(fc)), graphHash);
    }
    return graphHash;
}

/// Compute undirected graph density = 2|E| / (|V|(|V|-1)) or directed |E| / (|V|(|V|-1)).
pub fn graphDensity(store: *const GraphStore, scope: *const Collection, directed: bool): f64 {
    let v: usize = 0;
    let e: usize = 0;
    for (idx of scope.ids.items) {
        if (idx >= store.elements.items.len || store.elements.items[idx].removed) continue;
        if (store.elements.items[idx].isNode()) v += 1 else e += 1;
    }
    if (v < 2) return 0.0;
    const denom = @as(f64, @floatFromInt(v * (v - 1)));
    const num = @as(f64, @floatFromInt(e)) * (if (directed) 1.0 else 2.0);
    return num / denom;
}
