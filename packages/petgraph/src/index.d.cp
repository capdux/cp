// Type definitions for CP

import { NodeIndex, EdgeIndex, Direction } from "./core.cp";
import { Graph } from "./graph.cp";
import { Bfs, Dfs } from "./visit_traversal.cp";
import { toposort, has_path_connecting } from "./algo_measures.cp";
import { dijkstra as algoDijkstra } from "./algo_shortest_paths.cp";
export fn pgcSatAdd(a: u64, b: u64): u64;
export class DiGraph {
    inner: Graph<i64, u64>,
    fn new(): DiGraph;
    fn nodeCount(): usize;
    fn edgeCount(): usize;
    fn addNode(_: auto): usize?;
    fn addEdge(_: auto, from_node: usize, to_node: usize, weight: u64): bool;
    fn addUndirectedEdge(_: auto, a: usize, b: usize, weight: u64): bool;
    fn hasEdge(u: usize, v: usize): bool;
    fn outDegree(u: usize): usize;
    fn inDegree(u: usize): usize;
    fn bfs(start: usize, order_out: []usize): usize;
    fn dfs(start: usize, order_out: []usize): usize;
    fn topoSort(order_out: []usize): usize?;
    fn isCyclic(): bool;
    fn dijkstra(start: usize, dist_out: []u64): bool;
    fn hasPath(src: usize, dst: usize): bool;
}

