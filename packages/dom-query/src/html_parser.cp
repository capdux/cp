// HTML5-inspired tokenizer and DOM tree builder for documents and fragments.
// Supports DOCTYPE, comments, raw text elements, void elements, optional end-tag auto-closing,
// quoted/unquoted/boolean attributes, and HTML5 entity decoding.
const std = @import("std");
import {
    Attr,
    isHtmlWhitespace,
    allocAsciiLower,
    decodeHtmlEntities,
    isVoidTag,
    isRawTextTag,
} from "./entities.cp";
import { NodeId, NodeKind, Element, NodeData } from "./node_data.cp";
import { Tree } from "./tree.cp";

pub enum QuirksMode: u8 {
    NoQuirks,
    LimitedQuirks,
    Quirks,
}

pub struct ParseResult {
    tree: Tree,
    quirks_mode: QuirksMode,
}

/// Parse a full HTML document string (ensuring `<html>`, `<head>`, `<body>` structure).
pub fn parseHtmlDocument(alloc: std.mem.Allocator, html: []const u8): !ParseResult {
    let tree = try Tree.init(alloc, NodeData.document());
    errdefer tree.deinit();

    let quirks = QuirksMode.NoQuirks;
    let stack: std.ArrayListUnmanaged(NodeId) = .empty;
    defer stack.deinit(alloc);
    try stack.append(alloc, tree.rootId());

    try parseIntoTree(alloc, &tree, html, &stack, &quirks, false);

    // Ensure document has an <html> element if body/fragment nodes were placed directly under root
    if (!hasDirectChildTag(&tree, tree.rootId(), "html")) {
        let html_id = try tree.createElement("html");
        let head_id = try tree.createElement("head");
        let body_id = try tree.createElement("body");
        tree.appendChild(html_id, head_id);
        tree.appendChild(html_id, body_id);

        // Move non-doctype root children into head or body
        let cur = tree.get(tree.rootId()).?.first_child;
        while (cid := cur) {
            const cn = tree.get(cid) orelse break;
            const next = cn.next_sibling;
            if (cn.data.kind != NodeKind.Doctype) {
                if (cn.hasTagName("head")) {
                    tree.reparentChildren(cid, head_id);
                    tree.removeFromParent(cid);
                } else if (cn.hasTagName("body")) {
                    tree.reparentChildren(cid, body_id);
                    tree.removeFromParent(cid);
                } else if (isHeadMetadataTag(cn.tagName() orelse "")) {
                    tree.appendChild(head_id, cid);
                } else {
                    tree.appendChild(body_id, cid);
                }
            }
            cur = next;
        }
        tree.appendChild(tree.rootId(), html_id);
    }

    return ParseResult { tree: tree, quirks_mode: quirks };
}

/// Parse an HTML fragment string into a Fragment-rooted Tree (no implicit `<html>`/`<body>` wrapping).
pub fn parseHtmlFragment(alloc: std.mem.Allocator, html: []const u8): !Tree {
    let tree = try Tree.init(alloc, NodeData.fragment());
    errdefer tree.deinit();

    let quirks = QuirksMode.NoQuirks;
    let stack: std.ArrayListUnmanaged(NodeId) = .empty;
    defer stack.deinit(alloc);
    try stack.append(alloc, tree.rootId());

    try parseIntoTree(alloc, &tree, html, &stack, &quirks, true);
    return tree;
}

fn hasDirectChildTag(tree: *const Tree, parent_id: NodeId, tag: []const u8): bool {
    const p = tree.get(parent_id) orelse return false;
    let cur = p.first_child;
    while (cid := cur) {
        const cn = tree.get(cid) orelse break;
        if (cn.hasTagName(tag)) return true;
        cur = cn.next_sibling;
    }
    return false;
}

fn isHeadMetadataTag(tag: []const u8): bool {
    return std.mem.eql(u8, tag, "title") ||
        std.mem.eql(u8, tag, "meta") ||
        std.mem.eql(u8, tag, "link") ||
        std.mem.eql(u8, tag, "base") ||
        std.mem.eql(u8, tag, "style");
}

