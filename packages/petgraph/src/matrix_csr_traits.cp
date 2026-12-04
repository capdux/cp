// Source: crates.io/petgraph (https://github.com/petgraph/petgraph)
// Visit trait implementations and iterators for MatrixGraph, Csr, GraphMap, and adj::List
// (petgraph::{matrix_graph, csr, graphmap, adj} trait & iterator parity).

import { Direction, NodeIndex, EdgeIndex, FixedBitSet } from "./core.cp";
import {
    GraphBase,
    GraphProp,
    NodeCount,
    EdgeCount,
    NodeIndexable,
    EdgeIndexable,
    NodeCompactIndexable,
    Data,
    IntoNodeIdentifiers,
    IntoNeighbors,
    IntoNeighborsDirected,
    Visitable,
    GetAdjacencyMatrix,
} from "./visit_traits.cp";
import { MatrixGraph, MatrixEdgeRef } from "./matrix_graph.cp";
import { Csr, CsrEdgeRef } from "./csr.cp";
import { GraphMap, GraphMapEdge } from "./graphmap.cp";
import { List, AdjEdgeRef } from "./adj.cp";

const FEATURE_MATRIX_GRAPH: bool = true;
const FEATURE_GRAPHMAP: bool = true;

// ============================================================================
// MatrixGraph Iterators & Trait Wrapper (`IntMatrixGraph`)
// ============================================================================

/// Iterator over neighbors of a node in `MatrixGraph` (`matrix_graph::Neighbors`).
@cfg(FEATURE_MATRIX_GRAPH)
@[Clone, Debug]
pub struct MatrixNeighbors {
    /// Neighbor indices.
    pub items: []NodeIndex;
    /// Current cursor.
    pub pos: usize = 0;

    /// Construct a new `MatrixNeighbors`.
    pub static fn new(items: []NodeIndex): MatrixNeighbors {
        return MatrixNeighbors{ items: items, pos: 0 };
    }

    /// Return the next neighbor `NodeIndex`, or `null`.
    pub fn next(*_): NodeIndex? {
        if (_.pos >= _.items.len) {
            return null;
        }
        let item = _.items[_.pos];
        _.pos += 1;
        return item;
    }

    /// Return remaining neighbor count.
    pub fn len(): usize {
        if (_.pos >= _.items.len) {
            return 0;
        }
        return _.items.len - _.pos;
    }
}

/// Iterator over edges of a node in `MatrixGraph` (`matrix_graph::Edges`).
@cfg(FEATURE_MATRIX_GRAPH)
@[Clone, Debug]
pub struct MatrixEdges<E> {
    /// Edge references.
    pub items: []MatrixEdgeRef<E>;
    /// Current cursor.
    pub pos: usize = 0;

    /// Construct a new `MatrixEdges`.
    pub static fn new(items: []MatrixEdgeRef<E>): MatrixEdges<E> {
        return MatrixEdges<E>{ items: items, pos: 0 };
    }

    /// Return the next `MatrixEdgeRef<E>`, or `null`.
    pub fn next(*_): MatrixEdgeRef<E>? {
        if (_.pos >= _.items.len) {
            return null;
        }
        let item = _.items[_.pos];
        _.pos += 1;
        return item;
    }
}

/// Concrete `i64`-weighted `MatrixGraph` implementing all `visit` traits.
@cfg(FEATURE_MATRIX_GRAPH)
@[Clone, Debug]
pub struct IntMatrixGraph {
    /// Underlying `MatrixGraph<i64, i64>`.
    pub inner: MatrixGraph<i64, i64>;

    /// Create a new directed `IntMatrixGraph`.
    pub static fn new(): IntMatrixGraph {
        return IntMatrixGraph{ inner: MatrixGraph<i64, i64>.new() };
    }

    /// Create a new undirected `IntMatrixGraph`.
    pub static fn new_undirected(): IntMatrixGraph {
        return IntMatrixGraph{ inner: MatrixGraph<i64, i64>.new_undirected() };
    }

    /// Add a node and return its `NodeIndex`.
    pub fn add_node(*_, w: i64): NodeIndex {
        return _.inner.add_node(w);
    }

    /// Add or update an edge `(a, b, w)`.
    pub fn update_edge(*_, a: NodeIndex, b: NodeIndex, w: i64): i64? {
        return _.inner.update_edge(a, b, w);
    }
}

impl GraphBase for IntMatrixGraph {
    fn graph_base_is_valid(): bool {
        return true;
    }
}

impl GraphProp for IntMatrixGraph {
    fn is_directed(): bool {
        return _.inner.is_directed();
    }
}

impl NodeCount for IntMatrixGraph {
    fn node_count(): usize {
        return _.inner.node_count();
    }
}

impl EdgeCount for IntMatrixGraph {
    fn edge_count(): usize {
        return _.inner.edge_count();
    }
}

impl NodeIndexable for IntMatrixGraph {
    fn node_bound(): usize {
        return _.inner.nodes.len;
    }

    fn to_index(a: usize): usize {
        return a;
    }

    fn from_index(i: usize): usize {
        return i;
    }
}

