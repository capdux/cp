import { ModelError, Attrs, compareDeep, writeJsonString } from "./attrs.cp";
import { Mark, cloneMarkSet, freeMarkSet } from "./mark.cp";
import { ContentMatch } from "./content.cp";
import { Schema, NodeType } from "./schema.cp";
const std = @import("std");

import { ManagedVec } from "cap:col";

pub struct ChildIndexResult {
    pub index: usize = 0,
    pub offset: usize = 0,
}

pub struct ChildLookup {
    pub node: (*const Node)? = null,
    pub index: usize = 0,
    pub offset: usize = 0,
}

pub struct DiffEndResult {
    pub a: usize = 0,
    pub b: usize = 0,
}

pub struct Fragment {
    pub content: []Node = [],
    pub size: usize = 0,

    pub static fn empty(): Fragment {
        return Fragment{
            content: [],
            size: 0,
        };
    }

    pub static fn fromSlice(allocator: std.mem.Allocator, nodes: []const Node): !Fragment {
        if (nodes.len == 0) return Fragment.empty();
        let out = std.ArrayList(Node).empty;
        errdefer {
            for (i of 0..out.items.len) {
                out.items[@as(usize, @intCast(i))].deinit(allocator);
            }
            out.deinit(allocator);
        }
        let total_size: usize = 0;
        for (n of nodes) {
            if (n.isText() && n.text.len == 0) continue;
            // Coalesce adjacent text nodes with identical marks
            if (n.isText() && out.items.len > 0) {
                let last = &out.items[out.items.len - 1];
                if (last.isText() && Mark.sameSet(last.marks, n.marks)) {
                    let merged = try unsafe { allocator.alloc(u8, last.text.len + n.text.len) };
                    @memcpy(merged[0..last.text.len], last.text);
                    @memcpy(merged[last.text.len..], n.text);
                    unsafe { allocator.free(last.text); }
                    last.text = merged;
                    total_size += n.text.len;
                    continue;
                }
            }
            const dup = try n.clone(allocator);
            total_size += dup.nodeSize();
            try out.append(allocator, dup);
        }
        const owned = try out.toOwnedSlice(allocator);
        return Fragment{
            content: owned,
            size: total_size,
        };
    }

