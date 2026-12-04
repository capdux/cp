// Source: crates.io/petgraph (https://github.com/petgraph/petgraph)
// StableGraph iterators, transformations, deserialization, and full visit trait
// implementations (petgraph::stable_graph::{mod, serialization}).

import {
    Direction,
    NodeIndex,
    EdgeIndex,
    WeightedEdge,
    FixedBitSet,
    IntoSerializable,
    FromDeserialized,
} from "./core.cp";
import {
    GraphBase,
    GraphProp,
    NodeCount,
    EdgeCount,
    NodeIndexable,
    EdgeIndexable,
    Data,
    IntoNodeIdentifiers,
    IntoNodeReferences,
    IntoEdgeReferences,
    IntoNeighbors,
    IntoNeighborsDirected,
    IntoEdges,
    IntoEdgesDirected,
    Visitable,
    GetAdjacencyMatrix,
    GenericEdgeRef,
    GenericNodeRef,
} from "./visit_traits.cp";
import { Element } from "./data.cp";
import { EdgeReference } from "./graph_iters.cp";
import { StableGraph, StableNode, StableEdge, StableGraphSerProxy } from "./stable_graph.cp";

const FEATURE_STABLE_GRAPH: bool = true;
const FEATURE_SERDE: bool = true;

/// Iterator over active node indices of a `StableGraph` (`stable_graph::NodeIndices`).
@cfg(FEATURE_STABLE_GRAPH)
@[Clone, Debug]
pub struct StableNodeIndices {
    /// Active node indices.
    pub items: []NodeIndex;
    /// Front cursor.
    pub front: usize = 0;
    /// Back cursor (exclusive).
    pub back: usize = 0;

    /// Construct from a slice of active `NodeIndex` values.
    pub static fn new(items: []NodeIndex): StableNodeIndices {
        return StableNodeIndices{ items: items, front: 0, back: items.len };
    }

    /// Return the next active `NodeIndex` from the front.
    pub fn next(*_): NodeIndex? {
        if (_.front >= _.back) {
            return null;
        }
        let item = _.items[_.front];
        _.front += 1;
        return item;
    }

    /// Return the next active `NodeIndex` from the back.
    pub fn next_back(*_): NodeIndex? {
        if (_.front >= _.back) {
            return null;
        }
        _.back -= 1;
        return _.items[_.back];
    }

    /// Return exact remaining count.
    pub fn len(): usize {
        if (_.back <= _.front) {
            return 0;
        }
        return _.back - _.front;
    }
}

/// Iterator over active edge indices of a `StableGraph` (`stable_graph::EdgeIndices`).
@cfg(FEATURE_STABLE_GRAPH)
@[Clone, Debug]
pub struct StableEdgeIndices {
    /// Active edge indices.
    pub items: []EdgeIndex;
    /// Front cursor.
    pub front: usize = 0;
    /// Back cursor (exclusive).
    pub back: usize = 0;

    /// Construct from a slice of active `EdgeIndex` values.
    pub static fn new(items: []EdgeIndex): StableEdgeIndices {
        return StableEdgeIndices{ items: items, front: 0, back: items.len };
    }

    /// Return the next active `EdgeIndex` from the front.
    pub fn next(*_): EdgeIndex? {
        if (_.front >= _.back) {
            return null;
        }
        let item = _.items[_.front];
        _.front += 1;
        return item;
    }

    /// Return the next active `EdgeIndex` from the back.
    pub fn next_back(*_): EdgeIndex? {
        if (_.front >= _.back) {
            return null;
        }
        _.back -= 1;
        return _.items[_.back];
    }

    /// Return exact remaining count.
    pub fn len(): usize {
        if (_.back <= _.front) {
            return 0;
        }
        return _.back - _.front;
    }
}

/// Iterator over neighbors of a node in a `StableGraph` (`stable_graph::Neighbors`).
@cfg(FEATURE_STABLE_GRAPH)
@[Clone, Debug]
pub struct StableNeighbors {
    /// Collected neighbor node indices.
    pub items: []NodeIndex;
    /// Current cursor.
    pub pos: usize = 0;

