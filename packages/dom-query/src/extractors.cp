// CSS/XPath path generation and high-level structured HTML extractors (links, images, meta, tables).
// Complements dom-query's querying and scraping workflows.
const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";

import { trimHtmlWhitespace } from "./entities.cp";
import { NodeId } from "./node_data.cp";
import { Tree } from "./tree.cp";
import {
    parentElementOf,
    collectDescendants,
    elementIndexOfTypeFromStart,
    nextElementSibling,
    prevElementSibling,
} from "./traversal.cp";
import { extractText } from "./text_formatting.cp";

/// Build a canonical CSS selector path for `node_id` (e.g. `"html > body > div#main > ul > li:nth-of-type(2)"`).
pub fn nodeCssPath(alloc: std.mem.Allocator, tree: *const Tree, node_id: NodeId): ![]u8 {
    let parts = ManagedVec<[]u8>.init(alloc);
    defer {
        for (p of parts.items) unsafe { alloc.free(p); }
        parts.deinit();
    }

    let cur: NodeId? = node_id;
    while (cid := cur) {
        const n = tree.get(cid) orelse break;
        if (!n.isElement()) break;
        const tag = n.tagName() orelse break;

        if (id_val := n.getAttr("id")) {
            if (id_val.len > 0) {
                try parts.push(try std.fmt.allocPrint(alloc, "{s}#{s}", .{ tag, id_val }));
                break;
            }
        }

        // Add :nth-of-type(k) only when there are sibling elements of the same tag
        let has_same_tag_sib = false;
        let p_sib = prevElementSibling(tree, cid);
        while (ps := p_sib) {
            if (tree.get(ps).?.hasTagName(tag)) { has_same_tag_sib = true; break; }
            p_sib = prevElementSibling(tree, ps);
        }
        if (!has_same_tag_sib) {
            let n_sib = nextElementSibling(tree, cid);
            while (ns := n_sib) {
                if (tree.get(ns).?.hasTagName(tag)) { has_same_tag_sib = true; break; }
                n_sib = nextElementSibling(tree, ns);
            }
        }

        if (has_same_tag_sib) {
            const idx = elementIndexOfTypeFromStart(tree, cid);
            try parts.push(try std.fmt.allocPrint(alloc, "{s}:nth-of-type({d})", .{ tag, idx }));
        } else {
            try parts.push(try unsafe { alloc.dupe(u8, tag) });
        }

        cur = parentElementOf(tree, cid);
    }

    let out = OwnedBytes.init(alloc);
    let i: usize = parts.items.len;
    while (i > 0) {
        i -= 1;
        if (out.items.len > 0) try out.appendSlice(" > ");
        try out.appendSlice(parts.items[i]);
    }
    return try out.toOwnedSlice();
}

/// Build an XPath expression for `node_id` (e.g. `"/html[1]/body[1]/div[1]/p[2]"`).
pub fn nodeXPath(alloc: std.mem.Allocator, tree: *const Tree, node_id: NodeId): ![]u8 {
    let parts = ManagedVec<[]u8>.init(alloc);
    defer {
        for (p of parts.items) unsafe { alloc.free(p); }
        parts.deinit();
    }

    let cur: NodeId? = node_id;
    while (cid := cur) {
        const n = tree.get(cid) orelse break;
        if (!n.isElement()) break;
        const tag = n.tagName() orelse break;
        const idx = elementIndexOfTypeFromStart(tree, cid);
        try parts.push(try std.fmt.allocPrint(alloc, "/{s}[{d}]", .{ tag, idx }));
        cur = parentElementOf(tree, cid);
    }

    let out = OwnedBytes.init(alloc);
    let i: usize = parts.items.len;
    while (i > 0) {
        i -= 1;
        try out.appendSlice(parts.items[i]);
    }
    return try out.toOwnedSlice();
}

/// Extracted hyperlink entry from `<a href="...">`.
pub struct ExtractedLink {
    href: []u8,
    text: []u8,
    title: ([]u8)?,
    rel: ([]u8)?,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.href.len > 0) unsafe { alloc.free(_.href); }
        if (_.text.len > 0) unsafe { alloc.free(_.text); }
        if (t := _.title) unsafe { alloc.free(t); }
        if (r := _.rel) unsafe { alloc.free(r); }
        _.href = "";
        _.text = "";
        _.title = null;
        _.rel = null;
    }
}

