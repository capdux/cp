// Source: Absorbed from /data/dev/capsurf/_ref/moli/moli-html2md/src/html_fallback.rs | Synced: 2026-12-03
// Complex table detection (colspan/rowspan, nested tables, multi-block cells) and
// clean, sanitized HTML fallback serializer (strips useless attributes & hidden nodes).

const std = @import("std");
import { OwnedBytes } from "cap:col";
import {
    DomTree,
    NodeKind,
    NO_NODE,
    strEq,
    eqIgnoreCase,
    startsWithIgnoreCase,
    trimHtmlSpaces,
    isHtmlSpace,
} from "./dom.cp";
import { isHiddenNode, isUnsafeHref } from "./visibility.cp";
import { resolveUrlNormalized } from "./anchors.cp";
import { extractImgSrc, isSafeMediaUrl } from "./media.cp";
import { renderInputControl, renderSelectControl } from "./form.cp";

/// Parses HTML non-negative-integer span attribute (`colspan` or `rowspan`).
/// Returns true if colspan > 1, rowspan > 1, or rowspan == 0.
pub fn hasCellSpan(attr_name: string, raw_val: string): bool {
    let t = trimHtmlSpaces(raw_val);
    if (t.len == 0) return false;
    if (t[0] == '+') {
        t = t[1..t.len];
    }
    if (t.len == 0 || t[0] < '0' || t[0] > '9') return false;
    let count: u32 = 0;
    let i: usize = 0;
    while (i < t.len && t[i] >= '0' && t[i] <= '9') : (i += 1) {
        if (count < 100000) {
            count = count * 10 + ((t[i] - '0') as u32);
        }
    }
    if (count > 1) return true;
    if (eqIgnoreCase(attr_name, "rowspan") && count == 0) return true;
    return false;
}

fn isComplexBlockTagInCell(tag: string): bool {
    return strEq(tag, "table")
        || strEq(tag, "pre")
        || strEq(tag, "blockquote")
        || strEq(tag, "ul")
        || strEq(tag, "ol")
        || strEq(tag, "hr")
        || strEq(tag, "h1")
        || strEq(tag, "h2")
        || strEq(tag, "h3")
        || strEq(tag, "h4")
        || strEq(tag, "h5")
        || strEq(tag, "h6");
}

fn scanCellComplexity(tree: DomTree, node_id: u32, depth: usize, max_depth: usize, block_count: *usize): bool {
    if (depth >= max_depth) return false;
    let child = tree.nodes.items[node_id as usize].first_child;
    while (child != NO_NODE) {
        const cn = tree.nodes.items[child as usize];
        if (cn.kind == NodeKind.Element && !isHiddenNode(tree, child)) {
            if (isComplexBlockTagInCell(cn.tag)) {
                return true;
            }
            if (strEq(cn.tag, "p") || strEq(cn.tag, "div") || strEq(cn.tag, "section") || strEq(cn.tag, "article")) {
                block_count.* += 1;
                if (block_count.* >= 2) return true;
            }
            if (scanCellComplexity(tree, child, depth + 1, max_depth, block_count)) {
                return true;
            }
        }
        child = cn.next_sibling;
    }
    return false;
}

fn scanRowComplexity(tree: DomTree, tr_id: u32, depth: usize, max_depth: usize): bool {
    if (depth >= max_depth || isHiddenNode(tree, tr_id)) return false;
    let child = tree.nodes.items[tr_id as usize].first_child;
    while (child != NO_NODE) {
        const cn = tree.nodes.items[child as usize];
        if (cn.kind == NodeKind.Element && !isHiddenNode(tree, child)) {
            if (strEq(cn.tag, "th") || strEq(cn.tag, "td")) {
                if (cs := tree.getAttr(child, "colspan")) {
                    if (hasCellSpan("colspan", cs)) return true;
                }
                if (rs := tree.getAttr(child, "rowspan")) {
                    if (hasCellSpan("rowspan", rs)) return true;
                }
                let block_count: usize = 0;
                if (scanCellComplexity(tree, child, depth + 1, max_depth, *block_count)) {
                    return true;
                }
            } else if (strEq(cn.tag, "table")) {
                return true;
            }
        }
        child = cn.next_sibling;
    }
    return false;
}

