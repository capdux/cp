// Hierarchical plugin boot timing tree (port of avvio/lib/time-tree.js)
const std = @import("std");
import { strEq } from "cap:ascii";

pub struct TimeTreeNode {
    id: []u8,
    parent: ([]u8)? = null,
    label: []u8,
    nodes: std.ArrayList(*TimeTreeNode) = std.ArrayList(*TimeTreeNode).empty,
    start: i64 = 0,
    stop: i64? = null,
    diff: i64 = -1,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.id); }
        if (p := _.parent) unsafe { alloc.free(p); }
        unsafe { alloc.free(_.label); }
        for (i of 0.._.nodes.items.len) {
            _.nodes.items[i].deinit(alloc);
            unsafe { alloc.destroy(_.nodes.items[i]); }
        }
        _.nodes.deinit(alloc);
    }

    pub fn totalNodes(): usize {
        let count: usize = 1;
        for (i of 0.._.nodes.items.len) {
            count += _.nodes.items[i].totalNodes();
        }
        return count;
    }
}

struct ActiveNodeEntry {
    id: []const u8,
    label: []const u8,
    node: *TimeTreeNode,
}

pub struct TimeTree {
    alloc: std.mem.Allocator,
    root: (*TimeTreeNode)? = null,
    active_nodes: std.ArrayList(ActiveNodeEntry),
    next_seq: u64 = 1,

    pub static fn init(alloc: std.mem.Allocator): TimeTree {
        return TimeTree{
            alloc: alloc,
            root: null,
            active_nodes: std.ArrayList(ActiveNodeEntry).empty,
            next_seq: 1,
        };
    }

    pub fn deinit(*_) {
        _.active_nodes.deinit(_.alloc);
        if (r := _.root) {
            r.deinit(_.alloc);
            unsafe { _.alloc.destroy(r); }
            _.root = null;
        }
    }

    fn trackNode(*_, node: *TimeTreeNode): !void {
        try _.active_nodes.append(_.alloc, ActiveNodeEntry{
            id: node.id,
            label: node.label,
            node: node,
        });
    }

    fn untrackNode(*_, node_id: []const u8) {
        let i: usize = _.active_nodes.items.len;
        while (i > 0) {
            i -= 1;
            if (strEq(_.active_nodes.items[i].id, node_id)) {
                * = _.active_nodes.orderedRemove(i);
                return;
            }
        }
    }

    fn getParent(parent_label: ([]const u8)?): (*TimeTreeNode)? {
        const target = parent_label orelse return null;
        let i: usize = _.active_nodes.items.len;
        while (i > 0) {
            i -= 1;
            if (strEq(_.active_nodes.items[i].label, target)) {
                return _.active_nodes.items[i].node;
            }
        }
        return null;
    }

    fn getNode(node_id: []const u8): (*TimeTreeNode)? {
        let i: usize = _.active_nodes.items.len;
        while (i > 0) {
            i -= 1;
            if (strEq(_.active_nodes.items[i].id, node_id)) {
                return _.active_nodes.items[i].node;
            }
        }
        return null;
    }

    /// Start tracking a plugin node under `parent_label` (null for root). Returns the node ID slice.
    pub fn start(*_, parent_label: ([]const u8)?, label: []const u8, start_ms: i64): ![]const u8 {
        const parent_node = _.getParent(parent_label);
        if (parent_node == null) {
            if (old := _.root) {
                old.deinit(_.alloc);
                unsafe { _.alloc.destroy(old); }
            }
            let r = try unsafe { _.alloc.create(TimeTreeNode) };
            r.* = TimeTreeNode{
                id: try unsafe { _.alloc.dupe(u8, "root") },
                parent: null,
                label: try unsafe { _.alloc.dupe(u8, label) },
                start: start_ms,
                stop: null,
                diff: -1,
            };
            _.root = r;
            try _.trackNode(r);
            return r.id;
        }

        const seq = _.next_seq;
        _.next_seq += 1;
        const node_id = try std.fmt.allocPrint(_.alloc, "{s}-{d}", .{ label, seq });
        errdefer { unsafe { _.alloc.free(node_id); } }

        let child = try unsafe { _.alloc.create(TimeTreeNode) };
        child.* = TimeTreeNode{
            id: node_id,
            parent: if (pl := parent_label) try unsafe { _.alloc.dupe(u8, pl) } else null,
            label: try unsafe { _.alloc.dupe(u8, label) },
            start: start_ms,
            stop: null,
            diff: -1,
        };
        try parent_node.?.nodes.append(_.alloc, child);
        try _.trackNode(child);
        return child.id;
    }