/// Extract all `<a href="...">` links under `root_id`.
pub fn extractLinks(alloc: std.mem.Allocator, tree: *const Tree, root_id: NodeId): !std.ArrayListUnmanaged(ExtractedLink) {
    let out: std.ArrayListUnmanaged(ExtractedLink) = .empty;
    errdefer {
        for (*l of out.items) l.deinit(alloc);
        out.deinit(alloc);
    }

    let desc = try collectDescendants(alloc, tree, root_id, true);
    defer desc.deinit(alloc);
    for (nid of desc.items) {
        const n = tree.get(nid) orelse continue;
        if (!n.hasTagName("a")) continue;
        const href = n.getAttr("href") orelse continue;
        const raw_txt = try extractText(alloc, tree, nid);
        defer { unsafe { alloc.free(raw_txt); } }
        const clean_txt = trimHtmlWhitespace(raw_txt);

        let link = ExtractedLink {
            href: try unsafe { alloc.dupe(u8, trimHtmlWhitespace(href)) },
            text: try unsafe { alloc.dupe(u8, clean_txt) },
            title: null,
            rel: null,
        };
        errdefer link.deinit(alloc);
        if (t := n.getAttr("title")) link.title = try unsafe { alloc.dupe(u8, trimHtmlWhitespace(t)) };
        if (r := n.getAttr("rel")) link.rel = try unsafe { alloc.dupe(u8, trimHtmlWhitespace(r)) };
        try out.append(alloc, link);
    }
    return out;
}

/// Extracted image entry from `<img src="...">`.
pub struct ExtractedImage {
    src: []u8,
    alt: []u8,
    title: ([]u8)?,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.src.len > 0) unsafe { alloc.free(_.src); }
        if (_.alt.len > 0) unsafe { alloc.free(_.alt); }
        if (t := _.title) unsafe { alloc.free(t); }
        _.src = "";
        _.alt = "";
        _.title = null;
    }
}

/// Extract all `<img src="...">` elements under `root_id`.
pub fn extractImages(alloc: std.mem.Allocator, tree: *const Tree, root_id: NodeId): !std.ArrayListUnmanaged(ExtractedImage) {
    let out: std.ArrayListUnmanaged(ExtractedImage) = .empty;
    errdefer {
        for (*img of out.items) img.deinit(alloc);
        out.deinit(alloc);
    }

    let desc = try collectDescendants(alloc, tree, root_id, true);
    defer desc.deinit(alloc);
    for (nid of desc.items) {
        const n = tree.get(nid) orelse continue;
        if (!n.hasTagName("img")) continue;
        const src = n.getAttr("src") orelse continue;
        let img = ExtractedImage {
            src: try unsafe { alloc.dupe(u8, trimHtmlWhitespace(src)) },
            alt: try unsafe { alloc.dupe(u8, trimHtmlWhitespace(n.getAttr("alt") orelse "")) },
            title: null,
        };
        errdefer img.deinit(alloc);
        if (t := n.getAttr("title")) img.title = try unsafe { alloc.dupe(u8, trimHtmlWhitespace(t)) };
        try out.append(alloc, img);
    }
    return out;
}

/// Extracted `<meta>` tag key-value entry (`name` or `property` -> `content`).
pub struct ExtractedMeta {
    key: []u8,
    content: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.key.len > 0) unsafe { alloc.free(_.key); }
        if (_.content.len > 0) unsafe { alloc.free(_.content); }
        _.key = "";
        _.content = "";
    }
}

/// Extract `<meta name/property="..." content="...">` entries under `root_id`.
pub fn extractMetaTags(alloc: std.mem.Allocator, tree: *const Tree, root_id: NodeId): !std.ArrayListUnmanaged(ExtractedMeta) {
    let out: std.ArrayListUnmanaged(ExtractedMeta) = .empty;
    errdefer {
        for (*m of out.items) m.deinit(alloc);
        out.deinit(alloc);
    }

    let desc = try collectDescendants(alloc, tree, root_id, true);
    defer desc.deinit(alloc);
    for (nid of desc.items) {
        const n = tree.get(nid) orelse continue;
        if (!n.hasTagName("meta")) continue;
        const k = n.getAttr("name") orelse (n.getAttr("property") orelse continue);
        const content = n.getAttr("content") orelse "";
        const owned_k = try unsafe { alloc.dupe(u8, trimHtmlWhitespace(k)) };
        errdefer { unsafe { alloc.free(owned_k); } }
        const owned_c = try unsafe { alloc.dupe(u8, trimHtmlWhitespace(content)) };
        try out.append(alloc, ExtractedMeta { key: owned_k, content: owned_c });
    }
    return out;
}

