import { Node, Fragment, Slice, AttrValue, writeJsonString } from "../../prosemirror-model/src/index.cp";
import { Mapping } from "./map.cp";
import { StepResult } from "./replace_step.cp";
const std = @import("std");

pub struct AttrStep {
    pub pos: usize = 0,
    pub attr: []u8 = "",
    pub value: AttrValue = AttrValue.initNull(),

    pub static fn init(allocator: std.mem.Allocator, pos: usize, attr: []const u8, value: AttrValue): !AttrStep {
        return AttrStep{
            pos: pos,
            attr: try unsafe { allocator.dupe(u8, attr) },
            value: try value.clone(allocator),
        };
    }

    pub fn clone(allocator: std.mem.Allocator): !AttrStep {
        return try AttrStep.init(allocator, _.pos, _.attr, _.value);
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.attr.len > 0) unsafe { allocator.free(_.attr); }
        _.value.deinit(allocator);
        _.attr = "";
    }

    pub fn apply(allocator: std.mem.Allocator, doc: *const Node): !StepResult {
        const target = doc.nodeAt(_.pos) orelse return try StepResult.fail(allocator, "No node at attr step position");
        let updated = try target.clone(allocator);
        defer updated.deinit(allocator);
        try updated.attrs.set(allocator, _.attr, _.value);
        const arr: [1]Node = [updated];
        let frag = try Fragment.fromSlice(allocator, &arr);
        defer frag.deinit(allocator);
        let sl = try Slice.init(allocator, frag, 0, 0);
        defer sl.deinit(allocator);
        return try StepResult.fromReplace(allocator, doc, _.pos, _.pos + target.nodeSize(), sl);
    }

    pub fn invert(allocator: std.mem.Allocator, doc: *const Node): !AttrStep {
        const target = doc.nodeAt(_.pos);
        const prev_val = if (t := target) (t.attrs.get(_.attr) orelse AttrValue.initNull()) else AttrValue.initNull();
        return try AttrStep.init(allocator, _.pos, _.attr, prev_val);
    }

    pub fn map(allocator: std.mem.Allocator, mapping: *const Mapping): !AttrStep? {
        const res = mapping.mapResult(_.pos, 1);
        if (res.deletedAfter()) return null;
        return try AttrStep.init(allocator, res.pos, _.attr, _.value);
    }

    pub fn toJson(allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(allocator);
        const head = try std.fmt.allocPrint(allocator, "{{\"stepType\":\"attr\",\"pos\":{d},\"attr\":", .{_.pos});
        defer { unsafe { allocator.free(head); } }
        try out.appendSlice(allocator, head);
        try writeJsonString(allocator, &out, _.attr);
        try out.appendSlice(allocator, ",\"value\":");
        try _.value.writeJson(allocator, &out);
        try out.append(allocator, '}');
        return try out.toOwnedSlice(allocator);
    }
}

pub struct DocAttrStep {
    pub attr: []u8 = "",
    pub value: AttrValue = AttrValue.initNull(),

    pub static fn init(allocator: std.mem.Allocator, attr: []const u8, value: AttrValue): !DocAttrStep {
        return DocAttrStep{
            attr: try unsafe { allocator.dupe(u8, attr) },
            value: try value.clone(allocator),
        };
    }

    pub fn clone(allocator: std.mem.Allocator): !DocAttrStep {
        return try DocAttrStep.init(allocator, _.attr, _.value);
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.attr.len > 0) unsafe { allocator.free(_.attr); }
        _.value.deinit(allocator);
        _.attr = "";
    }

    pub fn apply(allocator: std.mem.Allocator, doc: *const Node): !StepResult {
        let updated = try doc.clone(allocator);
        try updated.attrs.set(allocator, _.attr, _.value);
        return StepResult.ok(updated);
    }

    pub fn invert(allocator: std.mem.Allocator, doc: *const Node): !DocAttrStep {
        const prev = doc.attrs.get(_.attr) orelse AttrValue.initNull();
        return try DocAttrStep.init(allocator, _.attr, prev);
    }

    pub fn toJson(allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(allocator);
        try out.appendSlice(allocator, "{\"stepType\":\"docAttr\",\"attr\":");
        try writeJsonString(allocator, &out, _.attr);
        try out.appendSlice(allocator, ",\"value\":");
        try _.value.writeJson(allocator, &out);
        try out.append(allocator, '}');
        return try out.toOwnedSlice(allocator);
    }
}
