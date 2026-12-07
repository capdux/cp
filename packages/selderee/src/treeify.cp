// Decision tree ASCII/Unicode visualization builder (`Treeify`).
// 1:1 port of `TreeifyBuilder` (`treeify`) from `selderee@0.12.0`.
const std = @import("std");
import {
    DecisionTreeNode,
    DecisionTreeNodeKind,
    VariantNode,
    MatcherNode,
} from "./ast.cp";

struct LinePair {
    head: []const u8,
    body: []const u8,
}

struct LineTemplate {
    mid: LinePair,
    tail: LinePair,
}

const THIN_LINES = LineTemplate{
    .mid = LinePair{ .head = "├─", .body = "│ " },
    .tail = LinePair{ .head = "└─", .body = "  " },
};

const HEAVY_LINES = LineTemplate{
    .mid = LinePair{ .head = "┠─", .body = "┃ " },
    .tail = LinePair{ .head = "┖─", .body = "  " },
};

const DOUBLE_LINES = LineTemplate{
    .mid = LinePair{ .head = "╟─", .body = "║ " },
    .tail = LinePair{ .head = "╙─", .body = "  " },
};

fn prefixItem(allocator: std.mem.Allocator, tpl: LineTemplate, item: []const u8, is_tail: bool): ![]u8 {
    const pair = if (is_tail) tpl.tail else tpl.mid;
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);

    try out.appendSlice(allocator, pair.head);
    let it = std.mem.splitScalar(u8, item, '\n');
    let first = true;
    while (line := it.next()) {
        if (!first) {
            try out.append(allocator, '\n');
            try out.appendSlice(allocator, pair.body);
        }
        try out.appendSlice(allocator, line);
        first = false;
    }
    return out.toOwnedSlice(allocator);
}

fn prefixItems(allocator: std.mem.Allocator, tpl: LineTemplate, items: []const []u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < items.len) {
        if (i > 0) {
            try out.append(allocator, '\n');
        }
        const prefixed = try prefixItem(allocator, tpl, items[i], i + 1 == items.len);
        defer allocator.free(prefixed);
        try out.appendSlice(allocator, prefixed);
        i += 1;
    }
    return out.toOwnedSlice(allocator);
}

fn treeifyNode(allocator: std.mem.Allocator, node: *const DecisionTreeNode): ![]u8 {
    switch (node.kind) {
        .Terminal => {
            const vctr = node.valueContainer;
            return std.fmt.allocPrint(
                allocator,
                "◁ #{d} [{d},{d},{d}] {s}",
                .{ vctr.index, vctr.specificity[0], vctr.specificity[1], vctr.specificity[2], vctr.value },
            );
        },
        .TagName => {
            let rendered = try allocator.alloc([]u8, node.variants.len);
            defer {
                { let ri: usize = 0; while (ri < rendered.len) { allocator.free(rendered[ri]); ri += 1; } }
                allocator.free(rendered);
            }
            let i: usize = 0;
            while (i < node.variants.len) {
                const v = node.variants[i];
                const sub = try treeifyArray(allocator, v.cont, HEAVY_LINES);
                defer allocator.free(sub);
                rendered[i] = try std.fmt.allocPrint(allocator, "◇ = {s}\n{s}", .{ v.value, sub });
                i += 1;
            }
            const body = try prefixItems(allocator, DOUBLE_LINES, rendered);
            defer allocator.free(body);
            return std.fmt.allocPrint(allocator, "◻ Tag name\n{s}", .{body});
        },
        .AttrValue => {
            let rendered = try allocator.alloc([]u8, node.matchers.len);
            defer {
                { let ri: usize = 0; while (ri < rendered.len) { allocator.free(rendered[ri]); ri += 1; } }
                allocator.free(rendered);
            }
            let i: usize = 0;
            while (i < node.matchers.len) {
                const m = node.matchers[i];
                const sub = try treeifyArray(allocator, m.cont, HEAVY_LINES);
                defer allocator.free(sub);
                rendered[i] = try std.fmt.allocPrint(
                    allocator,
                    "◈ {s} \"{s}\"{s}\n{s}",
                    .{ m.matcher.asStr(), m.value, m.modifier.asStr(), sub },
                );
                i += 1;
            }
            const body = try prefixItems(allocator, DOUBLE_LINES, rendered);
            defer allocator.free(body);
            return std.fmt.allocPrint(allocator, "▣ Attr value: {s}\n{s}", .{ node.name, body });
        },
        .AttrPresence => {
            const sub = try treeifyArray(allocator, node.cont, HEAVY_LINES);
            defer allocator.free(sub);
            return std.fmt.allocPrint(allocator, "◨ Attr presence: {s}\n{s}", .{ node.name, sub });
        },
        .PseudoClass => {
            const sub = try treeifyArray(allocator, node.cont, HEAVY_LINES);
            defer allocator.free(sub);
            return std.fmt.allocPrint(allocator, "◪ Pseudo-class: {s}\n{s}", .{ node.name, sub });
        },
        .PushElement => {
            const sub = try treeifyArray(allocator, node.cont, THIN_LINES);
            defer allocator.free(sub);
            return std.fmt.allocPrint(allocator, "◉ Push element: {s}\n{s}", .{ node.combinator.asStr(), sub });
        },
        .PopElement => {
            const sub = try treeifyArray(allocator, node.cont, THIN_LINES);
            defer allocator.free(sub);
            return std.fmt.allocPrint(allocator, "◌ Pop element\n{s}", .{sub});
        },
    }
}

fn treeifyArray(allocator: std.mem.Allocator, nodes: []const DecisionTreeNode, tpl: LineTemplate): ![]u8 {
    let rendered = try allocator.alloc([]u8, nodes.len);
    defer {
        { let ri: usize = 0; while (ri < rendered.len) { allocator.free(rendered[ri]); ri += 1; } }
        allocator.free(rendered);
    }
    let i: usize = 0;
    while (i < nodes.len) {
        rendered[i] = try treeifyNode(allocator, &nodes[i]);
        i += 1;
    }
    return prefixItems(allocator, tpl, rendered);
}

/// Produce a Unicode box-drawing string representation of a `DecisionTree`'s root branches
/// for testing and debugging (1:1 port of `Treeify.treeify`).
pub fn treeify(allocator: std.mem.Allocator, nodes: []const DecisionTreeNode): ![]u8 {
    const body = try treeifyArray(allocator, nodes, THIN_LINES);
    defer allocator.free(body);
    return std.fmt.allocPrint(allocator, "▽\n{s}", .{body});
}