/// Determine whether opening `new_tag` should implicitly close `open_tag` on the stack.
fn shouldAutoClose(open_tag: []const u8, new_tag: []const u8): bool {
    if (std.mem.eql(u8, open_tag, "p")) {
        if (std.mem.eql(u8, new_tag, "p") || std.mem.eql(u8, new_tag, "div") ||
            std.mem.eql(u8, new_tag, "h1") || std.mem.eql(u8, new_tag, "h2") ||
            std.mem.eql(u8, new_tag, "h3") || std.mem.eql(u8, new_tag, "h4") ||
            std.mem.eql(u8, new_tag, "h5") || std.mem.eql(u8, new_tag, "h6") ||
            std.mem.eql(u8, new_tag, "ul") || std.mem.eql(u8, new_tag, "ol") ||
            std.mem.eql(u8, new_tag, "pre") || std.mem.eql(u8, new_tag, "blockquote") ||
            std.mem.eql(u8, new_tag, "table") || std.mem.eql(u8, new_tag, "hr") ||
            std.mem.eql(u8, new_tag, "section") || std.mem.eql(u8, new_tag, "article") ||
            std.mem.eql(u8, new_tag, "header") || std.mem.eql(u8, new_tag, "footer") ||
            std.mem.eql(u8, new_tag, "main") || std.mem.eql(u8, new_tag, "nav") ||
            std.mem.eql(u8, new_tag, "aside") || std.mem.eql(u8, new_tag, "form"))
        {
            return true;
        }
    }
    if (std.mem.eql(u8, open_tag, "li") && std.mem.eql(u8, new_tag, "li")) return true;
    if ((std.mem.eql(u8, open_tag, "dt") || std.mem.eql(u8, open_tag, "dd")) &&
        (std.mem.eql(u8, new_tag, "dt") || std.mem.eql(u8, new_tag, "dd"))) return true;
    if ((std.mem.eql(u8, open_tag, "td") || std.mem.eql(u8, open_tag, "th")) &&
        (std.mem.eql(u8, new_tag, "td") || std.mem.eql(u8, new_tag, "th") || std.mem.eql(u8, new_tag, "tr"))) return true;
    if (std.mem.eql(u8, open_tag, "tr") && std.mem.eql(u8, new_tag, "tr")) return true;
    if (std.mem.eql(u8, open_tag, "option") && (std.mem.eql(u8, new_tag, "option") || std.mem.eql(u8, new_tag, "optgroup"))) return true;
    if (std.mem.eql(u8, open_tag, "head") && std.mem.eql(u8, new_tag, "body")) return true;
    return false;
}

fn isTagNameChar(c: u8): bool {
    return std.ascii.isAlphanumeric(c) || c == '-' || c == '_' || c == ':';
}

fn isAttrNameChar(c: u8): bool {
    return !isHtmlWhitespace(c) && c != '=' && c != '>' && c != '/' && c != '"' && c != '\'' && c != '<';
}

