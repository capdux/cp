// Source: crates.io/petgraph (https://github.com/petgraph/petgraph)
// Graph traversal walkers and adaptors (petgraph::visit::{traversal, reversed, filter, undirected_adaptor}).
// Provides Dfs, DfsPostOrder, Bfs, Topo, Reversed, NodeFiltered, EdgeFiltered,
// FilterNode, FilterEdge, UndirectedAdaptor, and AdjacencyMatrix.

import { Direction, FixedBitSet, macro_access0 } from "./core.cp";
import { AdjView, Walker, GraphBase, GraphProp, NodeCount, EdgeCount, NodeIndexable, IntoNeighbors, IntoNeighborsDirected } from "./visit_traits.cp";

const FEATURE_STD: bool = true;

/// Visit nodes of a graph in a depth-first-search (DFS) emitting nodes in
/// pre-order (when they are discovered).
///
/// The traversal starts at a given node and only traverses nodes reachable
/// from it. `Dfs` is not recursive.
@[Clone, Debug]
pub struct Dfs {
    /// The stack of nodes to visit.
    pub stack: []usize;
    /// The map of discovered nodes.
    pub discovered: FixedBitSet;

    /// Create a new `Dfs`, using the graph's visitor map, and put `start`
    /// in the stack of nodes to visit.
    pub static fn new(graph: AdjView, start: usize): Dfs {
        let dfs = Dfs.empty(graph);
        dfs.move_to(start);
        return dfs;
    }

    /// Create a `Dfs` from a vector and a visit map.
    pub static fn from_parts(stack: []usize, discovered: FixedBitSet): Dfs {
        return Dfs{ stack: stack, discovered: discovered };
    }

    /// Clear the visit state.
    pub fn reset(*_, graph: AdjView) {
        _.discovered.clear();
        _.discovered.grow(graph.node_bound_val);
        _.stack = [];
    }

    /// Create a new `Dfs` using the graph's visitor map, and no stack.
    pub static fn empty(graph: AdjView): Dfs {
        return Dfs{
            stack: [],
            discovered: FixedBitSet.with_capacity(graph.node_bound_val),
        };
    }

    /// Keep the discovered map, but clear the visit stack and restart
    /// the dfs from a particular node.
    pub fn move_to(*_, start: usize) {
        _.stack = [];
        _.stack.push(start);
    }

    /// Return the next node in the dfs, or `null` if the traversal is done.
    pub fn next(*_, graph: AdjView): usize? {
        while (_.stack.len > 0) {
            let popped = _.stack.pop();
            if (node := popped) {
                if (!_.discovered.put(node)) {
                    let nbrs = graph.neighbors(node);
                    let i: usize = 0;
                    while (i < nbrs.len) {
                        let succ = nbrs[i];
                        if (!_.discovered.contains(succ)) {
                            _.stack.push(succ);
                        }
                        i += 1;
                    }
                    return node;
                }
            }
        }
        return null;
    }

    /// Collect all remaining nodes reachable by this `Dfs` into a slice.
    pub fn collect_all(*_, graph: AdjView): []usize {
        let out: []usize = [];
        while (true) {
            let nxt = _.next(graph);
            if (n := nxt) {
                out.push(n);
            } else {
                break;
            }
        }
        return out;
    }
}

/// Visit nodes in a depth-first-search (DFS) emitting nodes in post-order
/// (each node after all its descendants have been emitted).
///
/// `DfsPostOrder` is not recursive.
@[Clone, Debug]
pub struct DfsPostOrder {
    /// The stack of nodes to visit.
    pub stack: []usize;
    /// The map of discovered nodes.
    pub discovered: FixedBitSet;
    /// The map of finished nodes.
    pub finished: FixedBitSet;

    /// Create a new `DfsPostOrder` using the graph's visitor map, and put
    /// `start` in the stack of nodes to visit.
    pub static fn new(graph: AdjView, start: usize): DfsPostOrder {
        let dfs = DfsPostOrder.empty(graph);
        dfs.move_to(start);
        return dfs;
    }

