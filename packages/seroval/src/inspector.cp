const std = @import("std");
import { OwnedBytes } from "cap:col";

import {
    SerovalNodeType, ObjectFlag, constantToString, errorKindName,
    typedArrayName, bigIntTypedArrayName, symbolDescription,
    isValidIdentifier, escapeJsString, formatJsNumber,
} from "./constants.cp";
import { NO_NODE, NodeArena } from "./node.cp";
import { ParsedTree } from "./parser.cp";

pub enum PathSegmentKind: u8 {
    Property,
    Index,
    MapKey,
    MapValue,
    SetItem,
    BoxedInner,
    PromiseValue,
    CustomPayload,
}

pub struct PathSegment {
    pub kind: PathSegmentKind,
    pub key: []const u8 = "",
    pub owned_key: bool = false,
    pub index: usize = 0,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.owned_key && _.key.len > 0) unsafe { allocator.free(_.key); }
    }
}

pub struct ErrorPathTracker {
    pub segments: std.ArrayList(PathSegment) = .empty,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.segments.items.len) : (i += 1) {
            _.segments.items[i].deinit(allocator);
        }
        _.segments.deinit(allocator);
    }

    pub fn pushProperty(*_, allocator: std.mem.Allocator, key: []const u8): !void {
        const dup = if (key.len > 0) try unsafe { allocator.dupe(u8, key) } else &.{};
        try _.segments.append(allocator, PathSegment{
            kind: PathSegmentKind.Property,
            key: dup,
            owned_key: key.len > 0,
        });
    }

    pub fn pushIndex(*_, allocator: std.mem.Allocator, idx: usize): !void {
        try _.segments.append(allocator, PathSegment{
            kind: PathSegmentKind.Index,
            index: idx,
        });
    }

    pub fn pushTag(*_, allocator: std.mem.Allocator, kind: PathSegmentKind, idx: usize): !void {
        try _.segments.append(allocator, PathSegment{
            kind: kind,
            index: idx,
        });
    }

    pub fn pop(*_, allocator: std.mem.Allocator) {
        if (_.segments.items.len > 0) {
            let last = _.segments.pop().?;
            last.deinit(allocator);
        }
    }

    pub fn formatPath(allocator: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(allocator);
        try out.appendByte('$');
        let i: usize = 0;
        while (i < _.segments.items.len) : (i += 1) {
            const seg = _.segments.items[i];
            if (seg.kind == PathSegmentKind.Property) {
                if (isValidIdentifier(seg.key)) {
                    try out.appendByte('.');
                    try out.appendSlice(seg.key);
                } else {
                    const esc = try escapeJsString(allocator, seg.key);
                    defer { unsafe { allocator.free(esc); } }
                    try out.appendSlice("[\"");
                    try out.appendSlice(esc);
                    try out.appendSlice("\"]");
                }
            } else if (seg.kind == PathSegmentKind.Index) {
                const s = try std.fmt.allocPrint(allocator, "[{d}]", .{seg.index});
                defer { unsafe { allocator.free(s); } }
                try out.appendSlice(s);
            } else if (seg.kind == PathSegmentKind.MapKey) {
                const s = try std.fmt.allocPrint(allocator, ".<map-key:{d}>", .{seg.index});
                defer { unsafe { allocator.free(s); } }
                try out.appendSlice(s);
            } else if (seg.kind == PathSegmentKind.MapValue) {
                const s = try std.fmt.allocPrint(allocator, ".<map-val:{d}>", .{seg.index});
                defer { unsafe { allocator.free(s); } }
                try out.appendSlice(s);
            } else if (seg.kind == PathSegmentKind.SetItem) {
                const s = try std.fmt.allocPrint(allocator, ".<set:{d}>", .{seg.index});
                defer { unsafe { allocator.free(s); } }
                try out.appendSlice(s);
            } else if (seg.kind == PathSegmentKind.BoxedInner) {
                try out.appendSlice(".<boxed>");
            } else if (seg.kind == PathSegmentKind.PromiseValue) {
                try out.appendSlice(".<promise>");
            } else if (seg.kind == PathSegmentKind.CustomPayload) {
                try out.appendSlice(".<custom>");
            }
        }
        return try out.toOwnedSlice();
    }
}

pub struct AstStats {
    pub total_nodes: usize = 0,
    pub primitive_nodes: usize = 0,
    pub container_nodes: usize = 0,
    pub reference_nodes: usize = 0,
    pub binary_nodes: usize = 0,
    pub max_depth: usize = 0,
    pub marked_ref_count: usize = 0,
}

