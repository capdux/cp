// Source: crates.io/petgraph (https://github.com/petgraph/petgraph)
// Graph iterators, serialization proxies, and graph trait implementations
// (petgraph::graph_impl::{mod iterators, serialization}, traits_graph).

import {
    Direction,
    NodeIndex,
    EdgeIndex,
    INDEX_END,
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
    NodeCompactIndexable,
    IntoNeighbors,
    IntoNeighborsDirected,
    IntoEdges,
    IntoEdgesDirected,
    IntoNodeIdentifiers,
    IntoNodeReferences,
    IntoEdgeReferences,
    EdgeRef,
    NodeRef,
    Data,
    Visitable,
    GetAdjacencyMatrix,
    GenericEdgeRef,
    GenericNodeRef,
} from "./visit_traits.cp";
import { Node, Edge, Graph, EdgeEndpoints } from "./graph.cp";

const FEATURE_STD: bool = true;
const FEATURE_SERDE: bool = true;

/// Reference to an edge of a `Graph` (`graph::EdgeReference`).
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct EdgeReference<E> {
    /// Edge index in the graph.
    pub index: EdgeIndex;
    /// Source (`node[0]`) and target (`node[1]`) node indices.
    pub node: [2]NodeIndex;
    /// Associated edge weight.
    pub weight_val: E;

    /// Construct a new `EdgeReference`.
    pub static fn new(index: EdgeIndex, src: NodeIndex, dst: NodeIndex, w: E): EdgeReference<E> {
        let nd: [2]NodeIndex = [src, dst];
        return EdgeReference<E>{ index: index, node: nd, weight_val: w };
    }

    /// Return the source node index.
    pub fn source(): NodeIndex {
        return _.node[0];
    }

    /// Return the target node index.
    pub fn target(): NodeIndex {
        return _.node[1];
    }

    /// Return the edge index.
    pub fn id(): EdgeIndex {
        return _.index;
    }

    /// Return the edge weight.
    pub fn weight(): E {
        return _.weight_val;
    }
}

/// Iterator over the neighbors of a node (`graph::Neighbors`).
@[Clone, Debug]
pub struct Neighbors {
    /// Collected neighbor node indices.
    pub items: []NodeIndex;
    /// Current cursor.
    pub pos: usize = 0;

    /// Construct a `Neighbors` iterator from a slice.
    pub static fn new(items: []NodeIndex): Neighbors {
        return Neighbors{ items: items, pos: 0 };
    }

    /// Return the next neighbor `NodeIndex`, or `null` when exhausted.
    pub fn next(*_): NodeIndex? {
        if (_.pos >= _.items.len) {
            return null;
        }
        let item = _.items[_.pos];
        _.pos += 1;
        return item;
    }

    /// Return the remaining number of neighbors.
    pub fn len(): usize {
        if (_.pos >= _.items.len) {
            return 0;
        }
        return _.items.len - _.pos;
    }

    /// Detach into a `WalkNeighbors` walker.
    pub fn detach(): WalkNeighbors {
        return WalkNeighbors{ items: _.items, pos: _.pos };
    }
}

/// A "walker" object that can be used to step through the neighbors of a node
/// without borrowing the graph (`graph::WalkNeighbors`).
@[Clone, Debug]
pub struct WalkNeighbors {
    /// Neighbor node indices to walk.
    pub items: []NodeIndex;
    /// Current cursor.
    pub pos: usize = 0;