    pub fn clone(allocator: std.mem.Allocator): !Fragment {
        if (_.content.len == 0) return Fragment.empty();
        let arr = try unsafe { allocator.alloc(Node, _.content.len) };
        let built: usize = 0;
        errdefer {
            for (i of 0..built) {
                arr[@as(usize, @intCast(i))].deinit(allocator);
            }
            unsafe { allocator.free(arr); }
        }
        for (i of 0.._.content.len) {
            const idx = @as(usize, @intCast(i));
            arr[idx] = try _.content[idx].clone(allocator);
            built += 1;
        }
        return Fragment{
            content: arr,
            size: _.size,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (i of 0.._.content.len) {
            _.content[@as(usize, @intCast(i))].deinit(allocator);
        }
        if (_.content.len > 0) unsafe { allocator.free(_.content); }
        _.content = [];
        _.size = 0;
    }

    pub fn childCount(): usize {
        return _.content.len;
    }

    pub fn child(index: usize): !*const Node {
        const items = _.content;
        if (index >= items.len) return ModelError.InvalidRange;
        return &items[index];
    }

    pub fn maybeChild(index: usize): (*const Node)? {
        const items = _.content;
        if (index >= items.len) return null;
        return &items[index];
    }

    pub fn firstChild(): (*const Node)? {
        const items = _.content;
        if (items.len == 0) return null;
        return &items[0];
    }

    pub fn lastChild(): (*const Node)? {
        const items = _.content;
        if (items.len == 0) return null;
        return &items[items.len - 1];
    }

    pub fn eq(other: Fragment): bool {
        if (_.content.len != other.content.len || _.size != other.size) return false;
        for (i of 0.._.content.len) {
            const idx = @as(usize, @intCast(i));
            if (!_.content[idx].eq(other.content[idx])) return false;
        }
        return true;
    }

    pub fn findIndex(pos: usize, round: i32): ChildIndexResult {
        if (pos == 0) return ChildIndexResult{ index: 0, offset: 0 };
        if (pos == _.size) return ChildIndexResult{ index: _.content.len, offset: _.size };
        let cur_pos: usize = 0;
        for (i of 0.._.content.len) {
            const idx = @as(usize, @intCast(i));
            const end = cur_pos + _.content[idx].nodeSize();
            if (end >= pos) {
                if (end == pos || round > 0) {
                    return ChildIndexResult{ index: idx + 1, offset: end };
                }
                return ChildIndexResult{ index: idx, offset: cur_pos };
            }
            cur_pos = end;
        }
        return ChildIndexResult{ index: _.content.len, offset: _.size };
    }

    pub fn cut(allocator: std.mem.Allocator, from_pos: usize, to_opt: usize?): !Fragment {
        const to = to_opt orelse _.size;
        if (from_pos == 0 && to == _.size) return try _.clone(allocator);
        if (to <= from_pos) return Fragment.empty();
        let out = std.ArrayList(Node).empty;
        errdefer {
            for (i of 0..out.items.len) {
                out.items[@as(usize, @intCast(i))].deinit(allocator);
            }
            out.deinit(allocator);
        }
        let size: usize = 0;
        let pos: usize = 0;
        for (child_node of _.content) {
            const end = pos + child_node.nodeSize();
            if (end > from_pos && pos < to) {
                let piece: Node = undefined;
                if (pos < from_pos || end > to) {
                    if (child_node.isText()) {
                        const s = if (from_pos > pos) from_pos - pos else 0;
                        const e = if (to < end) to - pos else child_node.text.len;
                        piece = try child_node.cutText(allocator, s, e);
                    } else {
                        const s = if (from_pos > pos + 1) from_pos - pos - 1 else 0;
                        const e = if (to < end - 1) to - pos - 1 else child_node.content.size;
                        piece = try child_node.cut(allocator, s, e);
                    }
                } else {
                    piece = try child_node.clone(allocator);
                }
                size += piece.nodeSize();
                try out.append(allocator, piece);
            }
            pos = end;
            if (pos >= to) break;
        }
        return Fragment{
            content: try out.toOwnedSlice(allocator),
            size: size,
        };
    }

    pub fn append(allocator: std.mem.Allocator, other: Fragment): !Fragment {
        if (other.size == 0) return try _.clone(allocator);
        if (_.size == 0) return try other.clone(allocator);
        let combined = ManagedVec<Node>.init(allocator);
        for (n of _.content) try combined.push(n);
        for (n of other.content) try combined.push(n);
        return try Fragment.fromSlice(allocator, combined.items);
    }

    pub fn replaceChild(allocator: std.mem.Allocator, index: usize, node: Node): !Fragment {
        if (index >= _.content.len) return ModelError.InvalidRange;
        let arr = try unsafe { allocator.alloc(Node, _.content.len) };
        let built: usize = 0;
        errdefer {
            for (i of 0..built) {
                arr[@as(usize, @intCast(i))].deinit(allocator);
            }
            unsafe { allocator.free(arr); }
        }
        let total: usize = 0;
        for (i of 0.._.content.len) {
            const idx = @as(usize, @intCast(i));
            if (idx == index) {
                arr[idx] = try node.clone(allocator);
            } else {
                arr[idx] = try _.content[idx].clone(allocator);
            }
            total += arr[idx].nodeSize();
            built += 1;
        }
        return Fragment{ content: arr, size: total };
    }

    pub fn addToStart(allocator: std.mem.Allocator, node: Node): !Fragment {
        let list = ManagedVec<Node>.init(allocator);
        try list.push(node);
        for (n of _.content) try list.push(n);
        return try Fragment.fromSlice(allocator, list.items);
    }

    pub fn addToEnd(allocator: std.mem.Allocator, node: Node): !Fragment {
        let list = ManagedVec<Node>.init(allocator);
        for (n of _.content) try list.push(n);
        try list.push(node);
        return try Fragment.fromSlice(allocator, list.items);
    }

    pub fn textBetween(
        allocator: std.mem.Allocator,
        from_pos: usize,
        to: usize,
        block_separator: ([]const u8)?,
        leaf_text: ([]const u8)?,
    ): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(allocator);
        let first = true;
        try _.collectText(allocator, from_pos, to, block_separator, leaf_text, &out, &first);
        return try out.toOwnedSlice(allocator);
    }

