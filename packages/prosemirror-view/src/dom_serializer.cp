const std = @import("std");
import { OwnedBytes } from "cap:col";

import { DomTree, DomNode, DOM_NONE } from "./dom";
import { escapeHtmlAlloc } from "./clipboard";

/// Serializes a DOM subtree rooted at `nodeId` into an HTML string.
pub fn serializeDomToHtml(dom: *const DomTree, nodeId: u32, alloc: std.mem.Allocator): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    try serializeNodeRec(dom, nodeId, alloc, &out);
    return try out.toOwnedSlice(alloc);
}

fn serializeNodeRec(dom: *const DomTree, nodeId: u32, alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): !void {
    const nodeOpt = dom.getNode(nodeId);
    if (nodeOpt == null) return;
    const node = nodeOpt.?;

    if (node.kind == .text) {
        const escaped = try escapeHtmlAlloc(alloc, node.textContent);
        defer { unsafe { alloc.free(escaped); } }
        try out.appendSlice(alloc, escaped);
        return;
    }

    if (node.kind == .comment) {
        try out.appendSlice(alloc, "<!--");
        try out.appendSlice(alloc, node.textContent);
        try out.appendSlice(alloc, "-->");
        return;
    }

    try out.append(alloc, '<');
    try out.appendSlice(alloc, node.tagName);

    if (node.classList.items.len > 0) {
        try out.appendSlice(alloc, " class=\"");
        let ci: usize = 0;
        while (ci < node.classList.items.len) : (ci += 1) {
            if (ci > 0) try out.append(alloc, ' ');
            try out.appendSlice(alloc, node.classList.items[ci]);
        }
        try out.append(alloc, '"');
    }

    if (node.contentEditable) {
        try out.appendSlice(alloc, " contenteditable=\"true\"");
    }

    for (a of node.attrs.items) {
        try out.append(alloc, ' ');
        try out.appendSlice(alloc, a.name);
        try out.appendSlice(alloc, "=\"");
        const escVal = try escapeHtmlAlloc(alloc, a.value);
        defer { unsafe { alloc.free(escVal); } }
        try out.appendSlice(alloc, escVal);
        try out.append(alloc, '"');
    }

    if (isVoidHtmlTag(node.tagName)) {
        try out.appendSlice(alloc, ">");
        return;
    }

    try out.append(alloc, '>');
    for (cid of node.children.items) {
        try serializeNodeRec(dom, cid, alloc, out);
    }
    try out.appendSlice(alloc, "</");
    try out.appendSlice(alloc, node.tagName);
    try out.append(alloc, '>');
}

pub fn isVoidHtmlTag(tag: []const u8): bool {
    return std.mem.eql(u8, tag, "br") ||
        std.mem.eql(u8, tag, "hr") ||
        std.mem.eql(u8, tag, "img") ||
        std.mem.eql(u8, tag, "input") ||
        std.mem.eql(u8, tag, "meta") ||
        std.mem.eql(u8, tag, "link") ||
        std.mem.eql(u8, tag, "wbr");
}

/// Strips Word / Google Docs / Apple-converted-space boilerplate from pasted HTML.
pub fn cleanClipboardHtml(alloc: std.mem.Allocator, rawHtml: []const u8): ![]u8 {
    let html = rawHtml;
    // Extract between <!--StartFragment--> and <!--EndFragment--> if present
    const startFrag = "<!--StartFragment-->";
    const endFrag = "<!--EndFragment-->";
    if (sIdx := std.mem.indexOf(u8, html, startFrag)) {
        const afterStart = sIdx + startFrag.len;
        if (eIdx := std.mem.indexOf(u8, html[afterStart..], endFrag)) {
            html = html[afterStart..(afterStart + eIdx)];
        }
    }

    let out = OwnedBytes.init(alloc);

    let i: usize = 0;
    while (i < html.len) {
        if (std.mem.startsWith(u8, html[i..], "<meta")) {
            if (closeRel := std.mem.indexOfScalar(u8, html[i..], '>')) {
                i += closeRel + 1;
                continue;
            }
        }
        if (std.mem.startsWith(u8, html[i..], "<!--")) {
            if (endC := std.mem.indexOf(u8, html[i..], "-->")) {
                i += endC + 3;
                continue;
            }
        }
        if (std.mem.startsWith(u8, html[i..], "<span class=\"Apple-converted-space\">")) {
            const prefixLen = "<span class=\"Apple-converted-space\">".len;
            if (closeSpan := std.mem.indexOf(u8, html[(i + prefixLen)..], "</span>")) {
                try out.appendByte(' ');
                i += prefixLen + closeSpan + "</span>".len;
                continue;
            }
        }
        try out.appendByte(html[i]);
        i += 1;
    }

    return try out.toOwnedSlice();
}

