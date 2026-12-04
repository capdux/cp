// Source: crates.io/petgraph (https://github.com/petgraph/petgraph)
// Additional graph algorithms: Yen's k-shortest loopless paths, Hopcroft-Karp
// bipartite matching, DAG longest path & path counting, HITS hub/authority scores,
// label propagation community detection, Katz centrality, and Steiner tree 2-approx.

import { MinScored, MinHeap, FixedBitSet } from "./core.cp";
import { AdjView } from "./visit_traits.cp";
import { UnionFind } from "./unionfind.cp";
import { ALGO_INF_F64, toposort } from "./algo_measures.cp";
import { dijkstra, dijkstra_with_predecessors } from "./algo_shortest_paths.cp";
import { MstEdge } from "./algo_flow_matching.cp";

const FEATURE_STD: bool = true;

/// A weighted simple path returned by `yen_k_shortest_simple_paths`.
@[Clone, Debug]
pub struct WeightedPath {
    /// Total path cost.
    pub cost: f64;
    /// Ordered node indices from source to target.
    pub nodes: []usize;
}

/// Helper: compare two node-index paths for exact equality.
fn paths_equal(a: []usize, b: []usize): bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Helper: compute the edge weight from `u` to `v` in `g` (`ALGO_INF_F64` if absent).
fn edge_weight_lookup(g: AdjView, u: usize, v: usize): f64 {
    let nbrs = g.neighbors(u);
    let best = ALGO_INF_F64;
    let j: usize = 0;
    while (j < nbrs.len) {
        if (nbrs[j] == v) {
            let w: f64 = 1.0;
            if (j < g.weights[u].len) {
                w = g.weights[u][j];
            }
            if (w < best) {
                best = w;
            }
        }
        j += 1;
    }
    return best;
}

/// Yen's algorithm for finding the `k` shortest loopless paths from `source` to `target`.
pub fn yen_k_shortest_simple_paths(
    g: AdjView,
    source: usize,
    target: usize,
    k: usize
): []WeightedPath {
    let result: []WeightedPath = [];
    if (k == 0 || source >= g.node_bound_val || target >= g.node_bound_val) {
        return result;
    }
    let first_res = dijkstra_with_predecessors(g, source, target);
    let first_path_opt = first_res.reconstruct_path(source, target);
    if (first_path := first_path_opt) {
        result.push(WeightedPath{ cost: first_res.distances[target], nodes: first_path });
    } else {
        return result;
    }

    let candidates: []WeightedPath = [];
    let n = g.node_bound_val;

    let ki: usize = 1;
    while (ki < k) {
        let prev_path = result[ki - 1].nodes;
        let spur_i: usize = 0;
        while (spur_i + 1 < prev_path.len) {
            let spur_node = prev_path[spur_i];
            let root_path: []usize = [];
            let root_cost: f64 = 0.0;
            let ri: usize = 0;
            while (ri <= spur_i) {
                root_path.push(prev_path[ri]);
                if (ri > 0) {
                    root_cost += edge_weight_lookup(g, prev_path[ri - 1], prev_path[ri]);
                }
                ri += 1;
            }

            // Build filtered copy of `g` removing root nodes (except spur_node) and colliding edges.
            let banned_nodes = FixedBitSet.with_capacity(n);
            let bi: usize = 0;
            while (bi < spur_i) {
                banned_nodes.insert(root_path[bi]);
                bi += 1;
            }
            let banned_edges = FixedBitSet.with_capacity(n * n);
            let pi: usize = 0;
            while (pi < result.len) {
                let p = result[pi].nodes;
                if (p.len > spur_i + 1) {
                    let same_prefix = true;
                    let ci: usize = 0;
                    while (ci <= spur_i) {
                        if (p[ci] != root_path[ci]) {
                            same_prefix = false;
                            break;
                        }
                        ci += 1;
                    }
                    if (same_prefix) {
                        banned_edges.insert(p[spur_i] * n + p[spur_i + 1]);
                    }
                }
                pi += 1;
            }

            let sub = AdjView.new(n, g.directed);
            let u: usize = 0;
            while (u < n) {
                if (!banned_nodes.contains(u)) {
                    let nbrs = g.neighbors(u);
                    let j: usize = 0;
                    while (j < nbrs.len) {
                        let v = nbrs[j];
                        if (v < n && !banned_nodes.contains(v) && !banned_edges.contains(u * n + v)) {
                            let w: f64 = 1.0;
                            if (j < g.weights[u].len) {
                                w = g.weights[u][j];
                            }
                            sub.adj[u].push(v);
                            sub.weights[u].push(w);
                        }
                        j += 1;
                    }
                }
                u += 1;
            }

            let spur_res = dijkstra_with_predecessors(sub, spur_node, target);
            if (spur_path := spur_res.reconstruct_path(spur_node, target)) {
                let total_nodes: []usize = [];
                let a: usize = 0;
                while (a < root_path.len) {
                    total_nodes.push(root_path[a]);
                    a += 1;
                }
                let b: usize = 1;
                while (b < spur_path.len) {
                    total_nodes.push(spur_path[b]);
                    b += 1;
                }
                let total_cost = root_cost + spur_res.distances[target];

                // Deduplicate against existing candidates.
                let dup = false;
                let di: usize = 0;
                while (di < candidates.len) {
                    if (paths_equal(candidates[di].nodes, total_nodes)) {
                        dup = true;
                        break;
                    }
                    di += 1;
                }
                if (!dup) {
                    candidates.push(WeightedPath{ cost: total_cost, nodes: total_nodes });
                }
            }
            spur_i += 1;
        }

        if (candidates.len == 0) {
            break;
        }

        // Select lowest-cost candidate and remove it from `candidates`.
        let best_idx: usize = 0;
        let ci: usize = 1;
        while (ci < candidates.len) {
            if (candidates[ci].cost < candidates[best_idx].cost) {
                best_idx = ci;
            }
            ci += 1;
        }
        result.push(candidates[best_idx]);
        let next_cands: []WeightedPath = [];
        let rem_i: usize = 0;
        while (rem_i < candidates.len) {
            if (rem_i != best_idx) {
                next_cands.push(candidates[rem_i]);
            }
            rem_i += 1;
        }
        candidates = next_cands;
        ki += 1;
    }

    return result;
}