    fn collectText(
        allocator: std.mem.Allocator,
        from_pos: usize,
        to: usize,
        block_separator: ([]const u8)?,
        leaf_text: ([]const u8)?,
        out: *std.ArrayList(u8),
        first: *bool,
    ): !void {
        let pos: usize = 0;
        for (child_node of _.content) {
            const end = pos + child_node.nodeSize();
            if (end > from_pos && pos < to) {
                if (child_node.isText()) {
                    const s = if (from_pos > pos) from_pos - pos else 0;
                    const e = if (to < end) to - pos else child_node.text.len;
                    try out.appendSlice(allocator, child_node.text[s..e]);
                    first.* = false;
                } else if (child_node.isLeaf()) {
                    if (lt := leaf_text) {
                        try out.appendSlice(allocator, lt);
                        first.* = false;
                    }
                } else {
                    if (child_node.isBlock() && !first.*) {
                        if (sep := block_separator) {
                            try out.appendSlice(allocator, sep);
                        }
                    }
                    const inner_from = if (from_pos > pos + 1) from_pos - pos - 1 else 0;
                    const inner_to = if (to < end - 1) to - pos - 1 else child_node.content.size;
                    try child_node.content.collectText(allocator, inner_from, inner_to, block_separator, leaf_text, out, first);
                    if (child_node.isBlock()) first.* = false;
                }
            }
            pos = end;
            if (pos >= to) break;
        }
    }

    pub fn writeJson(allocator: std.mem.Allocator, out: *std.ArrayList(u8)): !void {
        try out.append(allocator, '[');
        for (i of 0.._.content.len) {
            const idx = @as(usize, @intCast(i));
            if (idx > 0) try out.append(allocator, ',');
            try _.content[idx].writeJson(allocator, out);
        }
        try out.append(allocator, ']');
    }

    pub fn findDiffStart(other: Fragment, start_pos: usize): usize? {
        let pos = start_pos;
        let i: usize = 0;
        while (true) {
            if (i == _.content.len || i == other.content.len) {
                return if (_.content.len == other.content.len) null else pos;
            }
            const ca = _.content[i];
            const cb = other.content[i];
            if (ca.eq(cb)) {
                pos += ca.nodeSize();
                i += 1;
                continue;
            }
            if (!ca.sameMarkup(cb)) return pos;
            if (ca.isText() && cb.isText()) {
                let k: usize = 0;
                const min_len = if (ca.text.len < cb.text.len) ca.text.len else cb.text.len;
                while (k < min_len && ca.text[k] == cb.text[k]) k += 1;
                return pos + k;
            }
            if (ca.content.size > 0 || cb.content.size > 0) {
                if (inner := ca.content.findDiffStart(cb.content, pos + 1)) {
                    return inner;
                }
            }
            pos += ca.nodeSize();
            i += 1;
        }
    }

    pub fn findDiffEnd(other: Fragment, start_pos_a: usize, start_pos_b: usize): DiffEndResult? {
        let pos_a = start_pos_a;
        let pos_b = start_pos_b;
        let ia = _.content.len;
        let ib = other.content.len;
        while (true) {
            if (ia == 0 || ib == 0) {
                return if (ia == ib) null else DiffEndResult{ a: pos_a, b: pos_b };
            }
            ia -= 1;
            ib -= 1;
            const ca = _.content[ia];
            const cb = other.content[ib];
            const sz_a = ca.nodeSize();
            const sz_b = cb.nodeSize();
            if (ca.eq(cb)) {
                pos_a -= sz_a;
                pos_b -= sz_b;
                continue;
            }
            if (!ca.sameMarkup(cb)) return DiffEndResult{ a: pos_a, b: pos_b };
            if (ca.isText() && cb.isText()) {
                let same: usize = 0;
                const min_len = if (ca.text.len < cb.text.len) ca.text.len else cb.text.len;
                while (same < min_len && ca.text[ca.text.len - 1 - same] == cb.text[cb.text.len - 1 - same]) {
                    same += 1;
                }
                return DiffEndResult{ a: pos_a - same, b: pos_b - same };
            }
            if (ca.content.size > 0 || cb.content.size > 0) {
                if (inner := ca.content.findDiffEnd(cb.content, pos_a - 1, pos_b - 1)) {
                    return inner;
                }
            }
            pos_a -= sz_a;
            pos_b -= sz_b;
        }
    }
}