/// Wraps detached table cell / list item fragments in valid parent tags for HTML parsing.
pub fn wrapClipboardFragment(alloc: std.mem.Allocator, html: []const u8): ![]u8 {
    const trimmed = std.mem.trim(u8, html, " \t\n\r");
    if (std.mem.startsWith(u8, trimmed, "<td") || std.mem.startsWith(u8, trimmed, "<th")) {
        return std.fmt.allocPrint(alloc, "<table><tbody><tr>{s}</tr></tbody></table>", .{trimmed});
    }
    if (std.mem.startsWith(u8, trimmed, "<tr")) {
        return std.fmt.allocPrint(alloc, "<table><tbody>{s}</tbody></table>", .{trimmed});
    }
    if (std.mem.startsWith(u8, trimmed, "<tbody") || std.mem.startsWith(u8, trimmed, "<thead")) {
        return std.fmt.allocPrint(alloc, "<table>{s}</table>", .{trimmed});
    }
    if (std.mem.startsWith(u8, trimmed, "<li")) {
        return std.fmt.allocPrint(alloc, "<ul>{s}</ul>", .{trimmed});
    }
    return unsafe { alloc.dupe(u8, trimmed) };
}

/// Parses a simple HTML snippet into DOM nodes attached under `parentId`.
pub fn parseHtmlIntoDom(dom: *DomTree, parentId: u32, html: []const u8): !usize {
    let stack: [32]u32 = undefined;
    let depth: usize = 1;
    stack[0] = parentId;
    let created: usize = 0;

    let i: usize = 0;
    while (i < html.len) {
        if (html[i] == '<') {
            const closeRelOpt = std.mem.indexOfScalar(u8, html[i..], '>');
            if (closeRelOpt == null) break;
            const tagBody = std.mem.trim(u8, html[(i + 1)..(i + closeRelOpt.?)], " \t\n\r");
            i += closeRelOpt.? + 1;

            if (tagBody.len == 0) continue;
            if (tagBody[0] == '/') {
                if (depth > 1) depth -= 1;
                continue;
            }
            const selfClosing = tagBody[tagBody.len - 1] == '/';
            const cleanBody = if (selfClosing) std.mem.trimEnd(u8, tagBody[0..(tagBody.len - 1)], " \t") else tagBody;
            let tagEnd: usize = 0;
            while (tagEnd < cleanBody.len && cleanBody[tagEnd] != ' ' && cleanBody[tagEnd] != '\t') : (tagEnd += 1) {}
            const tagName = cleanBody[0..tagEnd];
            if (tagName.len == 0) continue;

            const elId = try dom.createElement(tagName);
            try dom.appendChild(stack[depth - 1], elId);
            created += 1;

            if (!selfClosing && !isVoidHtmlTag(tagName) && depth < 32) {
                stack[depth] = elId;
                depth += 1;
            }
        } else {
            const nextTag = std.mem.indexOfScalar(u8, html[i..], '<') ?? (html.len - i);
            if (nextTag > 0) {
                const txtId = try dom.createText(html[i..(i + nextTag)]);
                try dom.appendChild(stack[depth - 1], txtId);
                created += 1;
            }
            i += nextTag;
        }
    }
    return created;
}

pub fn countDomSubtreeNodes(dom: *const DomTree, rootId: u32): usize {
    const nodeOpt = dom.getNode(rootId);
    if (nodeOpt == null) return 0;
    let total: usize = 1;
    for (cid of nodeOpt.?.children.items) {
        total += countDomSubtreeNodes(dom, cid);
    }
    return total;
}

pub fn findFirstElementByTag(dom: *const DomTree, rootId: u32, tag: []const u8): u32 {
    const nodeOpt = dom.getNode(rootId);
    if (nodeOpt == null) return DOM_NONE;
    if (nodeOpt.?.kind == .element && std.mem.eql(u8, nodeOpt.?.tagName, tag)) {
        return rootId;
    }
    for (cid of nodeOpt.?.children.items) {
        const hit = findFirstElementByTag(dom, cid, tag);
        if (hit != DOM_NONE) return hit;
    }
    return DOM_NONE;
}
