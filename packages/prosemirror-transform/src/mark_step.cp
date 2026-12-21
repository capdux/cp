import { Node, Fragment, Slice, Mark, Schema, ResolvedPos, freeMarkSet, sliceNode, replaceNode } from "../../prosemirror-model/src/index.cp";
import { StepMap, Mapping } from "./map.cp";
import { StepResult } from "./replace_step.cp";
const std = @import("std");

import { ManagedVec } from "cap:col";

fn mapFragmentAddMark(allocator: std.mem.Allocator, frag: Fragment, mark: Mark): !Fragment {
    let out = ManagedVec<Node>.init(allocator);
    defer {
        for (i of 0..out.items.len) out.items[@as(usize, @intCast(i))].deinit(allocator);
        out.deinit();
    }
    for (ch of frag.content) {
        if (ch.isInline()) {
            const next_marks = try mark.addToSet(allocator, ch.marks);
            defer freeMarkSet(allocator, next_marks);
            try out.push(try ch.mark(allocator, next_marks));
        } else if (!ch.isLeaf()) {
            let mapped_inner = try mapFragmentAddMark(allocator, ch.content, mark);
            defer mapped_inner.deinit(allocator);
            try out.push(try ch.copy(allocator, mapped_inner));
        } else {
            try out.push(try ch.clone(allocator));
        }
    }
    return try Fragment.fromSlice(allocator, out.items);
}

fn mapFragmentRemoveMark(allocator: std.mem.Allocator, frag: Fragment, mark: Mark): !Fragment {
    let out = ManagedVec<Node>.init(allocator);
    defer {
        for (i of 0..out.items.len) out.items[@as(usize, @intCast(i))].deinit(allocator);
        out.deinit();
    }
    for (ch of frag.content) {
        if (ch.isInline()) {
            const next_marks = try mark.removeFromSet(allocator, ch.marks);
            defer freeMarkSet(allocator, next_marks);
            try out.push(try ch.mark(allocator, next_marks));
        } else if (!ch.isLeaf()) {
            let mapped_inner = try mapFragmentRemoveMark(allocator, ch.content, mark);
            defer mapped_inner.deinit(allocator);
            try out.push(try ch.copy(allocator, mapped_inner));
        } else {
            try out.push(try ch.clone(allocator));
        }
    }
    return try Fragment.fromSlice(allocator, out.items);
}

pub struct AddMarkStep {
    pub from_pos: usize = 0,
    pub to_pos: usize = 0,
    pub mark: Mark = Mark{},

    pub static fn init(allocator: std.mem.Allocator, from_pos: usize, to_pos: usize, mark: Mark): !AddMarkStep {
        return AddMarkStep{
            from_pos: from_pos,
            to_pos: to_pos,
            mark: try mark.clone(allocator),
        };
    }

    pub fn clone(allocator: std.mem.Allocator): !AddMarkStep {
        return try AddMarkStep.init(allocator, _.from_pos, _.to_pos, _.mark);
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.mark.deinit(allocator);
    }

    pub fn apply(allocator: std.mem.Allocator, doc: *const Node): !StepResult {
        let old_slice = sliceNode(allocator, doc, _.from_pos, _.to_pos, false) catch {
            return try StepResult.fail(allocator, "Invalid range for AddMarkStep");
        };
        defer old_slice.deinit(allocator);
        let mapped_frag = try mapFragmentAddMark(allocator, old_slice.content, _.mark);
        defer mapped_frag.deinit(allocator);
        let new_slice = try Slice.init(allocator, mapped_frag, old_slice.open_start, old_slice.open_end);
        defer new_slice.deinit(allocator);
        return try StepResult.fromReplace(allocator, doc, _.from_pos, _.to_pos, new_slice);
    }

    pub fn invert(allocator: std.mem.Allocator): !RemoveMarkStep {
        return try RemoveMarkStep.init(allocator, _.from_pos, _.to_pos, _.mark);
    }

    pub fn map(allocator: std.mem.Allocator, mapping: *const Mapping): !AddMarkStep? {
        const f = mapping.mapResult(_.from_pos, 1);
        const t = mapping.mapResult(_.to_pos, -1);
        if ((f.deleted() && t.deleted()) || f.pos >= t.pos) return null;
        return try AddMarkStep.init(allocator, f.pos, t.pos, _.mark);
    }

