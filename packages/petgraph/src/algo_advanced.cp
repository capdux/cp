// Source: crates.io/petgraph (https://github.com/petgraph/petgraph)
// Advanced graph algorithms: Johnson all-pairs shortest paths, Floyd-Warshall
// path reconstruction, Hierholzer Eulerian paths, biconnected components,
// Bron-Kerbosch maximum clique, Stoer-Wagner minimum cut, Brandes betweenness
// centrality, closeness centrality, k-core decomposition, eccentricity/diameter,
// and triangle counting / clustering coefficient.

import { MinScored, MinHeap, FixedBitSet } from "./core.cp";
import { AdjView } from "./visit_traits.cp";
import { AdjacencyMatrix } from "./visit_traversal.cp";
import { ALGO_INF_F64 } from "./algo_measures.cp";
import { dijkstra, FloydWarshallResult } from "./algo_shortest_paths.cp";
import { EdgePairIdx } from "./algo_structure.cp";

const FEATURE_STD: bool = true;

/// Result of `floyd_warshall_with_paths` supporting O(L) shortest path reconstruction.
@[Clone, Debug]
pub struct AllPairsPaths {
    /// Number of vertices `n`.
    pub n: usize;
    /// Flattened `n * n` shortest distance matrix.
    pub dist: []f64;
    /// Flattened `n * n` next-hop matrix (`next_hop[u * n + v]` = first step from `u` toward `v`).
    pub next_hop: []usize?;

    /// Query shortest distance from `u` to `v`.
    pub fn distance(u: usize, v: usize): f64 {
        if (u >= _.n || v >= _.n) {
            return ALGO_INF_F64;
        }
        return _.dist[u * _.n + v];
    }

    /// Reconstruct the shortest path from `u` to `v`, or `null` if unreachable.
    pub fn reconstruct_path(u: usize, v: usize): ([]usize)? {
        if (u >= _.n || v >= _.n) {
            return null;
        }
        if (_.next_hop[u * _.n + v] == null) {
            return null;
        }
        let path: []usize = [];
        let cur = u;
        path.push(cur);
        let guard: usize = 0;
        while (cur != v && guard <= _.n) {
            if (nxt := _.next_hop[cur * _.n + v]) {
                cur = nxt;
                path.push(cur);
            } else {
                return null;
            }
            guard += 1;
        }
        return path;
    }
}

/// Floyd-Warshall all-pairs shortest paths with full next-hop path reconstruction.
/// Returns `null` if a negative-weight cycle exists.
pub fn floyd_warshall_with_paths(g: AdjView): AllPairsPaths? {
    let n = g.node_bound_val;
    let total = n * n;
    let dist: []f64 = [];
    let next_hop: []usize? = [];
    let i: usize = 0;
    while (i < total) {
        dist.push(ALGO_INF_F64);
        next_hop.push(null);
        i += 1;
    }

    let u: usize = 0;
    while (u < n) {
        dist[u * n + u] = 0.0;
        next_hop[u * n + u] = u;
        let nbrs = g.neighbors(u);
        let j: usize = 0;
        while (j < nbrs.len) {
            let v = nbrs[j];
            if (v < n) {
                let w: f64 = 1.0;
                if (j < g.weights[u].len) {
                    w = g.weights[u][j];
                }
                if (w < dist[u * n + v]) {
                    dist[u * n + v] = w;
                    next_hop[u * n + v] = v;
                }
            }
            j += 1;
        }
        u += 1;
    }

    let k: usize = 0;
    while (k < n) {
        let a: usize = 0;
        while (a < n) {
            let dik = dist[a * n + k];
            if (dik < ALGO_INF_F64) {
                let b: usize = 0;
                while (b < n) {
                    let dkb = dist[k * n + b];
                    if (dkb < ALGO_INF_F64 && dik + dkb < dist[a * n + b]) {
                        dist[a * n + b] = dik + dkb;
                        next_hop[a * n + b] = next_hop[a * n + k];
                    }
                    b += 1;
                }
            }
            a += 1;
        }
        k += 1;
    }

    let chk: usize = 0;
    while (chk < n) {
        if (dist[chk * n + chk] < 0.0) {
            return null;
        }
        chk += 1;
    }
    return AllPairsPaths{ n: n, dist: dist, next_hop: next_hop };
}

