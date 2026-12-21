// Source: npm/html-parse-stringify@4.0.1 (https://github.com/i18next/html-parse-stringify, MIT) | Upstream LOC: 480 -> CP LOC: 452 (94.2%)
const std = @import("std");

import { ManagedVec } from "cap:col";

pub const VOID_ELEMENTS: [16][]const u8 = [
    "area", "base", "br", "col", "embed", "hr", "img", "input",
    "link", "meta", "param", "source", "track", "wbr", "!doctype", "!DOCTYPE",
];

pub fn isVoidElement(name: []const u8): bool {
    for (v of VOID_ELEMENTS) { if (std.mem.eql(u8, v, name)) return true; }
    return false;
}

pub enum NodeType { tag, text, comment, component }
pub struct Attr { pub key: []const u8, pub value: ([]const u8)? }

pub struct ASTNode {
    pub node_type: NodeType,
    pub name: []const u8,
    pub void_element: bool,
    pub attrs: std.ArrayListUnmanaged(Attr),
    pub children: std.ArrayListUnmanaged(*ASTNode),
    pub content: []const u8,
    pub comment: []const u8,

    static fn createEmpty(alloc: std.mem.Allocator, nt: NodeType): !*ASTNode {
        let node = try unsafe { alloc.create(ASTNode) };
        node.* = ASTNode { .node_type = nt, .name = "", .void_element = false, .attrs = .empty, .children = .empty, .content = "", .comment = "" };
        return node;
    }

    pub static fn createTag(alloc: std.mem.Allocator, name: []const u8, void_el: bool): !*ASTNode {
        let node = try createEmpty(alloc, .tag); errdefer unsafe { alloc.destroy(node); }
        node.name = try unsafe { alloc.dupe(u8, name) };
        node.void_element = void_el;
        return node;
    }

    pub static fn createText(alloc: std.mem.Allocator, text_content: []const u8): !*ASTNode {
        let node = try createEmpty(alloc, .text); errdefer unsafe { alloc.destroy(node); }
        node.content = try unsafe { alloc.dupe(u8, text_content) };
        return node;
    }

    pub static fn createComment(alloc: std.mem.Allocator, comment_text: []const u8): !*ASTNode {
        let node = try createEmpty(alloc, .comment); errdefer unsafe { alloc.destroy(node); }
        node.comment = try unsafe { alloc.dupe(u8, comment_text) };
        return node;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) unsafe { alloc.free(_.name); }
        if (_.content.len > 0) unsafe { alloc.free(_.content); }
        if (_.comment.len > 0) unsafe { alloc.free(_.comment); }
        for (a of _.attrs.items) { unsafe { alloc.free(a.key); } if (v := a.value) unsafe { alloc.free(v); } }
        _.attrs.deinit(alloc);
        for (c of _.children.items) { c.deinit(alloc); unsafe { alloc.destroy(c); } }
        _.children.deinit(alloc);
    }

    pub fn setAttr(*_, alloc: std.mem.Allocator, key: []const u8, value: ([]const u8)?): !bool {
        let i: usize = 0;
        while (i < _.attrs.items.len) {
            if (std.mem.eql(u8, _.attrs.items[i].key, key)) {
                if (old := _.attrs.items[i].value) unsafe { alloc.free(old); }
                _.attrs.items[i].value = if (nv := value) try unsafe { alloc.dupe(u8, nv) } else null;
                return true;
            }
            i += 1;
        }
        const k = try unsafe { alloc.dupe(u8, key) }; errdefer unsafe { alloc.free(k); }
        const v: ([]const u8)? = if (nv := value) try unsafe { alloc.dupe(u8, nv) } else null;
        try _.attrs.append(alloc, Attr { .key = k, .value = v });
        return false;
    }

    pub fn hasAttr(key: []const u8): bool {
        for (a of _.attrs.items) { if (std.mem.eql(u8, a.key, key)) return true; }
        return false;
    }

    pub fn getAttr(key: []const u8): ([]const u8)? {
        for (a of _.attrs.items) { if (std.mem.eql(u8, a.key, key)) return a.value; }
        return null;
    }
}

pub const Node = ASTNode;

pub struct Document {
    allocator: std.mem.Allocator,
    pub nodes: std.ArrayListUnmanaged(*ASTNode),

