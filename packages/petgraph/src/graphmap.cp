// Source: crates.io/petgraph (https://github.com/petgraph/petgraph)
// Hash-table / key-addressed adjacency list graph (petgraph::graphmap).
// Provides NodeTrait, GraphMap<N, E>, DiGraphMap, UnGraphMap, GraphMapEdge,
// and full node/edge CRUD, directional queries, and Graph conversion.

import { Direction, NodeIndex, EdgeIndex, WeightedEdge, FixedBitSet } from "./core.cp";
import { AdjView } from "./visit_traits.cp";
import { Graph } from "./graph.cp";

const FEATURE_GRAPHMAP: bool = true;
const FEATURE_SERDE: bool = true;

/// A trait group for `GraphMap`'s node identifier (`graphmap::NodeTrait`).
///
/// In Rust: `pub trait NodeTrait: Copy + Ord + Hash {}`.
pub trait NodeTrait {
    /// Return a hash code for this node key.
    fn node_key_hash(): u64;
    /// Return `true` if this node key equals `other_key`.
    fn node_key_eq(other_key: i64): bool;
}

/// Compact edge entry stored in `GraphMap`'s edge list.
@cfg(FEATURE_GRAPHMAP)
@[Clone, Debug, PartialEq, Eq]
pub struct GraphMapEdge<N, E> {
    /// Source node key.
    pub from_node: N;
    /// Target node key.
    pub to_node: N;
    /// Associated edge weight.
    pub weight_val: E;

    /// Construct a new `GraphMapEdge`.
    pub static fn new(a: N, b: N, w: E): GraphMapEdge<N, E> {
        return GraphMapEdge<N, E>{ from_node: a, to_node: b, weight_val: w };
    }

    /// Return the source node key.
    pub fn source(): N {
        return _.from_node;
    }

    /// Return the target node key.
    pub fn target(): N {
        return _.to_node;
    }

    /// Return the edge weight.
    pub fn weight(): E {
        return _.weight_val;
    }
}

/// Internal adjacency entry for a node in `GraphMap`.
@cfg(FEATURE_GRAPHMAP)
@[Clone, Debug]
pub struct GraphMapAdjEntry<N> {
    /// Neighbor node key.
    pub neighbor: N;
    /// Direction of this adjacency (`Outgoing` or `Incoming`).
    pub direction: Direction;
}

/// Internal node bucket storing a node key and its adjacency list.
@cfg(FEATURE_GRAPHMAP)
@[Clone, Debug]
pub struct GraphMapNodeSlot<N> {
    /// Node identifier key.
    pub key: N;
    /// Whether this slot is currently active.
    pub active: bool = true;
    /// Adjacent neighbor entries.
    pub adj: []GraphMapAdjEntry<N>;
}

/// `GraphMap<N, E>` is an undirected or directed graph using node values as node indices
/// (`petgraph::graphmap::GraphMap<N, E, Ty>`).
///
/// The graph **does not** allow parallel edges: adding an edge between two nodes that
/// already have an edge updates its weight and returns the previous weight.
@cfg(FEATURE_GRAPHMAP)
@[Clone, Debug]
pub struct GraphMap<N, E> {
    /// Node buckets indexed by insertion slot.
    pub node_slots: []GraphMapNodeSlot<N>;
    /// Edge table storing unique `(a, b) -> weight` entries.
    pub edge_entries: []GraphMapEdge<N, E>;
    /// Active flags parallel to `edge_entries`.
    pub edge_active: []bool;
    /// Number of active nodes.
    pub live_nodes: usize = 0;
    /// Number of active edges.
    pub live_edges: usize = 0;
    /// `true` for `DiGraphMap`, `false` for `UnGraphMap`.
    pub directed: bool = true;

    /// Create a new empty directed `GraphMap`.
    pub static fn new(): GraphMap<N, E> {
        return GraphMap<N, E>{
            node_slots: [],
            edge_entries: [],
            edge_active: [],
            live_nodes: 0,
            live_edges: 0,
            directed: true,
        };
    }