    /// Create a new `DfsPostOrder` using the graph's visitor map, and no stack.
    pub static fn empty(graph: AdjView): DfsPostOrder {
        return DfsPostOrder{
            stack: [],
            discovered: FixedBitSet.with_capacity(graph.node_bound_val),
            finished: FixedBitSet.with_capacity(graph.node_bound_val),
        };
    }

    /// Clear the visit state.
    pub fn reset(*_, graph: AdjView) {
        _.discovered.clear();
        _.discovered.grow(graph.node_bound_val);
        _.finished.clear();
        _.finished.grow(graph.node_bound_val);
        _.stack = [];
    }

    /// Keep the discovered and finished map, but clear the visit stack and restart
    /// the dfs from a particular node.
    pub fn move_to(*_, start: usize) {
        _.stack = [];
        _.stack.push(start);
    }

    /// Return the next node in the traversal, or `null` if the traversal is done.
    pub fn next(*_, graph: AdjView): usize? {
        while (_.stack.len > 0) {
            let nx = _.stack[_.stack.len - 1];
            if (!_.discovered.put(nx)) {
                // First time visiting `nx`: Push neighbors, don't pop `nx`.
                let nbrs = graph.neighbors(nx);
                let i: usize = 0;
                while (i < nbrs.len) {
                    let succ = nbrs[i];
                    if (!_.discovered.contains(succ)) {
                        _.stack.push(succ);
                    }
                    i += 1;
                }
            } else {
                * = _.stack.pop();
                if (!_.finished.put(nx)) {
                    // Second time: All reachable nodes must have been finished.
                    return nx;
                }
            }
        }
        return null;
    }

    /// Collect all remaining nodes in post-order into a slice.
    pub fn collect_all(*_, graph: AdjView): []usize {
        let out: []usize = [];
        while (true) {
            let nxt = _.next(graph);
            if (n := nxt) {
                out.push(n);
            } else {
                break;
            }
        }
        return out;
    }
}

/// A breadth first search (BFS) of a graph (`visit::Bfs`).
///
/// The traversal starts at a given node and only traverses nodes reachable
/// from it.
@[Clone, Debug]
pub struct Bfs {
    /// The queue of nodes to visit.
    pub queue: []usize;
    /// Front cursor into `queue` for O(1) dequeue.
    pub head: usize = 0;
    /// The map of discovered nodes.
    pub discovered: FixedBitSet;

    /// Create a new `Bfs`, using the graph's visitor map, and put `start`
    /// in the stack of nodes to visit.
    pub static fn new(graph: AdjView, start: usize): Bfs {
        let discovered = FixedBitSet.with_capacity(graph.node_bound_val);
        * = discovered.put(start);
        let q: []usize = [];
        q.push(start);
        return Bfs{
            queue: q,
            head: 0,
            discovered: discovered,
        };
    }

    /// Create a new `Bfs` using the graph's visitor map, and no queue.
    pub static fn empty(graph: AdjView): Bfs {
        return Bfs{
            queue: [],
            head: 0,
            discovered: FixedBitSet.with_capacity(graph.node_bound_val),
        };
    }

    /// Clear the visit state.
    pub fn reset(*_, graph: AdjView) {
        _.discovered.clear();
        _.discovered.grow(graph.node_bound_val);
        _.queue = [];
        _.head = 0;
    }

    /// Keep the discovered map, but clear the queue and restart from `start`.
    pub fn move_to(*_, start: usize) {
        _.queue = [];
        _.head = 0;
        * = _.discovered.put(start);
        _.queue.push(start);
    }

    /// Return the next node in the bfs, or `null` if the traversal is done.
    pub fn next(*_, graph: AdjView): usize? {
        if (_.head >= _.queue.len) {
            return null;
        }
        let node = _.queue[_.head];
        _.head += 1;
        let nbrs = graph.neighbors(node);
        let i: usize = 0;
        while (i < nbrs.len) {
            let succ = nbrs[i];
            if (!_.discovered.put(succ)) {
                _.queue.push(succ);
            }
            i += 1;
        }
        return node;
    }

