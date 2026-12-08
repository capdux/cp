// Cytoscape Spanning Tree, Cut, Connectivity, Eulerian & Matching Algorithms:
// Kruskal MST, Prim MST, Karger-Stein Min-Cut, Tarjan SCC, Kosaraju SCC,
// Hopcroft-Tarjan Biconnected Components, Hierholzer Eulerian Trail, Hopcroft-Karp Matching
// Ported from cytoscape/src/collection/algorithms/{kruskal, karger-stein, tarjan-strongly-connected, hopcroft-tarjan-biconnected, hierholzer}.mjs
const std = @import("std");
import { GraphStore, NO_ELEM } from "./element.cp";
import { Collection } from "./collection.cp";
import { EdgeWeightFn, defaultEdgeWeight } from "./algorithmsShortestPath.cp";
import { IndexedMinHeap } from "./heap.cp";
import { DisjointSet, IndexedKey, sortIndexedKeysAsc, Rng } from "./util.cp";

// ---------------------------------------------------------------------------
// 1. Kruskal Minimum Spanning Forest (O(E log E))
// ---------------------------------------------------------------------------

pub struct MstResult {
    pub tree: Collection = Collection.empty(),
    pub totalWeight: f64 = 0.0,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.tree.deinit(allocator);
    }
}

pub struct MstOptions {
    pub weightFn: *const fn (store: *const GraphStore, edgeIdx: usize): f64 = defaultEdgeWeight,
}

pub fn kruskal(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    opts: MstOptions,
): !MstResult {
    const n = store.elements.items.len;
    let res = MstResult{};
    errdefer res.deinit(allocator);

    let dsu = try DisjointSet.init(allocator, n);
    defer dsu.deinit(allocator);

    let edges = std.ArrayListUnmanaged(IndexedKey).empty;
    defer edges.deinit(allocator);

    for (idx of scope.ids.items) {
        if (idx >= n || store.elements.items[idx].removed) continue;
        if (store.elements.items[idx].isNode()) {
            * = try res.tree.addIndex(allocator, idx);
        } else {
            const e = &store.elements.items[idx];
            if (!e.isLoop() && e.sourceIdx != NO_ELEM && e.targetIdx != NO_ELEM &&
                scope.contains(e.sourceIdx) && scope.contains(e.targetIdx)) {
                try edges.append(allocator, IndexedKey{ index: idx, key: opts.weightFn(store, idx) });
            }
        }
    }

    sortIndexedKeysAsc(edges.items);

    for (ek of edges.items) {
        const edge = &store.elements.items[ek.index];
        if (dsu.unite(edge.sourceIdx, edge.targetIdx)) {
            * = try res.tree.addIndex(allocator, ek.index);
            res.totalWeight += ek.key;
        }
    }

    return res;
}

// ---------------------------------------------------------------------------
// 2. Prim Minimum Spanning Tree (O((V + E) log V))
// ---------------------------------------------------------------------------

pub fn prim(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    opts: MstOptions,
): !MstResult {
    const n = store.elements.items.len;
    let res = MstResult{};
    errdefer res.deinit(allocator);

    let inTree = try allocator.alloc(bool, n);
    defer allocator.free(inTree);
    @memset(inTree, false);

    let bestEdge = try allocator.alloc(usize, n);
    defer allocator.free(bestEdge);
    @memset(bestEdge, NO_ELEM);

    let pq = try IndexedMinHeap.init(allocator, n);
    defer pq.deinit(allocator);

    for (startIdx of scope.ids.items) {
        if (startIdx >= n || store.elements.items[startIdx].removed || !store.elements.items[startIdx].isNode()) continue;
        if (inTree[startIdx]) continue;

        pq.pushOrUpdate(startIdx, 0.0);
        while (item := pq.pop()) {
            const u = item.id;
            if (inTree[u]) continue;
            inTree[u] = true;
            * = try res.tree.addIndex(allocator, u);
            if (bestEdge[u] != NO_ELEM) {
                * = try res.tree.addIndex(allocator, bestEdge[u]);
                res.totalWeight += item.priority;
            }

            for (eIdx of store.elements.items[u].incidentEdges.items) {
                const edge = &store.elements.items[eIdx];
                if (edge.removed || !scope.contains(eIdx) || edge.isLoop()) continue;
                const v = if (edge.sourceIdx == u) edge.targetIdx else edge.sourceIdx;
                if (v == NO_ELEM || !scope.contains(v) || inTree[v]) continue;
                const w = opts.weightFn(store, eIdx);
                if (w < pq.keyOf(v)) {
                    bestEdge[v] = eIdx;
                    pq.pushOrUpdate(v, w);
                }
            }
        }
    }

    return res;
}