/// Returns true if a `<table>` cannot be faithfully represented in GFM pipe-table syntax
/// and must fall back to clean HTML:
/// - any cell with `colspan > 1` or `rowspan > 1` (or `rowspan="0"`)
/// - nested `<table>`
/// - cell containing block structures (`<pre>`, `<ul>`, `<ol>`, `<blockquote>`, `<h1>..<h6>`, `<hr>`)
///   or multiple block elements (`<p>`, `<div>`)
/// - multi-row `<thead>`
pub fn needsTableHtmlFallback(tree: DomTree, table_id: u32, depth: usize, max_depth: usize): bool {
    if (depth >= max_depth) return false;
    let child = tree.nodes.items[table_id as usize].first_child;
    while (child != NO_NODE) {
        const cn = tree.nodes.items[child as usize];
        if (cn.kind == NodeKind.Element && !isHiddenNode(tree, child)) {
            if (strEq(cn.tag, "tr")) {
                if (scanRowComplexity(tree, child, depth + 1, max_depth)) return true;
            } else if (strEq(cn.tag, "thead") || strEq(cn.tag, "tbody") || strEq(cn.tag, "tfoot")) {
                const is_thead = strEq(cn.tag, "thead");
                let thead_rows: usize = 0;
                let sec_child = cn.first_child;
                while (sec_child != NO_NODE) {
                    const scn = tree.nodes.items[sec_child as usize];
                    if (scn.kind == NodeKind.Element && !isHiddenNode(tree, sec_child)) {
                        if (strEq(scn.tag, "tr")) {
                            if (is_thead) {
                                thead_rows += 1;
                                if (thead_rows > 1) return true;
                            }
                            if (scanRowComplexity(tree, sec_child, depth + 2, max_depth)) return true;
                        } else if (strEq(scn.tag, "table")) {
                            return true;
                        }
                    }
                    sec_child = scn.next_sibling;
                }
            } else if (strEq(cn.tag, "table")) {
                return true;
            }
        }
        child = cn.next_sibling;
    }
    return false;
}

fn isAllowedFallbackTag(tag: string): bool {
    return strEq(tag, "table")
        || strEq(tag, "caption")
        || strEq(tag, "colgroup")
        || strEq(tag, "col")
        || strEq(tag, "thead")
        || strEq(tag, "tbody")
        || strEq(tag, "tfoot")
        || strEq(tag, "tr")
        || strEq(tag, "th")
        || strEq(tag, "td")
        || strEq(tag, "p")
        || strEq(tag, "div")
        || strEq(tag, "ul")
        || strEq(tag, "ol")
        || strEq(tag, "li")
        || strEq(tag, "pre")
        || strEq(tag, "code")
        || strEq(tag, "blockquote")
        || strEq(tag, "h1")
        || strEq(tag, "h2")
        || strEq(tag, "h3")
        || strEq(tag, "h4")
        || strEq(tag, "h5")
        || strEq(tag, "h6")
        || strEq(tag, "br")
        || strEq(tag, "hr")
        || strEq(tag, "a")
        || strEq(tag, "img")
        || strEq(tag, "strong")
        || strEq(tag, "b")
        || strEq(tag, "em")
        || strEq(tag, "i")
        || strEq(tag, "del")
        || strEq(tag, "s")
        || strEq(tag, "sup")
        || strEq(tag, "sub");
}

fn isVoidFallbackTag(tag: string): bool {
    return strEq(tag, "br") || strEq(tag, "hr") || strEq(tag, "img") || strEq(tag, "col");
}

fn isTableLineTag(tag: string): bool {
    return strEq(tag, "table")
        || strEq(tag, "thead")
        || strEq(tag, "tbody")
        || strEq(tag, "tfoot")
        || strEq(tag, "tr")
        || strEq(tag, "caption");
}

fn beginHtmlLine(out: *OwnedBytes): void ! std.mem.Allocator.Error {
    while (out.len > 0 && out.items[out.len - 1] == ' ') {
        out.len -= 1;
        out.items = out.buf[0..out.len];
    }
    if (out.len > 0 && out.items[out.len - 1] != '\n') {
        out.appendByte('\n') catch return error.OutOfMemory;
    }
}

pub fn escapeHtmlText(alloc: std.mem.Allocator, text: string, preserve_ws: bool, out: *OwnedBytes): void ! std.mem.Allocator.Error {
    * = alloc;
    let i: usize = 0;
    while (i < text.len) : (i += 1) {
        const c = text[i];
        if (!preserve_ws && isHtmlSpace(c)) {
            if (out.len > 0 && out.items[out.len - 1] != ' ' && out.items[out.len - 1] != '\n' && out.items[out.len - 1] != '>') {
                out.appendByte(' ') catch return error.OutOfMemory;
            }
            continue;
        }
        if (c == '&') {
            out.appendSlice("&amp;") catch return error.OutOfMemory;
        } else if (c == '<') {
            out.appendSlice("&lt;") catch return error.OutOfMemory;
        } else if (c == '>') {
            out.appendSlice("&gt;") catch return error.OutOfMemory;
        } else if (c == '"') {
            out.appendSlice("&quot;") catch return error.OutOfMemory;
        } else if (c == '\r') {
            continue;
        } else {
            out.appendByte(c) catch return error.OutOfMemory;
        }
    }
}

