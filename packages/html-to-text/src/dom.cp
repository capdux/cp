// Lightweight spec-aware HTML DOM parser and CSS selector matcher for html-to-text
const std = @import("std");
import { ManagedVec } from "cap:col";

import { HtmlToTextError, BaseElementsOptions, BaseOrderBy, SelectorDef } from "./options.cp";
import { eqlIgnoreCase, asciiLower, decodeEntitiesAlloc } from "./helpers.cp";

pub enum DomNodeKind {
    document,
    element,
    text,
    comment,
}

pub struct HtmlAttr {
    pub name: []u8,
    pub value: []u8,
}

pub struct DomNode {
    pub kind: DomNodeKind,
    pub name: []u8 = "",
    pub data: []u8 = "",
    pub attrs: std.ArrayListUnmanaged(HtmlAttr) = .empty,
    pub children: std.ArrayListUnmanaged(*DomNode) = .empty,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) unsafe { alloc.free(_.name); }
        if (_.data.len > 0) unsafe { alloc.free(_.data); }
        for (a of _.attrs.items) {
            unsafe { alloc.free(a.name); }
            unsafe { alloc.free(a.value); }
        }
        _.attrs.deinit(alloc);
        for (c of _.children.items) {
            c.deinit(alloc);
            unsafe { alloc.destroy(c); }
        }
        _.children.deinit(alloc);
    }

    pub fn getAttr(key: []const u8): ([]const u8)? {
        for (a of _.attrs.items) {
            if (eqlIgnoreCase(a.name, key)) return a.value;
        }
        return null;
    }

    pub fn hasClass(want: []const u8): bool {
        const cls = _.getAttr("class") orelse return false;
        let it = std.mem.tokenizeAny(u8, cls, " \t\r\n\x0c");
        while (tok := it.next()) {
            if (std.mem.eql(u8, tok, want)) return true;
        }
        return false;
    }
}

pub fn isVoidElement(tag: []const u8): bool {
    const voids = .{
        "area", "base", "br", "col", "embed", "hr", "img",
        "input", "link", "meta", "param", "source", "track", "wbr",
    };
    inline for (v of voids) {
        if (eqlIgnoreCase(tag, v)) return true;
    }
    return false;
}

fn isRawTextElement(tag: []const u8): bool {
    return eqlIgnoreCase(tag, "script") || eqlIgnoreCase(tag, "style");
}

fn isAsciiSpace(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\x0c';
}

fn isTagNameChar(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
        (c >= '0' && c <= '9') || c == '-' || c == '_' || c == ':';
}

fn parseAttributes(
    alloc: std.mem.Allocator,
    html: []const u8,
    pos_ptr: *usize,
    attrs: *std.ArrayListUnmanaged(HtmlAttr),
    decode_entities: bool,
): bool ! HtmlToTextError {
    let i = pos_ptr.*;
    let self_closing = false;
    while (i < html.len) {
        while (i < html.len && isAsciiSpace(html[i])) i += 1;
        if (i >= html.len) break;
        if (html[i] == '>') {
            i += 1;
            break;
        }
        if (html[i] == '/' && i + 1 < html.len && html[i + 1] == '>') {
            self_closing = true;
            i += 2;
            break;
        }
        const name_start = i;
        while (i < html.len && !isAsciiSpace(html[i]) && html[i] != '=' && html[i] != '>' && html[i] != '/') {
            i += 1;
        }
        if (i == name_start) {
            i += 1;
            continue;
        }
        const raw_name = html[name_start..i];
        const attr_name = try asciiLower(alloc, raw_name);
        while (i < html.len && isAsciiSpace(html[i])) i += 1;
        let raw_val: []const u8 = "";
        if (i < html.len && html[i] == '=') {
            i += 1;
            while (i < html.len && isAsciiSpace(html[i])) i += 1;
            if (i < html.len && (html[i] == '"' || html[i] == '\'')) {
                const quote = html[i];
                i += 1;
                const vstart = i;
                while (i < html.len && html[i] != quote) i += 1;
                raw_val = html[vstart..i];
                if (i < html.len && html[i] == quote) i += 1;
            } else {
                const vstart = i;
                while (i < html.len && !isAsciiSpace(html[i]) && html[i] != '>') i += 1;
                raw_val = html[vstart..i];
            }
        }
        const attr_val = if (decode_entities) try decodeEntitiesAlloc(alloc, raw_val) else try unsafe { alloc.dupe(u8, raw_val) };
        try attrs.append(alloc, HtmlAttr { name: attr_name, value: attr_val });
    }
    pos_ptr.* = i;
    return self_closing;
}

