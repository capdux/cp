// Source: crates.io/petgraph (https://github.com/petgraph/petgraph)
// Graph visitor traits and event-driven depth-first search (petgraph::visit::mod & dfsvisit).
// Defines all 21 core graph traits, Time, DfsEvent, Control, ControlFlow, Walker,
// try_control! macro migration, and depth_first_search.

import { Direction, NodeIndex, EdgeIndex, FixedBitSet } from "./core.cp";

const FEATURE_STD: bool = true;

/// Base trait for graphs.
///
/// Defines the associated `NodeId` and `EdgeId` representation conceptually via `usize` indices.
pub trait GraphBase {
    /// Return a sentinel or default node count bound.
    fn graph_base_is_valid(): bool;
}

/// A copyable reference to a graph (`visit::GraphRef`).
pub trait GraphRef {
    /// Return `true` if this reference points to a valid graph.
    fn is_graph_ref(): bool;
}

/// Access to the neighbors of each node (`visit::IntoNeighbors`).
///
/// The neighbors are, depending on the graph's edge type:
/// - `Directed`: All targets of edges from `a`.
/// - `Undirected`: All other endpoints of edges connected to `a`.
pub trait IntoNeighbors {
    /// Return an array of neighbor node indices for node `a`.
    fn neighbors_of(a: usize): []usize;
}

/// Access to the neighbors of each node, through incoming or outgoing edges (`visit::IntoNeighborsDirected`).
///
/// Depending on the graph's edge type, the neighbors of a given directionality are:
/// - `Directed`, `Outgoing`: All targets of edges from `a`.
/// - `Directed`, `Incoming`: All sources of edges to `a`.
/// - `Undirected`: All other endpoints of edges connected to `a`.
pub trait IntoNeighborsDirected {
    /// Return an array of neighbors of `a` in direction `dir`.
    fn neighbors_directed_of(a: usize, dir: Direction): []usize;
}

/// Generic edge descriptor returned by `EdgeRef` and edge iterators.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct GenericEdgeRef<E> {
    /// Source node index.
    pub source_id: usize;
    /// Target node index.
    pub target_id: usize;
    /// Edge identifier.
    pub edge_id: usize;
    /// Edge weight.
    pub edge_weight: E;

    /// Construct a new `GenericEdgeRef`.
    pub static fn new(source_id: usize, target_id: usize, edge_id: usize, edge_weight: E): GenericEdgeRef<E> {
        return GenericEdgeRef<E>{
            source_id: source_id,
            target_id: target_id,
            edge_id: edge_id,
            edge_weight: edge_weight,
        };
    }

    /// Return the source node index.
    pub fn source(): usize {
        return _.source_id;
    }

    /// Return the target node index.
    pub fn target(): usize {
        return _.target_id;
    }

    /// Return the edge identifier.
    pub fn id(): usize {
        return _.edge_id;
    }

    /// Return the edge weight.
    pub fn weight(): E {
        return _.edge_weight;
    }
}

/// Generic node descriptor returned by `NodeRef` and node reference iterators.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct GenericNodeRef<N> {
    /// Node identifier.
    pub node_id: usize;
    /// Node weight.
    pub node_weight: N;

    /// Construct a new `GenericNodeRef`.
    pub static fn new(node_id: usize, node_weight: N): GenericNodeRef<N> {
        return GenericNodeRef<N>{ node_id: node_id, node_weight: node_weight };
    }

    /// Return the node identifier.
    pub fn id(): usize {
        return _.node_id;
    }

    /// Return the node weight.
    pub fn weight(): N {
        return _.node_weight;
    }
}

/// Access to the edges of each node (`visit::IntoEdges`).
///
/// The edges are, depending on the graph's edge type:
/// - `Directed`: All edges from `a`.
/// - `Undirected`: All edges connected to `a`, with `a` being the source of each edge.
pub trait IntoEdges {
    /// Return the edge indices incident to node `a`.
    fn edges_of(a: usize): []usize;
}