    /// Collect all remaining nodes in BFS order into a slice.
    pub fn collect_all(*_, graph: AdjView): []usize {
        let out: []usize = [];
        while (true) {
            let nxt = _.next(graph);
            if (n := nxt) {
                out.push(n);
            } else {
                break;
            }
        }
        return out;
    }
}

/// A topological order traversal for a graph (`visit::Topo`).
///
/// Uses Kahn-style zero-in-degree frontier expansion.
@[Clone, Debug]
pub struct Topo {
    /// Stack of nodes ready to be emitted (all incoming neighbors visited).
    pub tovisit: []usize;
    /// Map of already-emitted nodes.
    pub ordered: FixedBitSet;

    /// Create a new `Topo`, using the graph's visitor map, and put all
    /// initial nodes with no incoming edges in the to-visit list.
    pub static fn new(graph: AdjView): Topo {
        let topo = Topo.empty(graph);
        topo.extend_with_initials(graph);
        return topo;
    }

    /// Create a new `Topo` with an empty to-visit stack.
    pub static fn empty(graph: AdjView): Topo {
        return Topo{
            tovisit: [],
            ordered: FixedBitSet.with_capacity(graph.node_bound_val),
        };
    }

    /// Populate `tovisit` with all active nodes that have no incoming edges.
    pub fn extend_with_initials(*_, graph: AdjView) {
        let nodes = graph.active_nodes();
        let i: usize = 0;
        while (i < nodes.len) {
            let n = nodes[i];
            let inc = graph.incoming_neighbors(n);
            if (inc.len == 0) {
                _.tovisit.push(n);
            }
            i += 1;
        }
    }

    /// Clear the visit state and repopulate with initial nodes.
    pub fn reset(*_, graph: AdjView) {
        _.ordered.clear();
        _.ordered.grow(graph.node_bound_val);
        _.tovisit = [];
        _.extend_with_initials(graph);
    }

    /// Return the next node in the current topological order traversal, or
    /// `null` if the traversal is at the end.
    ///
    /// *Note:* The graph may not have a complete topological order, and the only
    /// way to know is to run the whole traversal and make sure it visits every node.
    pub fn next(*_, graph: AdjView): usize? {
        while (_.tovisit.len > 0) {
            let popped = _.tovisit.pop();
            if (nix := popped) {
                if (_.ordered.contains(nix)) {
                    continue;
                }
                * = _.ordered.put(nix);
                let nbrs = graph.neighbors(nix);
                let i: usize = 0;
                while (i < nbrs.len) {
                    let neigh = nbrs[i];
                    // Look at each neighbor, and those that only have incoming edges
                    // from the already ordered list are the next to visit.
                    let inc = graph.incoming_neighbors(neigh);
                    let all_ordered = true;
                    let j: usize = 0;
                    while (j < inc.len) {
                        if (!_.ordered.contains(inc[j])) {
                            all_ordered = false;
                            break;
                        }
                        j += 1;
                    }
                    if (all_ordered) {
                        _.tovisit.push(neigh);
                    }
                    i += 1;
                }
                return nix;
            }
        }
        return null;
    }

    /// Collect all nodes emitted by this topological traversal.
    pub fn collect_all(*_, graph: AdjView): []usize {
        let out: []usize = [];
        while (true) {
            let nxt = _.next(graph);
            if (n := nxt) {
                out.push(n);
            } else {
                break;
            }
        }
        return out;
    }
}

/// An edge-reversing graph adaptor (`visit::Reversed`).
///
/// All edges have the opposite direction with `Reversed`.
@[Clone, Debug]
pub struct Reversed {
    /// Underlying graph view.
    pub inner: AdjView;

    /// Wrap a graph view so all edge directions are reversed.
    pub static fn new(g: AdjView): Reversed {
        return Reversed{ inner: g };
    }

    /// Return the underlying graph (`access0!`).
    pub fn graph(): AdjView {
        return macro_access0<AdjView>(_.inner);
    }

    /// Return neighbors of `a` in the reversed graph (i.e. incoming neighbors of `a`).
    pub fn neighbors(a: usize): []usize {
        return _.inner.neighbors_directed(a, Direction.Incoming);
    }

