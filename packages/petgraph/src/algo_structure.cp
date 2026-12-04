// Source: crates.io/petgraph (https://github.com/petgraph/petgraph)
// Structural graph algorithms: dominators, feedback_arc_set, all_simple_paths,
// bridges, articulation_points, page_rank, and transitive reduction/closure (tred)
// (petgraph::algo::{dominators, feedback_arc_set, simple_paths, bridges,
// articulation_points, page_rank, tred}).

import { FixedBitSet } from "./core.cp";
import { AdjView } from "./visit_traits.cp";
import { DfsPostOrder } from "./visit_traversal.cp";
import { toposort } from "./algo_measures.cp";

const FEATURE_STD: bool = true;

/// Immediate dominators of a directed control-flow graph (`algo::dominators::Dominators`).
@[Clone, Debug]
pub struct Dominators {
    /// Entry / root node of the dominance tree.
    pub root: usize;
    /// `idom[u]` = immediate dominator of `u`, or `null` if `u` is unreachable (or `u == root` maps to `root`).
    pub idom: []usize?;

    /// Return the root node of this dominance tree.
    pub fn root_node(): usize {
        return _.root;
    }

    /// Return the immediate dominator of `node`, or `null` if `node == root` or unreachable.
    pub fn immediate_dominator(node: usize): usize? {
        if (node == _.root || node >= _.idom.len) {
            return null;
        }
        return _.idom[node];
    }

    /// Return all strict dominators of `node` (walking up the dominator tree excluding `node`).
    pub fn strict_dominators(node: usize): ([]usize)? {
        if (node >= _.idom.len || _.idom[node] == null) {
            return null;
        }
        let out: []usize = [];
        let cur = node;
        let guard: usize = 0;
        while (cur != _.root && guard <= _.idom.len) {
            if (p := _.idom[cur]) {
                out.push(p);
                cur = p;
            } else {
                break;
            }
            guard += 1;
        }
        return out;
    }

    /// Return all dominators of `node` (including `node` itself).
    pub fn dominators(node: usize): ([]usize)? {
        if (node >= _.idom.len || _.idom[node] == null) {
            return null;
        }
        let out: []usize = [];
        out.push(node);
        let cur = node;
        let guard: usize = 0;
        while (cur != _.root && guard <= _.idom.len) {
            if (p := _.idom[cur]) {
                out.push(p);
                cur = p;
            } else {
                break;
            }
            guard += 1;
        }
        return out;
    }

    /// Return all nodes immediately dominated by `node`.
    pub fn immediately_dominated_by(node: usize): []usize {
        let out: []usize = [];
        let i: usize = 0;
        while (i < _.idom.len) {
            if (i != _.root) {
                if (p := _.idom[i]) {
                    if (p == node) {
                        out.push(i);
                    }
                }
            }
            i += 1;
        }
        return out;
    }
}

/// Intersect two post-order indices in Cooper-Harvey-Kennedy dominance algorithm.
fn dominators_intersect(doms: []usize, b1_in: usize, b2_in: usize): usize {
    let finger1 = b1_in;
    let finger2 = b2_in;
    while (finger1 != finger2) {
        while (finger1 < finger2) {
            finger1 = doms[finger1];
        }
        while (finger2 < finger1) {
            finger2 = doms[finger2];
        }
    }
    return finger1;
}

