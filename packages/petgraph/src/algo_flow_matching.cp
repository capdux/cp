// Source: crates.io/petgraph (https://github.com/petgraph/petgraph)
// Maximum flow, matching, minimum spanning tree, and graph coloring algorithms
// (petgraph::algo::{ford_fulkerson, dinic, matching, min_spanning_tree, coloring}).

import { MinScored, MinHeap, FixedBitSet } from "./core.cp";
import { AdjView } from "./visit_traits.cp";
import { UnionFind } from "./unionfind.cp";
import { ALGO_INF_F64 } from "./algo_measures.cp";

const FEATURE_STD: bool = true;

/// Result of maximum-flow algorithms (`ford_fulkerson` and `dinic`).
@[Clone, Debug]
pub struct MaxFlowResult {
    /// Total maximum flow value from `source` to `sink`.
    pub max_flow: f64;
    /// Flattened `n * n` flow matrix (`flow[u * n + v]`).
    pub flow_matrix: []f64;
    /// Number of nodes `n`.
    pub n: usize;

    /// Query the net flow assigned to edge `(u, v)`.
    pub fn edge_flow(u: usize, v: usize): f64 {
        if (u >= _.n || v >= _.n) {
            return 0.0;
        }
        return _.flow_matrix[u * _.n + v];
    }
}

/// Maximum flow using Ford-Fulkerson with Edmonds-Karp BFS augmenting paths
/// (`petgraph::algo::ford_fulkerson`).
///
/// Edge weights in `g` represent non-negative edge capacities.
/// Computes in **O(|V| * |E|^2)** time.
pub fn ford_fulkerson(g: AdjView, source: usize, sink: usize): MaxFlowResult {
    let n = g.node_bound_val;
    let total = n * n;
    let cap: []f64 = [];
    let flow: []f64 = [];
    let i: usize = 0;
    while (i < total) {
        cap.push(0.0);
        flow.push(0.0);
        i += 1;
    }

    let u: usize = 0;
    while (u < n) {
        let nbrs = g.neighbors(u);
        let j: usize = 0;
        while (j < nbrs.len) {
            let v = nbrs[j];
            if (v < n) {
                let w: f64 = 1.0;
                if (j < g.weights[u].len) {
                    w = g.weights[u][j];
                }
                if (w > 0.0) {
                    cap[u * n + v] += w;
                }
            }
            j += 1;
        }
        u += 1;
    }

    if (source >= n || sink >= n || source == sink) {
        return MaxFlowResult{ max_flow: 0.0, flow_matrix: flow, n: n };
    }

    let max_flow: f64 = 0.0;
    while (true) {
        // BFS in residual network to find shortest augmenting path.
        let parent: []usize? = [];
        let k: usize = 0;
        while (k < n) {
            parent.push(null);
            k += 1;
        }
        let visited = FixedBitSet.with_capacity(n);
        * = visited.put(source);
        let queue: []usize = [];
        let q_head: usize = 0;
        queue.push(source);

        let found = false;
        while (q_head < queue.len && !found) {
            let cur = queue[q_head];
            q_head += 1;
            let nxt: usize = 0;
            while (nxt < n) {
                if (!visited.contains(nxt)) {
                    let residual = cap[cur * n + nxt] - flow[cur * n + nxt];
                    if (residual > 1.0e-12) {
                        * = visited.put(nxt);
                        parent[nxt] = cur;
                        if (nxt == sink) {
                            found = true;
                            break;
                        }
                        queue.push(nxt);
                    }
                }
                nxt += 1;
            }
        }

        if (!found) {
            break;
        }

        // Compute bottleneck residual capacity along path.
        let bottleneck = ALGO_INF_F64;
        let v = sink;
        while (v != source) {
            if (p := parent[v]) {
                let res = cap[p * n + v] - flow[p * n + v];
                if (res < bottleneck) {
                    bottleneck = res;
                }
                v = p;
            } else {
                break;
            }
        }

        // Augment flow along the path and reverse residual edges.
        let v2 = sink;
        while (v2 != source) {
            if (p := parent[v2]) {
                flow[p * n + v2] += bottleneck;
                flow[v2 * n + p] -= bottleneck;
                v2 = p;
            } else {
                break;
            }
        }
        max_flow += bottleneck;
    }

    return MaxFlowResult{ max_flow: max_flow, flow_matrix: flow, n: n };
}

