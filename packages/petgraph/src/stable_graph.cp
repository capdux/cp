// Source: crates.io/petgraph (https://github.com/petgraph/petgraph)
// Stable-index adjacency list graph (petgraph::stable_graph::mod & serialization).
// Node and edge indices remain stable across removals using intrusive free-lists.

import {
    Direction,
    NodeIndex,
    EdgeIndex,
    INDEX_END,
    WeightedEdge,
    FixedBitSet,
} from "./core.cp";
import { AdjView, GenericEdgeRef, GenericNodeRef } from "./visit_traits.cp";
import { Element } from "./data.cp";
import { EdgeEndpoints } from "./graph.cp";

const FEATURE_STABLE_GRAPH: bool = true;
const FEATURE_SERDE: bool = true;

/// Internal node slot for `StableGraph<N, E>`.
///
/// When `occupied == false`, `next[0]` stores the free-list pointer to the next vacant node slot
/// (encoded as an `EdgeIndex` carrying the raw `u32` node index).
@[Clone, Debug]
pub struct StableNode<N> {
    /// Optional node weight (`null` when slot is vacant).
    pub weight: N?;
    /// Outgoing (`next[0]`) and incoming (`next[1]`) edge list heads.
    pub next: [2]EdgeIndex;
    /// Free-list next vacant node index when `weight == null`.
    pub free_next: NodeIndex = NodeIndex.end();

    /// Create an occupied `StableNode`.
    pub static fn occupied(weight: N): StableNode<N> {
        let nxt: [2]EdgeIndex = [EdgeIndex.end(), EdgeIndex.end()];
        return StableNode<N>{ weight: weight, next: nxt, free_next: NodeIndex.end() };
    }

    /// Create a vacant `StableNode` linked to `free_next`.
    pub static fn vacant(free_next: NodeIndex): StableNode<N> {
        let nxt: [2]EdgeIndex = [EdgeIndex.end(), EdgeIndex.end()];
        return StableNode<N>{ weight: null, next: nxt, free_next: free_next };
    }

    /// Return `true` if this node slot is occupied.
    pub fn is_occupied(): bool {
        return _.weight != null;
    }
}

/// Internal edge slot for `StableGraph<N, E>`.
///
/// When `weight == null`, `next[0]` stores the free-list pointer to the next vacant edge slot.
@[Clone, Debug]
pub struct StableEdge<E> {
    /// Optional edge weight (`null` when slot is vacant).
    pub weight: E?;
    /// Outgoing (`next[0]`) and incoming (`next[1]`) edge list links (or free-list link).
    pub next: [2]EdgeIndex;
    /// Source (`node[0]`) and target (`node[1]`) node indices.
    pub node: [2]NodeIndex;

    /// Create an occupied `StableEdge`.
    pub static fn occupied(weight: E, a: NodeIndex, b: NodeIndex): StableEdge<E> {
        let nxt: [2]EdgeIndex = [EdgeIndex.end(), EdgeIndex.end()];
        let nd: [2]NodeIndex = [a, b];
        return StableEdge<E>{ weight: weight, next: nxt, node: nd };
    }

    /// Return `true` if this edge slot is occupied.
    pub fn is_occupied(): bool {
        return _.weight != null;
    }
}

/// `StableGraph<N, E>` is a graph datastructure using an adjacency list representation
/// that keeps node and edge indices **stable** across removals (`petgraph::stable_graph::StableGraph`).
///
/// Removed slots are recycled in O(1) via intrusive node and edge free-lists.
@cfg(FEATURE_STABLE_GRAPH)
@[Clone, Debug]
pub struct StableGraph<N, E> {
    /// Node slot array (may contain vacant holes).
    pub nodes: []StableNode<N>;
    /// Edge slot array (may contain vacant holes).
    pub edges: []StableEdge<E>;
    /// Number of currently live nodes.
    pub live_node_count: usize = 0;
    /// Number of currently live edges.
    pub live_edge_count: usize = 0;
    /// Head of the node free-list (`NodeIndex.end()` if empty).
    pub free_node: NodeIndex = NodeIndex.end();
    /// Head of the edge free-list (`EdgeIndex.end()` if empty).
    pub free_edge: EdgeIndex = EdgeIndex.end();
    /// `true` for `StableDiGraph`, `false` for `StableUnGraph`.
    pub directed: bool = true;