fn collectStatsRec(arena: *const NodeArena, node_idx: usize, depth: usize, stats: *AstStats) {
    if (node_idx == NO_NODE) return;
    stats.total_nodes += 1;
    if (depth > stats.max_depth) stats.max_depth = depth;

    const n = arena.get(node_idx);
    if (n.t == SerovalNodeType.Constant || n.t == SerovalNodeType.Number ||
        n.t == SerovalNodeType.String || n.t == SerovalNodeType.BigInt) {
        stats.primitive_nodes += 1;
        return;
    }
    if (n.t == SerovalNodeType.IndexedValue || n.t == SerovalNodeType.Reference || n.t == SerovalNodeType.OpaqueReference) {
        stats.reference_nodes += 1;
        return;
    }
    if (n.t == SerovalNodeType.ArrayBuffer || n.t == SerovalNodeType.TypedArray ||
        n.t == SerovalNodeType.BigIntTypedArray || n.t == SerovalNodeType.DataView) {
        stats.binary_nodes += 1;
    } else if (n.t == SerovalNodeType.Array || n.t == SerovalNodeType.Object ||
        n.t == SerovalNodeType.NullConstructor || n.t == SerovalNodeType.Set || n.t == SerovalNodeType.Map) {
        stats.container_nodes += 1;
    }

    if (n.f_node != NO_NODE) collectStatsRec(arena, n.f_node, depth + 1, stats);
    let i: usize = 0;
    while (i < n.a_items.items.len) : (i += 1) {
        collectStatsRec(arena, n.a_items.items[i], depth + 1, stats);
    }
    i = 0;
    while (i < n.p_props.items.len) : (i += 1) {
        collectStatsRec(arena, n.p_props.items[i].value_node, depth + 1, stats);
    }
    i = 0;
    while (i < n.e_pairs.items.len) : (i += 1) {
        collectStatsRec(arena, n.e_pairs.items[i].key_node, depth + 1, stats);
        collectStatsRec(arena, n.e_pairs.items[i].value_node, depth + 1, stats);
    }
}

pub fn inspectTree(tree: *const ParsedTree): AstStats {
    let stats = AstStats{ marked_ref_count: tree.marked_ids.items.len };
    collectStatsRec(&tree.arena, tree.root, 0, &stats);
    return stats;
}

fn appendIndent(allocator: std.mem.Allocator, out: *std.ArrayList(u8), depth: usize): !void {
    let i: usize = 0;
    while (i < depth) : (i += 1) try out.appendSlice(allocator, "  ");
}