/// Parse HTML input into a `DomNode` document tree.
pub fn parseHtml(alloc: std.mem.Allocator, html: []const u8, decode_entities: bool): (*DomNode) ! HtmlToTextError {
    let root = try unsafe { alloc.create(DomNode) };
    root.* = DomNode { kind: DomNodeKind.document };
    errdefer {
        root.deinit(alloc);
        unsafe { alloc.destroy(root); }
    }

    let stack = ManagedVec<*DomNode>.init(alloc);
    try stack.push(root);

    let i: usize = 0;
    while (i < html.len) {
        if (html[i] == '<') {
            if (i + 4 <= html.len && std.mem.eql(u8, html[i .. i + 4], "<!--")) {
                const close_idx = std.mem.indexOfPos(u8, html, i + 4, "-->") orelse html.len;
                i = if (close_idx < html.len) close_idx + 3 else html.len;
                continue;
            }
            if (i + 2 <= html.len && (html[i + 1] == '!' || html[i + 1] == '?')) {
                const close_idx = std.mem.indexOfScalarPos(u8, html, i + 2, '>') orelse html.len;
                i = if (close_idx < html.len) close_idx + 1 else html.len;
                continue;
            }
            if (i + 2 <= html.len && html[i + 1] == '/') {
                let k = i + 2;
                while (k < html.len && isAsciiSpace(html[k])) k += 1;
                const tstart = k;
                while (k < html.len && isTagNameChar(html[k])) k += 1;
                const close_name = html[tstart..k];
                const gt = std.mem.indexOfScalarPos(u8, html, k, '>') orelse html.len;
                i = if (gt < html.len) gt + 1 else html.len;
                // Pop matching ancestor from stack
                let found_idx: usize? = null;
                let s = stack.items.len;
                while (s > 1) {
                    s -= 1;
                    if (eqlIgnoreCase(stack.items[s].name, close_name)) {
                        found_idx = s;
                        break;
                    }
                }
                if (idx := found_idx) {
                    stack.items.len = idx;
                }
                continue;
            }
            if (i + 1 < html.len && isTagNameChar(html[i + 1])) {
                let k = i + 1;
                const tstart = k;
                while (k < html.len && isTagNameChar(html[k])) k += 1;
                const raw_tag = html[tstart..k];
                const tag_name = try asciiLower(alloc, raw_tag);

                let elem = try unsafe { alloc.create(DomNode) };
                elem.* = DomNode { kind: DomNodeKind.element, name: tag_name };
                const self_closing = try parseAttributes(alloc, html, &k, &elem.attrs, decode_entities);
                i = k;

                const parent = stack.items[stack.items.len - 1];
                try parent.children.append(alloc, elem);

                if (isRawTextElement(tag_name) && !self_closing) {
                    let close_tag_buf: [32]u8 = undefined;
                    const close_pat = std.fmt.bufPrint(&close_tag_buf, "</{s}", .{ tag_name }) catch "</script";
                    let scan = i;
                    let end_raw = html.len;
                    while (scan + close_pat.len <= html.len) {
                        if (eqlIgnoreCase(html[scan .. scan + close_pat.len], close_pat)) {
                            end_raw = scan;
                            break;
                        }
                        scan += 1;
                    }
                    if (end_raw > i) {
                        let txt = try unsafe { alloc.create(DomNode) };
                        txt.* = DomNode {
                            kind: DomNodeKind.text,
                            data: try unsafe { alloc.dupe(u8, html[i..end_raw]) },
                        };
                        try elem.children.append(alloc, txt);
                    }
                    const gt = std.mem.indexOfScalarPos(u8, html, end_raw, '>') orelse html.len;
                    i = if (gt < html.len) gt + 1 else html.len;
                } else if (!self_closing && !isVoidElement(tag_name)) {
                    try stack.push(elem);
                }
                continue;
            }
        }
        const text_start = i;
        i += 1;
        while (i < html.len && html[i] != '<') i += 1;
        const raw_text = html[text_start..i];
        let txt = try unsafe { alloc.create(DomNode) };
        txt.* = DomNode {
            kind: DomNodeKind.text,
            data: if (decode_entities) try decodeEntitiesAlloc(alloc, raw_text) else try unsafe { alloc.dupe(u8, raw_text) },
        };
        const parent = stack.items[stack.items.len - 1];
        try parent.children.append(alloc, txt);
    }
    return root;
}