/// Johnson's all-pairs shortest path algorithm for sparse graphs with negative edge weights.
///
/// Runs Bellman-Ford from a virtual super-source to compute reweighting potentials `h[v]`,
/// then runs Dijkstra from each vertex on the non-negative reweighted graph.
/// Returns `null` if a negative-weight cycle exists.
pub fn johnson(g: AdjView): FloydWarshallResult? {
    let n = g.node_bound_val;
    let h: []f64 = [];
    let i: usize = 0;
    while (i < n) {
        h.push(0.0);
        i += 1;
    }

    // Bellman-Ford from virtual super-source connected to all nodes with 0-weight edges.
    let iter: usize = 0;
    while (iter < n) {
        let updated = false;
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
                    if (h[u] + w < h[v]) {
                        h[v] = h[u] + w;
                        updated = true;
                    }
                }
                j += 1;
            }
            u += 1;
        }
        if (!updated) {
            break;
        }
        if (iter + 1 == n) {
            // Still updating on the n-th pass => negative cycle.
            return null;
        }
        iter += 1;
    }

    // Build reweighted graph with w'(u, v) = w(u, v) + h[u] - h[v] >= 0.
    let rw = AdjView.new(n, g.directed);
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
                let nw = w + h[u] - h[v];
                if (nw < 0.0) {
                    nw = 0.0;
                }
                rw.adj[u].push(v);
                rw.weights[u].push(nw);
            }
            j += 1;
        }
        u += 1;
    }

    // Run Dijkstra from every vertex and restore original distances.
    let dist: []f64 = [];
    let s: usize = 0;
    while (s < n) {
        let ds = dijkstra(rw, s, null);
        let t: usize = 0;
        while (t < n) {
            if (ds[t] >= ALGO_INF_F64) {
                dist.push(ALGO_INF_F64);
            } else {
                dist.push(ds[t] - h[s] + h[t]);
            }
            t += 1;
        }
        s += 1;
    }
    return FloydWarshallResult{ n: n, dist: dist };
}

/// Find an Eulerian path or circuit in a directed graph using Hierholzer's algorithm.
///
/// Returns the ordered sequence of vertices visiting every edge exactly once,
/// or `null` if no Eulerian trail exists.
pub fn eulerian_path_directed(g: AdjView): ([]usize)? {
    let n = g.node_bound_val;
    if (n == 0) {
        return [];
    }
    let out_deg: []usize = [];
    let in_deg: []usize = [];
    let cur_idx: []usize = [];
    let i: usize = 0;
    while (i < n) {
        out_deg.push(0);
        in_deg.push(0);
        cur_idx.push(0);
        i += 1;
    }

    let total_edges: usize = 0;
    let u: usize = 0;
    while (u < n) {
        let nbrs = g.neighbors(u);
        out_deg[u] = nbrs.len;
        total_edges += nbrs.len;
        let j: usize = 0;
        while (j < nbrs.len) {
            let v = nbrs[j];
            if (v < n) {
                in_deg[v] += 1;
            }
            j += 1;
        }
        u += 1;
    }
    if (total_edges == 0) {
        return [];
    }

    // Check Eulerian degree conditions and select starting vertex.
    let start_nodes: usize = 0;
    let end_nodes: usize = 0;
    let start_v: usize = n;
    let fallback_v: usize = n;
    let k: usize = 0;
    while (k < n) {
        if (out_deg[k] > 0 && fallback_v == n) {
            fallback_v = k;
        }
        let diff = (out_deg[k] as i64) - (in_deg[k] as i64);
        if (diff == 1) {
            start_nodes += 1;
            start_v = k;
        } else if (diff == -1) {
            end_nodes += 1;
        } else if (diff != 0) {
            return null;
        }
        k += 1;
    }
    if (!((start_nodes == 0 && end_nodes == 0) || (start_nodes == 1 && end_nodes == 1))) {
        return null;
    }
    if (start_v == n) {
        start_v = fallback_v;
    }

    let stack: []usize = [];
    let rev_path: []usize = [];
    stack.push(start_v);

    while (stack.len > 0) {
        let top = stack[stack.len - 1];
        let nbrs = g.neighbors(top);
        if (cur_idx[top] < nbrs.len) {
            let nxt = nbrs[cur_idx[top]];
            cur_idx[top] += 1;
            stack.push(nxt);
        } else {
            * = stack.pop();
            rev_path.push(top);
        }
    }

    if (rev_path.len != total_edges + 1) {
        return null;
    }
    let path: []usize = [];
    let p = rev_path.len;
    while (p > 0) {
        p -= 1;
        path.push(rev_path[p]);
    }
    return path;
}

