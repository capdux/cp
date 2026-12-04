// Source: crates.io/petgraph (https://github.com/petgraph/petgraph)
// Adjacency-list graph data structure (petgraph::graph_impl::mod & frozen).
// Provides Node<N>, Edge<E>, Graph<N, E>, DiGraph / UnGraph constructors,
// EdgeEndpoints, Frozen<G>, and full swap-remove mutation & traversal API.

import {
    Direction,
    NodeIndex,
    EdgeIndex,
    INDEX_END,
    WeightedEdge,
    EdgePair,
    FixedBitSet,
    macro_access0,
} from "./core.cp";
import {
    AdjView,
    GenericEdgeRef,
    GenericNodeRef,
    GraphBase,
    GraphProp,
    NodeCount,
    EdgeCount,
    NodeIndexable,
    EdgeIndexable,
    IntoNeighbors,
    IntoNeighborsDirected,
} from "./visit_traits.cp";
import { Element } from "./data.cp";

const FEATURE_STD: bool = true;
const FEATURE_SERDE: bool = true;

/// Endpoints pair `(source, target)` returned by `edge_endpoints`.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct EdgeEndpoints {
    /// Source node index.
    pub source: NodeIndex;
    /// Target node index.
    pub target: NodeIndex;

    /// Construct a new `EdgeEndpoints`.
    pub static fn new(source: NodeIndex, target: NodeIndex): EdgeEndpoints {
        return EdgeEndpoints{ source: source, target: target };
    }
}

/// Capacity pair `(nodes, edges)` returned by `Graph::capacity`.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct GraphCapacity {
    /// Node vector capacity / length.
    pub nodes: usize;
    /// Edge vector capacity / length.
    pub edges: usize;
}

/// The graph's node type (`graph_impl::Node<N, Ix>`).
@[Clone, Debug, PartialEq, Eq]
pub struct Node<N> {
    /// Associated node data.
    pub weight: N;
    /// Next edge in outgoing (`next[0]`) and incoming (`next[1]`) edge lists.
    pub next: [2]EdgeIndex;

    /// Construct a new `Node` with no incident edges.
    pub static fn new(weight: N): Node<N> {
        let nxt: [2]EdgeIndex = [EdgeIndex.end(), EdgeIndex.end()];
        return Node<N>{ weight: weight, next: nxt };
    }

    /// Return the first edge index in direction `dir`.
    pub fn next_edge(dir: Direction): EdgeIndex {
        return _.next[dir.index()];
    }
}

/// The graph's edge type (`graph_impl::Edge<E, Ix>`).
@[Clone, Debug, PartialEq, Eq]
pub struct Edge<E> {
    /// Associated edge data.
    pub weight: E;
    /// Next edge in outgoing (`next[0]`) and incoming (`next[1]`) edge lists.
    pub next: [2]EdgeIndex;
    /// Start (`node[0]`) and End (`node[1]`) node indices.
    pub node: [2]NodeIndex;

    /// Construct a new `Edge` connecting `a` -> `b`.
    pub static fn new(weight: E, a: NodeIndex, b: NodeIndex): Edge<E> {
        let nxt: [2]EdgeIndex = [EdgeIndex.end(), EdgeIndex.end()];
        let nd: [2]NodeIndex = [a, b];
        return Edge<E>{ weight: weight, next: nxt, node: nd };
    }

    /// Return the next edge index in direction `dir`.
    pub fn next_edge(dir: Direction): EdgeIndex {
        return _.next[dir.index()];
    }

    /// Return the source node index.
    pub fn source(): NodeIndex {
        return _.node[0];
    }

    /// Return the target node index.
    pub fn target(): NodeIndex {
        return _.node[1];
    }
}

/// `Graph<N, E>` is a graph datastructure using an adjacency list representation
/// (`petgraph::graph::Graph<N, E, Ty, Ix>`).
///
/// Nodes and edges are stored in contiguous arrays with O(1) indexed access and
/// swap-remove deletion. Supports both directed (`directed = true`) and undirected
/// (`directed = false`) semantics.
@[Clone, Debug]
pub struct Graph<N, E> {
    /// Contiguous storage of graph nodes.
    pub nodes: []Node<N>;
    /// Contiguous storage of graph edges.
    pub edges: []Edge<E>;
    /// `true` for `DiGraph`, `false` for `UnGraph`.
    pub directed: bool = true;

