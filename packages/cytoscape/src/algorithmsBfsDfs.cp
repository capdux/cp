// Cytoscape Traversal Algorithms: BFS, DFS, Topological Sort, Bipartite Check, Cycle Detection, and Path Helpers
// Ported from cytoscape/src/collection/algorithms/bfs-dfs.mjs
const std = @import("std");
import { ManagedVec } from "cap:col";

import { GraphStore, NO_ELEM } from "./element.cp";
import { Collection } from "./collection.cp";

pub type SearchVisitor = fn (store: *const GraphStore, nodeIdx: usize, prevEdgeIdx: usize, prevNodeIdx: usize, depth: usize): bool;

pub struct SearchOptions {
    pub directed: bool = false,
    pub visit: SearchVisitor? = null,
    pub targetIdx: usize? = null,
}

pub struct SearchResult {
    pub path: Collection = Collection.empty(),
    pub found: usize? = null,
    pub visitedOrder: ManagedVec<usize> = ManagedVec<usize>.init(std.heap.page_allocator),
    pub depths: ManagedVec<usize> = ManagedVec<usize>.init(std.heap.page_allocator),
    pub parentNode: ManagedVec<usize> = ManagedVec<usize>.init(std.heap.page_allocator),
    pub parentEdge: ManagedVec<usize> = ManagedVec<usize>.init(std.heap.page_allocator),

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.path.deinit(allocator);
        _.visitedOrder.deinit();
        _.depths.deinit();
        _.parentNode.deinit();
        _.parentEdge.deinit();
    }

    /// Reconstruct shortest/discovery path from root to `goalIdx` (alternating nodes and edges).
    pub fn reconstructPath(allocator: std.mem.Allocator, goalIdx: usize): !Collection {
        let rev = ManagedVec<usize>.init(allocator);
        if (goalIdx >= _.parentNode.items.len) return Collection.empty();

        let cur = goalIdx;
        let guard: usize = 0;
        while (cur != NO_ELEM && guard < _.parentNode.items.len) {
            try rev.push(cur);
            const pe = _.parentEdge.items[cur];
            if (pe != NO_ELEM) {
                try rev.push(pe);
            }
            cur = _.parentNode.items[cur];
            guard += 1;
        }

        let out = Collection.empty();
        errdefer out.deinit(allocator);
        let i = rev.items.len;
        while (i > 0) {
            i -= 1;
            * = try out.addIndex(allocator, rev.items[i]);
        }
        return out;
    }
}

/// Breadth-First Search (BFS) starting from `rootsCol` within subgraph `scope`.
pub fn breadthFirstSearch(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    rootsCol: *const Collection,
    opts: SearchOptions,
): !SearchResult {
    const n = store.elements.items.len;
    let res = SearchResult{
        visitedOrder: ManagedVec<usize>.init(allocator),
        depths: ManagedVec<usize>.init(allocator),
        parentNode: ManagedVec<usize>.init(allocator),
        parentEdge: ManagedVec<usize>.init(allocator),
    };
    errdefer res.deinit(allocator);

    try res.depths.reserve(n);
    try res.parentNode.reserve(n);
    try res.parentEdge.reserve(n);
    let initI: usize = 0;
    while (initI < n) {
        res.depths.appendAssumeCapacity(std.math.maxInt(usize));
        res.parentNode.appendAssumeCapacity(NO_ELEM);
        res.parentEdge.appendAssumeCapacity(NO_ELEM);
        initI += 1;
    }

    let visited = try unsafe { allocator.alloc(bool, n) };
    defer { unsafe { allocator.free(visited); } }
    @memset(visited, false);

    let queue = ManagedVec<usize>.init(allocator);

    for (rIdx of rootsCol.ids.items) {
        if (rIdx >= n || store.elements.items[rIdx].removed || !store.elements.items[rIdx].isNode()) continue;
        if (!scope.contains(rIdx) || visited[rIdx]) continue;
        visited[rIdx] = true;
        res.depths.items[rIdx] = 0;
        try queue.push(rIdx);
    }

    let head: usize = 0;
    let visitIdx: usize = 0;
    while (head < queue.items.len) {
        const cur = queue.items[head];
        head += 1;
        const curDepth = res.depths.items[cur];
        const prevNode = res.parentNode.items[cur];
        const prevEdge = res.parentEdge.items[cur];

        if (prevEdge != NO_ELEM) {
            * = try res.path.addIndex(allocator, prevEdge);
        }
        * = try res.path.addIndex(allocator, cur);
        try res.visitedOrder.push(cur);
        visitIdx += 1;

        if (target := opts.targetIdx) {
            if (cur == target) {
                res.found = cur;
                return res;
            }
        }
        if (cb := opts.visit) {
            if (cb(store, cur, prevEdge, prevNode, curDepth)) {
                res.found = cur;
                return res;
            }
        }

        for (eIdx of store.elements.items[cur].incidentEdges.items) {
            const edge = &store.elements.items[eIdx];
            if (edge.removed || !scope.contains(eIdx)) continue;
            if (opts.directed && edge.sourceIdx != cur) continue;
            const nxt = if (edge.sourceIdx == cur) edge.targetIdx else edge.sourceIdx;
            if (nxt == NO_ELEM || store.elements.items[nxt].removed || !scope.contains(nxt)) continue;
            if (!visited[nxt]) {
                visited[nxt] = true;
                res.depths.items[nxt] = curDepth + 1;
                res.parentNode.items[nxt] = cur;
                res.parentEdge.items[nxt] = eIdx;
                try queue.push(nxt);
            }
        }
    }

    return res;
}

