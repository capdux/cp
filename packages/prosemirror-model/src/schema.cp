import { ModelError, Attrs, AttrValue } from "./attrs.cp";
import { Mark, freeMarkSet } from "./mark.cp";
import { ContentAutomaton, ContentMatch, TypeGroupEntry } from "./content.cp";
const std = @import("std");

import { ManagedVec } from "cap:col";

pub struct AttributeSpec {
    pub name: []const u8 = "",
    pub has_default: bool = true,
    pub default_val: AttrValue = AttrValue.initNull(),
}

pub struct Attribute {
    pub name: []u8 = "",
    pub has_default: bool = true,
    pub default_val: AttrValue = AttrValue.initNull(),

    pub static fn init(allocator: std.mem.Allocator, spec: AttributeSpec): !Attribute {
        return Attribute{
            name: try unsafe { allocator.dupe(u8, spec.name) },
            has_default: spec.has_default,
            default_val: try spec.default_val.clone(allocator),
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.name.len > 0) unsafe { allocator.free(_.name); }
        _.default_val.deinit(allocator);
        _.name = "";
    }

    pub fn isRequired(): bool {
        return !_.has_default;
    }
}

pub struct NodeSpec {
    pub name: []const u8 = "",
    pub content: []const u8 = "",
    pub marks: ([]const u8)? = null,
    pub group: []const u8 = "",
    pub inline_node: bool = false,
    pub atom: bool = false,
    pub attrs: []const AttributeSpec = [],
    pub selectable: bool = true,
    pub draggable: bool = false,
    pub code: bool = false,
    pub whitespace_pre: bool = false,
    pub defining_as_context: bool = false,
    pub defining_for_content: bool = false,
    pub isolating: bool = false,
    pub table_role: []const u8 = "",
    pub dom_tag: []const u8 = "",
}

pub struct MarkSpec {
    pub name: []const u8 = "",
    pub attrs: []const AttributeSpec = [],
    pub inclusive: bool = true,
    pub excludes: ([]const u8)? = null,
    pub group: []const u8 = "",
    pub spanning: bool = true,
    pub code: bool = false,
    pub dom_tag: []const u8 = "",
}

pub struct SchemaSpec {
    pub nodes: []const NodeSpec = [],
    pub marks: []const MarkSpec = [],
    pub top_node: []const u8 = "doc",
}