    /// Create a new empty directed `Graph`.
    pub static fn new(): Graph<N, E> {
        return Graph<N, E>{ nodes: [], edges: [], directed: true };
    }

    /// Create a new empty undirected `Graph` (`Graph::new_undirected`).
    pub static fn new_undirected(): Graph<N, E> {
        return Graph<N, E>{ nodes: [], edges: [], directed: false };
    }

    /// Create a new `Graph` with specified directionality and capacity hints.
    pub static fn with_capacity(nodes_cap: usize, edges_cap: usize, directed: bool): Graph<N, E> {
        * = nodes_cap;
        * = edges_cap;
        return Graph<N, E>{ nodes: [], edges: [], directed: directed };
    }

    /// Return the number of nodes (vertices) in the graph.
    ///
    /// Computes in **O(1)** time.
    pub fn node_count(): usize {
        return _.nodes.len;
    }

    /// Return the number of edges in the graph.
    ///
    /// Computes in **O(1)** time.
    pub fn edge_count(): usize {
        return _.edges.len;
    }

    /// Whether the graph has directed edges or not.
    pub fn is_directed(): bool {
        return _.directed;
    }

    /// Return the upper bound on node indices (`node_count()`).
    pub fn node_bound(): usize {
        return _.nodes.len;
    }

    /// Return the upper bound on edge indices (`edge_count()`).
    pub fn edge_bound(): usize {
        return _.edges.len;
    }

    /// Return the capacity of nodes and edges.
    pub fn capacity(): GraphCapacity {
        return GraphCapacity{ nodes: _.nodes.len, edges: _.edges.len };
    }

    /// Access the raw node slice (`Graph::raw_nodes`).
    pub fn raw_nodes(): []Node<N> {
        return _.nodes;
    }

    /// Access the raw edge slice (`Graph::raw_edges`).
    pub fn raw_edges(): []Edge<E> {
        return _.edges;
    }

    /// Add a node (also called vertex) with associated data `weight` to the graph.
    ///
    /// Computes in **O(1)** time. Return the index of the new node.
    pub fn add_node(*_, weight: N): NodeIndex {
        let node = Node<N>.new(weight);
        let idx = NodeIndex.new(_.nodes.len);
        _.nodes.push(node);
        return idx;
    }

    /// Access the weight for node `a`.
    pub fn node_weight(a: NodeIndex): N? {
        let ix = a.index();
        if (ix >= _.nodes.len) {
            return null;
        }
        return _.nodes[ix].weight;
    }

    /// Update the weight for node `a`, returning `true` if `a` exists.
    pub fn set_node_weight(*_, a: NodeIndex, weight: N): bool {
        let ix = a.index();
        if (ix >= _.nodes.len) {
            return false;
        }
        _.nodes[ix].weight = weight;
        return true;
    }

    /// Add an edge from `a` to `b` to the graph, with its associated data `weight`.
    ///
    /// Return the index of the new edge. Computes in **O(1)** time.
    /// Allows parallel edges between the same pair of nodes.
    pub fn add_edge(*_, a: NodeIndex, b: NodeIndex, weight: E): EdgeIndex {
        let edge_idx = EdgeIndex.new(_.edges.len);
        let ai = a.index();
        let bi = b.index();
        let edge = Edge<E>.new(weight, a, b);

        if (ai == bi) {
            // Self-loop: both outgoing and incoming heads live on the same node.
            edge.next[0] = _.nodes[ai].next[0];
            edge.next[1] = _.nodes[ai].next[1];
            _.nodes[ai].next[0] = edge_idx;
            _.nodes[ai].next[1] = edge_idx;
        } else {
            edge.next[0] = _.nodes[ai].next[0];
            edge.next[1] = _.nodes[bi].next[1];
            _.nodes[ai].next[0] = edge_idx;
            _.nodes[bi].next[1] = edge_idx;
        }
        _.edges.push(edge);
        return edge_idx;
    }