pub struct Node {
    pub type_name: []u8 = "",
    pub is_block_node: bool = false,
    pub is_inline_node: bool = false,
    pub is_text_node: bool = false,
    pub is_leaf_node: bool = false,
    pub is_atom_node: bool = false,
    pub inline_content: bool = false,
    pub attrs: Attrs = Attrs.init(),
    pub content: Fragment = Fragment.empty(),
    pub marks: []Mark = [],
    pub text: []u8 = "",

    pub static fn create(
        allocator: std.mem.Allocator,
        schema: *const Schema,
        type_name: []const u8,
        attrs: Attrs?,
        content: Fragment?,
        marks: ([]const Mark)?,
    ): !Node {
        const nt = schema.nodeType(type_name) orelse return ModelError.UnknownNodeType;
        if (nt.is_text) return ModelError.InvalidContent;
        const computed_attrs = try nt.computeAttrs(allocator, attrs);
        errdefer {
            let tmp = computed_attrs;
            tmp.deinit(allocator);
        }
        const frag = if (c := content) try c.clone(allocator) else Fragment.empty();
        errdefer {
            let tmp = frag;
            tmp.deinit(allocator);
        }
        const mset = if (ms := marks) try cloneMarkSet(allocator, ms) else try unsafe { allocator.alloc(Mark, 0) };
        errdefer freeMarkSet(allocator, mset);
        return Node{
            type_name: try unsafe { allocator.dupe(u8, nt.name) },
            is_block_node: nt.is_block,
            is_inline_node: nt.is_inline,
            is_text_node: false,
            is_leaf_node: nt.is_leaf,
            is_atom_node: nt.is_atom,
            inline_content: nt.inlineContent(),
            attrs: computed_attrs,
            content: frag,
            marks: mset,
            text: "",
        };
    }

    pub static fn createText(
        allocator: std.mem.Allocator,
        text_str: []const u8,
        marks: ([]const Mark)?,
    ): !Node {
        if (text_str.len == 0) return ModelError.InvalidContent;
        const tdup = try unsafe { allocator.dupe(u8, text_str) };
        errdefer { unsafe { allocator.free(tdup); } }
        const mset = if (ms := marks) try cloneMarkSet(allocator, ms) else try unsafe { allocator.alloc(Mark, 0) };
        errdefer freeMarkSet(allocator, mset);
        return Node{
            type_name: try unsafe { allocator.dupe(u8, "text") },
            is_block_node: false,
            is_inline_node: true,
            is_text_node: true,
            is_leaf_node: true,
            is_atom_node: true,
            inline_content: false,
            attrs: Attrs.init(),
            content: Fragment.empty(),
            marks: mset,
            text: tdup,
        };
    }

    pub static fn createAndFill(
        allocator: std.mem.Allocator,
        schema: *const Schema,
        type_name: []const u8,
        attrs: Attrs?,
        content: Fragment?,
        marks: ([]const Mark)?,
    ): !Node? {
        const nt = schema.nodeType(type_name) orelse return null;
        if (nt.is_text) return null;
        let frag = if (c := content) try c.clone(allocator) else Fragment.empty();
        errdefer frag.deinit(allocator);

        let types = ManagedVec<[]const u8>.init(allocator);
        for (ch of frag.content) try types.push(ch.type_name);

        const matched = nt.contentMatch().matchTypeSequence(types.items);
        if (m := matched) {
            if (m.validEnd()) {
                const res = try Node.create(allocator, schema, type_name, attrs, frag, marks);
                frag.deinit(allocator);
                return res;
            }
            const empty_types: [0][]const u8 = [];
            if (fill_names := try m.fillBeforeTypes(allocator, &empty_types, true)) {
                defer {
                    for (fnm of fill_names) unsafe { allocator.free(fnm); }
                    unsafe { allocator.free(fill_names); }
                }
                for (fnm of fill_names) {
                    const maybe_child = try Node.createAndFill(allocator, schema, fnm, null, null, null);
                    const filled_child = maybe_child orelse {
                        frag.deinit(allocator);
                        return null;
                    };
                    let tmp_child = filled_child;
                    defer tmp_child.deinit(allocator);
                    const next_frag = try frag.addToEnd(allocator, tmp_child);
                    frag.deinit(allocator);
                    frag = next_frag;
                }
                const res = try Node.create(allocator, schema, type_name, attrs, frag, marks);
                frag.deinit(allocator);
                return res;
            }
        }
        frag.deinit(allocator);
        return null;
    }

