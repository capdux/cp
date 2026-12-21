import { eqIgnoreCase, trim } from "cap:ascii";
import { ModelError, Attrs, AttrValue } from "./attrs.cp";
import { Mark, cloneMarkSet, freeMarkSet } from "./mark.cp";
import { Schema, NodeType, MarkType } from "./schema.cp";
import { Node, Fragment } from "./node.cp";
import { Slice } from "./replace.cp";
const std = @import("std");

pub enum DomNodeKind {
    Element,
    Text,
    DocumentFragment,
}

pub struct DomAttr {
    pub name: []u8 = "",
    pub value: []u8 = "",
}

pub struct DomNode {
    pub kind: DomNodeKind = DomNodeKind.Element,
    pub tag: []u8 = "",
    pub text: []u8 = "",
    pub attrs: std.ArrayList(DomAttr) = std.ArrayList(DomAttr).empty,
    pub children: std.ArrayList(DomNode) = std.ArrayList(DomNode).empty,

    pub static fn createElement(allocator: std.mem.Allocator, tag_name: []const u8): !DomNode {
        return DomNode{
            kind: DomNodeKind.Element,
            tag: try unsafe { allocator.dupe(u8, tag_name) },
            text: "",
            attrs: std.ArrayList(DomAttr).empty,
            children: std.ArrayList(DomNode).empty,
        };
    }

    pub static fn createText(allocator: std.mem.Allocator, text_val: []const u8): !DomNode {
        return DomNode{
            kind: DomNodeKind.Text,
            tag: "",
            text: try unsafe { allocator.dupe(u8, text_val) },
            attrs: std.ArrayList(DomAttr).empty,
            children: std.ArrayList(DomNode).empty,
        };
    }

    pub static fn createFragment(): DomNode {
        return DomNode{
            kind: DomNodeKind.DocumentFragment,
            tag: "",
            text: "",
            attrs: std.ArrayList(DomAttr).empty,
            children: std.ArrayList(DomNode).empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.tag.len > 0) unsafe { allocator.free(_.tag); }
        if (_.text.len > 0) unsafe { allocator.free(_.text); }
        for (i of 0.._.attrs.items.len) {
            const idx = @as(usize, @intCast(i));
            unsafe { allocator.free(_.attrs.items[idx].name); }
            unsafe { allocator.free(_.attrs.items[idx].value); }
        }
        _.attrs.deinit(allocator);
        for (i of 0.._.children.items.len) {
            _.children.items[@as(usize, @intCast(i))].deinit(allocator);
        }
        _.children.deinit(allocator);
        _.tag = "";
        _.text = "";
    }

    pub fn setAttr(*_, allocator: std.mem.Allocator, name: []const u8, value: []const u8): !void {
        for (i of 0.._.attrs.items.len) {
            const idx = @as(usize, @intCast(i));
            if (eqIgnoreCase(_.attrs.items[idx].name, name)) {
                unsafe { allocator.free(_.attrs.items[idx].value); }
                _.attrs.items[idx].value = try unsafe { allocator.dupe(u8, value) };
                return;
            }
        }
        const n = try unsafe { allocator.dupe(u8, name) };
        errdefer { unsafe { allocator.free(n); } }
        const v = try unsafe { allocator.dupe(u8, value) };
        try _.attrs.append(allocator, DomAttr{ name: n, value: v });
    }

    pub fn getAttr(name: []const u8): ([]const u8)? {
        for (a of _.attrs.items) {
            if (eqIgnoreCase(a.name, name)) return a.value;
        }
        return null;
    }

    pub fn appendChild(*_, allocator: std.mem.Allocator, child: DomNode): !void {
        try _.children.append(allocator, child);
    }

    pub fn toHtml(allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(allocator);
        try _.writeHtml(allocator, &out);
        return try out.toOwnedSlice(allocator);
    }

    fn writeHtml(allocator: std.mem.Allocator, out: *std.ArrayList(u8)): !void {
        switch (_.kind) {
            .Text => {
                try appendEscapedHtml(allocator, out, _.text);
            }
            .DocumentFragment => {
                for (ch of _.children.items) {
                    try ch.writeHtml(allocator, out);
                }
            }
            .Element => {
                try out.append(allocator, '<');
                try out.appendSlice(allocator, _.tag);
                for (a of _.attrs.items) {
                    try out.append(allocator, ' ');
                    try out.appendSlice(allocator, a.name);
                    try out.appendSlice(allocator, "=\"");
                    try appendEscapedAttr(allocator, out, a.value);
                    try out.append(allocator, '"');
                }
                if (isVoidHtmlTag(_.tag)) {
                    try out.append(allocator, '>');
                    return;
                }
                try out.append(allocator, '>');
                for (ch of _.children.items) {
                    try ch.writeHtml(allocator, out);
                }
                try out.appendSlice(allocator, "</");
                try out.appendSlice(allocator, _.tag);
                try out.append(allocator, '>');
            }
        }
    }
}

