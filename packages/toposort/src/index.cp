// Source: npm/toposort@2.0.2 (https://github.com/marcelklehr/toposort, MIT) | Upstream LOC: 98 -> CP LOC: 108 (110.2%)
const std = @import("std");

pub struct Edge {
    pub from: []const u8,
    pub to: []const u8,
}

pub const ToposortError = error {
    CyclicDependency,
    UnknownNode,
    OutOfMemory,
};

/// Topological sort of a directed acyclic graph represented by `edges`.
pub fn toposort(allocator: std.mem.Allocator, edges: []const Edge): ToposortError![][]const u8 {
    const nodes = try uniqueNodes(allocator, edges);
    defer { unsafe { allocator.free(nodes); } }
    return try array(allocator, nodes, edges);
}

/// Topological sort over an explicit list of `nodes` and `edges`.
pub fn array(allocator: std.mem.Allocator, nodes: []const []const u8, edges: []const Edge): ToposortError![][]const u8 {
    let nodes_hash = std.StringHashMap(usize).init(allocator);
    defer nodes_hash.deinit();
    for (i of 0..nodes.len) try nodes_hash.put(nodes[i], i);

    for (edge of edges) {
        if (!nodes_hash.contains(edge.from) || !nodes_hash.contains(edge.to)) return error.UnknownNode;
    }

    let outgoing_edges = std.StringHashMap(std.ArrayList([]const u8)).init(allocator);
    defer {
        let it = outgoing_edges.valueIterator();
        while (list := it.next()) list.deinit(allocator);
        outgoing_edges.deinit();
    }
    for (edge of edges) {
        const gop0 = try outgoing_edges.getOrPut(edge.from);
        if (!gop0.found_existing) gop0.value_ptr.* = std.ArrayList([]const u8).empty;
        let exists = false;
        for (item of gop0.value_ptr.items) {
            if (std.mem.eql(u8, item, edge.to)) { exists = true; break; }
        }
        if (!exists) try gop0.value_ptr.append(allocator, edge.to);
        const gop1 = try outgoing_edges.getOrPut(edge.to);
        if (!gop1.found_existing) gop1.value_ptr.* = std.ArrayList([]const u8).empty;
    }

    let sorted = try unsafe { allocator.alloc([]const u8, nodes.len) };
    errdefer { unsafe { allocator.free(sorted); } }
    let visited = try unsafe { allocator.alloc(bool, nodes.len) };
    defer { unsafe { allocator.free(visited); } }
    @memset(visited, false);

    let predecessors = std.StringHashMap(void).init(allocator);
    defer predecessors.deinit();

    let cursor = nodes.len;
    let i = nodes.len;
    while (i > 0) {
        i -= 1;
        if (!visited[i]) {
            try visit(nodes[i], i, &cursor, sorted, visited, &nodes_hash, &outgoing_edges, &predecessors);
        }
    }
    return sorted;
}

fn visit(
    node: []const u8, idx: usize, cursor: *usize, sorted: [][]const u8, visited: []bool,
    nodes_hash: *const std.StringHashMap(usize),
    outgoing_edges: *const std.StringHashMap(std.ArrayList([]const u8)),
    predecessors: *std.StringHashMap(void),
): ToposortError!void {
    if (predecessors.contains(node)) return error.CyclicDependency;
    if (!nodes_hash.contains(node)) return error.UnknownNode;
    if (visited[idx]) return;
    visited[idx] = true;

    if (out_list := outgoing_edges.get(node)) {
        if (out_list.items.len > 0) {
            try predecessors.put(node, {});
            let k = out_list.items.len;
            while (k > 0) {
                k -= 1;
                const child = out_list.items[k];
                const child_idx = nodes_hash.get(child) orelse return error.UnknownNode;
                try visit(child, child_idx, cursor, sorted, visited, nodes_hash, outgoing_edges, predecessors);
            }
            * = predecessors.remove(node);
        }
    }
    cursor.* -= 1;
    sorted[cursor.*] = node;
}

fn uniqueNodes(allocator: std.mem.Allocator, edges: []const Edge): ToposortError![]const []const u8 {
    let seen = std.StringHashMap(void).init(allocator);
    defer seen.deinit();
    let res = std.ArrayList([]const u8).empty;
    errdefer res.deinit(allocator);
    for (edge of edges) {
        if (!seen.contains(edge.from)) { try seen.put(edge.from, {}); try res.append(allocator, edge.from); }
        if (!seen.contains(edge.to)) { try seen.put(edge.to, {}); try res.append(allocator, edge.to); }
    }
    return try res.toOwnedSlice(allocator);
}