    /// Add or update an edge from `a` to `b`.
    /// If the edge already exists, its weight is updated.
    ///
    /// Return the index of the affected edge.
    /// Computes in **O(e')** time, where **e'** is the number of edges connected to `a` (and `b`).
    pub fn update_edge(*_, a: NodeIndex, b: NodeIndex, weight: E): EdgeIndex {
        let existing = _.find_edge(a, b);
        if (ix := existing) {
            _.edges[ix.index()].weight = weight;
            return ix;
        }
        return _.add_edge(a, b, weight);
    }

    /// Access the weight for edge `e`.
    pub fn edge_weight(e: EdgeIndex): E? {
        let ix = e.index();
        if (ix >= _.edges.len) {
            return null;
        }
        return _.edges[ix].weight;
    }

    /// Update the weight for edge `e`, returning `true` if `e` exists.
    pub fn set_edge_weight(*_, e: EdgeIndex, weight: E): bool {
        let ix = e.index();
        if (ix >= _.edges.len) {
            return false;
        }
        _.edges[ix].weight = weight;
        return true;
    }

    /// Access the source and target nodes for `e`.
    pub fn edge_endpoints(e: EdgeIndex): EdgeEndpoints? {
        let ix = e.index();
        if (ix >= _.edges.len) {
            return null;
        }
        let ed = _.edges[ix];
        return EdgeEndpoints.new(ed.node[0], ed.node[1]);
    }

    /// Return the first edge index connected to `a` in direction `dir`, if any.
    pub fn first_edge(a: NodeIndex, dir: Direction): EdgeIndex? {
        let ix = a.index();
        if (ix >= _.nodes.len) {
            return null;
        }
        let edix = _.nodes[ix].next[dir.index()];
        if (edix.is_end()) {
            return null;
        }
        return edix;
    }

    /// Return the next edge index after `e` in direction `dir`, if any.
    pub fn next_edge(e: EdgeIndex, dir: Direction): EdgeIndex? {
        let ix = e.index();
        if (ix >= _.edges.len) {
            return null;
        }
        let edix = _.edges[ix].next[dir.index()];
        if (edix.is_end()) {
            return null;
        }
        return edix;
    }

    /// Change the edge links of `edge_node` so that `old_edge` is replaced by `new_edge`
    /// in direction `dir`.
    fn change_edge_links(*_, edge_node: [2]NodeIndex, old_edge: EdgeIndex, new_edge: EdgeIndex) {
        let d: usize = 0;
        while (d < 2) {
            let ni = edge_node[d].index();
            if (ni < _.nodes.len) {
                let fst = _.nodes[ni].next[d];
                if (fst.eq(old_edge)) {
                    _.nodes[ni].next[d] = new_edge;
                } else {
                    let cur = fst;
                    while (!cur.is_end()) {
                        let ci = cur.index();
                        if (ci >= _.edges.len) {
                            break;
                        }
                        if (_.edges[ci].next[d].eq(old_edge)) {
                            _.edges[ci].next[d] = new_edge;
                            break;
                        }
                        cur = _.edges[ci].next[d];
                    }
                }
            }
            d += 1;
        }
    }

    /// Remove an edge and return its edge weight, or `null` if it didn't exist.
    ///
    /// Invalidates the edge index of the last edge (swap-remove).
    /// Computes in **O(e')** time, where **e'** is the size of four particular edge lists.
    pub fn remove_edge(*_, e: EdgeIndex): E? {
        let ei = e.index();
        if (ei >= _.edges.len) {
            return null;
        }
        let edge_node = _.edges[ei].node;
        let edge_next = _.edges[ei].next;

        // Unlink `e` from both endpoint chains.
        let d: usize = 0;
        while (d < 2) {
            let ni = edge_node[d].index();
            if (ni < _.nodes.len) {
                if (_.nodes[ni].next[d].eq(e)) {
                    _.nodes[ni].next[d] = edge_next[d];
                } else {
                    let cur = _.nodes[ni].next[d];
                    while (!cur.is_end()) {
                        let ci = cur.index();
                        if (ci >= _.edges.len) {
                            break;
                        }
                        if (_.edges[ci].next[d].eq(e)) {
                            _.edges[ci].next[d] = edge_next[d];
                            break;
                        }
                        cur = _.edges[ci].next[d];
                    }
                }
            }
            d += 1;
        }

        let removed_weight = _.edges[ei].weight;
        let last_idx = _.edges.len - 1;
        if (ei == last_idx) {
            * = _.edges.pop();
            return removed_weight;
        }

        // Swap-remove: move last edge into slot `ei` and update links pointing to `last_edge`.
        let last_edge = EdgeIndex.new(last_idx);
        let swapped = _.edges[last_idx];
        _.edges[ei] = swapped;
        * = _.edges.pop();
        _.change_edge_links(swapped.node, last_edge, e);
        return removed_weight;
    }