/// Extracted HTML table row of trimmed cell strings.
pub struct ExtractedTableRow {
    is_header: bool,
    cells: std.ArrayListUnmanaged([]u8),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (c of _.cells.items) unsafe { alloc.free(c); }
        _.cells.deinit(alloc);
    }
}

/// Extract structured rows and cells from an HTML `<table>` node.
pub fn extractTableData(alloc: std.mem.Allocator, tree: *const Tree, table_id: NodeId): !std.ArrayListUnmanaged(ExtractedTableRow) {
    let rows: std.ArrayListUnmanaged(ExtractedTableRow) = .empty;
    errdefer {
        for (*r of rows.items) r.deinit(alloc);
        rows.deinit(alloc);
    }

    let desc = try collectDescendants(alloc, tree, table_id, true);
    defer desc.deinit(alloc);
    for (nid of desc.items) {
        const n = tree.get(nid) orelse continue;
        if (!n.hasTagName("tr")) continue;

        let row = ExtractedTableRow { is_header: false, cells: .empty };
        errdefer row.deinit(alloc);

        let cur = n.first_child;
        let th_count: usize = 0;
        let td_count: usize = 0;
        while (cid := cur) {
            const cn = tree.get(cid) orelse break;
            if (cn.hasTagName("th") || cn.hasTagName("td")) {
                if (cn.hasTagName("th")) th_count += 1 else td_count += 1;
                const raw = try extractText(alloc, tree, cid);
                defer { unsafe { alloc.free(raw); } }
                try row.cells.append(alloc, try unsafe { alloc.dupe(u8, trimHtmlWhitespace(raw)) });
            }
            cur = cn.next_sibling;
        }
        row.is_header = th_count > 0 && td_count == 0;
        if (row.cells.items.len > 0) {
            try rows.append(alloc, row);
        } else {
            row.deinit(alloc);
        }
    }
    return rows;
}

/// Document heading outline entry (`h1`..`h6` with level, text, and optional `id`).
pub struct HeadingOutlineItem {
    level: u8,
    text: []u8,
    id_attr: ([]u8)?,
    node_id: NodeId,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.text.len > 0) unsafe { alloc.free(_.text); }
        if (id := _.id_attr) unsafe { alloc.free(id); }
        _.text = "";
        _.id_attr = null;
    }
}

/// Extract a hierarchical heading outline (`h1`..`h6`) in document order.
pub fn extractHeadingsOutline(alloc: std.mem.Allocator, tree: *const Tree, root_id: NodeId): !std.ArrayListUnmanaged(HeadingOutlineItem) {
    let out: std.ArrayListUnmanaged(HeadingOutlineItem) = .empty;
    errdefer {
        for (*h of out.items) h.deinit(alloc);
        out.deinit(alloc);
    }

    let desc = try collectDescendants(alloc, tree, root_id, true);
    defer desc.deinit(alloc);
    for (nid of desc.items) {
        const n = tree.get(nid) orelse continue;
        const tag = n.tagName() orelse continue;
        if (tag.len == 2 && (tag[0] == 'h' || tag[0] == 'H') && tag[1] >= '1' && tag[1] <= '6') {
            const lvl: u8 = tag[1] - '0';
            const raw = try extractText(alloc, tree, nid);
            defer { unsafe { alloc.free(raw); } }
            let item = HeadingOutlineItem {
                level: lvl,
                text: try unsafe { alloc.dupe(u8, trimHtmlWhitespace(raw)) },
                id_attr: null,
                node_id: nid,
            };
            errdefer item.deinit(alloc);
            if (id_val := n.getAttr("id")) {
                if (id_val.len > 0) item.id_attr = try unsafe { alloc.dupe(u8, id_val) };
            }
            try out.append(alloc, item);
        }
    }
    return out;
}

/// Extracted HTML form field (`<input>`, `<select>`, `<textarea>`).
pub struct ExtractedFormField {
    tag: []u8,
    name: []u8,
    field_type: []u8,
    value: []u8,
    required: bool,
    disabled: bool,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.tag.len > 0) unsafe { alloc.free(_.tag); }
        if (_.name.len > 0) unsafe { alloc.free(_.name); }
        if (_.field_type.len > 0) unsafe { alloc.free(_.field_type); }
        if (_.value.len > 0) unsafe { alloc.free(_.value); }
        _.tag = "";
        _.name = "";
        _.field_type = "";
        _.value = "";
    }
}

