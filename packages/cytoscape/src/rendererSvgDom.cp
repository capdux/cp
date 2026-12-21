// Cytoscape Structured SVG DOM Builder & Serializer (with <defs>, <g> layers, markers, and indented XML)
const std = @import("std");
import { appendXmlEscapedString } from "./util.cp";

pub struct SvgAttr {
    pub name: []u8,
    pub value: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.name); }
        unsafe { allocator.free(_.value); }
    }
}

pub struct SvgElement {
    pub tag: []u8,
    pub attrs: std.ArrayListUnmanaged(SvgAttr) = std.ArrayListUnmanaged(SvgAttr).empty,
    pub textContent: []u8 = "",
    pub children: std.ArrayListUnmanaged(usize) = std.ArrayListUnmanaged(usize).empty,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.tag); }
        let i: usize = 0;
        while (i < _.attrs.items.len) {
            _.attrs.items[i].deinit(allocator);
            i += 1;
        }
        _.attrs.deinit(allocator);
        if (_.textContent.len > 0) unsafe { allocator.free(_.textContent); }
        _.children.deinit(allocator);
    }
}

/// Arena-backed SVG DOM tree supporting nested `<g>` groups, `<defs>`, `<marker>`, `<path>`, `<text>`, and pretty XML serialization.
pub struct SvgDocument {
    pub nodes: std.ArrayListUnmanaged(SvgElement) = std.ArrayListUnmanaged(SvgElement).empty,
    pub rootIdx: usize = 0,

    pub static fn init(allocator: std.mem.Allocator, width: f64, height: f64, viewBox: []const u8): !SvgDocument {
        let doc = SvgDocument{};
        errdefer doc.deinit(allocator);
        const root = try doc.createElement(allocator, "svg");
        doc.rootIdx = root;
        try doc.setAttr(allocator, root, "xmlns", "http://www.w3.org/2000/svg");
        const wStr = try std.fmt.allocPrint(allocator, "{d:.0}", .{width});
        defer { unsafe { allocator.free(wStr); } }
        const hStr = try std.fmt.allocPrint(allocator, "{d:.0}", .{height});
        defer { unsafe { allocator.free(hStr); } }
        try doc.setAttr(allocator, root, "width", wStr);
        try doc.setAttr(allocator, root, "height", hStr);
        if (viewBox.len > 0) {
            try doc.setAttr(allocator, root, "viewBox", viewBox);
        }
        return doc;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.nodes.items.len) {
            _.nodes.items[i].deinit(allocator);
            i += 1;
        }
        _.nodes.deinit(allocator);
    }

    pub fn createElement(*_, allocator: std.mem.Allocator, tag: []const u8): !usize {
        const idx = _.nodes.items.len;
        try _.nodes.append(allocator, SvgElement{
            tag: try unsafe { allocator.dupe(u8, tag) },
        });
        return idx;
    }

    pub fn appendChild(*_, allocator: std.mem.Allocator, parentIdx: usize, childIdx: usize): !void {
        if (parentIdx >= _.nodes.items.len || childIdx >= _.nodes.items.len) return error.InvalidSvgNode;
        try _.nodes.items[parentIdx].children.append(allocator, childIdx);
    }

    pub fn setAttr(*_, allocator: std.mem.Allocator, nodeIdx: usize, name: []const u8, value: []const u8): !void {
        if (nodeIdx >= _.nodes.items.len) return error.InvalidSvgNode;
        let i: usize = 0;
        while (i < _.nodes.items[nodeIdx].attrs.items.len) {
            if (std.mem.eql(u8, _.nodes.items[nodeIdx].attrs.items[i].name, name)) {
                unsafe { allocator.free(_.nodes.items[nodeIdx].attrs.items[i].value); }
                _.nodes.items[nodeIdx].attrs.items[i].value = try unsafe { allocator.dupe(u8, value) };
                return;
            }
            i += 1;
        }
        const nCopy = try unsafe { allocator.dupe(u8, name) };
        errdefer { unsafe { allocator.free(nCopy); } }
        const vCopy = try unsafe { allocator.dupe(u8, value) };
        try _.nodes.items[nodeIdx].attrs.append(allocator, SvgAttr{ name: nCopy, value: vCopy });
    }

    pub fn setText(*_, allocator: std.mem.Allocator, nodeIdx: usize, text: []const u8): !void {
        if (nodeIdx >= _.nodes.items.len) return error.InvalidSvgNode;
        if (_.nodes.items[nodeIdx].textContent.len > 0) {
            unsafe { allocator.free(_.nodes.items[nodeIdx].textContent); }
        }
        _.nodes.items[nodeIdx].textContent = try unsafe { allocator.dupe(u8, text) };
    }

    /// Add a standard `<marker>` arrow definition inside `<defs>`.
    pub fn addArrowMarker(*_, allocator: std.mem.Allocator, defsIdx: usize, markerId: []const u8, colorHex: []const u8): !usize {
        const marker = try _.createElement(allocator, "marker");
        try _.setAttr(allocator, marker, "id", markerId);
        try _.setAttr(allocator, marker, "viewBox", "0 0 10 10");
        try _.setAttr(allocator, marker, "refX", "8");
        try _.setAttr(allocator, marker, "refY", "5");
        try _.setAttr(allocator, marker, "markerWidth", "6");
        try _.setAttr(allocator, marker, "markerHeight", "6");
        try _.setAttr(allocator, marker, "orient", "auto-start-reverse");

        const p = try _.createElement(allocator, "path");
        try _.setAttr(allocator, p, "d", "M 0 0 L 10 5 L 0 10 z");
        try _.setAttr(allocator, p, "fill", colorHex);
        try _.appendChild(allocator, marker, p);
        try _.appendChild(allocator, defsIdx, marker);
        return marker;
    }

    pub fn serialize(allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(allocator);
        if (_.nodes.items.len > 0) {
            try _.serializeNode(allocator, _.rootIdx, 0, &out);
        }
        return try out.toOwnedSlice(allocator);
    }

    fn serializeNode(allocator: std.mem.Allocator, nodeIdx: usize, indent: usize, out: *std.ArrayListUnmanaged(u8)): !void {
        const node = &_.nodes.items[nodeIdx];
        let sp: usize = 0;
        while (sp < indent) {
            try out.appendSlice(allocator, "  ");
            sp += 1;
        }
        try out.append(allocator, '<');
        try out.appendSlice(allocator, node.tag);
        for (a of node.attrs.items) {
            try out.append(allocator, ' ');
            try out.appendSlice(allocator, a.name);
            try out.appendSlice(allocator, "=\"");
            try appendXmlEscapedString(allocator, out, a.value);
            try out.append(allocator, '"');
        }

        if (node.children.items.len == 0 && node.textContent.len == 0) {
            try out.appendSlice(allocator, "/>\n");
            return;
        }

        try out.append(allocator, '>');
        if (node.textContent.len > 0) {
            try appendXmlEscapedString(allocator, out, node.textContent);
        }
        if (node.children.items.len > 0) {
            try out.append(allocator, '\n');
            for (cIdx of node.children.items) {
                try _.serializeNode(allocator, cIdx, indent + 1, out);
            }
            sp = 0;
            while (sp < indent) {
                try out.appendSlice(allocator, "  ");
                sp += 1;
            }
        }
        try out.appendSlice(allocator, "</");
        try out.appendSlice(allocator, node.tag);
        try out.appendSlice(allocator, ">\n");
    }
}