    /// Create a new empty undirected `GraphMap`.
    pub static fn new_undirected(): GraphMap<N, E> {
        return GraphMap<N, E>{
            node_slots: [],
            edge_entries: [],
            edge_active: [],
            live_nodes: 0,
            live_edges: 0,
            directed: false,
        };
    }

    /// Create a new `GraphMap` with directionality and capacity hints.
    pub static fn with_capacity(nodes_cap: usize, edges_cap: usize, directed: bool): GraphMap<N, E> {
        * = nodes_cap;
        * = edges_cap;
        return GraphMap<N, E>{
            node_slots: [],
            edge_entries: [],
            edge_active: [],
            live_nodes: 0,
            live_edges: 0,
            directed: directed,
        };
    }

    /// Return the number of nodes in the graph.
    pub fn node_count(): usize {
        return _.live_nodes;
    }

    /// Return the number of edges in the graph.
    pub fn edge_count(): usize {
        return _.live_edges;
    }

    /// Return `true` if the graph has directed edges.
    pub fn is_directed(): bool {
        return _.directed;
    }

    /// Internal lookup of node slot index by key `n`.
    fn find_node_slot(n: N): usize? {
        let i: usize = 0;
        while (i < _.node_slots.len) {
            if (_.node_slots[i].active && _.node_slots[i].key == n) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    /// Internal lookup of edge slot index matching `(a, b)` (respecting directedness).
    fn find_edge_slot(a: N, b: N): usize? {
        let i: usize = 0;
        while (i < _.edge_entries.len) {
            if (_.edge_active[i]) {
                let e = _.edge_entries[i];
                if (e.from_node == a && e.to_node == b) {
                    return i;
                }
                if (!_.directed && e.from_node == b && e.to_node == a) {
                    return i;
                }
            }
            i += 1;
        }
        return null;
    }

    /// Add node `n` to the graph if not already present, returning `n`.
    pub fn add_node(*_, n: N): N {
        if (_.find_node_slot(n) == null) {
            _.node_slots.push(GraphMapNodeSlot<N>{ key: n, active: true, adj: [] });
            _.live_nodes += 1;
        }
        return n;
    }

    /// Return `true` if node `n` is contained in the graph.
    pub fn contains_node(n: N): bool {
        return _.find_node_slot(n) != null;
    }

    /// Remove node `n` and all edges incident to `n`.
    ///
    /// Return `true` if `n` existed and was removed.
    pub fn remove_node(*_, n: N): bool {
        let slot_opt = _.find_node_slot(n);
        if (slot := slot_opt) {
            _.node_slots[slot].active = false;
            _.node_slots[slot].adj = [];
            _.live_nodes -= 1;

            // Remove all edges touching `n`.
            let i: usize = 0;
            while (i < _.edge_entries.len) {
                if (_.edge_active[i]) {
                    let e = _.edge_entries[i];
                    if (e.from_node == n || e.to_node == n) {
                        _.edge_active[i] = false;
                        _.live_edges -= 1;
                    }
                }
                i += 1;
            }

            // Clean up neighbor lists of remaining active nodes.
            let s: usize = 0;
            while (s < _.node_slots.len) {
                if (_.node_slots[s].active) {
                    let kept: []GraphMapAdjEntry<N> = [];
                    let j: usize = 0;
                    while (j < _.node_slots[s].adj.len) {
                        if (_.node_slots[s].adj[j].neighbor != n) {
                            kept.push(_.node_slots[s].adj[j]);
                        }
                        j += 1;
                    }
                    _.node_slots[s].adj = kept;
                }
                s += 1;
            }
            return true;
        }
        return false;
    }

    /// Add an edge connecting `a` and `b` with associated `weight`.
    ///
    /// Inserts nodes `a` and/or `b` if they are not already in the graph.
    /// If an edge already existed between `a` and `b`, replaces its weight and returns
    /// the previous weight; otherwise returns `null`.
    pub fn add_edge(*_, a: N, b: N, weight: E): E? {
        * = _.add_node(a);
        * = _.add_node(b);
        let existing = _.find_edge_slot(a, b);
        if (idx := existing) {
            let prev = _.edge_entries[idx].weight_val;
            _.edge_entries[idx].weight_val = weight;
            return prev;
        }

        _.edge_entries.push(GraphMapEdge<N, E>.new(a, b, weight));
        _.edge_active.push(true);
        _.live_edges += 1;

        if (sa := _.find_node_slot(a)) {
            _.node_slots[sa].adj.push(GraphMapAdjEntry<N>{ neighbor: b, direction: Direction.Outgoing });
        }
        if (a != b) {
            if (sb := _.find_node_slot(b)) {
                let rev_dir = Direction.Incoming;
                if (!_.directed) {
                    rev_dir = Direction.Outgoing;
                }
                _.node_slots[sb].adj.push(GraphMapAdjEntry<N>{ neighbor: a, direction: rev_dir });
            }
        }
        return null;
    }

    /// Remove the edge between `a` and `b` and return its weight, or `null` if not found.
    pub fn remove_edge(*_, a: N, b: N): E? {
        let slot_opt = _.find_edge_slot(a, b);
        if (idx := slot_opt) {
            let prev = _.edge_entries[idx].weight_val;
            _.edge_active[idx] = false;
            _.live_edges -= 1;

            if (sa := _.find_node_slot(a)) {
                let kept: []GraphMapAdjEntry<N> = [];
                let j: usize = 0;
                while (j < _.node_slots[sa].adj.len) {
                    let ent = _.node_slots[sa].adj[j];
                    let drop = (ent.neighbor == b) && (ent.direction == .Outgoing || !_.directed);
                    if (!drop) {
                        kept.push(ent);
                    }
                    j += 1;
                }
                _.node_slots[sa].adj = kept;
            }
            if (a != b) {
                if (sb := _.find_node_slot(b)) {
                    let kept_b: []GraphMapAdjEntry<N> = [];
                    let k: usize = 0;
                    while (k < _.node_slots[sb].adj.len) {
                        let ent = _.node_slots[sb].adj[k];
                        let drop = (ent.neighbor == a) && (ent.direction == .Incoming || !_.directed);
                        if (!drop) {
                            kept_b.push(ent);
                        }
                        k += 1;
                    }
                    _.node_slots[sb].adj = kept_b;
                }
            }
            return prev;
        }
        return null;
    }

    /// Return `true` if there is an edge connecting `a` and `b`.
    pub fn contains_edge(a: N, b: N): bool {
        return _.find_edge_slot(a, b) != null;
    }

    /// Return the weight of the edge between `a` and `b`, or `null` if it does not exist.
    pub fn edge_weight(a: N, b: N): E? {
        if (idx := _.find_edge_slot(a, b)) {
            return _.edge_entries[idx].weight_val;
        }
        return null;
    }

    /// Update the weight of the edge between `a` and `b`, returning `true` if it existed.
    pub fn set_edge_weight(*_, a: N, b: N, weight: E): bool {
        if (idx := _.find_edge_slot(a, b)) {
            _.edge_entries[idx].weight_val = weight;
            return true;
        }
        return false;
    }

    /// Return all active node keys in insertion order.
    pub fn nodes(): []N {
        let out: []N = [];
        let i: usize = 0;
        while (i < _.node_slots.len) {
            if (_.node_slots[i].active) {
                out.push(_.node_slots[i].key);
            }
            i += 1;
        }
        return out;
    }

    /// Return all neighbors of node `a`.
    pub fn neighbors(a: N): []N {
        return _.neighbors_directed(a, Direction.Outgoing);
    }

    /// Return all neighbors of node `a` in direction `dir`.
    pub fn neighbors_directed(a: N, dir: Direction): []N {
        let slot_opt = _.find_node_slot(a);
        if (slot := slot_opt) {
            let out: []N = [];
            let adj = _.node_slots[slot].adj;
            let i: usize = 0;
            while (i < adj.len) {
                if (!_.directed || adj[i].direction == dir) {
                    out.push(adj[i].neighbor);
                }
                i += 1;
            }
            return out;
        }
        return [];
    }

    /// Return all edges connected to `a` (`Outgoing` for directed, all for undirected).
    pub fn edges(a: N): []GraphMapEdge<N, E> {
        return _.edges_directed(a, Direction.Outgoing);
    }

    /// Return all edges connected to `a` in direction `dir`.
    pub fn edges_directed(a: N, dir: Direction): []GraphMapEdge<N, E> {
        let out: []GraphMapEdge<N, E> = [];
        let i: usize = 0;
        while (i < _.edge_entries.len) {
            if (_.edge_active[i]) {
                let e = _.edge_entries[i];
                if (!_.directed) {
                    if (e.from_node == a) {
                        out.push(e);
                    } else if (e.to_node == a) {
                        out.push(GraphMapEdge<N, E>.new(a, e.from_node, e.weight_val));
                    }
                } else if (dir == .Outgoing) {
                    if (e.from_node == a) {
                        out.push(e);
                    }
                } else {
                    if (e.to_node == a) {
                        out.push(e);
                    }
                }
            }
            i += 1;
        }
        return out;
    }

    /// Return all active edges in the graph.
    pub fn all_edges(): []GraphMapEdge<N, E> {
        let out: []GraphMapEdge<N, E> = [];
        let i: usize = 0;
        while (i < _.edge_entries.len) {
            if (_.edge_active[i]) {
                out.push(_.edge_entries[i]);
            }
            i += 1;
        }
        return out;
    }

    /// Remove all nodes and edges from the graph.
    pub fn clear(*_) {
        _.node_slots = [];
        _.edge_entries = [];
        _.edge_active = [];
        _.live_nodes = 0;
        _.live_edges = 0;
    }

    /// Convert this `GraphMap<N, E>` into an indexed `Graph<N, E>` (`GraphMap::into_graph`).
    pub fn into_graph(): Graph<N, E> {
        let g = Graph<N, E>.with_capacity(_.live_nodes, _.live_edges, _.directed);
        let active_keys: []N = [];
        let i: usize = 0;
        while (i < _.node_slots.len) {
            if (_.node_slots[i].active) {
                active_keys.push(_.node_slots[i].key);
                * = g.add_node(_.node_slots[i].key);
            }
            i += 1;
        }
        let j: usize = 0;
        while (j < _.edge_entries.len) {
            if (_.edge_active[j]) {
                let e = _.edge_entries[j];
                let u_idx: usize = 0;
                let v_idx: usize = 0;
                let k: usize = 0;
                while (k < active_keys.len) {
                    if (active_keys[k] == e.from_node) {
                        u_idx = k;
                    }
                    if (active_keys[k] == e.to_node) {
                        v_idx = k;
                    }
                    k += 1;
                }
                * = g.add_edge(NodeIndex.new(u_idx), NodeIndex.new(v_idx), e.weight_val);
            }
            j += 1;
        }
        return g;
    }

    /// Export this `GraphMap` as an `AdjView` for `visit` & `algo` routines.
    pub fn to_adj_view(): AdjView {
        let g = _.into_graph();
        return g.to_adj_view();
    }
}

/// Directed `GraphMap` alias (`petgraph::graphmap::DiGraphMap`).
@cfg(FEATURE_GRAPHMAP)
pub type DiGraphMap = GraphMap<i64, i64>;

/// Undirected `GraphMap` alias (`petgraph::graphmap::UnGraphMap`).
@cfg(FEATURE_GRAPHMAP)
pub type UnGraphMap = GraphMap<i64, i64>;

/// Construct a `GraphMap<N, E>` from a slice of `WeightedEdge<N, E>` (`GraphMap::from_edges`).
@cfg(FEATURE_GRAPHMAP)
pub fn graphmap_from_edges<N, E>(edges: []WeightedEdge<N, E>, directed: bool): GraphMap<N, E> {
    let gm = GraphMap<N, E>.with_capacity(edges.len, edges.len, directed);
    let i: usize = 0;
    while (i < edges.len) {
        let e = edges[i];
        * = gm.add_edge(e.source, e.target, e.weight);
        i += 1;
    }
    return gm;
}
