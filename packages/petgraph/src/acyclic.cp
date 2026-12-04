// Source: crates.io/petgraph (https://github.com/petgraph/petgraph)
// Dynamic acyclic directed graph wrapper with Pearce-Kelly online topological
// ordering (petgraph::acyclic::mod & acyclic/order_map.rs).

import { Direction, NodeIndex, EdgeIndex, FixedBitSet } from "./core.cp";
import { AdjView, GraphBase, GraphProp, NodeCount, EdgeCount } from "./visit_traits.cp";
import { Graph } from "./graph.cp";

const FEATURE_STD: bool = true;

/// A position in the topological ordering maintained by `Acyclic` (`acyclic::TopologicalPosition`).
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct TopologicalPosition {
    /// Zero-based rank in the current topological order.
    pub rank: usize = 0;

    /// Construct a new `TopologicalPosition`.
    pub static fn new(rank: usize): TopologicalPosition {
        return TopologicalPosition{ rank: rank };
    }
}

/// Error returned when an `Acyclic` mutation would introduce a cycle or fail (`acyclic::AcyclicEdgeError`).
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub enum AcyclicEdgeError {
    /// Adding this edge would create a cycle in the DAG.
    Cycle = 0,
    /// Edge is a self-loop (`a == b`).
    SelfLoop = 1,
    /// Invalid or non-existent node index.
    InvalidNode = 2,
}

/// Bijective map between `NodeIndex` and `TopologicalPosition` (`acyclic::order_map::OrderMap`).
///
/// Supports O(1) position lookup (`get_position`), O(1) node lookup (`at_position`),
/// O(1) swap-remove, and dynamic reordering for the Pearce-Kelly algorithm.
@[Clone, Debug]
pub struct OrderMap {
    /// `order[pos]` = node id at topological position `pos`.
    pub order: []usize;
    /// `node_pos[node]` = topological position of `node` (`0xffffffffffffffff` if absent).
    pub node_pos: []usize;

    /// Create an empty `OrderMap`.
    pub static fn new(): OrderMap {
        return OrderMap{ order: [], node_pos: [] };
    }

    /// Return the number of tracked nodes.
    pub fn len(): usize {
        return _.order.len;
    }

    /// Return `true` if the map is empty.
    pub fn is_empty(): bool {
        return _.order.len == 0;
    }

    /// Ensure `node_pos` can index `node`.
    fn ensure_node_slot(*_, node: usize) {
        while (_.node_pos.len <= node) {
            _.node_pos.push(0xffffffffffffffff);
        }
    }

    /// Append `node` at the end of the topological order and return its `TopologicalPosition`.
    pub fn add_node(*_, node: usize): TopologicalPosition {
        _.ensure_node_slot(node);
        let pos = _.order.len;
        _.order.push(node);
        _.node_pos[node] = pos;
        return TopologicalPosition.new(pos);
    }

    /// Look up the `TopologicalPosition` of `node`, or `null` if not tracked.
    pub fn get_position(node: usize): TopologicalPosition? {
        if (node >= _.node_pos.len) {
            return null;
        }
        let p = _.node_pos[node];
        if (p == 0xffffffffffffffff) {
            return null;
        }
        return TopologicalPosition.new(p);
    }

    /// Look up the node index at `pos`, or `null` if out of bounds.
    pub fn at_position(pos: TopologicalPosition): usize? {
        if (pos.rank >= _.order.len) {
            return null;
        }
        return _.order[pos.rank];
    }

    /// Remove `node` from the order map, shifting subsequent positions left by 1.
    pub fn remove_node(*_, node: usize): bool {
        let pos_opt = _.get_position(node);
        if (pos := pos_opt) {
            let p = pos.rank;
            _.node_pos[node] = 0xffffffffffffffff;
            let i = p;
            while (i + 1 < _.order.len) {
                let moved = _.order[i + 1];
                _.order[i] = moved;
                _.node_pos[moved] = i;
                i += 1;
            }
            * = _.order.pop();
            return true;
        }
        return false;
    }