    /// Return neighbors of `a` in `dir` in the reversed graph.
    pub fn neighbors_directed(a: usize, dir: Direction): []usize {
        return _.inner.neighbors_directed(a, dir.opposite());
    }

    /// Materialize the reversed graph as a standalone `AdjView`.
    pub fn to_adj_view(): AdjView {
        return _.inner.reversed();
    }
}

impl GraphBase for Reversed {
    fn graph_base_is_valid(): bool {
        return true;
    }
}

impl GraphProp for Reversed {
    fn is_directed(): bool {
        return _.inner.directed;
    }
}

impl NodeCount for Reversed {
    fn node_count(): usize {
        return _.inner.node_count();
    }
}

impl EdgeCount for Reversed {
    fn edge_count(): usize {
        return _.inner.edge_count();
    }
}

impl NodeIndexable for Reversed {
    fn node_bound(): usize {
        return _.inner.node_bound_val;
    }

    fn to_index(a: usize): usize {
        return a;
    }

    fn from_index(i: usize): usize {
        return i;
    }
}

impl IntoNeighbors for Reversed {
    fn neighbors_of(a: usize): []usize {
        return _.neighbors(a);
    }
}

impl IntoNeighborsDirected for Reversed {
    fn neighbors_directed_of(a: usize, dir: Direction): []usize {
        return _.neighbors_directed(a, dir);
    }
}

/// A trait for filtering nodes in `NodeFiltered` (`visit::FilterNode`).
pub trait FilterNode {
    /// Return `true` if `node` should be included in the filtered graph.
    fn include_node(node: usize): bool;
}

/// `FixedBitSet` implementation of `FilterNode` (includes nodes whose bit is set).
impl FilterNode for FixedBitSet {
    fn include_node(node: usize): bool {
        return _.contains(node);
    }
}

/// A trait for filtering edges in `EdgeFiltered` (`visit::FilterEdge`).
pub trait FilterEdge {
    /// Return `true` if edge `(u, v, weight)` should be included in the filtered graph.
    fn include_edge(u: usize, v: usize, weight: f64): bool;
}

/// A node-filtering graph adaptor (`visit::NodeFiltered`).
///
/// Only nodes included by `included_nodes` (and edges whose both endpoints are included)
/// are visible through this adaptor.
@[Clone, Debug]
pub struct NodeFiltered {
    /// Underlying graph view.
    pub inner: AdjView;
    /// Bitset of included nodes.
    pub included: FixedBitSet;

    /// Create a new `NodeFiltered` adaptor from a graph and node-inclusion bitset.
    pub static fn new(g: AdjView, included: FixedBitSet): NodeFiltered {
        return NodeFiltered{ inner: g, included: included };
    }

    /// Return the underlying graph (`access0!`).
    pub fn graph(): AdjView {
        return macro_access0<AdjView>(_.inner);
    }

    /// Return `true` if `node` is included by the filter.
    pub fn is_node_included(node: usize): bool {
        return _.included.contains(node);
    }

    /// Return filtered neighbors of `a`.
    pub fn neighbors(a: usize): []usize {
        if (!_.included.contains(a)) {
            return [];
        }
        let raw = _.inner.neighbors(a);
        let out: []usize = [];
        let i: usize = 0;
        while (i < raw.len) {
            if (_.included.contains(raw[i])) {
                out.push(raw[i]);
            }
            i += 1;
        }
        return out;
    }

    /// Return filtered neighbors of `a` in direction `dir`.
    pub fn neighbors_directed(a: usize, dir: Direction): []usize {
        if (!_.included.contains(a)) {
            return [];
        }
        let raw = _.inner.neighbors_directed(a, dir);
        let out: []usize = [];
        let i: usize = 0;
        while (i < raw.len) {
            if (_.included.contains(raw[i])) {
                out.push(raw[i]);
            }
            i += 1;
        }
        return out;
    }