    /// Step to the next neighbor `NodeIndex`, or `null` when finished.
    pub fn next_node(*_): NodeIndex? {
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

/// Iterator over the edges of from or to a node (`graph::Edges`).
@[Clone, Debug]
pub struct Edges<E> {
    /// Collected edge references.
    pub items: []EdgeReference<E>;
    /// Current cursor.
    pub pos: usize = 0;

    /// Construct a new `Edges` iterator.
    pub static fn new(items: []EdgeReference<E>): Edges<E> {
        return Edges<E>{ items: items, pos: 0 };
    }

    /// Return the next `EdgeReference<E>`, or `null` when exhausted.
    pub fn next(*_): EdgeReference<E>? {
        if (_.pos >= _.items.len) {
            return null;
        }
        let item = _.items[_.pos];
        _.pos += 1;
        return item;
    }

    /// Return remaining edge count.
    pub fn len(): usize {
        if (_.pos >= _.items.len) {
            return 0;
        }
        return _.items.len - _.pos;
    }
}

/// Iterator over edges connecting node `a` to node `b` (`graph::EdgesConnecting`).
@[Clone, Debug]
pub struct EdgesConnecting<E> {
    /// Collected connecting edge references.
    pub items: []EdgeReference<E>;
    /// Current cursor.
    pub pos: usize = 0;

    /// Construct a new `EdgesConnecting` iterator.
    pub static fn new(items: []EdgeReference<E>): EdgesConnecting<E> {
        return EdgesConnecting<E>{ items: items, pos: 0 };
    }

    /// Return the next connecting `EdgeReference<E>`, or `null` when exhausted.
    pub fn next(*_): EdgeReference<E>? {
        if (_.pos >= _.items.len) {
            return null;
        }
        let item = _.items[_.pos];
        _.pos += 1;
        return item;
    }
}

/// Iterator over nodes without incoming or outgoing edges (`graph::Externals`).
@[Clone, Debug]
pub struct Externals {
    /// Collected external node indices.
    pub items: []NodeIndex;
    /// Current cursor.
    pub pos: usize = 0;

    /// Construct a new `Externals` iterator.
    pub static fn new(items: []NodeIndex): Externals {
        return Externals{ items: items, pos: 0 };
    }

    /// Return the next external `NodeIndex`, or `null`.
    pub fn next(*_): NodeIndex? {
        if (_.pos >= _.items.len) {
            return null;
        }
        let item = _.items[_.pos];
        _.pos += 1;
        return item;
    }
}

/// Iterator over all node indices of a graph (`graph::NodeIndices`).
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct NodeIndices {
    /// Current node index.
    pub start: usize = 0;
    /// Exclusive end node index.
    pub end: usize = 0;

    /// Construct a `NodeIndices` iterator covering `0..count`.
    pub static fn new(count: usize): NodeIndices {
        return NodeIndices{ start: 0, end: count };
    }

    /// Return the next `NodeIndex` from the front.
    pub fn next(*_): NodeIndex? {
        if (_.start >= _.end) {
            return null;
        }
        let ix = NodeIndex.new(_.start);
        _.start += 1;
        return ix;
    }

    /// Return the next `NodeIndex` from the back (`DoubleEndedIterator`).
    pub fn next_back(*_): NodeIndex? {
        if (_.start >= _.end) {
            return null;
        }
        _.end -= 1;
        return NodeIndex.new(_.end);
    }

    /// Return exact remaining length.
    pub fn len(): usize {
        if (_.end <= _.start) {
            return 0;
        }
        return _.end - _.start;
    }
}

/// Iterator over all edge indices of a graph (`graph::EdgeIndices`).
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct EdgeIndices {
    /// Current edge index.
    pub start: usize = 0;
    /// Exclusive end edge index.
    pub end: usize = 0;

    /// Construct an `EdgeIndices` iterator covering `0..count`.
    pub static fn new(count: usize): EdgeIndices {
        return EdgeIndices{ start: 0, end: count };
    }

    /// Return the next `EdgeIndex` from the front.
    pub fn next(*_): EdgeIndex? {
        if (_.start >= _.end) {
            return null;
        }
        let ix = EdgeIndex.new(_.start);
        _.start += 1;
        return ix;
    }

    /// Return the next `EdgeIndex` from the back (`DoubleEndedIterator`).
    pub fn next_back(*_): EdgeIndex? {
        if (_.start >= _.end) {
            return null;
        }
        _.end -= 1;
        return EdgeIndex.new(_.end);
    }

    /// Return exact remaining length.
    pub fn len(): usize {
        if (_.end <= _.start) {
            return 0;
        }
        return _.end - _.start;
    }
}

/// Iterator over all node references `(NodeIndex, N)` (`graph::NodeReferences`).
@[Clone, Debug]
pub struct NodeReferences<N> {
    /// Collected node references.
    pub items: []GenericNodeRef<N>;
    /// Current cursor.
    pub pos: usize = 0;

    /// Construct a new `NodeReferences` iterator.
    pub static fn new(items: []GenericNodeRef<N>): NodeReferences<N> {
        return NodeReferences<N>{ items: items, pos: 0 };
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

    /// Return exact remaining length.
    pub fn len(): usize {
        if (_.pos >= _.items.len) {
            return 0;
        }
        return _.items.len - _.pos;
    }
}

/// Iterator over all edge references (`graph::EdgeReferences`).
@[Clone, Debug]
pub struct EdgeReferences<E> {
    /// Collected edge references.
    pub items: []EdgeReference<E>;
    /// Current cursor.
    pub pos: usize = 0;

    /// Construct a new `EdgeReferences` iterator.
    pub static fn new(items: []EdgeReference<E>): EdgeReferences<E> {
        return EdgeReferences<E>{ items: items, pos: 0 };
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

    /// Return exact remaining length.
    pub fn len(): usize {
        if (_.pos >= _.items.len) {
            return 0;
        }
        return _.items.len - _.pos;
    }
}

/// Mutable iterator over node weights (`graph::NodeWeightsMut`).
@[Clone, Debug]
pub struct NodeWeightsMut<N> {
    /// Snapshot of node weights.
    pub weights: []N;
    /// Current cursor.
    pub pos: usize = 0;

    /// Construct a new `NodeWeightsMut`.
    pub static fn new(weights: []N): NodeWeightsMut<N> {
        return NodeWeightsMut<N>{ weights: weights, pos: 0 };
    }

    /// Return the next weight, or `null`.
    pub fn next(*_): N? {
        if (_.pos >= _.weights.len) {
            return null;
        }
        let item = _.weights[_.pos];
        _.pos += 1;
        return item;
    }
}

/// Mutable iterator over edge weights (`graph::EdgeWeightsMut`).
@[Clone, Debug]
pub struct EdgeWeightsMut<E> {
    /// Snapshot of edge weights.
    pub weights: []E;
    /// Current cursor.
    pub pos: usize = 0;

    /// Construct a new `EdgeWeightsMut`.
    pub static fn new(weights: []E): EdgeWeightsMut<E> {
        return EdgeWeightsMut<E>{ weights: weights, pos: 0 };
    }

    /// Return the next weight, or `null`.
    pub fn next(*_): E? {
        if (_.pos >= _.weights.len) {
            return null;
        }
        let item = _.weights[_.pos];
        _.pos += 1;
        return item;
    }
}

/// Serializable edge tuple `(source, target, weight)` (`graph_impl::serialization`).
@cfg(FEATURE_SERDE)
@[Clone, Debug, PartialEq, Eq]
pub struct SerializedEdge<E> {
    /// Source node index.
    pub source: usize;
    /// Target node index.
    pub target: usize;
    /// Edge weight.
    pub weight: E;
}

/// Serialization proxy for `Graph<N, E>` (`graph_impl::serialization::SerGraph`).
@cfg(FEATURE_SERDE)
@[Clone, Debug]
pub struct GraphSerProxy<N, E> {
    /// Serialized node weights in index order.
    pub nodes: []N;
    /// Serialized edge triples `(source, target, weight)`.
    pub edges: []SerializedEdge<E>;
    /// Whether the serialized graph is directed.
    pub directed: bool = true;

    /// Convert a `Graph<N, E>` into its serializable proxy.
    pub static fn from_graph(g: Graph<N, E>): GraphSerProxy<N, E> {
        let ns: []N = [];
        let i: usize = 0;
        while (i < g.nodes.len) {
            ns.push(g.nodes[i].weight);
            i += 1;
        }
        let es: []SerializedEdge<E> = [];
        let j: usize = 0;
        while (j < g.edges.len) {
            let ed = g.edges[j];
            es.push(SerializedEdge<E>{
                source: ed.node[0].index(),
                target: ed.node[1].index(),
                weight: ed.weight,
            });
            j += 1;
        }
        return GraphSerProxy<N, E>{ nodes: ns, edges: es, directed: g.directed };
    }

    /// Reconstruct a `Graph<N, E>` from this deserialized proxy, validating edge endpoints.
    pub fn into_graph(): Graph<N, E>? {
        let g = Graph<N, E>.with_capacity(_.nodes.len, _.edges.len, _.directed);
        let i: usize = 0;
        while (i < _.nodes.len) {
            * = g.add_node(_.nodes[i]);
            i += 1;
        }
        let j: usize = 0;
        while (j < _.edges.len) {
            let se = _.edges[j];
            if (se.source >= _.nodes.len || se.target >= _.nodes.len) {
                return null;
            }
            * = g.add_edge(NodeIndex.new(se.source), NodeIndex.new(se.target), se.weight);
            j += 1;
        }
        return g;
    }
}

/// Concrete `i64`-weighted graph wrapper implementing all `visit` traits (`traits_graph.rs`).
@[Clone, Debug]
pub struct IntGraph {
    /// Underlying `Graph<i64, i64>`.
    pub inner: Graph<i64, i64>;

    /// Create a new directed `IntGraph`.
    pub static fn new(): IntGraph {
        return IntGraph{ inner: Graph<i64, i64>.new() };
    }

    /// Create a new undirected `IntGraph`.
    pub static fn new_undirected(): IntGraph {
        return IntGraph{ inner: Graph<i64, i64>.new_undirected() };
    }

    /// Add a node and return its `NodeIndex`.
    pub fn add_node(*_, w: i64): NodeIndex {
        return _.inner.add_node(w);
    }

    /// Add an edge and return its `EdgeIndex`.
    pub fn add_edge(*_, a: NodeIndex, b: NodeIndex, w: i64): EdgeIndex {
        return _.inner.add_edge(a, b, w);
    }
}

impl GraphBase for IntGraph {
    fn graph_base_is_valid(): bool {
        return true;
    }
}

impl GraphProp for IntGraph {
    fn is_directed(): bool {
        return _.inner.is_directed();
    }
}

impl NodeCount for IntGraph {
    fn node_count(): usize {
        return _.inner.node_count();
    }
}

impl EdgeCount for IntGraph {
    fn edge_count(): usize {
        return _.inner.edge_count();
    }
}

impl NodeIndexable for IntGraph {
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

impl EdgeIndexable for IntGraph {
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

impl NodeCompactIndexable for IntGraph {
    fn is_compact_indexable(): bool {
        return true;
    }
}

impl Data for IntGraph {
    fn has_weight_data(): bool {
        return true;
    }
}

impl IntoNodeIdentifiers for IntGraph {
    fn node_identifiers(): []usize {
        let out: []usize = [];
        let i: usize = 0;
        while (i < _.inner.nodes.len) {
            out.push(i);
            i += 1;
        }
        return out;
    }
}

impl IntoNodeReferences for IntGraph {
    fn node_reference_count(): usize {
        return _.inner.node_count();
    }
}

impl IntoEdgeReferences for IntGraph {
    fn edge_reference_count(): usize {
        return _.inner.edge_count();
    }
}

impl IntoNeighbors for IntGraph {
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

impl IntoNeighborsDirected for IntGraph {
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

impl IntoEdges for IntGraph {
    fn edges_of(a: usize): []usize {
        let es = _.inner.edges_of_node(NodeIndex.new(a));
        let out: []usize = [];
        let i: usize = 0;
        while (i < es.len) {
            out.push(es[i].index());
            i += 1;
        }
        return out;
    }
}

impl IntoEdgesDirected for IntGraph {
    fn edges_directed_of(a: usize, dir: Direction): []usize {
        let es = _.inner.edges_directed(NodeIndex.new(a), dir);
        let out: []usize = [];
        let i: usize = 0;
        while (i < es.len) {
            out.push(es[i].index());
            i += 1;
        }
        return out;
    }
}

impl Visitable for IntGraph {
    fn visit_map(): FixedBitSet {
        return FixedBitSet.with_capacity(_.inner.node_bound());
    }

    fn reset_map(*_, map: *FixedBitSet) {
        map.clear();
        map.grow(_.inner.node_bound());
    }
}

impl GetAdjacencyMatrix for IntGraph {
    fn adjacency_matrix(): FixedBitSet {
        let n = _.inner.node_count();
        let bits = FixedBitSet.with_capacity(n * n);
        let i: usize = 0;
        while (i < _.inner.edges.len) {
            let ed = _.inner.edges[i];
            let u = ed.node[0].index();
            let v = ed.node[1].index();
            bits.insert(u * n + v);
            if (!_.inner.directed) {
                bits.insert(v * n + u);
            }
            i += 1;
        }
        return bits;
    }

    fn is_adjacent(matrix: FixedBitSet, a: usize, b: usize): bool {
        let n = _.inner.node_count();
        if (a >= n || b >= n) {
            return false;
        }
        return matrix.contains(a * n + b);
    }
}

@cfg(FEATURE_SERDE)
impl IntoSerializable for IntGraph {
    fn serializable_len(): usize {
        return _.inner.node_count() + _.inner.edge_count();
    }
}

@cfg(FEATURE_SERDE)
impl FromDeserialized for IntGraph {
    fn is_valid_deserialized(): bool {
        return true;
    }
}