pub struct NodeType {
    pub name: []u8 = "",
    pub content_expr: []u8 = "",
    pub marks_expr: []u8 = "",
    pub has_marks_expr: bool = false,
    pub group: []u8 = "",
    pub table_role: []u8 = "",
    pub dom_tag: []u8 = "",
    pub is_block: bool = false,
    pub is_inline: bool = false,
    pub is_text: bool = false,
    pub is_leaf: bool = false,
    pub is_atom: bool = false,
    pub selectable: bool = true,
    pub draggable: bool = false,
    pub code: bool = false,
    pub whitespace_pre: bool = false,
    pub defining_as_context: bool = false,
    pub defining_for_content: bool = false,
    pub isolating: bool = false,
    pub attrs: std.ArrayList(Attribute) = std.ArrayList(Attribute).empty,
    pub default_attrs: Attrs = Attrs.init(),
    pub has_required_attrs: bool = false,
    pub automaton: ContentAutomaton = ContentAutomaton.init(),
    pub allowed_marks: std.ArrayList([]u8) = std.ArrayList([]u8).empty,
    pub allows_all_marks: bool = false,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.name.len > 0) unsafe { allocator.free(_.name); }
        if (_.content_expr.len > 0) unsafe { allocator.free(_.content_expr); }
        if (_.marks_expr.len > 0) unsafe { allocator.free(_.marks_expr); }
        if (_.group.len > 0) unsafe { allocator.free(_.group); }
        if (_.table_role.len > 0) unsafe { allocator.free(_.table_role); }
        if (_.dom_tag.len > 0) unsafe { allocator.free(_.dom_tag); }
        for (i of 0.._.attrs.items.len) {
            _.attrs.items[@as(usize, @intCast(i))].deinit(allocator);
        }
        _.attrs.deinit(allocator);
        _.default_attrs.deinit(allocator);
        _.automaton.deinit(allocator);
        for (m of _.allowed_marks.items) unsafe { allocator.free(m); }
        _.allowed_marks.deinit(allocator);
    }

    pub fn contentMatch(): ContentMatch {
        const auto_ptr = &_.automaton;
        return ContentAutomaton.startMatch(auto_ptr);
    }

    pub fn inlineContent(): bool {
        return _.automaton.inline_content;
    }

    pub fn isTextblock(): bool {
        return _.is_block && _.inlineContent();
    }

    pub fn isInGroup(grp: []const u8): bool {
        if (_.group.len == 0) return false;
        let it = std.mem.splitScalar(u8, _.group, ' ');
        while (tok := it.next()) {
            if (tok.len > 0 && std.mem.eql(u8, tok, grp)) return true;
        }
        return false;
    }

    pub fn computeAttrs(allocator: std.mem.Allocator, provided: Attrs?): !Attrs {
        if (provided == null) {
            if (_.has_required_attrs) return ModelError.InvalidContent;
            return try _.default_attrs.clone(allocator);
        }
        const src = provided.?;
        let out = Attrs.init();
        errdefer out.deinit(allocator);
        for (attr of _.attrs.items) {
            if (val := src.get(attr.name)) {
                try out.set(allocator, attr.name, val);
            } else if (attr.has_default) {
                try out.set(allocator, attr.name, attr.default_val);
            } else {
                return ModelError.InvalidContent;
            }
        }
        // Preserve any extra attrs provided when spec didn't enumerate them
        for (entry of src.entries.items) {
            if (!out.has(entry.key)) {
                try out.set(allocator, entry.key, entry.value);
            }
        }
        return out;
    }

    pub fn allowsMarkType(mark_type_name: []const u8): bool {
        if (_.allows_all_marks) return true;
        for (m of _.allowed_marks.items) {
            if (std.mem.eql(u8, m, mark_type_name)) return true;
        }
        return false;
    }

    pub fn allowsMarks(marks: []const Mark): bool {
        if (_.allows_all_marks) return true;
        for (m of marks) {
            if (!_.allowsMarkType(m.type_name)) return false;
        }
        return true;
    }

    pub fn allowedMarks(allocator: std.mem.Allocator, marks: []const Mark): ![]Mark {
        let out = std.ArrayList(Mark).empty;
        errdefer {
            for (i of 0..out.items.len) {
                out.items[@as(usize, @intCast(i))].deinit(allocator);
            }
            out.deinit(allocator);
        }
        for (m of marks) {
            if (_.allowsMarkType(m.type_name)) {
                try out.append(allocator, try m.clone(allocator));
            }
        }
        return try out.toOwnedSlice(allocator);
    }

    pub fn validContent(child_type_names: []const []const u8): bool {
        const result = _.contentMatch().matchTypeSequence(child_type_names) orelse return false;
        return result.validEnd();
    }
}