    /// Place `node` at `pos` directly (used during Pearce-Kelly reorder).
    pub fn set_at_position(*_, pos: usize, node: usize) {
        _.ensure_node_slot(node);
        _.order[pos] = node;
        _.node_pos[node] = pos;
    }

    /// Sort a slice of positions in ascending order (insertion sort).
    pub static fn sort_positions(positions: []usize): []usize {
        let out: []usize = [];
        let i: usize = 0;
        while (i < positions.len) {
            out.push(positions[i]);
            i += 1;
        }
        let k: usize = 1;
        while (k < out.len) {
            let key = out[k];
            let j = k;
            while (j > 0 && out[j - 1] > key) {
                out[j] = out[j - 1];
                j -= 1;
            }
            out[j] = key;
            k += 1;
        }
        return out;
    }

    /// Return a copy of all node indices in topological order.
    pub fn nodes_in_order(): []usize {
        let out: []usize = [];
        let i: usize = 0;
        while (i < _.order.len) {
            out.push(_.order[i]);
            i += 1;
        }
        return out;
    }
}

/// A wrapper around a directed graph that guarantees acyclicity (DAG invariant)
/// and maintains a dynamic topological order using the Pearce-Kelly (PK) algorithm
/// (`petgraph::acyclic::Acyclic<G>`).
@[Clone, Debug]
pub struct Acyclic {
    /// Underlying directed graph (`Graph<i64, i64>`).
    pub graph: Graph<i64, i64>;
    /// Bijective node <-> topological rank map.
    pub order_map: OrderMap;

    /// Create a new empty `Acyclic` DAG.
    pub static fn new(): Acyclic {
        return Acyclic{
            graph: Graph<i64, i64>.new(),
            order_map: OrderMap.new(),
        };
    }

    /// Attempt to wrap an existing directed `Graph<i64, i64>` as an `Acyclic` DAG.
    ///
    /// Computes an initial topological ordering via Kahn's algorithm; returns `null` if the graph has a cycle.
    pub static fn try_from_graph(g: Graph<i64, i64>): Acyclic? {
        let n = g.node_count();
        let in_deg: []usize = [];
        let i: usize = 0;
        while (i < n) {
            let inc = g.neighbors_directed(NodeIndex.new(i), Direction.Incoming);
            in_deg.push(inc.len);
            i += 1;
        }

        let queue: []usize = [];
        let q_head: usize = 0;
        let k: usize = 0;
        while (k < n) {
            if (in_deg[k] == 0) {
                queue.push(k);
            }
            k += 1;
        }

        let omap = OrderMap.new();
        while (q_head < queue.len) {
            let u = queue[q_head];
            q_head += 1;
            * = omap.add_node(u);
            let nbrs = g.neighbors_directed(NodeIndex.new(u), Direction.Outgoing);
            let j: usize = 0;
            while (j < nbrs.len) {
                let v = nbrs[j].index();
                if (in_deg[v] > 0) {
                    in_deg[v] -= 1;
                    if (in_deg[v] == 0) {
                        queue.push(v);
                    }
                }
                j += 1;
            }
        }

        if (omap.len() != n) {
            return null;
        }
        return Acyclic{ graph: g, order_map: omap };
    }

    /// Return the number of nodes in the DAG.
    pub fn node_count(): usize {
        return _.graph.node_count();
    }

    /// Return the number of edges in the DAG.
    pub fn edge_count(): usize {
        return _.graph.edge_count();
    }

    /// Add a new node with `weight` to the DAG and append it to the topological order.
    pub fn add_node(*_, weight: i64): NodeIndex {
        let nix = _.graph.add_node(weight);
        * = _.order_map.add_node(nix.index());
        return nix;
    }

    /// Return the `TopologicalPosition` of node `a`, or `null` if absent.
    pub fn get_position(a: NodeIndex): TopologicalPosition? {
        return _.order_map.get_position(a.index());
    }