    /// Create a new empty directed `StableGraph`.
    pub static fn new(): StableGraph<N, E> {
        return StableGraph<N, E>{
            nodes: [],
            edges: [],
            live_node_count: 0,
            live_edge_count: 0,
            free_node: NodeIndex.end(),
            free_edge: EdgeIndex.end(),
            directed: true,
        };
    }

    /// Create a new empty undirected `StableGraph`.
    pub static fn new_undirected(): StableGraph<N, E> {
        return StableGraph<N, E>{
            nodes: [],
            edges: [],
            live_node_count: 0,
            live_edge_count: 0,
            free_node: NodeIndex.end(),
            free_edge: EdgeIndex.end(),
            directed: false,
        };
    }

    /// Create a new `StableGraph` with directionality and capacity hints.
    pub static fn with_capacity(nodes_cap: usize, edges_cap: usize, directed: bool): StableGraph<N, E> {
        * = nodes_cap;
        * = edges_cap;
        return StableGraph<N, E>{
            nodes: [],
            edges: [],
            live_node_count: 0,
            live_edge_count: 0,
            free_node: NodeIndex.end(),
            free_edge: EdgeIndex.end(),
            directed: directed,
        };
    }

    /// Return the number of live nodes in the graph. Computes in **O(1)** time.
    pub fn node_count(): usize {
        return _.live_node_count;
    }

    /// Return the number of live edges in the graph. Computes in **O(1)** time.
    pub fn edge_count(): usize {
        return _.live_edge_count;
    }

    /// Whether the graph has directed edges or not.
    pub fn is_directed(): bool {
        return _.directed;
    }

    /// Return an upper bound on valid node indices (`nodes.len`).
    pub fn node_bound(): usize {
        return _.nodes.len;
    }

    /// Return an upper bound on valid edge indices (`edges.len`).
    pub fn edge_bound(): usize {
        return _.edges.len;
    }

    /// Return `true` if node `a` exists in the graph.
    pub fn contains_node(a: NodeIndex): bool {
        let ix = a.index();
        if (ix >= _.nodes.len) {
            return false;
        }
        return _.nodes[ix].is_occupied();
    }

    /// Add a node with associated data `weight` to the graph, recycling a vacant slot if available.
    ///
    /// Computes in **O(1)** time. Returns the stable `NodeIndex`.
    pub fn add_node(*_, weight: N): NodeIndex {
        let idx = _.free_node;
        if (!idx.is_end()) {
            let slot = idx.index();
            _.free_node = _.nodes[slot].free_next;
            _.nodes[slot] = StableNode<N>.occupied(weight);
            _.live_node_count += 1;
            return idx;
        }
        let new_idx = NodeIndex.new(_.nodes.len);
        _.nodes.push(StableNode<N>.occupied(weight));
        _.live_node_count += 1;
        return new_idx;
    }

    /// Access the weight for node `a`, or `null` if vacant / out of bounds.
    pub fn node_weight(a: NodeIndex): N? {
        let ix = a.index();
        if (ix >= _.nodes.len) {
            return null;
        }
        return _.nodes[ix].weight;
    }

    /// Update the weight for node `a`, returning `true` if occupied.
    pub fn set_node_weight(*_, a: NodeIndex, weight: N): bool {
        let ix = a.index();
        if (ix >= _.nodes.len || !_.nodes[ix].is_occupied()) {
            return false;
        }
        _.nodes[ix].weight = weight;
        return true;
    }

