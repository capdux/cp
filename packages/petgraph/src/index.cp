// Source: crates.io/petgraph (https://github.com/petgraph/petgraph)
// Unified public exports for @cap/petgraph (1:1 port of Rust petgraph 0.7.1).
// Re-exports all 21 submodules (core, visit, data, graph, graph_iters, stable_graph,
// graphmap, csr, matrix_graph, adj, acyclic, unionfind, algo_*, dot, graph6, operator)
// plus tiny legacy DiGraph compatibility wrappers.

export * from "./core.cp";
export * from "./visit_traits.cp";
export * from "./visit_traversal.cp";
export * from "./data.cp";
export * from "./graph.cp";
export * from "./graph_ops.cp";
export * from "./graph_iters.cp";
export * from "./stable_graph.cp";
export * from "./stable_graph_iters.cp";
export * from "./graphmap.cp";
export * from "./csr.cp";
export * from "./matrix_graph.cp";
export * from "./matrix_csr_traits.cp";
export * from "./adj.cp";
export * from "./acyclic.cp";
export * from "./unionfind.cp";
export * from "./algo_measures.cp";
export * from "./algo_shortest_paths.cp";
export * from "./algo_flow_matching.cp";
export * from "./algo_structure.cp";
export * from "./algo_isomorphism.cp";
export * from "./algo_advanced.cp";
export * from "./algo_centrality_paths.cp";
export * from "./dot.cp";
export * from "./graph6.cp";
export * from "./operator.cp";

import { NodeIndex, EdgeIndex, Direction } from "./core.cp";
import { Graph } from "./graph.cp";
import { Bfs, Dfs } from "./visit_traversal.cp";
import { toposort, has_path_connecting } from "./algo_measures.cp";
import { dijkstra as algoDijkstra } from "./algo_shortest_paths.cp";

/// Legacy fixed-pool node limit constant retained for backwards compatibility.
pub const PG_MAX_NODES: usize = 64;
/// Legacy fixed-pool edge limit constant retained for backwards compatibility.
pub const PG_MAX_EDGES: usize = 256;
/// Legacy infinity sentinel retained for backwards compatibility.
pub const PG_INF: u64 = 0x3fffffffffffffff;

/// Legacy saturating addition helper retained for backwards compatibility.
pub fn pgcSatAdd(a: u64, b: u64): u64 {
    if (a >= PG_INF || b >= PG_INF || b >= PG_INF - a) {
        return PG_INF;
    }
    return a + b;
}

/// Directed weighted graph (`petgraph::graph::DiGraph`) with thin legacy convenience wrappers
/// (`nodeCount`, `edgeCount`, `addNode`, `addEdge`, `addUndirectedEdge`, `hasEdge`,
/// `outDegree`, `inDegree`, `bfs`, `dfs`, `topoSort`, `isCyclic`, `dijkstra`, `hasPath`).
@[Clone, Debug]
pub struct DiGraph {
    /// Underlying official `Graph<i64, u64>` instance.
    pub inner: Graph<i64, u64>;

    /// Create a new empty `DiGraph`.
    pub static fn new(): DiGraph {
        return DiGraph{ inner: Graph<i64, u64>.new() };
    }

    /// Return the number of nodes in the graph.
    pub fn nodeCount(): usize {
        return _.inner.node_count();
    }

    /// Return the number of edges in the graph.
    pub fn edgeCount(): usize {
        return _.inner.edge_count();
    }

    /// Add a new node and return its index.
    pub fn addNode(*_): usize? {
        return _.inner.add_node(0).index();
    }

    /// Add a directed weighted edge `(from_node -> to_node, weight)`.
    pub fn addEdge(*_, from_node: usize, to_node: usize, weight: u64): bool {
        if (from_node >= _.inner.node_count() || to_node >= _.inner.node_count()) {
            return false;
        }
        * = _.inner.add_edge(NodeIndex.new(from_node), NodeIndex.new(to_node), weight);
        return true;
    }

    /// Add a symmetric undirected weighted edge pair between `a` and `b`.
    pub fn addUndirectedEdge(*_, a: usize, b: usize, weight: u64): bool {
        let ok1 = _.addEdge(a, b, weight);
        let ok2 = _.addEdge(b, a, weight);
        return ok1 && ok2;
    }

    /// Return `true` if a directed edge `(u -> v)` exists.
    pub fn hasEdge(u: usize, v: usize): bool {
        return _.inner.contains_edge(NodeIndex.new(u), NodeIndex.new(v));
    }

    /// Return the out-degree of node `u`.
    pub fn outDegree(u: usize): usize {
        return _.inner.neighbors_directed(NodeIndex.new(u), Direction.Outgoing).len;
    }

    /// Return the in-degree of node `u`.
    pub fn inDegree(u: usize): usize {
        return _.inner.neighbors_directed(NodeIndex.new(u), Direction.Incoming).len;
    }

    /// Breadth-first traversal starting from `start`, writing visited nodes to `order_out`.
    pub fn bfs(start: usize, order_out: []usize): usize {
        if (start >= _.inner.node_count()) {
            return 0;
        }
        let view = _.inner.to_adj_view();
        let walker = Bfs.new(view, start);
        let visited = walker.collect_all(view);
        let i: usize = 0;
        while (i < visited.len && i < order_out.len) {
            order_out[i] = visited[i];
            i += 1;
        }
        return visited.len;
    }

    /// Depth-first traversal starting from `start`, writing visited nodes to `order_out`.
    pub fn dfs(start: usize, order_out: []usize): usize {
        if (start >= _.inner.node_count()) {
            return 0;
        }
        let view = _.inner.to_adj_view();
        let walker = Dfs.new(view, start);
        let visited = walker.collect_all(view);
        let i: usize = 0;
        while (i < visited.len && i < order_out.len) {
            order_out[i] = visited[i];
            i += 1;
        }
        return visited.len;
    }

    /// Topological sort writing node order to `order_out`, or `null` if cyclic.
    pub fn topoSort(order_out: []usize): usize? {
        let view = _.inner.to_adj_view();
        let res = toposort(view);
        if (order := res) {
            let i: usize = 0;
            while (i < order.len && i < order_out.len) {
                order_out[i] = order[i];
                i += 1;
            }
            return order.len;
        }
        return null;
    }

    /// Return `true` if the directed graph contains a cycle.
    pub fn isCyclic(): bool {
        let view = _.inner.to_adj_view();
        return toposort(view) == null;
    }

    /// Run Dijkstra shortest paths from `start`, writing distances into `dist_out`.
    pub fn dijkstra(start: usize, dist_out: []u64): bool {
        let n = _.inner.node_count();
        if (start >= n || dist_out.len < n) {
            return false;
        }
        let wf: []f64 = [];
        let e: usize = 0;
        while (e < _.inner.edges.len) {
            let w_u64: u64 = _.inner.edges[e].weight;
            let w_f64: f64 = @floatFromInt(w_u64);
            wf.push(w_f64);
            e += 1;
        }
        let view = _.inner.to_weighted_adj_view(wf);
        let dists = algoDijkstra(view, start, null);
        let i: usize = 0;
        while (i < n && i < dists.len) {
            if (dists[i] >= 1.0e18) {
                dist_out[i] = PG_INF;
            } else {
                const d_u64: u64 = @intFromFloat(dists[i]);
                dist_out[i] = d_u64;
            }
            i += 1;
        }
        return true;
    }

    /// Return `true` if there is a directed path from `src` to `dst`.
    pub fn hasPath(src: usize, dst: usize): bool {
        let view = _.inner.to_adj_view();
        return has_path_connecting(view, src, dst);
    }
}
