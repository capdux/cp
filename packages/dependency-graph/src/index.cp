// Source: npm/dependency-graph@1.0.0 (https://github.com/jriecken/dependency-graph, MIT) | Upstream LOC: 364 -> CP LOC: 392 (107.7%)
const std = @import("std");

pub const DepGraphError = error{
    NodeDoesNotExist,
    DependencyCycleFound,
    OutOfMemory,
};

pub struct DepGraphOptions {
    pub circular: bool = false,
}

struct DfsFrame {
    node: []const u8,
    processed: bool,
}

fn findIndex(list: []const []const u8, target: []const u8): usize? {
    for (i of 0..list.len) {
        if (std.mem.eql(u8, list[i], target)) {
            return i;
        }
    }
    return null;
}

fn removeFromList(list: *std.ArrayListUnmanaged([]const u8), target: []const u8) {
    if (idx := findIndex(list.items, target)) {
        * = list.orderedRemove(idx);
    }
}

/// Format a cycle path as `"Dependency Cycle Found: a -> b -> a"`.
pub fn formatCycleError(allocator: std.mem.Allocator, cycle_path: []const []const u8): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    try out.appendSlice(allocator, "Dependency Cycle Found: ");
    for (i of 0..cycle_path.len) {
        if (i > 0) {
            try out.appendSlice(allocator, " -> ");
        }
        try out.appendSlice(allocator, cycle_path[i]);
    }
    return try out.toOwnedSlice(allocator);
}

/// Simple Dependency Graph supporting topological sorting, transitive queries, and cycle detection.
pub struct DepGraph {
    allocator: std.mem.Allocator,
    nodes: std.StringArrayHashMapUnmanaged([]const u8),
    outgoing_edges: std.StringArrayHashMapUnmanaged(std.ArrayListUnmanaged([]const u8)),
    incoming_edges: std.StringArrayHashMapUnmanaged(std.ArrayListUnmanaged([]const u8)),
    circular: bool,
    last_cycle_path: std.ArrayListUnmanaged([]const u8),

    pub static fn init(allocator: std.mem.Allocator, opts: DepGraphOptions): DepGraph {
        return DepGraph {
            allocator: allocator,
            nodes: .empty,
            outgoing_edges: .empty,
            incoming_edges: .empty,
            circular: opts.circular,
            last_cycle_path: .empty,
        };
    }

    pub fn deinit(*_) {
        let out_it = _.outgoing_edges.iterator();
        while (entry := out_it.next()) {
            entry.value_ptr.deinit(_.allocator);
        }
        _.outgoing_edges.deinit(_.allocator);

        let in_it = _.incoming_edges.iterator();
        while (entry := in_it.next()) {
            entry.value_ptr.deinit(_.allocator);
        }
        _.incoming_edges.deinit(_.allocator);

        _.nodes.deinit(_.allocator);
        _.last_cycle_path.deinit(_.allocator);
    }

    /// The number of nodes in the graph.
    pub fn size(): usize {
        return _.nodes.count();
    }

    /// Add a node to the graph using the node name as its default data.
    /// If the node already exists, this method does nothing.
    pub fn addNode(*_, node: []const u8): !void {
        return _.addNodeWithData(node, node);
    }

    /// Add a node to the graph with associated data.
    /// If the node already exists, this method does nothing.
    pub fn addNodeWithData(*_, node: []const u8, data: []const u8): !void {
        if (!_.hasNode(node)) {
            try _.nodes.put(_.allocator, node, data);
            try _.outgoing_edges.put(_.allocator, node, .empty);
            try _.incoming_edges.put(_.allocator, node, .empty);
        }
    }

    /// Remove a node and all edges referencing it from the graph.
    pub fn removeNode(*_, node: []const u8) {
        if (!_.hasNode(node)) {
            return;
        }
        * = _.nodes.orderedRemove(node);
        if (out_kv := _.outgoing_edges.fetchOrderedRemove(node)) {
            let list = out_kv.value;
            list.deinit(_.allocator);
        }
        if (in_kv := _.incoming_edges.fetchOrderedRemove(node)) {
            let list = in_kv.value;
            list.deinit(_.allocator);
        }

        let in_it = _.incoming_edges.iterator();
        while (entry := in_it.next()) {
            removeFromList(entry.value_ptr, node);
        }
        let out_it = _.outgoing_edges.iterator();
        while (entry := out_it.next()) {
            removeFromList(entry.value_ptr, node);
        }
    }

    /// Check if a node exists in the graph.
    pub fn hasNode(node: []const u8): bool {
        return _.nodes.contains(node);
    }

    /// Get the data associated with a node name.
    pub fn getNodeData(node: []const u8): ![]const u8 {
        if (val := _.nodes.get(node)) {
            return val;
        }
        return DepGraphError.NodeDoesNotExist;
    }

