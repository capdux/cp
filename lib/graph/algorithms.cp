// Source: cp/lib/graph/algorithms.cp (Dijkstra, Tarjan SCC, Topological Sort, Kruskal MST & PageRank)
// Production-grade graph algorithms for shortest-path routing, DAG dependency ordering,
// strongly connected components, minimum spanning trees, and GraphRAG PageRank centrality.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { GraphError, GraphEdge, Graph } from "./graph.cp";

const UNVISITED: usize = std.math.maxInt(usize);

/// Owned shortest-path computation result returned by `GraphAlgo.dijkstra`.
pub struct ShortestPathResult {
    alloc: std.mem.Allocator = undefined,
    found: bool = false,
    total_cost: f64 = 0.0,
    path: []string = [],

    /// Releases the owned `path` strings and backing slice.
    pub fn deinit(*_) {
        unsafe {
            for (seg of _.path) {
                _.alloc.free(seg);
            }
            if (_.path.len > 0) {
                _.alloc.free(_.path);
            }
        }
        _.path = [];
        _.found = false;
        _.total_cost = 0.0;
    }
}

/// Owned Tarjan Strongly Connected Components result returned by `GraphAlgo.tarjanScc`.
pub struct SccResult {
    alloc: std.mem.Allocator = undefined,
    components: [][]string = [],

    /// Releases each component slice and the outer `components` array.
    pub fn deinit(*_) {
        unsafe {
            for (comp of _.components) {
                if (comp.len > 0) {
                    _.alloc.free(comp);
                }
            }
            if (_.components.len > 0) {
                _.alloc.free(_.components);
            }
        }
        _.components = [];
    }

    /// Returns the number of strongly connected components discovered.
    pub fn count(): usize {
        return _.components.len;
    }
}

/// Single undirected edge included in a Minimum Spanning Tree.
pub struct MstEdge {
    from: string = "",
    to: string = "",
    weight: f64 = 0.0,
    label: string = "",
}

/// Owned Kruskal Minimum Spanning Tree result returned by `GraphAlgo.kruskalMst`.
pub struct MstResult {
    alloc: std.mem.Allocator = undefined,
    total_weight: f64 = 0.0,
    edges: []MstEdge = [],

    /// Releases the MST edge slice.
    pub fn deinit(*_) {
        if (_.edges.len > 0) {
            unsafe {
                _.alloc.free(_.edges);
            }
        }
        _.edges = [];
        _.total_weight = 0.0;
    }
}

/// Node centrality score entry returned by `GraphAlgo.pageRank` in descending score order.
pub struct PageRankEntry {
    id: string = "",
    score: f64 = 0.0,
}

struct HeapItem {
    dist: f64 = 0.0,
    node: usize = 0,
}

fn heapLess(a: HeapItem, b: HeapItem): bool {
    if (a.dist != b.dist) return a.dist < b.dist;
    return a.node < b.node;
}

fn heapPush(heap: *ManagedVec<HeapItem>, item: HeapItem): void ! GraphError {
    heap.push(item) catch return GraphError.OutOfMemory;
    let idx = heap.items.len - 1;
    while (idx > 0) {
        const parent = (idx - 1) / 2;
        if (!heapLess(heap.items[idx], heap.items[parent])) break;
        const tmp = heap.items[idx];
        heap.items[idx] = heap.items[parent];
        heap.items[parent] = tmp;
        idx = parent;
    }
}

fn heapPop(heap: *ManagedVec<HeapItem>): HeapItem {
    const top = heap.items[0];
    const last = heap.pop().?;
    if (heap.items.len > 0) {
        heap.items[0] = last;
        let idx: usize = 0;
        const n = heap.items.len;
        while (true) {
            const left = idx * 2 + 1;
            if (left >= n) break;
            const right = left + 1;
            let best = left;
            if (right < n && heapLess(heap.items[right], heap.items[left])) {
                best = right;
            }
            if (!heapLess(heap.items[best], heap.items[idx])) break;
            const tmp = heap.items[idx];
            heap.items[idx] = heap.items[best];
            heap.items[best] = tmp;
            idx = best;
        }
    }
    return top;
}

struct TarjanFrame {
    u: usize = 0,
    edge_idx: usize = 0,
}

struct CandidateEdge {
    u: usize = 0,
    v: usize = 0,
    weight: f64 = 0.0,
    label: string = "",
}

fn candidateEdgeLess(a: CandidateEdge, b: CandidateEdge): bool {
    if (a.weight != b.weight) return a.weight < b.weight;
    if (a.u != b.u) return a.u < b.u;
    return a.v < b.v;
}

