// Source: crates.io/petgraph (https://github.com/petgraph/petgraph)
// Measure traits, cycle detection, connectivity, topological sort, and SCC algorithms
// (petgraph::algo::mod).
// Provides Measure, FloatMeasure, BoundedMeasure, UnitMeasure, PositiveMeasure,
// Cycle, NegativeCycle, DfsSpace, TarjanScc, is_cyclic_directed, is_cyclic_undirected,
// is_bipartite_undirected, has_path_connecting, connected_components, toposort,
// kosaraju_scc, tarjan_scc, and condensation.

import { Direction, NodeIndex, EdgeIndex, FixedBitSet } from "./core.cp";
import { AdjView } from "./visit_traits.cp";
import { Dfs, DfsPostOrder } from "./visit_traversal.cp";
import { UnionFind } from "./unionfind.cp";

const FEATURE_STD: bool = true;

/// Positive infinity sentinel for `f64` shortest-path measures.
pub const ALGO_INF_F64: f64 = 1.0e300;

/// Error indicating that a cycle was found when an acyclic graph was required (`algo::Cycle`).
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct Cycle {
    /// A node index participating in or reaching the detected cycle.
    pub node_id: usize = 0;

    /// Construct a new `Cycle` error for `node_id`.
    pub static fn new(node_id: usize): Cycle {
        return Cycle{ node_id: node_id };
    }

    /// Return the node id associated with the cycle.
    pub fn node(): usize {
        return _.node_id;
    }
}

/// Error indicating that a negative-weight cycle was detected (`algo::NegativeCycle`).
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct NegativeCycle {
    /// Optional witness node on or reachable from the negative cycle.
    pub witness: usize = 0;

    /// Construct a new `NegativeCycle` error.
    pub static fn new(witness: usize): NegativeCycle {
        return NegativeCycle{ witness: witness };
    }
}

/// A measure type for edge weights and path costs (`algo::Measure`).
pub trait Measure {
    /// Return the additive identity (`0`).
    fn measure_zero(): f64;
    /// Add two measures.
    fn measure_add(rhs: f64): f64;
}

/// A floating-point measure type (`algo::FloatMeasure`).
pub trait FloatMeasure {
    /// Return `0.0`.
    fn zero_float(): f64;
    /// Return `+infinity`.
    fn infinite_float(): f64;
    /// Return `true` if the value is NaN.
    fn is_nan_float(): bool;
}

/// A bounded measure type with finite minimum and maximum (`algo::BoundedMeasure`).
pub trait BoundedMeasure {
    /// Return the minimum representable value.
    fn min_measure(): f64;
    /// Return the maximum representable value.
    fn max_measure(): f64;
    /// Overflowing addition returning `true` if overflow occurred.
    fn overflowing_add_check(rhs: f64): bool;
}

/// A measure supporting a multiplicative unit `1` (`algo::UnitMeasure`).
pub trait UnitMeasure {
    /// Return the unit value (`1`).
    fn one_measure(): f64;
}

/// A strictly positive measure (`algo::PositiveMeasure`).
pub trait PositiveMeasure {
    /// Return the zero lower bound.
    fn positive_zero(): f64;
    /// Return the maximum upper bound.
    fn positive_max(): f64;
}

/// Concrete `f64` measure wrapper implementing all five `algo` measure traits.
@[Copy, Clone, Debug, PartialEq]
pub struct F64Measure {
    /// Underlying floating-point value.
    pub val: f64 = 0.0;

    /// Construct a new `F64Measure`.
    pub static fn new(v: f64): F64Measure {
        return F64Measure{ val: v };
    }
}

impl Measure for F64Measure {
    fn measure_zero(): f64 {
        return 0.0;
    }

    fn measure_add(rhs: f64): f64 {
        return _.val + rhs;
    }
}

impl FloatMeasure for F64Measure {
    fn zero_float(): f64 {
        return 0.0;
    }