pub struct MarkType {
    pub name: []u8 = "",
    pub rank: usize = 0,
    pub group: []u8 = "",
    pub excludes: []u8 = "",
    pub dom_tag: []u8 = "",
    pub inclusive: bool = true,
    pub spanning: bool = true,
    pub code: bool = false,
    pub attrs: std.ArrayList(Attribute) = std.ArrayList(Attribute).empty,
    pub default_attrs: Attrs = Attrs.init(),
    pub has_required_attrs: bool = false,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.name.len > 0) unsafe { allocator.free(_.name); }
        if (_.group.len > 0) unsafe { allocator.free(_.group); }
        if (_.excludes.len > 0) unsafe { allocator.free(_.excludes); }
        if (_.dom_tag.len > 0) unsafe { allocator.free(_.dom_tag); }
        for (i of 0.._.attrs.items.len) {
            _.attrs.items[@as(usize, @intCast(i))].deinit(allocator);
        }
        _.attrs.deinit(allocator);
        _.default_attrs.deinit(allocator);
    }

    pub fn create(allocator: std.mem.Allocator, provided: Attrs?): !Mark {
        let computed = Attrs.init();
        errdefer computed.deinit(allocator);
        if (src := provided) {
            for (attr of _.attrs.items) {
                if (val := src.get(attr.name)) {
                    try computed.set(allocator, attr.name, val);
                } else if (attr.has_default) {
                    try computed.set(allocator, attr.name, attr.default_val);
                } else {
                    return ModelError.InvalidContent;
                }
            }
            for (entry of src.entries.items) {
                if (!computed.has(entry.key)) {
                    try computed.set(allocator, entry.key, entry.value);
                }
            }
        } else {
            if (_.has_required_attrs) return ModelError.InvalidContent;
            computed = try _.default_attrs.clone(allocator);
        }
        defer computed.deinit(allocator);
        return try Mark.init(allocator, _.name, _.rank, _.excludes, computed);
    }

    pub fn isInSet(set: []const Mark): Mark? {
        for (m of set) {
            if (std.mem.eql(u8, m.type_name, _.name)) return m;
        }
        return null;
    }

    pub fn removeFromSet(allocator: std.mem.Allocator, set: []const Mark): ![]Mark {
        let out = std.ArrayList(Mark).empty;
        errdefer {
            for (i of 0..out.items.len) {
                out.items[@as(usize, @intCast(i))].deinit(allocator);
            }
            out.deinit(allocator);
        }
        for (m of set) {
            if (!std.mem.eql(u8, m.type_name, _.name)) {
                try out.append(allocator, try m.clone(allocator));
            }
        }
        return try out.toOwnedSlice(allocator);
    }

    pub fn excludesMark(other: *const MarkType): bool {
        if (_.excludes.len == 0) return false;
        if (std.mem.eql(u8, _.excludes, "_")) return true;
        let it = std.mem.splitScalar(u8, _.excludes, ' ');
        while (tok := it.next()) {
            if (tok.len > 0 && std.mem.eql(u8, tok, other.name)) return true;
            if (tok.len > 0 && other.isInGroup(tok)) return true;
        }
        return false;
    }

    pub fn isInGroup(grp: []const u8): bool {
        if (_.group.len == 0) return false;
        let it = std.mem.splitScalar(u8, _.group, ' ');
        while (tok := it.next()) {
            if (tok.len > 0 && std.mem.eql(u8, tok, grp)) return true;
        }
        return false;
    }
}

pub struct Schema {
    pub top_node_name: []u8 = "",
    pub nodes: std.ArrayList(NodeType) = std.ArrayList(NodeType).empty,
    pub marks: std.ArrayList(MarkType) = std.ArrayList(MarkType).empty,

