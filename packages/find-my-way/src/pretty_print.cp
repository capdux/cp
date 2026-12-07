// Radix-tree pretty printer (port of find-my-way lib/pretty-print.js)
const std = @import("std");
import { Node, NodeKind } from "./node.cp";
import { RouteHandler } from "./handler_storage.cp";

pub struct PrettyPrintOptions {
    pub common_prefix: bool = true,
    pub include_meta: bool = false,
    pub method: ([]const u8)? = null,
}

fn appendRouteAnnotations(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    handlers: []const *RouteHandler,
    method_filter: ([]const u8)?,
    include_meta: bool,
): !void {
    let first = true;
    for (h of handlers) {
        if (mf := method_filter) {
            if (!std.mem.eql(u8, h.method, mf)) continue;
        }
        if (first) {
            try out.appendSlice(alloc, " (");
            first = false;
        } else {
            try out.appendSlice(alloc, ", ");
        }
        try out.appendSlice(alloc, h.method);
        if (h.constraints.items.len > 0) {
            try out.appendSlice(alloc, " {");
            for (ci of 0..h.constraints.items.len) {
                if (ci > 0) try out.appendSlice(alloc, ", ");
                try out.appendSlice(alloc, h.constraints.items[ci].name);
                try out.appendSlice(alloc, ":");
                try out.appendSlice(alloc, h.constraints.items[ci].value);
            }
            try out.append(alloc, '}');
        }
        if (include_meta) {
            if (ml := h.meta_label) {
                try out.appendSlice(alloc, " [");
                try out.appendSlice(alloc, ml);
                try out.append(alloc, ']');
            }
        }
    }
    if (!first) try out.append(alloc, ')');
}

fn collectChildren(alloc: std.mem.Allocator, node: *const Node): !std.ArrayList(*Node) {
    let children = std.ArrayList(*Node).empty;
    errdefer children.deinit(alloc);
    for (sc of node.static_nodes.items) try children.append(alloc, sc);
    for (pc of node.parametric_children.items) try children.append(alloc, pc);
    if (wc := node.wildcard_child) try children.append(alloc, wc);
    return children;
}

fn renderNodeRecursive(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    node: *const Node,
    parent_prefix: []const u8,
    is_last: bool,
    opts: PrettyPrintOptions,
): !void {
    try out.appendSlice(alloc, parent_prefix);
    try out.appendSlice(alloc, if (is_last) "└── " else "├── ");
    try out.appendSlice(alloc, node.display_label);

    if (node.is_leaf) {
        if (hs := node.handler_storage) {
            try appendRouteAnnotations(alloc, out, hs.handlers.items, opts.method, opts.include_meta);
        }
    }
    try out.append(alloc, '\n');

    let children = try collectChildren(alloc, node);
    defer children.deinit(alloc);
    if (children.items.len == 0) return;

    const next_prefix = try std.fmt.allocPrint(alloc, "{s}{s}", .{
        parent_prefix,
        if (is_last) "    " else "│   ",
    });
    defer alloc.free(next_prefix);

    for (i of 0..children.items.len) {
        try renderNodeRecursive(alloc, out, children.items[i], next_prefix, i + 1 == children.items.len, opts);
    }
}

/// Renders a radix tree rooted at `root` using box-drawing characters (`├──`, `└──`, `│`).
pub fn prettyPrintTree(
    alloc: std.mem.Allocator,
    root: *const Node,
    opts: PrettyPrintOptions,
): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    try renderNodeRecursive(alloc, &out, root, "", true, opts);
    return try out.toOwnedSlice(alloc);
}

/// Renders a flat sorted list of registered routes (`METHOD /path {constraints}`).
pub fn prettyPrintFlat(
    alloc: std.mem.Allocator,
    routes: []const *RouteHandler,
    opts: PrettyPrintOptions,
): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    for (r of routes) {
        if (mf := opts.method) {
            if (!std.mem.eql(u8, r.method, mf)) continue;
        }
        try out.appendSlice(alloc, r.method);
        try out.append(alloc, ' ');
        try out.appendSlice(alloc, r.path);
        if (r.constraints.items.len > 0) {
            try out.appendSlice(alloc, " {");
            for (ci of 0..r.constraints.items.len) {
                if (ci > 0) try out.appendSlice(alloc, ", ");
                try out.appendSlice(alloc, r.constraints.items[ci].name);
                try out.append(alloc, ':');
                try out.appendSlice(alloc, r.constraints.items[ci].value);
            }
            try out.append(alloc, '}');
        }
        if (opts.include_meta) {
            if (ml := r.meta_label) {
                try out.appendSlice(alloc, " • ");
                try out.appendSlice(alloc, ml);
            }
        }
        try out.append(alloc, '\n');
    }
    return try out.toOwnedSlice(alloc);
}