    /// Construct a new `StableNeighbors`.
    pub static fn new(items: []NodeIndex): StableNeighbors {
        return StableNeighbors{ items: items, pos: 0 };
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

    /// Detach into a `StableWalkNeighbors` walker.
    pub fn detach(): StableWalkNeighbors {
        return StableWalkNeighbors{ items: _.items, pos: _.pos };
    }
}

/// Walker over neighbors of a node in a `StableGraph` (`stable_graph::WalkNeighbors`).
@cfg(FEATURE_STABLE_GRAPH)
@[Clone, Debug]
pub struct StableWalkNeighbors {
    /// Neighbor node indices.
    pub items: []NodeIndex;
    /// Current cursor.
    pub pos: usize = 0;

    /// Advance and return the next neighbor `NodeIndex`.
    pub fn next_node(*_): NodeIndex? {
        if (_.pos >= _.items.len) {
            return null;
        }
        let item = _.items[_.pos];
        _.pos += 1;
        return item;
    }
}

/// Iterator over edge references of a node in a `StableGraph` (`stable_graph::Edges`).
@cfg(FEATURE_STABLE_GRAPH)
@[Clone, Debug]
pub struct StableEdges<E> {
    /// Collected edge references.
    pub items: []EdgeReference<E>;
    /// Current cursor.
    pub pos: usize = 0;

    /// Construct a new `StableEdges`.
    pub static fn new(items: []EdgeReference<E>): StableEdges<E> {
        return StableEdges<E>{ items: items, pos: 0 };
    }

    /// Return the next `EdgeReference<E>`, or `null`.
    pub fn next(*_): EdgeReference<E>? {
        if (_.pos >= _.items.len) {
            return null;
        }
        let item = _.items[_.pos];
        _.pos += 1;
        return item;
    }

    /// Return remaining count.
    pub fn len(): usize {
        if (_.pos >= _.items.len) {
            return 0;
        }
        return _.items.len - _.pos;
    }
}

/// Iterator over all node references of a `StableGraph` (`stable_graph::NodeReferences`).
@cfg(FEATURE_STABLE_GRAPH)
@[Clone, Debug]
pub struct StableNodeReferences<N> {
    /// Active node references.
    pub items: []GenericNodeRef<N>;
    /// Current cursor.
    pub pos: usize = 0;

    /// Construct a new `StableNodeReferences`.
    pub static fn new(items: []GenericNodeRef<N>): StableNodeReferences<N> {
        return StableNodeReferences<N>{ items: items, pos: 0 };
    }

    /// Return the next `GenericNodeRef<N>`, or `null`.
    pub fn next(*_): GenericNodeRef<N>? {
        if (_.pos >= _.items.len) {
            return null;
        }
        let item = _.items[_.pos];
        _.pos += 1;
        return item;
    }
}

/// Iterator over all edge references of a `StableGraph` (`stable_graph::EdgeReferences`).
@cfg(FEATURE_STABLE_GRAPH)
@[Clone, Debug]
pub struct StableEdgeReferences<E> {
    /// Active edge references.
    pub items: []EdgeReference<E>;
    /// Current cursor.
    pub pos: usize = 0;

    /// Construct a new `StableEdgeReferences`.
    pub static fn new(items: []EdgeReference<E>): StableEdgeReferences<E> {
        return StableEdgeReferences<E>{ items: items, pos: 0 };
    }