    pub static fn init(allocator: std.mem.Allocator, spec: SchemaSpec): !Schema {
        let s = Schema{
            top_node_name: try unsafe { allocator.dupe(u8, if (spec.top_node.len > 0) spec.top_node else "doc") },
            nodes: std.ArrayList(NodeType).empty,
            marks: std.ArrayList(MarkType).empty,
        };
        errdefer s.deinit(allocator);

        // 1. Compile mark types
        for (i of 0..spec.marks.len) {
            const idx = @as(usize, @intCast(i));
            const mspec = spec.marks[idx];
            let mt = MarkType{
                name: try unsafe { allocator.dupe(u8, mspec.name) },
                rank: idx,
                group: try unsafe { allocator.dupe(u8, mspec.group) },
                excludes: try unsafe { allocator.dupe(u8, mspec.excludes orelse mspec.name) },
                dom_tag: try unsafe { allocator.dupe(u8, mspec.dom_tag) },
                inclusive: mspec.inclusive,
                spanning: mspec.spanning,
                code: mspec.code,
                attrs: std.ArrayList(Attribute).empty,
                default_attrs: Attrs.init(),
                has_required_attrs: false,
            };
            errdefer mt.deinit(allocator);
            for (aspec of mspec.attrs) {
                const attr = try Attribute.init(allocator, aspec);
                if (attr.isRequired()) {
                    mt.has_required_attrs = true;
                } else {
                    try mt.default_attrs.set(allocator, attr.name, attr.default_val);
                }
                try mt.attrs.append(allocator, attr);
            }
            try s.marks.append(allocator, mt);
        }

        // 2. Compile node types (pass 1: metadata + attrs)
        for (nspec of spec.nodes) {
            const is_text = std.mem.eql(u8, nspec.name, "text");
            const is_inline = is_text || nspec.inline_node;
            const is_block = !is_inline && !std.mem.eql(u8, nspec.name, s.top_node_name);
            const is_leaf = nspec.content.len == 0;
            const is_atom = is_leaf || nspec.atom;

            let nt = NodeType{
                name: try unsafe { allocator.dupe(u8, nspec.name) },
                content_expr: try unsafe { allocator.dupe(u8, nspec.content) },
                marks_expr: try unsafe { allocator.dupe(u8, nspec.marks orelse "") },
                has_marks_expr: nspec.marks != null,
                group: try unsafe { allocator.dupe(u8, nspec.group) },
                table_role: try unsafe { allocator.dupe(u8, nspec.table_role) },
                dom_tag: try unsafe { allocator.dupe(u8, nspec.dom_tag) },
                is_block: is_block,
                is_inline: is_inline,
                is_text: is_text,
                is_leaf: is_leaf,
                is_atom: is_atom,
                selectable: nspec.selectable,
                draggable: nspec.draggable,
                code: nspec.code,
                whitespace_pre: nspec.whitespace_pre || nspec.code,
                defining_as_context: nspec.defining_as_context,
                defining_for_content: nspec.defining_for_content,
                isolating: nspec.isolating,
                attrs: std.ArrayList(Attribute).empty,
                default_attrs: Attrs.init(),
                has_required_attrs: false,
                automaton: ContentAutomaton.init(),
                allowed_marks: std.ArrayList([]u8).empty,
                allows_all_marks: false,
            };
            errdefer nt.deinit(allocator);
            for (aspec of nspec.attrs) {
                const attr = try Attribute.init(allocator, aspec);
                if (attr.isRequired()) {
                    nt.has_required_attrs = true;
                } else {
                    try nt.default_attrs.set(allocator, attr.name, attr.default_val);
                }
                try nt.attrs.append(allocator, attr);
            }
            try s.nodes.append(allocator, nt);
        }

        // 3. Build group map for content expression compilation
        let group_names = ManagedVec<[]const u8>.init(allocator);
        for (nt of s.nodes.items) {
            if (nt.group.len > 0) {
                let it = std.mem.splitScalar(u8, nt.group, ' ');
                while (tok := it.next()) {
                    if (tok.len == 0) continue;
                    let seen = false;
                    for (gn of group_names.items) {
                        if (std.mem.eql(u8, gn, tok)) {
                            seen = true;
                            break;
                        }
                    }
                    if (!seen) try group_names.push(tok);
                }
            }
        }

        let group_members = std.ArrayList(std.ArrayList([]const u8)).empty;
        defer {
            for (i of 0..group_members.items.len) {
                group_members.items[@as(usize, @intCast(i))].deinit(allocator);
            }
            group_members.deinit(allocator);
        }
        let group_entries = ManagedVec<TypeGroupEntry>.init(allocator);

        for (gn of group_names.items) {
            let mems = ManagedVec<[]const u8>.init(allocator);
            for (nt of s.nodes.items) {
                if (nt.isInGroup(gn)) {
                    try mems.push(nt.name);
                }
            }
            try group_members.append(allocator, mems);
        }
        for (i of 0..group_names.items.len) {
            const idx = @as(usize, @intCast(i));
            try group_entries.push(TypeGroupEntry{
                name: group_names.items[idx],
                members: group_members.items[idx].items,
            });
        }
        for (nt of s.nodes.items) {
            try group_entries.push(TypeGroupEntry{
                name: nt.name,
                members: [],
                is_text: nt.is_text,
                is_inline: nt.is_inline,
                has_required_attrs: nt.has_required_attrs,
            });
        }

        // 4. Compile content expressions & allowed marks for each node type
        for (i of 0..s.nodes.items.len) {
            const idx = @as(usize, @intCast(i));
            s.nodes.items[idx].automaton = try ContentAutomaton.parse(
                allocator,
                s.nodes.items[idx].content_expr,
                group_entries.items,
            );
            let nt = &s.nodes.items[idx];
            if (nt.has_marks_expr) {
                if (std.mem.eql(u8, nt.marks_expr, "_")) {
                    nt.allows_all_marks = true;
                } else if (nt.marks_expr.len > 0) {
                    let it = std.mem.splitScalar(u8, nt.marks_expr, ' ');
                    while (tok := it.next()) {
                        if (tok.len == 0) continue;
                        for (mt of s.marks.items) {
                            if (std.mem.eql(u8, mt.name, tok) || mt.isInGroup(tok)) {
                                try nt.allowed_marks.append(allocator, try unsafe { allocator.dupe(u8, mt.name) });
                            }
                        }
                    }
                }
            } else {
                // Default ProseMirror rule: inlineContent nodes allow all marks unless code:true
                nt.allows_all_marks = nt.inlineContent() && !nt.code;
            }
        }

        return s;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.top_node_name.len > 0) unsafe { allocator.free(_.top_node_name); }
        for (i of 0.._.nodes.items.len) {
            _.nodes.items[@as(usize, @intCast(i))].deinit(allocator);
        }
        _.nodes.deinit(allocator);
        for (i of 0.._.marks.items.len) {
            _.marks.items[@as(usize, @intCast(i))].deinit(allocator);
        }
        _.marks.deinit(allocator);
    }

    pub fn nodeType(name: []const u8): (*const NodeType)? {
        const items = _.nodes.items;
        for (i of 0..items.len) {
            const idx = @as(usize, @intCast(i));
            if (std.mem.eql(u8, items[idx].name, name)) {
                return &items[idx];
            }
        }
        return null;
    }

    pub fn markType(name: []const u8): (*const MarkType)? {
        const items = _.marks.items;
        for (i of 0..items.len) {
            const idx = @as(usize, @intCast(i));
            if (std.mem.eql(u8, items[idx].name, name)) {
                return &items[idx];
            }
        }
        return null;
    }

    pub fn topNodeType(): (*const NodeType)? {
        return _.nodeType(_.top_node_name);
    }

    pub fn mark(allocator: std.mem.Allocator, name: []const u8, attrs: Attrs?): !Mark {
        const mt = _.markType(name) orelse return ModelError.UnknownMarkType;
        return try mt.create(allocator, attrs);
    }
}