/// Result of `longest_path_dag` (critical path in a weighted DAG).
@[Clone, Debug]
pub struct LongestPathResult {
    /// Length (total weight) of the longest path.
    pub length: f64;
    /// Ordered node indices along the critical path.
    pub path: []usize;
}

/// Compute the longest weighted path in a DAG using dynamic programming over topological order.
/// Returns `null` if the graph contains a cycle.
pub fn longest_path_dag(g: AdjView): LongestPathResult? {
    let topo_opt = toposort(g);
    if (order := topo_opt) {
        let n = g.node_bound_val;
        let dp: []f64 = [];
        let pred: []usize? = [];
        let i: usize = 0;
        while (i < n) {
            dp.push(0.0);
            pred.push(null);
            i += 1;
        }

        let best_len: f64 = 0.0;
        let best_end: usize = 0;
        let idx: usize = 0;
        while (idx < order.len) {
            let u = order[idx];
            if (dp[u] > best_len) {
                best_len = dp[u];
                best_end = u;
            }
            let nbrs = g.neighbors(u);
            let j: usize = 0;
            while (j < nbrs.len) {
                let v = nbrs[j];
                if (v < n) {
                    let w: f64 = 1.0;
                    if (j < g.weights[u].len) {
                        w = g.weights[u][j];
                    }
                    if (dp[u] + w > dp[v]) {
                        dp[v] = dp[u] + w;
                        pred[v] = u;
                        if (dp[v] > best_len) {
                            best_len = dp[v];
                            best_end = v;
                        }
                    }
                }
                j += 1;
            }
            idx += 1;
        }

        let rev: []usize = [];
        if (order.len > 0) {
            let cur = best_end;
            let guard: usize = 0;
            while (guard <= n) {
                rev.push(cur);
                if (p := pred[cur]) {
                    cur = p;
                } else {
                    break;
                }
                guard += 1;
            }
        }
        let path: []usize = [];
        let k = rev.len;
        while (k > 0) {
            k -= 1;
            path.push(rev[k]);
        }
        return LongestPathResult{ length: best_len, path: path };
    }
    return null;
}

/// Count the total number of distinct directed paths from `source` to `target` in a DAG.
/// Returns `null` if the graph contains a cycle.
pub fn count_paths_dag(g: AdjView, source: usize, target: usize): u64? {
    let topo_opt = toposort(g);
    if (order := topo_opt) {
        let n = g.node_bound_val;
        if (source >= n || target >= n) {
            return 0 as u64;
        }
        let ways: []u64 = [];
        let i: usize = 0;
        while (i < n) {
            ways.push(0 as u64);
            i += 1;
        }
        ways[source] = 1 as u64;
        let idx: usize = 0;
        while (idx < order.len) {
            let u = order[idx];
            if (ways[u] > (0 as u64)) {
                let nbrs = g.neighbors(u);
                let j: usize = 0;
                while (j < nbrs.len) {
                    let v = nbrs[j];
                    if (v < n) {
                        ways[v] += ways[u];
                    }
                    j += 1;
                }
            }
            idx += 1;
        }
        return ways[target];
    }
    return null;
}

/// Result of Kleinberg's HITS algorithm (`hits_algorithm`).
@[Clone, Debug]
pub struct HitsResult {
    /// Normalized hub score per node.
    pub hubs: []f64;
    /// Normalized authority score per node.
    pub authorities: []f64;
}