fn siftDownMaxEdge(items: []CandidateEdge, start: usize, len: usize) {
    let idx = start;
    while (true) {
        const left = idx * 2 + 1;
        if (left >= len) break;
        const right = left + 1;
        let largest = left;
        if (right < len && candidateEdgeLess(items[largest], items[right])) {
            largest = right;
        }
        if (!candidateEdgeLess(items[idx], items[largest])) break;
        const tmp = items[idx];
        items[idx] = items[largest];
        items[largest] = tmp;
        idx = largest;
    }
}

fn sortCandidateEdges(items: []CandidateEdge) {
    if (items.len <= 1) return;
    const n = items.len;
    let i: usize = n / 2;
    while (i > 0) {
        i -= 1;
        siftDownMaxEdge(items, i, n);
    }
    let end: usize = n;
    while (end > 1) {
        end -= 1;
        const tmp = items[0];
        items[0] = items[end];
        items[end] = tmp;
        siftDownMaxEdge(items, 0, end);
    }
}

fn dsuFind(parent: []usize, x_in: usize): usize {
    let x = x_in;
    while (parent[x] != x) {
        parent[x] = parent[parent[x]];
        x = parent[x];
    }
    let cur = x_in;
    while (parent[cur] != x) {
        const next_p = parent[cur];
        parent[cur] = x;
        cur = next_p;
    }
    return x;
}

fn dsuUnite(parent: []usize, rank: []usize, a: usize, b: usize): bool {
    const ra = dsuFind(parent, a);
    const rb = dsuFind(parent, b);
    if (ra == rb) return false;
    if (rank[ra] < rank[rb]) {
        parent[ra] = rb;
    } else if (rank[ra] > rank[rb]) {
        parent[rb] = ra;
    } else {
        parent[rb] = ra;
        rank[ra] += 1;
    }
    return true;
}

fn pageRankBetterDesc(a: PageRankEntry, b: PageRankEntry): bool {
    if (a.score != b.score) return a.score > b.score;
    return std.mem.order(u8, a.id, b.id) == .lt;
}

fn siftDownWorstPageRank(items: []PageRankEntry, start: usize, len: usize) {
    let idx = start;
    while (true) {
        const left = idx * 2 + 1;
        if (left >= len) break;
        const right = left + 1;
        let worst = left;
        if (right < len && pageRankBetterDesc(items[worst], items[right])) {
            worst = right;
        }
        if (!pageRankBetterDesc(items[idx], items[worst])) break;
        const tmp = items[idx];
        items[idx] = items[worst];
        items[worst] = tmp;
        idx = worst;
    }
}

fn sortPageRankDesc(items: []PageRankEntry) {
    if (items.len <= 1) return;
    const n = items.len;
    let i: usize = n / 2;
    while (i > 0) {
        i -= 1;
        siftDownWorstPageRank(items, i, n);
    }
    let end: usize = n;
    while (end > 1) {
        end -= 1;
        const tmp = items[0];
        items[0] = items[end];
        items[end] = tmp;
        siftDownWorstPageRank(items, 0, end);
    }
}