/// Residual edge for Dinic's maximum flow algorithm.
@[Copy, Clone, Debug]
pub struct DinicEdge {
    /// Target vertex.
    pub to: usize;
    /// Index of the reverse edge in `adj[to]`.
    pub rev: usize;
    /// Remaining residual capacity.
    pub cap: f64;
}

/// Dinic's maximum flow solver (**O(|V|^2 * |E|)**) (`algo::dinic`).
@[Clone, Debug]
pub struct DinicSolver {
    /// Number of vertices.
    pub n: usize;
    /// Residual adjacency lists.
    pub adj: [][]DinicEdge;
    /// BFS level array (`-1` = unreachable).
    pub level: []i64;
    /// Current-arc iterator index per vertex.
    pub ptr: []usize;

    /// Construct a `DinicSolver` from a weighted `AdjView`.
    pub static fn from_adj_view(g: AdjView): DinicSolver {
        let n = g.node_bound_val;
        let adj: [][]DinicEdge = [];
        let lvl: []i64 = [];
        let pt: []usize = [];
        let i: usize = 0;
        while (i < n) {
            adj.push([]);
            lvl.push(-1);
            pt.push(0);
            i += 1;
        }
        let solver = DinicSolver{ n: n, adj: adj, level: lvl, ptr: pt };
        let u: usize = 0;
        while (u < n) {
            let nbrs = g.neighbors(u);
            let j: usize = 0;
            while (j < nbrs.len) {
                let v = nbrs[j];
                if (v < n) {
                    let w: f64 = 1.0;
                    if (j < g.weights[u].len) {
                        w = g.weights[u][j];
                    }
                    if (w > 0.0) {
                        solver.add_edge(u, v, w);
                    }
                }
                j += 1;
            }
            u += 1;
        }
        return solver;
    }

    /// Add a directed capacity edge `(u -> v, cap)` with its zero-capacity reverse edge.
    pub fn add_edge(*_, u: usize, v: usize, c: f64) {
        let rev_u = _.adj[v].len;
        let rev_v = _.adj[u].len;
        _.adj[u].push(DinicEdge{ to: v, rev: rev_u, cap: c });
        _.adj[v].push(DinicEdge{ to: u, rev: rev_v, cap: 0.0 });
    }

    /// Build BFS level graph from `s` to `t`. Returns `true` if `t` is reachable.
    fn bfs(*_, s: usize, t: usize): bool {
        let i: usize = 0;
        while (i < _.n) {
            _.level[i] = -1;
            i += 1;
        }
        _.level[s] = 0;
        let queue: []usize = [];
        let q_head: usize = 0;
        queue.push(s);
        while (q_head < queue.len) {
            let u = queue[q_head];
            q_head += 1;
            let j: usize = 0;
            while (j < _.adj[u].len) {
                let e = _.adj[u][j];
                if (e.cap > 1.0e-12 && _.level[e.to] < 0) {
                    _.level[e.to] = _.level[u] + 1;
                    queue.push(e.to);
                }
                j += 1;
            }
        }
        return _.level[t] >= 0;
    }

    /// Push blocking flow along level-graph edges using current-arc optimization.
    fn dfs(*_, u: usize, t: usize, pushed: f64): f64 {
        if (pushed <= 1.0e-12 || u == t) {
            return pushed;
        }
        while (_.ptr[u] < _.adj[u].len) {
            let cid = _.ptr[u];
            let e = _.adj[u][cid];
            if (_.level[e.to] == _.level[u] + 1 && e.cap > 1.0e-12) {
                let next_push = pushed;
                if (e.cap < next_push) {
                    next_push = e.cap;
                }
                let tr = _.dfs(e.to, t, next_push);
                if (tr > 1.0e-12) {
                    _.adj[u][cid].cap -= tr;
                    _.adj[e.to][e.rev].cap += tr;
                    return tr;
                }
            }
            _.ptr[u] += 1;
        }
        return 0.0;
    }

