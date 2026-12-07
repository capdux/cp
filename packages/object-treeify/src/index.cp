// Source: npm/object-treeify@5.0.1 (https://github.com/blackflux/object-treeify, MIT) | Upstream LOC: 73 -> CP LOC: 301 (412.3%)

const std = @import("std");

/// Error set raised by `object-treeify` option validation or assertion helpers.
pub const TreeifyError = error {
    AssertionFailed,
    InvalidOption,
};

/// Assertion helper mirroring `lib/assert.js`.
/// Returns `TreeifyError.AssertionFailed` when `condition` is false.
pub fn assertCondition(condition: bool, message: []const u8): TreeifyError!void {
    * = message;
    if (!condition) {
        return TreeifyError.AssertionFailed;
    }
}

/// Key-value entry within a `TreeNode.object`.
pub struct TreeEntry {
    pub key: []const u8,
    pub value: *const TreeNode,
}

/// Dynamic tree value representing JavaScript primitives, arrays, and objects.
/// Using `*const TreeNode` pointers allows representing circular object graphs 1:1.
pub union(enum) TreeNode {
    undefined_val,
    null_val,
    boolean: bool,
    integer: i64,
    float: f64,
    str: []const u8,
    array: []const *const TreeNode,
    object: []const TreeEntry,

    pub static fn undefinedVal(): TreeNode {
        return .undefined_val;
    }

    pub static fn nullVal(): TreeNode {
        return .null_val;
    }

    pub static fn fromBool(val: bool): TreeNode {
        return .{ .boolean = val };
    }

    pub static fn fromInt(val: i64): TreeNode {
        return .{ .integer = val };
    }

    pub static fn fromFloat(val: f64): TreeNode {
        return .{ .float = val };
    }

    pub static fn fromStr(val: []const u8): TreeNode {
        return .{ .str = val };
    }

    pub static fn fromArray(items: []const *const TreeNode): TreeNode {
        return .{ .array = items };
    }

    pub static fn fromObject(entries: []const TreeEntry): TreeNode {
        return .{ .object = entries };
    }
}

/// Custom node renderer callback mirroring `opts.renderFn(node)`.
/// Returns an owned string slice to render after `separator`, or `null` to omit value rendering.
pub const RenderFn = *const fn (allocator: std.mem.Allocator, node: *const TreeNode) std.mem.Allocator.Error!([]u8)?;

/// Custom key comparator callback mirroring `opts.sortFn(a, b)`.
/// Returns `< 0` if `a < b`, `0` if equal, `> 0` if `a > b`.
pub const SortFn = *const fn (a: []const u8, b: []const u8) i32;

/// Configuration options for `object-treeify` (1:1 parity with `buildCtx` in `lib/index.js`).
pub struct TreeifyOptions {
    pub joined: bool = true,
    pub spacerNoNeighbour: []const u8 = "   ",
    pub spacerNeighbour: []const u8 = "│  ",
    pub keyNoNeighbour: []const u8 = "└─ ",
    pub keyNeighbour: []const u8 = "├─ ",
    pub separator: []const u8 = ": ",
    pub renderFn: RenderFn? = null,
    pub sortFn: SortFn? = null,
    pub breakCircularWith: ([]const u8)? = " (circular ref.)",
}

/// Default `renderFn`: renders booleans, strings, and numbers; returns `null` for objects, arrays, null, and undefined.
pub fn defaultRenderFn(allocator: std.mem.Allocator, node: *const TreeNode): std.mem.Allocator.Error!([]u8)? {
    return switch (node.*) {
        .boolean => |b| try allocator.dupe(u8, if (b) "true" else "false"),
        .str => |s| try allocator.dupe(u8, s),
        .integer => |n| try std.fmt.allocPrint(allocator, "{d}", .{n}),
        .float => |f| try std.fmt.allocPrint(allocator, "{d}", .{f}),
        .undefined_val, .null_val, .array, .object => null,
    };
}

struct StackItem {
    depth: usize,
    entry: TreeEntry,
}

fn sortEntriesForStack(
    allocator: std.mem.Allocator,
    entries: []const TreeEntry,
    sort_fn: SortFn?,
): std.mem.Allocator.Error![]TreeEntry {
    let out = try allocator.alloc(TreeEntry, entries.len);
    if (entries.len == 0) {
        return out;
    }

    if (sort_fn == null) {
        // Reverse order so LIFO stack pop visits in original insertion order.
        let i: usize = 0;
        while (i < entries.len) {
            out[i] = entries[entries.len - 1 - i];
            i += 1;
        }
        return out;
    }

    // Copy then sort in descending order via `sort_fn(b, a)` so LIFO pop yields ascending order.
    @memcpy(out, entries);
    const cmp = sort_fn.?;
    let i: usize = 1;
    while (i < out.len) {
        const cur = out[i];
        let j: usize = i;
        while (j > 0 && cmp(cur.key, out[j - 1].key) > 0) {
            out[j] = out[j - 1];
            j -= 1;
        }
        out[j] = cur;
        i += 1;
    }
    return out;
}

