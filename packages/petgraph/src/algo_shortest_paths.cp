// Source: crates.io/petgraph (https://github.com/petgraph/petgraph)
// Shortest-path algorithms (petgraph::algo::{dijkstra, bellman_ford, astar,
// floyd_warshall, k_shortest_path, spfa, johnson}).

import { MinScored, MinHeap, FixedBitSet } from "./core.cp";
import { AdjView } from "./visit_traits.cp";
import { ALGO_INF_F64, NegativeCycle } from "./algo_measures.cp";

const FEATURE_STD: bool = true;

/// Result of single-source shortest path algorithms (`algo::Paths` from `bellman_ford`).
@[Clone, Debug]
pub struct Paths {
    /// Shortest distance from `source` to each node (`ALGO_INF_F64` if unreachable).
    pub distances: []f64;
    /// Optional predecessor node on the shortest path to each node (`null` for source / unreachable).
    pub predecessors: []usize?;

    /// Reconstruct the shortest path from `source` to `target`, or `null` if unreachable.
    pub fn reconstruct_path(source: usize, target: usize): ([]usize)? {
        if (target >= _.distances.len || _.distances[target] >= ALGO_INF_F64) {
            return null;
        }
        let rev: []usize = [];
        let cur = target;
        let guard: usize = 0;
        while (guard <= _.distances.len) {
            rev.push(cur);
            if (cur == source) {
                break;
            }
            let pred_opt = _.predecessors[cur];
            if (p := pred_opt) {
                cur = p;
            } else {
                return null;
            }
            guard += 1;
        }
        let path: []usize = [];
        let i = rev.len;
        while (i > 0) {
            i -= 1;
            path.push(rev[i]);
        }
        return path;
    }
}

/// Result of `astar` shortest-path search (`algo::astar`).
@[Clone, Debug]
pub struct AstarResult {
    /// Total cost of the shortest path from `start` to `goal`.
    pub cost: f64;
    /// Sequence of node indices from `start` to `goal` (inclusive).
    pub path: []usize;
}

/// Result of `floyd_warshall` all-pairs shortest paths (`algo::floyd_warshall`).
@[Clone, Debug]
pub struct FloydWarshallResult {
    /// Number of nodes `n`.
    pub n: usize;
    /// Flattened `n * n` distance matrix (`dist[u * n + v]`).
    pub dist: []f64;

    /// Query shortest distance from `u` to `v` (`ALGO_INF_F64` if unreachable).
    pub fn get(u: usize, v: usize): f64 {
        if (u >= _.n || v >= _.n) {
            return ALGO_INF_F64;
        }
        return _.dist[u * _.n + v];
    }
}

/// Dijkstra's shortest path algorithm (`petgraph::algo::dijkstra`).
///
/// Compute the length of the shortest path from `start` to every reachable node
/// (stopping early if `goal` is provided and settled). Edge weights must be non-negative.
/// Returns a distance slice where unreachable nodes hold `ALGO_INF_F64`.
pub fn dijkstra(g: AdjView, start: usize, goal: usize?): []f64 {
    let n = g.node_bound_val;
    let dist: []f64 = [];
    let i: usize = 0;
    while (i < n) {
        dist.push(ALGO_INF_F64);
        i += 1;
    }
    if (start >= n) {
        return dist;
    }
    let visited = FixedBitSet.with_capacity(n);
    let heap = MinHeap<f64, usize>.new();
    dist[start] = 0.0;
    heap.push(MinScored<f64, usize>.new(0.0, start));

    while (!heap.is_empty()) {
        let popped = heap.pop();
        if (entry := popped) {
            let node = entry.item;
            let node_score = entry.score;
            if (visited.contains(node)) {
                continue;
            }
            * = visited.put(node);
            if (g_node := goal) {
                if (node == g_node) {
                    break;
                }
            }
            let nbrs = g.neighbors(node);
            let j: usize = 0;
            while (j < nbrs.len) {
                let next = nbrs[j];
                if (next < n && !visited.contains(next)) {
                    let w: f64 = 1.0;
                    if (j < g.weights[node].len) {
                        w = g.weights[node][j];
                    }
                    let next_score = node_score + w;
                    if (next_score < dist[next]) {
                        dist[next] = next_score;
                        heap.push(MinScored<f64, usize>.new(next_score, next));
                    }
                }
                j += 1;
            }
        }
    }
    return dist;
}

