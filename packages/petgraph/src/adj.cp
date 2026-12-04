// Source: crates.io/petgraph (https://github.com/petgraph/petgraph)
// Simple adjacency list graph representation (petgraph::adj).
// Provides AdjEdge<E>, AdjEdgeRef<E>, List<E>, UnweightedList, and full
// node/edge insertion, lookup, iteration, and AdjView export.

import { NodeIndex, EdgeIndex, WeightedEdge } from "./core.cp";
import { AdjView } from "./visit_traits.cp";

const FEATURE_STD: bool = true;

/// An outgoing edge entry stored in `adj::List<E>`.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct AdjEdge<E> {
    /// Target node index.
    pub target: usize;
    /// Associated edge weight.
    pub weight: E;

    /// Construct a new `AdjEdge<E>`.
    pub static fn new(target: usize, weight: E): AdjEdge<E> {
        return AdjEdge<E>{ target: target, weight: weight };
    }
}

/// Edge reference returned by `List::edge_references` and `List::edges` (`adj::EdgeReference`).
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct AdjEdgeRef<E> {
    /// Source node index.
    pub from_id: usize;
    /// Edge index within the source node's adjacency list.
    pub local_edge_idx: usize;
    /// Target node index.
    pub to_id: usize;
    /// Edge weight.
    pub weight_val: E;

    /// Return the source node index.
    pub fn source(): usize {
        return _.from_id;
    }

    /// Return the target node index.
    pub fn target(): usize {
        return _.to_id;
    }

    /// Return the edge weight.
    pub fn weight(): E {
        return _.weight_val;
    }
}

/// Edge identifier `(source_node, local_index)` for `adj::List` (`adj::EdgeIndex`).
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct AdjEdgeIndex {
    /// Source node index.
    pub node: usize;
    /// Position in `List.adj[node]`.
    pub edge_slot: usize;

    /// Construct a new `AdjEdgeIndex`.
    pub static fn new(node: usize, edge_slot: usize): AdjEdgeIndex {
        return AdjEdgeIndex{ node: node, edge_slot: edge_slot };
    }
}

/// Endpoints `(source, target)` returned by `List::edge_endpoints`.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct AdjEndpoints {
    /// Source node index.
    pub source: usize;
    /// Target node index.
    pub target: usize;
}

/// Adjacency list graph (`petgraph::adj::List<E, Ix>`).
///
/// A lightweight directed graph that stores only outgoing adjacency lists per node
/// (`adj[u] = [(v, weight), ...]`), with no node weights.
@[Clone, Debug]
pub struct List<E> {
    /// Outgoing adjacency lists indexed by source node.
    pub adj: [][]AdjEdge<E>;
    /// Total number of edges in the list.
    pub total_edges: usize = 0;

    /// Create a new empty `List<E>`.
    pub static fn new(): List<E> {
        return List<E>{ adj: [], total_edges: 0 };
    }

    /// Create a new `List<E>` with `n` initial nodes and no edges.
    pub static fn with_capacity(n: usize): List<E> {
        let a: [][]AdjEdge<E> = [];
        let i: usize = 0;
        while (i < n) {
            a.push([]);
            i += 1;
        }
        return List<E>{ adj: a, total_edges: 0 };
    }

    /// Return the number of nodes in the graph.
    pub fn node_count(): usize {
        return _.adj.len;
    }

    /// Return the number of edges in the graph.
    pub fn edge_count(): usize {
        return _.total_edges;
    }

    /// Add a new node to the graph and return its index.
    pub fn add_node(*_): usize {
        let idx = _.adj.len;
        _.adj.push([]);
        return idx;
    }

    /// Add a directed edge from `a` to `b` with `weight` and return its `AdjEdgeIndex`.
    pub fn add_edge(*_, a: usize, b: usize, weight: E): AdjEdgeIndex {
        let slot = _.adj[a].len;
        _.adj[a].push(AdjEdge<E>.new(b, weight));
        _.total_edges += 1;
        return AdjEdgeIndex.new(a, slot);
    }