fn isVoidHtmlTag(tag: []const u8): bool {
    return eqIgnoreCase(tag, "br") ||
        eqIgnoreCase(tag, "hr") ||
        eqIgnoreCase(tag, "img") ||
        eqIgnoreCase(tag, "input") ||
        eqIgnoreCase(tag, "col") ||
        eqIgnoreCase(tag, "meta") ||
        eqIgnoreCase(tag, "link");
}

fn appendEscapedHtml(allocator: std.mem.Allocator, out: *std.ArrayList(u8), text: []const u8): !void {
    for (c of text) {
        if (c == '&') {
            try out.appendSlice(allocator, "&amp;");
        } else if (c == '<') {
            try out.appendSlice(allocator, "&lt;");
        } else if (c == '>') {
            try out.appendSlice(allocator, "&gt;");
        } else {
            try out.append(allocator, c);
        }
    }
}

fn appendEscapedAttr(allocator: std.mem.Allocator, out: *std.ArrayList(u8), text: []const u8): !void {
    for (c of text) {
        if (c == '&') {
            try out.appendSlice(allocator, "&amp;");
        } else if (c == '"') {
            try out.appendSlice(allocator, "&quot;");
        } else if (c == '<') {
            try out.appendSlice(allocator, "&lt;");
        } else if (c == '>') {
            try out.appendSlice(allocator, "&gt;");
        } else {
            try out.append(allocator, c);
        }
    }
}

fn decodeHtmlEntities(allocator: std.mem.Allocator, raw: []const u8): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < raw.len) {
        if (raw[i] == '&') {
            if (std.mem.startsWith(u8, raw[i..], "&amp;")) {
                try out.append(allocator, '&');
                i += 5;
                continue;
            } else if (std.mem.startsWith(u8, raw[i..], "&lt;")) {
                try out.append(allocator, '<');
                i += 4;
                continue;
            } else if (std.mem.startsWith(u8, raw[i..], "&gt;")) {
                try out.append(allocator, '>');
                i += 4;
                continue;
            } else if (std.mem.startsWith(u8, raw[i..], "&quot;")) {
                try out.append(allocator, '"');
                i += 6;
                continue;
            } else if (std.mem.startsWith(u8, raw[i..], "&#39;") || std.mem.startsWith(u8, raw[i..], "&apos;")) {
                try out.append(allocator, '\'');
                i += if (raw[i + 1] == '#') @as(usize, 5) else @as(usize, 6);
                continue;
            }
        }
        try out.append(allocator, raw[i]);
        i += 1;
    }
    return try out.toOwnedSlice(allocator);
}

/// Lightweight HTML fragment parser producing a DomNode tree.
pub fn parseHtmlFragment(allocator: std.mem.Allocator, html: []const u8): !DomNode {
    let root = DomNode.createFragment();
    errdefer root.deinit(allocator);
    let pos: usize = 0;
    try parseHtmlChildren(allocator, html, &pos, &root, "");
    return root;
}