    /// Return the `NodeIndex` at `pos`, or `null` if out of bounds.
    pub fn at_position(pos: TopologicalPosition): NodeIndex? {
        if (n := _.order_map.at_position(pos)) {
            return NodeIndex.new(n);
        }
        return null;
    }

    /// Return all nodes in their current valid topological order.
    pub fn nodes_iter(): []NodeIndex {
        let raw = _.order_map.nodes_in_order();
        let out: []NodeIndex = [];
        let i: usize = 0;
        while (i < raw.len) {
            out.push(NodeIndex.new(raw[i]));
            i += 1;
        }
        return out;
    }

    /// Internal forward DFS within rank window `[lower_bound, upper_bound]` for Pearce-Kelly.
    /// Returns `true` if `target` is reachable (cycle detected).
    fn pk_dfs_forward(
        start: usize,
        upper_bound: usize,
        target: usize,
        visited: *FixedBitSet,
        delta_f: *[]usize
    ): bool {
        let stack: []usize = [];
        stack.push(start);
        while (stack.len > 0) {
            let popped = stack.pop();
            if (u := popped) {
                if (u == target) {
                    return true;
                }
                if (!visited.put(u)) {
                    delta_f.push(u);
                    let nbrs = _.graph.neighbors_directed(NodeIndex.new(u), Direction.Outgoing);
                    let i: usize = 0;
                    while (i < nbrs.len) {
                        let v = nbrs[i].index();
                        if (v == target) {
                            return true;
                        }
                        if (pos := _.order_map.get_position(v)) {
                            if (pos.rank < upper_bound && !visited.contains(v)) {
                                stack.push(v);
                            }
                        }
                        i += 1;
                    }
                }
            }
        }
        return false;
    }

    /// Internal backward DFS within rank window `(lower_bound, upper_bound]` for Pearce-Kelly.
    fn pk_dfs_backward(
        start: usize,
        lower_bound: usize,
        visited: *FixedBitSet,
        delta_b: *[]usize
    ) {
        let stack: []usize = [];
        stack.push(start);
        while (stack.len > 0) {
            let popped = stack.pop();
            if (u := popped) {
                if (!visited.put(u)) {
                    delta_b.push(u);
                    let inc = _.graph.neighbors_directed(NodeIndex.new(u), Direction.Incoming);
                    let i: usize = 0;
                    while (i < inc.len) {
                        let p = inc[i].index();
                        if (pos := _.order_map.get_position(p)) {
                            if (pos.rank > lower_bound && !visited.contains(p)) {
                                stack.push(p);
                            }
                        }
                        i += 1;
                    }
                }
            }
        }
    }

    /// Check whether adding edge `(a, b)` would preserve acyclicity without mutating the graph.
    pub fn is_valid_edge(a: NodeIndex, b: NodeIndex): bool {
        let ai = a.index();
        let bi = b.index();
        if (ai >= _.graph.node_count() || bi >= _.graph.node_count()) {
            return false;
        }
        if (ai == bi) {
            return false;
        }
        let pa_opt = _.order_map.get_position(ai);
        let pb_opt = _.order_map.get_position(bi);
        if (pa := pa_opt) {
            if (pb := pb_opt) {
                if (pa.rank < pb.rank) {
                    return true;
                }
                let vis = FixedBitSet.with_capacity(_.graph.node_count());
                let df: []usize = [];
                let has_cycle = _.pk_dfs_forward(bi, pa.rank, ai, &vis, &df);
                return !has_cycle;
            }
        }
        return false;
    }

