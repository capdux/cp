// Source: crates.io/petgraph (https://github.com/petgraph/petgraph)
// Compressed Sparse Row (CSR) graph representation (petgraph::csr).
// Provides Csr<N, E>, EdgesNotSorted, CsrEdgeRef<E>, from_sorted_edges,
// binary-search edge lookup, and zero-overhead row slice neighbor iteration.

import { Direction, NodeIndex, EdgeIndex, WeightedEdge, FixedBitSet } from "./core.cp";
import { AdjView } from "./visit_traits.cp";

const FEATURE_STD: bool = true;

/// Error returned when `Csr::from_sorted_edges` receives unsorted edges (`csr::EdgesNotSorted`).
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct EdgesNotSorted {
    /// Index of the first out-of-order edge.
    pub bad_index: usize = 0;

    /// Construct a new `EdgesNotSorted` error.
    pub static fn new(bad_index: usize): EdgesNotSorted {
        return EdgesNotSorted{ bad_index: bad_index };
    }
}

/// Edge reference for `Csr<N, E>` (`csr::EdgeReference`).
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct CsrEdgeRef<E> {
    /// Edge index inside the CSR column/edge arrays.
    pub index: usize;
    /// Source node index.
    pub source_id: usize;
    /// Target node index.
    pub target_id: usize;
    /// Associated edge weight.
    pub weight_val: E;

    /// Return the source node index.
    pub fn source(): usize {
        return _.source_id;
    }

    /// Return the target node index.
    pub fn target(): usize {
        return _.target_id;
    }

    /// Return the edge index.
    pub fn id(): usize {
        return _.index;
    }

    /// Return the edge weight.
    pub fn weight(): E {
        return _.weight_val;
    }
}

/// Compressed Sparse Row (CSR) is a sparse adjacency matrix graph (`petgraph::csr::Csr<N, E, Ty, Ix>`).
///
/// The CSR graph stores outgoing adjacency lists contiguously:
/// - `column` contains target node indices sorted per source node.
/// - `edges` contains the corresponding edge weights parallel to `column`.
/// - `row` has length `node_count() + 1`, where `row[u]..row[u + 1]` is the slice of
///   outgoing edges of node `u`.
@[Clone, Debug]
pub struct Csr<N, E> {
    /// Column of next edge (target node index).
    pub column: []usize;
    /// Weight of each edge, parallel to `column`.
    pub edges: []E;
    /// Cumulative edge offset of each node (`row.len == node_weights.len + 1`).
    pub row: []usize;
    /// Node weights indexed by node id.
    pub node_weights: []N;
    /// `true` for directed CSR, `false` for undirected CSR.
    pub directed: bool = true;

    /// Create an empty directed `Csr` graph.
    pub static fn new(): Csr<N, E> {
        let r: []usize = [];
        r.push(0);
        return Csr<N, E>{
            column: [],
            edges: [],
            row: r,
            node_weights: [],
            directed: true,
        };
    }

    /// Create an empty undirected `Csr` graph.
    pub static fn new_undirected(): Csr<N, E> {
        let r: []usize = [];
        r.push(0);
        return Csr<N, E>{
            column: [],
            edges: [],
            row: r,
            node_weights: [],
            directed: false,
        };
    }

    /// Create a new `Csr` with `n` nodes initialized to `default_node` and no edges (`Csr::with_nodes`).
    pub static fn with_nodes(n: usize, default_node: N, directed: bool): Csr<N, E> {
        let r: []usize = [];
        let nw: []N = [];
        let i: usize = 0;
        while (i < n) {
            r.push(0);
            nw.push(default_node);
            i += 1;
        }
        r.push(0);
        return Csr<N, E>{
            column: [],
            edges: [],
            row: r,
            node_weights: nw,
            directed: directed,
        };
    }

    /// Return the number of nodes in the CSR graph.
    pub fn node_count(): usize {
        return _.node_weights.len;
    }

    /// Return the number of edges in the CSR graph.
    pub fn edge_count(): usize {
        if (_.directed) {
            return _.edges.len;
        }
        return _.edges.len / 2;
    }

    /// Return `true` if the CSR graph is directed.
    pub fn is_directed(): bool {
        return _.directed;
    }

