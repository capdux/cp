// Cytoscape Structured SVG DOM Builder & Serializer (with <defs>, <g> layers, markers, and indented XML)
const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";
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
    pub attrs: ManagedVec<SvgAttr> = ManagedVec<SvgAttr>.init(std.heap.page_allocator),
    pub textContent: []u8 = "",
    pub children: ManagedVec<usize> = ManagedVec<usize>.init(std.heap.page_allocator),

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.tag); }
        let i: usize = 0;
        while (i < _.attrs.items.len) {
            _.attrs.items[i].deinit(allocator);
            i += 1;
        }
        _.attrs.deinit();
        if (_.textContent.len > 0) unsafe { allocator.free(_.textContent); }
        _.children.deinit();
    }
}

/// Arena-backed SVG DOM tree supporting nested `<g>` groups, `<defs>`, `<marker>`, `<path>`, `<text>`, and pretty XML serialization.
pub struct SvgDocument {
    pub nodes: ManagedVec<SvgElement> = ManagedVec<SvgElement>.init(std.heap.page_allocator),
    pub rootIdx: usize = 0,

    pub static fn init(allocator: std.mem.Allocator, width: f64, height: f64, viewBox: []const u8): !SvgDocument {
        let doc = SvgDocument{
            nodes: ManagedVec<SvgElement>.init(allocator),
        };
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
        _.nodes.deinit();
    }

    pub fn createElement(*_, allocator: std.mem.Allocator, tag: []const u8): !usize {
        if (_.nodes.capacity() == 0 && _.nodes.length() == 0) _.nodes.alloc = allocator;
        const idx = _.nodes.items.len;
        try _.nodes.push(SvgElement{
            tag: try unsafe { allocator.dupe(u8, tag) },
            attrs: ManagedVec<SvgAttr>.init(allocator),
            children: ManagedVec<usize>.init(allocator),
        });
        return idx;
    }

    pub fn appendChild(*_, allocator: std.mem.Allocator, parentIdx: usize, childIdx: usize): !void {
        if (parentIdx >= _.nodes.items.len || childIdx >= _.nodes.items.len) return error.InvalidSvgNode;
        if (_.nodes.items[parentIdx].children.capacity() == 0 && _.nodes.items[parentIdx].children.length() == 0) {
            _.nodes.items[parentIdx].children.alloc = allocator;
        }
        try _.nodes.items[parentIdx].children.push(childIdx);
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
        if (_.nodes.items[nodeIdx].attrs.capacity() == 0 && _.nodes.items[nodeIdx].attrs.length() == 0) {
            _.nodes.items[nodeIdx].attrs.alloc = allocator;
        }
        try _.nodes.items[nodeIdx].attrs.push(SvgAttr{ name: nCopy, value: vCopy });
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
        let out = OwnedBytes.init(allocator);
        if (_.nodes.items.len > 0) {
            try _.serializeNode(allocator, _.rootIdx, 0, &out);
        }
        return try out.toOwnedSlice();
    }

    fn serializeNode(allocator: std.mem.Allocator, nodeIdx: usize, indent: usize, out: *OwnedBytes): !void {
        const node = &_.nodes.items[nodeIdx];
        let sp: usize = 0;
        while (sp < indent) {
            try out.appendSlice("  ");
            sp += 1;
        }
        try out.appendByte('<');
        try out.appendSlice(node.tag);
        for (a of node.attrs.items) {
            try out.appendByte(' ');
            try out.appendSlice(a.name);
            try out.appendSlice("=\"");
            try appendXmlEscapedString(allocator, out, a.value);
            try out.appendByte('"');
        }

        if (node.children.items.len == 0 && node.textContent.len == 0) {
            try out.appendSlice("/>\n");
            return;
        }

        try out.appendByte('>');
        if (node.textContent.len > 0) {
            try appendXmlEscapedString(allocator, out, node.textContent);
        }
        if (node.children.items.len > 0) {
            try out.appendByte('\n');
            for (cIdx of node.children.items) {
                try _.serializeNode(allocator, cIdx, indent + 1, out);
            }
            sp = 0;
            while (sp < indent) {
                try out.appendSlice("  ");
                sp += 1;
            }
        }
        try out.appendSlice("</");
        try out.appendSlice(node.tag);
        try out.appendSlice(">\n");
    }
}
