import { Node, Fragment, Slice, Mark, Schema, Attrs, AttrValue, ResolvedPos, NodeRange } from "../../prosemirror-model/src/index.cp";
import { TransformError, StepMap, Mapping } from "./map.cp";
import { StepResult, ReplaceStep, ReplaceAroundStep } from "./replace_step.cp";
import { AddMarkStep, RemoveMarkStep, AddNodeMarkStep, RemoveNodeMarkStep } from "./mark_step.cp";
import { AttrStep, DocAttrStep } from "./attr_step.cp";
import { Step } from "./step.cp";
import { WrapperSpec, canSplit, canJoin } from "./structure.cp";
const std = @import("std");

pub struct Transform {
    pub schema: *const Schema,
    pub doc: Node,
    pub steps: std.ArrayList(Step) = std.ArrayList(Step).empty,
    pub docs: std.ArrayList(Node) = std.ArrayList(Node).empty,
    pub mapping: Mapping = Mapping.init(),

    pub static fn init(allocator: std.mem.Allocator, schema: *const Schema, doc: Node): !Transform {
        return Transform{
            schema: schema,
            doc: try doc.clone(allocator),
            steps: std.ArrayList(Step).empty,
            docs: std.ArrayList(Node).empty,
            mapping: Mapping.init(),
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.doc.deinit(allocator);
        for (i of 0.._.steps.items.len) {
            _.steps.items[@as(usize, @intCast(i))].deinit(allocator);
        }
        _.steps.deinit(allocator);
        for (i of 0.._.docs.items.len) {
            _.docs.items[@as(usize, @intCast(i))].deinit(allocator);
        }
        _.docs.deinit(allocator);
        _.mapping.deinit(allocator);
    }

    pub fn before(*_): *const Node {
        const items = _.docs.items;
        if (items.len > 0) return &items[0];
        return &_.doc;
    }

    pub fn docChanged(): bool {
        return _.steps.items.len > 0;
    }

    pub fn step(*_, allocator: std.mem.Allocator, s: Step): !void {
        let res = try _.maybeStep(allocator, s);
        defer res.deinit(allocator);
        if (!res.isOk()) return TransformError.InvalidStep;
    }

    pub fn maybeStep(*_, allocator: std.mem.Allocator, s: Step): !StepResult {
        let res = try s.apply(allocator, &_.doc);
        if (new_doc := res.doc) {
            try _.addStep(allocator, s, try new_doc.clone(allocator));
        }
        return res;
    }

    fn addStep(*_, allocator: std.mem.Allocator, s: Step, new_doc: Node): !void {
        try _.docs.append(allocator, _.doc);
        _.doc = new_doc;
        let sm = try s.getMap(allocator);
        defer sm.deinit(allocator);
        try _.mapping.appendMap(allocator, sm, null);
        try _.steps.append(allocator, try s.clone(allocator));
    }

    pub fn replace(*_, allocator: std.mem.Allocator, from_pos: usize, to_pos: usize, slice: Slice): !void {
        if (from_pos == to_pos && slice.size() == 0) return;
        let rs = try ReplaceStep.init(allocator, from_pos, to_pos, slice, false);
        defer rs.deinit(allocator);
        try _.step(allocator, Step.fromReplace(rs));
    }

    pub fn replaceWith(*_, allocator: std.mem.Allocator, from_pos: usize, to_pos: usize, content: Fragment): !void {
        let sl = try Slice.init(allocator, content, 0, 0);
        defer sl.deinit(allocator);
        try _.replace(allocator, from_pos, to_pos, sl);
    }

    pub fn deleteRange(*_, allocator: std.mem.Allocator, from_pos: usize, to_pos: usize): !void {
        if (from_pos >= to_pos) return;
        try _.replace(allocator, from_pos, to_pos, Slice.empty());
    }

    pub fn insert(*_, allocator: std.mem.Allocator, pos: usize, content: Fragment): !void {
        try _.replaceWith(allocator, pos, pos, content);
    }

    pub fn insertNode(*_, allocator: std.mem.Allocator, pos: usize, node: Node): !void {
        const arr: [1]Node = [node];
        let frag = try Fragment.fromSlice(allocator, &arr);
        defer frag.deinit(allocator);
        try _.insert(allocator, pos, frag);
    }

    pub fn insertText(*_, allocator: std.mem.Allocator, text: []const u8, from_pos: usize, to_pos_opt: usize?): !void {
        const to_pos = to_pos_opt orelse from_pos;
        if (text.len == 0) {
            if (to_pos > from_pos) try _.deleteRange(allocator, from_pos, to_pos);
            return;
        }
        let tn = try Node.createText(allocator, text, null);
        defer tn.deinit(allocator);
        const arr: [1]Node = [tn];
        let frag = try Fragment.fromSlice(allocator, &arr);
        defer frag.deinit(allocator);
        try _.replaceWith(allocator, from_pos, to_pos, frag);
    }

    pub fn addMark(*_, allocator: std.mem.Allocator, from_pos: usize, to_pos: usize, mark: Mark): !void {
        if (from_pos >= to_pos) return;
        let ams = try AddMarkStep.init(allocator, from_pos, to_pos, mark);
        defer ams.deinit(allocator);
        try _.step(allocator, Step.fromAddMark(ams));
    }

    pub fn removeMark(*_, allocator: std.mem.Allocator, from_pos: usize, to_pos: usize, mark: Mark): !void {
        if (from_pos >= to_pos) return;
        let rms = try RemoveMarkStep.init(allocator, from_pos, to_pos, mark);
        defer rms.deinit(allocator);
        try _.step(allocator, Step.fromRemoveMark(rms));
    }

    pub fn addNodeMark(*_, allocator: std.mem.Allocator, pos: usize, mark: Mark): !void {
        let anm = try AddNodeMarkStep.init(allocator, pos, mark);
        defer anm.deinit(allocator);
        try _.step(allocator, Step.fromAddNodeMark(anm));
    }

    pub fn removeNodeMark(*_, allocator: std.mem.Allocator, pos: usize, mark: Mark): !void {
        let rnm = try RemoveNodeMarkStep.init(allocator, pos, mark);
        defer rnm.deinit(allocator);
        try _.step(allocator, Step.fromRemoveNodeMark(rnm));
    }

    pub fn setNodeAttribute(*_, allocator: std.mem.Allocator, pos: usize, attr: []const u8, value: AttrValue): !void {
        let ast = try AttrStep.init(allocator, pos, attr, value);
        defer ast.deinit(allocator);
        try _.step(allocator, Step.fromAttr(ast));
    }

    pub fn setDocAttribute(*_, allocator: std.mem.Allocator, attr: []const u8, value: AttrValue): !void {
        let dast = try DocAttrStep.init(allocator, attr, value);
        defer dast.deinit(allocator);
        try _.step(allocator, Step.fromDocAttr(dast));
    }

    pub fn setNodeMarkup(
        *_,
        allocator: std.mem.Allocator,
        pos: usize,
        type_name_opt: ([]const u8)?,
        attrs_opt: Attrs?,
    ): !void {
        const target = _.doc.nodeAt(pos) orelse return TransformError.InvalidPosition;
        const next_type = type_name_opt orelse target.type_name;
        const next_attrs = attrs_opt orelse target.attrs;
        let updated = try Node.create(allocator, _.schema, next_type, next_attrs, target.content, target.marks);
        defer updated.deinit(allocator);
        const arr: [1]Node = [updated];
        let frag = try Fragment.fromSlice(allocator, &arr);
        defer frag.deinit(allocator);
        try _.replaceWith(allocator, pos, pos + target.nodeSize(), frag);
    }

    pub fn setBlockType(
        *_,
        allocator: std.mem.Allocator,
        from_pos: usize,
        to_pos: usize,
        type_name: []const u8,
        attrs_opt: Attrs?,
    ): !void {
        let rp = try ResolvedPos.resolve(allocator, &_.doc, from_pos);
        defer rp.deinit(allocator);
        if (rp.depth == 0) return;
        const block_pos = try rp.before(1);
        const target = _.doc.nodeAt(block_pos) orelse return;
        if (block_pos <= to_pos && target.isTextblock()) {
            try _.setNodeMarkup(allocator, block_pos, type_name, attrs_opt);
        }
    }

    pub fn split(
        *_,
        allocator: std.mem.Allocator,
        pos: usize,
        depth: usize,
        types_after: ([]const WrapperSpec)?,
    ): !void {
        let rp = try ResolvedPos.resolve(allocator, &_.doc, pos);
        defer rp.deinit(allocator);
        if (rp.depth < depth) return TransformError.CannotSplit;
        const d = if (depth == 0) @as(usize, 1) else depth;
        const target_depth = rp.depth - d + 1;
        const before_node = rp.node(@as(i32, @intCast(target_depth)));
        let after_name: []const u8 = before_node.type_name;
        let after_attrs: Attrs? = before_node.attrs;
        if (ta := types_after) {
            if (ta.len > 0 && ta[0].type_name.len > 0) {
                after_name = ta[0].type_name;
                after_attrs = ta[0].attrs;
            }
        }
        let n1 = try Node.create(allocator, _.schema, before_node.type_name, before_node.attrs, Fragment.empty(), before_node.marks);
        defer n1.deinit(allocator);
        let n2 = try Node.create(allocator, _.schema, after_name, after_attrs, Fragment.empty(), before_node.marks);
        defer n2.deinit(allocator);
        const pair: [2]Node = [n1, n2];
        let frag = try Fragment.fromSlice(allocator, &pair);
        defer frag.deinit(allocator);
        let sl = try Slice.init(allocator, frag, 1, 1);
        defer sl.deinit(allocator);
        let rs = try ReplaceStep.init(allocator, pos, pos, sl, true);
        defer rs.deinit(allocator);
        try _.step(allocator, Step.fromReplace(rs));
    }

    pub fn join(*_, allocator: std.mem.Allocator, pos: usize, depth: usize): !void {
        const d = if (depth == 0) @as(usize, 1) else depth;
        if (pos < d || pos + d > _.doc.content.size) return TransformError.CannotJoin;
        let rs = try ReplaceStep.init(allocator, pos - d, pos + d, Slice.empty(), true);
        defer rs.deinit(allocator);
        try _.step(allocator, Step.fromReplace(rs));
    }

    pub fn wrap(*_, allocator: std.mem.Allocator, range: NodeRange, wrappers: []const WrapperSpec): !void {
        if (wrappers.len == 0) return;
        let inner = try _.doc.content.cut(allocator, range.start(), range.end());
        defer inner.deinit(allocator);
        let i = wrappers.len;
        while (i > 0) {
            i -= 1;
            const w = wrappers[i];
            let wrapped_node = try Node.create(allocator, _.schema, w.type_name, w.attrs, inner, null);
            defer wrapped_node.deinit(allocator);
            const arr: [1]Node = [wrapped_node];
            let next_frag = try Fragment.fromSlice(allocator, &arr);
            inner.deinit(allocator);
            inner = next_frag;
        }
        try _.replaceWith(allocator, range.start(), range.end(), inner);
    }

    pub fn lift(*_, allocator: std.mem.Allocator, range: NodeRange, target_depth: usize): !void {
        if (target_depth >= range.depth) return TransformError.CannotLift;
        let r_start = try ResolvedPos.resolve(allocator, &_.doc, range.start());
        defer r_start.deinit(allocator);
        const wrapper_before = try r_start.before(@as(i32, @intCast(range.depth)));
        const wrapper_after = try r_start.after(@as(i32, @intCast(range.depth)));
        const parent_start = r_start.start(@as(i32, @intCast(range.depth)));
        let inner = try range.parent.content.cut(allocator, range.start() - parent_start, range.end() - parent_start);
        defer inner.deinit(allocator);
        try _.replaceWith(allocator, wrapper_before, wrapper_after, inner);
    }
}