    pub fn merge(allocator: std.mem.Allocator, other: *const AddMarkStep): !AddMarkStep? {
        if (other.mark.eq(_.mark) && _.from_pos <= other.to_pos && _.to_pos >= other.from_pos) {
            const mn = if (_.from_pos < other.from_pos) _.from_pos else other.from_pos;
            const mx = if (_.to_pos > other.to_pos) _.to_pos else other.to_pos;
            return try AddMarkStep.init(allocator, mn, mx, _.mark);
        }
        return null;
    }

    pub fn toJson(allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(allocator);
        const head = try std.fmt.allocPrint(allocator, "{{\"stepType\":\"addMark\",\"from\":{d},\"to\":{d},\"mark\":", .{ _.from_pos, _.to_pos });
        defer { unsafe { allocator.free(head); } }
        try out.appendSlice(allocator, head);
        try _.mark.writeJson(allocator, &out);
        try out.append(allocator, '}');
        return try out.toOwnedSlice(allocator);
    }
}

pub struct RemoveMarkStep {
    pub from_pos: usize = 0,
    pub to_pos: usize = 0,
    pub mark: Mark = Mark{},

    pub static fn init(allocator: std.mem.Allocator, from_pos: usize, to_pos: usize, mark: Mark): !RemoveMarkStep {
        return RemoveMarkStep{
            from_pos: from_pos,
            to_pos: to_pos,
            mark: try mark.clone(allocator),
        };
    }

    pub fn clone(allocator: std.mem.Allocator): !RemoveMarkStep {
        return try RemoveMarkStep.init(allocator, _.from_pos, _.to_pos, _.mark);
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.mark.deinit(allocator);
    }

    pub fn apply(allocator: std.mem.Allocator, doc: *const Node): !StepResult {
        let old_slice = sliceNode(allocator, doc, _.from_pos, _.to_pos, false) catch {
            return try StepResult.fail(allocator, "Invalid range for RemoveMarkStep");
        };
        defer old_slice.deinit(allocator);
        let mapped_frag = try mapFragmentRemoveMark(allocator, old_slice.content, _.mark);
        defer mapped_frag.deinit(allocator);
        let new_slice = try Slice.init(allocator, mapped_frag, old_slice.open_start, old_slice.open_end);
        defer new_slice.deinit(allocator);
        return try StepResult.fromReplace(allocator, doc, _.from_pos, _.to_pos, new_slice);
    }

    pub fn invert(allocator: std.mem.Allocator): !AddMarkStep {
        return try AddMarkStep.init(allocator, _.from_pos, _.to_pos, _.mark);
    }

    pub fn map(allocator: std.mem.Allocator, mapping: *const Mapping): !RemoveMarkStep? {
        const f = mapping.mapResult(_.from_pos, 1);
        const t = mapping.mapResult(_.to_pos, -1);
        if ((f.deleted() && t.deleted()) || f.pos >= t.pos) return null;
        return try RemoveMarkStep.init(allocator, f.pos, t.pos, _.mark);
    }

    pub fn merge(allocator: std.mem.Allocator, other: *const RemoveMarkStep): !RemoveMarkStep? {
        if (other.mark.eq(_.mark) && _.from_pos <= other.to_pos && _.to_pos >= other.from_pos) {
            const mn = if (_.from_pos < other.from_pos) _.from_pos else other.from_pos;
            const mx = if (_.to_pos > other.to_pos) _.to_pos else other.to_pos;
            return try RemoveMarkStep.init(allocator, mn, mx, _.mark);
        }
        return null;
    }

    pub fn toJson(allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(allocator);
        const head = try std.fmt.allocPrint(allocator, "{{\"stepType\":\"removeMark\",\"from\":{d},\"to\":{d},\"mark\":", .{ _.from_pos, _.to_pos });
        defer { unsafe { allocator.free(head); } }
        try out.appendSlice(allocator, head);
        try _.mark.writeJson(allocator, &out);
        try out.append(allocator, '}');
        return try out.toOwnedSlice(allocator);
    }
}

pub struct AddNodeMarkStep {
    pub pos: usize = 0,
    pub mark: Mark = Mark{},

    pub static fn init(allocator: std.mem.Allocator, pos: usize, mark: Mark): !AddNodeMarkStep {
        return AddNodeMarkStep{ pos: pos, mark: try mark.clone(allocator) };
    }

