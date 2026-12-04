// Source: crates.io/petgraph (https://github.com/petgraph/petgraph)
// Extended Graph<N, E> operations, transformations, and structural builders
// (petgraph::graph_impl::mod — map, filter_map, induced_subgraph, line_graph,
// contract_edge, split_edge, degree queries, structural equality, and safe try_add).

import {
    Direction,
    NodeIndex,
    EdgeIndex,
    WeightedEdge,
    FixedBitSet,
    Ordering,
} from "./core.cp";
import { AdjView } from "./visit_traits.cp";
import { AdjacencyMatrix } from "./visit_traversal.cp";
import { Node, Edge, Graph, EdgeEndpoints } from "./graph.cp";

const FEATURE_STD: bool = true;

/// Error returned by fallible graph insertion methods (`try_add_node`, `try_add_edge`).
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub enum GraphCapacityError {
    /// Maximum node index limit reached (`u32::MAX - 1`).
    NodeLimitReached = 0,
    /// Maximum edge index limit reached (`u32::MAX - 1`).
    EdgeLimitReached = 1,
    /// Referenced endpoint node does not exist.
    InvalidEndpoint = 2,
}

/// Pair of mutable weight references simulated via index-checked update (`index_twice_mut`).
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct NodeWeightPair<N> {
    /// Weight of the first node.
    pub first: N;
    /// Weight of the second node.
    pub second: N;
}

/// Degree statistics for a single vertex in a graph.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct VertexDegree {
    /// Number of outgoing edges.
    pub out_deg: usize;
    /// Number of incoming edges.
    pub in_deg: usize;
    /// Total degree (`out_deg + in_deg` for directed, incident count for undirected).
    pub total_deg: usize;
}

/// Return the out-degree, in-degree, and total degree of node `a` in `g`.
pub fn graph_vertex_degree<N, E>(g: Graph<N, E>, a: NodeIndex): VertexDegree {
    let out_d = g.neighbors_directed(a, Direction.Outgoing).len;
    let in_d = g.neighbors_directed(a, Direction.Incoming).len;
    if (g.is_directed()) {
        return VertexDegree{ out_deg: out_d, in_deg: in_d, total_deg: out_d + in_d };
    }
    let undir = g.neighbors_undirected(a).len;
    return VertexDegree{ out_deg: undir, in_deg: undir, total_deg: undir };
}

/// Return the maximum degree across all nodes in `g`.
pub fn graph_max_degree<N, E>(g: Graph<N, E>): usize {
    let best: usize = 0;
    let i: usize = 0;
    while (i < g.node_count()) {
        let d = graph_vertex_degree(g, NodeIndex.new(i)).total_deg;
        if (d > best) {
            best = d;
        }
        i += 1;
    }
    return best;
}

/// Return the minimum degree across all nodes in `g` (`0` if empty).
pub fn graph_min_degree<N, E>(g: Graph<N, E>): usize {
    if (g.node_count() == 0) {
        return 0;
    }
    let best = graph_vertex_degree(g, NodeIndex.new(0)).total_deg;
    let i: usize = 1;
    while (i < g.node_count()) {
        let d = graph_vertex_degree(g, NodeIndex.new(i)).total_deg;
        if (d < best) {
            best = d;
        }
        i += 1;
    }
    return best;
}

/// Return the sorted degree sequence of `g` in descending order.
pub fn graph_degree_sequence<N, E>(g: Graph<N, E>): []usize {
    let seq: []usize = [];
    let i: usize = 0;
    while (i < g.node_count()) {
        seq.push(graph_vertex_degree(g, NodeIndex.new(i)).total_deg);
        i += 1;
    }
    // Insertion sort descending.
    let k: usize = 1;
    while (k < seq.len) {
        let key = seq[k];
        let j = k;
        while (j > 0 && seq[j - 1] < key) {
            seq[j] = seq[j - 1];
            j -= 1;
        }
        seq[j] = key;
        k += 1;
    }
    return seq;
}

/// Return the weights of two distinct nodes `a` and `b` (`Graph::index_twice_mut` read counterpart).
/// Returns `null` if `a == b` or either index is out of bounds.
pub fn graph_index_twice<N, E>(g: Graph<N, E>, a: NodeIndex, b: NodeIndex): NodeWeightPair<N>? {
    if (a.eq(b)) {
        return null;
    }
    let wa = g.node_weight(a);
    let wb = g.node_weight(b);
    if (x := wa) {
        if (y := wb) {
            return NodeWeightPair<N>{ first: x, second: y };
        }
    }
    return null;
}

