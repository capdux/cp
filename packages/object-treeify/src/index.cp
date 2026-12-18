// Source: npm/object-treeify@5.0.1 (https://github.com/blackflux/object-treeify, MIT) | Upstream LOC: 73 -> CP LOC: 84 (115.1%)
const std = @import("std");
pub const TreeifyError = error { AssertionFailed, InvalidOption };
pub type MaybeStr = ([]u8)?;
pub const RenderFn = *const fn (allocator: std.mem.Allocator, node: *const std.json.Value) std.mem.Allocator.Error!MaybeStr;
pub const SortFn = *const fn (a: []const u8, b: []const u8) i32;
pub fn assertCondition(condition: bool, message: []const u8): TreeifyError!void { * = message; if (!condition) return TreeifyError.AssertionFailed; }
pub struct TreeifyOptions {
    pub joined: bool = true,
    pub spacerNoNeighbour: []const u8 = "   ", pub spacerNeighbour: []const u8 = "│  ",
    pub keyNoNeighbour: []const u8 = "└─ ", pub keyNeighbour: []const u8 = "├─ ",
    pub separator: []const u8 = ": ",
    pub renderFn: RenderFn? = null, pub sortFn: SortFn? = null,
    pub breakCircularWith: ([]const u8)? = " (circular ref.)",
}
pub fn defaultRenderFn(allocator: std.mem.Allocator, node: *const std.json.Value): std.mem.Allocator.Error!([]u8)? {
    return switch (node.*) {
        .bool => |b| try allocator.dupe(u8, if (b) "true" else "false"),
        .string => |s| try allocator.dupe(u8, s),
        .number_string => |s| try allocator.dupe(u8, s),
        .integer => |n| try std.fmt.allocPrint(allocator, "{d}", .{n}),
        .float => |f| try std.fmt.allocPrint(allocator, "{d}", .{f}),
        .null, .array, .object => null,
    };
}
fn renderNode(f: RenderFn?, allocator: std.mem.Allocator, node: *const std.json.Value): std.mem.Allocator.Error!([]u8)? {
    if (f != null) return f.?(allocator, node);
    return defaultRenderFn(allocator, node);
}
fn nodeId(v: *const std.json.Value): usize {
    unsafe { return if (v.* == .object) @intFromPtr(v.object.entries.bytes) else @intFromPtr(v); }
}
struct StackItem { depth: usize, key: []const u8, value: *const std.json.Value }
fn pushObjectEntries(alloc: std.mem.Allocator, stack: *std.ArrayListUnmanaged(StackItem), obj: *const std.json.ObjectMap, depth: usize, sort_fn: SortFn?): !void {
    const keys = obj.keys(); const vals = obj.values();
    if (keys.len == 0) return;
    let idxs = try alloc.alloc(usize, keys.len); defer alloc.free(idxs);
    for (i of 0..keys.len) idxs[i] = if (sort_fn == null) keys.len - 1 - i else i;
    if (cmp := sort_fn) {
        for (i of 1..idxs.len) {
            const cur = idxs[i]; let j = i;
            while (j > 0 && cmp(keys[cur], keys[idxs[j - 1]]) > 0) { idxs[j] = idxs[j - 1]; j -= 1; }
            idxs[j] = cur;
        }
    }
    for (idx of idxs) try stack.append(alloc, StackItem { depth: depth, key: keys[idx], value: &vals[idx] });
}
pub fn treeifyLines(allocator: std.mem.Allocator, tree: *const std.json.Value, opts: TreeifyOptions): ![][]u8 {
    let result: std.ArrayListUnmanaged([]u8) = .empty;
    errdefer { freeLines(allocator, result.items); result.deinit(allocator); }
    if (r := try renderNode(opts.renderFn, allocator, tree)) try result.append(allocator, r);
    let stack: std.ArrayListUnmanaged(StackItem) = .empty; defer stack.deinit(allocator);
    let neighbours: std.ArrayListUnmanaged(bool) = .empty; defer neighbours.deinit(allocator);
    let lookup: std.ArrayListUnmanaged(usize) = .empty; defer lookup.deinit(allocator);
    try lookup.append(allocator, nodeId(tree));
    if (tree.* == .object) try pushObjectEntries(allocator, &stack, &tree.object, 1, opts.sortFn);
    while (stack.items.len != 0) {
        const item = stack.pop().?;
        if (lookup.items.len > item.depth) lookup.shrinkRetainingCapacity(item.depth);
        const obj_id = nodeId(item.value);
        const is_circ = opts.breakCircularWith != null && std.mem.indexOfScalar(usize, lookup.items, obj_id) != null;
        while (neighbours.items.len < item.depth) try neighbours.append(allocator, false);
        neighbours.items[item.depth - 1] = stack.items.len != 0 && stack.items[stack.items.len - 1].depth == item.depth;
        const rendered = try renderNode(opts.renderFn, allocator, item.value);
        defer if (rendered != null) allocator.free(rendered.?);
        let line: std.ArrayListUnmanaged(u8) = .empty; errdefer line.deinit(allocator);
        for (d of 0..(item.depth - 1)) try line.appendSlice(allocator, if (neighbours.items[d]) opts.spacerNeighbour else opts.spacerNoNeighbour);
        try line.appendSlice(allocator, if (neighbours.items[item.depth - 1]) opts.keyNeighbour else opts.keyNoNeighbour);
        try line.appendSlice(allocator, item.key);
        if (r := rendered) { try line.appendSlice(allocator, opts.separator); try line.appendSlice(allocator, r); }
        if (is_circ) try line.appendSlice(allocator, opts.breakCircularWith.?);
        try result.append(allocator, try line.toOwnedSlice(allocator));
        if (!is_circ && item.value.* == .object && item.value.object.count() > 0) {
            try pushObjectEntries(allocator, &stack, &item.value.object, item.depth + 1, opts.sortFn);
            try lookup.append(allocator, obj_id);
        }
    }
    return result.toOwnedSlice(allocator);
}
pub fn treeify(allocator: std.mem.Allocator, tree: *const std.json.Value, opts: TreeifyOptions): ![]u8 {
    const lines = try treeifyLines(allocator, tree, opts);
    defer freeLines(allocator, lines);
    return std.mem.join(allocator, "\n", lines);
}
pub fn freeLines(allocator: std.mem.Allocator, lines: [][]u8) { for (l of lines) allocator.free(l); allocator.free(lines); }