    pub fn clone(allocator: std.mem.Allocator): !Node {
        const name_dup = try unsafe { allocator.dupe(u8, _.type_name) };
        errdefer { unsafe { allocator.free(name_dup); } }
        const attrs_dup = try _.attrs.clone(allocator);
        errdefer {
            let tmp = attrs_dup;
            tmp.deinit(allocator);
        }
        const content_dup = try _.content.clone(allocator);
        errdefer {
            let tmp = content_dup;
            tmp.deinit(allocator);
        }
        const marks_dup = try cloneMarkSet(allocator, _.marks);
        errdefer freeMarkSet(allocator, marks_dup);
        const text_dup: []u8 = if (_.text.len > 0) try unsafe { allocator.dupe(u8, _.text) } else try unsafe { allocator.alloc(u8, 0) };
        return Node{
            type_name: name_dup,
            is_block_node: _.is_block_node,
            is_inline_node: _.is_inline_node,
            is_text_node: _.is_text_node,
            is_leaf_node: _.is_leaf_node,
            is_atom_node: _.is_atom_node,
            inline_content: _.inline_content,
            attrs: attrs_dup,
            content: content_dup,
            marks: marks_dup,
            text: text_dup,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.type_name.len > 0) unsafe { allocator.free(_.type_name); }
        _.attrs.deinit(allocator);
        _.content.deinit(allocator);
        freeMarkSet(allocator, _.marks);
        if (_.text.len > 0) unsafe { allocator.free(_.text); }
        _.type_name = "";
        _.marks = [];
        _.text = "";
    }

    pub fn isText(): bool { return _.is_text_node; }
    pub fn isBlock(): bool { return _.is_block_node; }
    pub fn isInline(): bool { return _.is_inline_node; }
    pub fn isLeaf(): bool { return _.is_leaf_node; }
    pub fn isAtom(): bool { return _.is_atom_node; }
    pub fn isTextblock(): bool { return _.is_block_node && _.inline_content; }

    pub fn nodeSize(): usize {
        if (_.is_text_node) return _.text.len;
        if (_.is_leaf_node) return 1;
        return 2 + _.content.size;
    }

    pub fn childCount(): usize { return _.content.content.len; }

    pub fn child(index: usize): !*const Node {
        return try _.content.child(index);
    }

    pub fn maybeChild(index: usize): (*const Node)? {
        return _.content.maybeChild(index);
    }

    pub fn firstChild(): (*const Node)? {
        return _.content.firstChild();
    }

    pub fn lastChild(): (*const Node)? {
        return _.content.lastChild();
    }

    pub fn eq(other: Node): bool {
        if (!_.sameMarkup(other)) return false;
        if (_.is_text_node) {
            return std.mem.eql(u8, _.text, other.text);
        }
        return _.content.eq(other.content);
    }

    pub fn sameMarkup(other: Node): bool {
        if (!std.mem.eql(u8, _.type_name, other.type_name)) return false;
        if (!compareDeep(_.attrs, other.attrs)) return false;
        return Mark.sameSet(_.marks, other.marks);
    }

    pub fn hasMarkup(type_name: []const u8, attrs: Attrs?, marks: ([]const Mark)?): bool {
        if (!std.mem.eql(u8, _.type_name, type_name)) return false;
        if (a := attrs) {
            if (!compareDeep(_.attrs, a)) return false;
        }
        if (ms := marks) {
            if (!Mark.sameSet(_.marks, ms)) return false;
        }
        return true;
    }