    /// Return the next `EdgeReference<E>`, or `null`.
    pub fn next(*_): EdgeReference<E>? {
        if (_.pos >= _.items.len) {
            return null;
        }
        let item = _.items[_.pos];
        _.pos += 1;
        return item;
    }
}

/// Reverse all edge directions in a `StableGraph<N, E>` in-place (`StableGraph::reverse`).
@cfg(FEATURE_STABLE_GRAPH)
pub fn stable_graph_reverse<N, E>(g: *StableGraph<N, E>) {
    let i: usize = 0;
    while (i < g.edges.len) {
        if (g.edges[i].is_occupied()) {
            let tmp_n = g.edges[i].node[0];
            g.edges[i].node[0] = g.edges[i].node[1];
            g.edges[i].node[1] = tmp_n;
            let tmp_e = g.edges[i].next[0];
            g.edges[i].next[0] = g.edges[i].next[1];
            g.edges[i].next[1] = tmp_e;
        }
        i += 1;
    }
    let j: usize = 0;
    while (j < g.nodes.len) {
        if (g.nodes[j].is_occupied()) {
            let tmp = g.nodes[j].next[0];
            g.nodes[j].next[0] = g.nodes[j].next[1];
            g.nodes[j].next[1] = tmp;
        }
        j += 1;
    }
}

/// Construct a `StableGraph<i64, i64>` from a slice of `WeightedEdge<usize, i64>` (`StableGraph::from_edges`).
@cfg(FEATURE_STABLE_GRAPH)
pub fn stable_graph_from_edges(
    edge_list: []WeightedEdge<usize, i64>,
    default_node: i64,
    directed: bool
): StableGraph<i64, i64> {
    let g = StableGraph<i64, i64>.with_capacity(edge_list.len, edge_list.len, directed);
    let i: usize = 0;
    while (i < edge_list.len) {
        let e = edge_list[i];
        let max_n = e.source;
        if (e.target > max_n) {
            max_n = e.target;
        }
        while (g.node_bound() <= max_n) {
            * = g.add_node(default_node);
        }
        * = g.add_edge(NodeIndex.new(e.source), NodeIndex.new(e.target), e.weight);
        i += 1;
    }
    return g;
}

/// Collect all active edge references of a `StableGraph<N, E>`.
@cfg(FEATURE_STABLE_GRAPH)
pub fn stable_graph_edge_references<N, E>(g: StableGraph<N, E>): []EdgeReference<E> {
    let out: []EdgeReference<E> = [];
    let i: usize = 0;
    while (i < g.edges.len) {
        if (w := g.edges[i].weight) {
            out.push(EdgeReference<E>.new(
                EdgeIndex.new(i),
                g.edges[i].node[0],
                g.edges[i].node[1],
                w
            ));
        }
        i += 1;
    }
    return out;
}

/// Collect all active node references of a `StableGraph<N, E>`.
@cfg(FEATURE_STABLE_GRAPH)
pub fn stable_graph_node_references<N, E>(g: StableGraph<N, E>): []GenericNodeRef<N> {
    let out: []GenericNodeRef<N> = [];
    let i: usize = 0;
    while (i < g.nodes.len) {
        if (w := g.nodes[i].weight) {
            out.push(GenericNodeRef<N>.new(i, w));
        }
        i += 1;
    }
    return out;
}

/// Reconstruct a `StableGraph<N, E>` from a `StableGraphSerProxy<N, E>` preserving hole indices
/// (`stable_graph::serialization::FromDeserialized`).
@cfg(FEATURE_SERDE)
pub fn stable_graph_from_ser_proxy<N, E>(proxy: StableGraphSerProxy<N, E>): StableGraph<N, E>? {
    let g = StableGraph<N, E>.with_capacity(proxy.nodes.len, proxy.edge_weights.len, proxy.directed);
    // Rebuild node slots preserving vacant positions in the free-list.
    let i: usize = 0;
    while (i < proxy.nodes.len) {
        let nw_opt = proxy.nodes[i];
        if (nw := nw_opt) {
            g.nodes.push(StableNode<N>.occupied(nw));
            g.live_node_count += 1;
        } else {
            g.nodes.push(StableNode<N>.vacant(g.free_node));
            g.free_node = NodeIndex.new(i);
        }
        i += 1;
    }

    // Re-insert active edges.
    let j: usize = 0;
    while (j < proxy.edge_weights.len) {
        if (ew := proxy.edge_weights[j]) {
            if (j >= proxy.edge_sources.len || j >= proxy.edge_targets.len) {
                return null;
            }
            let src = NodeIndex.new(proxy.edge_sources[j]);
            let dst = NodeIndex.new(proxy.edge_targets[j]);
            if (!g.contains_node(src) || !g.contains_node(dst)) {
                return null;
            }
            * = g.add_edge(src, dst, ew);
        }
        j += 1;
    }
    return g;
}

/// Concrete `i64`-weighted `StableGraph` implementing all `visit` traits.
@cfg(FEATURE_STABLE_GRAPH)
@[Clone, Debug]
pub struct StableIntGraph {
    /// Underlying `StableGraph<i64, i64>`.
    pub inner: StableGraph<i64, i64>;

    /// Create a new directed `StableIntGraph`.
    pub static fn new(): StableIntGraph {
        return StableIntGraph{ inner: StableGraph<i64, i64>.new() };
    }

