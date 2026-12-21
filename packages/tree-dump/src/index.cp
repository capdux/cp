// Source: npm/tree-dump@1.1.0 (https://github.com/streamich/tree-dump, Apache-2.0) | Upstream LOC: 47 -> CP LOC: 55 (117.0%)
const std = @import("std");

import { OwnedBytes } from "cap:col";

pub struct TreeNode {
    pub label: []const u8,
    pub children: []const TreeNode? = &.{},
    pub static fn leaf(label: []const u8): TreeNode { return TreeNode { label: label }; }
    pub static fn branch(label: []const u8, children: []const TreeNode?): TreeNode { return TreeNode { label: label, children: children }; }
    pub fn toString(a: std.mem.Allocator, tab: []const u8): ![]u8 {
        const sub = try printTree(a, tab, _.children); defer a.free(sub);
        return std.fmt.allocPrint(a, "{s}{s}", .{ _.label, sub });
    }
}

fn pushLine(a: std.mem.Allocator, out: *std.ArrayList(u8), tab: []const u8, pfx: []const u8, body: []const u8): !void {
    try out.appendSlice(a, "\n"); try out.appendSlice(a, tab);
    try out.appendSlice(a, pfx); try out.appendSlice(a, body);
}

pub fn printTree(a: std.mem.Allocator, tab: []const u8, children: []const TreeNode?): ![]u8 {
    let out = std.ArrayList(u8).empty; errdefer out.deinit(a);
    let last: usize = children.len;
    while (last > 0 and children[last - 1] == null) last -= 1;
    for (i of 0..last) {
        if (node := children[i]) {
            const isLast = (i + 1 == last);
            const nextTab = try std.fmt.allocPrint(a, "{s}{s}  ", .{ tab, if (isLast) " " else "│" }); defer a.free(nextTab);
            const child = try node.toString(a, nextTab); defer a.free(child);
            const br = if (child.len > 0) (if (isLast) "└─ " else "├─ ") else "│";
            try pushLine(a, &out, tab, br, child);
        }
    }
    return out.toOwnedSlice(a);
}

pub fn printBinary(a: std.mem.Allocator, tab: []const u8, left: TreeNode?, right: TreeNode?): ![]u8 {
    let out = std.ArrayList(u8).empty; errdefer out.deinit(a);
    const nextTab = try std.fmt.allocPrint(a, "{s}  ", .{tab}); defer a.free(nextTab);
    const sides: [2]TreeNode? = [left, right];
    const arrows: [2][]const u8 = ["← ", "→ "];
    for (i of 0..2) {
        if (side := sides[i]) {
            const s = try side.toString(a, nextTab); defer a.free(s);
            try pushLine(a, &out, tab, arrows[i], s);
        }
    }
    return out.toOwnedSlice(a);
}

pub fn printJson(a: std.mem.Allocator, tab: []const u8, jsonText: []const u8): ![]u8 {
    const src = if (jsonText.len == 0) "nil" else jsonText;
    let out = OwnedBytes.init(a); errdefer out.deinit();
    for (i of 0..src.len) { try out.appendByte(src[i]); if (src[i] == '\n') try out.appendSlice(tab); }
    return out.toOwnedSlice();
}