// ---------------------------------------------------------------------------
// 3. Tarjan Strongly Connected Components (O(V + E))
// ---------------------------------------------------------------------------

pub struct SccResult {
    pub components: std.ArrayListUnmanaged(Collection) = std.ArrayListUnmanaged(Collection).empty,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.components.items.len) {
            _.components.items[i].deinit(allocator);
            i += 1;
        }
        _.components.deinit(allocator);
    }
}

struct TarjanState {
    index: []usize,
    lowlink: []usize,
    onStack: []bool,
    stack: std.ArrayListUnmanaged(usize),
    nextIndex: usize = 0,
}

fn tarjanStrongConnect(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    v: usize,
    st: *TarjanState,
    out: *SccResult,
): !void {
    st.index[v] = st.nextIndex;
    st.lowlink[v] = st.nextIndex;
    st.nextIndex += 1;
    try st.stack.append(allocator, v);
    st.onStack[v] = true;

    for (eIdx of store.elements.items[v].incidentEdges.items) {
        const edge = &store.elements.items[eIdx];
        if (edge.removed || !scope.contains(eIdx) || edge.sourceIdx != v) continue;
        const w = edge.targetIdx;
        if (w == NO_ELEM || !scope.contains(w)) continue;
        if (st.index[w] == NO_ELEM) {
            try tarjanStrongConnect(allocator, store, scope, w, st, out);
            if (st.lowlink[w] < st.lowlink[v]) st.lowlink[v] = st.lowlink[w];
        } else if (st.onStack[w]) {
            if (st.index[w] < st.lowlink[v]) st.lowlink[v] = st.index[w];
        }
    }

    if (st.lowlink[v] == st.index[v]) {
        let comp = Collection.empty();
        errdefer comp.deinit(allocator);
        while (st.stack.items.len > 0) {
            const w = st.stack.pop() orelse break;
            st.onStack[w] = false;
            * = try comp.addIndex(allocator, w);
            if (w == v) break;
        }
        // Also include internal edges of this SCC (Cytoscape convention)
        let internalEdges = std.ArrayListUnmanaged(usize).empty;
        defer internalEdges.deinit(allocator);
        for (u of comp.ids.items) {
            for (eIdx of store.elements.items[u].incidentEdges.items) {
                const edge = &store.elements.items[eIdx];
                if (edge.removed || !scope.contains(eIdx)) continue;
                if (edge.sourceIdx == u && comp.contains(edge.targetIdx)) {
                    try internalEdges.append(allocator, eIdx);
                }
            }
        }
        for (eIdx of internalEdges.items) {
            * = try comp.addIndex(allocator, eIdx);
        }
        try out.components.append(allocator, comp);
    }
}

pub fn tarjanStronglyConnected(allocator: std.mem.Allocator, store: *const GraphStore, scope: *const Collection): !SccResult {
    const n = store.elements.items.len;
    let out = SccResult{};
    errdefer out.deinit(allocator);

    let index = try allocator.alloc(usize, n);
    defer allocator.free(index);
    @memset(index, NO_ELEM);

    let lowlink = try allocator.alloc(usize, n);
    defer allocator.free(lowlink);
    @memset(lowlink, 0);

    let onStack = try allocator.alloc(bool, n);
    defer allocator.free(onStack);
    @memset(onStack, false);

    let st = TarjanState{
        index: index,
        lowlink: lowlink,
        onStack: onStack,
        stack: std.ArrayListUnmanaged(usize).empty,
        nextIndex: 0,
    };
    defer st.stack.deinit(allocator);

    for (idx of scope.ids.items) {
        if (idx < n && !store.elements.items[idx].removed && store.elements.items[idx].isNode()) {
            if (st.index[idx] == NO_ELEM) {
                try tarjanStrongConnect(allocator, store, scope, idx, &st, &out);
            }
        }
    }
    return out;
}