pub fn escapeHtmlAttr(alloc: std.mem.Allocator, val: string, out: *OwnedBytes): void ! std.mem.Allocator.Error {
    * = alloc;
    let i: usize = 0;
    while (i < val.len) : (i += 1) {
        const c = val[i];
        if (c == '&') {
            out.appendSlice("&amp;") catch return error.OutOfMemory;
        } else if (c == '<') {
            out.appendSlice("&lt;") catch return error.OutOfMemory;
        } else if (c == '>') {
            out.appendSlice("&gt;") catch return error.OutOfMemory;
        } else if (c == '"') {
            out.appendSlice("&quot;") catch return error.OutOfMemory;
        } else if (c == '\n') {
            out.appendSlice("&#10;") catch return error.OutOfMemory;
        } else if (c == '\r') {
            out.appendSlice("&#13;") catch return error.OutOfMemory;
        } else {
            out.appendByte(c) catch return error.OutOfMemory;
        }
    }
}

fn appendSanitizedAttr(
    alloc: std.mem.Allocator,
    name: string,
    val: string,
    out: *OwnedBytes,
): void ! std.mem.Allocator.Error {
    const t = trimHtmlSpaces(val);
    if (t.len == 0) return;
    out.appendByte(' ') catch return error.OutOfMemory;
    out.appendSlice(name) catch return error.OutOfMemory;
    out.appendSlice("=\"") catch return error.OutOfMemory;
    escapeHtmlAttr(alloc, t, out)?;
    out.appendByte('"') catch return error.OutOfMemory;
}