    /// Compute the maximum flow from `s` to `t`.
    pub fn max_flow(*_, s: usize, t: usize): f64 {
        if (s >= _.n || t >= _.n || s == t) {
            return 0.0;
        }
        let total_flow: f64 = 0.0;
        while (_.bfs(s, t)) {
            let i: usize = 0;
            while (i < _.n) {
                _.ptr[i] = 0;
                i += 1;
            }
            while (true) {
                let pushed = _.dfs(s, t, ALGO_INF_F64);
                if (pushed <= 1.0e-12) {
                    break;
                }
                total_flow += pushed;
            }
        }
        return total_flow;
    }
}

/// Compute maximum flow from `source` to `sink` using Dinic's algorithm (`petgraph::algo::dinic`).
pub fn dinic(g: AdjView, source: usize, sink: usize): f64 {
    let solver = DinicSolver.from_adj_view(g);
    return solver.max_flow(source, sink);
}

/// Matched edge pair `(u, v)` returned by matching algorithms.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct MatchedPair {
    /// First endpoint.
    pub u: usize;
    /// Second endpoint.
    pub v: usize;
}

/// Result of graph matching algorithms (`petgraph::algo::Matching`).
@[Clone, Debug]
pub struct Matching {
    /// `mate[u]` = matched partner of `u`, or `null` if unmatched.
    pub mate: []usize?;
    /// Number of matched edges.
    pub matched_edge_count: usize = 0;

    /// Return `true` if edge `(u, v)` is part of the matching.
    pub fn contains_edge(u: usize, v: usize): bool {
        if (u >= _.mate.len) {
            return false;
        }
        if (m := _.mate[u]) {
            return m == v;
        }
        return false;
    }

    /// Return `true` if node `u` is matched.
    pub fn contains_node(u: usize): bool {
        if (u >= _.mate.len) {
            return false;
        }
        return _.mate[u] != null;
    }

    /// Return the mate of node `u`, or `null` if unmatched.
    pub fn mate_of(u: usize): usize? {
        if (u >= _.mate.len) {
            return null;
        }
        return _.mate[u];
    }

    /// Return the number of matched edges.
    pub fn len(): usize {
        return _.matched_edge_count;
    }

    /// Return `true` if no edges are matched.
    pub fn is_empty(): bool {
        return _.matched_edge_count == 0;
    }

    /// Return all matched edges `(u, v)` with `u < v`.
    pub fn edges(): []MatchedPair {
        let out: []MatchedPair = [];
        let u: usize = 0;
        while (u < _.mate.len) {
            if (v := _.mate[u]) {
                if (u < v) {
                    out.push(MatchedPair{ u: u, v: v });
                }
            }
            u += 1;
        }
        return out;
    }
}

/// Compute a greedy maximal matching on an undirected graph (`petgraph::algo::greedy_matching`).
///
/// Runs in **O(|V| + |E|)** time and guarantees at least half the cardinality of a maximum matching.
pub fn greedy_matching(g: AdjView): Matching {
    let n = g.node_bound_val;
    let mate: []usize? = [];
    let i: usize = 0;
    while (i < n) {
        mate.push(null);
        i += 1;
    }
    let count: usize = 0;
    let u: usize = 0;
    while (u < n) {
        if (mate[u] == null) {
            let nbrs = g.neighbors(u);
            let j: usize = 0;
            while (j < nbrs.len) {
                let v = nbrs[j];
                if (v < n && v != u && mate[v] == null) {
                    mate[u] = v;
                    mate[v] = u;
                    count += 1;
                    break;
                }
                j += 1;
            }
        }
        u += 1;
    }
    return Matching{ mate: mate, matched_edge_count: count };
}