    /// Return all active node identifiers passing the filter.
    pub fn node_identifiers(): []usize {
        let raw = _.inner.active_nodes();
        let out: []usize = [];
        let i: usize = 0;
        while (i < raw.len) {
            if (_.included.contains(raw[i])) {
                out.push(raw[i]);
            }
            i += 1;
        }
        return out;
    }

    /// Materialize the filtered graph as a standalone `AdjView`.
    pub fn to_adj_view(): AdjView {
        let out = AdjView.new(_.inner.node_bound_val, _.inner.directed);
        let i: usize = 0;
        while (i < _.inner.node_bound_val) {
            let act = (i < _.inner.active.len) && _.inner.active[i] && _.included.contains(i);
            out.active[i] = act;
            i += 1;
        }
        let u: usize = 0;
        while (u < _.inner.adj.len) {
            if (_.included.contains(u)) {
                let j: usize = 0;
                while (j < _.inner.adj[u].len) {
                    let v = _.inner.adj[u][j];
                    if (_.included.contains(v)) {
                        out.adj[u].push(v);
                        out.weights[u].push(_.inner.weights[u][j]);
                    }
                    j += 1;
                }
            }
            u += 1;
        }
        return out;
    }
}

/// An edge-filtering graph adaptor (`visit::EdgeFiltered`).
///
/// Filters edges based on a weight threshold or custom predicate parameters.
@[Clone, Debug]
pub struct EdgeFiltered {
    /// Underlying graph view.
    pub inner: AdjView;
    /// Minimum edge weight to include (inclusive).
    pub min_weight: f64 = -1.0e300;
    /// Maximum edge weight to include (inclusive).
    pub max_weight: f64 = 1.0e300;
    /// Whether self-loops are excluded.
    pub exclude_self_loops: bool = false;

    /// Create a new `EdgeFiltered` adaptor with weight bounds `[min_w, max_w]`.
    pub static fn from_weight_range(g: AdjView, min_w: f64, max_w: f64): EdgeFiltered {
        return EdgeFiltered{
            inner: g,
            min_weight: min_w,
            max_weight: max_w,
            exclude_self_loops: false,
        };
    }

    /// Create an `EdgeFiltered` adaptor that excludes self-loops.
    pub static fn without_self_loops(g: AdjView): EdgeFiltered {
        return EdgeFiltered{
            inner: g,
            min_weight: -1.0e300,
            max_weight: 1.0e300,
            exclude_self_loops: true,
        };
    }

    /// Return the underlying graph (`access0!`).
    pub fn graph(): AdjView {
        return macro_access0<AdjView>(_.inner);
    }

    /// Return `true` if edge `(u, v, w)` passes the filter.
    pub fn edge_passes(u: usize, v: usize, w: f64): bool {
        if (_.exclude_self_loops && u == v) {
            return false;
        }
        return w >= _.min_weight && w <= _.max_weight;
    }

    /// Return filtered outgoing neighbors of `a`.
    pub fn neighbors(a: usize): []usize {
        if (a >= _.inner.adj.len) {
            return [];
        }
        let out: []usize = [];
        let j: usize = 0;
        while (j < _.inner.adj[a].len) {
            let v = _.inner.adj[a][j];
            let w = _.inner.weights[a][j];
            if (_.edge_passes(a, v, w)) {
                out.push(v);
            }
            j += 1;
        }
        return out;
    }

    /// Materialize the edge-filtered graph as a standalone `AdjView`.
    pub fn to_adj_view(): AdjView {
        let out = AdjView.new(_.inner.node_bound_val, _.inner.directed);
        let i: usize = 0;
        while (i < _.inner.node_bound_val) {
            if (i < _.inner.active.len) {
                out.active[i] = _.inner.active[i];
            }
            i += 1;
        }
        let u: usize = 0;
        while (u < _.inner.adj.len) {
            let j: usize = 0;
            while (j < _.inner.adj[u].len) {
                let v = _.inner.adj[u][j];
                let w = _.inner.weights[u][j];
                if (_.edge_passes(u, v, w)) {
                    out.adj[u].push(v);
                    out.weights[u].push(w);
                }
                j += 1;
            }
            u += 1;
        }
        return out;
    }
}

