import {
    Node,
    Fragment,
    Slice,
    Mark,
    Schema,
    Attrs,
    AttrValue,
    ResolvedPos,
    sliceFromJson,
    markFromJson,
} from "../../prosemirror-model/src/index.cp";
import { TransformError } from "./map.cp";
import { ReplaceStep, ReplaceAroundStep } from "./replace_step.cp";
import { AddMarkStep, RemoveMarkStep, AddNodeMarkStep, RemoveNodeMarkStep } from "./mark_step.cp";
import { AttrStep, DocAttrStep } from "./attr_step.cp";
import { Step } from "./step.cp";
import { Transform } from "./transform.cp";
const std = @import("std");

import { ManagedVec } from "cap:col";

/// Replace a range with a slice, expanding to cover open block boundaries when appropriate.
pub fn replaceRange(tr: *Transform, allocator: std.mem.Allocator, from_pos: usize, to_pos: usize, slice: Slice): !void {
    if (slice.size() == 0) {
        try tr.deleteRange(allocator, from_pos, to_pos);
        return;
    }
    let r_from = try ResolvedPos.resolve(allocator, &tr.doc, from_pos);
    defer r_from.deinit(allocator);
    let r_to = try ResolvedPos.resolve(allocator, &tr.doc, to_pos);
    defer r_to.deinit(allocator);

    // If inserting a block into an empty textblock, replace the textblock
    if (slice.open_start == 0 && slice.open_end == 0 && slice.content.childCount() == 1) {
        if (first := slice.content.firstChild()) {
            if (first.isBlock() && r_from.parent().isTextblock() && r_from.parent().content.size == 0 && r_from.sameParent(r_to)) {
                const start = try r_from.before(null);
                const end = try r_from.after(null);
                try tr.replace(allocator, start, end, slice);
                return;
            }
        }
    }
    try tr.replace(allocator, from_pos, to_pos, slice);
}

/// Replace a range with a single node.
pub fn replaceRangeWith(tr: *Transform, allocator: std.mem.Allocator, from_pos: usize, to_pos: usize, node: Node): !void {
    const arr: [1]Node = [node];
    let frag = try Fragment.fromSlice(allocator, &arr);
    defer frag.deinit(allocator);
    let sl = try Slice.init(allocator, frag, 0, 0);
    defer sl.deinit(allocator);
    try replaceRange(tr, allocator, from_pos, to_pos, sl);
}

/// Delete a range, widening to delete empty ancestor blocks when the entire block is selected.
pub fn deleteRangeSmart(tr: *Transform, allocator: std.mem.Allocator, from_pos: usize, to_pos: usize): !void {
    if (from_pos >= to_pos) return;
    let r_from = try ResolvedPos.resolve(allocator, &tr.doc, from_pos);
    defer r_from.deinit(allocator);
    let r_to = try ResolvedPos.resolve(allocator, &tr.doc, to_pos);
    defer r_to.deinit(allocator);

    let start = from_pos;
    let end = to_pos;
    let d = r_from.sharedDepth(to_pos);
    while (d > 0) {
        const s = r_from.start(@as(i32, @intCast(d)));
        const e = r_from.end(@as(i32, @intCast(d)));
        if (start == s && end == e && r_from.node(@as(i32, @intCast(d - 1))).childCount() > 1) {
            start = try r_from.before(@as(i32, @intCast(d)));
            end = try r_from.after(@as(i32, @intCast(d)));
            d -= 1;
        } else {
            break;
        }
    }
    try tr.deleteRange(allocator, start, end);
}

/// Remove marks from children of the node at `pos` that are not allowed by `parent_type_name`.
pub fn clearIncompatible(
    tr: *Transform,
    allocator: std.mem.Allocator,
    pos: usize,
    parent_type_name: []const u8,
): !void {
    const parent_nt = tr.schema.nodeType(parent_type_name) orelse return;
    const node = tr.doc.nodeAt(pos) orelse return;
    let cur_pos = pos + 1;
    let to_remove = ManagedVec<RemoveMarkStep>.init(allocator);
    defer {
        for (i of 0..to_remove.items.len) to_remove.items[@as(usize, @intCast(i))].deinit(allocator);
        to_remove.deinit();
    }
    for (ch of node.content.content) {
        const end = cur_pos + ch.nodeSize();
        for (m of ch.marks) {
            if (!parent_nt.allowsMarkType(m.type_name)) {
                try to_remove.push(try RemoveMarkStep.init(allocator, cur_pos, end, m));
            }
        }
        cur_pos = end;
    }
    for (rms of to_remove.items) {
        try tr.step(allocator, Step.fromRemoveMark(rms));
    }
}

fn findJsonField(json: []const u8, key: []const u8): ([]const u8)? {
    let pattern_buf: [128]u8 = undefined;
    const pat = std.fmt.bufPrint(&pattern_buf, "\"{s}\":", .{key}) catch return null;
    const idx = std.mem.indexOf(u8, json, pat) orelse return null;
    let start = idx + pat.len;
    while (start < json.len && (json[start] == ' ' || json[start] == '\t')) start += 1;
    if (start >= json.len) return null;
    if (json[start] == '"') {
        let end = start + 1;
        while (end < json.len) {
            if (json[end] == '\\') {
                end += 2;
                continue;
            }
            if (json[end] == '"') return json[start + 1 .. end];
            end += 1;
        }
        return null;
    }
    if (json[start] == '{' || json[start] == '[') {
        const open_c = json[start];
        const close_c: u8 = if (open_c == '{') '}' else ']';
        let depth: usize = 0;
        let in_str = false;
        let i = start;
        while (i < json.len) {
            const c = json[i];
            if (in_str) {
                if (c == '\\') { i += 2; continue; }
                if (c == '"') in_str = false;
            } else {
                if (c == '"') in_str = true
                else if (c == open_c) depth += 1
                else if (c == close_c) {
                    depth -= 1;
                    if (depth == 0) return json[start .. i + 1];
                }
            }
            i += 1;
        }
        return null;
    }
    let end = start;
    while (end < json.len && json[end] != ',' && json[end] != '}' && json[end] != ' ' && json[end] != '\n') end += 1;
    return json[start..end];
}