fn parseIntoTree(
    alloc: std.mem.Allocator,
    tree: *Tree,
    src: []const u8,
    stack: *std.ArrayListUnmanaged(NodeId),
    quirks: *QuirksMode,
    is_fragment: bool,
): !void {
    let pos: usize = 0;
    const len = src.len;

    while (pos < len) {
        if (src[pos] != '<') {
            const start = pos;
            while (pos < len && src[pos] != '<') pos += 1;
            const decoded = try decodeHtmlEntities(alloc, src[start..pos]);
            defer { unsafe { alloc.free(decoded); } }
            if (decoded.len > 0) {
                const parent_id = stack.items[stack.items.len - 1];
                * = try tree.appendTextCoalesced(parent_id, decoded);
            }
            continue;
        }

        // Comment: <!-- ... -->
        if (pos + 4 <= len && std.mem.eql(u8, src[pos..pos + 4], "<!--")) {
            pos += 4;
            const cstart = pos;
            let cend = len;
            while (pos + 2 < len) {
                if (src[pos] == '-' && src[pos + 1] == '-' && src[pos + 2] == '>') {
                    cend = pos;
                    pos += 3;
                    break;
                }
                pos += 1;
            }
            if (cend == len) pos = len;
            const cid = try tree.createComment(src[cstart..cend]);
            tree.appendChild(stack.items[stack.items.len - 1], cid);
            continue;
        }

        // DOCTYPE: <!DOCTYPE ...>
        if (pos + 9 <= len && std.ascii.eqlIgnoreCase(src[pos..pos + 9], "<!doctype")) {
            pos += 9;
            while (pos < len && isHtmlWhitespace(src[pos])) pos += 1;
            const nstart = pos;
            while (pos < len && !isHtmlWhitespace(src[pos]) && src[pos] != '>') pos += 1;
            const dname = src[nstart..pos];
            while (pos < len && src[pos] != '>') pos += 1;
            if (pos < len && src[pos] == '>') pos += 1;
            if (!is_fragment) {
                if (!std.ascii.eqlIgnoreCase(dname, "html")) {
                    quirks.* = QuirksMode.Quirks;
                }
                let dt = try NodeData.doctypeNode(alloc, if (dname.len > 0) dname else "html", "", "");
                errdefer dt.deinit(alloc);
                const did = try tree.createNode(dt);
                tree.appendChild(tree.rootId(), did);
            }
            continue;
        }

        // CDATA: <![CDATA[ ... ]]>
        if (pos + 9 <= len && std.mem.eql(u8, src[pos..pos + 9], "<![CDATA[")) {
            pos += 9;
            const start = pos;
            let end = len;
            while (pos + 2 < len) {
                if (src[pos] == ']' && src[pos + 1] == ']' && src[pos + 2] == '>') {
                    end = pos;
                    pos += 3;
                    break;
                }
                pos += 1;
            }
            if (end == len) pos = len;
            const parent_id = stack.items[stack.items.len - 1];
            * = try tree.appendTextCoalesced(parent_id, src[start..end]);
            continue;
        }

        // Processing instruction or bogus comment: <?...?> or <!...>
        if (pos + 1 < len && (src[pos + 1] == '?' || src[pos + 1] == '!')) {
            pos += 2;
            while (pos < len && src[pos] != '>') pos += 1;
            if (pos < len) pos += 1;
            continue;
        }

        // End tag: </tag>
        if (pos + 1 < len && src[pos + 1] == '/') {
            pos += 2;
            while (pos < len && isHtmlWhitespace(src[pos])) pos += 1;
            const tstart = pos;
            while (pos < len && isTagNameChar(src[pos])) pos += 1;
            const raw_tag = src[tstart..pos];
            while (pos < len && src[pos] != '>') pos += 1;
            if (pos < len) pos += 1;

            if (raw_tag.len > 0) {
                // Pop matching element from stack (never pop root at index 0)
                let idx: usize = stack.items.len;
                while (idx > 1) {
                    idx -= 1;
                    const nid = stack.items[idx];
                    if (n := tree.get(nid)) {
                        if (n.hasTagName(raw_tag)) {
                            stack.items.len = idx;
                            break;
                        }
                    }
                }
            }
            continue;
        }

        // Start tag: <tag attr="val" ...>
        if (pos + 1 < len && std.ascii.isAlphabetic(src[pos + 1])) {
            pos += 1;
            const tstart = pos;
            while (pos < len && isTagNameChar(src[pos])) pos += 1;
            const raw_tag = src[tstart..pos];
            const lower_tag = try allocAsciiLower(alloc, raw_tag);
            defer { unsafe { alloc.free(lower_tag); } }

            // Auto-close implicitly closed elements on top of stack
            while (stack.items.len > 1) {
                const top_id = stack.items[stack.items.len - 1];
                const top_tag = (tree.get(top_id).?.tagName()) orelse break;
                if (shouldAutoClose(top_tag, lower_tag)) {
                    * = stack.pop();
                } else {
                    break;
                }
            }

            let el = try Element.init(alloc, lower_tag);
            errdefer el.deinit(alloc);

            let self_closing = false;
            while (pos < len) {
                while (pos < len && isHtmlWhitespace(src[pos])) pos += 1;
                if (pos >= len) break;
                if (src[pos] == '>') {
                    pos += 1;
                    break;
                }
                if (src[pos] == '/' && pos + 1 < len && src[pos + 1] == '>') {
                    self_closing = true;
                    pos += 2;
                    break;
                }
                if (src[pos] == '/') {
                    pos += 1;
                    continue;
                }

                // Attribute name
                const astart = pos;
                while (pos < len && isAttrNameChar(src[pos])) pos += 1;
                const aname = src[astart..pos];
                if (aname.len == 0) {
                    pos += 1;
                    continue;
                }

                while (pos < len && isHtmlWhitespace(src[pos])) pos += 1;
                let aval_raw: []const u8 = "";
                if (pos < len && src[pos] == '=') {
                    pos += 1;
                    while (pos < len && isHtmlWhitespace(src[pos])) pos += 1;
                    if (pos < len && (src[pos] == '"' || src[pos] == '\'')) {
                        const quote = src[pos];
                        pos += 1;
                        const vstart = pos;
                        while (pos < len && src[pos] != quote) pos += 1;
                        aval_raw = src[vstart..pos];
                        if (pos < len && src[pos] == quote) pos += 1;
                    } else {
                        const vstart = pos;
                        while (pos < len && !isHtmlWhitespace(src[pos]) && src[pos] != '>') pos += 1;
                        aval_raw = src[vstart..pos];
                    }
                }
                const decoded_val = try decodeHtmlEntities(alloc, aval_raw);
                defer { unsafe { alloc.free(decoded_val); } }
                if (!el.hasAttr(aname)) {
                    try el.setAttr(alloc, aname, decoded_val);
                }
            }

            const elem_id = try tree.createNode(NodeData.elementNode(el));
            tree.appendChild(stack.items[stack.items.len - 1], elem_id);

            // Handle raw text elements (<script>, <style>, <textarea>, <title>)
            if (!self_closing && isRawTextTag(lower_tag)) {
                const rstart = pos;
                let rend = len;
                while (pos < len) {
                    if (src[pos] == '<' && pos + 2 + lower_tag.len <= len && src[pos + 1] == '/') {
                        const cand = src[pos + 2..pos + 2 + lower_tag.len];
                        if (std.ascii.eqlIgnoreCase(cand, lower_tag)) {
                            const after = pos + 2 + lower_tag.len;
                            if (after >= len || src[after] == '>' || isHtmlWhitespace(src[after])) {
                                rend = pos;
                                pos = after;
                                while (pos < len && src[pos] != '>') pos += 1;
                                if (pos < len) pos += 1;
                                break;
                            }
                        }
                    }
                    pos += 1;
                }
                if (rend > rstart) {
                    if (std.mem.eql(u8, lower_tag, "textarea") || std.mem.eql(u8, lower_tag, "title")) {
                        const dec_raw = try decodeHtmlEntities(alloc, src[rstart..rend]);
                        defer { unsafe { alloc.free(dec_raw); } }
                        * = try tree.appendTextCoalesced(elem_id, dec_raw);
                    } else {
                        * = try tree.appendTextCoalesced(elem_id, src[rstart..rend]);
                    }
                }
                continue;
            }

            if (!self_closing && !isVoidTag(lower_tag)) {
                try stack.append(alloc, elem_id);
            }
            continue;
        }

        // Literal '<' not starting a valid tag -> treat as text
        const parent_id = stack.items[stack.items.len - 1];
        * = try tree.appendTextCoalesced(parent_id, "<");
        pos += 1;
    }
}