    pub static fn init(alloc: std.mem.Allocator): Document { return Document { .allocator = alloc, .nodes = .empty }; }
    pub fn deinit(*_) {
        for (n of _.nodes.items) { n.deinit(_.allocator); unsafe { _.allocator.destroy(n); } }
        _.nodes.deinit(_.allocator);
    }
    pub fn count(): usize { return _.nodes.items.len; }
    pub fn slice(): []const *ASTNode { return _.nodes.items; }
}

pub struct ParseOptions {
    pub components: ([]const []const u8)? = null,
    pub allowed_tags: ([]const []const u8)? = null,
    pub allowed_tags_fn: (*const fn ([]const u8) bool)? = null,
}

const SENTINEL: u8 = 0x00;

fn isWhitespace(c: u8): bool { return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == 0x0C || c == 0x0B; }
fn isWhitespaceOnly(s: []const u8): bool { for (c of s) { if (!isWhitespace(c)) return false; } return true; }
fn isTagStartChar(c: u8): bool { return std.ascii.isAlphanumeric(c) || c == '-' || c == '!' || c == '/'; }
fn isRawTextTag(name: []const u8): bool { return std.ascii.eqlIgnoreCase(name, "script") || std.ascii.eqlIgnoreCase(name, "style"); }
fn sliceContainsName(list: []const []const u8, name: []const u8): bool { for (x of list) { if (std.mem.eql(u8, x, name)) return true; } return false; }
fn isUnquotedAttrChar(c: u8): bool { return c != '\'' && c != '"' && c != '/' && c != '>' && c != '<' && !isWhitespace(c); }
fn countChar(s: []const u8, ch: u8): usize { let n: usize = 0; for (c of s) { if (c == ch) n += 1; } return n; }

fn extractTagName(tag: []const u8): ([]const u8)? {
    if (tag.len < 2 || tag[0] != '<') return null;
    let start: usize = 1;
    if (tag[start] == '/') start += 1;
    let i: usize = start;
    while (i < tag.len) {
        const c = tag[i];
        if (c == '/' || c == '>' || isWhitespace(c)) return if (i == start) null else tag[start..i];
        i += 1;
    }
    return null;
}

pub fn parseTag(alloc: std.mem.Allocator, tag: []const u8): !*ASTNode {
    let tag_name: []const u8 = "";
    let is_void = false;
    if (matched := extractTagName(tag)) {
        tag_name = matched;
        if (isVoidElement(tag_name) || (tag.len >= 2 && tag[tag.len - 2] == '/')) is_void = true;
        if (std.mem.startsWith(u8, tag_name, "!--")) {
            if (end_idx := std.mem.indexOf(u8, tag, "-->")) {
                const start_idx: usize = if (tag.len >= 4) 4 else tag.len;
                return try ASTNode.createComment(alloc, if (end_idx >= start_idx) tag[start_idx..end_idx] else "");
            }
            return try ASTNode.createComment(alloc, "");
        }
    }

    const res = try ASTNode.createTag(alloc, tag_name, is_void);
    errdefer { res.deinit(alloc); unsafe { alloc.destroy(res); } }

    let pos: usize = 1;
    if (pos < tag.len && tag[pos] == '/') pos += 1;
    pos += tag_name.len;

    while (pos < tag.len) {
        while (pos < tag.len && isWhitespace(tag[pos])) pos += 1;
        if (pos >= tag.len || tag[pos] == '>' || tag[pos] == '/') break;
        const key_start = pos;
        while (pos < tag.len && !isWhitespace(tag[pos]) && tag[pos] != '=' && tag[pos] != '>' && tag[pos] != '/') pos += 1;
        if (pos == key_start) { pos += 1; continue; }
        const key = tag[key_start..pos];

        if (pos < tag.len && tag[pos] == '=') {
            pos += 1;
            if (pos < tag.len && isWhitespace(tag[pos])) pos += 1;
            if (pos < tag.len && (tag[pos] == '"' || tag[pos] == '\'')) {
                const q = tag[pos]; pos += 1;
                const vs = pos;
                while (pos < tag.len && tag[pos] != q) pos += 1;
                const val = tag[vs..pos];
                if (pos < tag.len && tag[pos] == q) pos += 1;
                * = try res.setAttr(alloc, key, val);
            } else {
                const vs = pos;
                while (pos < tag.len && isUnquotedAttrChar(tag[pos])) pos += 1;
                * = try res.setAttr(alloc, key, tag[vs..pos]);
            }
        } else {
            * = try res.setAttr(alloc, key, null);
        }
    }
    return res;
}