    /// Create a new undirected `StableIntGraph`.
    pub static fn new_undirected(): StableIntGraph {
        return StableIntGraph{ inner: StableGraph<i64, i64>.new_undirected() };
    }

    /// Add a node and return its stable `NodeIndex`.
    pub fn add_node(*_, w: i64): NodeIndex {
        return _.inner.add_node(w);
    }

    /// Add an edge and return its stable `EdgeIndex`.
    pub fn add_edge(*_, a: NodeIndex, b: NodeIndex, w: i64): EdgeIndex {
        return _.inner.add_edge(a, b, w);
    }

    /// Remove a node preserving all other indices.
    pub fn remove_node(*_, a: NodeIndex): i64? {
        return _.inner.remove_node(a);
    }

    /// Remove an edge preserving all other indices.
    pub fn remove_edge(*_, e: EdgeIndex): i64? {
        return _.inner.remove_edge(e);
    }
}

impl GraphBase for StableIntGraph {
    fn graph_base_is_valid(): bool {
        return true;
    }
}

impl GraphProp for StableIntGraph {
    fn is_directed(): bool {
        return _.inner.is_directed();
    }
}

impl NodeCount for StableIntGraph {
    fn node_count(): usize {
        return _.inner.node_count();
    }
}

impl EdgeCount for StableIntGraph {
    fn edge_count(): usize {
        return _.inner.edge_count();
    }
}

impl NodeIndexable for StableIntGraph {
    fn node_bound(): usize {
        return _.inner.node_bound();
    }

    fn to_index(a: usize): usize {
        return a;
    }

    fn from_index(i: usize): usize {
        return i;
    }
}

impl EdgeIndexable for StableIntGraph {
    fn edge_bound(): usize {
        return _.inner.edge_bound();
    }

    fn edge_to_index(a: usize): usize {
        return a;
    }

    fn edge_from_index(i: usize): usize {
        return i;
    }
}

impl Data for StableIntGraph {
    fn has_weight_data(): bool {
        return true;
    }
}

impl IntoNodeIdentifiers for StableIntGraph {
    fn node_identifiers(): []usize {
        let ns = _.inner.node_indices();
        let out: []usize = [];
        let i: usize = 0;
        while (i < ns.len) {
            out.push(ns[i].index());
            i += 1;
        }
        return out;
    }
}

impl IntoNodeReferences for StableIntGraph {
    fn node_reference_count(): usize {
        return _.inner.node_count();
    }
}

impl IntoEdgeReferences for StableIntGraph {
    fn edge_reference_count(): usize {
        return _.inner.edge_count();
    }
}

impl IntoNeighbors for StableIntGraph {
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

impl IntoNeighborsDirected for StableIntGraph {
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

impl Visitable for StableIntGraph {
    fn visit_map(): FixedBitSet {
        return FixedBitSet.with_capacity(_.inner.node_bound());
    }

    fn reset_map(*_, map: *FixedBitSet) {
        map.clear();
        map.grow(_.inner.node_bound());
    }
}

impl GetAdjacencyMatrix for StableIntGraph {
    fn adjacency_matrix(): FixedBitSet {
        let n = _.inner.node_bound();
        let bits = FixedBitSet.with_capacity(n * n);
        let i: usize = 0;
        while (i < _.inner.edges.len) {
            if (_.inner.edges[i].is_occupied()) {
                let u = _.inner.edges[i].node[0].index();
                let v = _.inner.edges[i].node[1].index();
                bits.insert(u * n + v);
                if (!_.inner.directed) {
                    bits.insert(v * n + u);
                }
            }
            i += 1;
        }
        return bits;
    }

    fn is_adjacent(matrix: FixedBitSet, a: usize, b: usize): bool {
        let n = _.inner.node_bound();
        if (a >= n || b >= n) {
            return false;
        }
        return matrix.contains(a * n + b);
    }
}

@cfg(FEATURE_SERDE)
impl IntoSerializable for StableIntGraph {
    fn serializable_len(): usize {
        return _.inner.node_bound() + _.inner.edge_bound();
    }
}

@cfg(FEATURE_SERDE)
impl FromDeserialized for StableIntGraph {
    fn is_valid_deserialized(): bool {
        return true;
    }
}
