// Source: Absorbed from /data/dev/capsurf/_ref/moli/moli-html2md | Synced: 2026-12-03
// Lightweight arena-based HTML parser & HTML entity decoder for html2md.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

pub const NO_NODE: u32 = 0xFFFF_FFFF;

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum NodeKind: u8 {
    Document = 0,
    Element = 1,
    Text = 2,
}

pub struct Attr {
    pub name: []u8,
    pub value: []u8,
}

pub struct DomNode {
    pub kind: NodeKind,
    pub tag: []u8,
    pub text: []u8,
    pub attr_start: u32,
    pub attr_len: u32,
    pub parent: u32,
    pub first_child: u32,
    pub last_child: u32,
    pub next_sibling: u32,
}

pub fn asciiLower(c: u8): u8 {
    if (c >= 'A' && c <= 'Z') return c + 32;
    return c;
}

pub fn isHtmlSpace(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == 0x0C;
}

pub fn strEq(a: string, b: string): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (a[i] != b[i]) return false;
    }
    return true;
}

pub fn eqIgnoreCase(a: string, b: string): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (asciiLower(a[i]) != asciiLower(b[i])) return false;
    }
    return true;
}

pub fn startsWithIgnoreCase(s: string, prefix: string): bool {
    if (s.len < prefix.len) return false;
    return eqIgnoreCase(s[0..prefix.len], prefix);
}

pub fn trimHtmlSpaces(s: string): string {
    let start: usize = 0;
    let end: usize = s.len;
    while (start < end && isHtmlSpace(s[start])) : (start += 1) {}
    while (end > start && isHtmlSpace(s[end - 1])) : (end -= 1) {}
    return s[start..end];
}

pub fn isVoidTag(tag: string): bool {
    return strEq(tag, "area")
        || strEq(tag, "base")
        || strEq(tag, "br")
        || strEq(tag, "col")
        || strEq(tag, "embed")
        || strEq(tag, "hr")
        || strEq(tag, "img")
        || strEq(tag, "input")
        || strEq(tag, "link")
        || strEq(tag, "meta")
        || strEq(tag, "param")
        || strEq(tag, "source")
        || strEq(tag, "track")
        || strEq(tag, "wbr");
}

fn isRawTextTag(tag: string): bool {
    return strEq(tag, "script")
        || strEq(tag, "style")
        || strEq(tag, "textarea")
        || strEq(tag, "title")
        || strEq(tag, "xmp");
}

fn isBlockTagClosingP(tag: string): bool {
    return strEq(tag, "p")
        || strEq(tag, "div")
        || strEq(tag, "h1")
        || strEq(tag, "h2")
        || strEq(tag, "h3")
        || strEq(tag, "h4")
        || strEq(tag, "h5")
        || strEq(tag, "h6")
        || strEq(tag, "ul")
        || strEq(tag, "ol")
        || strEq(tag, "li")
        || strEq(tag, "pre")
        || strEq(tag, "blockquote")
        || strEq(tag, "table")
        || strEq(tag, "hr")
        || strEq(tag, "section")
        || strEq(tag, "article")
        || strEq(tag, "header")
        || strEq(tag, "footer")
        || strEq(tag, "nav")
        || strEq(tag, "aside")
        || strEq(tag, "main")
        || strEq(tag, "form")
        || strEq(tag, "figure")
        || strEq(tag, "dl");
}

fn appendUtf8Codepoint(out: *OwnedBytes, cp: u32): void ! std.mem.Allocator.Error {
    if (cp == 0 || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) {
        // Replacement char U+FFFD
        out.appendSlice("\xEF\xBF\xBD") catch return error.OutOfMemory;
        return;
    }
    if (cp < 0x80) {
        out.appendByte(cp as u8) catch return error.OutOfMemory;
    } else if (cp < 0x800) {
        out.appendByte((0xC0 | (cp >> 6)) as u8) catch return error.OutOfMemory;
        out.appendByte((0x80 | (cp & 0x3F)) as u8) catch return error.OutOfMemory;
    } else if (cp < 0x10000) {
        out.appendByte((0xE0 | (cp >> 12)) as u8) catch return error.OutOfMemory;
        out.appendByte((0x80 | ((cp >> 6) & 0x3F)) as u8) catch return error.OutOfMemory;
        out.appendByte((0x80 | (cp & 0x3F)) as u8) catch return error.OutOfMemory;
    } else {
        out.appendByte((0xF0 | (cp >> 18)) as u8) catch return error.OutOfMemory;
        out.appendByte((0x80 | ((cp >> 12) & 0x3F)) as u8) catch return error.OutOfMemory;
        out.appendByte((0x80 | ((cp >> 6) & 0x3F)) as u8) catch return error.OutOfMemory;
        out.appendByte((0x80 | (cp & 0x3F)) as u8) catch return error.OutOfMemory;
    }
}