    /// Remove `a` from the graph if it exists, and return its weight.
    /// If it doesn't exist in the graph, return `null`.
    ///
    /// Invalidates the node index of the last node (swap-remove) and removes all edges
    /// incident to `a`.
    pub fn remove_node(*_, a: NodeIndex): N? {
        let ai = a.index();
        if (ai >= _.nodes.len) {
            return null;
        }
        // Remove all outgoing and incoming edges connected to `a`.
        let d: usize = 0;
        while (d < 2) {
            while (!_.nodes[ai].next[d].is_end()) {
                let ed = _.nodes[ai].next[d];
                * = _.remove_edge(ed);
            }
            d += 1;
        }

        let removed_weight = _.nodes[ai].weight;
        let last_idx = _.nodes.len - 1;
        if (ai == last_idx) {
            * = _.nodes.pop();
            return removed_weight;
        }

        // Swap-remove: move last node into slot `ai` and update edge endpoints.
        let last_node = NodeIndex.new(last_idx);
        let moved = _.nodes[last_idx];
        _.nodes[ai] = moved;
        * = _.nodes.pop();

        // Update all edges pointing to `last_node` to point to `a`.
        let dir: usize = 0;
        while (dir < 2) {
            let cur = _.nodes[ai].next[dir];
            while (!cur.is_end()) {
                let ci = cur.index();
                if (ci >= _.edges.len) {
                    break;
                }
                if (_.edges[ci].node[dir].eq(last_node)) {
                    _.edges[ci].node[dir] = a;
                }
                cur = _.edges[ci].next[dir];
            }
            dir += 1;
        }
        return removed_weight;
    }

    /// Lookup if there is an edge from `a` to `b`, returning its `EdgeIndex` if found.
    pub fn find_edge(a: NodeIndex, b: NodeIndex): EdgeIndex? {
        if (!_.directed) {
            let res = _.find_edge_undirected(a, b);
            if (p := res) {
                return p;
            }
            return null;
        }
        let ai = a.index();
        if (ai >= _.nodes.len) {
            return null;
        }
        let edix = _.nodes[ai].next[0];
        while (!edix.is_end()) {
            let ei = edix.index();
            if (ei >= _.edges.len) {
                break;
            }
            if (_.edges[ei].node[1].eq(b)) {
                return edix;
            }
            edix = _.edges[ei].next[0];
        }
        return null;
    }

    /// Lookup an edge between `a` and `b` in either direction.
    pub fn find_edge_undirected(a: NodeIndex, b: NodeIndex): EdgeIndex? {
        let ai = a.index();
        if (ai >= _.nodes.len) {
            return null;
        }
        let d: usize = 0;
        while (d < 2) {
            let edix = _.nodes[ai].next[d];
            while (!edix.is_end()) {
                let ei = edix.index();
                if (ei >= _.edges.len) {
                    break;
                }
                let other_dir = 1 - d;
                if (_.edges[ei].node[other_dir].eq(b)) {
                    return edix;
                }
                edix = _.edges[ei].next[d];
            }
            d += 1;
        }
        return null;
    }

    /// Return `true` if there is an edge from `a` to `b`.
    pub fn contains_edge(a: NodeIndex, b: NodeIndex): bool {
        return _.find_edge(a, b) != null;
    }

