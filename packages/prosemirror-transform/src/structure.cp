import { Node, Fragment, Slice, Schema, Attrs, ResolvedPos, NodeRange } from "../../prosemirror-model/src/index.cp";
import { ReplaceStep } from "./replace_step.cp";
import { Step } from "./step.cp";
const std = @import("std");

pub struct WrapperSpec {
    pub type_name: []const u8 = "",
    pub attrs: Attrs? = null,
}

pub fn canSplit(
    allocator: std.mem.Allocator,
    schema: *const Schema,
    doc: *const Node,
    pos: usize,
    depth: usize,
    types_after: ([]const WrapperSpec)?,
): !bool {
    let rp = ResolvedPos.resolve(allocator, doc, pos) catch return false;
    defer rp.deinit(allocator);
    if (rp.depth < depth) return false;
    const base_depth = rp.depth - depth;
    const parent = rp.node(@as(i32, @intCast(base_depth)));
    const parent_nt = schema.nodeType(parent.type_name) orelse return false;
    if (parent_nt.isolating) return false;

    const child_node = rp.node(@as(i32, @intCast(base_depth + 1)));
    let after_name: []const u8 = child_node.type_name;
    if (ta := types_after) {
        if (ta.len > 0 && ta[0].type_name.len > 0) {
            after_name = ta[0].type_name;
        }
    }
    const idx = rp.indexAfter(@as(i32, @intCast(base_depth)));
    return parent.canReplaceWith(schema, idx, idx, after_name, null);
}

pub fn canJoin(allocator: std.mem.Allocator, schema: *const Schema, doc: *const Node, pos: usize): !bool {
    let rp = ResolvedPos.resolve(allocator, doc, pos) catch return false;
    defer rp.deinit(allocator);
    const idx = rp.index(null);
    if (idx == 0 || idx >= rp.parent().childCount()) return false;
    const before = rp.parent().maybeChild(idx - 1) orelse return false;
    const after = rp.parent().maybeChild(idx) orelse return false;
    if (before.isText() || after.isText() || before.isLeaf() || after.isLeaf()) return false;
    return before.canAppend(schema, after.*);
}

pub fn joinPoint(allocator: std.mem.Allocator, schema: *const Schema, doc: *const Node, pos: usize, dir: i32): !usize? {
    let rp = ResolvedPos.resolve(allocator, doc, pos) catch return null;
    defer rp.deinit(allocator);
    let d = rp.depth;
    while (true) {
        let p: usize = 0;
        let ok = false;
        if (d == rp.depth) {
            p = pos;
            ok = true;
        } else if (dir < 0) {
            const bp_opt: usize? = rp.before(@as(i32, @intCast(d + 1))) catch null;
            if (bp := bp_opt) {
                p = bp;
                ok = true;
            }
        } else {
            const ap_opt: usize? = rp.after(@as(i32, @intCast(d + 1))) catch null;
            if (ap := ap_opt) {
                p = ap;
                ok = true;
            }
        }
        if (ok && try canJoin(allocator, schema, doc, p)) {
            return p;
        }
        if (d == 0) break;
        d -= 1;
    }
    return null;
}

pub fn insertPoint(allocator: std.mem.Allocator, schema: *const Schema, doc: *const Node, pos: usize, node_type_name: []const u8): !usize? {
    let rp = ResolvedPos.resolve(allocator, doc, pos) catch return null;
    defer rp.deinit(allocator);
    if (rp.parent().canReplaceWith(schema, rp.index(null), rp.index(null), node_type_name, null)) {
        return pos;
    }
    if (rp.parent_offset == 0) {
        let d = rp.depth;
        while (d > 0) {
            const idx = rp.index(@as(i32, @intCast(d - 1)));
            if (rp.node(@as(i32, @intCast(d - 1))).canReplaceWith(schema, idx, idx, node_type_name, null)) {
                return rp.before(@as(i32, @intCast(d))) catch null;
            }
            if (idx > 0) break;
            d -= 1;
        }
    }
    if (rp.parent_offset == rp.parent().content.size) {
        let d = rp.depth;
        while (d > 0) {
            const idx = rp.indexAfter(@as(i32, @intCast(d - 1)));
            if (rp.node(@as(i32, @intCast(d - 1))).canReplaceWith(schema, idx, idx, node_type_name, null)) {
                return rp.after(@as(i32, @intCast(d))) catch null;
            }
            if (idx < rp.node(@as(i32, @intCast(d - 1))).childCount()) break;
            d -= 1;
        }
    }
    return null;
}

pub fn dropPoint(allocator: std.mem.Allocator, schema: *const Schema, doc: *const Node, pos: usize, slice: Slice): !usize? {
    const first = slice.content.firstChild() orelse return pos;
    return try insertPoint(allocator, schema, doc, pos, first.type_name);
}

pub fn liftTarget(schema: *const Schema, range: NodeRange): usize? {
    if (range.depth == 0) return null;
    const parent = range.parent;
    const parent_nt = schema.nodeType(parent.type_name) orelse return null;
    if (parent_nt.isolating) return null;
    return range.depth - 1;
}

pub fn findWrapping(
    allocator: std.mem.Allocator,
    schema: *const Schema,
    range: NodeRange,
    node_type_name: []const u8,
    attrs: Attrs?,
): !([]WrapperSpec)? {
    const nt = schema.nodeType(node_type_name) orelse return null;
    // Check if parent accepts node_type_name at range
    if (!range.parent.canReplaceWith(schema, range.start_index, range.end_index, node_type_name, null)) {
        return null;
    }
    // Check if node_type_name accepts the children in range
    let m = nt.contentMatch();
    let idx: usize = range.start_index;
    while (idx < range.end_index) {
        const ch = range.parent.maybeChild(idx) orelse return null;
        m = m.matchType(ch.type_name) orelse return null;
        idx += 1;
    }
    if (!m.validEnd()) return null;
    let res = try unsafe { allocator.alloc(WrapperSpec, 1) };
    res[0] = WrapperSpec{ type_name: node_type_name, attrs: attrs };
    return res;
}

pub fn replaceStep(
    allocator: std.mem.Allocator,
    doc: *const Node,
    from_pos: usize,
    to_pos: usize,
    slice: Slice,
): !Step? {
    if (from_pos == to_pos && slice.size() == 0) return null;
    if (from_pos > to_pos || to_pos > doc.content.size) return null;
    const rs = try ReplaceStep.init(allocator, from_pos, to_pos, slice, false);
    return Step.fromReplace(rs);
}