/// Fallible node insertion checking against `u32::MAX - 1` (`Graph::try_add_node`).
pub fn graph_try_add_node(g: *Graph<i64, i64>, weight: i64): NodeIndex? {
    if (g.node_count() >= 0xfffffffe) {
        return null;
    }
    return g.add_node(weight);
}

/// Fallible edge insertion verifying both endpoints exist (`Graph::try_add_edge`).
pub fn graph_try_add_edge(
    g: *Graph<i64, i64>,
    a: NodeIndex,
    b: NodeIndex,
    weight: i64
): EdgeIndex? {
    if (a.index() >= g.node_count() || b.index() >= g.node_count()) {
        return null;
    }
    if (g.edge_count() >= 0xfffffffe) {
        return null;
    }
    return g.add_edge(a, b, weight);
}

/// Create a directed `Graph<N, E>` from a slice of `WeightedEdge<usize, E>` (`Graph::from_edges`).
pub fn graph_from_edges(
    edge_list: []WeightedEdge<usize, i64>,
    default_node: i64,
    directed: bool
): Graph<i64, i64> {
    let g = Graph<i64, i64>.with_capacity(edge_list.len, edge_list.len, directed);
    g.extend_with_edges(edge_list, default_node);
    return g;
}

/// Clone a `Graph<N, E>` into an independent deep copy preserving all indices and edge order.
pub fn graph_clone<N, E>(g: Graph<N, E>): Graph<N, E> {
    let out = Graph<N, E>.with_capacity(g.node_count(), g.edge_count(), g.is_directed());
    let i: usize = 0;
    while (i < g.nodes.len) {
        * = out.add_node(g.nodes[i].weight);
        i += 1;
    }
    let j: usize = 0;
    while (j < g.edges.len) {
        let ed = g.edges[j];
        * = out.add_edge(ed.node[0], ed.node[1], ed.weight);
        j += 1;
    }
    return out;
}

/// Convert a `Graph<N, E>` to a new graph with toggled directionality (`Graph::into_edge_type`).
pub fn graph_into_edge_type<N, E>(g: Graph<N, E>, new_directed: bool): Graph<N, E> {
    let out = Graph<N, E>.with_capacity(g.node_count(), g.edge_count(), new_directed);
    let i: usize = 0;
    while (i < g.nodes.len) {
        * = out.add_node(g.nodes[i].weight);
        i += 1;
    }
    let j: usize = 0;
    while (j < g.edges.len) {
        let ed = g.edges[j];
        * = out.add_edge(ed.node[0], ed.node[1], ed.weight);
        j += 1;
    }
    return out;
}

/// Map all node weights and edge weights into a new `Graph<N2, E2>` using precomputed weight arrays
/// (`Graph::map` equivalent).
pub fn graph_map_weights(
    g: Graph<i64, i64>,
    new_node_weights: []i64,
    new_edge_weights: []i64
): Graph<i64, i64>? {
    if (new_node_weights.len != g.node_count() || new_edge_weights.len != g.edge_count()) {
        return null;
    }
    let out = Graph<i64, i64>.with_capacity(g.node_count(), g.edge_count(), g.is_directed());
    let i: usize = 0;
    while (i < new_node_weights.len) {
        * = out.add_node(new_node_weights[i]);
        i += 1;
    }
    let j: usize = 0;
    while (j < g.edges.len) {
        let ed = g.edges[j];
        * = out.add_edge(ed.node[0], ed.node[1], new_edge_weights[j]);
        j += 1;
    }
    return out;
}

/// Filter and map nodes and edges into a compact new `Graph<N, E>` (`Graph::filter_map` equivalent).
///
/// Nodes where `keep_nodes[i]` is `false` are omitted along with all their incident edges;
/// edges where `keep_edges[j]` is `false` are also omitted.
pub fn graph_filter_map<N, E>(
    g: Graph<N, E>,
    keep_nodes: []bool,
    keep_edges: []bool
): Graph<N, E> {
    let out = Graph<N, E>.with_capacity(g.node_count(), g.edge_count(), g.is_directed());
    let remap: []usize = [];
    let SENTINEL: usize = 0xffffffffffffffff;
    let i: usize = 0;
    while (i < g.nodes.len) {
        let keep = (i < keep_nodes.len) && keep_nodes[i];
        if (keep) {
            let new_ix = out.add_node(g.nodes[i].weight);
            remap.push(new_ix.index());
        } else {
            remap.push(SENTINEL);
        }
        i += 1;
    }

    let j: usize = 0;
    while (j < g.edges.len) {
        let keep_e = (j >= keep_edges.len) || keep_edges[j];
        if (keep_e) {
            let ed = g.edges[j];
            let su = ed.node[0].index();
            let tv = ed.node[1].index();
            if (su < remap.len && tv < remap.len) {
                let nu = remap[su];
                let nv = remap[tv];
                if (nu != SENTINEL && nv != SENTINEL) {
                    * = out.add_edge(NodeIndex.new(nu), NodeIndex.new(nv), ed.weight);
                }
            }
        }
        j += 1;
    }
    return out;
}