/// Internal augmenting-path DFS helper for `maximum_matching`.
fn matching_augment(
    g: AdjView,
    u: usize,
    mate: *[]usize?,
    visited: *FixedBitSet
): bool {
    let nbrs = g.neighbors(u);
    let i: usize = 0;
    while (i < nbrs.len) {
        let v = nbrs[i];
        if (v != u && v < mate.len && !visited.contains(v)) {
            * = visited.put(v);
            let mv_opt = mate[v];
            if (mv_opt == null) {
                mate[u] = v;
                mate[v] = u;
                return true;
            }
            if (mv := mv_opt) {
                if (mv != u && matching_augment(g, mv, mate, visited)) {
                    mate[u] = v;
                    mate[v] = u;
                    return true;
                }
            }
        }
        i += 1;
    }
    return false;
}

/// Compute a maximum cardinality matching (`petgraph::algo::maximum_matching`).
///
/// Initializes with `greedy_matching` and repeatedly augments along alternating paths.
pub fn maximum_matching(g: AdjView): Matching {
    let m = greedy_matching(g);
    let n = g.node_bound_val;
    let u: usize = 0;
    while (u < n) {
        if (m.mate[u] == null) {
            let visited = FixedBitSet.with_capacity(n);
            * = visited.put(u);
            if (matching_augment(g, u, &m.mate, &visited)) {
                m.matched_edge_count += 1;
            }
        }
        u += 1;
    }
    return m;
}

/// An edge in a minimum spanning tree (`algo::min_spanning_tree`).
@[Copy, Clone, Debug, PartialEq]
pub struct MstEdge {
    /// Source node index.
    pub source: usize;
    /// Target node index.
    pub target: usize;
    /// Edge weight.
    pub weight: f64;
}

/// Compute a minimum spanning forest using Kruskal's algorithm (`petgraph::algo::min_spanning_tree`).
///
/// Uses `MinHeap` and `UnionFind` to select minimum-weight cycle-free edges in **O(|E| log |E|)** time.
pub fn min_spanning_tree(g: AdjView): []MstEdge {
    let n = g.node_bound_val;
    let uf = UnionFind.new(n);
    let heap = MinHeap<f64, MstEdge>.new();

    let u: usize = 0;
    while (u < n) {
        let nbrs = g.neighbors(u);
        let j: usize = 0;
        while (j < nbrs.len) {
            let v = nbrs[j];
            if (v < n && u != v) {
                if (g.directed || u < v) {
                    let w: f64 = 1.0;
                    if (j < g.weights[u].len) {
                        w = g.weights[u][j];
                    }
                    heap.push(MinScored<f64, MstEdge>.new(w, MstEdge{ source: u, target: v, weight: w }));
                }
            }
            j += 1;
        }
        u += 1;
    }

    let mst: []MstEdge = [];
    while (!heap.is_empty()) {
        let popped = heap.pop();
        if (entry := popped) {
            let e = entry.item;
            if (uf.union_sets(e.source, e.target)) {
                mst.push(e);
            }
        }
    }
    return mst;
}

/// Compute a minimum spanning tree starting from `start` using Prim's algorithm.
pub fn min_spanning_tree_prim(g: AdjView, start: usize): []MstEdge {
    let n = g.node_bound_val;
    let mst: []MstEdge = [];
    if (start >= n) {
        return mst;
    }
    let in_tree = FixedBitSet.with_capacity(n);
    * = in_tree.put(start);
    let heap = MinHeap<f64, MstEdge>.new();

    let nbrs0 = g.neighbors(start);
    let j0: usize = 0;
    while (j0 < nbrs0.len) {
        let v = nbrs0[j0];
        if (v < n && v != start) {
            let w: f64 = 1.0;
            if (j0 < g.weights[start].len) {
                w = g.weights[start][j0];
            }
            heap.push(MinScored<f64, MstEdge>.new(w, MstEdge{ source: start, target: v, weight: w }));
        }
        j0 += 1;
    }

    while (!heap.is_empty()) {
        let popped = heap.pop();
        if (entry := popped) {
            let e = entry.item;
            if (in_tree.contains(e.target)) {
                continue;
            }
            * = in_tree.put(e.target);
            mst.push(e);
            let nbrs = g.neighbors(e.target);
            let j: usize = 0;
            while (j < nbrs.len) {
                let nxt = nbrs[j];
                if (nxt < n && !in_tree.contains(nxt)) {
                    let w: f64 = 1.0;
                    if (j < g.weights[e.target].len) {
                        w = g.weights[e.target][j];
                    }
                    heap.push(MinScored<f64, MstEdge>.new(w, MstEdge{ source: e.target, target: nxt, weight: w }));
                }
                j += 1;
            }
        }
    }
    return mst;
}