fn parseHtmlChildren(
    allocator: std.mem.Allocator,
    html: []const u8,
    pos: *usize,
    parent: *DomNode,
    closing_tag: []const u8,
): !void {
    while (pos.* < html.len) {
        const lt = std.mem.indexOfScalarPos(u8, html, pos.*, '<');
        if (lt == null) {
            if (pos.* < html.len) {
                const decoded = try decodeHtmlEntities(allocator, html[pos.*..]);
                defer { unsafe { allocator.free(decoded); } }
                try parent.appendChild(allocator, try DomNode.createText(allocator, decoded));
            }
            pos.* = html.len;
            return;
        }
        if (lt.? > pos.*) {
            const decoded = try decodeHtmlEntities(allocator, html[pos.*..lt.?]);
            defer { unsafe { allocator.free(decoded); } }
            try parent.appendChild(allocator, try DomNode.createText(allocator, decoded));
        }
        pos.* = lt.? + 1;
        if (pos.* >= html.len) return;

        // Comment <!-- ... -->
        if (std.mem.startsWith(u8, html[pos.*..], "!--")) {
            if (end_c := std.mem.indexOfPos(u8, html, pos.* + 3, "-->")) {
                pos.* = end_c + 3;
            } else {
                pos.* = html.len;
            }
            continue;
        }

        // Closing tag </tag>
        if (html[pos.*] == '/') {
            pos.* += 1;
            const t_start = pos.*;
            while (pos.* < html.len && html[pos.*] != '>' && html[pos.*] != ' ') pos.* += 1;
            const ctag = trim(html[t_start..pos.*]);
            while (pos.* < html.len && html[pos.*] != '>') pos.* += 1;
            if (pos.* < html.len) pos.* += 1;
            if (closing_tag.len > 0 && eqIgnoreCase(ctag, closing_tag)) {
                return;
            }
            continue;
        }

        // Opening tag <tag attr="val" ...>
        const tag_start = pos.*;
        while (pos.* < html.len) {
            const c = html[pos.*];
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '/' || c == '>') break;
            pos.* += 1;
        }
        const tag_name = html[tag_start..pos.*];
        if (tag_name.len == 0) continue;

        let elem = try DomNode.createElement(allocator, tag_name);
        errdefer elem.deinit(allocator);

        let self_closing = false;
        while (pos.* < html.len) {
            while (pos.* < html.len && (html[pos.*] == ' ' || html[pos.*] == '\t' || html[pos.*] == '\r' || html[pos.*] == '\n')) {
                pos.* += 1;
            }
            if (pos.* >= html.len) break;
            if (html[pos.*] == '>') {
                pos.* += 1;
                break;
            }
            if (html[pos.*] == '/') {
                self_closing = true;
                pos.* += 1;
                if (pos.* < html.len && html[pos.*] == '>') pos.* += 1;
                break;
            }
            const a_start = pos.*;
            while (pos.* < html.len && html[pos.*] != '=' && html[pos.*] != ' ' && html[pos.*] != '>' && html[pos.*] != '/') {
                pos.* += 1;
            }
            const aname = html[a_start..pos.*];
            while (pos.* < html.len && html[pos.*] == ' ') pos.* += 1;
            if (pos.* < html.len && html[pos.*] == '=') {
                pos.* += 1;
                while (pos.* < html.len && html[pos.*] == ' ') pos.* += 1;
                let aval: []const u8 = "";
                if (pos.* < html.len && (html[pos.*] == '"' || html[pos.*] == '\'')) {
                    const q = html[pos.*];
                    pos.* += 1;
                    const v_start = pos.*;
                    while (pos.* < html.len && html[pos.*] != q) pos.* += 1;
                    aval = html[v_start..pos.*];
                    if (pos.* < html.len) pos.* += 1;
                } else {
                    const v_start = pos.*;
                    while (pos.* < html.len && html[pos.*] != ' ' && html[pos.*] != '>' && html[pos.*] != '/') pos.* += 1;
                    aval = html[v_start..pos.*];
                }
                const dec_v = try decodeHtmlEntities(allocator, aval);
                defer { unsafe { allocator.free(dec_v); } }
                try elem.setAttr(allocator, aname, dec_v);
            } else if (aname.len > 0) {
                try elem.setAttr(allocator, aname, "");
            }
        }

        if (!self_closing && !isVoidHtmlTag(tag_name)) {
            try parseHtmlChildren(allocator, html, pos, &elem, tag_name);
        }
        try parent.appendChild(allocator, elem);
    }
}

pub struct ParseRule {
    pub tag: []const u8 = "",
    pub node_name: []const u8 = "",
    pub mark_name: []const u8 = "",
    pub priority: i32 = 50,
    pub preserve_whitespace: bool = false,
    pub ignore: bool = false,
}

pub struct ParseOptions {
    pub preserve_whitespace: bool = false,
    pub top_node: []const u8 = "",
}

pub struct DOMParser {
    pub schema: *const Schema,
    pub rules: std.ArrayList(ParseRule) = std.ArrayList(ParseRule).empty,

    pub static fn fromSchema(allocator: std.mem.Allocator, schema: *const Schema): !DOMParser {
        let p = DOMParser{
            schema: schema,
            rules: std.ArrayList(ParseRule).empty,
        };
        errdefer p.deinit(allocator);
        for (nt of schema.nodes.items) {
            if (nt.dom_tag.len > 0) {
                try p.rules.append(allocator, ParseRule{
                    tag: nt.dom_tag,
                    node_name: nt.name,
                    priority: 50,
                    preserve_whitespace: nt.whitespace_pre,
                });
            }
        }
        // Standard heading h1..h6 rules if heading node exists
        if (schema.nodeType("heading") != null) {
            const htags: [6][]const u8 = ["h1", "h2", "h3", "h4", "h5", "h6"];
            for (ht of htags) {
                try p.rules.append(allocator, ParseRule{ tag: ht, node_name: "heading", priority: 55 });
            }
        }
        for (mt of schema.marks.items) {
            if (mt.dom_tag.len > 0) {
                try p.rules.append(allocator, ParseRule{
                    tag: mt.dom_tag,
                    mark_name: mt.name,
                    priority: 50,
                });
            }
        }
        // Extra common HTML mark aliases
        if (schema.markType("strong") != null) {
            try p.rules.append(allocator, ParseRule{ tag: "b", mark_name: "strong", priority: 45 });
        }
        if (schema.markType("em") != null) {
            try p.rules.append(allocator, ParseRule{ tag: "i", mark_name: "em", priority: 45 });
        }
        return p;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.rules.deinit(allocator);
    }

