// Source: crates.io/petgraph (https://github.com/petgraph/petgraph)
// Adjacency-matrix graph representation (petgraph::matrix_graph).
// Provides Sealed, Nullable, Zero, NotZero, not_zero_impl! / not_zero_impls! migrations,
// MatrixError, MatrixGraph<N, E>, DiMatrix, UnMatrix, and O(1) edge lookup/update.

import { Direction, NodeIndex, EdgeIndex, WeightedEdge, FixedBitSet, macro_sorted_vec } from "./core.cp";
import { AdjView } from "./visit_traits.cp";

const FEATURE_MATRIX_GRAPH: bool = true;

/// Sealed marker trait for `Nullable` (`matrix_graph::private::Sealed`).
pub trait Sealed {
    /// Marker check for sealed types.
    fn is_sealed(): bool;
}

/// Wrapper trait for types that can represent a nullable edge entry in `MatrixGraph` (`matrix_graph::Nullable`).
pub trait Nullable {
    /// Return `true` if this entry represents the null (absent edge) sentinel.
    fn is_null(): bool;
}

/// Trait for numeric types that have a zero value (`matrix_graph::Zero`).
pub trait Zero {
    /// Return the zero value of this type.
    fn zero_val(): i64;
    /// Return `true` if this value is zero.
    fn is_zero(): bool;
}

/// Space-optimized non-zero wrapper for `MatrixGraph` (`matrix_graph::NotZero<T>`).
///
/// Uses `0` as the sentinel for "no edge" instead of storing an extra `Option` discriminant byte.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct NotZero {
    /// Underlying integer (`0` represents null / absent).
    pub raw: i64 = 0;

    /// Construct a `NotZero` from a raw value.
    pub static fn new(v: i64): NotZero {
        return NotZero{ raw: v };
    }

    /// Return the null (`0`) sentinel.
    pub static fn null_val(): NotZero {
        return NotZero{ raw: 0 };
    }

    /// Unwrap the inner value if non-zero, else `null`.
    pub fn get(): i64? {
        if (_.raw == 0) {
            return null;
        }
        return _.raw;
    }
}

impl Sealed for NotZero {
    fn is_sealed(): bool {
        return true;
    }
}

impl Nullable for NotZero {
    fn is_null(): bool {
        return _.raw == 0;
    }
}

impl Zero for NotZero {
    fn zero_val(): i64 {
        return 0;
    }

    fn is_zero(): bool {
        return _.raw == 0;
    }
}

/// Migrated from `matrix_graph.rs: macro_rules! not_zero_impl!` and `not_zero_impls!`.
/// Checks whether an integer value is non-zero and wraps it into `NotZero`.
pub fn macro_not_zero_u8(v: u8): NotZero {
    return NotZero.new(v as i64);
}

/// Migrated from `matrix_graph.rs: macro_rules! not_zero_impls!` for `u16`.
pub fn macro_not_zero_u16(v: u16): NotZero {
    return NotZero.new(v as i64);
}

/// Migrated from `matrix_graph.rs: macro_rules! not_zero_impls!` for `u32`.
pub fn macro_not_zero_u32(v: u32): NotZero {
    return NotZero.new(v as i64);
}

/// Migrated from `matrix_graph.rs: macro_rules! not_zero_impls!` for `i32`.
pub fn macro_not_zero_i32(v: i32): NotZero {
    return NotZero.new(v as i64);
}

/// Migrated from `matrix_graph.rs: macro_rules! not_zero_impls!` for `i64`.
pub fn macro_not_zero_i64(v: i64): NotZero {
    return NotZero.new(v);
}

/// Error returned by `MatrixGraph` operations (`matrix_graph::MatrixError`).
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub enum MatrixError {
    /// Attempted to add an edge that already exists when calling `add_edge`.
    EdgeAlreadyExists = 0,
    /// Node index out of bounds or removed.
    InvalidNodeIndex = 1,
    /// Edge does not exist.
    EdgeNotFound = 2,
}

