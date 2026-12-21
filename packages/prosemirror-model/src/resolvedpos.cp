import { ModelError } from "./attrs.cp";
import { Mark, cloneMarkSet } from "./mark.cp";
import { Node, Fragment } from "./node.cp";
const std = @import("std");

pub struct PathStep {
    pub node: *const Node,
    pub index: usize = 0,
    pub offset: usize = 0,
}

pub struct ResolvedPos {
    pub pos: usize = 0,
    pub path: []PathStep = [],
    pub parent_offset: usize = 0,
    pub depth: usize = 0,

    pub static fn resolve(allocator: std.mem.Allocator, root_doc: *const Node, pos: usize): !ResolvedPos {
        if (pos > root_doc.content.size) return ModelError.InvalidRange;
        let path = std.ArrayList(PathStep).empty;
        errdefer path.deinit(allocator);
        let cur: *const Node = root_doc;
        let cur_start: usize = 0;
        let parent_offset: usize = pos;

        while (true) {
            const found = cur.content.findIndex(parent_offset, -1);
            const rem = parent_offset - found.offset;
            try path.append(allocator, PathStep{
                node: cur,
                index: found.index,
                offset: cur_start + found.offset,
            });
            if (rem == 0) break;
            const ch = cur.content.maybeChild(found.index) orelse break;
            if (ch.isText() || ch.isLeaf()) break;
            cur = ch;
            cur_start = cur_start + found.offset + 1;
            parent_offset = rem - 1;
        }

        const owned = try path.toOwnedSlice(allocator);
        return ResolvedPos{
            pos: pos,
            path: owned,
            parent_offset: parent_offset,
            depth: if (owned.len > 0) owned.len - 1 else 0,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.path.len > 0) unsafe { allocator.free(_.path); }
        _.path = [];
        _.depth = 0;
    }

    pub fn clone(allocator: std.mem.Allocator): !ResolvedPos {
        const p = try unsafe { allocator.dupe(PathStep, _.path) };
        return ResolvedPos{
            pos: _.pos,
            path: p,
            parent_offset: _.parent_offset,
            depth: _.depth,
        };
    }

    pub fn resolveDepth(val: i32?): usize {
        if (val == null) return _.depth;
        const v = val.?;
        if (v < 0) {
            const abs_v = @as(usize, @intCast(-v));
            return if (abs_v >= _.depth) 0 else _.depth - abs_v;
        }
        const uv = @as(usize, @intCast(v));
        return if (uv > _.depth) _.depth else uv;
    }

    pub fn parent(): *const Node {
        return _.path[_.depth].node;
    }

    pub fn doc(): *const Node {
        return _.path[0].node;
    }

    pub fn node(depth_opt: i32?): *const Node {
        return _.path[_.resolveDepth(depth_opt)].node;
    }

    pub fn index(depth_opt: i32?): usize {
        return _.path[_.resolveDepth(depth_opt)].index;
    }

    pub fn indexAfter(depth_opt: i32?): usize {
        const d = _.resolveDepth(depth_opt);
        return _.index(@as(i32, @intCast(d))) + (if (d == _.depth && _.textOffset() == 0) @as(usize, 0) else @as(usize, 1));
    }

    pub fn start(depth_opt: i32?): usize {
        const d = _.resolveDepth(depth_opt);
        if (d == 0) return 0;
        return _.path[d - 1].offset + 1;
    }

    pub fn end(depth_opt: i32?): usize {
        const d = _.resolveDepth(depth_opt);
        return _.start(@as(i32, @intCast(d))) + _.path[d].node.content.size;
    }

    pub fn before(depth_opt: i32?): !usize {
        const d = _.resolveDepth(depth_opt);
        if (d == 0) return ModelError.InvalidRange;
        return _.path[d - 1].offset;
    }

    pub fn after(depth_opt: i32?): !usize {
        const d = _.resolveDepth(depth_opt);
        if (d == 0) return ModelError.InvalidRange;
        return _.path[d - 1].offset + _.path[d].node.nodeSize();
    }