/// Compute the dominance tree of `g` rooted at `root` using the Cooper-Harvey-Kennedy
/// iterative algorithm (`petgraph::algo::dominators::simple_fast`).
pub fn simple_fast(g: AdjView, root: usize): Dominators {
    let n = g.node_bound_val;
    let idom_out: []usize? = [];
    let i: usize = 0;
    while (i < n) {
        idom_out.push(null);
        i += 1;
    }
    if (root >= n) {
        return Dominators{ root: root, idom: idom_out };
    }

    // Compute post-order numbering starting from `root`.
    let dfs = DfsPostOrder.new(g, root);
    let post_order = dfs.collect_all(g);
    let num_reach = post_order.len;
    if (num_reach == 0) {
        return Dominators{ root: root, idom: idom_out };
    }

    let node_to_po: []usize? = [];
    let k: usize = 0;
    while (k < n) {
        node_to_po.push(null);
        k += 1;
    }
    let po_idx: usize = 0;
    while (po_idx < num_reach) {
        node_to_po[post_order[po_idx]] = po_idx;
        po_idx += 1;
    }

    let UNDEF: usize = 0xffffffffffffffff;
    let doms: []usize = [];
    let m: usize = 0;
    while (m < num_reach) {
        doms.push(UNDEF);
        m += 1;
    }
    let root_po = num_reach - 1;
    doms[root_po] = root_po;

    // Precompute incoming predecessors in post-order space.
    let preds: [][]usize = [];
    let p_init: usize = 0;
    while (p_init < num_reach) {
        preds.push([]);
        p_init += 1;
    }
    let u_po: usize = 0;
    while (u_po < num_reach) {
        let u = post_order[u_po];
        let nbrs = g.neighbors(u);
        let j: usize = 0;
        while (j < nbrs.len) {
            let v = nbrs[j];
            if (v < n) {
                if (v_po := node_to_po[v]) {
                    preds[v_po].push(u_po);
                }
            }
            j += 1;
        }
        u_po += 1;
    }

    let changed = true;
    while (changed) {
        changed = false;
        // Iterate in reverse post-order skipping root (`root_po`).
        let b = root_po;
        while (b > 0) {
            b -= 1;
            let new_idom = UNDEF;
            let j: usize = 0;
            while (j < preds[b].len) {
                let p = preds[b][j];
                if (doms[p] != UNDEF) {
                    if (new_idom == UNDEF) {
                        new_idom = p;
                    } else {
                        new_idom = dominators_intersect(doms, p, new_idom);
                    }
                }
                j += 1;
            }
            if (new_idom != UNDEF && doms[b] != new_idom) {
                doms[b] = new_idom;
                changed = true;
            }
        }
    }

    let r_idx: usize = 0;
    while (r_idx < num_reach) {
        let node = post_order[r_idx];
        if (doms[r_idx] != UNDEF) {
            idom_out[node] = post_order[doms[r_idx]];
        }
        r_idx += 1;
    }
    return Dominators{ root: root, idom: idom_out };
}

/// Directed edge pair `(source, target)` returned by `greedy_feedback_arc_set` and `bridges`.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct EdgePairIdx {
    /// Source node index.
    pub source: usize;
    /// Target node index.
    pub target: usize;
}