    pub fn addRule(*_, allocator: std.mem.Allocator, rule: ParseRule): !void {
        try _.rules.append(allocator, rule);
    }

    pub fn parseHtml(allocator: std.mem.Allocator, html: []const u8, options: ParseOptions): !Node {
        let dom = try parseHtmlFragment(allocator, html);
        defer dom.deinit(allocator);
        return try _.parse(allocator, &dom, options);
    }

    pub fn parse(allocator: std.mem.Allocator, dom: *const DomNode, options: ParseOptions): !Node {
        const top_name = if (options.top_node.len > 0) options.top_node else _.schema.top_node_name;
        let children = std.ArrayList(Node).empty;
        defer {
            for (i of 0..children.items.len) children.items[@as(usize, @intCast(i))].deinit(allocator);
            children.deinit(allocator);
        }
        const empty_marks: [0]Mark = [];
        try _.parseDomNodeList(allocator, dom.children.items, &empty_marks, options.preserve_whitespace, &children);
        let frag = try Fragment.fromSlice(allocator, children.items);
        defer frag.deinit(allocator);
        if (frag.childCount() == 0) {
            if (filled := try Node.createAndFill(allocator, _.schema, top_name, null, null, null)) {
                return filled;
            }
        }
        return try Node.create(allocator, _.schema, top_name, null, frag, null);
    }

    pub fn parseSliceHtml(allocator: std.mem.Allocator, html: []const u8): !Slice {
        let doc = try _.parseHtml(allocator, html, ParseOptions{});
        defer doc.deinit(allocator);
        return try Slice.init(allocator, doc.content, 0, 0);
    }

    fn findRule(tag: []const u8): ParseRule? {
        let best: ParseRule? = null;
        for (r of _.rules.items) {
            if (eqIgnoreCase(r.tag, tag)) {
                if (best == null || r.priority > best.?.priority) {
                    best = r;
                }
            }
        }
        return best;
    }

    fn parseDomNodeList(
        allocator: std.mem.Allocator,
        doms: []const DomNode,
        active_marks: []const Mark,
        preserve_ws: bool,
        out: *std.ArrayList(Node),
    ): !void {
        for (d of doms) {
            switch (d.kind) {
                .Text => {
                    const keep = if (preserve_ws) d.text.len > 0 else trim(d.text).len > 0;
                    if (keep) {
                        const tn = try Node.createText(allocator, d.text, active_marks);
                        try out.append(allocator, tn);
                    }
                }
                .DocumentFragment => {
                    try _.parseDomNodeList(allocator, d.children.items, active_marks, preserve_ws, out);
                }
                .Element => {
                    if (rule := _.findRule(d.tag)) {
                        if (rule.ignore) continue;
                        if (rule.mark_name.len > 0) {
                            let mattrs = Attrs.init();
                            defer mattrs.deinit(allocator);
                            for (a of d.attrs.items) {
                                try mattrs.setString(allocator, a.name, a.value);
                            }
                            let mk = try _.schema.mark(allocator, rule.mark_name, mattrs);
                            defer mk.deinit(allocator);
                            let next_marks = try mk.addToSet(allocator, active_marks);
                            defer freeMarkSet(allocator, next_marks);
                            try _.parseDomNodeList(allocator, d.children.items, next_marks, preserve_ws || rule.preserve_whitespace, out);
                        } else if (rule.node_name.len > 0) {
                            let nattrs = Attrs.init();
                            defer nattrs.deinit(allocator);
                            if (std.mem.eql(u8, rule.node_name, "heading") && d.tag.len == 2 && (d.tag[0] == 'h' || d.tag[0] == 'H')) {
                                const lvl = @as(i64, d.tag[1] - '0');
                                if (lvl >= 1 && lvl <= 6) try nattrs.setInt(allocator, "level", lvl);
                            }
                            for (a of d.attrs.items) {
                                if (std.mem.eql(u8, a.name, "colspan") || std.mem.eql(u8, a.name, "rowspan")) {
                                    const iv = std.fmt.parseInt(i64, a.value, 10) catch 1;
                                    try nattrs.setInt(allocator, a.name, iv);
                                } else {
                                    try nattrs.setString(allocator, a.name, a.value);
                                }
                            }
                            let child_nodes = std.ArrayList(Node).empty;
                            defer {
                                for (i of 0..child_nodes.items.len) child_nodes.items[@as(usize, @intCast(i))].deinit(allocator);
                                child_nodes.deinit(allocator);
                            }
                            try _.parseDomNodeList(allocator, d.children.items, active_marks, preserve_ws || rule.preserve_whitespace, &child_nodes);
                            let cfrag = try Fragment.fromSlice(allocator, child_nodes.items);
                            defer cfrag.deinit(allocator);
                            const created = try Node.create(allocator, _.schema, rule.node_name, nattrs, cfrag, active_marks);
                            try out.append(allocator, created);
                        }
                    } else {
                        // Unmatched wrapper element: descend into children
                        try _.parseDomNodeList(allocator, d.children.items, active_marks, preserve_ws, out);
                    }
                }
            }
        }
    }
}