/// Edge descriptor returned by `MatrixGraph::edges`.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct MatrixEdgeRef<E> {
    /// Source node index.
    pub source_id: NodeIndex;
    /// Target node index.
    pub target_id: NodeIndex;
    /// Edge weight.
    pub weight_val: E;

    /// Return the source node index.
    pub fn source(): NodeIndex {
        return _.source_id;
    }

    /// Return the target node index.
    pub fn target(): NodeIndex {
        return _.target_id;
    }

    /// Return the edge weight.
    pub fn weight(): E {
        return _.weight_val;
    }
}

/// `MatrixGraph<N, E>` is a graph datastructure backed by a dense adjacency matrix
/// (`petgraph::matrix_graph::MatrixGraph<N, E, Ty, Null, Ix>`).
///
/// Edge existence lookup, insertion, and removal all execute in **O(1)** time.
/// Node slots are recycled via a free-list (`free_nodes`), keeping `NodeIndex` stable across removals.
@cfg(FEATURE_MATRIX_GRAPH)
@[Clone, Debug]
pub struct MatrixGraph<N, E> {
    /// Flattened `node_cap * node_cap` adjacency matrix of optional edge weights.
    pub node_adjacencies: []E?;
    /// Current matrix dimension (`node_adjacencies.len == node_cap * node_cap`).
    pub node_cap: usize = 0;
    /// Node weight slots (`null` when vacant).
    pub nodes: []N?;
    /// Number of currently active nodes.
    pub nb_nodes: usize = 0;
    /// Number of currently active edges.
    pub nb_edges: usize = 0;
    /// Recycled vacant node indices.
    pub free_nodes: []usize;
    /// `true` for `DiMatrix`, `false` for `UnMatrix`.
    pub directed: bool = true;

    /// Create a new empty directed `MatrixGraph`.
    pub static fn new(): MatrixGraph<N, E> {
        return MatrixGraph<N, E>{
            node_adjacencies: [],
            node_cap: 0,
            nodes: [],
            nb_nodes: 0,
            nb_edges: 0,
            free_nodes: [],
            directed: true,
        };
    }

    /// Create a new empty undirected `MatrixGraph`.
    pub static fn new_undirected(): MatrixGraph<N, E> {
        return MatrixGraph<N, E>{
            node_adjacencies: [],
            node_cap: 0,
            nodes: [],
            nb_nodes: 0,
            nb_edges: 0,
            free_nodes: [],
            directed: false,
        };
    }

    /// Create a new `MatrixGraph` with initial node capacity `cap`.
    pub static fn with_capacity(cap: usize, directed: bool): MatrixGraph<N, E> {
        let adj: []E? = [];
        let total = cap * cap;
        let i: usize = 0;
        while (i < total) {
            adj.push(null);
            i += 1;
        }
        return MatrixGraph<N, E>{
            node_adjacencies: adj,
            node_cap: cap,
            nodes: [],
            nb_nodes: 0,
            nb_edges: 0,
            free_nodes: [],
            directed: directed,
        };
    }

    /// Return the number of active nodes in the graph.
    pub fn node_count(): usize {
        return _.nb_nodes;
    }

    /// Return the number of active edges in the graph.
    pub fn edge_count(): usize {
        return _.nb_edges;
    }

    /// Return the current matrix dimension capacity.
    pub fn node_capacity(): usize {
        return _.node_cap;
    }

    /// Return `true` if the graph is directed.
    pub fn is_directed(): bool {
        return _.directed;
    }

    /// Grow the flattened adjacency matrix to dimension `new_cap * new_cap`.
    fn grow_matrix(*_, new_cap: usize) {
        if (new_cap <= _.node_cap) {
            return;
        }
        let old_cap = _.node_cap;
        let new_adj: []E? = [];
        let total = new_cap * new_cap;
        let i: usize = 0;
        while (i < total) {
            new_adj.push(null);
            i += 1;
        }
        let r: usize = 0;
        while (r < old_cap) {
            let c: usize = 0;
            while (c < old_cap) {
                new_adj[r * new_cap + c] = _.node_adjacencies[r * old_cap + c];
                c += 1;
            }
            r += 1;
        }
        _.node_adjacencies = new_adj;
        _.node_cap = new_cap;
    }

    /// Return `true` if node `a` exists and is active.
    pub fn contains_node(a: NodeIndex): bool {
        let ix = a.index();
        if (ix >= _.nodes.len) {
            return false;
        }
        return _.nodes[ix] != null;
    }