fn renderFallbackNode(
    alloc: std.mem.Allocator,
    tree: DomTree,
    node_id: u32,
    depth: usize,
    max_depth: usize,
    base_url: string?,
    in_pre: bool,
    out: *OwnedBytes,
): void ! std.mem.Allocator.Error {
    if (depth >= max_depth) return;
    const n = tree.nodes.items[node_id as usize];

    if (n.kind == NodeKind.Text) {
        escapeHtmlText(alloc, n.text, in_pre, out)?;
        return;
    }
    if (n.kind != NodeKind.Element) return;
    if (isHiddenNode(tree, node_id)) return;

    const tag = n.tag;

    // Form inputs inside fallback table cells
    if (strEq(tag, "input")) {
        let ibuf = OwnedBytes.init(alloc);
        defer ibuf.deinit();
        renderInputControl(alloc, tree, node_id, *ibuf)?;
        if (ibuf.length() > 0) {
            escapeHtmlText(alloc, ibuf.asSlice(), false, out)?;
        }
        return;
    }
    if (strEq(tag, "select")) {
        let sbuf = OwnedBytes.init(alloc);
        defer sbuf.deinit();
        renderSelectControl(alloc, tree, node_id, *sbuf)?;
        if (sbuf.length() > 0) {
            escapeHtmlText(alloc, sbuf.asSlice(), false, out)?;
        }
        return;
    }

    // Sanitized <img>
    if (strEq(tag, "img")) {
        const alt = trimHtmlSpaces(tree.getAttr(node_id, "alt") ?? "");
        if (raw_src := extractImgSrc(tree, node_id)) {
            const resolved = resolveUrlNormalized(alloc, base_url, raw_src)?;
            defer {
                unsafe {
                    alloc.free(resolved);
                }
            }
            out.appendSlice("<img") catch return error.OutOfMemory;
            appendSanitizedAttr(alloc, "src", resolved, out)?;
            out.appendSlice(" alt=\"") catch return error.OutOfMemory;
            escapeHtmlAttr(alloc, alt, out)?;
            out.appendByte('"') catch return error.OutOfMemory;
            if (ti := tree.getAttr(node_id, "title")) {
                appendSanitizedAttr(alloc, "title", ti, out)?;
            }
            out.appendByte('>') catch return error.OutOfMemory;
        } else if (alt.len > 0) {
            escapeHtmlText(alloc, alt, false, out)?;
        }
        return;
    }

    // Sanitized <a>
    if (strEq(tag, "a")) {
        const raw_href_opt = tree.getAttr(node_id, "href");
        const valid_href = if (h := raw_href_opt)
            (trimHtmlSpaces(h).len > 0 && !isUnsafeHref(h) && !strEq(trimHtmlSpaces(h), "#"))
        else
            false;

        if (valid_href) {
            const resolved = resolveUrlNormalized(alloc, base_url, raw_href_opt.?)?;
            defer {
                unsafe {
                    alloc.free(resolved);
                }
            }
            out.appendSlice("<a") catch return error.OutOfMemory;
            appendSanitizedAttr(alloc, "href", resolved, out)?;
            if (ti := tree.getAttr(node_id, "title")) {
                appendSanitizedAttr(alloc, "title", ti, out)?;
            }
            out.appendByte('>') catch return error.OutOfMemory;
            let child = n.first_child;
            while (child != NO_NODE) {
                renderFallbackNode(alloc, tree, child, depth + 1, max_depth, base_url, in_pre, out)?;
                child = tree.nodes.items[child as usize].next_sibling;
            }
            out.appendSlice("</a>") catch return error.OutOfMemory;
        } else {
            let child = n.first_child;
            while (child != NO_NODE) {
                renderFallbackNode(alloc, tree, child, depth + 1, max_depth, base_url, in_pre, out)?;
                child = tree.nodes.items[child as usize].next_sibling;
            }
        }
        return;
    }

    if (isAllowedFallbackTag(tag)) {
        if (isTableLineTag(tag)) {
            beginHtmlLine(out)?;
        }
        out.appendByte('<') catch return error.OutOfMemory;
        out.appendSlice(tag) catch return error.OutOfMemory;

        // Semantic whitelist attributes only
        if (strEq(tag, "td") || strEq(tag, "th")) {
            if (v := tree.getAttr(node_id, "colspan")) {
                if (hasCellSpan("colspan", v)) appendSanitizedAttr(alloc, "colspan", v, out)?;
            }
            if (v := tree.getAttr(node_id, "rowspan")) {
                if (hasCellSpan("rowspan", v)) appendSanitizedAttr(alloc, "rowspan", v, out)?;
            }
            if (v := tree.getAttr(node_id, "scope")) {
                appendSanitizedAttr(alloc, "scope", v, out)?;
            }
            if (v := tree.getAttr(node_id, "headers")) {
                appendSanitizedAttr(alloc, "headers", v, out)?;
            }
        } else if (strEq(tag, "ol")) {
            if (v := tree.getAttr(node_id, "start")) {
                appendSanitizedAttr(alloc, "start", v, out)?;
            }
        } else if (strEq(tag, "col") || strEq(tag, "colgroup")) {
            if (v := tree.getAttr(node_id, "span")) {
                appendSanitizedAttr(alloc, "span", v, out)?;
            }
        } else if (strEq(tag, "code")) {
            // Preserve language-xxx class on code elements if present
            if (cls := tree.getAttr(node_id, "class")) {
                let ci: usize = 0;
                while (ci < cls.len) {
                    while (ci < cls.len && isHtmlSpace(cls[ci])) : (ci += 1) {}
                    const st = ci;
                    while (ci < cls.len && !isHtmlSpace(cls[ci])) : (ci += 1) {}
                    if (ci > st && startsWithIgnoreCase(cls[st..ci], "language-")) {
                        appendSanitizedAttr(alloc, "class", cls[st..ci], out)?;
                        break;
                    }
                }
            }
        }

        out.appendByte('>') catch return error.OutOfMemory;
        if (isVoidFallbackTag(tag)) {
            return;
        }

        const next_pre = in_pre || strEq(tag, "pre");
        let child = n.first_child;
        while (child != NO_NODE) {
            renderFallbackNode(alloc, tree, child, depth + 1, max_depth, base_url, next_pre, out)?;
            child = tree.nodes.items[child as usize].next_sibling;
        }

        if (strEq(tag, "table") || strEq(tag, "thead") || strEq(tag, "tbody") || strEq(tag, "tfoot") || strEq(tag, "tr")) {
            beginHtmlLine(out)?;
        }
        out.appendSlice("</") catch return error.OutOfMemory;
        out.appendSlice(tag) catch return error.OutOfMemory;
        out.appendByte('>') catch return error.OutOfMemory;
        return;
    }

    // Disallowed/wrapper elements (e.g. <span>, <font>, <center>, <figure>): unwrap children transparently
    let child = n.first_child;
    while (child != NO_NODE) {
        renderFallbackNode(alloc, tree, child, depth + 1, max_depth, base_url, in_pre, out)?;
        child = tree.nodes.items[child as usize].next_sibling;
    }
}

/// Renders a complex `<table>` as a clean, minimal, sanitized HTML fragment.
pub fn renderTableHtmlFallback(
    alloc: std.mem.Allocator,
    tree: DomTree,
    table_id: u32,
    depth: usize,
    max_depth: usize,
    base_url: string?,
    out: *OwnedBytes,
): void ! std.mem.Allocator.Error {
    renderFallbackNode(alloc, tree, table_id, depth, max_depth, base_url, false, out)?;
}