    /// Return the node weight for node `a`, or `null` if out of bounds.
    pub fn node_weight(a: usize): N? {
        if (a >= _.node_weights.len) {
            return null;
        }
        return _.node_weights[a];
    }

    /// Set the node weight for node `a`, returning `true` if in bounds.
    pub fn set_node_weight(*_, a: usize, weight: N): bool {
        if (a >= _.node_weights.len) {
            return false;
        }
        _.node_weights[a] = weight;
        return true;
    }

    /// Return the edge weight at CSR edge index `e`, or `null` if out of bounds.
    pub fn edge_weight(e: usize): E? {
        if (e >= _.edges.len) {
            return null;
        }
        return _.edges[e];
    }

    /// Set the edge weight at CSR edge index `e`, returning `true` if in bounds.
    pub fn set_edge_weight(*_, e: usize, weight: E): bool {
        if (e >= _.edges.len) {
            return false;
        }
        _.edges[e] = weight;
        return true;
    }

    /// Add a new node with `weight` to the CSR graph and return its index.
    pub fn add_node(*_, weight: N): usize {
        let idx = _.node_weights.len;
        _.node_weights.push(weight);
        let last_off = _.column.len;
        _.row.push(last_off);
        return idx;
    }

    /// Internal binary search within `column[lo..hi]` for target `b`.
    /// Returns the index if found, or `null` if not found.
    fn binary_search_row(lo: usize, hi: usize, target: usize): usize? {
        let left = lo;
        let right = hi;
        while (left < right) {
            let mid = left + (right - left) / 2;
            let val = _.column[mid];
            if (val == target) {
                return mid;
            }
            if (val < target) {
                left = mid + 1;
            } else {
                right = mid;
            }
        }
        return null;
    }

    /// Internal lower_bound within `column[lo..hi]` for insertion position of `target`.
    fn lower_bound_row(lo: usize, hi: usize, target: usize): usize {
        let left = lo;
        let right = hi;
        while (left < right) {
            let mid = left + (right - left) / 2;
            if (_.column[mid] < target) {
                left = mid + 1;
            } else {
                right = mid;
            }
        }
        return left;
    }

    /// Insert a single directed edge `(a, b, weight)` maintaining sorted order per row.
    /// Returns `true` if a new edge was inserted, `false` if `(a, b)` already existed (weight updated).
    fn insert_directed_edge(*_, a: usize, b: usize, weight: E): bool {
        if (a >= _.node_weights.len || b >= _.node_weights.len) {
            return false;
        }
        let lo = _.row[a];
        let hi = _.row[a + 1];
        let pos = _.lower_bound_row(lo, hi, b);
        if (pos < hi && _.column[pos] == b) {
            _.edges[pos] = weight;
            return false;
        }

        // Shift tail right by 1 to insert at `pos`.
        _.column.push(b);
        _.edges.push(weight);
        let k = _.column.len - 1;
        while (k > pos) {
            _.column[k] = _.column[k - 1];
            _.edges[k] = _.edges[k - 1];
            k -= 1;
        }
        _.column[pos] = b;
        _.edges[pos] = weight;

        // Increment cumulative row offsets for all nodes > `a`.
        let r = a + 1;
        while (r < _.row.len) {
            _.row[r] += 1;
            r += 1;
        }
        return true;
    }

    /// Add an edge from `a` to `b` with `weight` (`Csr::add_edge`).
    ///
    /// Computes in **O(|E| + |V|)** time due to CSR array shifting.
    /// Returns `true` if the edge was newly inserted, `false` if it already existed.
    pub fn add_edge(*_, a: usize, b: usize, weight: E): bool {
        let inserted = _.insert_directed_edge(a, b, weight);
        if (!_.directed && a != b) {
            * = _.insert_directed_edge(b, a, weight);
        }
        return inserted;
    }

    /// Return `true` if there is an edge from `a` to `b` in **O(log(out_degree(a)))** time.
    pub fn contains_edge(a: usize, b: usize): bool {
        return _.find_edge(a, b) != null;
    }

    /// Find the CSR edge index for `(a, b)` using binary search, or `null` if absent.
    pub fn find_edge(a: usize, b: usize): usize? {
        if (a >= _.node_weights.len || b >= _.node_weights.len) {
            return null;
        }
        let lo = _.row[a];
        let hi = _.row[a + 1];
        return _.binary_search_row(lo, hi, b);
    }