fn containsPointer(lookup: []const *const TreeNode, target: *const TreeNode): bool {
    let i: usize = 0;
    while (i < lookup.len) {
        if (lookup[i] == target) {
            return true;
        }
        i += 1;
    }
    return false;
}

fn renderNode(
    render_fn: RenderFn?,
    allocator: std.mem.Allocator,
    node: *const TreeNode,
): std.mem.Allocator.Error!([]u8)? {
    if (render_fn != null) {
        const f = render_fn.?;
        return f(allocator, node);
    }
    return defaultRenderFn(allocator, node);
}

/// Stringify an object tree into an owned array of lines (equivalent to `opts.joined = false`).
pub fn treeifyLines(
    allocator: std.mem.Allocator,
    tree: *const TreeNode,
    opts: TreeifyOptions,
): ![][]u8 {
    let result: std.ArrayListUnmanaged([]u8) = .empty;
    errdefer {
        freeLines(allocator, result.items);
        result.deinit(allocator);
    }

    const root_rendered = try renderNode(opts.renderFn, allocator, tree);
    if (root_rendered != null) {
        try result.append(allocator, root_rendered.?);
    }

    const empty_entries: [0]TreeEntry = [];
    const root_entries: []const TreeEntry = switch (tree.*) {
        .object => |entries| entries,
        else => &empty_entries,
    };

    let stack: std.ArrayListUnmanaged(StackItem) = .empty;
    defer stack.deinit(allocator);

    let neighbours: std.ArrayListUnmanaged(bool) = .empty;
    defer neighbours.deinit(allocator);

    let lookup: std.ArrayListUnmanaged(*const TreeNode) = .empty;
    defer lookup.deinit(allocator);
    try lookup.append(allocator, tree);

    if (root_entries.len > 0) {
        const sorted_root = try sortEntriesForStack(allocator, root_entries, opts.sortFn);
        defer allocator.free(sorted_root);
        let idx: usize = 0;
        while (idx < sorted_root.len) {
            try stack.append(allocator, StackItem {
                depth: 1,
                entry: sorted_root[idx],
            });
            idx += 1;
        }
    }

    while (stack.items.len != 0) {
        const item = stack.pop().?;
        const depth = item.depth;
        const node = item.entry.value;

        // Trim lookup to current ancestor chain length (`depth`).
        if (lookup.items.len > depth) {
            lookup.shrinkRetainingCapacity(depth);
        }

        const is_circular = opts.breakCircularWith != null && containsPointer(lookup.items, node);

        const has_neighbour = stack.items.len != 0 && stack.items[stack.items.len - 1].depth == depth;
        while (neighbours.items.len < depth) {
            try neighbours.append(allocator, false);
        }
        neighbours.items[depth - 1] = has_neighbour;

        const node_rendered = try renderNode(opts.renderFn, allocator, node);
        defer if (node_rendered != null) allocator.free(node_rendered.?);

        let line: std.ArrayListUnmanaged(u8) = .empty;
        errdefer line.deinit(allocator);

        let d: usize = 0;
        while (d < depth - 1) {
            try line.appendSlice(allocator, if (neighbours.items[d]) opts.spacerNeighbour else opts.spacerNoNeighbour);
            d += 1;
        }
        try line.appendSlice(allocator, if (neighbours.items[depth - 1]) opts.keyNeighbour else opts.keyNoNeighbour);
        try line.appendSlice(allocator, item.entry.key);

        if (node_rendered != null) {
            try line.appendSlice(allocator, opts.separator);
            try line.appendSlice(allocator, node_rendered.?);
        }
        if (is_circular && opts.breakCircularWith != null) {
            try line.appendSlice(allocator, opts.breakCircularWith.?);
        }

        try result.append(allocator, try line.toOwnedSlice(allocator));

        // Only recurse into plain objects (not arrays) when not circular.
        if (!is_circular) {
            switch (node.*) {
                .object => |child_entries| {
                    if (child_entries.len > 0) {
                        const sorted_children = try sortEntriesForStack(allocator, child_entries, opts.sortFn);
                        defer allocator.free(sorted_children);
                        let c: usize = 0;
                        while (c < sorted_children.len) {
                            try stack.append(allocator, StackItem {
                                depth: depth + 1,
                                entry: sorted_children[c],
                            });
                            c += 1;
                        }
                        try lookup.append(allocator, node);
                    }
                },
                else => {},
            }
        }
    }

    return result.toOwnedSlice(allocator);
}

/// Stringify an object tree into a newline-joined UTF-8 string (default `opts.joined = true`).
pub fn treeify(
    allocator: std.mem.Allocator,
    tree: *const TreeNode,
    opts: TreeifyOptions,
): ![]u8 {
    const lines = try treeifyLines(allocator, tree, opts);
    defer freeLines(allocator, lines);
    return std.mem.join(allocator, "\n", lines);
}

/// Free a slice of lines returned by `treeifyLines`.
pub fn freeLines(allocator: std.mem.Allocator, lines: [][]u8) {
    let i: usize = 0;
    while (i < lines.len) {
        allocator.free(lines[i]);
        i += 1;
    }
    allocator.free(lines);
}