    /// Add or update an edge from `a` to `b` with `weight`.
    /// If an edge `(a, b)` already exists, updates its weight and returns its `AdjEdgeIndex`.
    pub fn update_edge(*_, a: usize, b: usize, weight: E): AdjEdgeIndex {
        let i: usize = 0;
        while (i < _.adj[a].len) {
            if (_.adj[a][i].target == b) {
                _.adj[a][i].weight = weight;
                return AdjEdgeIndex.new(a, i);
            }
            i += 1;
        }
        return _.add_edge(a, b, weight);
    }

    /// Return the endpoints `(source, target)` for edge `e`, or `null` if invalid.
    pub fn edge_endpoints(e: AdjEdgeIndex): AdjEndpoints? {
        if (e.node >= _.adj.len || e.edge_slot >= _.adj[e.node].len) {
            return null;
        }
        return AdjEndpoints{ source: e.node, target: _.adj[e.node][e.edge_slot].target };
    }

    /// Return the weight of edge `e`, or `null` if invalid.
    pub fn edge_weight(e: AdjEdgeIndex): E? {
        if (e.node >= _.adj.len || e.edge_slot >= _.adj[e.node].len) {
            return null;
        }
        return _.adj[e.node][e.edge_slot].weight;
    }

    /// Update the weight of edge `e`, returning `true` if valid.
    pub fn set_edge_weight(*_, e: AdjEdgeIndex, weight: E): bool {
        if (e.node >= _.adj.len || e.edge_slot >= _.adj[e.node].len) {
            return false;
        }
        _.adj[e.node][e.edge_slot].weight = weight;
        return true;
    }

    /// Return `true` if there is a directed edge from `a` to `b`.
    pub fn contains_edge(a: usize, b: usize): bool {
        if (a >= _.adj.len) {
            return false;
        }
        let i: usize = 0;
        while (i < _.adj[a].len) {
            if (_.adj[a][i].target == b) {
                return true;
            }
            i += 1;
        }
        return false;
    }

    /// Return all outgoing neighbors of node `a`.
    pub fn neighbors(a: usize): []usize {
        if (a >= _.adj.len) {
            return [];
        }
        let out: []usize = [];
        let i: usize = 0;
        while (i < _.adj[a].len) {
            out.push(_.adj[a][i].target);
            i += 1;
        }
        return out;
    }

    /// Return all outgoing `AdjEdgeRef<E>` descriptors for node `a`.
    pub fn edges(a: usize): []AdjEdgeRef<E> {
        if (a >= _.adj.len) {
            return [];
        }
        let out: []AdjEdgeRef<E> = [];
        let i: usize = 0;
        while (i < _.adj[a].len) {
            out.push(AdjEdgeRef<E>{
                from_id: a,
                local_edge_idx: i,
                to_id: _.adj[a][i].target,
                weight_val: _.adj[a][i].weight,
            });
            i += 1;
        }
        return out;
    }

    /// Return all edge references across the entire adjacency list.
    pub fn edge_references(): []AdjEdgeRef<E> {
        let out: []AdjEdgeRef<E> = [];
        let u: usize = 0;
        while (u < _.adj.len) {
            let i: usize = 0;
            while (i < _.adj[u].len) {
                out.push(AdjEdgeRef<E>{
                    from_id: u,
                    local_edge_idx: i,
                    to_id: _.adj[u][i].target,
                    weight_val: _.adj[u][i].weight,
                });
                i += 1;
            }
            u += 1;
        }
        return out;
    }

    /// Remove all nodes and edges from the list.
    pub fn clear(*_) {
        _.adj = [];
        _.total_edges = 0;
    }

    /// Export this `List<E>` as an `AdjView` for `visit` & `algo` routines.
    pub fn to_adj_view(): AdjView {
        let view = AdjView.new(_.adj.len, true);
        let u: usize = 0;
        while (u < _.adj.len) {
            let i: usize = 0;
            while (i < _.adj[u].len) {
                view.adj[u].push(_.adj[u][i].target);
                view.weights[u].push(1.0);
                i += 1;
            }
            u += 1;
        }
        return view;
    }
}

/// Unweighted adjacency list alias (`petgraph::adj::UnweightedList`).
pub type UnweightedList = List<u8>;