/// Find a feedback arc set using the Eades-Lin-Smyth greedy heuristic
/// (`petgraph::algo::greedy_feedback_arc_set`).
///
/// Removing the returned edges from `g` renders the graph acyclic (a DAG).
pub fn greedy_feedback_arc_set(g: AdjView): []EdgePairIdx {
    let n = g.node_bound_val;
    let alive: []bool = [];
    let out_deg: []usize = [];
    let in_deg: []usize = [];
    let i: usize = 0;
    while (i < n) {
        let act = (i < g.active.len) && g.active[i];
        alive.push(act);
        out_deg.push(0);
        in_deg.push(0);
        i += 1;
    }

    let u: usize = 0;
    while (u < n) {
        if (alive[u]) {
            let nbrs = g.neighbors(u);
            let j: usize = 0;
            while (j < nbrs.len) {
                let v = nbrs[j];
                if (v < n && alive[v] && u != v) {
                    out_deg[u] += 1;
                    in_deg[v] += 1;
                }
                j += 1;
            }
        }
        u += 1;
    }

    let rev = g.reversed();
    let s1: []usize = [];
    let s2: []usize = [];
    let remaining: usize = 0;
    let k: usize = 0;
    while (k < n) {
        if (alive[k]) {
            remaining += 1;
        }
        k += 1;
    }

    while (remaining > 0) {
        // Remove all sinks (`out_deg == 0`) into `s2`.
        let found_sink = true;
        while (found_sink) {
            found_sink = false;
            let x: usize = 0;
            while (x < n) {
                if (alive[x] && out_deg[x] == 0) {
                    alive[x] = false;
                    remaining -= 1;
                    s2.push(x);
                    found_sink = true;
                    let inc = rev.neighbors(x);
                    let j: usize = 0;
                    while (j < inc.len) {
                        let p = inc[j];
                        if (p < n && alive[p] && out_deg[p] > 0) {
                            out_deg[p] -= 1;
                        }
                        j += 1;
                    }
                }
                x += 1;
            }
        }

        // Remove all sources (`in_deg == 0`) into `s1`.
        let found_src = true;
        while (found_src) {
            found_src = false;
            let x: usize = 0;
            while (x < n) {
                if (alive[x] && in_deg[x] == 0) {
                    alive[x] = false;
                    remaining -= 1;
                    s1.push(x);
                    found_src = true;
                    let out_n = g.neighbors(x);
                    let j: usize = 0;
                    while (j < out_n.len) {
                        let q = out_n[j];
                        if (q < n && alive[q] && in_deg[q] > 0) {
                            in_deg[q] -= 1;
                        }
                        j += 1;
                    }
                }
                x += 1;
            }
        }

        if (remaining == 0) {
            break;
        }

        // Pick remaining vertex maximizing `out_deg - in_deg` and append to `s1`.
        let best_v: usize = n;
        let best_diff: i64 = -0x7fffffffffffffff;
        let x: usize = 0;
        while (x < n) {
            if (alive[x]) {
                let diff = (out_deg[x] as i64) - (in_deg[x] as i64);
                if (best_v == n || diff > best_diff) {
                    best_v = x;
                    best_diff = diff;
                }
            }
            x += 1;
        }
        if (best_v < n) {
            alive[best_v] = false;
            remaining -= 1;
            s1.push(best_v);
            let out_n = g.neighbors(best_v);
            let j: usize = 0;
            while (j < out_n.len) {
                let q = out_n[j];
                if (q < n && alive[q] && in_deg[q] > 0) {
                    in_deg[q] -= 1;
                }
                j += 1;
            }
            let inc = rev.neighbors(best_v);
            let m: usize = 0;
            while (m < inc.len) {
                let p = inc[m];
                if (p < n && alive[p] && out_deg[p] > 0) {
                    out_deg[p] -= 1;
                }
                m += 1;
            }
        }
    }

    // Build final linear ordering `s1 ++ reverse(s2)` and assign ranks.
    let rank: []usize = [];
    let ri: usize = 0;
    while (ri < n) {
        rank.push(0);
        ri += 1;
    }
    let pos: usize = 0;
    let a: usize = 0;
    while (a < s1.len) {
        rank[s1[a]] = pos;
        pos += 1;
        a += 1;
    }
    let b = s2.len;
    while (b > 0) {
        b -= 1;
        rank[s2[b]] = pos;
        pos += 1;
    }

    // Every edge `(u, v)` with `rank[u] >= rank[v]` is a backward feedback arc.
    let fas: []EdgePairIdx = [];
    let u_edge: usize = 0;
    while (u_edge < n) {
        let nbrs = g.neighbors(u_edge);
        let j: usize = 0;
        while (j < nbrs.len) {
            let v = nbrs[j];
            if (v < n && rank[u_edge] >= rank[v]) {
                fas.push(EdgePairIdx{ source: u_edge, target: v });
            }
            j += 1;
        }
        u_edge += 1;
    }
    return fas;
}

/// Internal recursive helper for `all_simple_paths`.
fn simple_paths_dfs(
    g: AdjView,
    cur: usize,
    to_node: usize,
    min_intermediate: usize,
    max_intermediate: usize,
    visited: *FixedBitSet,
    current_path: *[]usize,
    results: *[][]usize
) {
    let cur_intermediates = current_path.len - 1;
    let nbrs = g.neighbors(cur);
    let i: usize = 0;
    while (i < nbrs.len) {
        let nxt = nbrs[i];
        if (nxt == to_node) {
            if (cur_intermediates >= min_intermediate && cur_intermediates <= max_intermediate) {
                let copy: []usize = [];
                let k: usize = 0;
                while (k < current_path.len) {
                    copy.push(current_path[k]);
                    k += 1;
                }
                copy.push(to_node);
                results.push(copy);
            }
        } else if (cur_intermediates < max_intermediate && !visited.contains(nxt)) {
            visited.set(nxt, true);
            current_path.push(nxt);
            simple_paths_dfs(g, nxt, to_node, min_intermediate, max_intermediate, visited, current_path, results);
            * = current_path.pop();
            visited.set(nxt, false);
        }
        i += 1;
    }
}

/// Enumerate all simple paths from `from_node` to `to_node` containing between
/// `min_intermediate_nodes` and `max_intermediate_nodes` intermediate vertices
/// (`petgraph::algo::all_simple_paths`).
pub fn all_simple_paths(
    g: AdjView,
    from_node: usize,
    to_node: usize,
    min_intermediate_nodes: usize,
    max_intermediate_nodes: usize?
): [][]usize {
    let n = g.node_bound_val;
    let results: [][]usize = [];
    if (from_node >= n || to_node >= n) {
        return results;
    }
    let max_inter = n;
    if (mx := max_intermediate_nodes) {
        max_inter = mx;
    }
    let visited = FixedBitSet.with_capacity(n);
    visited.set(from_node, true);
    let path: []usize = [];
    path.push(from_node);
    simple_paths_dfs(g, from_node, to_node, min_intermediate_nodes, max_inter, &visited, &path, &results);
    return results;
}