// ---------------------------------------------------------------------------
// 4. Kosaraju Strongly Connected Components (O(V + E))
// ---------------------------------------------------------------------------

fn kosarajuDfs1(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    u: usize,
    visited: []bool,
    finishOrder: *std.ArrayListUnmanaged(usize),
): !void {
    visited[u] = true;
    for (eIdx of store.elements.items[u].incidentEdges.items) {
        const edge = &store.elements.items[eIdx];
        if (edge.removed || !scope.contains(eIdx) || edge.sourceIdx != u) continue;
        const v = edge.targetIdx;
        if (v != NO_ELEM && scope.contains(v) && !visited[v]) {
            try kosarajuDfs1(allocator, store, scope, v, visited, finishOrder);
        }
    }
    try finishOrder.append(allocator, u);
}

fn kosarajuDfs2(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    u: usize,
    visited: []bool,
    comp: *Collection,
): !void {
    visited[u] = true;
    * = try comp.addIndex(allocator, u);
    for (eIdx of store.elements.items[u].incidentEdges.items) {
        const edge = &store.elements.items[eIdx];
        if (edge.removed || !scope.contains(eIdx) || edge.targetIdx != u) continue;
        const v = edge.sourceIdx;
        if (v != NO_ELEM && scope.contains(v) && !visited[v]) {
            try kosarajuDfs2(allocator, store, scope, v, visited, comp);
        }
    }
}

pub fn kosarajuStronglyConnected(allocator: std.mem.Allocator, store: *const GraphStore, scope: *const Collection): !SccResult {
    const n = store.elements.items.len;
    let out = SccResult{};
    errdefer out.deinit(allocator);

    let visited = try allocator.alloc(bool, n);
    defer allocator.free(visited);
    @memset(visited, false);

    let finishOrder = std.ArrayListUnmanaged(usize).empty;
    defer finishOrder.deinit(allocator);

    for (idx of scope.ids.items) {
        if (idx < n && !store.elements.items[idx].removed && store.elements.items[idx].isNode() && !visited[idx]) {
            try kosarajuDfs1(allocator, store, scope, idx, visited, &finishOrder);
        }
    }

    @memset(visited, false);
    let i = finishOrder.items.len;
    while (i > 0) {
        i -= 1;
        const u = finishOrder.items[i];
        if (!visited[u]) {
            let comp = Collection.empty();
            errdefer comp.deinit(allocator);
            try kosarajuDfs2(allocator, store, scope, u, visited, &comp);
            try out.components.append(allocator, comp);
        }
    }

    return out;
}

// ---------------------------------------------------------------------------
// 5. Hopcroft-Tarjan Biconnected Components & Cut Vertices (Articulation Points)
// ---------------------------------------------------------------------------

pub struct BiconnectedResult {
    pub cut: Collection = Collection.empty(),
    pub components: std.ArrayListUnmanaged(Collection) = std.ArrayListUnmanaged(Collection).empty,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.cut.deinit(allocator);
        let i: usize = 0;
        while (i < _.components.items.len) {
            _.components.items[i].deinit(allocator);
            i += 1;
        }
        _.components.deinit(allocator);
    }
}

struct BccState {
    disc: []usize,
    low: []usize,
    parent: []usize,
    timer: usize = 0,
    edgeStack: std.ArrayListUnmanaged(usize),
}