/// Compute Kleinberg's HITS (Hyperlink-Induced Topic Search) hub and authority scores.
pub fn hits_algorithm(g: AdjView, nb_iter: usize): HitsResult {
    let n = g.node_bound_val;
    let hubs: []f64 = [];
    let auth: []f64 = [];
    if (n == 0) {
        return HitsResult{ hubs: hubs, authorities: auth };
    }
    let init_v = 1.0 / (n as f64);
    let i: usize = 0;
    while (i < n) {
        hubs.push(init_v);
        auth.push(init_v);
        i += 1;
    }

    let rev = g.reversed();
    let iter: usize = 0;
    while (iter < nb_iter) {
        // Authority update: auth[v] = sum_{u -> v} hubs[u].
        let next_auth: []f64 = [];
        let auth_norm: f64 = 0.0;
        let v: usize = 0;
        while (v < n) {
            let inc = rev.neighbors(v);
            let sum_h: f64 = 0.0;
            let j: usize = 0;
            while (j < inc.len) {
                if (inc[j] < n) {
                    sum_h += hubs[inc[j]];
                }
                j += 1;
            }
            next_auth.push(sum_h);
            auth_norm += sum_h;
            v += 1;
        }
        if (auth_norm > 0.0) {
            let k: usize = 0;
            while (k < n) {
                next_auth[k] = next_auth[k] / auth_norm;
                k += 1;
            }
        }
        auth = next_auth;

        // Hub update: hubs[u] = sum_{u -> v} auth[v].
        let next_hubs: []f64 = [];
        let hub_norm: f64 = 0.0;
        let u: usize = 0;
        while (u < n) {
            let nbrs = g.neighbors(u);
            let sum_a: f64 = 0.0;
            let j: usize = 0;
            while (j < nbrs.len) {
                if (nbrs[j] < n) {
                    sum_a += auth[nbrs[j]];
                }
                j += 1;
            }
            next_hubs.push(sum_a);
            hub_norm += sum_a;
            u += 1;
        }
        if (hub_norm > 0.0) {
            let k: usize = 0;
            while (k < n) {
                next_hubs[k] = next_hubs[k] / hub_norm;
                k += 1;
            }
        }
        hubs = next_hubs;
        iter += 1;
    }
    return HitsResult{ hubs: hubs, authorities: auth };
}

/// Asynchronous Label Propagation community detection algorithm.
///
/// Assigns each node an integer community label; after convergence, nodes in the
/// same densely-connected community share the same label.
pub fn label_propagation_communities(g: AdjView, max_iter: usize): []usize {
    let n = g.node_bound_val;
    let labels: []usize = [];
    let i: usize = 0;
    while (i < n) {
        labels.push(i);
        i += 1;
    }

    let iter: usize = 0;
    while (iter < max_iter) {
        let changed = false;
        let u: usize = 0;
        while (u < n) {
            let nbrs = g.neighbors(u);
            if (nbrs.len > 0) {
                // Find the most frequent neighbor label (breaking ties by smallest label).
                let best_label = labels[nbrs[0]];
                let best_cnt: usize = 0;
                let a: usize = 0;
                while (a < nbrs.len) {
                    let cand = labels[nbrs[a]];
                    let cnt: usize = 0;
                    let b: usize = 0;
                    while (b < nbrs.len) {
                        if (labels[nbrs[b]] == cand) {
                            cnt += 1;
                        }
                        b += 1;
                    }
                    if (cnt > best_cnt || (cnt == best_cnt && cand < best_label)) {
                        best_cnt = cnt;
                        best_label = cand;
                    }
                    a += 1;
                }
                if (labels[u] != best_label) {
                    labels[u] = best_label;
                    changed = true;
                }
            }
            u += 1;
        }
        if (!changed) {
            break;
        }
        iter += 1;
    }
    return labels;
}

/// Compute Katz centrality (`x_{k+1} = alpha * A^T x_k + beta`) for all vertices.
pub fn katz_centrality(g: AdjView, alpha: f64, beta: f64, nb_iter: usize): []f64 {
    let n = g.node_bound_val;
    let x: []f64 = [];
    let i: usize = 0;
    while (i < n) {
        x.push(beta);
        i += 1;
    }
    let rev = g.reversed();
    let iter: usize = 0;
    while (iter < nb_iter) {
        let next_x: []f64 = [];
        let u: usize = 0;
        while (u < n) {
            let inc = rev.neighbors(u);
            let sum_in: f64 = 0.0;
            let j: usize = 0;
            while (j < inc.len) {
                if (inc[j] < n) {
                    sum_in += x[inc[j]];
                }
                j += 1;
            }
            next_x.push(alpha * sum_in + beta);
            u += 1;
        }
        x = next_x;
        iter += 1;
    }
    return x;
}