impl Data for IntMatrixGraph {
    fn has_weight_data(): bool {
        return true;
    }
}

impl IntoNodeIdentifiers for IntMatrixGraph {
    fn node_identifiers(): []usize {
        let out: []usize = [];
        let i: usize = 0;
        while (i < _.inner.nodes.len) {
            if (_.inner.nodes[i] != null) {
                out.push(i);
            }
            i += 1;
        }
        return out;
    }
}

impl IntoNeighbors for IntMatrixGraph {
    fn neighbors_of(a: usize): []usize {
        let ns = _.inner.neighbors(NodeIndex.new(a));
        let out: []usize = [];
        let i: usize = 0;
        while (i < ns.len) {
            out.push(ns[i].index());
            i += 1;
        }
        return out;
    }
}

impl IntoNeighborsDirected for IntMatrixGraph {
    fn neighbors_directed_of(a: usize, dir: Direction): []usize {
        let ns = _.inner.neighbors_directed(NodeIndex.new(a), dir);
        let out: []usize = [];
        let i: usize = 0;
        while (i < ns.len) {
            out.push(ns[i].index());
            i += 1;
        }
        return out;
    }
}

impl Visitable for IntMatrixGraph {
    fn visit_map(): FixedBitSet {
        return FixedBitSet.with_capacity(_.inner.nodes.len);
    }

    fn reset_map(*_, map: *FixedBitSet) {
        map.clear();
        map.grow(_.inner.nodes.len);
    }
}

impl GetAdjacencyMatrix for IntMatrixGraph {
    fn adjacency_matrix(): FixedBitSet {
        let n = _.inner.nodes.len;
        let bits = FixedBitSet.with_capacity(n * n);
        let r: usize = 0;
        while (r < n) {
            let c: usize = 0;
            while (c < n) {
                if (_.inner.has_edge(NodeIndex.new(r), NodeIndex.new(c))) {
                    bits.insert(r * n + c);
                }
                c += 1;
            }
            r += 1;
        }
        return bits;
    }

    fn is_adjacent(matrix: FixedBitSet, a: usize, b: usize): bool {
        let n = _.inner.nodes.len;
        if (a >= n || b >= n) {
            return false;
        }
        return matrix.contains(a * n + b);
    }
}

// ============================================================================
// Csr Iterators & Trait Wrapper (`IntCsr`)
// ============================================================================

/// Iterator over outgoing neighbors of a node in `Csr` (`csr::Neighbors`).
@[Clone, Debug]
pub struct CsrNeighbors {
    /// Neighbor indices.
    pub items: []usize;
    /// Current cursor.
    pub pos: usize = 0;

    /// Construct a new `CsrNeighbors`.
    pub static fn new(items: []usize): CsrNeighbors {
        return CsrNeighbors{ items: items, pos: 0 };
    }

    /// Return the next neighbor index, or `null`.
    pub fn next(*_): usize? {
        if (_.pos >= _.items.len) {
            return null;
        }
        let item = _.items[_.pos];
        _.pos += 1;
        return item;
    }

    /// Return remaining neighbor count.
    pub fn len(): usize {
        if (_.pos >= _.items.len) {
            return 0;
        }
        return _.items.len - _.pos;
    }
}

/// Iterator over outgoing edges of a node in `Csr` (`csr::Edges`).
@[Clone, Debug]
pub struct CsrEdges<E> {
    /// Edge references.
    pub items: []CsrEdgeRef<E>;
    /// Current cursor.
    pub pos: usize = 0;

    /// Construct a new `CsrEdges`.
    pub static fn new(items: []CsrEdgeRef<E>): CsrEdges<E> {
        return CsrEdges<E>{ items: items, pos: 0 };
    }

    /// Return the next `CsrEdgeRef<E>`, or `null`.
    pub fn next(*_): CsrEdgeRef<E>? {
        if (_.pos >= _.items.len) {
            return null;
        }
        let item = _.items[_.pos];
        _.pos += 1;
        return item;
    }
}

/// Concrete `i64`-weighted `Csr` implementing core `visit` traits.
@[Clone, Debug]
pub struct IntCsr {
    /// Underlying `Csr<i64, i64>`.
    pub inner: Csr<i64, i64>;

    /// Create a new directed `IntCsr`.
    pub static fn new(): IntCsr {
        return IntCsr{ inner: Csr<i64, i64>.new() };
    }

    /// Add a node and return its index.
    pub fn add_node(*_, w: i64): usize {
        return _.inner.add_node(w);
    }

    /// Add an edge `(a, b, w)`.
    pub fn add_edge(*_, a: usize, b: usize, w: i64): bool {
        return _.inner.add_edge(a, b, w);
    }
}

impl GraphBase for IntCsr {
    fn graph_base_is_valid(): bool {
        return true;
    }
}

impl GraphProp for IntCsr {
    fn is_directed(): bool {
        return _.inner.is_directed();
    }
}

impl NodeCount for IntCsr {
    fn node_count(): usize {
        return _.inner.node_count();
    }
}