/// Convenience helper creating a standard ProseMirror basic schema (doc, paragraph, blockquote,
/// horizontal_rule, heading, code_block, text, image, hard_break + strong, em, code, link marks).
pub fn createBasicSchema(allocator: std.mem.Allocator): !Schema {
    const heading_attrs: [1]AttributeSpec = [
        AttributeSpec{ name: "level", has_default: true, default_val: AttrValue.initInt(1) },
    ];
    const image_attrs: [3]AttributeSpec = [
        AttributeSpec{ name: "src", has_default: false },
        AttributeSpec{ name: "alt", has_default: true, default_val: AttrValue.initNull() },
        AttributeSpec{ name: "title", has_default: true, default_val: AttrValue.initNull() },
    ];
    const link_attrs: [2]AttributeSpec = [
        AttributeSpec{ name: "href", has_default: false },
        AttributeSpec{ name: "title", has_default: true, default_val: AttrValue.initNull() },
    ];

    const nodes: [9]NodeSpec = [
        NodeSpec{ name: "doc", content: "block+" },
        NodeSpec{ name: "paragraph", content: "inline*", group: "block", dom_tag: "p" },
        NodeSpec{ name: "blockquote", content: "block+", group: "block", defining_as_context: true, dom_tag: "blockquote" },
        NodeSpec{ name: "horizontal_rule", group: "block", dom_tag: "hr" },
        NodeSpec{ name: "heading", content: "inline*", group: "block", attrs: &heading_attrs, defining_as_context: true, dom_tag: "h1" },
        NodeSpec{ name: "code_block", content: "text*", marks: "", group: "block", code: true, defining_as_context: true, dom_tag: "pre" },
        NodeSpec{ name: "text", group: "inline", inline_node: true },
        NodeSpec{ name: "image", group: "inline", inline_node: true, attrs: &image_attrs, draggable: true, dom_tag: "img" },
        NodeSpec{ name: "hard_break", group: "inline", inline_node: true, selectable: false, dom_tag: "br" },
    ];
    const marks: [4]MarkSpec = [
        MarkSpec{ name: "link", attrs: &link_attrs, inclusive: false, dom_tag: "a" },
        MarkSpec{ name: "em", dom_tag: "em" },
        MarkSpec{ name: "strong", dom_tag: "strong" },
        MarkSpec{ name: "code", code: true, dom_tag: "code" },
    ];
    return try Schema.init(allocator, SchemaSpec{
        nodes: &nodes,
        marks: &marks,
        top_node: "doc",
    });
}