/// Internal DFS state for Tarjan's bridge and articulation-point algorithms.
struct TarjanCutState {
    timer: usize = 1;
    disc: []usize;
    low: []usize;
    bridges_out: []EdgePairIdx;
    is_articulation: []bool;
}

fn bridges_dfs(g: AdjView, u: usize, parent: usize, st: *TarjanCutState) {
    st.disc[u] = st.timer;
    st.low[u] = st.timer;
    st.timer += 1;
    let children: usize = 0;

    let nbrs = g.neighbors(u);
    let i: usize = 0;
    while (i < nbrs.len) {
        let v = nbrs[i];
        if (v < st.disc.len) {
            if (v == parent) {
                i += 1;
                continue;
            }
            if (st.disc[v] == 0) {
                children += 1;
                bridges_dfs(g, v, u, st);
                if (st.low[v] < st.low[u]) {
                    st.low[u] = st.low[v];
                }
                if (st.low[v] > st.disc[u]) {
                    st.bridges_out.push(EdgePairIdx{ source: u, target: v });
                }
                if (parent != 0xffffffffffffffff && st.low[v] >= st.disc[u]) {
                    st.is_articulation[u] = true;
                }
            } else {
                if (st.disc[v] < st.low[u]) {
                    st.low[u] = st.disc[v];
                }
            }
        }
        i += 1;
    }

    if (parent == 0xffffffffffffffff && children > 1) {
        st.is_articulation[u] = true;
    }
}

/// Find all bridges (cut-edges) of an undirected graph in **O(|V| + |E|)** time
/// (`petgraph::algo::bridges`).
pub fn bridges(g: AdjView): []EdgePairIdx {
    let n = g.node_bound_val;
    let disc: []usize = [];
    let low: []usize = [];
    let is_art: []bool = [];
    let i: usize = 0;
    while (i < n) {
        disc.push(0);
        low.push(0);
        is_art.push(false);
        i += 1;
    }
    let st = TarjanCutState{
        timer: 1,
        disc: disc,
        low: low,
        bridges_out: [],
        is_articulation: is_art,
    };
    let u: usize = 0;
    while (u < n) {
        if (u < g.active.len && g.active[u] && st.disc[u] == 0) {
            bridges_dfs(g, u, 0xffffffffffffffff, &st);
        }
        u += 1;
    }
    return st.bridges_out;
}

/// Find all articulation points (cut-vertices) of an undirected graph in **O(|V| + |E|)** time
/// (`petgraph::algo::articulation_points`).
pub fn articulation_points(g: AdjView): []usize {
    let n = g.node_bound_val;
    let disc: []usize = [];
    let low: []usize = [];
    let is_art: []bool = [];
    let i: usize = 0;
    while (i < n) {
        disc.push(0);
        low.push(0);
        is_art.push(false);
        i += 1;
    }
    let st = TarjanCutState{
        timer: 1,
        disc: disc,
        low: low,
        bridges_out: [],
        is_articulation: is_art,
    };
    let u: usize = 0;
    while (u < n) {
        if (u < g.active.len && g.active[u] && st.disc[u] == 0) {
            bridges_dfs(g, u, 0xffffffffffffffff, &st);
        }
        u += 1;
    }
    let out: []usize = [];
    let k: usize = 0;
    while (k < n) {
        if (st.is_articulation[k]) {
            out.push(k);
        }
        k += 1;
    }
    return out;
}