/// Internal state for Tarjan's biconnected components algorithm.
struct BccState {
    timer: usize = 1;
    disc: []usize;
    low: []usize;
    edge_stack: []EdgePairIdx;
    components: [][]EdgePairIdx;
}

fn bcc_dfs(g: AdjView, u: usize, parent: usize, st: *BccState) {
    st.disc[u] = st.timer;
    st.low[u] = st.timer;
    st.timer += 1;
    let children: usize = 0;

    let nbrs = g.neighbors(u);
    let i: usize = 0;
    while (i < nbrs.len) {
        let v = nbrs[i];
        if (v < st.disc.len && v != parent) {
            if (st.disc[v] == 0) {
                children += 1;
                st.edge_stack.push(EdgePairIdx{ source: u, target: v });
                bcc_dfs(g, v, u, st);
                if (st.low[v] < st.low[u]) {
                    st.low[u] = st.low[v];
                }
                if ((parent == 0xffffffffffffffff && children > 1)
                    || (parent != 0xffffffffffffffff && st.low[v] >= st.disc[u])) {
                    let comp: []EdgePairIdx = [];
                    while (st.edge_stack.len > 0) {
                        let popped = st.edge_stack.pop();
                        if (e := popped) {
                            comp.push(e);
                            if (e.source == u && e.target == v) {
                                break;
                            }
                        }
                    }
                    st.components.push(comp);
                }
            } else if (st.disc[v] < st.disc[u]) {
                st.edge_stack.push(EdgePairIdx{ source: u, target: v });
                if (st.disc[v] < st.low[u]) {
                    st.low[u] = st.disc[v];
                }
            }
        }
        i += 1;
    }
}

/// Find all edge-biconnected components of an undirected graph in **O(|V| + |E|)** time.
pub fn biconnected_components(g: AdjView): [][]EdgePairIdx {
    let n = g.node_bound_val;
    let disc: []usize = [];
    let low: []usize = [];
    let i: usize = 0;
    while (i < n) {
        disc.push(0);
        low.push(0);
        i += 1;
    }
    let st = BccState{
        timer: 1,
        disc: disc,
        low: low,
        edge_stack: [],
        components: [],
    };
    let u: usize = 0;
    while (u < n) {
        if (u < g.active.len && g.active[u] && st.disc[u] == 0) {
            bcc_dfs(g, u, 0xffffffffffffffff, &st);
            if (st.edge_stack.len > 0) {
                let comp: []EdgePairIdx = [];
                while (st.edge_stack.len > 0) {
                    if (e := st.edge_stack.pop()) {
                        comp.push(e);
                    }
                }
                st.components.push(comp);
            }
        }
        u += 1;
    }
    return st.components;
}