pub struct DOMSerializer {
    pub schema: *const Schema,

    pub static fn fromSchema(schema: *const Schema): DOMSerializer {
        return DOMSerializer{ schema: schema };
    }

    pub fn serializeFragment(allocator: std.mem.Allocator, frag: Fragment): !DomNode {
        let root = DomNode.createFragment();
        errdefer root.deinit(allocator);
        for (ch of frag.content) {
            const dn = try _.serializeNode(allocator, ch);
            try root.appendChild(allocator, dn);
        }
        return root;
    }

    pub fn serializeNode(allocator: std.mem.Allocator, node: Node): !DomNode {
        let inner: DomNode = undefined;
        if (node.isText()) {
            inner = try DomNode.createText(allocator, node.text);
        } else {
            const tag = _.tagForNode(node);
            inner = try DomNode.createElement(allocator, tag);
            errdefer inner.deinit(allocator);
            // Copy attrs (skip heading level which is encoded in tag h1..h6)
            for (entry of node.attrs.entries.items) {
                if (std.mem.eql(u8, node.type_name, "heading") && std.mem.eql(u8, entry.key, "level")) continue;
                if (sv := entry.value.asString()) {
                    try inner.setAttr(allocator, entry.key, sv);
                } else if (iv := entry.value.asInt()) {
                    if ((std.mem.eql(u8, entry.key, "colspan") || std.mem.eql(u8, entry.key, "rowspan")) && iv == 1) continue;
                    const s = try std.fmt.allocPrint(allocator, "{d}", .{iv});
                    defer { unsafe { allocator.free(s); } }
                    try inner.setAttr(allocator, entry.key, s);
                }
            }
            for (ch of node.content.content) {
                const dn = try _.serializeNode(allocator, ch);
                try inner.appendChild(allocator, dn);
            }
        }

        // Wrap in marks (innermost to outermost)
        let cur = inner;
        let i = node.marks.len;
        while (i > 0) {
            i -= 1;
            const m = node.marks[i];
            const mtag = _.tagForMark(m);
            let wrapper = try DomNode.createElement(allocator, mtag);
            errdefer wrapper.deinit(allocator);
            for (entry of m.attrs.entries.items) {
                if (sv := entry.value.asString()) {
                    try wrapper.setAttr(allocator, entry.key, sv);
                }
            }
            try wrapper.appendChild(allocator, cur);
            cur = wrapper;
        }
        return cur;
    }

    pub fn serializeToHtml(allocator: std.mem.Allocator, doc: Node): ![]u8 {
        let frag = try _.serializeFragment(allocator, doc.content);
        defer frag.deinit(allocator);
        return try frag.toHtml(allocator);
    }

    fn tagForNode(node: Node): []const u8 {
        if (std.mem.eql(u8, node.type_name, "heading")) {
            const lvl = node.attrs.getInt("level", 1);
            if (lvl == 1) return "h1";
            if (lvl == 2) return "h2";
            if (lvl == 3) return "h3";
            if (lvl == 4) return "h4";
            if (lvl == 5) return "h5";
            if (lvl == 6) return "h6";
            return "h1";
        }
        if (nt := _.schema.nodeType(node.type_name)) {
            if (nt.dom_tag.len > 0) return nt.dom_tag;
        }
        return "div";
    }

    fn tagForMark(mark: Mark): []const u8 {
        if (mt := _.schema.markType(mark.type_name)) {
            if (mt.dom_tag.len > 0) return mt.dom_tag;
        }
        return "span";
    }
}