    pub fn clone(allocator: std.mem.Allocator): !AddNodeMarkStep {
        return try AddNodeMarkStep.init(allocator, _.pos, _.mark);
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.mark.deinit(allocator);
    }

    pub fn apply(allocator: std.mem.Allocator, doc: *const Node): !StepResult {
        const target = doc.nodeAt(_.pos) orelse return try StepResult.fail(allocator, "No node at mark step position");
        const next_marks = try _.mark.addToSet(allocator, target.marks);
        defer freeMarkSet(allocator, next_marks);
        let updated = try target.mark(allocator, next_marks);
        defer updated.deinit(allocator);
        const arr: [1]Node = [updated];
        let frag = try Fragment.fromSlice(allocator, &arr);
        defer frag.deinit(allocator);
        let sl = try Slice.init(allocator, frag, 0, 0);
        defer sl.deinit(allocator);
        return try StepResult.fromReplace(allocator, doc, _.pos, _.pos + target.nodeSize(), sl);
    }

    pub fn invert(allocator: std.mem.Allocator): !RemoveNodeMarkStep {
        return try RemoveNodeMarkStep.init(allocator, _.pos, _.mark);
    }

    pub fn map(allocator: std.mem.Allocator, mapping: *const Mapping): !AddNodeMarkStep? {
        const res = mapping.mapResult(_.pos, 1);
        if (res.deletedAfter()) return null;
        return try AddNodeMarkStep.init(allocator, res.pos, _.mark);
    }

    pub fn toJson(allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(allocator);
        const head = try std.fmt.allocPrint(allocator, "{{\"stepType\":\"addNodeMark\",\"pos\":{d},\"mark\":", .{_.pos});
        defer { unsafe { allocator.free(head); } }
        try out.appendSlice(allocator, head);
        try _.mark.writeJson(allocator, &out);
        try out.append(allocator, '}');
        return try out.toOwnedSlice(allocator);
    }
}

pub struct RemoveNodeMarkStep {
    pub pos: usize = 0,
    pub mark: Mark = Mark{},

    pub static fn init(allocator: std.mem.Allocator, pos: usize, mark: Mark): !RemoveNodeMarkStep {
        return RemoveNodeMarkStep{ pos: pos, mark: try mark.clone(allocator) };
    }

    pub fn clone(allocator: std.mem.Allocator): !RemoveNodeMarkStep {
        return try RemoveNodeMarkStep.init(allocator, _.pos, _.mark);
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.mark.deinit(allocator);
    }

    pub fn apply(allocator: std.mem.Allocator, doc: *const Node): !StepResult {
        const target = doc.nodeAt(_.pos) orelse return try StepResult.fail(allocator, "No node at mark step position");
        const next_marks = try _.mark.removeFromSet(allocator, target.marks);
        defer freeMarkSet(allocator, next_marks);
        let updated = try target.mark(allocator, next_marks);
        defer updated.deinit(allocator);
        const arr: [1]Node = [updated];
        let frag = try Fragment.fromSlice(allocator, &arr);
        defer frag.deinit(allocator);
        let sl = try Slice.init(allocator, frag, 0, 0);
        defer sl.deinit(allocator);
        return try StepResult.fromReplace(allocator, doc, _.pos, _.pos + target.nodeSize(), sl);
    }

    pub fn invert(allocator: std.mem.Allocator): !AddNodeMarkStep {
        return try AddNodeMarkStep.init(allocator, _.pos, _.mark);
    }

    pub fn map(allocator: std.mem.Allocator, mapping: *const Mapping): !RemoveNodeMarkStep? {
        const res = mapping.mapResult(_.pos, 1);
        if (res.deletedAfter()) return null;
        return try RemoveNodeMarkStep.init(allocator, res.pos, _.mark);
    }

    pub fn toJson(allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(allocator);
        const head = try std.fmt.allocPrint(allocator, "{{\"stepType\":\"removeNodeMark\",\"pos\":{d},\"mark\":", .{_.pos});
        defer { unsafe { allocator.free(head); } }
        try out.appendSlice(allocator, head);
        try _.mark.writeJson(allocator, &out);
        try out.append(allocator, '}');
        return try out.toOwnedSlice(allocator);
    }
}