    fn infinite_float(): f64 {
        return ALGO_INF_F64;
    }

    fn is_nan_float(): bool {
        return _.val != _.val;
    }
}

impl BoundedMeasure for F64Measure {
    fn min_measure(): f64 {
        return -ALGO_INF_F64;
    }

    fn max_measure(): f64 {
        return ALGO_INF_F64;
    }

    fn overflowing_add_check(rhs: f64): bool {
        return (_.val + rhs) >= ALGO_INF_F64;
    }
}

impl UnitMeasure for F64Measure {
    fn one_measure(): f64 {
        return 1.0;
    }
}

impl PositiveMeasure for F64Measure {
    fn positive_zero(): f64 {
        return 0.0;
    }

    fn positive_max(): f64 {
        return ALGO_INF_F64;
    }
}

/// Migrated from `algo/mod.rs: impl_bounded_measure_integer!`.
pub fn macro_bounded_measure_int_max(): i64 {
    return 0x7fffffffffffffff;
}

/// Migrated from `algo/mod.rs: impl_bounded_measure_float!`.
pub fn macro_bounded_measure_float_max(): f64 {
    return ALGO_INF_F64;
}

/// Migrated from `algo/mod.rs: impl_unit_measure!`.
pub fn macro_unit_measure_one(): f64 {
    return 1.0;
}

/// Migrated from `algo/mod.rs: impl_positive_measure!`.
pub fn macro_positive_measure_zero(): f64 {
    return 0.0;
}

/// Migrated from `algo/mod.rs: macro_rules! node!` (used inside `TarjanScc`).
pub fn macro_tarjan_node_index(x: usize): usize {
    return x;
}

/// Workspace for reusing DFS allocations across repeated `has_path_connecting` calls (`algo::DfsSpace`).
@[Clone, Debug]
pub struct DfsSpace {
    /// Reusable `Dfs` walker state.
    pub dfs: Dfs;

    /// Create a new `DfsSpace` sized for `g`.
    pub static fn new(g: AdjView): DfsSpace {
        return DfsSpace{ dfs: Dfs.empty(g) };
    }
}

/// Check if there exists a path starting at `from_node` and reaching `to_node`
/// (`petgraph::algo::has_path_connecting`).
pub fn has_path_connecting(g: AdjView, from_node: usize, to_node: usize): bool {
    if (from_node >= g.node_bound_val || to_node >= g.node_bound_val) {
        return false;
    }
    if (from_node == to_node) {
        return true;
    }
    let dfs = Dfs.new(g, from_node);
    while (true) {
        let nxt = dfs.next(g);
        if (n := nxt) {
            if (n == to_node) {
                return true;
            }
        } else {
            break;
        }
    }
    return false;
}

/// Check if there exists a path using a reusable `DfsSpace`.
pub fn has_path_connecting_with_space(
    g: AdjView,
    from_node: usize,
    to_node: usize,
    space: *DfsSpace
): bool {
    if (from_node >= g.node_bound_val || to_node >= g.node_bound_val) {
        return false;
    }
    if (from_node == to_node) {
        return true;
    }
    space.dfs.reset(g);
    space.dfs.move_to(from_node);
    while (true) {
        let nxt = space.dfs.next(g);
        if (n := nxt) {
            if (n == to_node) {
                return true;
            }
        } else {
            break;
        }
    }
    return false;
}