fn decodeNamedEntity(name: string): string? {
    if (strEq(name, "amp")) return "&";
    if (strEq(name, "lt")) return "<";
    if (strEq(name, "gt")) return ">";
    if (strEq(name, "quot")) return "\"";
    if (strEq(name, "apos")) return "'";
    if (strEq(name, "nbsp")) return "\xC2\xA0";
    if (strEq(name, "ndash")) return "\xE2\x80\x93";
    if (strEq(name, "mdash")) return "\xE2\x80\x94";
    if (strEq(name, "hellip")) return "\xE2\x80\xA6";
    if (strEq(name, "copy")) return "\xC2\xA9";
    if (strEq(name, "reg")) return "\xC2\xAE";
    if (strEq(name, "trade")) return "\xE2\x84\xA2";
    if (strEq(name, "times")) return "\xC3\x97";
    if (strEq(name, "divide")) return "\xC3\xB7";
    if (strEq(name, "plusmn")) return "\xC2\xB1";
    if (strEq(name, "le")) return "\xE2\x89\xA4";
    if (strEq(name, "ge")) return "\xE2\x89\xA5";
    if (strEq(name, "ne")) return "\xE2\x89\xA0";
    if (strEq(name, "infin")) return "\xE2\x88\x9E";
    if (strEq(name, "rarr")) return "\xE2\x86\x92";
    if (strEq(name, "larr")) return "\xE2\x86\x90";
    if (strEq(name, "lsquo")) return "\xE2\x80\x98";
    if (strEq(name, "rsquo")) return "\xE2\x80\x99";
    if (strEq(name, "ldquo")) return "\xE2\x80\x9C";
    if (strEq(name, "rdquo")) return "\xE2\x80\x9D";
    if (strEq(name, "bull")) return "\xE2\x80\xA2";
    if (strEq(name, "middot")) return "\xC2\xB7";
    return null;
}

pub fn decodeHtmlEntities(alloc: std.mem.Allocator, input: string): ([]u8) ! std.mem.Allocator.Error {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    out.reserve(input.len) catch return error.OutOfMemory;

    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == '&') {
            let semi: usize = i + 1;
            const max_scan = if (i + 16 < input.len) i + 16 else input.len;
            let found_semi = false;
            while (semi < max_scan) : (semi += 1) {
                if (input[semi] == ';') {
                    found_semi = true;
                    break;
                }
                if (input[semi] == '&' || input[semi] == '<' || isHtmlSpace(input[semi])) {
                    break;
                }
            }
            if (found_semi && semi > i + 1) {
                const entity = input[i + 1 .. semi];
                if (entity[0] == '#') {
                    if (entity.len >= 2 && (entity[1] == 'x' || entity[1] == 'X')) {
                        let val: u32 = 0;
                        let valid = entity.len > 2;
                        let k: usize = 2;
                        while (k < entity.len) : (k += 1) {
                            const ch = entity[k];
                            let d: u32 = 0;
                            if (ch >= '0' && ch <= '9') {
                                d = (ch - '0') as u32;
                            } else if (ch >= 'a' && ch <= 'f') {
                                d = (ch - 'a' + 10) as u32;
                            } else if (ch >= 'A' && ch <= 'F') {
                                d = (ch - 'A' + 10) as u32;
                            } else {
                                valid = false;
                                break;
                            }
                            if (val <= 0x10FFFF) {
                                val = val * 16 + d;
                            }
                        }
                        if (valid) {
                            appendUtf8Codepoint(*out, val)?;
                            i = semi + 1;
                            continue;
                        }
                    } else if (entity.len >= 2) {
                        let val: u32 = 0;
                        let valid = true;
                        let k: usize = 1;
                        while (k < entity.len) : (k += 1) {
                            const ch = entity[k];
                            if (ch >= '0' && ch <= '9') {
                                if (val <= 0x10FFFF) {
                                    val = val * 10 + ((ch - '0') as u32);
                                }
                            } else {
                                valid = false;
                                break;
                            }
                        }
                        if (valid) {
                            appendUtf8Codepoint(*out, val)?;
                            i = semi + 1;
                            continue;
                        }
                    }
                } else {
                    if (decoded := decodeNamedEntity(entity)) {
                        out.appendSlice(decoded) catch return error.OutOfMemory;
                        i = semi + 1;
                        continue;
                    }
                }
            }
        }
        out.appendByte(input[i]) catch return error.OutOfMemory;
        i += 1;
    }

    return out.toOwnedSlice() catch return error.OutOfMemory;
}