    /// Return all neighbors of node `a`.
    ///
    /// - `Directed`: All targets of edges from `a`.
    /// - `Undirected`: All other endpoints of edges connected to `a`.
    pub fn neighbors(a: NodeIndex): []NodeIndex {
        if (_.directed) {
            return _.neighbors_directed(a, Direction.Outgoing);
        }
        return _.neighbors_undirected(a);
    }

    /// Return all neighbors of node `a` in direction `dir`.
    pub fn neighbors_directed(a: NodeIndex, dir: Direction): []NodeIndex {
        if (!_.directed) {
            return _.neighbors_undirected(a);
        }
        let ai = a.index();
        if (ai >= _.nodes.len) {
            return [];
        }
        let out: []NodeIndex = [];
        let d = dir.index();
        let other_d = 1 - d;
        let edix = _.nodes[ai].next[d];
        while (!edix.is_end()) {
            let ei = edix.index();
            if (ei >= _.edges.len) {
                break;
            }
            out.push(_.edges[ei].node[other_d]);
            edix = _.edges[ei].next[d];
        }
        return out;
    }

    /// Return all neighbors of `a` regardless of edge direction.
    pub fn neighbors_undirected(a: NodeIndex): []NodeIndex {
        let ai = a.index();
        if (ai >= _.nodes.len) {
            return [];
        }
        let out: []NodeIndex = [];
        // Outgoing edges first
        let edix = _.nodes[ai].next[0];
        while (!edix.is_end()) {
            let ei = edix.index();
            if (ei >= _.edges.len) {
                break;
            }
            out.push(_.edges[ei].node[1]);
            edix = _.edges[ei].next[0];
        }
        // Incoming edges (skipping self-loops already visited above)
        let in_edix = _.nodes[ai].next[1];
        while (!in_edix.is_end()) {
            let ei = in_edix.index();
            if (ei >= _.edges.len) {
                break;
            }
            let src = _.edges[ei].node[0];
            if (!src.eq(a)) {
                out.push(src);
            }
            in_edix = _.edges[ei].next[1];
        }
        return out;
    }

    /// Return all edge indices connected to `a` (outgoing for directed, all for undirected).
    pub fn edges_of_node(a: NodeIndex): []EdgeIndex {
        if (_.directed) {
            return _.edges_directed(a, Direction.Outgoing);
        }
        let ai = a.index();
        if (ai >= _.nodes.len) {
            return [];
        }
        let out: []EdgeIndex = [];
        let edix = _.nodes[ai].next[0];
        while (!edix.is_end()) {
            let ei = edix.index();
            if (ei >= _.edges.len) {
                break;
            }
            out.push(edix);
            edix = _.edges[ei].next[0];
        }
        let in_edix = _.nodes[ai].next[1];
        while (!in_edix.is_end()) {
            let ei = in_edix.index();
            if (ei >= _.edges.len) {
                break;
            }
            if (!_.edges[ei].node[0].eq(a)) {
                out.push(in_edix);
            }
            in_edix = _.edges[ei].next[1];
        }
        return out;
    }

    /// Return all edge indices connected to `a` in direction `dir`.
    pub fn edges_directed(a: NodeIndex, dir: Direction): []EdgeIndex {
        let ai = a.index();
        if (ai >= _.nodes.len) {
            return [];
        }
        let out: []EdgeIndex = [];
        let d = dir.index();
        let edix = _.nodes[ai].next[d];
        while (!edix.is_end()) {
            let ei = edix.index();
            if (ei >= _.edges.len) {
                break;
            }
            out.push(edix);
            edix = _.edges[ei].next[d];
        }
        return out;
    }