/// Static namespace providing core graph algorithms over `Graph`.
pub static struct GraphAlgo {
    /// Computes the shortest path from `start` to `goal` using Dijkstra's algorithm
    /// with a binary min-heap. Rejects any negative or NaN edge weight with
    /// `GraphError.NegativeWeight`, and missing endpoints with `GraphError.NodeNotFound`.
    static fn dijkstra(
        alloc: std.mem.Allocator,
        g: Graph,
        start: string,
        goal: string,
    ): ShortestPathResult ! GraphError {
        const opt_start = g.findNode(start);
        if (opt_start == null) return GraphError.NodeNotFound;
        const start_idx = opt_start.?;
        const opt_goal = g.findNode(goal);
        if (opt_goal == null) return GraphError.NodeNotFound;
        const goal_idx = opt_goal.?;

        const n = g.nodeCount();
        let ni: usize = 0;
        while (ni < n) : (ni += 1) {
            for (e of g.neighborsAt(ni)) {
                if (e.weight < 0.0 || std.math.isNan(e.weight)) {
                    return GraphError.NegativeWeight;
                }
            }
        }

        const pos_inf = std.math.inf(f64);
        let dist = ManagedVec<f64>.init(alloc);
        defer dist.deinit();
        dist.reserve(n) catch return GraphError.OutOfMemory;
        let prev = ManagedVec<usize>.init(alloc);
        defer prev.deinit();
        prev.reserve(n) catch return GraphError.OutOfMemory;

        let di: usize = 0;
        while (di < n) : (di += 1) {
            dist.appendAssumeCapacity(pos_inf);
            prev.appendAssumeCapacity(UNVISITED);
        }
        dist.items[start_idx] = 0.0;

        let pq = ManagedVec<HeapItem>.init(alloc);
        defer pq.deinit();
        heapPush(&pq, HeapItem{ dist: 0.0, node: start_idx })?;

        while (pq.items.len > 0) {
            const top = heapPop(&pq);
            if (top.dist > dist.items[top.node]) continue;
            if (top.node == goal_idx) break;

            for (e of g.neighborsAt(top.node)) {
                const nd = top.dist + e.weight;
                if (nd < dist.items[e.to]) {
                    dist.items[e.to] = nd;
                    prev.items[e.to] = top.node;
                    heapPush(&pq, HeapItem{ dist: nd, node: e.to })?;
                }
            }
        }

        if (std.math.isInf(dist.items[goal_idx])) {
            return ShortestPathResult{
                alloc: alloc,
                found: false,
                total_cost: 0.0,
                path: [],
            };
        }

        let rev_indices = ManagedVec<usize>.init(alloc);
        defer rev_indices.deinit();

        let cur = goal_idx;
        while (true) {
            rev_indices.push(cur) catch return GraphError.OutOfMemory;
            if (cur == start_idx) break;
            cur = prev.items[cur];
            if (cur == UNVISITED) break;
        }

        const path_len = rev_indices.items.len;
        let path_out = unsafe { alloc.alloc(string, path_len) } catch return GraphError.OutOfMemory;
        let filled: usize = 0;
        errdefer {
            unsafe {
                let fk: usize = 0;
                while (fk < filled) : (fk += 1) {
                    alloc.free(path_out[fk]);
                }
                alloc.free(path_out);
            }
        }

        let k: usize = 0;
        while (k < path_len) : (k += 1) {
            const node_idx = rev_indices.items[path_len - 1 - k];
            const node_str = g.nodeId(node_idx).?;
            const duped = unsafe { alloc.dupe(u8, node_str) } catch return GraphError.OutOfMemory;
            path_out[k] = duped;
            filled += 1;
        }

        return ShortestPathResult{
            alloc: alloc,
            found: true,
            total_cost: dist.items[goal_idx],
            path: path_out,
        };
    }

    /// Computes a topological ordering of all vertices using Kahn's algorithm.
    /// Returns `GraphError.CycleDetected` if the graph contains any cycle.
    /// Caller must free the returned slice via `alloc.free(order)`.
    static fn topologicalSort(alloc: std.mem.Allocator, g: Graph): ([]string) ! GraphError {
        const n = g.nodeCount();
        if (n == 0) {
            return unsafe { alloc.alloc(string, 0) } catch return GraphError.OutOfMemory;
        }

        let in_degree = ManagedVec<usize>.init(alloc);
        defer in_degree.deinit();
        in_degree.reserve(n) catch return GraphError.OutOfMemory;
        let di: usize = 0;
        while (di < n) : (di += 1) {
            in_degree.appendAssumeCapacity(0);
        }

        let u_idx: usize = 0;
        while (u_idx < n) : (u_idx += 1) {
            for (e of g.neighborsAt(u_idx)) {
                in_degree.items[e.to] += 1;
            }
        }

        let queue = ManagedVec<usize>.init(alloc);
        defer queue.deinit();
        let q_idx: usize = 0;
        while (q_idx < n) : (q_idx += 1) {
            if (in_degree.items[q_idx] == 0) {
                queue.push(q_idx) catch return GraphError.OutOfMemory;
            }
        }

        let order = ManagedVec<string>.init(alloc);
        defer order.deinit();

        let head: usize = 0;
        while (head < queue.items.len) {
            const u = queue.items[head];
            head += 1;
            order.push(g.nodeId(u).?) catch return GraphError.OutOfMemory;

            for (e of g.neighborsAt(u)) {
                in_degree.items[e.to] -= 1;
                if (in_degree.items[e.to] == 0) {
                    queue.push(e.to) catch return GraphError.OutOfMemory;
                }
            }
        }

        if (order.items.len != n) {
            return GraphError.CycleDetected;
        }

        return unsafe { alloc.dupe(string, order.asSlice()) } catch return GraphError.OutOfMemory;
    }