fn dupeLower(alloc: std.mem.Allocator, s: string): ([]u8) ! std.mem.Allocator.Error {
    let buf = unsafe { alloc.alloc(u8, s.len) }?;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        buf[i] = asciiLower(s[i]);
    }
    return buf;
}

pub struct DomTree {
    alloc: std.mem.Allocator;
    pub nodes: ManagedVec<DomNode>;
    pub attrs: ManagedVec<Attr>;

    pub static fn init(alloc: std.mem.Allocator): DomTree {
        return DomTree{
            alloc: alloc,
            nodes: ManagedVec<DomNode>.init(alloc),
            attrs: ManagedVec<Attr>.init(alloc),
        };
    }

    pub fn deinit(*_) {
        unsafe {
            let i: usize = 0;
            while (i < _.nodes.items.len) : (i += 1) {
                if (_.nodes.items[i].tag.len > 0) {
                    _.alloc.free(_.nodes.items[i].tag);
                }
                if (_.nodes.items[i].text.len > 0) {
                    _.alloc.free(_.nodes.items[i].text);
                }
            }
            let j: usize = 0;
            while (j < _.attrs.items.len) : (j += 1) {
                if (_.attrs.items[j].name.len > 0) {
                    _.alloc.free(_.attrs.items[j].name);
                }
                if (_.attrs.items[j].value.len > 0) {
                    _.alloc.free(_.attrs.items[j].value);
                }
            }
        }
        _.nodes.deinit();
        _.attrs.deinit();
    }

    pub fn addNode(*_, node: DomNode): u32 ! std.mem.Allocator.Error {
        const id: u32 = _.nodes.items.len as u32;
        _.nodes.push(node) catch return error.OutOfMemory;
        return id;
    }

    pub fn appendChild(*_, parent_id: u32, child_id: u32) {
        _.nodes.items[child_id as usize].parent = parent_id;
        const last = _.nodes.items[parent_id as usize].last_child;
        if (last == NO_NODE) {
            _.nodes.items[parent_id as usize].first_child = child_id;
            _.nodes.items[parent_id as usize].last_child = child_id;
        } else {
            _.nodes.items[last as usize].next_sibling = child_id;
            _.nodes.items[parent_id as usize].last_child = child_id;
        }
    }

    pub fn getAttr(node_id: u32, name: string): string? {
        const n = _.nodes.items[node_id as usize];
        let i: u32 = 0;
        while (i < n.attr_len) : (i += 1) {
            const a = _.attrs.items[(n.attr_start + i) as usize];
            if (eqIgnoreCase(a.name, name)) {
                return a.value;
            }
        }
        return null;
    }

    pub fn hasAttr(node_id: u32, name: string): bool {
        return _.getAttr(node_id, name) != null;
    }

    pub fn findBody(): u32 {
        // Depth-first search for <body>; fall back to root document (0)
        let i: usize = 0;
        while (i < _.nodes.items.len) : (i += 1) {
            const n = _.nodes.items[i];
            if (n.kind == NodeKind.Element && strEq(n.tag, "body")) {
                return i as u32;
            }
        }
        return 0;
    }