/// Access to all edges of each node, in the specified direction (`visit::IntoEdgesDirected`).
pub trait IntoEdgesDirected {
    /// Return the edge indices incident to node `a` in direction `dir`.
    fn edges_directed_of(a: usize, dir: Direction): []usize;
}

/// Access to the sequence of the graph's `NodeId`s (`visit::IntoNodeIdentifiers`).
pub trait IntoNodeIdentifiers {
    /// Return all active node identifiers in the graph.
    fn node_identifiers(): []usize;
}

/// Define associated data for nodes and edges (`visit::Data`).
pub trait Data {
    /// Return `true` if the graph carries node and edge weights.
    fn has_weight_data(): bool;
}

/// An edge reference (`visit::EdgeRef`).
pub trait EdgeRef {
    /// The source node of the edge.
    fn source(): usize;
    /// The target node of the edge.
    fn target(): usize;
    /// The identifier of the edge.
    fn id(): usize;
}

/// A node reference (`visit::NodeRef`).
pub trait NodeRef {
    /// The identifier of the node.
    fn id(): usize;
}

/// Access to the sequence of the graph's nodes (`visit::IntoNodeReferences`).
pub trait IntoNodeReferences {
    /// Return the number of node references available.
    fn node_reference_count(): usize;
}

/// Access to the sequence of the graph's edges (`visit::IntoEdgeReferences`).
pub trait IntoEdgeReferences {
    /// Return the number of edge references available.
    fn edge_reference_count(): usize;
}

/// Graph properties (`visit::GraphProp`).
pub trait GraphProp {
    /// Return `true` if the graph is directed, `false` if undirected.
    fn is_directed(): bool;
}

/// The graph's `NodeId`s map to indices, in a range `0..self.node_bound()` (`visit::NodeIndexable`).
pub trait NodeIndexable {
    /// Return an upper bound of the node indices in the graph (maximum index + 1).
    fn node_bound(): usize;
    /// Convert `a` to an integer index.
    fn to_index(a: usize): usize;
    /// Convert `i` to a node index.
    fn from_index(i: usize): usize;
}

/// The graph's `EdgeId`s map to indices, in a range `0..self.edge_bound()` (`visit::EdgeIndexable`).
pub trait EdgeIndexable {
    /// Return an upper bound of the edge indices in the graph (maximum index + 1).
    fn edge_bound(): usize;
    /// Convert `a` to an integer index.
    fn edge_to_index(a: usize): usize;
    /// Convert `i` to an edge index.
    fn edge_from_index(i: usize): usize;
}

/// A graph with a known node count (`visit::NodeCount`).
pub trait NodeCount {
    /// Return the number of nodes in the graph.
    fn node_count(): usize;
}

/// A graph with a known edge count (`visit::EdgeCount`).
pub trait EdgeCount {
    /// Return the number of edges in the graph.
    fn edge_count(): usize;
}

/// The graph's `NodeId`s map to indices `0..self.node_count()` compactly (`visit::NodeCompactIndexable`).
pub trait NodeCompactIndexable {
    /// Return `true` if node indices are compact `0..node_count()`.
    fn is_compact_indexable(): bool;
}

/// A mapping for storing the visited status for `NodeId` `N` (`visit::VisitMap`).
pub trait VisitMap {
    /// Mark `a` as visited.
    ///
    /// Return `true` if this is the first visit, `false` otherwise.
    fn visit(*_, a: usize): bool;
    /// Return whether `a` has been visited before.
    fn is_visited(a: usize): bool;
}

/// A graph that can create a map that tracks the visited status of its nodes (`visit::Visitable`).
pub trait Visitable {
    /// Create a new visitor map sized for this graph.
    fn visit_map(): FixedBitSet;
    /// Reset the visitor map (and resize to new size of graph if needed).
    fn reset_map(*_, map: *FixedBitSet);
}

/// A graph that can construct an adjacency matrix for O(1) edge lookup (`visit::GetAdjacencyMatrix`).
pub trait GetAdjacencyMatrix {
    /// Create the adjacency matrix for this graph.
    fn adjacency_matrix(): FixedBitSet;
    /// Return `true` if there is an edge from `a` to `b` in `matrix`.
    fn is_adjacent(matrix: FixedBitSet, a: usize, b: usize): bool;
}