    pub fn textOffset(): usize {
        return _.pos - _.path[_.depth].offset;
    }

    pub fn nodeAfter(): (*const Node)? {
        const p = _.parent();
        const idx = _.index(null);
        if (idx >= p.childCount()) return null;
        return p.maybeChild(idx);
    }

    pub fn nodeBefore(): (*const Node)? {
        const idx = _.index(null);
        const d_off = _.textOffset();
        if (d_off > 0) return _.parent().maybeChild(idx);
        if (idx == 0) return null;
        return _.parent().maybeChild(idx - 1);
    }

    pub fn posAtIndex(idx: usize, depth_opt: i32?): usize {
        const d = _.resolveDepth(depth_opt);
        const n = _.path[d].node;
        let pos = _.start(@as(i32, @intCast(d)));
        let i: usize = 0;
        while (i < idx && i < n.childCount()) {
            pos += n.content.content[i].nodeSize();
            i += 1;
        }
        return pos;
    }

    pub fn marks(allocator: std.mem.Allocator): ![]Mark {
        const p = _.parent();
        const idx = _.index(null);
        if (p.content.size == 0) return try unsafe { allocator.alloc(Mark, 0) };
        if (_.textOffset() > 0) {
            if (ch := p.maybeChild(idx)) {
                return try cloneMarkSet(allocator, ch.marks);
            }
        }
        if (idx > 0) {
            if (prev := p.maybeChild(idx - 1)) {
                return try cloneMarkSet(allocator, prev.marks);
            }
        }
        if (next := p.maybeChild(idx)) {
            return try cloneMarkSet(allocator, next.marks);
        }
        return try unsafe { allocator.alloc(Mark, 0) };
    }

    pub fn sharedDepth(other_pos: usize): usize {
        let d = _.depth;
        while (d > 0) {
            if (_.start(@as(i32, @intCast(d))) <= other_pos && _.end(@as(i32, @intCast(d))) >= other_pos) {
                return d;
            }
            d -= 1;
        }
        return 0;
    }

    pub fn sameParent(other: ResolvedPos): bool {
        return _.pos - _.parent_offset == other.pos - other.parent_offset;
    }

    pub fn blockRange(other: ResolvedPos): NodeRange? {
        if (other.pos < _.pos) return other.blockRange(ResolvedPos{ pos: _.pos, path: _.path, parent_offset: _.parent_offset, depth: _.depth });
        let d = _.sharedDepth(other.pos);
        if (_.parent().inline_content && d == _.depth && d > 0) {
            d -= 1;
        }
        return NodeRange{
            from_pos: _.pos,
            to_pos: other.pos,
            depth: d,
            parent: _.path[d].node,
            start_index: _.index(@as(i32, @intCast(d))),
            end_index: other.indexAfter(@as(i32, @intCast(d))),
            start_pos: _.posAtIndex(_.index(@as(i32, @intCast(d))), @as(i32, @intCast(d))),
            end_pos: other.posAtIndex(other.indexAfter(@as(i32, @intCast(d))), @as(i32, @intCast(d))),
        };
    }

    pub fn min(other: ResolvedPos): ResolvedPos {
        return if (other.pos < _.pos) other else _;
    }

    pub fn max(other: ResolvedPos): ResolvedPos {
        return if (other.pos > _.pos) other else _;
    }
}

pub struct NodeRange {
    pub from_pos: usize = 0,
    pub to_pos: usize = 0,
    pub depth: usize = 0,
    pub parent: *const Node,
    pub start_index: usize = 0,
    pub end_index: usize = 0,
    pub start_pos: usize = 0,
    pub end_pos: usize = 0,

    pub fn start(): usize { return _.start_pos; }
    pub fn end(): usize { return _.end_pos; }
    pub fn startIndex(): usize { return _.start_index; }
    pub fn endIndex(): usize { return _.end_index; }
}

pub fn resolvePos(allocator: std.mem.Allocator, doc: *const Node, pos: usize): !ResolvedPos {
    return try ResolvedPos.resolve(allocator, doc, pos);
}