    /// Attempt to add a directed edge `(a, b, weight)` while maintaining the DAG invariant
    /// and updating the topological order via Pearce-Kelly reordering.
    ///
    /// Returns the new `EdgeIndex`, or `null` if adding `(a, b)` would introduce a cycle.
    pub fn try_add_edge(*_, a: NodeIndex, b: NodeIndex, weight: i64): EdgeIndex? {
        let ai = a.index();
        let bi = b.index();
        if (ai >= _.graph.node_count() || bi >= _.graph.node_count() || ai == bi) {
            return null;
        }
        let pa_opt = _.order_map.get_position(ai);
        let pb_opt = _.order_map.get_position(bi);
        if (pa := pa_opt) {
            if (pb := pb_opt) {
                if (pa.rank < pb.rank) {
                    // Already satisfies topological order: no reordering needed.
                    return _.graph.add_edge(a, b, weight);
                }

                // Affected region: [pb.rank .. pa.rank].
                let vis_f = FixedBitSet.with_capacity(_.graph.node_count());
                let delta_f: []usize = [];
                if (_.pk_dfs_forward(bi, pa.rank, ai, &vis_f, &delta_f)) {
                    return null;
                }

                let vis_b = FixedBitSet.with_capacity(_.graph.node_count());
                let delta_b: []usize = [];
                _.pk_dfs_backward(ai, pb.rank, &vis_b, &delta_b);

                // Collect positions of delta_b and delta_f, sort them, and place delta_b before delta_f.
                let b_pos: []usize = [];
                let f_pos: []usize = [];
                let all_pos: []usize = [];

                let i: usize = 0;
                while (i < delta_b.len) {
                    if (p := _.order_map.get_position(delta_b[i])) {
                        b_pos.push(p.rank);
                        all_pos.push(p.rank);
                    }
                    i += 1;
                }
                let j: usize = 0;
                while (j < delta_f.len) {
                    if (p := _.order_map.get_position(delta_f[j])) {
                        f_pos.push(p.rank);
                        all_pos.push(p.rank);
                    }
                    j += 1;
                }

                let b_sorted = OrderMap.sort_positions(b_pos);
                let f_sorted = OrderMap.sort_positions(f_pos);
                let all_sorted = OrderMap.sort_positions(all_pos);

                // Capture nodes in sorted relative order before writing back.
                let ordered_nodes: []usize = [];
                let bi_k: usize = 0;
                while (bi_k < b_sorted.len) {
                    if (nd := _.order_map.at_position(TopologicalPosition.new(b_sorted[bi_k]))) {
                        ordered_nodes.push(nd);
                    }
                    bi_k += 1;
                }
                let fi_k: usize = 0;
                while (fi_k < f_sorted.len) {
                    if (nd := _.order_map.at_position(TopologicalPosition.new(f_sorted[fi_k]))) {
                        ordered_nodes.push(nd);
                    }
                    fi_k += 1;
                }

                let m: usize = 0;
                while (m < all_sorted.len && m < ordered_nodes.len) {
                    _.order_map.set_at_position(all_sorted[m], ordered_nodes[m]);
                    m += 1;
                }

                return _.graph.add_edge(a, b, weight);
            }
        }
        return null;
    }

    /// Attempt to add or update edge `(a, b, weight)` preserving acyclicity.
    pub fn try_update_edge(*_, a: NodeIndex, b: NodeIndex, weight: i64): EdgeIndex? {
        if (existing := _.graph.find_edge(a, b)) {
            * = _.graph.set_edge_weight(existing, weight);
            return existing;
        }
        return _.try_add_edge(a, b, weight);
    }

    /// Remove an edge from the DAG (removing edges never violates acyclicity).
    pub fn remove_edge(*_, e: EdgeIndex): i64? {
        return _.graph.remove_edge(e);
    }

    /// Return the underlying `Graph<i64, i64>` (`Acyclic::into_inner`).
    pub fn into_inner(): Graph<i64, i64> {
        return _.graph;
    }

    /// Export as an `AdjView`.
    pub fn to_adj_view(): AdjView {
        return _.graph.to_adj_view();
    }
}

/// Migrated from `acyclic.rs: macro_rules! impl_graph_traits!`.
impl GraphBase for Acyclic {
    fn graph_base_is_valid(): bool {
        return true;
    }
}

impl GraphProp for Acyclic {
    fn is_directed(): bool {
        return true;
    }
}

impl NodeCount for Acyclic {
    fn node_count(): usize {
        return _.graph.node_count();
    }
}

impl EdgeCount for Acyclic {
    fn edge_count(): usize {
        return _.graph.edge_count();
    }
}