/// Dijkstra's shortest path algorithm returning both distances and predecessor pointers.
pub fn dijkstra_with_predecessors(g: AdjView, start: usize, goal: usize?): Paths {
    let n = g.node_bound_val;
    let dist: []f64 = [];
    let pred: []usize? = [];
    let i: usize = 0;
    while (i < n) {
        dist.push(ALGO_INF_F64);
        pred.push(null);
        i += 1;
    }
    if (start >= n) {
        return Paths{ distances: dist, predecessors: pred };
    }
    let visited = FixedBitSet.with_capacity(n);
    let heap = MinHeap<f64, usize>.new();
    dist[start] = 0.0;
    heap.push(MinScored<f64, usize>.new(0.0, start));

    while (!heap.is_empty()) {
        let popped = heap.pop();
        if (entry := popped) {
            let node = entry.item;
            let node_score = entry.score;
            if (visited.contains(node)) {
                continue;
            }
            * = visited.put(node);
            if (g_node := goal) {
                if (node == g_node) {
                    break;
                }
            }
            let nbrs = g.neighbors(node);
            let j: usize = 0;
            while (j < nbrs.len) {
                let next = nbrs[j];
                if (next < n && !visited.contains(next)) {
                    let w: f64 = 1.0;
                    if (j < g.weights[node].len) {
                        w = g.weights[node][j];
                    }
                    let next_score = node_score + w;
                    if (next_score < dist[next]) {
                        dist[next] = next_score;
                        pred[next] = node;
                        heap.push(MinScored<f64, usize>.new(next_score, next));
                    }
                }
                j += 1;
            }
        }
    }
    return Paths{ distances: dist, predecessors: pred };
}

/// Compute shortest paths from `source` using the Bellman-Ford algorithm
/// (`petgraph::algo::bellman_ford`).
///
/// Supports negative edge weights. Returns `null` if a negative-weight cycle
/// reachable from `source` is detected.
pub fn bellman_ford(g: AdjView, source: usize): Paths? {
    let n = g.node_bound_val;
    let dist: []f64 = [];
    let pred: []usize? = [];
    let i: usize = 0;
    while (i < n) {
        dist.push(ALGO_INF_F64);
        pred.push(null);
        i += 1;
    }
    if (source >= n) {
        return Paths{ distances: dist, predecessors: pred };
    }
    dist[source] = 0.0;

    // Relax all edges up to |V| - 1 times.
    let iter: usize = 1;
    while (iter < n) {
        let did_update = false;
        let u: usize = 0;
        while (u < n) {
            if (dist[u] < ALGO_INF_F64) {
                let nbrs = g.neighbors(u);
                let j: usize = 0;
                while (j < nbrs.len) {
                    let v = nbrs[j];
                    if (v < n) {
                        let w: f64 = 1.0;
                        if (j < g.weights[u].len) {
                            w = g.weights[u][j];
                        }
                        if (dist[u] + w < dist[v]) {
                            dist[v] = dist[u] + w;
                            pred[v] = u;
                            did_update = true;
                        }
                    }
                    j += 1;
                }
            }
            u += 1;
        }
        if (!did_update) {
            break;
        }
        iter += 1;
    }

    // Negative cycle check pass.
    let u_chk: usize = 0;
    while (u_chk < n) {
        if (dist[u_chk] < ALGO_INF_F64) {
            let nbrs = g.neighbors(u_chk);
            let j: usize = 0;
            while (j < nbrs.len) {
                let v = nbrs[j];
                if (v < n) {
                    let w: f64 = 1.0;
                    if (j < g.weights[u_chk].len) {
                        w = g.weights[u_chk][j];
                    }
                    if (dist[u_chk] + w < dist[v]) {
                        return null;
                    }
                }
                j += 1;
            }
        }
        u_chk += 1;
    }

    return Paths{ distances: dist, predecessors: pred };
}