/// Match a simple CSS selector (`*`, `tag`, `.class`, `#id`, `tag.class`, `tag#id`, `[attr]`, `[attr=val]`).
pub fn matchesSelector(node: *const DomNode, selector: []const u8): bool {
    if (node.kind != DomNodeKind.element) return false;
    const sel = std.mem.trim(u8, selector, " \t\r\n");
    if (sel.len == 0) return false;
    if (std.mem.eql(u8, sel, "*")) return true;

    let rest = sel;
    // Handle attribute selector `[attr]` or `[attr=val]`
    if (lbr := std.mem.indexOfScalar(u8, rest, '[')) {
        const rbr = std.mem.indexOfScalarPos(u8, rest, lbr + 1, ']') orelse return false;
        const before = rest[0..lbr];
        if (before.len > 0 && !matchesSelector(node, before)) return false;
        const inner = rest[lbr + 1..rbr];
        if (eq := std.mem.indexOfScalar(u8, inner, '=')) {
            const k = std.mem.trim(u8, inner[0..eq], " \t");
            const v = std.mem.trim(u8, inner[eq + 1..], " \t\"'");
            const actual = node.getAttr(k) orelse return false;
            return std.mem.eql(u8, actual, v);
        }
        return node.getAttr(std.mem.trim(u8, inner, " \t")) != null;
    }

    if (dot := std.mem.indexOfScalar(u8, rest, '.')) {
        const tag_part = rest[0..dot];
        const cls_part = rest[dot + 1..];
        if (tag_part.len > 0 && !eqlIgnoreCase(node.name, tag_part)) return false;
        return node.hasClass(cls_part);
    }

    if (hash := std.mem.indexOfScalar(u8, rest, '#')) {
        const tag_part = rest[0..hash];
        const id_part = rest[hash + 1..];
        if (tag_part.len > 0 && !eqlIgnoreCase(node.name, tag_part)) return false;
        const id_val = node.getAttr("id") orelse return false;
        return std.mem.eql(u8, id_val, id_part);
    }

    return eqlIgnoreCase(node.name, rest);
}

/// Find the highest-specificity matching `SelectorDef` for an element node.
pub fn pickSelector(node: *const DomNode, selectors: []const SelectorDef): SelectorDef {
    let best: SelectorDef = selectors[0];
    let best_score: usize = 0;
    for (i of 0..selectors.len) {
        const def = selectors[i];
        if (!matchesSelector(node, def.selector)) continue;
        let score: usize = 1;
        if (!std.mem.eql(u8, def.selector, "*")) {
            score = 10;
            if (std.mem.indexOfScalar(u8, def.selector, '.') != null) score += 20;
            if (std.mem.indexOfScalar(u8, def.selector, '[') != null) score += 20;
            if (std.mem.indexOfScalar(u8, def.selector, '#') != null) score += 100;
        }
        if (score >= best_score) {
            best_score = score;
            best = def;
        }
    }
    return best;
}

fn collectMatching(
    alloc: std.mem.Allocator,
    node: *DomNode,
    selector: []const u8,
    out: *std.ArrayListUnmanaged(*DomNode),
): void ! HtmlToTextError {
    if (node.kind == DomNodeKind.element && matchesSelector(node, selector)) {
        try out.append(alloc, node);
        return;
    }
    for (child of node.children.items) {
        try collectMatching(alloc, child, selector, out);
    }
}

/// Find base elements according to `options.base_elements`.
pub fn findBaseElements(
    alloc: std.mem.Allocator,
    doc: *DomNode,
    base_opts: BaseElementsOptions,
    max_bases: usize?,
): (std.ArrayListUnmanaged(*DomNode)) ! HtmlToTextError {
    let out: std.ArrayListUnmanaged(*DomNode) = .empty;
    errdefer out.deinit(alloc);
    for (sel of base_opts.selectors) {
        try collectMatching(alloc, doc, sel, &out);
    }
    if (out.items.len == 0 && base_opts.return_dom_by_default) {
        try out.append(alloc, doc);
    }
    if (limit := max_bases) {
        if (out.items.len > limit) {
            out.items.len = limit;
        }
    }
    return out;
}