/// Depth-First Search (DFS) starting from `rootsCol` within subgraph `scope`.
pub fn depthFirstSearch(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    rootsCol: *const Collection,
    opts: SearchOptions,
): !SearchResult {
    const n = store.elements.items.len;
    let res = SearchResult{
        visitedOrder: ManagedVec<usize>.init(allocator),
        depths: ManagedVec<usize>.init(allocator),
        parentNode: ManagedVec<usize>.init(allocator),
        parentEdge: ManagedVec<usize>.init(allocator),
    };
    errdefer res.deinit(allocator);

    try res.depths.reserve(n);
    try res.parentNode.reserve(n);
    try res.parentEdge.reserve(n);
    let initI: usize = 0;
    while (initI < n) {
        res.depths.appendAssumeCapacity(std.math.maxInt(usize));
        res.parentNode.appendAssumeCapacity(NO_ELEM);
        res.parentEdge.appendAssumeCapacity(NO_ELEM);
        initI += 1;
    }

    let visited = try unsafe { allocator.alloc(bool, n) };
    defer { unsafe { allocator.free(visited); } }
    @memset(visited, false);

    let stack = ManagedVec<usize>.init(allocator);

    // Push roots in reverse order so first root is popped first
    let ri = rootsCol.ids.items.len;
    while (ri > 0) {
        ri -= 1;
        const rIdx = rootsCol.ids.items[ri];
        if (rIdx >= n || store.elements.items[rIdx].removed || !store.elements.items[rIdx].isNode()) continue;
        if (!scope.contains(rIdx)) continue;
        res.depths.items[rIdx] = 0;
        try stack.push(rIdx);
    }

    while (stack.items.len > 0) {
        const cur = stack.pop() orelse break;
        if (visited[cur]) continue;
        visited[cur] = true;

        const curDepth = res.depths.items[cur];
        const prevNode = res.parentNode.items[cur];
        const prevEdge = res.parentEdge.items[cur];

        if (prevEdge != NO_ELEM) {
            * = try res.path.addIndex(allocator, prevEdge);
        }
        * = try res.path.addIndex(allocator, cur);
        try res.visitedOrder.push(cur);

        if (target := opts.targetIdx) {
            if (cur == target) {
                res.found = cur;
                return res;
            }
        }
        if (cb := opts.visit) {
            if (cb(store, cur, prevEdge, prevNode, curDepth)) {
                res.found = cur;
                return res;
            }
        }

        const edges = store.elements.items[cur].incidentEdges.items;
        let ei = edges.len;
        while (ei > 0) {
            ei -= 1;
            const eIdx = edges[ei];
            const edge = &store.elements.items[eIdx];
            if (edge.removed || !scope.contains(eIdx)) continue;
            if (opts.directed && edge.sourceIdx != cur) continue;
            const nxt = if (edge.sourceIdx == cur) edge.targetIdx else edge.sourceIdx;
            if (nxt == NO_ELEM || store.elements.items[nxt].removed || !scope.contains(nxt)) continue;
            if (!visited[nxt]) {
                if (res.parentNode.items[nxt] == NO_ELEM && nxt != cur) {
                    res.parentNode.items[nxt] = cur;
                    res.parentEdge.items[nxt] = eIdx;
                    res.depths.items[nxt] = curDepth + 1;
                }
                try stack.push(nxt);
            }
        }
    }

    return res;
}

/// Topological sort using Kahn's algorithm. Returns ordered node indices and `hasCycle` flag.
pub struct TopologicalSortResult {
    pub order: ManagedVec<usize> = ManagedVec<usize>.init(std.heap.page_allocator),
    pub hasCycle: bool = false,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.order.deinit();
    }
}