/// Find the path of a negative cycle reachable from `source` (`petgraph::algo::find_negative_cycle`).
///
/// Returns the cycle nodes in order if a negative cycle exists, or `null` otherwise.
pub fn find_negative_cycle(g: AdjView, source: usize): ([]usize)? {
    let n = g.node_bound_val;
    if (source >= n || n == 0) {
        return null;
    }
    let dist: []f64 = [];
    let pred: []usize? = [];
    let i: usize = 0;
    while (i < n) {
        dist.push(ALGO_INF_F64);
        pred.push(null);
        i += 1;
    }
    dist[source] = 0.0;

    let iter: usize = 1;
    while (iter < n) {
        let u: usize = 0;
        while (u < n) {
            if (dist[u] < ALGO_INF_F64) {
                let nbrs = g.neighbors(u);
                let j: usize = 0;
                while (j < nbrs.len) {
                    let v = nbrs[j];
                    if (v < n) {
                        let w: f64 = 1.0;
                        if (j < g.weights[u].len) {
                            w = g.weights[u][j];
                        }
                        if (dist[u] + w < dist[v]) {
                            dist[v] = dist[u] + w;
                            pred[v] = u;
                        }
                    }
                    j += 1;
                }
            }
            u += 1;
        }
        iter += 1;
    }

    let neg_node: usize? = null;
    let u_chk: usize = 0;
    while (u_chk < n && neg_node == null) {
        if (dist[u_chk] < ALGO_INF_F64) {
            let nbrs = g.neighbors(u_chk);
            let j: usize = 0;
            while (j < nbrs.len) {
                let v = nbrs[j];
                if (v < n) {
                    let w: f64 = 1.0;
                    if (j < g.weights[u_chk].len) {
                        w = g.weights[u_chk][j];
                    }
                    if (dist[u_chk] + w < dist[v]) {
                        pred[v] = u_chk;
                        neg_node = v;
                        break;
                    }
                }
                j += 1;
            }
        }
        u_chk += 1;
    }

    if (start_c := neg_node) {
        // Walk back `n` steps to guarantee landing inside the cycle.
        let cur = start_c;
        let step: usize = 0;
        while (step < n) {
            if (p := pred[cur]) {
                cur = p;
            } else {
                break;
            }
            step += 1;
        }
        let rev: []usize = [];
        let head = cur;
        let walk = head;
        let guard: usize = 0;
        while (guard <= n) {
            rev.push(walk);
            if (p := pred[walk]) {
                walk = p;
                if (walk == head) {
                    break;
                }
            } else {
                break;
            }
            guard += 1;
        }
        let cycle: []usize = [];
        let k = rev.len;
        while (k > 0) {
            k -= 1;
            cycle.push(rev[k]);
        }
        return cycle;
    }
    return null;
}

/// A* shortest path algorithm (`petgraph::algo::astar`).
///
/// Finds the shortest path from `start` to `goal` using the admissible heuristic estimate
/// `heuristic[u]` for each node `u` (if `heuristic.len <= u`, defaults to `0.0`).
/// Returns `AstarResult` if a path exists, or `null` otherwise.
pub fn astar(g: AdjView, start: usize, goal: usize, heuristic: []f64): AstarResult? {
    let n = g.node_bound_val;
    if (start >= n || goal >= n) {
        return null;
    }
    let g_score: []f64 = [];
    let came_from: []usize? = [];
    let i: usize = 0;
    while (i < n) {
        g_score.push(ALGO_INF_F64);
        came_from.push(null);
        i += 1;
    }

    let h0: f64 = 0.0;
    if (start < heuristic.len) {
        h0 = heuristic[start];
    }
    g_score[start] = 0.0;

    let open = MinHeap<f64, usize>.new();
    let closed = FixedBitSet.with_capacity(n);
    open.push(MinScored<f64, usize>.new(h0, start));

    while (!open.is_empty()) {
        let popped = open.pop();
        if (entry := popped) {
            let cur = entry.item;
            if (cur == goal) {
                // Reconstruct path.
                let rev: []usize = [];
                let walk = goal;
                let guard: usize = 0;
                while (guard <= n) {
                    rev.push(walk);
                    if (walk == start) {
                        break;
                    }
                    if (p := came_from[walk]) {
                        walk = p;
                    } else {
                        break;
                    }
                    guard += 1;
                }
                let path: []usize = [];
                let k = rev.len;
                while (k > 0) {
                    k -= 1;
                    path.push(rev[k]);
                }
                return AstarResult{ cost: g_score[goal], path: path };
            }
            if (closed.contains(cur)) {
                continue;
            }
            * = closed.put(cur);

            let nbrs = g.neighbors(cur);
            let j: usize = 0;
            while (j < nbrs.len) {
                let next = nbrs[j];
                if (next < n && !closed.contains(next)) {
                    let w: f64 = 1.0;
                    if (j < g.weights[cur].len) {
                        w = g.weights[cur][j];
                    }
                    let tentative = g_score[cur] + w;
                    if (tentative < g_score[next]) {
                        g_score[next] = tentative;
                        came_from[next] = cur;
                        let h_next: f64 = 0.0;
                        if (next < heuristic.len) {
                            h_next = heuristic[next];
                        }
                        open.push(MinScored<f64, usize>.new(tentative + h_next, next));
                    }
                }
                j += 1;
            }
        }
    }
    return null;
}