/// Compute PageRank centrality scores for all nodes (`petgraph::algo::page_rank`).
///
/// - `damping_factor`: typically `0.85` (must be in `[0.0, 1.0]`).
/// - `nb_iter`: number of power iterations.
pub fn page_rank(g: AdjView, damping_factor: f64, nb_iter: usize): []f64 {
    let n = g.node_bound_val;
    let ranks: []f64 = [];
    if (n == 0) {
        return ranks;
    }
    let nf = n as f64;
    let init_rank = 1.0 / nf;
    let out_deg: []usize = [];
    let i: usize = 0;
    while (i < n) {
        ranks.push(init_rank);
        out_deg.push(g.neighbors(i).len);
        i += 1;
    }

    let base_rank = (1.0 - damping_factor) / nf;
    let iter: usize = 0;
    while (iter < nb_iter) {
        let next_ranks: []f64 = [];
        let k: usize = 0;
        while (k < n) {
            next_ranks.push(base_rank);
            k += 1;
        }

        let dangling_sum: f64 = 0.0;
        let u: usize = 0;
        while (u < n) {
            if (out_deg[u] == 0) {
                dangling_sum += ranks[u];
            } else {
                let share = damping_factor * ranks[u] / (out_deg[u] as f64);
                let nbrs = g.neighbors(u);
                let j: usize = 0;
                while (j < nbrs.len) {
                    let v = nbrs[j];
                    if (v < n) {
                        next_ranks[v] += share;
                    }
                    j += 1;
                }
            }
            u += 1;
        }

        let dangling_share = damping_factor * dangling_sum / nf;
        let m: usize = 0;
        while (m < n) {
            next_ranks[m] += dangling_share;
            m += 1;
        }
        ranks = next_ranks;
        iter += 1;
    }
    return ranks;
}

/// Result of `dag_transitive_reduction_closure` (`algo::tred`).
@[Clone, Debug]
pub struct TredResult {
    /// Transitive reduction DAG (minimal edge set preserving reachability).
    pub reduction: AdjView;
    /// Transitive closure DAG (all reachable pairs connected directly).
    pub closure: AdjView;
}

/// Convert a DAG into a topologically-ordered `AdjView` where every edge `(u, v)`
/// satisfies `u < v` (`petgraph::algo::tred::dag_to_toposorted_adjacency_list`).
///
/// Returns `null` if `g` is not a DAG.
pub fn dag_to_toposorted_adjacency_list(g: AdjView): AdjView? {
    let topo_opt = toposort(g);
    if (order := topo_opt) {
        let n = order.len;
        let inv: []usize = [];
        let i: usize = 0;
        while (i < g.node_bound_val) {
            inv.push(0);
            i += 1;
        }
        let pos: usize = 0;
        while (pos < n) {
            inv[order[pos]] = pos;
            pos += 1;
        }
        let res = AdjView.new(n, true);
        let p: usize = 0;
        while (p < n) {
            let orig_u = order[p];
            let nbrs = g.neighbors(orig_u);
            let j: usize = 0;
            while (j < nbrs.len) {
                let orig_v = nbrs[j];
                if (orig_v < inv.len) {
                    res.add_edge(p, inv[orig_v], 1.0);
                }
                j += 1;
            }
            p += 1;
        }
        return res;
    }
    return null;
}

/// Compute both the transitive reduction and transitive closure of a topologically-ordered DAG
/// (`petgraph::algo::tred::dag_transitive_reduction_closure`).
///
/// Expects `g` to be topologically ordered (every edge `(u, v)` has `u < v`).
pub fn dag_transitive_reduction_closure(g: AdjView): TredResult {
    let n = g.node_bound_val;
    let tred = AdjView.new(n, true);
    let tclos = AdjView.new(n, true);
    let mark = FixedBitSet.with_capacity(n);

    // Process nodes in reverse topological order.
    let i = n;
    while (i > 0) {
        i -= 1;
        mark.clear();
        // Sort neighbors of `i` in ascending topological order.
        let nbrs = g.neighbors(i);
        let sorted: []usize = [];
        let s_k: usize = 0;
        while (s_k < nbrs.len) {
            sorted.push(nbrs[s_k]);
            s_k += 1;
        }
        let a: usize = 1;
        while (a < sorted.len) {
            let key = sorted[a];
            let b = a;
            while (b > 0 && sorted[b - 1] > key) {
                sorted[b] = sorted[b - 1];
                b -= 1;
            }
            sorted[b] = key;
            a += 1;
        }

        let j: usize = 0;
        while (j < sorted.len) {
            let x = sorted[j];
            if (x < n && !mark.contains(x)) {
                tred.add_edge(i, x, 1.0);
                tclos.add_edge(i, x, 1.0);
                mark.insert(x);
                let x_reach = tclos.neighbors(x);
                let r: usize = 0;
                while (r < x_reach.len) {
                    let y = x_reach[r];
                    if (y < n && !mark.contains(y)) {
                        mark.insert(y);
                        tclos.add_edge(i, y, 1.0);
                    }
                    r += 1;
                }
            }
            j += 1;
        }
    }

    return TredResult{ reduction: tred, closure: tclos };
}
