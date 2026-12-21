import { Node, Fragment, Slice, Schema, sliceNode, replaceNode, writeJsonString } from "../../prosemirror-model/src/index.cp";
import { StepMap, Mapping, TransformError } from "./map.cp";
const std = @import("std");

pub struct StepResult {
    pub doc: Node? = null,
    pub failed: ([]u8)? = null,

    pub static fn ok(doc: Node): StepResult {
        return StepResult{ doc: doc, failed: null };
    }

    pub static fn fail(allocator: std.mem.Allocator, message: []const u8): !StepResult {
        return StepResult{
            doc: null,
            failed: try unsafe { allocator.dupe(u8, message) },
        };
    }

    pub static fn fromReplace(allocator: std.mem.Allocator, doc: *const Node, from_pos: usize, to_pos: usize, slice: Slice): !StepResult {
        const replaced = replaceNode(allocator, doc, from_pos, to_pos, slice) catch {
            return try StepResult.fail(allocator, "Replace failed");
        };
        return StepResult.ok(replaced);
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (d := _.doc) {
            let tmp = d;
            tmp.deinit(allocator);
            _.doc = null;
        }
        if (msg := _.failed) {
            unsafe { allocator.free(msg); }
            _.failed = null;
        }
    }

    pub fn isOk(): bool {
        return _.doc != null;
    }
}

pub struct ReplaceStep {
    pub from_pos: usize = 0,
    pub to_pos: usize = 0,
    pub slice: Slice = Slice.empty(),
    pub structure: bool = false,

    pub static fn init(allocator: std.mem.Allocator, from_pos: usize, to_pos: usize, slice: Slice, structure: bool): !ReplaceStep {
        return ReplaceStep{
            from_pos: from_pos,
            to_pos: to_pos,
            slice: try slice.clone(allocator),
            structure: structure,
        };
    }

    pub fn clone(allocator: std.mem.Allocator): !ReplaceStep {
        return ReplaceStep{
            from_pos: _.from_pos,
            to_pos: _.to_pos,
            slice: try _.slice.clone(allocator),
            structure: _.structure,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.slice.deinit(allocator);
    }

    pub fn apply(allocator: std.mem.Allocator, doc: *const Node): !StepResult {
        if (_.structure && contentBetween(doc, _.from_pos, _.to_pos)) {
            return try StepResult.fail(allocator, "Structure replace would overwrite content");
        }
        return try StepResult.fromReplace(allocator, doc, _.from_pos, _.to_pos, _.slice);
    }

    pub fn getMap(allocator: std.mem.Allocator): !StepMap {
        const arr: [3]usize = [_.from_pos, _.to_pos - _.from_pos, _.slice.size()];
        return try StepMap.init(allocator, &arr, false);
    }

    pub fn invert(allocator: std.mem.Allocator, doc: *const Node): !ReplaceStep {
        const sl = try sliceNode(allocator, doc, _.from_pos, _.to_pos, false);
        return ReplaceStep{
            from_pos: _.from_pos,
            to_pos: _.from_pos + _.slice.size(),
            slice: sl,
            structure: _.structure,
        };
    }

    pub fn map(allocator: std.mem.Allocator, mapping: *const Mapping): !ReplaceStep? {
        const from_res = mapping.mapResult(_.from_pos, 1);
        const to_res = mapping.mapResult(_.to_pos, -1);
        if (from_res.deletedAcross() && to_res.deletedAcross()) return null;
        const new_to = if (to_res.pos < from_res.pos) from_res.pos else to_res.pos;
        return try ReplaceStep.init(allocator, from_res.pos, new_to, _.slice, _.structure);
    }

    pub fn merge(allocator: std.mem.Allocator, other: *const ReplaceStep): !ReplaceStep? {
        if (_.structure || other.structure) return null;
        if (_.slice.open_start == 0 && _.slice.open_end == 0 &&
            other.slice.open_start == 0 && other.slice.open_end == 0)
        {
            if (_.from_pos + _.slice.size() == other.from_pos && other.from_pos == other.to_pos) {
                let merged_frag = try _.slice.content.append(allocator, other.slice.content);
                defer merged_frag.deinit(allocator);
                let merged_slice = try Slice.init(allocator, merged_frag, 0, 0);
                defer merged_slice.deinit(allocator);
                return try ReplaceStep.init(allocator, _.from_pos, _.to_pos, merged_slice, false);
            }
            if (other.to_pos == _.from_pos && _.slice.size() == 0 && other.slice.size() == 0) {
                return try ReplaceStep.init(allocator, other.from_pos, _.to_pos, Slice.empty(), false);
            }
        }
        return null;
    }

    pub fn toJson(allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(allocator);
        const head = try std.fmt.allocPrint(allocator, "{{\"stepType\":\"replace\",\"from\":{d},\"to\":{d}", .{ _.from_pos, _.to_pos });
        defer { unsafe { allocator.free(head); } }
        try out.appendSlice(allocator, head);
        if (_.slice.size() > 0) {
            try out.appendSlice(allocator, ",\"slice\":");
            try _.slice.writeJson(allocator, &out);
        }
        if (_.structure) {
            try out.appendSlice(allocator, ",\"structure\":true");
        }
        try out.append(allocator, '}');
        return try out.toOwnedSlice(allocator);
    }
}

pub struct ReplaceAroundStep {
    pub from_pos: usize = 0,
    pub to_pos: usize = 0,
    pub gap_from: usize = 0,
    pub gap_to: usize = 0,
    pub slice: Slice = Slice.empty(),
    pub insert: usize = 0,
    pub structure: bool = false,