/// Result of `dsatur_coloring` (`algo::coloring`).
@[Clone, Debug]
pub struct ColoringResult {
    /// Color assigned to each node (`0 .. num_colors - 1`).
    pub colors: []usize;
    /// Total number of distinct colors used.
    pub num_colors: usize;
}

/// Color a graph using the DSATUR (Degree of Saturation) heuristic
/// (`petgraph::algo::dsatur_coloring`).
///
/// Repeatedly selects the uncolored vertex with the highest saturation degree
/// (number of distinct colors among its colored neighbors), breaking ties by vertex degree,
/// and assigns the smallest valid color index.
pub fn dsatur_coloring(g: AdjView): ColoringResult {
    let n = g.node_bound_val;
    let colors: []usize = [];
    let colored: []bool = [];
    let degrees: []usize = [];
    let adj_colors: []FixedBitSet = [];

    let i: usize = 0;
    while (i < n) {
        colors.push(0);
        colored.push(false);
        degrees.push(g.neighbors(i).len);
        adj_colors.push(FixedBitSet.with_capacity(n + 1));
        i += 1;
    }

    let max_color_used: usize = 0;
    let colored_cnt: usize = 0;

    while (colored_cnt < n) {
        // Pick uncolored vertex with max saturation, tie-breaking by degree.
        let best_u: usize = n;
        let best_sat: usize = 0;
        let best_deg: usize = 0;
        let u: usize = 0;
        while (u < n) {
            if (!colored[u]) {
                let sat = adj_colors[u].count_ones();
                let deg = degrees[u];
                if (best_u == n || sat > best_sat || (sat == best_sat && deg > best_deg)) {
                    best_u = u;
                    best_sat = sat;
                    best_deg = deg;
                }
            }
            u += 1;
        }
        if (best_u == n) {
            break;
        }

        // Find smallest color not used by any neighbor of `best_u`.
        let c: usize = 0;
        while (adj_colors[best_u].contains(c)) {
            c += 1;
        }
        colors[best_u] = c;
        colored[best_u] = true;
        colored_cnt += 1;
        if (c + 1 > max_color_used) {
            max_color_used = c + 1;
        }

        // Propagate color `c` to neighbors' saturation bitsets.
        let nbrs = g.neighbors(best_u);
        let j: usize = 0;
        while (j < nbrs.len) {
            let v = nbrs[j];
            if (v < n && !colored[v]) {
                adj_colors[v].insert(c);
            }
            j += 1;
        }
    }

    return ColoringResult{ colors: colors, num_colors: max_color_used };
}

/// Welsh-Powell largest-degree-first greedy vertex coloring.
pub fn greedy_coloring(g: AdjView): ColoringResult {
    let n = g.node_bound_val;
    let order: []usize = [];
    let deg: []usize = [];
    let colors: []usize = [];
    let colored: []bool = [];
    let i: usize = 0;
    while (i < n) {
        order.push(i);
        deg.push(g.neighbors(i).len);
        colors.push(0);
        colored.push(false);
        i += 1;
    }

    // Sort vertices in descending degree order.
    let a: usize = 1;
    while (a < order.len) {
        let key = order[a];
        let j = a;
        while (j > 0 && deg[order[j - 1]] < deg[key]) {
            order[j] = order[j - 1];
            j -= 1;
        }
        order[j] = key;
        a += 1;
    }

    let max_colors: usize = 0;
    let used = FixedBitSet.with_capacity(n + 1);
    let idx: usize = 0;
    while (idx < order.len) {
        let u = order[idx];
        used.clear();
        let nbrs = g.neighbors(u);
        let j: usize = 0;
        while (j < nbrs.len) {
            let v = nbrs[j];
            if (v < n && colored[v]) {
                used.insert(colors[v]);
            }
            j += 1;
        }
        let c: usize = 0;
        while (used.contains(c)) {
            c += 1;
        }
        colors[u] = c;
        colored[u] = true;
        if (c + 1 > max_colors) {
            max_colors = c + 1;
        }
        idx += 1;
    }
    return ColoringResult{ colors: colors, num_colors: max_colors };
}