/// Perform a topological sort of a directed graph (`petgraph::algo::toposort`).
///
/// If the graph is acyclic, returns a slice of node indices in topological order
/// (every edge `(u, v)` has `u` appearing before `v`).
/// If the graph contains a cycle, returns `null`.
pub fn toposort(g: AdjView): ([]usize)? {
    let n = g.node_bound_val;
    let in_deg: []usize = [];
    let i: usize = 0;
    while (i < n) {
        in_deg.push(0 as usize);
        i += 1;
    }

    let active_count: usize = 0;
    let u: usize = 0;
    while (u < n) {
        if (u < g.active.len && g.active[u]) {
            active_count += 1;
            let nbrs = g.neighbors(u);
            let j: usize = 0;
            while (j < nbrs.len) {
                let v = nbrs[j];
                if (v < n) {
                    in_deg[v] += 1;
                }
                j += 1;
            }
        }
        u += 1;
    }

    let queue: []usize = [];
    let q_head: usize = 0;
    let k: usize = 0;
    while (k < n) {
        if (k < g.active.len && g.active[k] && in_deg[k] == 0) {
            queue.push(k);
        }
        k += 1;
    }

    let order: []usize = [];
    while (q_head < queue.len) {
        let cur = queue[q_head];
        q_head += 1;
        order.push(cur);
        let nbrs = g.neighbors(cur);
        let j: usize = 0;
        while (j < nbrs.len) {
            let v = nbrs[j];
            if (v < n && in_deg[v] > 0) {
                in_deg[v] -= 1;
                if (in_deg[v] == 0) {
                    queue.push(v);
                }
            }
            j += 1;
        }
    }

    if (order.len != active_count) {
        return null;
    }
    return order;
}

/// Check if a directed graph contains at least one cycle (`petgraph::algo::is_cyclic_directed`).
pub fn is_cyclic_directed(g: AdjView): bool {
    return toposort(g) == null;
}

/// Check if an undirected graph contains a cycle (`petgraph::algo::is_cyclic_undirected`).
///
/// Uses `UnionFind` to detect any edge connecting two already-connected vertices.
pub fn is_cyclic_undirected(g: AdjView): bool {
    let n = g.node_bound_val;
    let uf = UnionFind.new(n);
    let u: usize = 0;
    while (u < n) {
        if (u < g.active.len && g.active[u]) {
            let nbrs = g.neighbors(u);
            let j: usize = 0;
            while (j < nbrs.len) {
                let v = nbrs[j];
                if (u == v) {
                    return true;
                }
                // Process each undirected edge once using `u < v`.
                if (u < v) {
                    if (!uf.union_sets(u, v)) {
                        return true;
                    }
                }
                j += 1;
            }
        }
        u += 1;
    }
    return false;
}

/// Check if an undirected graph is bipartite starting from `start` (`petgraph::algo::is_bipartite_undirected`).
///
/// Uses 2-coloring via BFS; returns `true` iff no adjacent nodes share the same color.
pub fn is_bipartite_undirected(g: AdjView, start: usize): bool {
    let n = g.node_bound_val;
    if (start >= n) {
        return true;
    }
    // 0 = uncolored, 1 = color A, 2 = color B
    let color: []u8 = [];
    let i: usize = 0;
    while (i < n) {
        color.push(0 as u8);
        i += 1;
    }

    let queue: []usize = [];
    let q_head: usize = 0;
    color[start] = 1 as u8;
    queue.push(start);

    while (q_head < queue.len) {
        let u = queue[q_head];
        q_head += 1;
        let next_col: u8 = 2 as u8;
        if (color[u] == (2 as u8)) {
            next_col = 1 as u8;
        }
        let nbrs = g.neighbors(u);
        let j: usize = 0;
        while (j < nbrs.len) {
            let v = nbrs[j];
            if (v < n) {
                if (color[v] == (0 as u8)) {
                    color[v] = next_col;
                    queue.push(v);
                } else if (color[v] == color[u]) {
                    return false;
                }
            }
            j += 1;
        }
    }
    return true;
}