    /// Return all edge indices connecting `a` to `b`.
    pub fn edges_connecting(a: NodeIndex, b: NodeIndex): []EdgeIndex {
        let ai = a.index();
        if (ai >= _.nodes.len) {
            return [];
        }
        let out: []EdgeIndex = [];
        let edix = _.nodes[ai].next[0];
        while (!edix.is_end()) {
            let ei = edix.index();
            if (ei >= _.edges.len) {
                break;
            }
            if (_.edges[ei].node[1].eq(b)) {
                out.push(edix);
            }
            edix = _.edges[ei].next[0];
        }
        if (!_.directed && !a.eq(b)) {
            let in_edix = _.nodes[ai].next[1];
            while (!in_edix.is_end()) {
                let ei = in_edix.index();
                if (ei >= _.edges.len) {
                    break;
                }
                if (_.edges[ei].node[0].eq(b)) {
                    out.push(in_edix);
                }
                in_edix = _.edges[ei].next[1];
            }
        }
        return out;
    }

    /// Return all nodes without edges in direction `dir`.
    ///
    /// - `Outgoing`: nodes with no outgoing edges (sinks).
    /// - `Incoming`: nodes with no incoming edges (sources).
    pub fn externals(dir: Direction): []NodeIndex {
        let out: []NodeIndex = [];
        let d = dir.index();
        let i: usize = 0;
        while (i < _.nodes.len) {
            if (_.directed) {
                if (_.nodes[i].next[d].is_end()) {
                    out.push(NodeIndex.new(i));
                }
            } else {
                if (_.nodes[i].next[0].is_end() && _.nodes[i].next[1].is_end()) {
                    out.push(NodeIndex.new(i));
                }
            }
            i += 1;
        }
        return out;
    }

    /// Return all node indices `0..node_count()`.
    pub fn node_indices(): []NodeIndex {
        let out: []NodeIndex = [];
        let i: usize = 0;
        while (i < _.nodes.len) {
            out.push(NodeIndex.new(i));
            i += 1;
        }
        return out;
    }

    /// Return all edge indices `0..edge_count()`.
    pub fn edge_indices(): []EdgeIndex {
        let out: []EdgeIndex = [];
        let i: usize = 0;
        while (i < _.edges.len) {
            out.push(EdgeIndex.new(i));
            i += 1;
        }
        return out;
    }

    /// Return all `GenericEdgeRef<E>` descriptors in the graph.
    pub fn edge_references(): []GenericEdgeRef<E> {
        let out: []GenericEdgeRef<E> = [];
        let i: usize = 0;
        while (i < _.edges.len) {
            let ed = _.edges[i];
            out.push(GenericEdgeRef<E>.new(ed.node[0].index(), ed.node[1].index(), i, ed.weight));
            i += 1;
        }
        return out;
    }

    /// Return all `GenericNodeRef<N>` descriptors in the graph.
    pub fn node_references(): []GenericNodeRef<N> {
        let out: []GenericNodeRef<N> = [];
        let i: usize = 0;
        while (i < _.nodes.len) {
            out.push(GenericNodeRef<N>.new(i, _.nodes[i].weight));
            i += 1;
        }
        return out;
    }

    /// Reverse the direction of all edges in-place (`Graph::reverse`).
    pub fn reverse(*_) {
        let i: usize = 0;
        while (i < _.edges.len) {
            let tmp_n = _.edges[i].node[0];
            _.edges[i].node[0] = _.edges[i].node[1];
            _.edges[i].node[1] = tmp_n;
            let tmp_e = _.edges[i].next[0];
            _.edges[i].next[0] = _.edges[i].next[1];
            _.edges[i].next[1] = tmp_e;
            i += 1;
        }
        let j: usize = 0;
        while (j < _.nodes.len) {
            let tmp = _.nodes[j].next[0];
            _.nodes[j].next[0] = _.nodes[j].next[1];
            _.nodes[j].next[1] = tmp;
            j += 1;
        }
    }

    /// Remove all nodes and edges (`Graph::clear`).
    pub fn clear(*_) {
        _.nodes = [];
        _.edges = [];
    }

    /// Remove all edges while keeping all nodes (`Graph::clear_edges`).
    pub fn clear_edges(*_) {
        _.edges = [];
        let i: usize = 0;
        while (i < _.nodes.len) {
            _.nodes[i].next[0] = EdgeIndex.end();
            _.nodes[i].next[1] = EdgeIndex.end();
            i += 1;
        }
    }