/// `FixedBitSet` implementation of `VisitMap`.
impl VisitMap for FixedBitSet {
    fn visit(*_, a: usize): bool {
        let already = _.put(a);
        return !already;
    }

    fn is_visited(a: usize): bool {
        return _.contains(a);
    }
}

/// A walker is a process that steps through a graph, yielding items (`visit::Walker`).
pub trait Walker {
    /// Advance the walker and return the next node index, or `null` if finished.
    fn next_node(*_): usize?;
}

/// Strictly monotonically increasing event time for a depth first search (`visit::Time`).
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct Time {
    /// Logical timestamp value.
    pub value: usize = 0;

    /// Construct a new `Time`.
    pub static fn new(v: usize): Time {
        return Time{ value: v };
    }

    /// Increment and return the previous timestamp.
    pub fn post_inc(*_): Time {
        let prev = _.value;
        _.value += 1;
        return Time{ value: prev };
    }
}

/// Event kind discriminant for `DfsEvent`.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub enum DfsEventKind {
    /// First time a node is discovered.
    Discover = 0,
    /// An edge of the tree formed by the traversal.
    TreeEdge = 1,
    /// An edge to an already visited node that is still on the DFS stack.
    BackEdge = 2,
    /// A cross or forward edge to an already finished node.
    CrossForwardEdge = 3,
    /// All edges from a node have been reported.
    Finish = 4,
}

/// A depth first search (DFS) visitor event (`visit::DfsEvent`).
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct DfsEvent {
    /// Discriminant describing which DFS event occurred.
    pub kind: DfsEventKind;
    /// Primary node (for `Discover`/`Finish`) or source node (for edge events).
    pub node_a: usize = 0;
    /// Target node (for `TreeEdge`, `BackEdge`, `CrossForwardEdge`).
    pub node_b: usize = 0;
    /// Event timestamp (for `Discover` and `Finish`).
    pub time: Time = Time{ value: 0 };

    /// Construct a `DfsEvent::Discover(n, t)` event.
    pub static fn discover(n: usize, t: Time): DfsEvent {
        return DfsEvent{ kind: .Discover, node_a: n, node_b: 0, time: t };
    }

    /// Construct a `DfsEvent::TreeEdge(u, v)` event.
    pub static fn tree_edge(u: usize, v: usize): DfsEvent {
        return DfsEvent{ kind: .TreeEdge, node_a: u, node_b: v, time: Time.new(0) };
    }

    /// Construct a `DfsEvent::BackEdge(u, v)` event.
    pub static fn back_edge(u: usize, v: usize): DfsEvent {
        return DfsEvent{ kind: .BackEdge, node_a: u, node_b: v, time: Time.new(0) };
    }

    /// Construct a `DfsEvent::CrossForwardEdge(u, v)` event.
    pub static fn cross_forward_edge(u: usize, v: usize): DfsEvent {
        return DfsEvent{ kind: .CrossForwardEdge, node_a: u, node_b: v, time: Time.new(0) };
    }

    /// Construct a `DfsEvent::Finish(n, t)` event.
    pub static fn finish(n: usize, t: Time): DfsEvent {
        return DfsEvent{ kind: .Finish, node_a: n, node_b: 0, time: t };
    }
}

/// Control flow tag for `Control<B>` (`visit::Control`).
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub enum ControlTag {
    /// Continue the traversal as normal.
    Continue = 0,
    /// Prune: do not traverse children of the current node.
    Prune = 1,
    /// Break: stop the traversal immediately and return a value.
    Break = 2,
}