    /// Set the associated data for a given node name.
    pub fn setNodeData(*_, node: []const u8, data: []const u8): !void {
        if (!_.hasNode(node)) {
            return DepGraphError.NodeDoesNotExist;
        }
        try _.nodes.put(_.allocator, node, data);
    }

    /// Add a dependency between two nodes (`from_node` depends on `to_node`).
    pub fn addDependency(*_, from_node: []const u8, to_node: []const u8): !bool {
        if (!_.hasNode(from_node)) {
            return DepGraphError.NodeDoesNotExist;
        }
        if (!_.hasNode(to_node)) {
            return DepGraphError.NodeDoesNotExist;
        }
        const out_list = _.outgoing_edges.getPtr(from_node).?;
        if (findIndex(out_list.items, to_node) == null) {
            try out_list.append(_.allocator, to_node);
        }
        const in_list = _.incoming_edges.getPtr(to_node).?;
        if (findIndex(in_list.items, from_node) == null) {
            try in_list.append(_.allocator, from_node);
        }
        return true;
    }

    /// Remove a dependency between two nodes.
    pub fn removeDependency(*_, from_node: []const u8, to_node: []const u8) {
        if (out_list := _.outgoing_edges.getPtr(from_node)) {
            removeFromList(out_list, to_node);
        }
        if (in_list := _.incoming_edges.getPtr(to_node)) {
            removeFromList(in_list, from_node);
        }
    }

    /// Return a shallow clone of the dependency graph.
    pub fn clone(): !DepGraph {
        let result = DepGraph.init(_.allocator, DepGraphOptions { circular: _.circular });
        errdefer result.deinit();

        let it = _.nodes.iterator();
        while (entry := it.next()) {
            const n = entry.key_ptr.*;
            const v = entry.value_ptr.*;
            try result.nodes.put(_.allocator, n, v);

            let out_copy: std.ArrayListUnmanaged([]const u8) = .empty;
            errdefer out_copy.deinit(_.allocator);
            if (src_out := _.outgoing_edges.get(n)) {
                try out_copy.appendSlice(_.allocator, src_out.items);
            }
            try result.outgoing_edges.put(_.allocator, n, out_copy);

            let in_copy: std.ArrayListUnmanaged([]const u8) = .empty;
            errdefer in_copy.deinit(_.allocator);
            if (src_in := _.incoming_edges.get(n)) {
                try in_copy.appendSlice(_.allocator, src_in.items);
            }
            try result.incoming_edges.put(_.allocator, n, in_copy);
        }
        return result;
    }

    /// Get an owned slice containing the direct dependencies of `node`.
    pub fn directDependenciesOf(node: []const u8): ![][]const u8 {
        if (!_.hasNode(node)) {
            return DepGraphError.NodeDoesNotExist;
        }
        const edges = _.outgoing_edges.get(node).?;
        return try _.allocator.dupe([]const u8, edges.items);
    }

    /// Get an owned slice containing the nodes that directly depend on `node`.
    pub fn directDependantsOf(node: []const u8): ![][]const u8 {
        if (!_.hasNode(node)) {
            return DepGraphError.NodeDoesNotExist;
        }
        const edges = _.incoming_edges.get(node).?;
        return try _.allocator.dupe([]const u8, edges.items);
    }

    /// Alias for `directDependantsOf`.
    pub fn directDependentsOf(node: []const u8): ![][]const u8 {
        return _.directDependantsOf(node);
    }

    /// Return the cycle path recorded by the last `DependencyCycleFound` error.
    pub fn cyclePath(): []const []const u8 {
        return _.last_cycle_path.items;
    }