/// Extract the vertex-induced subgraph containing only nodes listed in `subset`.
pub fn graph_induced_subgraph<N, E>(g: Graph<N, E>, subset: []NodeIndex): Graph<N, E> {
    let keep_n: []bool = [];
    let i: usize = 0;
    while (i < g.node_count()) {
        keep_n.push(false);
        i += 1;
    }
    let k: usize = 0;
    while (k < subset.len) {
        let ix = subset[k].index();
        if (ix < keep_n.len) {
            keep_n[ix] = true;
        }
        k += 1;
    }
    let keep_e: []bool = [];
    return graph_filter_map(g, keep_n, keep_e);
}

/// Return a transposed copy of `g` with all edge directions reversed (`Graph::reverse` non-mutating).
pub fn graph_transpose<N, E>(g: Graph<N, E>): Graph<N, E> {
    let out = graph_clone(g);
    out.reverse();
    return out;
}

/// Subdivide edge `e = (u, v)` by inserting a new node with `mid_weight` and replacing `e`
/// with two edges `(u, mid, w1)` and `(mid, v, w2)`.
/// Returns the new midpoint `NodeIndex`, or `null` if `e` does not exist.
pub fn graph_split_edge(
    g: *Graph<i64, i64>,
    e: EdgeIndex,
    mid_weight: i64,
    w1: i64,
    w2: i64
): NodeIndex? {
    let ep_opt = g.edge_endpoints(e);
    if (ep := ep_opt) {
        * = g.remove_edge(e);
        let mid = g.add_node(mid_weight);
        * = g.add_edge(ep.source, mid, w1);
        * = g.add_edge(mid, ep.target, w2);
        return mid;
    }
    return null;
}

/// Contract two vertices `u` and `v` by redirecting all edges incident to `v` onto `u`
/// (dropping self-loops between `u` and `v` if `drop_self_loops` is `true`) and removing `v`.
/// Returns `true` if contraction succeeded.
pub fn graph_contract_nodes<N, E>(
    g: *Graph<N, E>,
    u: NodeIndex,
    v: NodeIndex,
    drop_self_loops: bool
): bool {
    if (u.eq(v) || u.index() >= g.node_count() || v.index() >= g.node_count()) {
        return false;
    }
    // Collect edges incident to `v`.
    let redirect_src: []NodeIndex = [];
    let redirect_dst: []NodeIndex = [];
    let redirect_w: []E = [];

    let i: usize = 0;
    while (i < g.edges.len) {
        let ed = g.edges[i];
        let s = ed.node[0];
        let t = ed.node[1];
        if (s.eq(v) || t.eq(v)) {
            let ns = s;
            let nt = t;
            if (ns.eq(v)) {
                ns = u;
            }
            if (nt.eq(v)) {
                nt = u;
            }
            if (!drop_self_loops || !ns.eq(nt)) {
                redirect_src.push(ns);
                redirect_dst.push(nt);
                redirect_w.push(ed.weight);
            }
        }
        i += 1;
    }

    // Track where `u` ends up after swap-removing `v`.
    let last_ix = g.node_count() - 1;
    let u_after = u;
    if (u.index() == last_ix) {
        u_after = v;
    }
    * = g.remove_node(v);

    let k: usize = 0;
    while (k < redirect_src.len) {
        let rs = redirect_src[k];
        let rt = redirect_dst[k];
        if (rs.index() == last_ix) {
            rs = u_after;
        }
        if (rt.index() == last_ix) {
            rt = u_after;
        }
        if (rs.index() < g.node_count() && rt.index() < g.node_count()) {
            * = g.add_edge(rs, rt, redirect_w[k]);
        }
        k += 1;
    }
    return true;
}