impl EdgeCount for IntCsr {
    fn edge_count(): usize {
        return _.inner.edge_count();
    }
}

impl NodeIndexable for IntCsr {
    fn node_bound(): usize {
        return _.inner.node_count();
    }

    fn to_index(a: usize): usize {
        return a;
    }

    fn from_index(i: usize): usize {
        return i;
    }
}

impl NodeCompactIndexable for IntCsr {
    fn is_compact_indexable(): bool {
        return true;
    }
}

impl IntoNeighbors for IntCsr {
    fn neighbors_of(a: usize): []usize {
        return _.inner.neighbors_slice(a);
    }
}

impl IntoNodeIdentifiers for IntCsr {
    fn node_identifiers(): []usize {
        let out: []usize = [];
        let i: usize = 0;
        while (i < _.inner.node_count()) {
            out.push(i);
            i += 1;
        }
        return out;
    }
}

impl Visitable for IntCsr {
    fn visit_map(): FixedBitSet {
        return FixedBitSet.with_capacity(_.inner.node_count());
    }

    fn reset_map(*_, map: *FixedBitSet) {
        map.clear();
        map.grow(_.inner.node_count());
    }
}

// ============================================================================
// GraphMap & adj::List Iterators & Trait Wrappers
// ============================================================================

/// Iterator over neighbors in `GraphMap` (`graphmap::Neighbors`).
@cfg(FEATURE_GRAPHMAP)
@[Clone, Debug]
pub struct GraphMapNeighbors<N> {
    /// Neighbor keys.
    pub items: []N;
    /// Current cursor.
    pub pos: usize = 0;

    /// Construct a new `GraphMapNeighbors`.
    pub static fn new(items: []N): GraphMapNeighbors<N> {
        return GraphMapNeighbors<N>{ items: items, pos: 0 };
    }

    /// Return the next neighbor key, or `null`.
    pub fn next(*_): N? {
        if (_.pos >= _.items.len) {
            return null;
        }
        let item = _.items[_.pos];
        _.pos += 1;
        return item;
    }
}

/// Iterator over edges in `GraphMap` (`graphmap::Edges` & `AllEdges`).
@cfg(FEATURE_GRAPHMAP)
@[Clone, Debug]
pub struct GraphMapEdges<N, E> {
    /// Edge entries.
    pub items: []GraphMapEdge<N, E>;
    /// Current cursor.
    pub pos: usize = 0;

    /// Construct a new `GraphMapEdges`.
    pub static fn new(items: []GraphMapEdge<N, E>): GraphMapEdges<N, E> {
        return GraphMapEdges<N, E>{ items: items, pos: 0 };
    }

    /// Return the next `GraphMapEdge<N, E>`, or `null`.
    pub fn next(*_): GraphMapEdge<N, E>? {
        if (_.pos >= _.items.len) {
            return null;
        }
        let item = _.items[_.pos];
        _.pos += 1;
        return item;
    }
}

/// Concrete `i64`-weighted `adj::List` implementing core `visit` traits.
@[Clone, Debug]
pub struct IntAdjList {
    /// Underlying `List<i64>`.
    pub inner: List<i64>;

    /// Create a new empty `IntAdjList`.
    pub static fn new(): IntAdjList {
        return IntAdjList{ inner: List<i64>.new() };
    }

    /// Add a node and return its index.
    pub fn add_node(*_): usize {
        return _.inner.add_node();
    }

    /// Add a directed edge `(a, b, w)`.
    pub fn add_edge(*_, a: usize, b: usize, w: i64) {
        * = _.inner.add_edge(a, b, w);
    }
}

impl GraphBase for IntAdjList {
    fn graph_base_is_valid(): bool {
        return true;
    }
}

impl GraphProp for IntAdjList {
    fn is_directed(): bool {
        return true;
    }
}

impl NodeCount for IntAdjList {
    fn node_count(): usize {
        return _.inner.node_count();
    }
}

impl EdgeCount for IntAdjList {
    fn edge_count(): usize {
        return _.inner.edge_count();
    }
}

impl NodeIndexable for IntAdjList {
    fn node_bound(): usize {
        return _.inner.node_count();
    }

    fn to_index(a: usize): usize {
        return a;
    }

    fn from_index(i: usize): usize {
        return i;
    }
}

impl NodeCompactIndexable for IntAdjList {
    fn is_compact_indexable(): bool {
        return true;
    }
}

impl IntoNeighbors for IntAdjList {
    fn neighbors_of(a: usize): []usize {
        return _.inner.neighbors(a);
    }
}

impl IntoNodeIdentifiers for IntAdjList {
    fn node_identifiers(): []usize {
        let out: []usize = [];
        let i: usize = 0;
        while (i < _.inner.node_count()) {
            out.push(i);
            i += 1;
        }
        return out;
    }
}

impl Visitable for IntAdjList {
    fn visit_map(): FixedBitSet {
        return FixedBitSet.with_capacity(_.inner.node_count());
    }

    fn reset_map(*_, map: *FixedBitSet) {
        map.clear();
        map.grow(_.inner.node_count());
    }
}
