import { ModelError } from "./attrs.cp";
import { Node, Fragment } from "./node.cp";
import { ResolvedPos } from "./resolvedpos.cp";
const std = @import("std");

import { ManagedVec } from "cap:col";

pub struct Slice {
    pub content: Fragment = Fragment.empty(),
    pub open_start: usize = 0,
    pub open_end: usize = 0,

    pub static fn empty(): Slice {
        return Slice{
            content: Fragment.empty(),
            open_start: 0,
            open_end: 0,
        };
    }

    pub static fn init(allocator: std.mem.Allocator, content: Fragment, open_start: usize, open_end: usize): !Slice {
        return Slice{
            content: try content.clone(allocator),
            open_start: open_start,
            open_end: open_end,
        };
    }

    pub fn clone(allocator: std.mem.Allocator): !Slice {
        return Slice{
            content: try _.content.clone(allocator),
            open_start: _.open_start,
            open_end: _.open_end,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.content.deinit(allocator);
        _.open_start = 0;
        _.open_end = 0;
    }

    pub fn size(): usize {
        const open_total = _.open_start + _.open_end;
        if (_.content.size < open_total) return 0;
        return _.content.size - open_total;
    }

    pub fn eq(other: Slice): bool {
        return _.open_start == other.open_start &&
            _.open_end == other.open_end &&
            _.content.eq(other.content);
    }

    pub static fn maxOpen(allocator: std.mem.Allocator, fragment: Fragment, open_isolating: bool): !Slice {
        let open_start: usize = 0;
        let open_end: usize = 0;
        let n = fragment.firstChild();
        while (n != null && !n.?.isLeaf()) {
            * = open_isolating;
            open_start += 1;
            n = n.?.firstChild();
        }
        let m = fragment.lastChild();
        while (m != null && !m.?.isLeaf()) {
            open_end += 1;
            m = m.?.lastChild();
        }
        return try Slice.init(allocator, fragment, open_start, open_end);
    }

    pub fn writeJson(allocator: std.mem.Allocator, out: *std.ArrayList(u8)): !void {
        if (_.content.size == 0) {
            try out.appendSlice(allocator, "null");
            return;
        }
        try out.appendSlice(allocator, "{\"content\":");
        try _.content.writeJson(allocator, out);
        if (_.open_start > 0) {
            const s = try std.fmt.allocPrint(allocator, ",\"openStart\":{d}", .{_.open_start});
            defer { unsafe { allocator.free(s); } }
            try out.appendSlice(allocator, s);
        }
        if (_.open_end > 0) {
            const s = try std.fmt.allocPrint(allocator, ",\"openEnd\":{d}", .{_.open_end});
            defer { unsafe { allocator.free(s); } }
            try out.appendSlice(allocator, s);
        }
        try out.append(allocator, '}');
    }

    pub fn toJson(allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(allocator);
        try _.writeJson(allocator, &out);
        return try out.toOwnedSlice(allocator);
    }
}

pub fn sliceNode(allocator: std.mem.Allocator, doc: *const Node, from_pos: usize, to: usize, include_parents: bool): !Slice {
    if (from_pos == to) return Slice.empty();
    if (from_pos > to || to > doc.content.size) return ModelError.InvalidRange;
    let r_from = try ResolvedPos.resolve(allocator, doc, from_pos);
    defer r_from.deinit(allocator);
    let r_to = try ResolvedPos.resolve(allocator, doc, to);
    defer r_to.deinit(allocator);

    const depth = if (include_parents) @as(usize, 0) else r_from.sharedDepth(to);
    const start = r_from.start(@as(i32, @intCast(depth)));
    const node = r_from.node(@as(i32, @intCast(depth)));
    const content = try node.content.cut(allocator, from_pos - start, to - start);
    return Slice{
        content: content,
        open_start: r_from.depth - depth,
        open_end: r_to.depth - depth,
    };
}

pub fn replaceNode(allocator: std.mem.Allocator, doc: *const Node, from_pos: usize, to: usize, slice: Slice): !Node {
    if (from_pos > to || to > doc.content.size) return ModelError.InvalidRange;
    let r_from = try ResolvedPos.resolve(allocator, doc, from_pos);
    defer r_from.deinit(allocator);
    let r_to = try ResolvedPos.resolve(allocator, doc, to);
    defer r_to.deinit(allocator);
    return try replaceResolved(allocator, &r_from, &r_to, slice);
}

pub fn replaceResolved(allocator: std.mem.Allocator, r_from: *const ResolvedPos, r_to: *const ResolvedPos, slice: Slice): !Node {
    if (slice.open_start > r_from.depth) return ModelError.ReplaceError;
    if (slice.open_end > r_to.depth) return ModelError.ReplaceError;
    const shared = r_from.sharedDepth(r_to.pos);
    const fit_depth = if (r_from.depth >= slice.open_start) r_from.depth - slice.open_start else 0;
    const base_depth = if (fit_depth < shared) fit_depth else shared;
    return try replaceAtDepth(allocator, r_from, r_to, slice, 0, base_depth);
}

fn replaceAtDepth(
    allocator: std.mem.Allocator,
    r_from: *const ResolvedPos,
    r_to: *const ResolvedPos,
    slice: Slice,
    depth: usize,
    target_depth: usize,
): !Node {
    const parent = r_from.node(@as(i32, @intCast(depth)));
    const start = r_from.start(@as(i32, @intCast(depth)));

    if (depth < target_depth) {
        const idx = r_from.index(@as(i32, @intCast(depth)));
        let updated_child = try replaceAtDepth(allocator, r_from, r_to, slice, depth + 1, target_depth);
        defer updated_child.deinit(allocator);
        let new_content = try parent.content.replaceChild(allocator, idx, updated_child);
        defer new_content.deinit(allocator);
        return try parent.copy(allocator, new_content);
    }

    // At target_depth: splice left prefix + slice + right suffix
    const rel_from = r_from.pos - start;
    const rel_to = r_to.pos - start;

    let left_frag = try parent.content.cut(allocator, 0, rel_from);
    defer left_frag.deinit(allocator);
    let right_frag = try parent.content.cut(allocator, rel_to, parent.content.size);
    defer right_frag.deinit(allocator);

    // Handle empty deletion across open block boundaries (e.g. join)
    if (slice.content.size == 0 && slice.open_start == 0 && slice.open_end == 0) {
        const open_l = if (r_from.depth > target_depth) r_from.depth - target_depth else 0;
        const open_r = if (r_to.depth > target_depth) r_to.depth - target_depth else 0;
        const join_d = if (open_l < open_r) open_l else open_r;
        let combined = try joinFragments(allocator, left_frag, right_frag, join_d);
        defer combined.deinit(allocator);
        return try parent.copy(allocator, combined);
    }

    // Handle open slice joining when slice is open at both/either ends
    if (slice.open_start == 0 && slice.open_end == 0) {
        let mid = try left_frag.append(allocator, slice.content);
        defer mid.deinit(allocator);
        let combined = try mid.append(allocator, right_frag);
        defer combined.deinit(allocator);
        return try parent.copy(allocator, combined);
    }

    // Open slice merge: unwrap open_start on left edge and open_end on right edge
    let merged = try joinFragments(allocator, left_frag, slice.content, slice.open_start);
    defer merged.deinit(allocator);
    let final_frag = try joinFragments(allocator, merged, right_frag, slice.open_end);
    defer final_frag.deinit(allocator);
    return try parent.copy(allocator, final_frag);
}

fn joinFragments(allocator: std.mem.Allocator, left: Fragment, right: Fragment, open_depth: usize): !Fragment {
    if (open_depth == 0 || left.childCount() == 0 || right.childCount() == 0) {
        return try left.append(allocator, right);
    }
    const last_left = left.lastChild().?;
    const first_right = right.firstChild().?;
    if (last_left.isLeaf() || first_right.isLeaf()) {
        return try left.append(allocator, right);
    }
    let joined_inner = try joinFragments(allocator, last_left.content, first_right.content, open_depth - 1);
    defer joined_inner.deinit(allocator);
    let joined_node = try last_left.copy(allocator, joined_inner);
    defer joined_node.deinit(allocator);

    let out = ManagedVec<Node>.init(allocator);
    for (i of 0..left.childCount() - 1) {
        try out.push(left.content[@as(usize, @intCast(i))]);
    }
    try out.push(joined_node);
    for (i of 1..right.childCount()) {
        try out.push(right.content[@as(usize, @intCast(i))]);
    }
    return try Fragment.fromSlice(allocator, out.items);
}