/// Verify that `colors` is a proper vertex coloring of `g` (no adjacent vertices share a color).
pub fn is_valid_coloring(g: AdjView, colors: []usize): bool {
    let n = g.node_bound_val;
    if (colors.len < n) {
        return false;
    }
    let u: usize = 0;
    while (u < n) {
        let nbrs = g.neighbors(u);
        let j: usize = 0;
        while (j < nbrs.len) {
            let v = nbrs[j];
            if (v < n && u != v && colors[u] == colors[v]) {
                return false;
            }
            j += 1;
        }
        u += 1;
    }
    return true;
}

/// Result of an s-t minimum cut derived from maximum flow (`edmonds_karp_min_cut`).
@[Clone, Debug]
pub struct MinSTCutResult {
    /// Maximum flow / minimum cut capacity value.
    pub cut_value: f64;
    /// Vertices reachable from `source` in the residual graph (`S` side).
    pub s_side: []usize;
    /// Remaining vertices (`T` side).
    pub t_side: []usize;
}

/// Compute the minimum s-t cut `(S, T)` by running Ford-Fulkerson / Edmonds-Karp
/// and performing a residual-graph BFS from `source`.
pub fn edmonds_karp_min_cut(g: AdjView, source: usize, sink: usize): MinSTCutResult {
    let res = ford_fulkerson(g, source, sink);
    let n = g.node_bound_val;

    // Reconstruct original capacity matrix to check residual edges.
    let cap: []f64 = [];
    let total = n * n;
    let i: usize = 0;
    while (i < total) {
        cap.push(0.0);
        i += 1;
    }
    let u: usize = 0;
    while (u < n) {
        let nbrs = g.neighbors(u);
        let j: usize = 0;
        while (j < nbrs.len) {
            let v = nbrs[j];
            if (v < n) {
                let w: f64 = 1.0;
                if (j < g.weights[u].len) {
                    w = g.weights[u][j];
                }
                if (w > 0.0) {
                    cap[u * n + v] += w;
                }
            }
            j += 1;
        }
        u += 1;
    }

    let reachable = FixedBitSet.with_capacity(n);
    if (source < n) {
        * = reachable.put(source);
        let queue: []usize = [];
        let q_head: usize = 0;
        queue.push(source);
        while (q_head < queue.len) {
            let cur = queue[q_head];
            q_head += 1;
            let nxt: usize = 0;
            while (nxt < n) {
                if (!reachable.contains(nxt)) {
                    let residual = cap[cur * n + nxt] - res.flow_matrix[cur * n + nxt];
                    if (residual > 1.0e-12) {
                        * = reachable.put(nxt);
                        queue.push(nxt);
                    }
                }
                nxt += 1;
            }
        }
    }

    let s_side: []usize = [];
    let t_side: []usize = [];
    let k: usize = 0;
    while (k < n) {
        if (reachable.contains(k)) {
            s_side.push(k);
        } else {
            t_side.push(k);
        }
        k += 1;
    }
    return MinSTCutResult{ cut_value: res.max_flow, s_side: s_side, t_side: t_side };
}

/// Edge in a minimum-cost maximum-flow residual network.
@[Copy, Clone, Debug]
pub struct McmfEdge {
    /// Target vertex.
    pub to: usize;
    /// Reverse edge index in `adj[to]`.
    pub rev: usize;
    /// Remaining capacity.
    pub cap: f64;
    /// Cost per unit flow.
    pub cost: f64;
}