pub fn topologicalSort(allocator: std.mem.Allocator, store: *const GraphStore, scope: *const Collection): !TopologicalSortResult {
    const n = store.elements.items.len;
    let res = TopologicalSortResult{ order: ManagedVec<usize>.init(allocator) };
    errdefer res.deinit(allocator);

    let indeg = try unsafe { allocator.alloc(usize, n) };
    defer { unsafe { allocator.free(indeg); } }
    @memset(indeg, 0);

    let nodeCount: usize = 0;
    for (idx of scope.ids.items) {
        if (idx >= n || store.elements.items[idx].removed) continue;
        const elem = &store.elements.items[idx];
        if (elem.isNode()) {
            nodeCount += 1;
        } else if (elem.isEdge()) {
            if (elem.sourceIdx != NO_ELEM && elem.targetIdx != NO_ELEM &&
                scope.contains(elem.sourceIdx) && scope.contains(elem.targetIdx)) {
                indeg[elem.targetIdx] += 1;
            }
        }
    }

    let queue = ManagedVec<usize>.init(allocator);

    for (idx of scope.ids.items) {
        if (idx < n && !store.elements.items[idx].removed && store.elements.items[idx].isNode()) {
            if (indeg[idx] == 0) try queue.push(idx);
        }
    }

    let head: usize = 0;
    while (head < queue.items.len) {
        const cur = queue.items[head];
        head += 1;
        try res.order.push(cur);

        for (eIdx of store.elements.items[cur].incidentEdges.items) {
            const edge = &store.elements.items[eIdx];
            if (edge.removed || !scope.contains(eIdx)) continue;
            if (edge.sourceIdx == cur && edge.targetIdx != NO_ELEM && scope.contains(edge.targetIdx)) {
                if (indeg[edge.targetIdx] > 0) {
                    indeg[edge.targetIdx] -= 1;
                    if (indeg[edge.targetIdx] == 0) {
                        try queue.push(edge.targetIdx);
                    }
                }
            }
        }
    }

    res.hasCycle = res.order.items.len < nodeCount;
    return res;
}

/// Check whether an undirected subgraph is bipartite (2-colorable) and return the two partitions.
pub struct BipartiteResult {
    pub isBipartite: bool = true,
    pub left: Collection = Collection.empty(),
    pub right: Collection = Collection.empty(),

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.left.deinit(allocator);
        _.right.deinit(allocator);
    }
}

pub fn checkBipartite(allocator: std.mem.Allocator, store: *const GraphStore, scope: *const Collection): !BipartiteResult {
    const n = store.elements.items.len;
    let res = BipartiteResult{};
    errdefer res.deinit(allocator);

    let color = try unsafe { allocator.alloc(i8, n) };
    defer { unsafe { allocator.free(color); } }
    @memset(color, -1);

    let queue = ManagedVec<usize>.init(allocator);

    for (idx of scope.ids.items) {
        if (idx >= n || store.elements.items[idx].removed || !store.elements.items[idx].isNode()) continue;
        if (color[idx] != -1) continue;

        color[idx] = 0;
        * = try res.left.addIndex(allocator, idx);
        queue.clearRetainingCapacity();
        try queue.push(idx);

        let head: usize = 0;
        while (head < queue.items.len) {
            const u = queue.items[head];
            head += 1;
            const nextColor: i8 = @as(i8, 1) - color[u];
            for (eIdx of store.elements.items[u].incidentEdges.items) {
                const edge = &store.elements.items[eIdx];
                if (edge.removed || !scope.contains(eIdx)) continue;
                const v = if (edge.sourceIdx == u) edge.targetIdx else edge.sourceIdx;
                if (v == NO_ELEM || !scope.contains(v)) continue;
                if (v == u) {
                    res.isBipartite = false;
                    return res;
                }
                if (color[v] == -1) {
                    color[v] = nextColor;
                    if (nextColor == 0) {
                        * = try res.left.addIndex(allocator, v);
                    } else {
                        * = try res.right.addIndex(allocator, v);
                    }
                    try queue.push(v);
                } else if (color[v] == color[u]) {
                    res.isBipartite = false;
                    return res;
                }
            }
        }
    }
    return res;
}

/// Detect whether the graph has a cycle (directed or undirected).
pub fn hasCycle(allocator: std.mem.Allocator, store: *const GraphStore, scope: *const Collection, directed: bool): !bool {
    if (directed) {
        let topo = try topologicalSort(allocator, store, scope);
        defer topo.deinit(allocator);
        return topo.hasCycle;
    }
    const n = store.elements.items.len;
    let visited = try unsafe { allocator.alloc(bool, n) };
    defer { unsafe { allocator.free(visited); } }
    @memset(visited, false);

    let parent = try unsafe { allocator.alloc(usize, n) };
    defer { unsafe { allocator.free(parent); } }
    @memset(parent, NO_ELEM);

    let queue = ManagedVec<usize>.init(allocator);

    for (idx of scope.ids.items) {
        if (idx >= n || store.elements.items[idx].removed || !store.elements.items[idx].isNode()) continue;
        if (visited[idx]) continue;
        visited[idx] = true;
        queue.clearRetainingCapacity();
        try queue.push(idx);
        let head: usize = 0;
        while (head < queue.items.len) {
            const u = queue.items[head];
            head += 1;
            for (eIdx of store.elements.items[u].incidentEdges.items) {
                const edge = &store.elements.items[eIdx];
                if (edge.removed || !scope.contains(eIdx)) continue;
                if (edge.isLoop()) return true;
                const v = if (edge.sourceIdx == u) edge.targetIdx else edge.sourceIdx;
                if (v == NO_ELEM || !scope.contains(v)) continue;
                if (!visited[v]) {
                    visited[v] = true;
                    parent[v] = u;
                    try queue.push(v);
                } else if (parent[u] != v) {
                    return true;
                }
            }
        }
    }
    return false;
}