fn prettyPrintRec(allocator: std.mem.Allocator, arena: *const NodeArena, node_idx: usize, depth: usize, out: *std.ArrayList(u8)): !void {
    try appendIndent(allocator, out, depth);
    if (node_idx == NO_NODE) {
        try out.appendSlice(allocator, "<hole>\n");
        return;
    }
    const n = arena.get(node_idx);
    if (n.t == SerovalNodeType.Constant) {
        try out.appendSlice(allocator, "Constant(");
        try out.appendSlice(allocator, constantToString(n.s_const));
        try out.appendSlice(allocator, ")\n");
        return;
    }
    if (n.t == SerovalNodeType.Number) {
        const ns = try formatJsNumber(allocator, n.s_num);
        defer { unsafe { allocator.free(ns); } }
        try out.appendSlice(allocator, "Number(");
        try out.appendSlice(allocator, ns);
        try out.appendSlice(allocator, ")\n");
        return;
    }
    if (n.t == SerovalNodeType.String) {
        const esc = try escapeJsString(allocator, n.s_str);
        defer { unsafe { allocator.free(esc); } }
        try out.appendSlice(allocator, "String(\"");
        try out.appendSlice(allocator, esc);
        try out.appendSlice(allocator, "\")\n");
        return;
    }
    if (n.t == SerovalNodeType.BigInt) {
        try out.appendSlice(allocator, "BigInt(");
        try out.appendSlice(allocator, n.s_str);
        try out.appendSlice(allocator, "n)\n");
        return;
    }
    if (n.t == SerovalNodeType.IndexedValue) {
        const s = try std.fmt.allocPrint(allocator, "Ref(#{d})\n", .{n.i ?? 0});
        defer { unsafe { allocator.free(s); } }
        try out.appendSlice(allocator, s);
        return;
    }
    if (n.t == SerovalNodeType.WKSymbol) {
        try out.appendSlice(allocator, "Symbol(");
        try out.appendSlice(allocator, symbolDescription(n.symbol_tag));
        try out.appendSlice(allocator, ")\n");
        return;
    }
    if (n.t == SerovalNodeType.TypedArray) {
        const s = try std.fmt.allocPrint(allocator, "{s}(#{d}, off={d}, len={d})\n", .{
            typedArrayName(n.typed_array_tag), n.i ?? 0, n.b_offset, n.l_length,
        });
        defer { unsafe { allocator.free(s); } }
        try out.appendSlice(allocator, s);
        if (n.f_node != NO_NODE) try prettyPrintRec(allocator, arena, n.f_node, depth + 1, out);
        return;
    }
    if (n.t == SerovalNodeType.BigIntTypedArray) {
        const s = try std.fmt.allocPrint(allocator, "{s}(#{d}, off={d}, len={d})\n", .{
            bigIntTypedArrayName(n.bigint_typed_array_tag), n.i ?? 0, n.b_offset, n.l_length,
        });
        defer { unsafe { allocator.free(s); } }
        try out.appendSlice(allocator, s);
        if (n.f_node != NO_NODE) try prettyPrintRec(allocator, arena, n.f_node, depth + 1, out);
        return;
    }
    if (n.t == SerovalNodeType.Error) {
        const s = try std.fmt.allocPrint(allocator, "{s}(#{d}, \"{s}\")\n", .{
            errorKindName(n.error_kind), n.i ?? 0, n.m_str,
        });
        defer { unsafe { allocator.free(s); } }
        try out.appendSlice(allocator, s);
        return;
    }
    if (n.t == SerovalNodeType.Array) {
        const s = try std.fmt.allocPrint(allocator, "Array(#{d}, len={d})\n", .{ n.i ?? 0, n.a_items.items.len });
        defer { unsafe { allocator.free(s); } }
        try out.appendSlice(allocator, s);
        let i: usize = 0;
        while (i < n.a_items.items.len) : (i += 1) {
            try prettyPrintRec(allocator, arena, n.a_items.items[i], depth + 1, out);
        }
        return;
    }
    if (n.t == SerovalNodeType.Object || n.t == SerovalNodeType.NullConstructor) {
        const tag = if (n.t == SerovalNodeType.NullConstructor) "NullObject" else "Object";
        const s = try std.fmt.allocPrint(allocator, "{s}(#{d}, props={d})\n", .{ tag, n.i ?? 0, n.p_props.items.len });
        defer { unsafe { allocator.free(s); } }
        try out.appendSlice(allocator, s);
        let i: usize = 0;
        while (i < n.p_props.items.len) : (i += 1) {
            try appendIndent(allocator, out, depth + 1);
            try out.appendSlice(allocator, n.p_props.items[i].key);
            try out.appendSlice(allocator, ":\n");
            try prettyPrintRec(allocator, arena, n.p_props.items[i].value_node, depth + 2, out);
        }
        return;
    }
    if (n.t == SerovalNodeType.Set) {
        const s = try std.fmt.allocPrint(allocator, "Set(#{d}, size={d})\n", .{ n.i ?? 0, n.a_items.items.len });
        defer { unsafe { allocator.free(s); } }
        try out.appendSlice(allocator, s);
        let i: usize = 0;
        while (i < n.a_items.items.len) : (i += 1) {
            try prettyPrintRec(allocator, arena, n.a_items.items[i], depth + 1, out);
        }
        return;
    }
    if (n.t == SerovalNodeType.Map) {
        const s = try std.fmt.allocPrint(allocator, "Map(#{d}, size={d})\n", .{ n.i ?? 0, n.e_pairs.items.len });
        defer { unsafe { allocator.free(s); } }
        try out.appendSlice(allocator, s);
        let i: usize = 0;
        while (i < n.e_pairs.items.len) : (i += 1) {
            try prettyPrintRec(allocator, arena, n.e_pairs.items[i].key_node, depth + 1, out);
            try prettyPrintRec(allocator, arena, n.e_pairs.items[i].value_node, depth + 1, out);
        }
        return;
    }
    const fallback = try std.fmt.allocPrint(allocator, "Node(type={d}, #{d})\n", .{ @intFromEnum(n.t), n.i ?? 0 });
    defer { unsafe { allocator.free(fallback); } }
    try out.appendSlice(allocator, fallback);
}

pub fn prettyPrintAst(allocator: std.mem.Allocator, tree: *const ParsedTree): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    try prettyPrintRec(allocator, &tree.arena, tree.root, 0, &out);
    return try out.toOwnedSlice(allocator);
}