    /// Add a new node with `weight` to the graph and return its `NodeIndex`.
    pub fn add_node(*_, weight: N): NodeIndex {
        if (_.free_nodes.len > 0) {
            let popped = _.free_nodes.pop();
            if (slot := popped) {
                _.nodes[slot] = weight;
                _.nb_nodes += 1;
                return NodeIndex.new(slot);
            }
        }
        let slot = _.nodes.len;
        if (slot >= _.node_cap) {
            let next_cap = _.node_cap * 2;
            if (next_cap < 4) {
                next_cap = 4;
            }
            if (next_cap <= slot) {
                next_cap = slot + 1;
            }
            _.grow_matrix(next_cap);
        }
        _.nodes.push(weight);
        _.nb_nodes += 1;
        return NodeIndex.new(slot);
    }

    /// Remove node `a` and all incident edges, returning its weight if it existed.
    pub fn remove_node(*_, a: NodeIndex): N? {
        let ai = a.index();
        if (ai >= _.nodes.len || _.nodes[ai] == null) {
            return null;
        }
        let prev = _.nodes[ai];
        _.nodes[ai] = null;
        _.nb_nodes -= 1;
        _.free_nodes.push(ai);

        // Clear row `ai` and column `ai`.
        let i: usize = 0;
        while (i < _.nodes.len) {
            let row_pos = ai * _.node_cap + i;
            if (_.node_adjacencies[row_pos] != null) {
                _.node_adjacencies[row_pos] = null;
                if (_.directed || i == ai) {
                    _.nb_edges -= 1;
                } else {
                    _.node_adjacencies[i * _.node_cap + ai] = null;
                    _.nb_edges -= 1;
                }
            }
            if (_.directed && i != ai) {
                let col_pos = i * _.node_cap + ai;
                if (_.node_adjacencies[col_pos] != null) {
                    _.node_adjacencies[col_pos] = null;
                    _.nb_edges -= 1;
                }
            }
            i += 1;
        }
        return prev;
    }

    /// Return the weight of node `a`, or `null` if absent.
    pub fn node_weight(a: NodeIndex): N? {
        let ix = a.index();
        if (ix >= _.nodes.len) {
            return null;
        }
        return _.nodes[ix];
    }

    /// Update the weight of node `a`, returning `true` if active.
    pub fn set_node_weight(*_, a: NodeIndex, weight: N): bool {
        let ix = a.index();
        if (ix >= _.nodes.len || _.nodes[ix] == null) {
            return false;
        }
        _.nodes[ix] = weight;
        return true;
    }

    /// Add or update an edge from `a` to `b` with `weight` (`MatrixGraph::update_edge`).
    /// Returns the previous edge weight if an edge already existed.
    pub fn update_edge(*_, a: NodeIndex, b: NodeIndex, weight: E): E? {
        if (!_.contains_node(a) || !_.contains_node(b)) {
            return null;
        }
        let ai = a.index();
        let bi = b.index();
        let pos = ai * _.node_cap + bi;
        let prev = _.node_adjacencies[pos];
        _.node_adjacencies[pos] = weight;
        if (!_.directed && ai != bi) {
            _.node_adjacencies[bi * _.node_cap + ai] = weight;
        }
        if (prev == null) {
            _.nb_edges += 1;
        }
        return prev;
    }

    /// Add a new edge from `a` to `b` with `weight` (`MatrixGraph::add_edge`).
    /// Returns `true` if inserted, `false` if invalid nodes or edge already existed.
    pub fn add_edge(*_, a: NodeIndex, b: NodeIndex, weight: E): bool {
        if (!_.contains_node(a) || !_.contains_node(b)) {
            return false;
        }
        if (_.has_edge(a, b)) {
            return false;
        }
        * = _.update_edge(a, b, weight);
        return true;
    }