/// Return the number of connected components of the graph (`petgraph::algo::connected_components`).
///
/// For a directed graph, this is the number of *weakly* connected components.
pub fn connected_components(g: AdjView): usize {
    let n = g.node_bound_val;
    let uf = UnionFind.new(n);
    let u: usize = 0;
    while (u < n) {
        if (u < g.active.len && g.active[u]) {
            let nbrs = g.neighbors(u);
            let j: usize = 0;
            while (j < nbrs.len) {
                let v = nbrs[j];
                if (v < n) {
                    * = uf.union_sets(u, v);
                }
                j += 1;
            }
        }
        u += 1;
    }
    let roots = FixedBitSet.with_capacity(n);
    let count: usize = 0;
    let i: usize = 0;
    while (i < n) {
        if (i < g.active.len && g.active[i]) {
            let r = uf.find_mut(i);
            if (!roots.put(r)) {
                count += 1;
            }
        }
        i += 1;
    }
    return count;
}

/// Compute the strongly connected components using Kosaraju's algorithm
/// (`petgraph::algo::kosaraju_scc`).
///
/// Returns a vector of components, each containing the node indices belonging to that SCC,
/// in reverse topological order of the condensation DAG.
pub fn kosaraju_scc(g: AdjView): [][]usize {
    let n = g.node_bound_val;
    let dfs = DfsPostOrder.empty(g);
    let finish_order: []usize = [];

    // Pass 1: Post-order DFS on the original graph.
    let i: usize = 0;
    while (i < n) {
        if (i < g.active.len && g.active[i] && !dfs.finished.contains(i)) {
            dfs.move_to(i);
            while (true) {
                let nxt = dfs.next(g);
                if (nx := nxt) {
                    finish_order.push(nx);
                } else {
                    break;
                }
            }
        }
        i += 1;
    }

    // Pass 2: DFS on the reversed graph in reverse finish order.
    let rev = g.reversed();
    let visited = FixedBitSet.with_capacity(n);
    let sccs: [][]usize = [];

    let k = finish_order.len;
    while (k > 0) {
        k -= 1;
        let root = finish_order[k];
        if (!visited.contains(root)) {
            let comp: []usize = [];
            let stack: []usize = [];
            stack.push(root);
            while (stack.len > 0) {
                let popped = stack.pop();
                if (u := popped) {
                    if (!visited.put(u)) {
                        comp.push(u);
                        let nbrs = rev.neighbors(u);
                        let j: usize = 0;
                        while (j < nbrs.len) {
                            let v = nbrs[j];
                            if (!visited.contains(v)) {
                                stack.push(v);
                            }
                            j += 1;
                        }
                    }
                }
            }
            sccs.push(comp);
        }
    }
    return sccs;
}

/// Per-node state used by Tarjan's SCC algorithm (`algo::NodeData`).
@[Copy, Clone, Debug]
pub struct TarjanNodeData {
    /// Discovery index (`0` = unvisited).
    pub root_index: usize = 0;
    /// Low-link value.
    pub lowlink: usize = 0;
    /// Whether the node is currently on the Tarjan stack.
    pub on_stack: bool = false;
}

/// Stateful Tarjan strongly connected components solver (`petgraph::algo::TarjanScc`).
@[Clone, Debug]
pub struct TarjanScc {
    /// Monotonically increasing discovery counter (1-based).
    pub index: usize = 1;
    /// Per-node Tarjan metadata.
    pub nodes: []TarjanNodeData;
    /// Explicit DFS stack of currently open SCC candidates.
    pub stack: []usize;
    /// Accumulated strongly connected components.
    pub components: [][]usize;

    /// Create a new `TarjanScc` solver.
    pub static fn new(): TarjanScc {
        return TarjanScc{ index: 1, nodes: [], stack: [], components: [] };
    }