/// Extracted HTML `<form>` metadata and fields.
pub struct ExtractedForm {
    action: []u8,
    method: []u8,
    fields: std.ArrayListUnmanaged(ExtractedFormField),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.action.len > 0) unsafe { alloc.free(_.action); }
        if (_.method.len > 0) unsafe { alloc.free(_.method); }
        for (*f of _.fields.items) f.deinit(alloc);
        _.fields.deinit(alloc);
        _.action = "";
        _.method = "";
    }
}

/// Extract all `<form>` elements and their control fields under `root_id`.
pub fn extractForms(alloc: std.mem.Allocator, tree: *const Tree, root_id: NodeId): !std.ArrayListUnmanaged(ExtractedForm) {
    let forms: std.ArrayListUnmanaged(ExtractedForm) = .empty;
    errdefer {
        for (*f of forms.items) f.deinit(alloc);
        forms.deinit(alloc);
    }

    let desc = try collectDescendants(alloc, tree, root_id, true);
    defer desc.deinit(alloc);
    for (nid of desc.items) {
        const n = tree.get(nid) orelse continue;
        if (!n.hasTagName("form")) continue;

        let form = ExtractedForm {
            action: try unsafe { alloc.dupe(u8, trimHtmlWhitespace(n.getAttr("action") orelse "")) },
            method: try unsafe { alloc.dupe(u8, trimHtmlWhitespace(n.getAttr("method") orelse "GET")) },
            fields: .empty,
        };
        errdefer form.deinit(alloc);

        let fdesc = try collectDescendants(alloc, tree, nid, true);
        defer fdesc.deinit(alloc);
        for (fid of fdesc.items) {
            const fn_node = tree.get(fid) orelse continue;
            const ftag = fn_node.tagName() orelse continue;
            if (!(std.mem.eql(u8, ftag, "input") || std.mem.eql(u8, ftag, "textarea") || std.mem.eql(u8, ftag, "select"))) {
                continue;
            }
            const val_str: []u8 = if (std.mem.eql(u8, ftag, "textarea"))
                try extractText(alloc, tree, fid)
            else
                try unsafe { alloc.dupe(u8, fn_node.getAttr("value") orelse "") };
            errdefer { unsafe { alloc.free(val_str); } }

            let field = ExtractedFormField {
                tag: try unsafe { alloc.dupe(u8, ftag) },
                name: try unsafe { alloc.dupe(u8, fn_node.getAttr("name") orelse "") },
                field_type: try unsafe { alloc.dupe(u8, fn_node.getAttr("type") orelse ftag) },
                value: val_str,
                required: fn_node.hasAttr("required"),
                disabled: fn_node.hasAttr("disabled"),
            };
            errdefer field.deinit(alloc);
            try form.fields.append(alloc, field);
        }
        try forms.append(alloc, form);
    }
    return forms;
}

/// Extract non-empty text blocks from paragraph/heading/blockquote/list-item elements.
pub fn extractTextBlocks(alloc: std.mem.Allocator, tree: *const Tree, root_id: NodeId): !std.ArrayListUnmanaged([]u8) {
    let blocks: std.ArrayListUnmanaged([]u8) = .empty;
    errdefer {
        for (b of blocks.items) unsafe { alloc.free(b); }
        blocks.deinit(alloc);
    }

    let desc = try collectDescendants(alloc, tree, root_id, true);
    defer desc.deinit(alloc);
    for (nid of desc.items) {
        const n = tree.get(nid) orelse continue;
        const tag = n.tagName() orelse continue;
        if (std.mem.eql(u8, tag, "p") || std.mem.eql(u8, tag, "li") ||
            std.mem.eql(u8, tag, "blockquote") || std.mem.eql(u8, tag, "figcaption") ||
            (tag.len == 2 && tag[0] == 'h' && tag[1] >= '1' && tag[1] <= '6'))
        {
            const raw = try extractText(alloc, tree, nid);
            defer { unsafe { alloc.free(raw); } }
            const trimmed = trimHtmlWhitespace(raw);
            if (trimmed.len > 0) {
                try blocks.append(alloc, try unsafe { alloc.dupe(u8, trimmed) });
            }
        }
    }
    return blocks;
}