    fn runDfs(
        *_,
        edges_map: *const std.StringArrayHashMapUnmanaged(std.ArrayListUnmanaged([]const u8)),
        start: []const u8,
        leaves_only: bool,
        visited: *std.StringHashMapUnmanaged(void),
        result: *std.ArrayListUnmanaged([]const u8),
    ): !void {
        if (visited.contains(start)) {
            return;
        }

        let in_current_path: std.StringHashMapUnmanaged(void) = .empty;
        defer in_current_path.deinit(_.allocator);
        let current_path: std.ArrayListUnmanaged([]const u8) = .empty;
        defer current_path.deinit(_.allocator);
        let todo: std.ArrayListUnmanaged(DfsFrame) = .empty;
        defer todo.deinit(_.allocator);

        try todo.append(_.allocator, DfsFrame { node: start, processed: false });
        while (todo.items.len > 0) {
            const top_idx = todo.items.len - 1;
            const processed = todo.items[top_idx].processed;
            const node = todo.items[top_idx].node;

            if (!processed) {
                if (visited.contains(node)) {
                    * = todo.pop();
                    continue;
                } else if (in_current_path.contains(node)) {
                    if (_.circular) {
                        * = todo.pop();
                        continue;
                    }
                    try current_path.append(_.allocator, node);
                    _.last_cycle_path.clearRetainingCapacity();
                    try _.last_cycle_path.appendSlice(_.allocator, current_path.items);
                    return DepGraphError.DependencyCycleFound;
                }

                try in_current_path.put(_.allocator, node, {});
                try current_path.append(_.allocator, node);
                todo.items[top_idx].processed = true;

                const node_edges = edges_map.get(node).?;
                let i: usize = node_edges.items.len;
                while (i > 0) {
                    i -= 1;
                    try todo.append(_.allocator, DfsFrame {
                        node: node_edges.items[i],
                        processed: false,
                    });
                }
            } else {
                * = todo.pop();
                * = current_path.pop();
                * = in_current_path.remove(node);
                try visited.put(_.allocator, node, {});
                const node_edges = edges_map.get(node).?;
                if (!leaves_only || node_edges.items.len == 0) {
                    try result.append(_.allocator, node);
                }
            }
        }
    }

    /// Get an owned slice of transitive dependencies of `node`.
    pub fn dependenciesOf(*_, node: []const u8, leaves_only: bool): ![][]const u8 {
        if (!_.hasNode(node)) {
            return DepGraphError.NodeDoesNotExist;
        }
        let result: std.ArrayListUnmanaged([]const u8) = .empty;
        errdefer result.deinit(_.allocator);
        let visited: std.StringHashMapUnmanaged(void) = .empty;
        defer visited.deinit(_.allocator);

        try _.runDfs(&_.outgoing_edges, node, leaves_only, &visited, &result);
        removeFromList(&result, node);
        return try result.toOwnedSlice(_.allocator);
    }

    /// Get an owned slice of transitive dependants of `node`.
    pub fn dependantsOf(*_, node: []const u8, leaves_only: bool): ![][]const u8 {
        if (!_.hasNode(node)) {
            return DepGraphError.NodeDoesNotExist;
        }
        let result: std.ArrayListUnmanaged([]const u8) = .empty;
        errdefer result.deinit(_.allocator);
        let visited: std.StringHashMapUnmanaged(void) = .empty;
        defer visited.deinit(_.allocator);

        try _.runDfs(&_.incoming_edges, node, leaves_only, &visited, &result);
        removeFromList(&result, node);
        return try result.toOwnedSlice(_.allocator);
    }

    /// Alias for `dependantsOf`.
    pub fn dependentsOf(*_, node: []const u8, leaves_only: bool): ![][]const u8 {
        return _.dependantsOf(node, leaves_only);
    }

    /// Construct the overall processing order (topological sort) for the graph.
    pub fn overallOrder(*_, leaves_only: bool): ![][]const u8 {
        let result: std.ArrayListUnmanaged([]const u8) = .empty;
        errdefer result.deinit(_.allocator);

        const keys = _.nodes.keys();
        if (keys.len == 0) {
            return try result.toOwnedSlice(_.allocator);
        }

        if (!_.circular) {
            let cycle_visited: std.StringHashMapUnmanaged(void) = .empty;
            defer cycle_visited.deinit(_.allocator);
            let cycle_result: std.ArrayListUnmanaged([]const u8) = .empty;
            defer cycle_result.deinit(_.allocator);
            for (i of 0..keys.len) {
                try _.runDfs(&_.outgoing_edges, keys[i], false, &cycle_visited, &cycle_result);
            }
        }

        let visited: std.StringHashMapUnmanaged(void) = .empty;
        defer visited.deinit(_.allocator);
        for (i of 0..keys.len) {
            const node = keys[i];
            if (_.incoming_edges.get(node).?.items.len == 0) {
                try _.runDfs(&_.outgoing_edges, node, leaves_only, &visited, &result);
            }
        }

        if (_.circular) {
            for (i of 0..keys.len) {
                const node = keys[i];
                if (findIndex(result.items, node) == null) {
                    try _.runDfs(&_.outgoing_edges, node, leaves_only, &visited, &result);
                }
            }
        }

        return try result.toOwnedSlice(_.allocator);
    }

    /// Get an owned slice of nodes that have no dependants.
    pub fn entryNodes(): ![][]const u8 {
        let result: std.ArrayListUnmanaged([]const u8) = .empty;
        errdefer result.deinit(_.allocator);
        const keys = _.nodes.keys();
        for (i of 0..keys.len) {
            const node = keys[i];
            if (_.incoming_edges.get(node).?.items.len == 0) {
                try result.append(_.allocator, node);
            }
        }
        return try result.toOwnedSlice(_.allocator);
    }
}