struct TagMatch { index: usize, len: usize }

fn findNextTagMatch(html: []const u8, start_pos: usize): TagMatch? {
    let i: usize = start_pos;
    while (i < html.len) {
        if (html[i] != '<') { i += 1; continue; }
        if (i + 4 <= html.len && std.mem.eql(u8, html[i .. i + 4], "<!--")) {
            if (rel := std.mem.indexOf(u8, html[i + 4 ..], "-->")) return TagMatch { .index = i, .len = 4 + rel + 3 };
        }
        if (i + 1 < html.len && isTagStartChar(html[i + 1])) {
            let j: usize = i + 2;
            let valid = false;
            while (j < html.len) {
                const c = html[j];
                if (c == '>') { valid = true; break; }
                if (c == '"' || c == '\'') {
                    j += 1;
                    while (j < html.len && html[j] != c) j += 1;
                    if (j >= html.len) { valid = false; break; }
                }
                j += 1;
            }
            if (valid) return TagMatch { .index = i, .len = (j - i) + 1 };
        }
        i += 1;
    }
    return null;
}

fn replaceSentinel(alloc: std.mem.Allocator, s: []const u8): ![]u8 {
    let out = try unsafe { alloc.dupe(u8, s) };
    let i: usize = 0;
    while (i < out.len) { if (out[i] == SENTINEL) out[i] = '<'; i += 1; }
    return out;
}

fn restoreSentinels(alloc: std.mem.Allocator, nodes: []const *ASTNode): !bool {
    for (node of nodes) {
        if (node.node_type == .text) {
            if (std.mem.indexOfScalar(u8, node.content, SENTINEL) != null) {
                const f = try replaceSentinel(alloc, node.content); unsafe { alloc.free(node.content); } node.content = f;
            }
            continue;
        }
        if (node.node_type == .comment) {
            if (std.mem.indexOfScalar(u8, node.comment, SENTINEL) != null) {
                const f = try replaceSentinel(alloc, node.comment); unsafe { alloc.free(node.comment); } node.comment = f;
            }
            continue;
        }
        let a: usize = 0;
        while (a < node.attrs.items.len) {
            if (val := node.attrs.items[a].value) {
                if (std.mem.indexOfScalar(u8, val, SENTINEL) != null) {
                    const f = try replaceSentinel(alloc, val); unsafe { alloc.free(val); } node.attrs.items[a].value = f;
                }
            }
            a += 1;
        }
        if (node.children.items.len > 0) * = try restoreSentinels(alloc, node.children.items);
    }
    return true;
}

fn isTagAllowed(name: []const u8, options: ParseOptions): bool {
    if (pred := options.allowed_tags_fn) return pred(name);
    if (list := options.allowed_tags) return sliceContainsName(list, name);
    return true;
}

fn toLowerAlloc(alloc: std.mem.Allocator, s: []const u8): ![]u8 {
    let out = try unsafe { alloc.dupe(u8, s) };
    let i: usize = 0;
    while (i < out.len) { out[i] = std.ascii.toLower(out[i]); i += 1; }
    return out;
}