    /// Stop tracking `node_id` at `stop_ms` and compute elapsed `diff`.
    pub fn stop(*_, node_id: []const u8, stop_ms: i64) {
        if (node := _.getNode(node_id)) {
            node.stop = stop_ms;
            const d = stop_ms - node.start;
            node.diff = if (d >= 0) d else 0;
            _.untrackNode(node_id);
        }
    }

    /// Render the boot tree using box-drawing characters (exact match to avvio TimeTree.prettyPrint).
    pub fn prettyPrint(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(alloc);
        if (r := _.root) {
            try writePrettyNode(alloc, r, "", &out);
        }
        return out.toOwnedSlice(alloc);
    }

    /// Serialize the TimeTree to JSON matching `TimeTree.toJSON()`.
    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(alloc);
        if (r := _.root) {
            try writeJsonNode(alloc, r, &out);
        } else {
            try out.appendSlice(alloc, "null");
        }
        return out.toOwnedSlice(alloc);
    }

    pub fn nodeCount(): usize {
        if (r := _.root) return r.totalNodes();
        return 0;
    }
}

fn writePrettyNode(
    alloc: std.mem.Allocator,
    node: *const TimeTreeNode,
    prefix: []const u8,
    out: *std.ArrayList(u8),
): !void {
    const header = try std.fmt.allocPrint(alloc, "{s} {d} ms\n", .{ node.label, node.diff });
    defer { unsafe { alloc.free(header); } }
    try out.appendSlice(alloc, header);

    const count = node.nodes.items.len;
    if (count == 0) return;
    const last_idx = count - 1;

    for (i of 0..count) {
        const child = node.nodes.items[i];
        const is_last = (i == last_idx);

        try out.appendSlice(alloc, prefix);
        if (is_last) {
            try out.appendSlice(alloc, "└─");
        } else {
            try out.appendSlice(alloc, "├─");
        }
        if (child.nodes.items.len == 0) {
            try out.appendSlice(alloc, "─ ");
        } else {
            try out.appendSlice(alloc, "┬ ");
        }

        let next_prefix = std.ArrayList(u8).empty;
        defer next_prefix.deinit(alloc);
        try next_prefix.appendSlice(alloc, prefix);
        if (is_last) {
            try next_prefix.appendSlice(alloc, "  ");
        } else {
            try next_prefix.appendSlice(alloc, "│ ");
        }
        try writePrettyNode(alloc, child, next_prefix.items, out);
    }
}

fn appendJsonEscaped(alloc: std.mem.Allocator, out: *std.ArrayList(u8), s: []const u8): !void {
    try out.append(alloc, '"');
    for (i of 0..s.len) {
        const c = s[i];
        if (c == '"') {
            try out.appendSlice(alloc, "\\\"");
        } else if (c == '\\') {
            try out.appendSlice(alloc, "\\\\");
        } else if (c == '\n') {
            try out.appendSlice(alloc, "\\n");
        } else {
            try out.append(alloc, c);
        }
    }
    try out.append(alloc, '"');
}

fn writeJsonNode(alloc: std.mem.Allocator, node: *const TimeTreeNode, out: *std.ArrayList(u8)): !void {
    try out.appendSlice(alloc, "{\"id\":");
    try appendJsonEscaped(alloc, out, node.id);
    try out.appendSlice(alloc, ",\"parent\":");
    if (p := node.parent) {
        try appendJsonEscaped(alloc, out, p);
    } else {
        try out.appendSlice(alloc, "null");
    }
    try out.appendSlice(alloc, ",\"label\":");
    try appendJsonEscaped(alloc, out, node.label);
    const timing = try std.fmt.allocPrint(alloc, ",\"start\":{d},\"diff\":{d},\"nodes\":[", .{ node.start, node.diff });
    defer { unsafe { alloc.free(timing); } }
    try out.appendSlice(alloc, timing);
    for (i of 0..node.nodes.items.len) {
        if (i > 0) try out.append(alloc, ',');
        try writeJsonNode(alloc, node.nodes.items[i], out);
    }
    try out.appendSlice(alloc, "]}");
}