fn bccDfs(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    u: usize,
    st: *BccState,
    out: *BiconnectedResult,
): !void {
    st.timer += 1;
    st.disc[u] = st.timer;
    st.low[u] = st.timer;
    let childrenCount: usize = 0;

    for (eIdx of store.elements.items[u].incidentEdges.items) {
        const edge = &store.elements.items[eIdx];
        if (edge.removed || !scope.contains(eIdx) || edge.isLoop()) continue;
        const v = if (edge.sourceIdx == u) edge.targetIdx else edge.sourceIdx;
        if (v == NO_ELEM || !scope.contains(v)) continue;

        if (st.disc[v] == 0) {
            childrenCount += 1;
            st.parent[v] = u;
            try st.edgeStack.append(allocator, eIdx);
            try bccDfs(allocator, store, scope, v, st, out);
            if (st.low[v] < st.low[u]) st.low[u] = st.low[v];

            const isArticulation = (st.parent[u] == NO_ELEM && childrenCount > 1) ||
                (st.parent[u] != NO_ELEM && st.low[v] >= st.disc[u]);
            if (isArticulation) {
                * = try out.cut.addIndex(allocator, u);
                let comp = Collection.empty();
                errdefer comp.deinit(allocator);
                while (st.edgeStack.items.len > 0) {
                    const pe = st.edgeStack.pop() orelse break;
                    * = try comp.addIndex(allocator, pe);
                    * = try comp.addIndex(allocator, store.elements.items[pe].sourceIdx);
                    * = try comp.addIndex(allocator, store.elements.items[pe].targetIdx);
                    if (pe == eIdx) break;
                }
                try out.components.append(allocator, comp);
            }
        } else if (v != st.parent[u] && st.disc[v] < st.disc[u]) {
            if (st.disc[v] < st.low[u]) st.low[u] = st.disc[v];
            try st.edgeStack.append(allocator, eIdx);
        }
    }
}

pub fn hopcroftTarjanBiconnected(allocator: std.mem.Allocator, store: *const GraphStore, scope: *const Collection): !BiconnectedResult {
    const n = store.elements.items.len;
    let out = BiconnectedResult{};
    errdefer out.deinit(allocator);

    let disc = try allocator.alloc(usize, n);
    defer allocator.free(disc);
    @memset(disc, 0);

    let low = try allocator.alloc(usize, n);
    defer allocator.free(low);
    @memset(low, 0);

    let parent = try allocator.alloc(usize, n);
    defer allocator.free(parent);
    @memset(parent, NO_ELEM);

    let st = BccState{
        disc: disc,
        low: low,
        parent: parent,
        timer: 0,
        edgeStack: std.ArrayListUnmanaged(usize).empty,
    };
    defer st.edgeStack.deinit(allocator);

    for (idx of scope.ids.items) {
        if (idx < n && !store.elements.items[idx].removed && store.elements.items[idx].isNode() && st.disc[idx] == 0) {
            try bccDfs(allocator, store, scope, idx, &st, &out);
            if (st.edgeStack.items.len > 0) {
                let comp = Collection.empty();
                errdefer comp.deinit(allocator);
                while (st.edgeStack.items.len > 0) {
                    const pe = st.edgeStack.pop() orelse break;
                    * = try comp.addIndex(allocator, pe);
                    * = try comp.addIndex(allocator, store.elements.items[pe].sourceIdx);
                    * = try comp.addIndex(allocator, store.elements.items[pe].targetIdx);
                }
                try out.components.append(allocator, comp);
            }
        }
    }
    return out;
}

// ---------------------------------------------------------------------------
// 6. Karger-Stein Randomized Global Minimum Cut
// ---------------------------------------------------------------------------

pub struct MinCutResult {
    pub cut: Collection = Collection.empty(),
    pub partition1: Collection = Collection.empty(),
    pub partition2: Collection = Collection.empty(),
    pub cutSize: usize = 0,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.cut.deinit(allocator);
        _.partition1.deinit(allocator);
        _.partition2.deinit(allocator);
    }
}