pub fn parse(alloc: std.mem.Allocator, html_input: []const u8, options: ParseOptions): !Document {
    let owned_filtered: ([]u8)? = null;
    defer if (buf := owned_filtered) unsafe { alloc.free(buf); }
    let html: []const u8 = html_input;
    let restore_needed = false;

    if (options.allowed_tags != null || options.allowed_tags_fn != null) {
        let out = std.ArrayListUnmanaged(u8).empty; errdefer out.deinit(alloc);
        let pos: usize = 0;
        while (am := findNextTagMatch(html, pos)) {
            const tag = html[am.index .. am.index + am.len];
            try out.appendSlice(alloc, html[pos..am.index]);
            let allowed = std.mem.startsWith(u8, tag, "<!--");
            if (!allowed) { if (name := extractTagName(tag)) allowed = isTagAllowed(name, options); }
            if (allowed) { try out.appendSlice(alloc, tag); pos = am.index + tag.len; }
            else { restore_needed = true; try out.append(alloc, SENTINEL); pos = am.index + 1; }
        }
        try out.appendSlice(alloc, html[pos..]);
        owned_filtered = try out.toOwnedSlice(alloc);
        html = owned_filtered.?;
    }

    let doc = Document.init(alloc); errdefer doc.deinit();
    const first_lt = std.mem.indexOfScalar(u8, html, '<');
    if (first_lt == null || first_lt.? != 0) {
        try doc.nodes.append(alloc, try ASTNode.createText(alloc, if (first_lt != null) html[0..first_lt.?] else html));
    }

    let matches = ManagedVec<TagMatch>.init(alloc); defer matches.deinit();
    let m_pos: usize = 0;
    while (m := findNextTagMatch(html, m_pos)) { try matches.push(m); m_pos = m.index + m.len; }

    // Split mismatched `<` brackets outside quoted attribute values
    let mi: usize = 0;
    while (mi < matches.items.len) {
        const m = matches.items[mi];
        if (m.len > 0 && !std.mem.startsWith(u8, html[m.index .. m.index + m.len], "<!--")) {
            const tag = html[m.index .. m.index + m.len];
            let lts: usize = 0; let gts: usize = 0; let second_lt: usize? = null; let quote: u8 = 0;
            let j: usize = 0;
            while (j < tag.len) {
                const c = tag[j];
                if (quote != 0) { if (c == quote) quote = 0; }
                else if (c == '"' || c == '\'') quote = c
                else if (c == '<') { lts += 1; if (lts == 2) second_lt = j; }
                else if (c == '>') gts += 1;
                j += 1;
            }
            if (slt := second_lt) {
                if (lts > gts && slt + 1 < tag.len && isTagStartChar(tag[slt + 1])) {
                    matches.items[mi].index += slt; matches.items[mi].len -= slt;
                }
            }
        }
        mi += 1;
    }

    let stack = ManagedVec<*ASTNode>.init(alloc); defer stack.deinit();
    let level: i64 = -1;
    let in_component = false;
    let raw_until: usize = 0;
    let html_lower: ([]u8)? = null;
    defer if (hl := html_lower) unsafe { alloc.free(hl); }

    let idx: usize = 0;
    while (idx < matches.items.len) {
        const m = matches.items[idx]; idx += 1;
        if (m.len == 0 || m.index < raw_until) continue;
        const tag = html[m.index .. m.index + m.len];

        if (in_component && level >= 0) {
            const exp = try std.fmt.allocPrint(alloc, "</{s}>", .{stack.items[@as(usize, @intCast(level))].name});
            defer { unsafe { alloc.free(exp); } }
            if (!std.mem.eql(u8, tag, exp)) continue;
            in_component = false;
        }

        const is_open = tag.len < 2 || tag[1] != '/';
        const start = m.index + tag.len;
        const has_next = start < html.len;
        const next_char: u8 = if (has_next) html[start] else 0;
        const has_next_m = idx < matches.items.len;
        const next_m_idx: usize = if (has_next_m) matches.items[idx].index else html.len;

        let is_text = false;
        if (has_next && next_char == '<' && has_next_m) {
            const seg = html[start..next_m_idx];
            is_text = countChar(seg, '<') > countChar(seg, '>');
        }

        if (std.mem.startsWith(u8, tag, "<!--")) {
            const cnode = try parseTag(alloc, tag);
            if (level < 0) { try doc.nodes.append(alloc, cnode); continue; }
            const p = stack.items[@as(usize, @intCast(level))];
            try p.children.append(alloc, cnode);
            if (next_m_idx > start) try p.children.append(alloc, try ASTNode.createText(alloc, html[start..next_m_idx]));
            continue;
        }

        if (is_open) {
            level += 1;
            const cur = try parseTag(alloc, tag);
            if (cur.node_type == .tag) {
                if (comps := options.components) {
                    if (sliceContainsName(comps, cur.name)) { cur.node_type = .component; in_component = true; }
                }
            }
            let is_raw = false;
            if (!in_component && !cur.void_element && isRawTextTag(cur.name)) {
                is_raw = true;
                if (html_lower == null) html_lower = try toLowerAlloc(alloc, html);
                const lname = try toLowerAlloc(alloc, cur.name); defer unsafe { alloc.free(lname); }
                const needle = try std.fmt.allocPrint(alloc, "</{s}>", .{lname}); defer unsafe { alloc.free(needle); }
                const crel = std.mem.indexOf(u8, html_lower.?[start..], needle);
                const cend = if (crel != null) start + crel.? else html.len;
                if (cend > start) try cur.children.append(alloc, try ASTNode.createText(alloc, html[start..cend]));
                raw_until = cend;
            }
            if (!cur.void_element && !in_component && !is_raw && has_next && next_char != '<' && next_m_idx > start) {
                try cur.children.append(alloc, try ASTNode.createText(alloc, html[start..next_m_idx]));
            }
            if (level == 0) try doc.nodes.append(alloc, cur) else try stack.items[@as(usize, @intCast(level - 1))].children.append(alloc, cur);
            const ul = @as(usize, @intCast(level));
            if (ul < stack.items.len) stack.items[ul] = cur else try stack.push(cur);
        }

        const cur_void = level >= 0 && stack.items[@as(usize, @intCast(level))].void_element;
        if (!is_open || cur_void) {
            if (level > -1) {
                const top = stack.items[@as(usize, @intCast(level))];
                const cname = if (tag.len >= 3) tag[2 .. tag.len - 1] else "";
                if (top.void_element || std.mem.eql(u8, top.name, cname)) level -= 1;
            }
            if (!in_component && (next_char != '<' || is_text) && has_next) {
                const send = if (has_next_m) next_m_idx else html.len;
                let content = if (send >= start) html[start..send] else "";
                if (isWhitespaceOnly(content)) content = " ";
                const plen: i64 = if (level == -1) @as(i64, @intCast(doc.nodes.items.len)) else @as(i64, @intCast(stack.items[@as(usize, @intCast(level))].children.items.len));
                if ((has_next_m && (level + plen) >= 0) || !std.mem.eql(u8, content, " ")) {
                    const tn = try ASTNode.createText(alloc, content);
                    if (level == -1) try doc.nodes.append(alloc, tn) else try stack.items[@as(usize, @intCast(level))].children.append(alloc, tn);
                }
            }
        }
    }

    if (restore_needed) * = try restoreSentinels(alloc, doc.nodes.items);
    return doc;
}