/// Result of `min_cost_max_flow` solver.
@[Copy, Clone, Debug, PartialEq]
pub struct MinCostMaxFlowResult {
    /// Total maximum flow pushed from source to sink.
    pub total_flow: f64;
    /// Minimum total cost to achieve `total_flow`.
    pub total_cost: f64;
}

/// Successive shortest augmenting path minimum-cost maximum-flow solver.
@[Clone, Debug]
pub struct MinCostMaxFlow {
    /// Number of vertices.
    pub n: usize;
    /// Residual adjacency lists.
    pub adj: [][]McmfEdge;

    /// Construct a new `MinCostMaxFlow` network with `n` vertices.
    pub static fn new(n: usize): MinCostMaxFlow {
        let a: [][]McmfEdge = [];
        let i: usize = 0;
        while (i < n) {
            a.push([]);
            i += 1;
        }
        return MinCostMaxFlow{ n: n, adj: a };
    }

    /// Add a directed edge `(u -> v)` with capacity `c` and unit cost `unit_cost`.
    pub fn add_edge(*_, u: usize, v: usize, c: f64, unit_cost: f64) {
        if (u >= _.n || v >= _.n) {
            return;
        }
        let rev_u = _.adj[v].len;
        let rev_v = _.adj[u].len;
        _.adj[u].push(McmfEdge{ to: v, rev: rev_u, cap: c, cost: unit_cost });
        _.adj[v].push(McmfEdge{ to: u, rev: rev_v, cap: 0.0, cost: -unit_cost });
    }

    /// Compute minimum-cost maximum flow from `s` to `t` (up to `flow_limit`).
    pub fn solve(*_, s: usize, t: usize, flow_limit: f64): MinCostMaxFlowResult {
        if (s >= _.n || t >= _.n || s == t) {
            return MinCostMaxFlowResult{ total_flow: 0.0, total_cost: 0.0 };
        }
        let total_flow: f64 = 0.0;
        let total_cost: f64 = 0.0;
        let NIL: usize = 0xffffffffffffffff;

        while (total_flow < flow_limit) {
            // SPFA to find minimum-cost augmenting path.
            let dist: []f64 = [];
            let parent_v: []usize = [];
            let parent_e: []usize = [];
            let in_q: []bool = [];
            let i: usize = 0;
            while (i < _.n) {
                dist.push(ALGO_INF_F64);
                parent_v.push(NIL);
                parent_e.push(NIL);
                in_q.push(false);
                i += 1;
            }
            dist[s] = 0.0;
            let queue: []usize = [];
            let q_head: usize = 0;
            queue.push(s);
            in_q[s] = true;

            while (q_head < queue.len) {
                let u = queue[q_head];
                q_head += 1;
                in_q[u] = false;
                let j: usize = 0;
                while (j < _.adj[u].len) {
                    let e = _.adj[u][j];
                    if (e.cap > 1.0e-12 && dist[u] + e.cost < dist[e.to] - 1.0e-12) {
                        dist[e.to] = dist[u] + e.cost;
                        parent_v[e.to] = u;
                        parent_e[e.to] = j;
                        if (!in_q[e.to]) {
                            queue.push(e.to);
                            in_q[e.to] = true;
                        }
                    }
                    j += 1;
                }
            }

            if (parent_v[t] == NIL) {
                break;
            }

            let push = flow_limit - total_flow;
            let cur = t;
            while (cur != s) {
                let pv = parent_v[cur];
                let pe = parent_e[cur];
                if (_.adj[pv][pe].cap < push) {
                    push = _.adj[pv][pe].cap;
                }
                cur = pv;
            }

            let cur2 = t;
            while (cur2 != s) {
                let pv = parent_v[cur2];
                let pe = parent_e[cur2];
                let rev_idx = _.adj[pv][pe].rev;
                _.adj[pv][pe].cap -= push;
                _.adj[cur2][rev_idx].cap += push;
                cur2 = pv;
            }
            total_flow += push;
            total_cost += push * dist[t];
        }
        return MinCostMaxFlowResult{ total_flow: total_flow, total_cost: total_cost };
    }
}