/// Internal recursive Bron-Kerbosch with Tomita pivoting for maximal cliques.
fn bron_kerbosch_pivot(
    mat: AdjacencyMatrix,
    n: usize,
    r_set: []usize,
    p_set: []usize,
    x_set: []usize,
    best_clique: *[]usize
) {
    if (p_set.len == 0 && x_set.len == 0) {
        if (r_set.len > best_clique.len) {
            let copy: []usize = [];
            let i: usize = 0;
            while (i < r_set.len) {
                copy.push(r_set[i]);
                i += 1;
            }
            best_clique.* = copy;
        }
        return;
    }
    if (r_set.len + p_set.len <= best_clique.len) {
        return;
    }

    // Choose pivot `u` from `P U X` maximizing `|N(u) ∩ P|`.
    let pivot: usize = n;
    let pivot_deg: usize = 0;
    let pi: usize = 0;
    while (pi < p_set.len) {
        let cand = p_set[pi];
        let deg: usize = 0;
        let k: usize = 0;
        while (k < p_set.len) {
            if (mat.is_adjacent(cand, p_set[k])) {
                deg += 1;
            }
            k += 1;
        }
        if (pivot == n || deg > pivot_deg) {
            pivot = cand;
            pivot_deg = deg;
        }
        pi += 1;
    }

    // Iterate over `v in P \ N(pivot)`.
    let cur_p: []usize = [];
    let cp_i: usize = 0;
    while (cp_i < p_set.len) {
        cur_p.push(p_set[cp_i]);
        cp_i += 1;
    }
    let cur_x: []usize = [];
    let cx_i: usize = 0;
    while (cx_i < x_set.len) {
        cur_x.push(x_set[cx_i]);
        cx_i += 1;
    }

    let vi: usize = 0;
    while (vi < p_set.len) {
        let v = p_set[vi];
        if (pivot == n || !mat.is_adjacent(pivot, v)) {
            let next_r: []usize = [];
            let ri: usize = 0;
            while (ri < r_set.len) {
                next_r.push(r_set[ri]);
                ri += 1;
            }
            next_r.push(v);

            let next_p: []usize = [];
            let ki: usize = 0;
            while (ki < cur_p.len) {
                if (cur_p[ki] != v && mat.is_adjacent(v, cur_p[ki])) {
                    next_p.push(cur_p[ki]);
                }
                ki += 1;
            }
            let next_x: []usize = [];
            let xi: usize = 0;
            while (xi < cur_x.len) {
                if (mat.is_adjacent(v, cur_x[xi])) {
                    next_x.push(cur_x[xi]);
                }
                xi += 1;
            }

            bron_kerbosch_pivot(mat, n, next_r, next_p, next_x, best_clique);

            // Move `v` from `cur_p` to `cur_x`.
            let filtered_p: []usize = [];
            let fi: usize = 0;
            while (fi < cur_p.len) {
                if (cur_p[fi] != v) {
                    filtered_p.push(cur_p[fi]);
                }
                fi += 1;
            }
            cur_p = filtered_p;
            cur_x.push(v);
        }
        vi += 1;
    }
}

/// Find a maximum clique in an undirected graph using Bron-Kerbosch with pivoting.
pub fn maximum_clique_bron_kerbosch(g: AdjView): []usize {
    let n = g.node_bound_val;
    let mat = AdjacencyMatrix.from_adj_view(g);
    let p_init: []usize = [];
    let i: usize = 0;
    while (i < n) {
        if (i < g.active.len && g.active[i]) {
            p_init.push(i);
        }
        i += 1;
    }
    let best: []usize = [];
    let empty_r: []usize = [];
    let empty_x: []usize = [];
    bron_kerbosch_pivot(mat, n, empty_r, p_init, empty_x, &best);
    return best;
}

/// Result of Stoer-Wagner global minimum cut (`minimum_cut_stoer_wagner`).
@[Clone, Debug]
pub struct MinCutResult {
    /// Total weight of edges crossing the minimum cut.
    pub cut_weight: f64;
    /// Vertices on one side of the cut partition.
    pub partition: []usize;
}