    /// Add an edge from `a` to `b` with `weight`, recycling a vacant edge slot if available.
    ///
    /// Computes in **O(1)** time. Returns the stable `EdgeIndex`, or `EdgeIndex.end()` if `a` or `b` does not exist.
    pub fn add_edge(*_, a: NodeIndex, b: NodeIndex, weight: E): EdgeIndex {
        if (!_.contains_node(a) || !_.contains_node(b)) {
            return EdgeIndex.end();
        }
        let ai = a.index();
        let bi = b.index();
        let edge = StableEdge<E>.occupied(weight, a, b);

        let edge_idx = _.free_edge;
        let recycled = !edge_idx.is_end();
        if (!recycled) {
            edge_idx = EdgeIndex.new(_.edges.len);
        }

        if (ai == bi) {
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

        if (recycled) {
            let slot = edge_idx.index();
            _.free_edge = _.edges[slot].next[0];
            _.edges[slot] = edge;
        } else {
            _.edges.push(edge);
        }
        _.live_edge_count += 1;
        return edge_idx;
    }

    /// Add or update an edge from `a` to `b`.
    pub fn update_edge(*_, a: NodeIndex, b: NodeIndex, weight: E): EdgeIndex {
        let existing = _.find_edge(a, b);
        if (ix := existing) {
            _.edges[ix.index()].weight = weight;
            return ix;
        }
        return _.add_edge(a, b, weight);
    }

    /// Access the weight for edge `e`, or `null` if vacant / out of bounds.
    pub fn edge_weight(e: EdgeIndex): E? {
        let ix = e.index();
        if (ix >= _.edges.len) {
            return null;
        }
        return _.edges[ix].weight;
    }

    /// Update the weight for edge `e`, returning `true` if occupied.
    pub fn set_edge_weight(*_, e: EdgeIndex, weight: E): bool {
        let ix = e.index();
        if (ix >= _.edges.len || !_.edges[ix].is_occupied()) {
            return false;
        }
        _.edges[ix].weight = weight;
        return true;
    }

    /// Access the source and target nodes for edge `e`.
    pub fn edge_endpoints(e: EdgeIndex): EdgeEndpoints? {
        let ix = e.index();
        if (ix >= _.edges.len || !_.edges[ix].is_occupied()) {
            return null;
        }
        return EdgeEndpoints.new(_.edges[ix].node[0], _.edges[ix].node[1]);
    }

    /// Remove an edge and return its weight, pushing its slot onto `free_edge`.
    ///
    /// Does **not** invalidate any other node or edge indices.
    pub fn remove_edge(*_, e: EdgeIndex): E? {
        let ei = e.index();
        if (ei >= _.edges.len || !_.edges[ei].is_occupied()) {
            return null;
        }
        let edge_node = _.edges[ei].node;
        let edge_next = _.edges[ei].next;
        let removed_weight = _.edges[ei].weight;

        // Unlink from both endpoint chains.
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

        // Push slot `ei` onto the edge free-list.
        _.edges[ei].weight = null;
        _.edges[ei].next[0] = _.free_edge;
        _.edges[ei].next[1] = EdgeIndex.end();
        _.edges[ei].node[0] = NodeIndex.end();
        _.edges[ei].node[1] = NodeIndex.end();
        _.free_edge = e;
        _.live_edge_count -= 1;
        return removed_weight;
    }

    /// Remove node `a` and all its incident edges, pushing its slot onto `free_node`.
    ///
    /// Does **not** invalidate any other node or edge indices.
    pub fn remove_node(*_, a: NodeIndex): N? {
        let ai = a.index();
        if (ai >= _.nodes.len || !_.nodes[ai].is_occupied()) {
            return null;
        }
        let d: usize = 0;
        while (d < 2) {
            while (!_.nodes[ai].next[d].is_end()) {
                let ed = _.nodes[ai].next[d];
                * = _.remove_edge(ed);
            }
            d += 1;
        }
        let removed_weight = _.nodes[ai].weight;
        _.nodes[ai] = StableNode<N>.vacant(_.free_node);
        _.free_node = a;
        _.live_node_count -= 1;
        return removed_weight;
    }

    /// Find an edge from `a` to `b`.
    pub fn find_edge(a: NodeIndex, b: NodeIndex): EdgeIndex? {
        if (!_.directed) {
            return _.find_edge_undirected(a, b);
        }
        if (!_.contains_node(a)) {
            return null;
        }
        let edix = _.nodes[a.index()].next[0];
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

    /// Find an edge between `a` and `b` in either direction.
    pub fn find_edge_undirected(a: NodeIndex, b: NodeIndex): EdgeIndex? {
        if (!_.contains_node(a)) {
            return null;
        }
        let ai = a.index();
        let d: usize = 0;
        while (d < 2) {
            let edix = _.nodes[ai].next[d];
            while (!edix.is_end()) {
                let ei = edix.index();
                if (ei >= _.edges.len) {
                    break;
                }
                if (_.edges[ei].node[1 - d].eq(b)) {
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
    pub fn neighbors(a: NodeIndex): []NodeIndex {
        if (_.directed) {
            return _.neighbors_directed(a, Direction.Outgoing);
        }
        return _.neighbors_undirected(a);
    }

    /// Return neighbors of node `a` in direction `dir`.
    pub fn neighbors_directed(a: NodeIndex, dir: Direction): []NodeIndex {
        if (!_.directed) {
            return _.neighbors_undirected(a);
        }
        if (!_.contains_node(a)) {
            return [];
        }
        let out: []NodeIndex = [];
        let d = dir.index();
        let edix = _.nodes[a.index()].next[d];
        while (!edix.is_end()) {
            let ei = edix.index();
            if (ei >= _.edges.len) {
                break;
            }
            out.push(_.edges[ei].node[1 - d]);
            edix = _.edges[ei].next[d];
        }
        return out;
    }

    /// Return all neighbors of `a` regardless of edge direction.
    pub fn neighbors_undirected(a: NodeIndex): []NodeIndex {
        if (!_.contains_node(a)) {
            return [];
        }
        let ai = a.index();
        let out: []NodeIndex = [];
        let edix = _.nodes[ai].next[0];
        while (!edix.is_end()) {
            let ei = edix.index();
            if (ei >= _.edges.len) {
                break;
            }
            out.push(_.edges[ei].node[1]);
            edix = _.edges[ei].next[0];
        }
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

    /// Return all active node indices.
    pub fn node_indices(): []NodeIndex {
        let out: []NodeIndex = [];
        let i: usize = 0;
        while (i < _.nodes.len) {
            if (_.nodes[i].is_occupied()) {
                out.push(NodeIndex.new(i));
            }
            i += 1;
        }
        return out;
    }

    /// Return all active edge indices.
    pub fn edge_indices(): []EdgeIndex {
        let out: []EdgeIndex = [];
        let i: usize = 0;
        while (i < _.edges.len) {
            if (_.edges[i].is_occupied()) {
                out.push(EdgeIndex.new(i));
            }
            i += 1;
        }
        return out;
    }

    /// Return all active external nodes without edges in direction `dir`.
    pub fn externals(dir: Direction): []NodeIndex {
        let out: []NodeIndex = [];
        let d = dir.index();
        let i: usize = 0;
        while (i < _.nodes.len) {
            if (_.nodes[i].is_occupied()) {
                if (_.directed) {
                    if (_.nodes[i].next[d].is_end()) {
                        out.push(NodeIndex.new(i));
                    }
                } else {
                    if (_.nodes[i].next[0].is_end() && _.nodes[i].next[1].is_end()) {
                        out.push(NodeIndex.new(i));
                    }
                }
            }
            i += 1;
        }
        return out;
    }

    /// Remove all nodes where `keep[i]` is `false`.
    pub fn retain_nodes(*_, keep: []bool) {
        let i: usize = 0;
        while (i < _.nodes.len) {
            if (_.nodes[i].is_occupied() && i < keep.len && !keep[i]) {
                * = _.remove_node(NodeIndex.new(i));
            }
            i += 1;
        }
    }

    /// Remove all edges where `keep[i]` is `false`.
    pub fn retain_edges(*_, keep: []bool) {
        let i: usize = 0;
        while (i < _.edges.len) {
            if (_.edges[i].is_occupied() && i < keep.len && !keep[i]) {
                * = _.remove_edge(EdgeIndex.new(i));
            }
            i += 1;
        }
    }

    /// Remove all nodes and edges, resetting free-lists.
    pub fn clear(*_) {
        _.nodes = [];
        _.edges = [];
        _.live_node_count = 0;
        _.live_edge_count = 0;
        _.free_node = NodeIndex.end();
        _.free_edge = EdgeIndex.end();
    }

    /// Remove all edges while preserving live nodes and their indices.
    pub fn clear_edges(*_) {
        _.edges = [];
        _.live_edge_count = 0;
        _.free_edge = EdgeIndex.end();
        let i: usize = 0;
        while (i < _.nodes.len) {
            if (_.nodes[i].is_occupied()) {
                _.nodes[i].next[0] = EdgeIndex.end();
                _.nodes[i].next[1] = EdgeIndex.end();
            }
            i += 1;
        }
    }

    /// Export this `StableGraph` as an `AdjView` preserving node index slots (`active[i]`).
    pub fn to_adj_view(): AdjView {
        let view = AdjView.new(_.nodes.len, _.directed);
        let i: usize = 0;
        while (i < _.nodes.len) {
            view.active[i] = _.nodes[i].is_occupied();
            i += 1;
        }
        let j: usize = 0;
        while (j < _.edges.len) {
            if (_.edges[j].is_occupied()) {
                view.add_edge(_.edges[j].node[0].index(), _.edges[j].node[1].index(), 1.0);
            }
            j += 1;
        }
        return view;
    }
}

/// Type alias for a directed integer-weighted `StableGraph` (`petgraph::stable_graph::StableDiGraph`).
@cfg(FEATURE_STABLE_GRAPH)
pub type StableDiGraph = StableGraph<i64, i64>;

/// Type alias for an undirected integer-weighted `StableGraph` (`petgraph::stable_graph::StableUnGraph`).
@cfg(FEATURE_STABLE_GRAPH)
pub type StableUnGraph = StableGraph<i64, i64>;

/// Serialization proxy for `StableGraph<N, E>` preserving holes (`stable_graph/serialization.rs`).
@cfg(FEATURE_SERDE)
@[Clone, Debug]
pub struct StableGraphSerProxy<N, E> {
    /// Optional node slots (`null` for vacant holes).
    pub nodes: []N?;
    /// Optional edge slots `(source, target, weight)`.
    pub edge_sources: []usize;
    /// Edge target slots.
    pub edge_targets: []usize;
    /// Optional edge weights (`null` for vacant holes).
    pub edge_weights: []E?;
    /// Whether the graph is directed.
    pub directed: bool = true;

    /// Convert a `StableGraph<N, E>` into its hole-preserving serialization proxy.
    pub static fn from_stable_graph(g: StableGraph<N, E>): StableGraphSerProxy<N, E> {
        let ns: []N? = [];
        let i: usize = 0;
        while (i < g.nodes.len) {
            ns.push(g.nodes[i].weight);
            i += 1;
        }
        let es: []usize = [];
        let et: []usize = [];
        let ew: []E? = [];
        let j: usize = 0;
        while (j < g.edges.len) {
            es.push(g.edges[j].node[0].index());
            et.push(g.edges[j].node[1].index());
            ew.push(g.edges[j].weight);
            j += 1;
        }
        return StableGraphSerProxy<N, E>{
            nodes: ns,
            edge_sources: es,
            edge_targets: et,
            edge_weights: ew,
            directed: g.directed,
        };
    }
}