    pub fn copy(allocator: std.mem.Allocator, content: Fragment?): !Node {
        let out = try _.clone(allocator);
        if (c := content) {
            out.content.deinit(allocator);
            out.content = try c.clone(allocator);
        }
        return out;
    }

    pub fn mark(allocator: std.mem.Allocator, marks: []const Mark): !Node {
        let out = try _.clone(allocator);
        freeMarkSet(allocator, out.marks);
        out.marks = try cloneMarkSet(allocator, marks);
        return out;
    }

    pub fn cutText(allocator: std.mem.Allocator, from_pos: usize, to: usize): !Node {
        if (!_.is_text_node) return ModelError.InvalidContent;
        if (from_pos >= to || to > _.text.len) return ModelError.InvalidRange;
        return try Node.createText(allocator, _.text[from_pos..to], _.marks);
    }

    pub fn cut(allocator: std.mem.Allocator, from_pos: usize, to_opt: usize?): !Node {
        const to = to_opt orelse _.content.size;
        if (from_pos == 0 && to == _.content.size) return try _.clone(allocator);
        let sub = try _.content.cut(allocator, from_pos, to);
        defer sub.deinit(allocator);
        return try _.copy(allocator, sub);
    }

    pub fn textContent(allocator: std.mem.Allocator): ![]u8 {
        if (_.is_text_node) return try unsafe { allocator.dupe(u8, _.text) };
        return try _.content.textBetween(allocator, 0, _.content.size, null, null);
    }

    pub fn textBetween(
        allocator: std.mem.Allocator,
        from_pos: usize,
        to: usize,
        block_separator: ([]const u8)?,
        leaf_text: ([]const u8)?,
    ): ![]u8 {
        return try _.content.textBetween(allocator, from_pos, to, block_separator, leaf_text);
    }

    pub fn childAfter(pos: usize): ChildLookup {
        const res = _.content.findIndex(pos, 1);
        return ChildLookup{
            node: _.content.maybeChild(res.index),
            index: res.index,
            offset: res.offset,
        };
    }

    pub fn childBefore(pos: usize): ChildLookup {
        if (pos == 0) return ChildLookup{ node: null, index: 0, offset: 0 };
        const res = _.content.findIndex(pos, -1);
        return ChildLookup{
            node: _.content.maybeChild(res.index),
            index: res.index,
            offset: res.offset,
        };
    }

    pub fn nodeAt(pos: usize): (*const Node)? {
        let cur_frag = _.content;
        let rem = pos;
        while (true) {
            const found = cur_frag.findIndex(rem, -1);
            const ch = cur_frag.maybeChild(found.index) orelse return null;
            if (found.offset == rem) return ch;
            rem -= found.offset + 1;
            cur_frag = ch.content;
        }
    }

    pub fn rangeHasMark(from_pos: usize, to: usize, mark_type_name: []const u8): bool {
        if (to <= from_pos) return false;
        let pos: usize = 0;
        for (ch of _.content.content) {
            const end = pos + ch.nodeSize();
            if (end > from_pos && pos < to) {
                for (m of ch.marks) {
                    if (std.mem.eql(u8, m.type_name, mark_type_name)) return true;
                }
                if (!ch.isLeaf()) {
                    const s = if (from_pos > pos + 1) from_pos - pos - 1 else 0;
                    const e = if (to < end - 1) to - pos - 1 else ch.content.size;
                    if (ch.rangeHasMark(s, e, mark_type_name)) return true;
                }
            }
            pos = end;
            if (pos >= to) break;
        }
        return false;
    }

    pub fn canReplace(
        schema: *const Schema,
        from_idx: usize,
        to_idx: usize,
        replacement: Fragment,
        start_idx: usize,
        end_idx_opt: usize?,
    ): bool {
        const nt = schema.nodeType(_.type_name) orelse return false;
        const end_idx = end_idx_opt orelse replacement.content.len;
        let m = nt.contentMatch();
        let idx: usize = 0;
        while (idx < from_idx) {
            if (idx >= _.content.content.len) return false;
            m = m.matchType(_.content.content[idx].type_name) orelse return false;
            idx += 1;
        }
        idx = start_idx;
        while (idx < end_idx) {
            if (idx >= replacement.content.len) return false;
            const rep_node = replacement.content[idx];
            if (!nt.allowsMarks(rep_node.marks)) return false;
            m = m.matchType(rep_node.type_name) orelse return false;
            idx += 1;
        }
        idx = to_idx;
        while (idx < _.content.content.len) {
            m = m.matchType(_.content.content[idx].type_name) orelse return false;
            idx += 1;
        }
        return m.validEnd();
    }