/// Return value from a visitor callback to control DFS execution (`visit::Control`).
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct Control<B> {
    /// Whether to continue, prune, or break.
    pub tag: ControlTag;
    /// Optional break payload when `tag == .Break`.
    pub break_val: B?;

    /// Continue the traversal as normal.
    pub static fn continuing(): Control<B> {
        return Control<B>{ tag: .Continue, break_val: null };
    }

    /// Prune: stop traversing the current branch.
    pub static fn prune(): Control<B> {
        return Control<B>{ tag: .Prune, break_val: null };
    }

    /// Break: stop the entire traversal with `value`.
    pub static fn breaking(value: B): Control<B> {
        return Control<B>{ tag: .Break, break_val: value };
    }

    /// Get the value in `Control::Break(x)`, if present.
    pub fn break_value(): B? {
        return _.break_val;
    }

    /// Return `true` if control flow should continue.
    pub fn should_continue(): bool {
        return _.tag == .Continue;
    }

    /// Return `true` if control flow should prune.
    pub fn should_prune(): bool {
        return _.tag == .Prune;
    }

    /// Return `true` if control flow should break.
    pub fn should_break(): bool {
        return _.tag == .Break;
    }
}

/// Control flow trait for `depth_first_search` (`visit::ControlFlow`).
pub trait ControlFlow {
    /// Return `true` if the traversal should break immediately.
    fn should_break(): bool;
    /// Return `true` if the traversal should prune the current branch.
    fn should_prune(): bool;
}

/// Concrete `ControlFlow` status for integer break values.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct DfsControl {
    /// Control tag.
    pub tag: ControlTag = ControlTag.Continue;
    /// Optional break code / node id.
    pub value: usize = 0;

    /// Continue traversal.
    pub static fn continuing(): DfsControl {
        return DfsControl{ tag: .Continue, value: 0 };
    }

    /// Prune current branch.
    pub static fn prune(): DfsControl {
        return DfsControl{ tag: .Prune, value: 0 };
    }

    /// Break traversal with `val`.
    pub static fn breaking(val: usize): DfsControl {
        return DfsControl{ tag: .Break, value: val };
    }
}

impl ControlFlow for DfsControl {
    fn should_break(): bool {
        return _.tag == .Break;
    }

    fn should_prune(): bool {
        return _.tag == .Prune;
    }
}

/// Migrated from `visit/dfsvisit.rs: macro_rules! try_control!`.
/// Evaluates a `DfsControl` action and returns `true` if the caller should break.
pub fn macro_try_control_should_break(ctrl: DfsControl): bool {
    return ctrl.tag == .Break;
}

/// Migrated from `visit/dfsvisit.rs: macro_rules! try_control!` (prune check).
pub fn macro_try_control_should_prune(ctrl: DfsControl): bool {
    return ctrl.tag == .Prune;
}

/// Recorded result of an event-driven `depth_first_search`.
@[Clone, Debug]
pub struct DfsVisitResult {
    /// All DFS events emitted in traversal order.
    pub events: []DfsEvent;
    /// Whether traversal terminated early due to a cycle or break condition.
    pub broke_early: bool = false;
    /// Optional break node id when `broke_early == true`.
    pub break_node: usize? = null;

    /// Create an empty `DfsVisitResult`.
    pub static fn new(): DfsVisitResult {
        return DfsVisitResult{ events: [], broke_early: false, break_node: null };
    }
}

/// Adjacency list view used by generic visit and algorithm functions.
///
/// Any graph type (`Graph`, `StableGraph`, `GraphMap`, `Csr`, `MatrixGraph`, `List`)
/// can export a lightweight `AdjView` for zero-friction interop with all `visit` & `algo` routines.
@[Clone, Debug]
pub struct AdjView {
    /// Number of node slots (`node_bound`).
    pub node_bound_val: usize = 0;
    /// Whether the graph is directed.
    pub directed: bool = true;
    /// Active node flags (for graphs with holes like `StableGraph`).
    pub active: []bool;
    /// Outgoing adjacency list per node: `adj[u]` holds neighbor node indices.
    pub adj: [][]usize;
    /// Optional edge weights parallel to `adj[u]`.
    pub weights: [][]f64;

