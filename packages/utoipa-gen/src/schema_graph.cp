// packages/utoipa-gen/src/schema_graph.cp — Component schema dependency graph, cycle detector, and topological sort
// Supports ToSchema::schemas() transitive collection and recursive schema detection

import { CpVec } from "cap:col";
import { TextBuf, strEq } from "./text_buf.cp";

/// Directed dependency edge `from_idx -> to_idx` in a `SchemaGraph`.
pub struct SchemaEdge {
    pub from_idx: usize;
    pub to_idx: usize;
    pub via_field: string;
    pub is_optional: bool;
}

/// Node in a `SchemaGraph` representing a named component schema.
pub struct SchemaGraphNode {
    pub name: string;
    pub is_enum: bool;
    pub in_degree: usize;
    pub out_degree: usize;
}

/// Directed graph of component schema `$ref` dependencies supporting transitive closure,
/// cycle detection, and Kahn's topological sort.
pub struct SchemaGraph {
    pub nodes: CpVec<SchemaGraphNode>;
    pub edges: CpVec<SchemaEdge>;

    pub static fn new(): SchemaGraph {
        return SchemaGraph {
            nodes: CpVec<SchemaGraphNode>.new(),
            edges: CpVec<SchemaEdge>.new(),
        };
    }

    pub fn deinit(*_) {
        _.nodes.deinit();
        _.edges.deinit();
    }

    pub fn findNode(name: string): usize? {
        let i: usize = 0;
        while (i < _.nodes.len) {
            if (strEq(_.nodes.data[i].name, name)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    pub fn addNode(*_, name: string, is_enum: bool): usize {
        if (existing := _.findNode(name)) {
            return existing;
        }
        let idx = _.nodes.len;
        _.nodes.push(SchemaGraphNode {
            name: name,
            is_enum: is_enum,
            in_degree: 0,
            out_degree: 0,
        });
        return idx;
    }

    pub fn addDependency(*_, from_name: string, to_name: string, via_field: string, is_optional: bool) {
        let f_idx = _.addNode(from_name, false);
        let t_idx = _.addNode(to_name, false);
        _.edges.push(SchemaEdge {
            from_idx: f_idx,
            to_idx: t_idx,
            via_field: via_field,
            is_optional: is_optional,
        });
        _.nodes.data[f_idx].out_degree += 1;
        _.nodes.data[t_idx].in_degree += 1;
    }

    /// Collects all schemas transitively reachable from `root_name` (BFS).
    pub fn collectTransitiveDeps(root_name: string): CpVec<string> {
        let result = CpVec<string>.new();
        let root_opt = _.findNode(root_name);
        if (root_idx := root_opt) {
            let visited = CpVec<bool>.new();
            defer visited.deinit();
            let i: usize = 0;
            while (i < _.nodes.len) { visited.push(false); i += 1; }

            let queue = CpVec<usize>.new();
            defer queue.deinit();
            visited.data[root_idx] = true;
            queue.push(root_idx);
            let head: usize = 0;
            while (head < queue.len) {
                let cur = queue.data[head];
                head += 1;
                result.push(_.nodes.data[cur].name);
                let ei: usize = 0;
                while (ei < _.edges.len) {
                    if (_.edges.data[ei].from_idx == cur) {
                        let nxt = _.edges.data[ei].to_idx;
                        if (!visited.data[nxt]) {
                            visited.data[nxt] = true;
                            queue.push(nxt);
                        }
                    }
                    ei += 1;
                }
            }
        }
        return result;
    }

    /// Detects whether any cycle exists in the schema dependency graph (using Kahn's algorithm).
    pub fn hasCycle(): bool {
        let n = _.nodes.len;
        if (n == 0) { return false; }
        let indeg = CpVec<usize>.new();
        defer indeg.deinit();
        let i: usize = 0;
        while (i < n) { indeg.push(_.nodes.data[i].in_degree); i += 1; }

        let queue = CpVec<usize>.new();
        defer queue.deinit();
        i = 0;
        while (i < n) {
            if (indeg.data[i] == 0) { queue.push(i); }
            i += 1;
        }

        let visited_count: usize = 0;
        let head: usize = 0;
        while (head < queue.len) {
            let u = queue.data[head];
            head += 1;
            visited_count += 1;
            let ei: usize = 0;
            while (ei < _.edges.len) {
                if (_.edges.data[ei].from_idx == u) {
                    let v = _.edges.data[ei].to_idx;
                    if (indeg.data[v] > 0) {
                        indeg.data[v] -= 1;
                        if (indeg.data[v] == 0) {
                            queue.push(v);
                        }
                    }
                }
                ei += 1;
            }
        }
        return visited_count < n;
    }

    pub fn nodeCount(): usize { return _.nodes.len; }
    pub fn edgeCount(): usize { return _.edges.len; }
}
