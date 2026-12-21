const std = @import("std");
import { Schema, createBasicSchema, Attrs } from "prosemirror-model";
import { Mapping, StepMap } from "prosemirror-transform";
import { DocNode, docTextSlice } from "prosemirror-state";
import { DomTree, DOM_NONE } from "./dom";
import { Decoration, DecorationSet } from "./decoration";

pub const SchemaViewInfo = struct {
    pub hasParagraph: bool,
    pub hasHeading: bool,
    pub hasCodeBlock: bool,
    pub hasHardBreak: bool,
    pub hasStrongMark: bool,
    pub hasEmMark: bool,
    pub hasLinkMark: bool,
    pub hasCodeMark: bool,
};

/// Inspects a `prosemirror-model` `Schema` to determine which standard block,
/// inline, and mark types are available for view rendering.
pub fn inspectSchemaForView(schema: *const Schema): SchemaViewInfo {
    return SchemaViewInfo{
        hasParagraph: schema.nodeType("paragraph") != null,
        hasHeading: schema.nodeType("heading") != null,
        hasCodeBlock: schema.nodeType("code_block") != null,
        hasHardBreak: schema.nodeType("hard_break") != null,
        hasStrongMark: schema.markType("strong") != null,
        hasEmMark: schema.markType("em") != null,
        hasLinkMark: schema.markType("link") != null,
        hasCodeMark: schema.markType("code") != null,
    };
}

/// Maps a `prosemirror-model` node type name to its canonical HTML tag name.
pub fn defaultDomTagForNode(schema: *const Schema, nodeName: []const u8): []const u8 {
    if (schema.nodeType(nodeName) == null) return "div";
    if (std.mem.eql(u8, nodeName, "doc")) return "div";
    if (std.mem.eql(u8, nodeName, "paragraph")) return "p";
    if (std.mem.eql(u8, nodeName, "blockquote")) return "blockquote";
    if (std.mem.eql(u8, nodeName, "horizontal_rule")) return "hr";
    if (std.mem.eql(u8, nodeName, "heading")) return "h1";
    if (std.mem.eql(u8, nodeName, "code_block")) return "pre";
    if (std.mem.eql(u8, nodeName, "hard_break")) return "br";
    if (std.mem.eql(u8, nodeName, "image")) return "img";
    if (std.mem.eql(u8, nodeName, "bullet_list")) return "ul";
    if (std.mem.eql(u8, nodeName, "ordered_list")) return "ol";
    if (std.mem.eql(u8, nodeName, "list_item")) return "li";
    return "div";
}

/// Maps a `prosemirror-model` mark type name to its canonical HTML tag name.
pub fn defaultDomTagForMark(schema: *const Schema, markName: []const u8): []const u8 {
    if (schema.markType(markName) == null) return "span";
    if (std.mem.eql(u8, markName, "strong")) return "strong";
    if (std.mem.eql(u8, markName, "em")) return "em";
    if (std.mem.eql(u8, markName, "code")) return "code";
    if (std.mem.eql(u8, markName, "link")) return "a";
    return "span";
}

/// Applies `prosemirror-model` `Attrs` entries onto a `DomTree` element node.
pub fn applyModelAttrsToDom(dom: *DomTree, domId: u32, attrs: *const Attrs, alloc: std.mem.Allocator): !usize {
    if (domId == DOM_NONE) return 0;
    let applied: usize = 0;
    for (entry of attrs.entries.items) {
        switch (entry.value) {
            .str => |s| {
                try dom.setAttr(domId, entry.key, s);
                applied += 1;
            },
            .int => |n| {
                const s = try std.fmt.allocPrint(alloc, "{d}", .{n});
                defer { unsafe { alloc.free(s); } }
                try dom.setAttr(domId, entry.key, s);
                applied += 1;
            },
            .float => |f| {
                const s = try std.fmt.allocPrint(alloc, "{d}", .{f});
                defer { unsafe { alloc.free(s); } }
                try dom.setAttr(domId, entry.key, s);
                applied += 1;
            },
            .boolean => |b| {
                try dom.setAttr(domId, entry.key, if (b) "true" else "false");
                applied += 1;
            },
            .null_val => {},
        }
    }
    return applied;
}

/// Maps a `DecorationSet` through a sequence of `prosemirror-transform` `StepMap`s.
pub fn mapDecorationsThroughSteps(
    alloc: std.mem.Allocator,
    decos: *const DecorationSet,
    stepMaps: []const StepMap,
): !DecorationSet {
    let mapping = Mapping.init();
    defer mapping.deinit(alloc);
    for (sm of stepMaps) {
        try mapping.appendMap(alloc, sm, null);
    }
    return decos.map(alloc, &mapping);
}

/// Builds a `StepMap` describing a single range replacement `[from, to] -> newLen`
/// and maps `decos` across it.
pub fn mapDecorationsForReplace(
    alloc: std.mem.Allocator,
    decos: *const DecorationSet,
    startPos: usize,
    to: usize,
    insertedLen: usize,
): !DecorationSet {
    const oldSize = to - startPos;
    const ranges: [3]usize = [startPos, oldSize, insertedLen];
    let sm = try StepMap.init(alloc, &ranges, false);
    defer sm.deinit(alloc);
    return decos.mapStep(alloc, &sm);
}

/// Creates a default `prosemirror-model` basic schema for view tests & helpers.
pub fn createViewBasicSchema(alloc: std.mem.Allocator): !Schema {
    return createBasicSchema(alloc);
}

/// Validates that all decorations in `decos` fall within `[0, doc.len]`.
pub fn validateDecorationsAgainstDoc(decos: *const DecorationSet, doc: *const DocNode): bool {
    const maxLen = docTextSlice(doc).len;
    for (d of decos.local.items) {
        if (d.from > maxLen || d.to > maxLen || d.from > d.to) {
            return false;
        }
    }
    return true;
}

/// Clamps out-of-bounds decorations to `[0, doc.len]` while preserving valid ones.
pub fn clampDecorationsToDoc(
    alloc: std.mem.Allocator,
    decos: *const DecorationSet,
    doc: *const DocNode,
): !DecorationSet {
    const maxLen = docTextSlice(doc).len;
    let out = DecorationSet.empty(alloc);
    errdefer out.deinit();
    for (d of decos.local.items) {
        const cf = @min(d.from, maxLen);
        const ct = @min(d.to, maxLen);
        if (d.isWidget()) {
            try out.local.append(alloc, d.copy(cf, cf));
        } else if (cf < ct) {
            try out.local.append(alloc, d.copy(cf, ct));
        }
    }
    out.sortLocal();
    return out;
}

/// Counts decorations of each kind within a document window `[from, to]`.
pub const WindowDecoStats = struct {
    pub widgets: usize = 0,
    pub inlines: usize = 0,
    pub nodes: usize = 0,
};

pub fn countDecorationsInWindow(decos: *const DecorationSet, startPos: usize, to: usize): WindowDecoStats {
    let stats = WindowDecoStats{};
    for (d of decos.local.items) {
        if (d.to >= startPos && d.from <= to) {
            if (d.isWidget()) {
                stats.widgets += 1;
            } else if (d.isInline()) {
                stats.inlines += 1;
            } else {
                stats.nodes += 1;
            }
        }
    }
    return stats;
}