fn parseJsonUsize(json: []const u8, key: []const u8): !usize {
    const raw = findJsonField(json, key) orelse return TransformError.InvalidStep;
    return std.fmt.parseInt(usize, raw, 10) catch return TransformError.InvalidStep;
}

/// Deserialize a Step from its JSON representation.
pub fn stepFromJson(allocator: std.mem.Allocator, schema: *const Schema, json: []const u8): !Step {
    const step_type = findJsonField(json, "stepType") orelse return TransformError.InvalidStep;

    if (std.mem.eql(u8, step_type, "replace")) {
        const from_pos = try parseJsonUsize(json, "from");
        const to_pos = try parseJsonUsize(json, "to");
        let sl = Slice.empty();
        defer sl.deinit(allocator);
        if (slice_raw := findJsonField(json, "slice")) {
            sl = try sliceFromJson(allocator, schema, slice_raw);
        }
        const structure = if (st := findJsonField(json, "structure")) std.mem.eql(u8, st, "true") else false;
        const rs = try ReplaceStep.init(allocator, from_pos, to_pos, sl, structure);
        return Step.fromReplace(rs);
    }

    if (std.mem.eql(u8, step_type, "replaceAround")) {
        const from_pos = try parseJsonUsize(json, "from");
        const to_pos = try parseJsonUsize(json, "to");
        const gap_from = try parseJsonUsize(json, "gapFrom");
        const gap_to = try parseJsonUsize(json, "gapTo");
        const insert = try parseJsonUsize(json, "insert");
        let sl = Slice.empty();
        defer sl.deinit(allocator);
        if (slice_raw := findJsonField(json, "slice")) {
            sl = try sliceFromJson(allocator, schema, slice_raw);
        }
        const structure = if (st := findJsonField(json, "structure")) std.mem.eql(u8, st, "true") else false;
        const ras = try ReplaceAroundStep.init(allocator, from_pos, to_pos, gap_from, gap_to, sl, insert, structure);
        return Step.fromReplaceAround(ras);
    }

    if (std.mem.eql(u8, step_type, "addMark") || std.mem.eql(u8, step_type, "removeMark")) {
        const from_pos = try parseJsonUsize(json, "from");
        const to_pos = try parseJsonUsize(json, "to");
        const mark_raw = findJsonField(json, "mark") orelse return TransformError.InvalidStep;
        let mk = try markFromJson(allocator, schema, mark_raw);
        defer mk.deinit(allocator);
        if (std.mem.eql(u8, step_type, "addMark")) {
            return Step.fromAddMark(try AddMarkStep.init(allocator, from_pos, to_pos, mk));
        }
        return Step.fromRemoveMark(try RemoveMarkStep.init(allocator, from_pos, to_pos, mk));
    }

    if (std.mem.eql(u8, step_type, "addNodeMark") || std.mem.eql(u8, step_type, "removeNodeMark")) {
        const pos = try parseJsonUsize(json, "pos");
        const mark_raw = findJsonField(json, "mark") orelse return TransformError.InvalidStep;
        let mk = try markFromJson(allocator, schema, mark_raw);
        defer mk.deinit(allocator);
        if (std.mem.eql(u8, step_type, "addNodeMark")) {
            return Step.fromAddNodeMark(try AddNodeMarkStep.init(allocator, pos, mk));
        }
        return Step.fromRemoveNodeMark(try RemoveNodeMarkStep.init(allocator, pos, mk));
    }

    if (std.mem.eql(u8, step_type, "attr")) {
        const pos = try parseJsonUsize(json, "pos");
        const attr_name = findJsonField(json, "attr") orelse return TransformError.InvalidStep;
        const val_raw = findJsonField(json, "value") orelse "null";
        let av = parseAttrValRaw(allocator, val_raw);
        defer av.deinit(allocator);
        return Step.fromAttr(try AttrStep.init(allocator, pos, attr_name, av));
    }

    if (std.mem.eql(u8, step_type, "docAttr")) {
        const attr_name = findJsonField(json, "attr") orelse return TransformError.InvalidStep;
        const val_raw = findJsonField(json, "value") orelse "null";
        let av = parseAttrValRaw(allocator, val_raw);
        defer av.deinit(allocator);
        return Step.fromDocAttr(try DocAttrStep.init(allocator, attr_name, av));
    }

    return TransformError.InvalidStep;
}

fn parseAttrValRaw(allocator: std.mem.Allocator, raw: []const u8): AttrValue {
    if (std.mem.eql(u8, raw, "null")) return AttrValue.initNull();
    if (std.mem.eql(u8, raw, "true")) return AttrValue.initBool(true);
    if (std.mem.eql(u8, raw, "false")) return AttrValue.initBool(false);
    const iv_opt: i64? = std.fmt.parseInt(i64, raw, 10) catch null;
    if (iv := iv_opt) {
        return AttrValue.initInt(iv);
    }
    return AttrValue.initString(allocator, raw) catch AttrValue.initNull();
}