    /// Remove all nodes where `keep[i]` is `false` (`Graph::retain_nodes`).
    pub fn retain_nodes(*_, keep: []bool) {
        let i = _.nodes.len;
        while (i > 0) {
            i -= 1;
            if (i < keep.len && !keep[i]) {
                * = _.remove_node(NodeIndex.new(i));
            }
        }
    }

    /// Remove all edges where `keep[i]` is `false` (`Graph::retain_edges`).
    pub fn retain_edges(*_, keep: []bool) {
        let i = _.edges.len;
        while (i > 0) {
            i -= 1;
            if (i < keep.len && !keep[i]) {
                * = _.remove_edge(EdgeIndex.new(i));
            }
        }
    }

    /// Extend the graph from a list of `WeightedEdge<usize, E>`, auto-creating missing nodes with `default_node`.
    pub fn extend_with_edges(*_, edge_list: []WeightedEdge<usize, E>, default_node: N) {
        let i: usize = 0;
        while (i < edge_list.len) {
            let e = edge_list[i];
            let max_n = e.source;
            if (e.target > max_n) {
                max_n = e.target;
            }
            while (_.nodes.len <= max_n) {
                * = _.add_node(default_node);
            }
            * = _.add_edge(NodeIndex.new(e.source), NodeIndex.new(e.target), e.weight);
            i += 1;
        }
    }

    /// Populate this graph from a slice of `Element<N, E>` (`FromElements`).
    pub fn extend_from_elements(*_, elements: []Element<N, E>) {
        let i: usize = 0;
        while (i < elements.len) {
            let el = elements[i];
            if (el.is_node()) {
                if (nw := el.node_weight) {
                    * = _.add_node(nw);
                }
            } else {
                if (ew := el.edge_weight) {
                    * = _.add_edge(NodeIndex.new(el.source), NodeIndex.new(el.target), ew);
                }
            }
            i += 1;
        }
    }

    /// Convert this graph into an `AdjView` with uniform weight `1.0` for `visit` & `algo` routines.
    pub fn to_adj_view(): AdjView {
        let view = AdjView.new(_.nodes.len, _.directed);
        let i: usize = 0;
        while (i < _.edges.len) {
            let ed = _.edges[i];
            view.add_edge(ed.node[0].index(), ed.node[1].index(), 1.0);
            i += 1;
        }
        return view;
    }

    /// Convert this graph into a weighted `AdjView` using an explicit weight array parallel to `edges`.
    pub fn to_weighted_adj_view(edge_weights_f64: []f64): AdjView {
        let view = AdjView.new(_.nodes.len, _.directed);
        let i: usize = 0;
        while (i < _.edges.len) {
            let ed = _.edges[i];
            let w: f64 = 1.0;
            if (i < edge_weights_f64.len) {
                w = edge_weights_f64[i];
            }
            view.add_edge(ed.node[0].index(), ed.node[1].index(), w);
            i += 1;
        }
        return view;
    }
}

/// Create a new directed `Graph<N, E>` (`petgraph::graph::DiGraph::new`).
pub fn new_digraph<N, E>(): Graph<N, E> {
    return Graph<N, E>.new();
}

/// Create a new undirected `Graph<N, E>` (`petgraph::graph::UnGraph::new_undirected`).
pub fn new_ungraph<N, E>(): Graph<N, E> {
    return Graph<N, E>.new_undirected();
}

/// Shorthand type alias for an undirected integer-weighted graph (`petgraph::graph::UnGraph`).
pub type UnGraph = Graph<i64, i64>;

/// `Frozen` is a graph wrapper (`graph_impl::frozen::Frozen`).
///
/// The `Frozen` wrapper prevents mutations to the graph's topology (adding/removing
/// nodes or edges) while still allowing access to weights and traversals.
@[Clone, Debug]
pub struct Frozen<G> {
    /// Underlying frozen graph.
    pub inner: G;

    /// Wrap a graph in a `Frozen` guard.
    pub static fn new(g: G): Frozen<G> {
        return Frozen<G>{ inner: g };
    }

    /// Unwrap and return the inner graph (`access0!`).
    pub fn into_inner(): G {
        return macro_access0<G>(_.inner);
    }
}