/// Compute the global minimum cut of an undirected weighted graph using the
/// Stoer-Wagner algorithm in **O(|V|^3)** time.
pub fn minimum_cut_stoer_wagner(g: AdjView): MinCutResult {
    let n = g.node_bound_val;
    if (n <= 1) {
        return MinCutResult{ cut_weight: 0.0, partition: [] };
    }

    // Build symmetric dense weight matrix `w[u * n + v]`.
    let w_mat: []f64 = [];
    let total = n * n;
    let i: usize = 0;
    while (i < total) {
        w_mat.push(0.0);
        i += 1;
    }
    let u: usize = 0;
    while (u < n) {
        let nbrs = g.neighbors(u);
        let j: usize = 0;
        while (j < nbrs.len) {
            let v = nbrs[j];
            if (v < n && u != v) {
                let ew: f64 = 1.0;
                if (j < g.weights[u].len) {
                    ew = g.weights[u][j];
                }
                if (g.directed || u < v) {
                    w_mat[u * n + v] += ew;
                    w_mat[v * n + u] += ew;
                }
            }
            j += 1;
        }
        u += 1;
    }

    let merged: []bool = [];
    let groups: [][]usize = [];
    let k: usize = 0;
    while (k < n) {
        merged.push(false);
        let grp: []usize = [];
        grp.push(k);
        groups.push(grp);
        k += 1;
    }

    let best_cut = ALGO_INF_F64;
    let best_part: []usize = [];
    let remaining = n;

    while (remaining > 1) {
        let in_a: []bool = [];
        let key: []f64 = [];
        let m: usize = 0;
        while (m < n) {
            in_a.push(false);
            key.push(0.0);
            m += 1;
        }

        let prev: usize = 0;
        let last: usize = 0;
        let step: usize = 0;
        while (step < remaining) {
            let sel: usize = n;
            let best_key: f64 = -1.0;
            let v: usize = 0;
            while (v < n) {
                if (!merged[v] && !in_a[v]) {
                    if (sel == n || key[v] > best_key) {
                        sel = v;
                        best_key = key[v];
                    }
                }
                v += 1;
            }
            in_a[sel] = true;
            prev = last;
            last = sel;
            if (step + 1 == remaining) {
                if (best_key < best_cut) {
                    best_cut = best_key;
                    let copy: []usize = [];
                    let gi: usize = 0;
                    while (gi < groups[last].len) {
                        copy.push(groups[last][gi]);
                        gi += 1;
                    }
                    best_part = copy;
                }
                // Merge `last` into `prev`.
                merged[last] = true;
                let gi2: usize = 0;
                while (gi2 < groups[last].len) {
                    groups[prev].push(groups[last][gi2]);
                    gi2 += 1;
                }
                let x: usize = 0;
                while (x < n) {
                    if (!merged[x] && x != prev) {
                        w_mat[prev * n + x] += w_mat[last * n + x];
                        w_mat[x * n + prev] += w_mat[x * n + last];
                    }
                    x += 1;
                }
            } else {
                let x: usize = 0;
                while (x < n) {
                    if (!merged[x] && !in_a[x]) {
                        key[x] += w_mat[sel * n + x];
                    }
                    x += 1;
                }
            }
            step += 1;
        }
        remaining -= 1;
    }

    return MinCutResult{ cut_weight: best_cut, partition: best_part };
}

/// Compute Brandes' betweenness centrality for all vertices in an unweighted graph.
pub fn betweenness_centrality(g: AdjView): []f64 {
    let n = g.node_bound_val;
    let cb: []f64 = [];
    let i: usize = 0;
    while (i < n) {
        cb.push(0.0);
        i += 1;
    }

    let s: usize = 0;
    while (s < n) {
        let stack: []usize = [];
        let preds: [][]usize = [];
        let sigma: []f64 = [];
        let dist: []i64 = [];
        let delta: []f64 = [];
        let k: usize = 0;
        while (k < n) {
            preds.push([]);
            sigma.push(0.0);
            dist.push(-1);
            delta.push(0.0);
            k += 1;
        }
        sigma[s] = 1.0;
        dist[s] = 0;
        let queue: []usize = [];
        let q_head: usize = 0;
        queue.push(s);

        while (q_head < queue.len) {
            let v = queue[q_head];
            q_head += 1;
            stack.push(v);
            let nbrs = g.neighbors(v);
            let j: usize = 0;
            while (j < nbrs.len) {
                let w = nbrs[j];
                if (w < n) {
                    if (dist[w] < 0) {
                        queue.push(w);
                        dist[w] = dist[v] + 1;
                    }
                    if (dist[w] == dist[v] + 1) {
                        sigma[w] += sigma[v];
                        preds[w].push(v);
                    }
                }
                j += 1;
            }
        }

        while (stack.len > 0) {
            if (w := stack.pop()) {
                let j: usize = 0;
                while (j < preds[w].len) {
                    let v = preds[w][j];
                    if (sigma[w] > 0.0) {
                        delta[v] += (sigma[v] / sigma[w]) * (1.0 + delta[w]);
                    }
                    j += 1;
                }
                if (w != s) {
                    cb[w] += delta[w];
                }
            }
        }
        s += 1;
    }

    if (!g.directed) {
        let m: usize = 0;
        while (m < n) {
            cb[m] = cb[m] * 0.5;
            m += 1;
        }
    }
    return cb;
}

/// Compute closeness centrality for each node (`(reachable - 1) / sum_of_distances`).
pub fn closeness_centrality(g: AdjView): []f64 {
    let n = g.node_bound_val;
    let out: []f64 = [];
    let s: usize = 0;
    while (s < n) {
        let dists = dijkstra(g, s, null);
        let sum_d: f64 = 0.0;
        let reach: usize = 0;
        let t: usize = 0;
        while (t < n) {
            if (t != s && dists[t] < ALGO_INF_F64) {
                sum_d += dists[t];
                reach += 1;
            }
            t += 1;
        }
        if (sum_d > 0.0 && reach > 0) {
            out.push((reach as f64) / sum_d);
        } else {
            out.push(0.0);
        }
        s += 1;
    }
    return out;
}