pub fn kargerStein(allocator: std.mem.Allocator, store: *const GraphStore, scope: *const Collection, seed: u64): !MinCutResult {
    const n = store.elements.items.len;
    let nodes = std.ArrayListUnmanaged(usize).empty;
    defer nodes.deinit(allocator);
    let edges = std.ArrayListUnmanaged(usize).empty;
    defer edges.deinit(allocator);

    for (idx of scope.ids.items) {
        if (idx >= n || store.elements.items[idx].removed) continue;
        if (store.elements.items[idx].isNode()) {
            try nodes.append(allocator, idx);
        } else if (!store.elements.items[idx].isLoop()) {
            try edges.append(allocator, idx);
        }
    }

    let best = MinCutResult{ cutSize: std.math.maxInt(usize) };
    errdefer best.deinit(allocator);
    if (nodes.items.len < 2) {
        best.cutSize = 0;
        return best;
    }

    let rng = Rng.init(seed);
    const trials: usize = @min(@max(nodes.items.len * 4, @as(usize, 16)), @as(usize, 128));

    let trial: usize = 0;
    while (trial < trials) {
        let dsu = try DisjointSet.init(allocator, n);
        defer dsu.deinit(allocator);
        let remainingComponents = nodes.items.len;

        let shuffled = try allocator.dupe(usize, edges.items);
        defer allocator.free(shuffled);
        rng.shuffleUsize(shuffled);

        for (eIdx of shuffled) {
            if (remainingComponents <= 2) break;
            const e = &store.elements.items[eIdx];
            if (dsu.unite(e.sourceIdx, e.targetIdx)) {
                remainingComponents -= 1;
            }
        }

        // Count crossing edges
        let cutCount: usize = 0;
        for (eIdx of edges.items) {
            const e = &store.elements.items[eIdx];
            if (!dsu.connected(e.sourceIdx, e.targetIdx)) cutCount += 1;
        }

        if (cutCount < best.cutSize) {
            best.deinit(allocator);
            best = MinCutResult{ cutSize: cutCount };
            const rep1 = dsu.find(nodes.items[0]);
            for (u of nodes.items) {
                if (dsu.find(u) == rep1) {
                    * = try best.partition1.addIndex(allocator, u);
                } else {
                    * = try best.partition2.addIndex(allocator, u);
                }
            }
            for (eIdx of edges.items) {
                const e = &store.elements.items[eIdx];
                if (!dsu.connected(e.sourceIdx, e.targetIdx)) {
                    * = try best.cut.addIndex(allocator, eIdx);
                }
            }
        }
        trial += 1;
    }

    if (best.cutSize == std.math.maxInt(usize)) best.cutSize = 0;
    return best;
}

// ---------------------------------------------------------------------------
// 7. Hierholzer Eulerian Trail / Circuit
// ---------------------------------------------------------------------------

pub struct HierholzerResult {
    pub found: bool = false,
    pub trail: std.ArrayListUnmanaged(usize) = std.ArrayListUnmanaged(usize).empty,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.trail.deinit(allocator);
    }
}

pub fn hierholzer(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    rootIdx: usize,
    directed: bool,
): !HierholzerResult {
    const n = store.elements.items.len;
    let res = HierholzerResult{};
    errdefer res.deinit(allocator);

    let usedEdge = try allocator.alloc(bool, n);
    defer allocator.free(usedEdge);
    @memset(usedEdge, false);

    let totalEdges: usize = 0;
    for (idx of scope.ids.items) {
        if (idx < n && !store.elements.items[idx].removed && store.elements.items[idx].isEdge()) {
            totalEdges += 1;
        }
    }
    if (totalEdges == 0 || rootIdx >= n || !scope.contains(rootIdx)) {
        res.found = (totalEdges == 0);
        return res;
    }

    let nodeStack = std.ArrayListUnmanaged(usize).empty;
    defer nodeStack.deinit(allocator);
    let edgeStack = std.ArrayListUnmanaged(usize).empty;
    defer edgeStack.deinit(allocator);
    let revTrail = std.ArrayListUnmanaged(usize).empty;
    defer revTrail.deinit(allocator);

    try nodeStack.append(allocator, rootIdx);
    try edgeStack.append(allocator, NO_ELEM);

    let usedCount: usize = 0;
    while (nodeStack.items.len > 0) {
        const u = nodeStack.items[nodeStack.items.len - 1];
        let nextEdge: usize = NO_ELEM;
        let nextNode: usize = NO_ELEM;

        for (eIdx of store.elements.items[u].incidentEdges.items) {
            const edge = &store.elements.items[eIdx];
            if (edge.removed || !scope.contains(eIdx) || usedEdge[eIdx]) continue;
            if (directed && edge.sourceIdx != u) continue;
            const v = if (edge.sourceIdx == u) edge.targetIdx else edge.sourceIdx;
            if (v != NO_ELEM && scope.contains(v)) {
                nextEdge = eIdx;
                nextNode = v;
                break;
            }
        }

        if (nextEdge != NO_ELEM) {
            usedEdge[nextEdge] = true;
            usedCount += 1;
            try nodeStack.append(allocator, nextNode);
            try edgeStack.append(allocator, nextEdge);
        } else {
            const poppedNode = nodeStack.pop() orelse break;
            const poppedEdge = edgeStack.pop() orelse NO_ELEM;
            try revTrail.append(allocator, poppedNode);
            if (poppedEdge != NO_ELEM) try revTrail.append(allocator, poppedEdge);
        }
    }

    if (usedCount == totalEdges) {
        res.found = true;
        let i = revTrail.items.len;
        while (i > 0) {
            i -= 1;
            try res.trail.append(allocator, revTrail.items[i]);
        }
    }
    return res;
}