/// An undirected adaptor for a directed graph (`visit::UndirectedAdaptor`).
///
/// Treats every directed edge `(u, v)` as an undirected edge between `u` and `v`.
@[Clone, Debug]
pub struct UndirectedAdaptor {
    /// Underlying graph view.
    pub inner: AdjView;

    /// Wrap a directed graph as an undirected graph view.
    pub static fn new(g: AdjView): UndirectedAdaptor {
        return UndirectedAdaptor{ inner: g };
    }

    /// Return the underlying graph (`access0!`).
    pub fn graph(): AdjView {
        return macro_access0<AdjView>(_.inner);
    }

    /// Return all neighbors (both outgoing and incoming) of `a`.
    pub fn neighbors(a: usize): []usize {
        if (!_.inner.directed) {
            return _.inner.neighbors(a);
        }
        let out: []usize = [];
        let out_n = _.inner.neighbors(a);
        let i: usize = 0;
        while (i < out_n.len) {
            out.push(out_n[i]);
            i += 1;
        }
        let in_n = _.inner.incoming_neighbors(a);
        let j: usize = 0;
        while (j < in_n.len) {
            if (in_n[j] != a) {
                out.push(in_n[j]);
            }
            j += 1;
        }
        return out;
    }

    /// Materialize the undirected view as a standalone `AdjView`.
    pub fn to_adj_view(): AdjView {
        let out = AdjView.new(_.inner.node_bound_val, false);
        let i: usize = 0;
        while (i < _.inner.node_bound_val) {
            if (i < _.inner.active.len) {
                out.active[i] = _.inner.active[i];
            }
            i += 1;
        }
        let u: usize = 0;
        while (u < _.inner.adj.len) {
            let j: usize = 0;
            while (j < _.inner.adj[u].len) {
                let v = _.inner.adj[u][j];
                let w = _.inner.weights[u][j];
                out.add_edge(u, v, w);
                j += 1;
            }
            u += 1;
        }
        return out;
    }
}

impl GraphBase for UndirectedAdaptor {
    fn graph_base_is_valid(): bool {
        return true;
    }
}

impl GraphProp for UndirectedAdaptor {
    fn is_directed(): bool {
        return false;
    }
}

impl NodeCount for UndirectedAdaptor {
    fn node_count(): usize {
        return _.inner.node_count();
    }
}

impl EdgeCount for UndirectedAdaptor {
    fn edge_count(): usize {
        return _.inner.edge_count();
    }
}

impl IntoNeighbors for UndirectedAdaptor {
    fn neighbors_of(a: usize): []usize {
        return _.neighbors(a);
    }
}

/// Bitset-backed adjacency matrix for O(1) edge existence queries (`GetAdjacencyMatrix` helper).
@[Clone, Debug]
pub struct AdjacencyMatrix {
    /// Number of nodes (stride).
    pub size: usize = 0;
    /// Packed `size * size` bitset.
    pub bits: FixedBitSet;

    /// Build an `AdjacencyMatrix` from an `AdjView`.
    pub static fn from_adj_view(graph: AdjView): AdjacencyMatrix {
        let n = graph.node_bound_val;
        let bits = FixedBitSet.with_capacity(n * n);
        let u: usize = 0;
        while (u < graph.adj.len) {
            let j: usize = 0;
            while (j < graph.adj[u].len) {
                let v = graph.adj[u][j];
                if (u < n && v < n) {
                    bits.insert(u * n + v);
                }
                j += 1;
            }
            u += 1;
        }
        return AdjacencyMatrix{ size: n, bits: bits };
    }

    /// Return `true` if there is an edge from `u` to `v`.
    pub fn is_adjacent(u: usize, v: usize): bool {
        if (u >= _.size || v >= _.size) {
            return false;
        }
        return _.bits.contains(u * _.size + v);
    }

    /// Mark an edge from `u` to `v`.
    pub fn set_adjacent(*_, u: usize, v: usize) {
        if (u < _.size && v < _.size) {
            _.bits.insert(u * _.size + v);
        }
    }
}