    pub fn canReplaceWith(
        schema: *const Schema,
        from_idx: usize,
        to_idx: usize,
        type_name: []const u8,
        marks: ([]const Mark)?,
    ): bool {
        const nt = schema.nodeType(_.type_name) orelse return false;
        if (ms := marks) {
            if (!nt.allowsMarks(ms)) return false;
        }
        let m = nt.contentMatch();
        let idx: usize = 0;
        while (idx < from_idx) {
            if (idx >= _.content.content.len) return false;
            m = m.matchType(_.content.content[idx].type_name) orelse return false;
            idx += 1;
        }
        m = m.matchType(type_name) orelse return false;
        idx = to_idx;
        while (idx < _.content.content.len) {
            m = m.matchType(_.content.content[idx].type_name) orelse return false;
            idx += 1;
        }
        return m.validEnd();
    }

    pub fn canAppend(schema: *const Schema, other: Node): bool {
        if (other.content.size == 0) return true;
        return _.canReplace(schema, _.childCount(), _.childCount(), other.content, 0, other.content.content.len);
    }

    pub fn check(schema: *const Schema): !void {
        if (_.is_text_node) {
            if (_.text.len == 0) return ModelError.InvalidContent;
            return;
        }
        const nt = schema.nodeType(_.type_name) orelse return ModelError.UnknownNodeType;
        let m = nt.contentMatch();
        for (ch of _.content.content) {
            if (!nt.allowsMarks(ch.marks)) return ModelError.InvalidContent;
            m = m.matchType(ch.type_name) orelse return ModelError.InvalidContent;
            try ch.check(schema);
        }
        if (!m.validEnd()) return ModelError.InvalidContent;
    }

    pub fn writeJson(allocator: std.mem.Allocator, out: *std.ArrayList(u8)): !void {
        try out.appendSlice(allocator, "{\"type\":");
        try writeJsonString(allocator, out, _.type_name);
        if (!_.attrs.isEmpty()) {
            try out.appendSlice(allocator, ",\"attrs\":");
            try _.attrs.writeJson(allocator, out);
        }
        if (_.is_text_node) {
            try out.appendSlice(allocator, ",\"text\":");
            try writeJsonString(allocator, out, _.text);
        } else if (_.content.content.len > 0) {
            try out.appendSlice(allocator, ",\"content\":");
            try _.content.writeJson(allocator, out);
        }
        if (_.marks.len > 0) {
            try out.appendSlice(allocator, ",\"marks\":[");
            for (i of 0.._.marks.len) {
                const idx = @as(usize, @intCast(i));
                if (idx > 0) try out.append(allocator, ',');
                try _.marks[idx].writeJson(allocator, out);
            }
            try out.append(allocator, ']');
        }
        try out.append(allocator, '}');
    }

    pub fn toJson(allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(allocator);
        try _.writeJson(allocator, &out);
        return try out.toOwnedSlice(allocator);
    }

    pub fn toDebugString(allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(allocator);
        try _.writeDebugString(allocator, &out);
        return try out.toOwnedSlice(allocator);
    }

    fn writeDebugString(allocator: std.mem.Allocator, out: *std.ArrayList(u8)): !void {
        if (_.is_text_node) {
            try writeJsonString(allocator, out, _.text);
            return;
        }
        try out.appendSlice(allocator, _.type_name);
        if (_.content.content.len > 0) {
            try out.append(allocator, '(');
            for (i of 0.._.content.content.len) {
                const idx = @as(usize, @intCast(i));
                if (idx > 0) try out.appendSlice(allocator, ", ");
                try _.content.content[idx].writeDebugString(allocator, out);
            }
            try out.append(allocator, ')');
        }
    }
}