// ---------------------------------------------------------------------------
// 8. Hopcroft-Karp Maximum Bipartite Matching (O(E sqrt(V)))
// ---------------------------------------------------------------------------

pub struct MatchingPair {
    pub leftIdx: usize,
    pub rightIdx: usize,
}

pub struct MatchingResult {
    pub pairs: std.ArrayListUnmanaged(MatchingPair) = std.ArrayListUnmanaged(MatchingPair).empty,
    pub size: usize = 0,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.pairs.deinit(allocator);
    }
}

pub fn hopcroftKarp(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    leftNodes: *const Collection,
): !MatchingResult {
    const n = store.elements.items.len;
    let res = MatchingResult{};
    errdefer res.deinit(allocator);

    let pairU = try allocator.alloc(usize, n);
    defer allocator.free(pairU);
    @memset(pairU, NO_ELEM);

    let pairV = try allocator.alloc(usize, n);
    defer allocator.free(pairV);
    @memset(pairV, NO_ELEM);

    let distArr = try allocator.alloc(usize, n);
    defer allocator.free(distArr);

    let queue = std.ArrayListUnmanaged(usize).empty;
    defer queue.deinit(allocator);

    const INF = std.math.maxInt(usize);

    while (true) {
        // BFS phase
        @memset(distArr, INF);
        queue.clearRetainingCapacity();
        for (u of leftNodes.ids.items) {
            if (u < n && pairU[u] == NO_ELEM) {
                distArr[u] = 0;
                try queue.append(allocator, u);
            }
        }

        let foundAug = false;
        let head: usize = 0;
        while (head < queue.items.len) {
            const u = queue.items[head];
            head += 1;
            for (eIdx of store.elements.items[u].incidentEdges.items) {
                const edge = &store.elements.items[eIdx];
                if (edge.removed || !scope.contains(eIdx) || edge.isLoop()) continue;
                const v = if (edge.sourceIdx == u) edge.targetIdx else edge.sourceIdx;
                if (v == NO_ELEM || !scope.contains(v) || leftNodes.contains(v)) continue;
                const pu = pairV[v];
                if (pu == NO_ELEM) {
                    foundAug = true;
                } else if (distArr[pu] == INF) {
                    distArr[pu] = distArr[u] + 1;
                    try queue.append(allocator, pu);
                }
            }
        }
        if (!foundAug) break;

        // DFS phase
        for (u of leftNodes.ids.items) {
            if (u < n && pairU[u] == NO_ELEM) {
                if (hkDfs(store, scope, leftNodes, u, pairU, pairV, distArr)) {
                    res.size += 1;
                }
            }
        }
    }

    for (u of leftNodes.ids.items) {
        if (u < n && pairU[u] != NO_ELEM) {
            try res.pairs.append(allocator, MatchingPair{ leftIdx: u, rightIdx: pairU[u] });
        }
    }
    return res;
}

fn hkDfs(
    store: *const GraphStore,
    scope: *const Collection,
    leftNodes: *const Collection,
    u: usize,
    pairU: []usize,
    pairV: []usize,
    distArr: []usize,
): bool {
    const INF = std.math.maxInt(usize);
    for (eIdx of store.elements.items[u].incidentEdges.items) {
        const edge = &store.elements.items[eIdx];
        if (edge.removed || !scope.contains(eIdx) || edge.isLoop()) continue;
        const v = if (edge.sourceIdx == u) edge.targetIdx else edge.sourceIdx;
        if (v == NO_ELEM || !scope.contains(v) || leftNodes.contains(v)) continue;
        const pu = pairV[v];
        if (pu == NO_ELEM || (distArr[pu] == distArr[u] + 1 && hkDfs(store, scope, leftNodes, pu, pairU, pairV, distArr))) {
            pairV[v] = u;
            pairU[u] = v;
            return true;
        }
    }
    distArr[u] = INF;
    return false;
}