    /// Decomposes the graph into Strongly Connected Components in O(V + E) linear time
    /// using an iterative Tarjan's algorithm (immune to call-stack overflow).
    static fn tarjanScc(alloc: std.mem.Allocator, g: Graph): SccResult ! GraphError {
        const n = g.nodeCount();
        if (n == 0) {
            return SccResult{ alloc: alloc, components: [] };
        }

        let indices = ManagedVec<usize>.init(alloc);
        defer indices.deinit();
        indices.reserve(n) catch return GraphError.OutOfMemory;
        let lowlink = ManagedVec<usize>.init(alloc);
        defer lowlink.deinit();
        lowlink.reserve(n) catch return GraphError.OutOfMemory;
        let on_stack = ManagedVec<bool>.init(alloc);
        defer on_stack.deinit();
        on_stack.reserve(n) catch return GraphError.OutOfMemory;

        let ti: usize = 0;
        while (ti < n) : (ti += 1) {
            indices.appendAssumeCapacity(UNVISITED);
            lowlink.appendAssumeCapacity(0);
            on_stack.appendAssumeCapacity(false);
        }

        let tarjan_stack = ManagedVec<usize>.init(alloc);
        defer tarjan_stack.deinit();
        let call_stack = ManagedVec<TarjanFrame>.init(alloc);
        defer call_stack.deinit();

        let comps = ManagedVec<[]string>.init(alloc);
        errdefer {
            unsafe {
                for (c of comps.items) {
                    if (c.len > 0) alloc.free(c);
                }
            }
            comps.deinit();
        }

        let index_counter: usize = 0;

        let root: usize = 0;
        while (root < n) : (root += 1) {
            if (indices.items[root] != UNVISITED) continue;

            indices.items[root] = index_counter;
            lowlink.items[root] = index_counter;
            index_counter += 1;
            on_stack.items[root] = true;
            tarjan_stack.push(root) catch return GraphError.OutOfMemory;
            call_stack.push(TarjanFrame{ u: root, edge_idx: 0 }) catch return GraphError.OutOfMemory;

            while (call_stack.items.len > 0) {
                const top_idx = call_stack.items.len - 1;
                const u = call_stack.items[top_idx].u;
                const ei = call_stack.items[top_idx].edge_idx;
                const edges = g.neighborsAt(u);

                if (ei < edges.len) {
                    call_stack.items[top_idx].edge_idx = ei + 1;
                    const v = edges[ei].to;
                    if (indices.items[v] == UNVISITED) {
                        indices.items[v] = index_counter;
                        lowlink.items[v] = index_counter;
                        index_counter += 1;
                        on_stack.items[v] = true;
                        tarjan_stack.push(v) catch return GraphError.OutOfMemory;
                        call_stack.push(TarjanFrame{ u: v, edge_idx: 0 }) catch return GraphError.OutOfMemory;
                    } else if (on_stack.items[v]) {
                        if (indices.items[v] < lowlink.items[u]) {
                            lowlink.items[u] = indices.items[v];
                        }
                    }
                } else {
                    * = call_stack.pop();
                    if (call_stack.items.len > 0) {
                        const p = call_stack.items[call_stack.items.len - 1].u;
                        if (lowlink.items[u] < lowlink.items[p]) {
                            lowlink.items[p] = lowlink.items[u];
                        }
                    }

                    if (lowlink.items[u] == indices.items[u]) {
                        let comp = ManagedVec<string>.init(alloc);
                        defer comp.deinit();

                        while (true) {
                            const w = tarjan_stack.pop().?;
                            on_stack.items[w] = false;
                            comp.push(g.nodeId(w).?) catch return GraphError.OutOfMemory;
                            if (w == u) break;
                        }

                        const owned_comp = unsafe { alloc.dupe(string, comp.asSlice()) } catch return GraphError.OutOfMemory;
                        comps.push(owned_comp) catch {
                            unsafe {
                                alloc.free(owned_comp);
                            }
                            return GraphError.OutOfMemory;
                        };
                    }
                }
            }
        }

        const owned_comps = unsafe { alloc.dupe([]string, comps.asSlice()) } catch return GraphError.OutOfMemory;
        comps.clear();
        comps.deinit();
        return SccResult{
            alloc: alloc,
            components: owned_comps,
        };
    }

