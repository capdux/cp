// DOM JSON serialization and structural DOM Tree diffing.
// Provides JSON AST export and element/attribute/text patch computation between two DOM trees.
const std = @import("std");
import { NodeId, NodeKind } from "./node_data.cp";
import { Tree } from "./tree.cp";

/// Kind of structural difference between two DOM subtrees.
pub enum DomPatchKind: u8 {
    NodeKindChanged,
    TagChanged,
    TextChanged,
    AttrAdded,
    AttrRemoved,
    AttrChanged,
    ChildAdded,
    ChildRemoved,
}

/// A single structural difference detected between tree A and tree B.
pub struct DomPatch {
    kind: DomPatchKind,
    node_a: NodeId?,
    node_b: NodeId?,
    detail: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.detail.len > 0) unsafe { alloc.free(_.detail); }
        _.detail = "";
    }
}

/// Collection of DOM patches produced by `diffTrees`.
pub struct DomDiffResult {
    patches: std.ArrayListUnmanaged(DomPatch),

    pub static fn init(): DomDiffResult {
        return DomDiffResult { patches: .empty };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*p of _.patches.items) p.deinit(alloc);
        _.patches.deinit(alloc);
    }

    pub fn isEqual(): bool {
        return _.patches.items.len == 0;
    }

    pub fn count(): usize {
        return _.patches.items.len;
    }
}

/// Compute structural differences between two DOM subtrees `id_a` (in `tree_a`) and `id_b` (in `tree_b`).
pub fn diffSubtrees(
    alloc: std.mem.Allocator,
    tree_a: *const Tree,
    id_a: NodeId,
    tree_b: *const Tree,
    id_b: NodeId,
): !DomDiffResult {
    let res = DomDiffResult.init();
    errdefer res.deinit(alloc);
    try diffNodesRec(alloc, tree_a, id_a, tree_b, id_b, &res);
    return res;
}

fn diffNodesRec(
    alloc: std.mem.Allocator,
    tree_a: *const Tree,
    id_a: NodeId,
    tree_b: *const Tree,
    id_b: NodeId,
    res: *DomDiffResult,
): !void {
    const a = tree_a.get(id_a) orelse return;
    const b = tree_b.get(id_b) orelse return;

    if (a.data.kind != b.data.kind) {
        try res.patches.append(alloc, DomPatch {
            kind: DomPatchKind.NodeKindChanged,
            node_a: id_a,
            node_b: id_b,
            detail: try unsafe { alloc.dupe(u8, @tagName(b.data.kind)) },
        });
        return;
    }

    switch (a.data.kind) {
        NodeKind.Text, NodeKind.Comment => {
            if (!std.mem.eql(u8, a.data.text, b.data.text)) {
                try res.patches.append(alloc, DomPatch {
                    kind: DomPatchKind.TextChanged,
                    node_a: id_a,
                    node_b: id_b,
                    detail: try unsafe { alloc.dupe(u8, b.data.text) },
                });
            }
            return;
        },
        NodeKind.Element => {
            const ea = a.data.element orelse return;
            const eb = b.data.element orelse return;
            if (!std.mem.eql(u8, ea.name, eb.name)) {
                try res.patches.append(alloc, DomPatch {
                    kind: DomPatchKind.TagChanged,
                    node_a: id_a,
                    node_b: id_b,
                    detail: try std.fmt.allocPrint(alloc, "{s}->{s}", .{ ea.name, eb.name }),
                });
            }

            // Diff attributes: removed or changed
            let ia: usize = 0;
            while (ia < ea.attrs.items.len) {
                const aa = &ea.attrs.items[ia];
                if (vb := eb.getAttr(aa.name)) {
                    if (!std.mem.eql(u8, aa.value, vb)) {
                        try res.patches.append(alloc, DomPatch {
                            kind: DomPatchKind.AttrChanged,
                            node_a: id_a,
                            node_b: id_b,
                            detail: try std.fmt.allocPrint(alloc, "{s}={s}", .{ aa.name, vb }),
                        });
                    }
                } else {
                    try res.patches.append(alloc, DomPatch {
                        kind: DomPatchKind.AttrRemoved,
                        node_a: id_a,
                        node_b: id_b,
                        detail: try unsafe { alloc.dupe(u8, aa.name) },
                    });
                }
                ia += 1;
            }

            // Diff attributes: added
            let ib: usize = 0;
            while (ib < eb.attrs.items.len) {
                const ab = &eb.attrs.items[ib];
                if (!ea.hasAttr(ab.name)) {
                    try res.patches.append(alloc, DomPatch {
                        kind: DomPatchKind.AttrAdded,
                        node_a: id_a,
                        node_b: id_b,
                        detail: try std.fmt.allocPrint(alloc, "{s}={s}", .{ ab.name, ab.value }),
                    });
                }
                ib += 1;
            }
        },
        else => {},
    }

    // Diff children pairwise
    let ca = a.first_child;
    let cb = b.first_child;
    while (ca != null || cb != null) {
        if (ca != null && cb != null) {
            const ida = ca.?;
            const idb = cb.?;
            try diffNodesRec(alloc, tree_a, ida, tree_b, idb, res);
            ca = tree_a.get(ida).?.next_sibling;
            cb = tree_b.get(idb).?.next_sibling;
        } else if (ida := ca) {
            try res.patches.append(alloc, DomPatch {
                kind: DomPatchKind.ChildRemoved,
                node_a: ida,
                node_b: null,
                detail: try unsafe { alloc.dupe(u8, tree_a.get(ida).?.tagName() orelse "#node") },
            });
            ca = tree_a.get(ida).?.next_sibling;
        } else if (idb := cb) {
            try res.patches.append(alloc, DomPatch {
                kind: DomPatchKind.ChildAdded,
                node_a: null,
                node_b: idb,
                detail: try unsafe { alloc.dupe(u8, tree_b.get(idb).?.tagName() orelse "#node") },
            });
            cb = tree_b.get(idb).?.next_sibling;
        }
    }
}