    /// Recursive Tarjan visit for vertex `v`.
    fn visit(*_, g: AdjView, v: usize) {
        let vi = macro_tarjan_node_index(v);
        _.nodes[vi].root_index = _.index;
        _.nodes[vi].lowlink = _.index;
        _.index += 1;
        _.stack.push(vi);
        _.nodes[vi].on_stack = true;

        let nbrs = g.neighbors(vi);
        let i: usize = 0;
        while (i < nbrs.len) {
            let w = nbrs[i];
            if (w < _.nodes.len) {
                if (_.nodes[w].root_index == 0) {
                    _.visit(g, w);
                    if (_.nodes[w].lowlink < _.nodes[vi].lowlink) {
                        _.nodes[vi].lowlink = _.nodes[w].lowlink;
                    }
                } else if (_.nodes[w].on_stack) {
                    if (_.nodes[w].root_index < _.nodes[vi].lowlink) {
                        _.nodes[vi].lowlink = _.nodes[w].root_index;
                    }
                }
            }
            i += 1;
        }

        if (_.nodes[vi].lowlink == _.nodes[vi].root_index) {
            let comp: []usize = [];
            while (_.stack.len > 0) {
                let popped = _.stack.pop();
                if (w := popped) {
                    _.nodes[w].on_stack = false;
                    comp.push(w);
                    if (w == vi) {
                        break;
                    }
                }
            }
            _.components.push(comp);
        }
    }

    /// Run Tarjan's algorithm over all active nodes of `g` and return the SCCs.
    pub fn run(*_, g: AdjView): [][]usize {
        let n = g.node_bound_val;
        _.index = 1;
        _.nodes = [];
        _.stack = [];
        _.components = [];
        let i: usize = 0;
        while (i < n) {
            _.nodes.push(TarjanNodeData{ root_index: 0, lowlink: 0, on_stack: false });
            i += 1;
        }
        let u: usize = 0;
        while (u < n) {
            if (u < g.active.len && g.active[u] && _.nodes[u].root_index == 0) {
                _.visit(g, u);
            }
            u += 1;
        }
        return _.components;
    }
}

/// Compute the strongly connected components using Tarjan's algorithm
/// (`petgraph::algo::tarjan_scc`).
pub fn tarjan_scc(g: AdjView): [][]usize {
    let solver = TarjanScc.new();
    return solver.run(g);
}

/// Result of `condensation`: the condensed DAG + per-component node lists.
@[Clone, Debug]
pub struct CondensationResult {
    /// Condensed graph whose nodes are the SCCs.
    pub dag: AdjView;
    /// `components[c]` lists the original node indices belonging to condensed node `c`.
    pub components: [][]usize;
    /// `node_to_component[u]` maps original node `u` to its SCC index `c`.
    pub node_to_component: []usize;
}

/// Condense every strongly connected component into a single node and build the
/// resulting condensation graph (`petgraph::algo::condensation`).
///
/// If `make_acyclic` is `true`, self-loops and parallel edges between components are omitted,
/// producing a strict DAG.
pub fn condensation(g: AdjView, make_acyclic: bool): CondensationResult {
    let sccs = kosaraju_scc(g);
    let n = g.node_bound_val;
    let node_to_comp: []usize = [];
    let i: usize = 0;
    while (i < n) {
        node_to_comp.push(0 as usize);
        i += 1;
    }
    let c: usize = 0;
    while (c < sccs.len) {
        let j: usize = 0;
        while (j < sccs[c].len) {
            let u = sccs[c][j];
            if (u < n) {
                node_to_comp[u] = c;
            }
            j += 1;
        }
        c += 1;
    }

    let dag = AdjView.new(sccs.len, true);
    let u: usize = 0;
    while (u < n) {
        if (u < g.active.len && g.active[u]) {
            let cu = node_to_comp[u];
            let nbrs = g.neighbors(u);
            let j: usize = 0;
            while (j < nbrs.len) {
                let v = nbrs[j];
                if (v < n) {
                    let cv = node_to_comp[v];
                    let skip = make_acyclic && (cu == cv || dag.contains_edge(cu, cv));
                    if (!skip) {
                        let w: f64 = 1.0;
                        if (j < g.weights[u].len) {
                            w = g.weights[u][j];
                        }
                        dag.add_edge(cu, cv, w);
                    }
                }
                j += 1;
            }
        }
        u += 1;
    }

    return CondensationResult{
        dag: dag,
        components: sccs,
        node_to_component: node_to_comp,
    };
}