    /// Computes a Minimum Spanning Tree (or forest if disconnected) using Kruskal's algorithm
    /// backed by Disjoint-Set Union (DSU) with path compression and union by rank.
    static fn kruskalMst(alloc: std.mem.Allocator, g: Graph): MstResult ! GraphError {
        const n = g.nodeCount();
        if (n <= 1) {
            return MstResult{ alloc: alloc, total_weight: 0.0, edges: [] };
        }

        let candidates = ManagedVec<CandidateEdge>.init(alloc);
        defer candidates.deinit();

        const is_dir = g.isDirected();
        let u: usize = 0;
        while (u < n) : (u += 1) {
            for (e of g.neighborsAt(u)) {
                if (u == e.to) continue;
                if (!is_dir && u > e.to) continue;
                candidates.push(CandidateEdge{
                    u: u,
                    v: e.to,
                    weight: e.weight,
                    label: e.label,
                }) catch return GraphError.OutOfMemory;
            }
        }

        sortCandidateEdges(candidates.asMutSlice());

        let parent = ManagedVec<usize>.init(alloc);
        defer parent.deinit();
        parent.reserve(n) catch return GraphError.OutOfMemory;
        let rank = ManagedVec<usize>.init(alloc);
        defer rank.deinit();
        rank.reserve(n) catch return GraphError.OutOfMemory;
        let di: usize = 0;
        while (di < n) : (di += 1) {
            parent.appendAssumeCapacity(di);
            rank.appendAssumeCapacity(0);
        }

        let mst_edges = ManagedVec<MstEdge>.init(alloc);
        defer mst_edges.deinit();

        let total_w: f64 = 0.0;
        for (cand of candidates.items) {
            if (dsuUnite(parent.asMutSlice(), rank.asMutSlice(), cand.u, cand.v)) {
                mst_edges.push(MstEdge{
                    from: g.nodeId(cand.u).?,
                    to: g.nodeId(cand.v).?,
                    weight: cand.weight,
                    label: cand.label,
                }) catch return GraphError.OutOfMemory;
                total_w += cand.weight;
                if (mst_edges.items.len == n - 1) break;
            }
        }

        return MstResult{
            alloc: alloc,
            total_weight: total_w,
            edges: unsafe { alloc.dupe(MstEdge, mst_edges.asSlice()) } catch return GraphError.OutOfMemory,
        };
    }

    /// Computes PageRank centrality scores over `iterations` power iterations with
    /// damping factor `damping` (redistributing dangling-node probability mass), and
    /// returns entries sorted descending by score for GraphRAG importance ranking.
    /// Caller must free the returned slice via `alloc.free(entries)`.
    static fn pageRank(
        alloc: std.mem.Allocator,
        g: Graph,
        damping: f64 = 0.85,
        iterations: usize = 20,
    ): ([]PageRankEntry) ! GraphError {
        const n = g.nodeCount();
        if (n == 0) {
            return unsafe { alloc.alloc(PageRankEntry, 0) } catch return GraphError.OutOfMemory;
        }

        let cur_rank = ManagedVec<f64>.init(alloc);
        defer cur_rank.deinit();
        cur_rank.reserve(n) catch return GraphError.OutOfMemory;
        let next_rank = ManagedVec<f64>.init(alloc);
        defer next_rank.deinit();
        next_rank.reserve(n) catch return GraphError.OutOfMemory;

        const n_f = n as f64;
        const init_val = 1.0 / n_f;
        let i_init: usize = 0;
        while (i_init < n) : (i_init += 1) {
            cur_rank.appendAssumeCapacity(init_val);
            next_rank.appendAssumeCapacity(0.0);
        }

        let iter: usize = 0;
        while (iter < iterations) : (iter += 1) {
            let dangling_sum: f64 = 0.0;
            let u_d: usize = 0;
            while (u_d < n) : (u_d += 1) {
                if (g.neighborsAt(u_d).len == 0) {
                    dangling_sum += cur_rank.items[u_d];
                }
            }

            const base = (1.0 - damping + damping * dangling_sum) / n_f;
            let i_base: usize = 0;
            while (i_base < n) : (i_base += 1) {
                next_rank.items[i_base] = base;
            }

            let u: usize = 0;
            while (u < n) : (u += 1) {
                const edges = g.neighborsAt(u);
                if (edges.len > 0) {
                    const contrib = damping * cur_rank.items[u] / (edges.len as f64);
                    for (e of edges) {
                        next_rank.items[e.to] += contrib;
                    }
                }
            }

            let i_copy: usize = 0;
            while (i_copy < n) : (i_copy += 1) {
                cur_rank.items[i_copy] = next_rank.items[i_copy];
            }
        }

        let out = unsafe { alloc.alloc(PageRankEntry, n) } catch return GraphError.OutOfMemory;
        let i_out: usize = 0;
        while (i_out < n) : (i_out += 1) {
            out[i_out] = PageRankEntry{
                id: g.nodeId(i_out).?,
                score: cur_rank.items[i_out],
            };
        }
        sortPageRankDesc(out);
        return out;
    }
}