/// Build the line graph `L(g)` whose vertices correspond to edges of `g`,
/// with an edge between `e1` and `e2` whenever they share a vertex (for undirected `g`)
/// or `e1.target == e2.source` (for directed `g`).
pub fn graph_line_graph<N, E>(g: Graph<N, E>): AdjView {
    let m = g.edge_count();
    let line = AdjView.new(m, g.is_directed());
    let i: usize = 0;
    while (i < m) {
        let e1 = g.edges[i];
        let j: usize = 0;
        while (j < m) {
            if (i != j) {
                let e2 = g.edges[j];
                if (g.is_directed()) {
                    if (e1.node[1].eq(e2.node[0])) {
                        line.add_edge(i, j, 1.0);
                    }
                } else if (i < j) {
                    let shares = e1.node[0].eq(e2.node[0])
                        || e1.node[0].eq(e2.node[1])
                        || e1.node[1].eq(e2.node[0])
                        || e1.node[1].eq(e2.node[1]);
                    if (shares) {
                        line.add_edge(i, j, 1.0);
                    }
                }
            }
            j += 1;
        }
        i += 1;
    }
    return line;
}

/// Build the bipartite double cover of `g` (2 * |V| vertices: `(u, 0)` and `(u, 1)`).
/// Every edge `(u, v)` in `g` generates edges `(u, 0) -> (v, 1)` and `(v, 0) -> (u, 1)`.
pub fn graph_bipartite_double_cover(g: AdjView): AdjView {
    let n = g.node_bound_val;
    let cover = AdjView.new(n * 2, g.directed);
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
                cover.add_edge(u, n + v, w);
                if (g.directed) {
                    cover.add_edge(n + u, v, w);
                }
            }
            j += 1;
        }
        u += 1;
    }
    return cover;
}

/// Check exact structural equality between two `Graph<N, E>` instances (same node/edge counts,
/// directionality, and adjacency matrix).
pub fn graph_structural_eq<N, E>(g0: Graph<N, E>, g1: Graph<N, E>): bool {
    if (g0.is_directed() != g1.is_directed()) {
        return false;
    }
    if (g0.node_count() != g1.node_count() || g0.edge_count() != g1.edge_count()) {
        return false;
    }
    let m0 = AdjacencyMatrix.from_adj_view(g0.to_adj_view());
    let m1 = AdjacencyMatrix.from_adj_view(g1.to_adj_view());
    let n = g0.node_count();
    let u: usize = 0;
    while (u < n) {
        let v: usize = 0;
        while (v < n) {
            if (m0.is_adjacent(u, v) != m1.is_adjacent(u, v)) {
                return false;
            }
            v += 1;
        }
        u += 1;
    }
    return true;
}

/// Collect all node weights of `g` into a fresh slice (`Graph::node_weights`).
pub fn graph_node_weights<N, E>(g: Graph<N, E>): []N {
    let out: []N = [];
    let i: usize = 0;
    while (i < g.nodes.len) {
        out.push(g.nodes[i].weight);
        i += 1;
    }
    return out;
}

/// Collect all edge weights of `g` into a fresh slice (`Graph::edge_weights`).
pub fn graph_edge_weights<N, E>(g: Graph<N, E>): []E {
    let out: []E = [];
    let i: usize = 0;
    while (i < g.edges.len) {
        out.push(g.edges[i].weight);
        i += 1;
    }
    return out;
}

/// Count the number of self-loops in `g`.
pub fn graph_self_loop_count<N, E>(g: Graph<N, E>): usize {
    let count: usize = 0;
    let i: usize = 0;
    while (i < g.edges.len) {
        if (g.edges[i].node[0].eq(g.edges[i].node[1])) {
            count += 1;
        }
        i += 1;
    }
    return count;
}

/// Return `true` if `g` has no self-loops and no parallel edges (is a simple graph).
pub fn graph_is_simple<N, E>(g: Graph<N, E>): bool {
    let n = g.node_count();
    let seen = FixedBitSet.with_capacity(n * n);
    let i: usize = 0;
    while (i < g.edges.len) {
        let u = g.edges[i].node[0].index();
        let v = g.edges[i].node[1].index();
        if (u == v) {
            return false;
        }
        let a = u;
        let b = v;
        if (!g.is_directed() && a > b) {
            let tmp = a;
            a = b;
            b = tmp;
        }
        if (seen.put(a * n + b)) {
            return false;
        }
        i += 1;
    }
    return true;
}