    /// Construct an empty `AdjView` with `n` active nodes.
    pub static fn new(n: usize, directed: bool): AdjView {
        let act: []bool = [];
        let a: [][]usize = [];
        let w: [][]f64 = [];
        let i: usize = 0;
        while (i < n) {
            act.push(true);
            a.push([]);
            w.push([]);
            i += 1;
        }
        return AdjView{
            node_bound_val: n,
            directed: directed,
            active: act,
            adj: a,
            weights: w,
        };
    }

    /// Add a directed (or undirected if `!_.directed`) edge with weight `w`.
    pub fn add_edge(*_, u: usize, v: usize, w: f64) {
        if (u >= _.node_bound_val || v >= _.node_bound_val) {
            return;
        }
        _.adj[u].push(v);
        _.weights[u].push(w);
        if (!_.directed && u != v) {
            _.adj[v].push(u);
            _.weights[v].push(w);
        }
    }

    /// Return the number of active nodes.
    pub fn node_count(): usize {
        let c: usize = 0;
        let i: usize = 0;
        while (i < _.active.len) {
            if (_.active[i]) {
                c += 1;
            }
            i += 1;
        }
        return c;
    }

    /// Return the total number of directed edges (or undirected edge count).
    pub fn edge_count(): usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < _.adj.len) {
            total += _.adj[i].len;
            i += 1;
        }
        if (!_.directed) {
            return total / 2;
        }
        return total;
    }

    /// Return neighbors of node `u`.
    pub fn neighbors(u: usize): []usize {
        if (u >= _.adj.len) {
            return [];
        }
        return _.adj[u];
    }

    /// Return incoming neighbors of node `u` (scans all active nodes for directed graphs).
    pub fn incoming_neighbors(u: usize): []usize {
        if (!_.directed) {
            return _.neighbors(u);
        }
        let out: []usize = [];
        let i: usize = 0;
        while (i < _.adj.len) {
            if (i < _.active.len && _.active[i]) {
                let j: usize = 0;
                while (j < _.adj[i].len) {
                    if (_.adj[i][j] == u) {
                        out.push(i);
                    }
                    j += 1;
                }
            }
            i += 1;
        }
        return out;
    }

    /// Return neighbors of `u` in direction `dir`.
    pub fn neighbors_directed(u: usize, dir: Direction): []usize {
        if (dir == .Outgoing || !_.directed) {
            return _.neighbors(u);
        }
        return _.incoming_neighbors(u);
    }

    /// Return `true` if there is an edge from `u` to `v`.
    pub fn contains_edge(u: usize, v: usize): bool {
        if (u >= _.adj.len) {
            return false;
        }
        let j: usize = 0;
        while (j < _.adj[u].len) {
            if (_.adj[u][j] == v) {
                return true;
            }
            j += 1;
        }
        return false;
    }

    /// Return all active node indices.
    pub fn active_nodes(): []usize {
        let out: []usize = [];
        let i: usize = 0;
        while (i < _.active.len) {
            if (_.active[i]) {
                out.push(i);
            }
            i += 1;
        }
        return out;
    }

    /// Build a reversed copy of this `AdjView`.
    pub fn reversed(): AdjView {
        let rev = AdjView.new(_.node_bound_val, _.directed);
        let i: usize = 0;
        while (i < _.node_bound_val) {
            if (i < _.active.len) {
                rev.active[i] = _.active[i];
            }
            i += 1;
        }
        let u: usize = 0;
        while (u < _.adj.len) {
            let j: usize = 0;
            while (j < _.adj[u].len) {
                let v = _.adj[u][j];
                let w = _.weights[u][j];
                rev.adj[v].push(u);
                rev.weights[v].push(w);
                j += 1;
            }
            u += 1;
        }
        return rev;
    }
}

impl GraphBase for AdjView {
    fn graph_base_is_valid(): bool {
        return true;
    }
}

impl GraphRef for AdjView {
    fn is_graph_ref(): bool {
        return true;
    }
}

impl GraphProp for AdjView {
    fn is_directed(): bool {
        return _.directed;
    }
}