/// Compute the k-core number of every vertex using Batagelj-Zaveršnik peeling.
pub fn k_core_decomposition(g: AdjView): []usize {
    let n = g.node_bound_val;
    let deg: []usize = [];
    let removed: []bool = [];
    let core: []usize = [];
    let i: usize = 0;
    while (i < n) {
        deg.push(g.neighbors(i).len);
        removed.push(false);
        core.push(0);
        i += 1;
    }

    let remaining = n;
    let k: usize = 0;
    while (remaining > 0) {
        let peeled = false;
        let u: usize = 0;
        while (u < n) {
            if (!removed[u] && deg[u] <= k) {
                removed[u] = true;
                core[u] = k;
                remaining -= 1;
                peeled = true;
                let nbrs = g.neighbors(u);
                let j: usize = 0;
                while (j < nbrs.len) {
                    let v = nbrs[j];
                    if (v < n && !removed[v] && deg[v] > 0) {
                        deg[v] -= 1;
                    }
                    j += 1;
                }
            }
            u += 1;
        }
        if (!peeled) {
            k += 1;
        }
    }
    return core;
}

/// Global metric summary of a graph (`diameter`, `radius`, per-node eccentricities).
@[Clone, Debug]
pub struct GraphMetricSummary {
    /// Maximum eccentricity over all nodes.
    pub diameter: f64;
    /// Minimum eccentricity over all nodes.
    pub radius: f64;
    /// Per-node eccentricity values.
    pub eccentricities: []f64;
}

/// Compute vertex eccentricities, graph diameter, and graph radius.
pub fn graph_diameter_and_radius(g: AdjView): GraphMetricSummary {
    let n = g.node_bound_val;
    let ecc: []f64 = [];
    let diam: f64 = 0.0;
    let rad = ALGO_INF_F64;

    let s: usize = 0;
    while (s < n) {
        let dists = dijkstra(g, s, null);
        let max_d: f64 = 0.0;
        let t: usize = 0;
        while (t < n) {
            if (t != s && dists[t] < ALGO_INF_F64 && dists[t] > max_d) {
                max_d = dists[t];
            }
            t += 1;
        }
        ecc.push(max_d);
        if (max_d > diam) {
            diam = max_d;
        }
        if (max_d < rad) {
            rad = max_d;
        }
        s += 1;
    }
    if (n == 0) {
        rad = 0.0;
    }
    return GraphMetricSummary{ diameter: diam, radius: rad, eccentricities: ecc };
}

/// Count the total number of undirected triangles `{u, v, w}` in `g`.
pub fn triangle_count(g: AdjView): usize {
    let n = g.node_bound_val;
    let mat = AdjacencyMatrix.from_adj_view(g);
    let count: usize = 0;
    let u: usize = 0;
    while (u < n) {
        let v = u + 1;
        while (v < n) {
            if (mat.is_adjacent(u, v) || mat.is_adjacent(v, u)) {
                let w = v + 1;
                while (w < n) {
                    let uv_w = (mat.is_adjacent(u, w) || mat.is_adjacent(w, u))
                        && (mat.is_adjacent(v, w) || mat.is_adjacent(w, v));
                    if (uv_w) {
                        count += 1;
                    }
                    w += 1;
                }
            }
            v += 1;
        }
        u += 1;
    }
    return count;
}

/// Compute the local clustering coefficient of node `u`.
pub fn local_clustering_coefficient(g: AdjView, u: usize): f64 {
    let nbrs = g.neighbors(u);
    let deg = nbrs.len;
    if (deg < 2) {
        return 0.0;
    }
    let mat = AdjacencyMatrix.from_adj_view(g);
    let links: usize = 0;
    let i: usize = 0;
    while (i < deg) {
        let j = i + 1;
        while (j < deg) {
            let a = nbrs[i];
            let b = nbrs[j];
            if (mat.is_adjacent(a, b) || mat.is_adjacent(b, a)) {
                links += 1;
            }
            j += 1;
        }
        i += 1;
    }
    let denom = ((deg * (deg - 1)) / 2) as f64;
    return (links as f64) / denom;
}