    /// Return the out-degree (number of outgoing edges) of node `a` in **O(1)** time.
    pub fn out_degree(a: usize): usize {
        if (a >= _.node_weights.len) {
            return 0;
        }
        return _.row[a + 1] - _.row[a];
    }

    /// Return the neighbors of node `a` as a slice.
    pub fn neighbors_slice(a: usize): []usize {
        if (a >= _.node_weights.len) {
            return [];
        }
        let lo = _.row[a];
        let hi = _.row[a + 1];
        let out: []usize = [];
        let i = lo;
        while (i < hi) {
            out.push(_.column[i]);
            i += 1;
        }
        return out;
    }

    /// Return all outgoing `CsrEdgeRef<E>` descriptors for node `a`.
    pub fn edges_of(a: usize): []CsrEdgeRef<E> {
        if (a >= _.node_weights.len) {
            return [];
        }
        let lo = _.row[a];
        let hi = _.row[a + 1];
        let out: []CsrEdgeRef<E> = [];
        let i = lo;
        while (i < hi) {
            out.push(CsrEdgeRef<E>{
                index: i,
                source_id: a,
                target_id: _.column[i],
                weight_val: _.edges[i],
            });
            i += 1;
        }
        return out;
    }

    /// Return all `CsrEdgeRef<E>` descriptors in the graph.
    pub fn all_edge_references(): []CsrEdgeRef<E> {
        let out: []CsrEdgeRef<E> = [];
        let u: usize = 0;
        while (u < _.node_weights.len) {
            let lo = _.row[u];
            let hi = _.row[u + 1];
            let i = lo;
            while (i < hi) {
                out.push(CsrEdgeRef<E>{
                    index: i,
                    source_id: u,
                    target_id: _.column[i],
                    weight_val: _.edges[i],
                });
                i += 1;
            }
            u += 1;
        }
        return out;
    }

    /// Build a directed `Csr<N, E>` from edges sorted by `(source, target)` (`Csr::from_sorted_edges`).
    ///
    /// Returns `null` if the input edges are not sorted in ascending `(source, target)` order.
    pub static fn from_sorted_edges(sorted_edges: []WeightedEdge<usize, E>, default_node: N): Csr<N, E>? {
        if (sorted_edges.len == 0) {
            return Csr<N, E>.new();
        }
        let max_node: usize = 0;
        let i: usize = 0;
        while (i < sorted_edges.len) {
            let e = sorted_edges[i];
            if (i > 0) {
                let prev = sorted_edges[i - 1];
                if (e.source < prev.source || (e.source == prev.source && e.target < prev.target)) {
                    return null;
                }
            }
            if (e.source > max_node) {
                max_node = e.source;
            }
            if (e.target > max_node) {
                max_node = e.target;
            }
            i += 1;
        }

        let n = max_node + 1;
        let nw: []N = [];
        let row: []usize = [];
        let col: []usize = [];
        let ew: []E = [];

        let k: usize = 0;
        while (k < n) {
            nw.push(default_node);
            row.push(0);
            k += 1;
        }
        row.push(0);

        let cur_row: usize = 0;
        let j: usize = 0;
        while (j < sorted_edges.len) {
            let e = sorted_edges[j];
            while (cur_row < e.source) {
                cur_row += 1;
                row[cur_row] = col.len;
            }
            col.push(e.target);
            ew.push(e.weight);
            j += 1;
        }
        while (cur_row < n) {
            cur_row += 1;
            row[cur_row] = col.len;
        }

        return Csr<N, E>{
            column: col,
            edges: ew,
            row: row,
            node_weights: nw,
            directed: true,
        };
    }

    /// Export this `Csr` graph as an `AdjView` for `visit` & `algo` routines.
    pub fn to_adj_view(): AdjView {
        let view = AdjView.new(_.node_weights.len, _.directed);
        let u: usize = 0;
        while (u < _.node_weights.len) {
            let lo = _.row[u];
            let hi = _.row[u + 1];
            let i = lo;
            while (i < hi) {
                view.adj[u].push(_.column[i]);
                view.weights[u].push(1.0);
                i += 1;
            }
            u += 1;
        }
        return view;
    }
}