    pub static fn parse(alloc: std.mem.Allocator, html: string): DomTree ! std.mem.Allocator.Error {
        let tree = DomTree.init(alloc);
        errdefer tree.deinit();

        const root_id = tree.addNode(DomNode{
            kind: NodeKind.Document,
            tag: "",
            text: "",
            attr_start: 0,
            attr_len: 0,
            parent: NO_NODE,
            first_child: NO_NODE,
            last_child: NO_NODE,
            next_sibling: NO_NODE,
        })?;

        let stack = ManagedVec<u32>.init(alloc);
        defer stack.deinit();
        stack.push(root_id) catch return error.OutOfMemory;

        let i: usize = 0;
        const n = html.len;

        while (i < n) {
            if (html[i] == '<') {
                // Comment: <!-- ... -->
                if (i + 4 <= n && strEq(html[i .. i + 4], "<!--")) {
                    let end = i + 4;
                    while (end + 3 <= n) : (end += 1) {
                        if (strEq(html[end .. end + 3], "-->")) {
                            end += 3;
                            break;
                        }
                    }
                    if (end + 3 > n && !(end >= 3 && strEq(html[end - 3 .. end], "-->"))) {
                        end = n;
                    }
                    i = end;
                    continue;
                }
                // CDATA: <![CDATA[ ... ]]>
                if (i + 9 <= n && startsWithIgnoreCase(html[i .. i + 9], "<![CDATA[")) {
                    const start = i + 9;
                    let end = start;
                    while (end + 3 <= n) : (end += 1) {
                        if (strEq(html[end .. end + 3], "]]>")) {
                            break;
                        }
                    }
                    const text_copy = unsafe { alloc.dupe(u8, html[start..end]) }?;
                    const txt_id = tree.addNode(DomNode{
                        kind: NodeKind.Text,
                        tag: "",
                        text: text_copy,
                        attr_start: 0,
                        attr_len: 0,
                        parent: NO_NODE,
                        first_child: NO_NODE,
                        last_child: NO_NODE,
                        next_sibling: NO_NODE,
                    })?;
                    tree.appendChild(stack.items[stack.items.len - 1], txt_id);
                    i = if (end + 3 <= n) end + 3 else n;
                    continue;
                }
                // Doctype or declaration <! ... > or processing instruction <? ... >
                if (i + 1 < n && (html[i + 1] == '!' || html[i + 1] == '?')) {
                    let end = i + 2;
                    while (end < n && html[end] != '>') : (end += 1) {}
                    i = if (end < n) end + 1 else n;
                    continue;
                }
                // Closing tag: </tag>
                if (i + 1 < n && html[i + 1] == '/') {
                    let t_start = i + 2;
                    while (t_start < n && isHtmlSpace(html[t_start])) : (t_start += 1) {}
                    let t_end = t_start;
                    while (t_end < n && !isHtmlSpace(html[t_end]) && html[t_end] != '>' && html[t_end] != '/') : (t_end += 1) {}
                    const raw_tag = html[t_start..t_end];
                    let close_gt = t_end;
                    while (close_gt < n && html[close_gt] != '>') : (close_gt += 1) {}
                    i = if (close_gt < n) close_gt + 1 else n;

                    if (raw_tag.len > 0) {
                        // Pop up to matching tag on stack (keep root at index 0)
                        let s_idx = stack.items.len;
                        let matched: usize? = null;
                        while (s_idx > 1) {
                            s_idx -= 1;
                            const nid = stack.items[s_idx];
                            if (eqIgnoreCase(tree.nodes.items[nid as usize].tag, raw_tag)) {
                                matched = s_idx;
                                break;
                            }
                        }
                        if (m := matched) {
                            stack.len = m;
                            stack.items = stack.buf[0..m];
                        }
                    }
                    continue;
                }
                // Opening tag: <tag ...>
                if (i + 1 < n && ((html[i + 1] >= 'a' && html[i + 1] <= 'z') || (html[i + 1] >= 'A' && html[i + 1] <= 'Z'))) {
                    const t_start = i + 1;
                    let t_end = t_start;
                    while (t_end < n && !isHtmlSpace(html[t_end]) && html[t_end] != '>' && html[t_end] != '/') : (t_end += 1) {}
                    const tag_lower = dupeLower(alloc, html[t_start..t_end])?;
                    errdefer {
                        unsafe {
                            alloc.free(tag_lower);
                        }
                    }

                    const attr_start: u32 = tree.attrs.items.len as u32;
                    let attr_len: u32 = 0;
                    let self_closing = false;

                    let p = t_end;
                    while (p < n) {
                        while (p < n && isHtmlSpace(html[p])) : (p += 1) {}
                        if (p >= n) break;
                        if (html[p] == '>') {
                            p += 1;
                            break;
                        }
                        if (html[p] == '/') {
                            if (p + 1 < n && html[p + 1] == '>') {
                                self_closing = true;
                                p += 2;
                                break;
                            }
                            p += 1;
                            continue;
                        }
                        // Attribute name
                        const a_start = p;
                        while (p < n && !isHtmlSpace(html[p]) && html[p] != '=' && html[p] != '>' && html[p] != '/') : (p += 1) {}
                        const a_end = p;
                        if (a_end == a_start) {
                            p += 1;
                            continue;
                        }
                        const attr_name = dupeLower(alloc, html[a_start..a_end])?;
                        errdefer {
                            unsafe {
                                alloc.free(attr_name);
                            }
                        }

                        while (p < n && isHtmlSpace(html[p])) : (p += 1) {}
                        let attr_val: []u8 = "";
                        if (p < n && html[p] == '=') {
                            p += 1;
                            while (p < n && isHtmlSpace(html[p])) : (p += 1) {}
                            if (p < n && (html[p] == '"' || html[p] == '\'')) {
                                const quote = html[p];
                                p += 1;
                                const v_start = p;
                                while (p < n && html[p] != quote) : (p += 1) {}
                                const v_end = p;
                                if (p < n) p += 1;
                                attr_val = decodeHtmlEntities(alloc, html[v_start..v_end])?;
                            } else {
                                const v_start = p;
                                while (p < n && !isHtmlSpace(html[p]) && html[p] != '>') : (p += 1) {}
                                attr_val = decodeHtmlEntities(alloc, html[v_start..p])?;
                            }
                        }
                        tree.attrs.push(Attr{
                            name: attr_name,
                            value: attr_val,
                        }) catch return error.OutOfMemory;
                        attr_len += 1;
                    }
                    i = p;

                    // Implicit closing for common HTML omission patterns
                    if (stack.items.len > 1) {
                        const top_tag = tree.nodes.items[stack.items[stack.items.len - 1] as usize].tag;
                        if (strEq(top_tag, "p") && isBlockTagClosingP(tag_lower)) {
                            * = stack.pop();
                        } else if (strEq(top_tag, "li") && strEq(tag_lower, "li")) {
                            * = stack.pop();
                        } else if ((strEq(top_tag, "td") || strEq(top_tag, "th")) && (strEq(tag_lower, "td") || strEq(tag_lower, "th") || strEq(tag_lower, "tr"))) {
                            * = stack.pop();
                        } else if (strEq(top_tag, "tr") && strEq(tag_lower, "tr")) {
                            * = stack.pop();
                        }
                    }

                    const elem_id = tree.addNode(DomNode{
                        kind: NodeKind.Element,
                        tag: tag_lower,
                        text: "",
                        attr_start: attr_start,
                        attr_len: attr_len,
                        parent: NO_NODE,
                        first_child: NO_NODE,
                        last_child: NO_NODE,
                        next_sibling: NO_NODE,
                    })?;
                    tree.appendChild(stack.items[stack.items.len - 1], elem_id);

                    const is_void = self_closing || isVoidTag(tree.nodes.items[elem_id as usize].tag);
                    if (!is_void) {
                        if (isRawTextTag(tree.nodes.items[elem_id as usize].tag)) {
                            // Consume raw text until matching </tag>
                            const raw_start = i;
                            const elem_tag = tree.nodes.items[elem_id as usize].tag;
                            let scan = i;
                            let raw_end = n;
                            while (scan < n) {
                                if (html[scan] == '<' && scan + 2 + elem_tag.len <= n && html[scan + 1] == '/') {
                                    if (eqIgnoreCase(html[scan + 2 .. scan + 2 + elem_tag.len], elem_tag)) {
                                        let after = scan + 2 + elem_tag.len;
                                        while (after < n && isHtmlSpace(html[after])) : (after += 1) {}
                                        if (after < n && html[after] == '>') {
                                            raw_end = scan;
                                            i = after + 1;
                                            break;
                                        }
                                    }
                                }
                                scan += 1;
                            }
                            if (raw_end == n) {
                                i = n;
                            }
                            if (raw_end > raw_start) {
                                const raw_text = unsafe { alloc.dupe(u8, html[raw_start..raw_end]) }?;
                                const raw_txt_id = tree.addNode(DomNode{
                                    kind: NodeKind.Text,
                                    tag: "",
                                    text: raw_text,
                                    attr_start: 0,
                                    attr_len: 0,
                                    parent: NO_NODE,
                                    first_child: NO_NODE,
                                    last_child: NO_NODE,
                                    next_sibling: NO_NODE,
                                })?;
                                tree.appendChild(elem_id, raw_txt_id);
                            }
                        } else {
                            stack.push(elem_id) catch return error.OutOfMemory;
                        }
                    }
                    continue;
                }
            }

            // Text node until next '<'
            const txt_start = i;
            i += 1;
            while (i < n && html[i] != '<') : (i += 1) {}
            const decoded = decodeHtmlEntities(alloc, html[txt_start..i])?;
            const txt_id = tree.addNode(DomNode{
                kind: NodeKind.Text,
                tag: "",
                text: decoded,
                attr_start: 0,
                attr_len: 0,
                parent: NO_NODE,
                first_child: NO_NODE,
                last_child: NO_NODE,
                next_sibling: NO_NODE,
            })?;
            tree.appendChild(stack.items[stack.items.len - 1], txt_id);
        }

        return tree;
    }
}