    pub static fn init(
        allocator: std.mem.Allocator,
        from_pos: usize,
        to_pos: usize,
        gap_from: usize,
        gap_to: usize,
        slice: Slice,
        insert: usize,
        structure: bool,
    ): !ReplaceAroundStep {
        return ReplaceAroundStep{
            from_pos: from_pos,
            to_pos: to_pos,
            gap_from: gap_from,
            gap_to: gap_to,
            slice: try slice.clone(allocator),
            insert: insert,
            structure: structure,
        };
    }

    pub fn clone(allocator: std.mem.Allocator): !ReplaceAroundStep {
        return ReplaceAroundStep{
            from_pos: _.from_pos,
            to_pos: _.to_pos,
            gap_from: _.gap_from,
            gap_to: _.gap_to,
            slice: try _.slice.clone(allocator),
            insert: _.insert,
            structure: _.structure,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.slice.deinit(allocator);
    }

    pub fn apply(allocator: std.mem.Allocator, doc: *const Node): !StepResult {
        if (_.structure && (contentBetween(doc, _.from_pos, _.gap_from) || contentBetween(doc, _.gap_to, _.to_pos))) {
            return try StepResult.fail(allocator, "Structure gap-replace would overwrite content");
        }
        let gap = sliceNode(allocator, doc, _.gap_from, _.gap_to, false) catch {
            return try StepResult.fail(allocator, "Invalid gap range");
        };
        defer gap.deinit(allocator);
        if (gap.open_start > 0 || gap.open_end > 0) {
            return try StepResult.fail(allocator, "Gap is not a flat range");
        }
        let inserted = insertIntoSlice(allocator, _.slice, _.insert, gap.content) catch {
            return try StepResult.fail(allocator, "Content does not fit in gap");
        };
        defer inserted.deinit(allocator);
        return try StepResult.fromReplace(allocator, doc, _.from_pos, _.to_pos, inserted);
    }

    pub fn getMap(allocator: std.mem.Allocator): !StepMap {
        const arr: [6]usize = [
            _.from_pos,
            _.gap_from - _.from_pos,
            _.insert,
            _.gap_to,
            _.to_pos - _.gap_to,
            _.slice.size() - _.insert,
        ];
        return try StepMap.init(allocator, &arr, false);
    }

    pub fn invert(allocator: std.mem.Allocator, doc: *const Node): !ReplaceAroundStep {
        const gap = _.gap_to - _.gap_from;
        let outer = try sliceNode(allocator, doc, _.from_pos, _.to_pos, false);
        defer outer.deinit(allocator);
        let stripped = try removeBetweenSlice(allocator, outer, _.gap_from - _.from_pos, _.gap_to - _.from_pos);
        defer stripped.deinit(allocator);
        return try ReplaceAroundStep.init(
            allocator,
            _.from_pos,
            _.from_pos + _.slice.size() + gap,
            _.from_pos + _.insert,
            _.from_pos + _.insert + gap,
            stripped,
            _.gap_from - _.from_pos,
            _.structure,
        );
    }

    pub fn map(allocator: std.mem.Allocator, mapping: *const Mapping): !ReplaceAroundStep? {
        const from_res = mapping.mapResult(_.from_pos, 1);
        const to_res = mapping.mapResult(_.to_pos, -1);
        const gap_from_res = if (_.from_pos == _.gap_from) from_res else mapping.mapResult(_.gap_from, -1);
        const gap_to_res = if (_.to_pos == _.gap_to) to_res else mapping.mapResult(_.gap_to, 1);
        if ((from_res.deletedAcross() && to_res.deletedAcross()) || gap_from_res.pos < from_res.pos || gap_to_res.pos > to_res.pos) {
            return null;
        }
        return try ReplaceAroundStep.init(
            allocator,
            from_res.pos,
            to_res.pos,
            gap_from_res.pos,
            gap_to_res.pos,
            _.slice,
            _.insert,
            _.structure,
        );
    }

    pub fn toJson(allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(allocator);
        const head = try std.fmt.allocPrint(
            allocator,
            "{{\"stepType\":\"replaceAround\",\"from\":{d},\"to\":{d},\"gapFrom\":{d},\"gapTo\":{d},\"insert\":{d}",
            .{ _.from_pos, _.to_pos, _.gap_from, _.gap_to, _.insert },
        );
        defer { unsafe { allocator.free(head); } }
        try out.appendSlice(allocator, head);
        if (_.slice.size() > 0) {
            try out.appendSlice(allocator, ",\"slice\":");
            try _.slice.writeJson(allocator, &out);
        }
        if (_.structure) {
            try out.appendSlice(allocator, ",\"structure\":true");
        }
        try out.append(allocator, '}');
        return try out.toOwnedSlice(allocator);
    }
}

pub fn contentBetween(doc: *const Node, from_pos: usize, to_pos: usize): bool {
    if (from_pos >= to_pos) return false;
    const txt = doc.textBetween(std.heap.page_allocator, from_pos, to_pos, null, null) catch return false;
    defer { unsafe { std.heap.page_allocator.free(txt); } }
    return txt.len > 0;
}

fn insertIntoSlice(allocator: std.mem.Allocator, slice: Slice, pos: usize, frag: Fragment): !Slice {
    const inserted = try insertIntoFragment(allocator, slice.content, pos + slice.open_start, frag);
    return Slice{
        content: inserted,
        open_start: slice.open_start,
        open_end: slice.open_end,
    };
}

fn insertIntoFragment(allocator: std.mem.Allocator, target: Fragment, pos: usize, frag: Fragment): !Fragment {
    if (pos == 0) return try frag.append(allocator, target);
    if (pos == target.size) return try target.append(allocator, frag);
    let cur: usize = 0;
    for (i of 0..target.content.len) {
        const idx = @as(usize, @intCast(i));
        const ch = target.content[idx];
        const end = cur + ch.nodeSize();
        if (pos == cur) {
            let left = try target.cut(allocator, 0, cur);
            defer left.deinit(allocator);
            let right = try target.cut(allocator, cur, target.size);
            defer right.deinit(allocator);
            let mid = try left.append(allocator, frag);
            defer mid.deinit(allocator);
            return try mid.append(allocator, right);
        }
        if (pos > cur && pos < end && !ch.isLeaf()) {
            let inner = try insertIntoFragment(allocator, ch.content, pos - cur - 1, frag);
            defer inner.deinit(allocator);
            let updated = try ch.copy(allocator, inner);
            defer updated.deinit(allocator);
            return try target.replaceChild(allocator, idx, updated);
        }
        cur = end;
    }
    return try target.append(allocator, frag);
}

fn removeBetweenSlice(allocator: std.mem.Allocator, slice: Slice, from_pos: usize, to_pos: usize): !Slice {
    let left = try slice.content.cut(allocator, 0, from_pos + slice.open_start);
    defer left.deinit(allocator);
    let right = try slice.content.cut(allocator, to_pos + slice.open_start, slice.content.size);
    defer right.deinit(allocator);
    const combined = try left.append(allocator, right);
    return Slice{
        content: combined,
        open_start: slice.open_start,
        open_end: slice.open_end,
    };
}