fn appendAttrString(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), attrs: []const Attr): !void {
    for (a of attrs) {
        try out.append(alloc, ' ');
        try out.appendSlice(alloc, a.key);
        if (val := a.value) {
            try out.appendSlice(alloc, "=\"");
            for (c of val) { if (c == '"') try out.appendSlice(alloc, "&quot;") else try out.append(alloc, c); }
            try out.append(alloc, '"');
        }
    }
}

fn appendStringifyNode(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), node: *const ASTNode): !void {
    switch (node.node_type) {
        .text => try out.appendSlice(alloc, node.content),
        .tag, .component => {
            const is_dt = std.ascii.eqlIgnoreCase(node.name, "!doctype");
            try out.append(alloc, '<');
            try out.appendSlice(alloc, node.name);
            try appendAttrString(alloc, out, node.attrs.items);
            try out.appendSlice(alloc, if (node.void_element && !is_dt) "/>" else ">");
            if (!node.void_element) {
                for (c of node.children.items) try appendStringifyNode(alloc, out, c);
                try out.appendSlice(alloc, "</");
                try out.appendSlice(alloc, node.name);
                try out.append(alloc, '>');
            }
        },
        .comment => { try out.appendSlice(alloc, "<!--"); try out.appendSlice(alloc, node.comment); try out.appendSlice(alloc, "-->"); },
    }
}

pub fn stringify(alloc: std.mem.Allocator, nodes: []const *ASTNode): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty; errdefer out.deinit(alloc);
    for (n of nodes) try appendStringifyNode(alloc, &out, n);
    return try out.toOwnedSlice(alloc);
}

pub struct HTML {
    pub static fn parseHtml(alloc: std.mem.Allocator, html: []const u8, options: ParseOptions): !Document { return try parse(alloc, html, options); }
    pub static fn stringifyHtml(alloc: std.mem.Allocator, nodes: []const *ASTNode): ![]u8 { return try stringify(alloc, nodes); }
}