impl NodeCount for AdjView {
    fn node_count(): usize {
        let c: usize = 0;
        let i: usize = 0;
        while (i < _.active.len) {
            if (_.active[i]) {
                c += 1;
            }
            i += 1;
        }
        return c;
    }
}

impl EdgeCount for AdjView {
    fn edge_count(): usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < _.adj.len) {
            total += _.adj[i].len;
            i += 1;
        }
        if (!_.directed) {
            return total / 2;
        }
        return total;
    }
}

impl NodeIndexable for AdjView {
    fn node_bound(): usize {
        return _.node_bound_val;
    }

    fn to_index(a: usize): usize {
        return a;
    }

    fn from_index(i: usize): usize {
        return i;
    }
}

impl IntoNeighbors for AdjView {
    fn neighbors_of(a: usize): []usize {
        return _.neighbors(a);
    }
}

impl IntoNeighborsDirected for AdjView {
    fn neighbors_directed_of(a: usize, dir: Direction): []usize {
        return _.neighbors_directed(a, dir);
    }
}

impl IntoNodeIdentifiers for AdjView {
    fn node_identifiers(): []usize {
        return _.active_nodes();
    }
}

impl Visitable for AdjView {
    fn visit_map(): FixedBitSet {
        return FixedBitSet.with_capacity(_.node_bound_val);
    }

    fn reset_map(*_, map: *FixedBitSet) {
        map.clear();
        map.grow(_.node_bound_val);
    }
}

/// Internal recursive helper for `depth_first_search` (`visit::dfsvisit::dfs_visitor`).
fn dfs_visitor_inner(
    graph: AdjView,
    u: usize,
    time: *Time,
    discovered: *FixedBitSet,
    finished: *FixedBitSet,
    break_on_back_edge: bool,
    result: *DfsVisitResult
): DfsControl {
    if (!discovered.visit(u)) {
        return DfsControl.continuing();
    }
    let t_disc = time.post_inc();
    result.events.push(DfsEvent.discover(u, t_disc));

    let nbrs = graph.neighbors(u);
    let i: usize = 0;
    while (i < nbrs.len) {
        let v = nbrs[i];
        if (!discovered.is_visited(v)) {
            result.events.push(DfsEvent.tree_edge(u, v));
            let sub = dfs_visitor_inner(graph, v, time, discovered, finished, break_on_back_edge, result);
            if (macro_try_control_should_break(sub)) {
                return sub;
            }
        } else if (!finished.is_visited(v)) {
            result.events.push(DfsEvent.back_edge(u, v));
            if (break_on_back_edge) {
                result.broke_early = true;
                result.break_node = v;
                return DfsControl.breaking(v);
            }
        } else {
            result.events.push(DfsEvent.cross_forward_edge(u, v));
        }
        i += 1;
    }

    * = finished.visit(u);
    let t_fin = time.post_inc();
    result.events.push(DfsEvent.finish(u, t_fin));
    return DfsControl.continuing();
}

/// A recursive depth first search (`visit::depth_first_search`).
///
/// Starting points are the nodes in `starts`. Emits `Discover`, `TreeEdge`,
/// `BackEdge`, `CrossForwardEdge`, and `Finish` events into `DfsVisitResult`.
/// If `break_on_back_edge` is `true`, stops immediately upon encountering a back edge.
pub fn depth_first_search(graph: AdjView, starts: []usize, break_on_back_edge: bool): DfsVisitResult {
    let time = Time.new(0);
    let discovered = FixedBitSet.with_capacity(graph.node_bound_val);
    let finished = FixedBitSet.with_capacity(graph.node_bound_val);
    let result = DfsVisitResult.new();

    let i: usize = 0;
    while (i < starts.len) {
        let s = starts[i];
        if (s < graph.node_bound_val && !discovered.is_visited(s)) {
            let ctrl = dfs_visitor_inner(graph, s, &time, &discovered, &finished, break_on_back_edge, &result);
            if (macro_try_control_should_break(ctrl)) {
                return result;
            }
        }
        i += 1;
    }
    return result;
}
