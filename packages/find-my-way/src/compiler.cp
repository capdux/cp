// Compiled O(1) static route table & dispatch stats (port of find-my-way lib/compiler.js)
const std = @import("std");
import { Node, NodeKind } from "./node.cp";
import { HandlerStorage, RouteHandler } from "./handler_storage.cp";
import { ConstraintPair } from "./constrainer.cp";

pub struct CompilerStats {
    pub static_routes: usize = 0,
    pub parametric_nodes: usize = 0,
    pub wildcard_nodes: usize = 0,
    pub total_nodes: usize = 0,
    pub max_depth: usize = 0,
}

/// Compiled static-route fast-path cache per HTTP method.
/// Maps exact static paths directly to their leaf `HandlerStorage` for O(1) lookup,
/// mirroring `lib/compiler.js`'s static lookup table optimization.
pub struct CompiledMethodTable {
    pub alloc: std.mem.Allocator,
    pub static_leaves: std.StringHashMap(*HandlerStorage),
    pub stats: CompilerStats,

    pub static fn init(alloc: std.mem.Allocator): CompiledMethodTable {
        return CompiledMethodTable {
            alloc: alloc,
            static_leaves: std.StringHashMap(*HandlerStorage).init(alloc),
            stats: CompilerStats {},
        };
    }

    pub fn deinit(*_) {
        let it = _.static_leaves.keyIterator();
        while (k := it.next()) unsafe { _.alloc.free(k.*); }
        _.static_leaves.deinit();
    }

    pub fn compileFromRoot(*_, root: *const Node): !void {
        let it = _.static_leaves.keyIterator();
        while (k := it.next()) unsafe { _.alloc.free(k.*); }
        _.static_leaves.clearRetainingCapacity();
        _.stats = CompilerStats {};

        let path_buf = std.ArrayList(u8).empty;
        defer path_buf.deinit(_.alloc);
        try _.walkStatic(root, &path_buf, true, 0);
    }

    fn walkStatic(*_, node: *const Node, path_buf: *std.ArrayList(u8), pure_static: bool, depth: usize): !void {
        _.stats.total_nodes += 1;
        if (depth > _.stats.max_depth) _.stats.max_depth = depth;

        if (node.kind == NodeKind.Parametric) _.stats.parametric_nodes += 1;
        if (node.kind == NodeKind.Wildcard) _.stats.wildcard_nodes += 1;

        const saved_len = path_buf.items.len;
        if (node.kind == NodeKind.Static) {
            try path_buf.appendSlice(_.alloc, node.prefix);
        }

        const is_static_here = pure_static && node.kind == NodeKind.Static;
        if (is_static_here && node.is_leaf) {
            if (hs := node.handler_storage) {
                const key = try unsafe { _.alloc.dupe(u8, path_buf.items) };
                errdefer { unsafe { _.alloc.free(key); } }
                if (prev := _.static_leaves.fetchRemove(key)) {
                    unsafe { _.alloc.free(prev.key); }
                }
                try _.static_leaves.put(key, hs);
                _.stats.static_routes += 1;
            }
        }

        for (sc of node.static_nodes.items) {
            try _.walkStatic(sc, path_buf, is_static_here, depth + 1);
        }
        for (pc of node.parametric_children.items) {
            try _.walkStatic(pc, path_buf, false, depth + 1);
        }
        if (wc := node.wildcard_child) {
            try _.walkStatic(wc, path_buf, false, depth + 1);
        }

        path_buf.shrinkRetainingCapacity(saved_len);
    }

    pub fn lookupStatic(path: []const u8, constraints: []const ConstraintPair): (*RouteHandler)? {
        const hs = _.static_leaves.get(path) ?? return null;
        return hs.getMatchingHandler(constraints);
    }
}

/// Multi-method compiled lookup cache built from a `Router`'s radix trees.
pub struct CompiledRouter {
    pub alloc: std.mem.Allocator,
    pub tables: std.StringHashMap(*CompiledMethodTable),
    pub valid: bool = false,

    pub static fn init(alloc: std.mem.Allocator): CompiledRouter {
        return CompiledRouter {
            alloc: alloc,
            tables: std.StringHashMap(*CompiledMethodTable).init(alloc),
        };
    }

    pub fn deinit(*_) {
        _.clear();
        _.tables.deinit();
    }

    pub fn clear(*_) {
        let it = _.tables.iterator();
        while (entry := it.next()) {
            unsafe { _.alloc.free(entry.key_ptr.*); }
            entry.value_ptr.*.deinit();
            unsafe { _.alloc.destroy(entry.value_ptr.*); }
        }
        _.tables.clearRetainingCapacity();
        _.valid = false;
    }

    pub fn compileMethod(*_, method: []const u8, root: *const Node): !void {
        if (existing := _.tables.get(method)) {
            try existing.compileFromRoot(root);
            return;
        }
        const m_dup = try unsafe { _.alloc.dupe(u8, method) };
        errdefer { unsafe { _.alloc.free(m_dup); } }
        let tbl = try unsafe { _.alloc.create(CompiledMethodTable) };
        errdefer { unsafe { _.alloc.destroy(tbl); } }
        tbl.* = CompiledMethodTable.init(_.alloc);
        errdefer tbl.deinit();
        try tbl.compileFromRoot(root);
        try _.tables.put(m_dup, tbl);
    }

    pub fn lookupStatic(method: []const u8, path: []const u8, constraints: []const ConstraintPair): (*RouteHandler)? {
        if (!_.valid) return null;
        const tbl = _.tables.get(method) ?? return null;
        return tbl.lookupStatic(path, constraints);
    }

    pub fn totalStats(): CompilerStats {
        let acc = CompilerStats {};
        let it = _.tables.valueIterator();
        while (tbl := it.next()) {
            acc.static_routes += tbl.*.stats.static_routes;
            acc.parametric_nodes += tbl.*.stats.parametric_nodes;
            acc.wildcard_nodes += tbl.*.stats.wildcard_nodes;
            acc.total_nodes += tbl.*.stats.total_nodes;
            if (tbl.*.stats.max_depth > acc.max_depth) acc.max_depth = tbl.*.stats.max_depth;
        }
        return acc;
    }
}