/// Compute a 2-approximation Steiner tree connecting all `terminals` via metric closure + Kruskal MST.
pub fn steiner_tree_approx(g: AdjView, terminals: []usize): []MstEdge {
    let k = terminals.len;
    if (k <= 1) {
        return [];
    }
    // Step 1: Compute pairwise shortest paths between all terminal pairs.
    let heap = MinHeap<f64, MstEdge>.new();
    let i: usize = 0;
    while (i < k) {
        let ti = terminals[i];
        let dists = dijkstra(g, ti, null);
        let j = i + 1;
        while (j < k) {
            let tj = terminals[j];
            if (tj < dists.len && dists[tj] < ALGO_INF_F64) {
                heap.push(MinScored<f64, MstEdge>.new(
                    dists[tj],
                    MstEdge{ source: i, target: j, weight: dists[tj] }
                ));
            }
            j += 1;
        }
        i += 1;
    }

    // Step 2: Kruskal MST on the terminal metric closure graph.
    let uf = UnionFind.new(k);
    let tree_edges: []MstEdge = [];
    while (!heap.is_empty()) {
        if (entry := heap.pop()) {
            let e = entry.item;
            if (uf.union_sets(e.source, e.target)) {
                tree_edges.push(MstEdge{
                    source: terminals[e.source],
                    target: terminals[e.target],
                    weight: e.weight,
                });
            }
        }
    }
    return tree_edges;
}

/// Hopcroft-Karp O(|E| sqrt(|V|)) maximum cardinality matching on a bipartite graph
/// partitioned into `left_nodes` and `right_nodes`.
pub fn hopcroft_karp_bipartite_matching(
    g: AdjView,
    left_nodes: []usize,
    right_nodes: []usize
): usize {
    let n = g.node_bound_val;
    let NIL: usize = 0xffffffffffffffff;
    let pair_u: []usize = [];
    let pair_v: []usize = [];
    let dist: []usize = [];
    let i: usize = 0;
    while (i < n) {
        pair_u.push(NIL);
        pair_v.push(NIL);
        dist.push(NIL);
        i += 1;
    }
    let is_right = FixedBitSet.with_capacity(n);
    let ri: usize = 0;
    while (ri < right_nodes.len) {
        is_right.insert(right_nodes[ri]);
        ri += 1;
    }

    let matching_size: usize = 0;
    while (true) {
        // BFS layer construction from unmatched left vertices.
        let queue: []usize = [];
        let q_head: usize = 0;
        let li: usize = 0;
        while (li < left_nodes.len) {
            let u = left_nodes[li];
            if (u < n) {
                if (pair_u[u] == NIL) {
                    dist[u] = 0;
                    queue.push(u);
                } else {
                    dist[u] = NIL;
                }
            }
            li += 1;
        }

        let found_augment = false;
        while (q_head < queue.len) {
            let u = queue[q_head];
            q_head += 1;
            let nbrs = g.neighbors(u);
            let j: usize = 0;
            while (j < nbrs.len) {
                let v = nbrs[j];
                if (v < n && is_right.contains(v)) {
                    let pv = pair_v[v];
                    if (pv == NIL) {
                        found_augment = true;
                    } else if (dist[pv] == NIL) {
                        dist[pv] = dist[u] + 1;
                        queue.push(pv);
                    }
                }
                j += 1;
            }
        }
        if (!found_augment) {
            break;
        }

        // Greedy DFS augmentation along shortest alternating paths.
        let l2: usize = 0;
        while (l2 < left_nodes.len) {
            let u = left_nodes[l2];
            if (u < n && pair_u[u] == NIL) {
                if (hk_dfs(g, u, is_right, &pair_u, &pair_v, &dist)) {
                    matching_size += 1;
                }
            }
            l2 += 1;
        }
    }
    return matching_size;
}

/// Internal DFS helper for `hopcroft_karp_bipartite_matching`.
fn hk_dfs(
    g: AdjView,
    u: usize,
    is_right: FixedBitSet,
    pair_u: *[]usize,
    pair_v: *[]usize,
    dist: *[]usize
): bool {
    let NIL: usize = 0xffffffffffffffff;
    let nbrs = g.neighbors(u);
    let j: usize = 0;
    while (j < nbrs.len) {
        let v = nbrs[j];
        if (v < pair_v.len && is_right.contains(v)) {
            let pv = pair_v[v];
            if (pv == NIL || (dist[pv] == dist[u] + 1 && hk_dfs(g, pv, is_right, pair_u, pair_v, dist))) {
                pair_v[v] = u;
                pair_u[u] = v;
                return true;
            }
        }
        j += 1;
    }
    dist[u] = NIL;
    return false;
}