    /// Remove the edge from `a` to `b` and return its weight, or `null` if absent.
    pub fn remove_edge(*_, a: NodeIndex, b: NodeIndex): E? {
        if (!_.contains_node(a) || !_.contains_node(b)) {
            return null;
        }
        let ai = a.index();
        let bi = b.index();
        let pos = ai * _.node_cap + bi;
        let prev = _.node_adjacencies[pos];
        if (prev == null) {
            return null;
        }
        _.node_adjacencies[pos] = null;
        if (!_.directed && ai != bi) {
            _.node_adjacencies[bi * _.node_cap + ai] = null;
        }
        _.nb_edges -= 1;
        return prev;
    }

    /// Return `true` if there is an edge from `a` to `b` in **O(1)** time.
    pub fn has_edge(a: NodeIndex, b: NodeIndex): bool {
        if (!_.contains_node(a) || !_.contains_node(b)) {
            return false;
        }
        return _.node_adjacencies[a.index() * _.node_cap + b.index()] != null;
    }

    /// Return the weight of edge `(a, b)` in **O(1)** time, or `null` if absent.
    pub fn edge_weight(a: NodeIndex, b: NodeIndex): E? {
        if (!_.contains_node(a) || !_.contains_node(b)) {
            return null;
        }
        return _.node_adjacencies[a.index() * _.node_cap + b.index()];
    }

    /// Return all outgoing neighbors of `a` (or all incident neighbors if undirected).
    pub fn neighbors(a: NodeIndex): []NodeIndex {
        return _.neighbors_directed(a, Direction.Outgoing);
    }

    /// Return neighbors of `a` in direction `dir`.
    pub fn neighbors_directed(a: NodeIndex, dir: Direction): []NodeIndex {
        if (!_.contains_node(a)) {
            return [];
        }
        let ai = a.index();
        let out: []NodeIndex = [];
        let i: usize = 0;
        while (i < _.nodes.len) {
            if (_.nodes[i] != null) {
                let idx = ai * _.node_cap + i;
                if (_.directed && dir == .Incoming) {
                    idx = i * _.node_cap + ai;
                }
                if (_.node_adjacencies[idx] != null) {
                    out.push(NodeIndex.new(i));
                }
            }
            i += 1;
        }
        return out;
    }

    /// Return all outgoing edges of node `a`.
    pub fn edges(a: NodeIndex): []MatrixEdgeRef<E> {
        if (!_.contains_node(a)) {
            return [];
        }
        let ai = a.index();
        let out: []MatrixEdgeRef<E> = [];
        let i: usize = 0;
        while (i < _.nodes.len) {
            if (_.nodes[i] != null) {
                let w_opt = _.node_adjacencies[ai * _.node_cap + i];
                if (w := w_opt) {
                    out.push(MatrixEdgeRef<E>{
                        source_id: a,
                        target_id: NodeIndex.new(i),
                        weight_val: w,
                    });
                }
            }
            i += 1;
        }
        return out;
    }

    /// Remove all nodes and edges, resetting the matrix.
    pub fn clear(*_) {
        _.node_adjacencies = [];
        _.node_cap = 0;
        _.nodes = [];
        _.nb_nodes = 0;
        _.nb_edges = 0;
        _.free_nodes = [];
    }

    /// Export this `MatrixGraph` as an `AdjView` for `visit` & `algo` routines.
    pub fn to_adj_view(): AdjView {
        let view = AdjView.new(_.nodes.len, _.directed);
        let i: usize = 0;
        while (i < _.nodes.len) {
            view.active[i] = _.nodes[i] != null;
            i += 1;
        }
        let r: usize = 0;
        while (r < _.nodes.len) {
            if (_.nodes[r] != null) {
                let c: usize = 0;
                while (c < _.nodes.len) {
                    if (_.nodes[c] != null && _.node_adjacencies[r * _.node_cap + c] != null) {
                        view.adj[r].push(c);
                        view.weights[r].push(1.0);
                    }
                    c += 1;
                }
            }
            r += 1;
        }
        return view;
    }
}

/// Directed `MatrixGraph` alias (`petgraph::matrix_graph::DiMatrix`).
@cfg(FEATURE_MATRIX_GRAPH)
pub type DiMatrix = MatrixGraph<i64, i64>;

/// Undirected `MatrixGraph` alias (`petgraph::matrix_graph::UnMatrix`).
@cfg(FEATURE_MATRIX_GRAPH)
pub type UnMatrix = MatrixGraph<i64, i64>;