/// Serialize a DOM node and its subtree into a structured JSON AST representation.
pub fn nodeToJson(alloc: std.mem.Allocator, tree: *const Tree, id: NodeId): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    try writeNodeJson(alloc, tree, id, &out);
    return try out.toOwnedSlice(alloc);
}

fn writeJsonStr(alloc: std.mem.Allocator, s: []const u8, out: *std.ArrayListUnmanaged(u8)): !void {
    try out.append(alloc, '"');
    for (c of s) {
        switch (c) {
            '"' => try out.appendSlice(alloc, "\\\""),
            '\\' => try out.appendSlice(alloc, "\\\\"),
            '\n' => try out.appendSlice(alloc, "\\n"),
            '\r' => try out.appendSlice(alloc, "\\r"),
            '\t' => try out.appendSlice(alloc, "\\t"),
            else => {
                if (c < 0x20) {
                    const esc = try std.fmt.allocPrint(alloc, "\\u{x:0>4}", .{c});
                    defer { unsafe { alloc.free(esc); } }
                    try out.appendSlice(alloc, esc);
                } else {
                    try out.append(alloc, c);
                }
            },
        }
    }
    try out.append(alloc, '"');
}

fn writeNodeJson(alloc: std.mem.Allocator, tree: *const Tree, id: NodeId, out: *std.ArrayListUnmanaged(u8)): !void {
    const node = tree.get(id) orelse {
        try out.appendSlice(alloc, "null");
        return;
    };
    switch (node.data.kind) {
        NodeKind.Document, NodeKind.Fragment => {
            try out.appendSlice(alloc, "{\"type\":");
            try writeJsonStr(alloc, if (node.data.kind == NodeKind.Document) "document" else "fragment", out);
            try out.appendSlice(alloc, ",\"children\":[");
            let cur = node.first_child;
            let first = true;
            while (cid := cur) {
                if (!first) try out.append(alloc, ',');
                first = false;
                try writeNodeJson(alloc, tree, cid, out);
                const cn = tree.get(cid) orelse break;
                cur = cn.next_sibling;
            }
            try out.appendSlice(alloc, "]}");
        },
        NodeKind.Doctype => {
            try out.appendSlice(alloc, "{\"type\":\"doctype\",\"name\":");
            try writeJsonStr(alloc, node.data.doctype_name, out);
            try out.append(alloc, '}');
        },
        NodeKind.Text => {
            try out.appendSlice(alloc, "{\"type\":\"text\",\"data\":");
            try writeJsonStr(alloc, node.data.text, out);
            try out.append(alloc, '}');
        },
        NodeKind.Comment => {
            try out.appendSlice(alloc, "{\"type\":\"comment\",\"data\":");
            try writeJsonStr(alloc, node.data.text, out);
            try out.append(alloc, '}');
        },
        NodeKind.Element => {
            const el = node.data.element orelse return;
            try out.appendSlice(alloc, "{\"type\":\"element\",\"tag\":");
            try writeJsonStr(alloc, el.name, out);
            try out.appendSlice(alloc, ",\"attrs\":{");
            let i: usize = 0;
            while (i < el.attrs.items.len) {
                if (i > 0) try out.append(alloc, ',');
                try writeJsonStr(alloc, el.attrs.items[i].name, out);
                try out.append(alloc, ':');
                try writeJsonStr(alloc, el.attrs.items[i].value, out);
                i += 1;
            }
            try out.appendSlice(alloc, "},\"children\":[");
            let cur = node.first_child;
            let first = true;
            while (cid := cur) {
                if (!first) try out.append(alloc, ',');
                first = false;
                try writeNodeJson(alloc, tree, cid, out);
                const cn = tree.get(cid) orelse break;
                cur = cn.next_sibling;
            }
            try out.appendSlice(alloc, "]}");
        },
        NodeKind.ProcessingInstruction => {
            try out.appendSlice(alloc, "{\"type\":\"pi\"}");
        },
    }
}