/// Floyd-Warshall all-pairs shortest path algorithm (`petgraph::algo::floyd_warshall`).
///
/// Computes shortest path distances between every pair of vertices in **O(|V|^3)** time.
/// Returns `null` if the graph contains a negative-weight cycle.
pub fn floyd_warshall(g: AdjView): FloydWarshallResult? {
    let n = g.node_bound_val;
    let dist: []f64 = [];
    let total = n * n;
    let i: usize = 0;
    while (i < total) {
        dist.push(ALGO_INF_F64);
        i += 1;
    }
    let u: usize = 0;
    while (u < n) {
        dist[u * n + u] = 0.0;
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
                    }
                    b += 1;
                }
            }
            a += 1;
        }
        k += 1;
    }

    // Check diagonal for negative cycles.
    let d_check: usize = 0;
    while (d_check < n) {
        if (dist[d_check * n + d_check] < 0.0) {
            return null;
        }
        d_check += 1;
    }

    return FloydWarshallResult{ n: n, dist: dist };
}

/// k'th shortest path algorithm (`petgraph::algo::k_shortest_path`).
///
/// Computes the length of the `k`-th shortest path from `start` to every reachable node
/// (stopping early if `goal` is reached `k` times). Returns `ALGO_INF_F64` for nodes
/// without `k` distinct paths.
pub fn k_shortest_path(g: AdjView, start: usize, goal: usize?, k: usize): []f64 {
    let n = g.node_bound_val;
    let scores: []f64 = [];
    let counter: []usize = [];
    let i: usize = 0;
    while (i < n) {
        scores.push(ALGO_INF_F64);
        counter.push(0);
        i += 1;
    }
    if (start >= n || k == 0) {
        return scores;
    }

    let visit_next = MinHeap<f64, usize>.new();
    visit_next.push(MinScored<f64, usize>.new(0.0, start));

    while (!visit_next.is_empty()) {
        let popped = visit_next.pop();
        if (entry := popped) {
            let node = entry.item;
            let node_score = entry.score;
            counter[node] += 1;
            let cur_count = counter[node];
            if (cur_count > k) {
                continue;
            }
            if (cur_count == k) {
                scores[node] = node_score;
                if (g_node := goal) {
                    if (node == g_node) {
                        break;
                    }
                }
            }
            let nbrs = g.neighbors(node);
            let j: usize = 0;
            while (j < nbrs.len) {
                let next = nbrs[j];
                if (next < n && counter[next] < k) {
                    let w: f64 = 1.0;
                    if (j < g.weights[node].len) {
                        w = g.weights[node][j];
                    }
                    visit_next.push(MinScored<f64, usize>.new(node_score + w, next));
                }
                j += 1;
            }
        }
    }
    return scores;
}

/// Shortest Path Faster Algorithm (SPFA) — queue-optimized Bellman-Ford (`algo::spfa`).
///
/// Returns `null` if a negative-weight cycle is reachable from `source`.
pub fn spfa(g: AdjView, source: usize): Paths? {
    let n = g.node_bound_val;
    let dist: []f64 = [];
    let pred: []usize? = [];
    let in_queue: []bool = [];
    let relax_cnt: []usize = [];
    let i: usize = 0;
    while (i < n) {
        dist.push(ALGO_INF_F64);
        pred.push(null);
        in_queue.push(false);
        relax_cnt.push(0);
        i += 1;
    }
    if (source >= n) {
        return Paths{ distances: dist, predecessors: pred };
    }
    dist[source] = 0.0;
    let queue: []usize = [];
    let q_head: usize = 0;
    queue.push(source);
    in_queue[source] = true;

    while (q_head < queue.len) {
        let u = queue[q_head];
        q_head += 1;
        in_queue[u] = false;
        let nbrs = g.neighbors(u);
        let j: usize = 0;
        while (j < nbrs.len) {
            let v = nbrs[j];
            if (v < n) {
                let w: f64 = 1.0;
                if (j < g.weights[u].len) {
                    w = g.weights[u][j];
                }
                if (dist[u] + w < dist[v]) {
                    dist[v] = dist[u] + w;
                    pred[v] = u;
                    if (!in_queue[v]) {
                        relax_cnt[v] += 1;
                        if (relax_cnt[v] > n) {
                            return null;
                        }
                        queue.push(v);
                        in_queue[v] = true;
                    }
                }
            }
            j += 1;
        }
    }
    return Paths{ distances: dist, predecessors: pred };
}
