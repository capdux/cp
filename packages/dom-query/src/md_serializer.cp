// HTML-to-Markdown serializer for blocks, inline formatting, lists, code, links, images, and GFM tables.
// Mirrors crates.io/dom_query serializing/md/{serializer,block,inline,elements/*}.rs.
const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import { isHtmlWhitespace, trimHtmlWhitespace } from "./entities.cp";
import { NodeId, NodeKind } from "./node_data.cp";
import { Tree } from "./tree.cp";
import { extractText } from "./text_formatting.cp";
import {
    MdConfig,
    HeadingStyle,
    CodeBlockStyle,
    computeBacktickFenceLen,
    collapseInlineWhitespace,
    escapeMdText,
    formatMdUrl,
    prefixLines,
    normalizeMdOutput,
    extractCodeLanguage,
    headingLevel,
} from "./md_config.cp";

/// Convert the subtree rooted at `root_id` into Markdown using `MdConfig`.
pub fn serializeToMarkdown(alloc: std.mem.Allocator, tree: *const Tree, root_id: NodeId, cfg: MdConfig): ![]u8 {
    let ser = MdSerializer { alloc: alloc, tree: tree, cfg: cfg, list_depth: 0 };
    let buf = OwnedBytes.init(alloc);
    try ser.renderNode(root_id, &buf);
    return try normalizeMdOutput(alloc, buf.items);
}

struct MdSerializer {
    alloc: std.mem.Allocator,
    tree: *const Tree,
    cfg: MdConfig,
    list_depth: usize,

    fn ensureBlankLine(*_, out: *OwnedBytes): !void {
        if (out.items.len == 0) return;
        let nl: usize = 0;
        let i = out.items.len;
        while (i > 0 && out.items[i - 1] == '\n') {
            nl += 1;
            i -= 1;
        }
        while (nl < 2) {
            try out.appendByte('\n');
            nl += 1;
        }
    }

    fn renderChildren(*_, parent_id: NodeId, out: *OwnedBytes): !void {
        const node = _.tree.get(parent_id) orelse return;
        let cur = node.first_child;
        while (cid := cur) {
            try _.renderNode(cid, out);
            const cn = _.tree.get(cid) orelse break;
            cur = cn.next_sibling;
        }
    }

    fn renderChildrenToString(*_, parent_id: NodeId): ![]u8 {
        let tmp = OwnedBytes.init(_.alloc);
        try _.renderChildren(parent_id, &tmp);
        return try tmp.toOwnedSlice();
    }

    fn renderNode(*_, id: NodeId, out: *OwnedBytes): !void {
        const node = _.tree.get(id) orelse return;
        switch (node.data.kind) {
            NodeKind.Document, NodeKind.Fragment => {
                try _.renderChildren(id, out);
            },
            NodeKind.Doctype, NodeKind.Comment, NodeKind.ProcessingInstruction => {},
            NodeKind.Text => {
                const collapsed = try collapseInlineWhitespace(_.alloc, node.data.text);
                defer { unsafe { _.alloc.free(collapsed); } }
                if (collapsed.len == 0) return;
                if (std.mem.eql(u8, collapsed, " ") && (out.items.len == 0 || out.items[out.items.len - 1] == '\n' || out.items[out.items.len - 1] == ' ')) {
                    return;
                }
                const escaped = try escapeMdText(_.alloc, collapsed, _.cfg.escape_misc);
                defer { unsafe { _.alloc.free(escaped); } }
                try out.appendSlice(escaped);
            },
            NodeKind.Element => {
                const tag = node.tagName() orelse return;
                if (_.cfg.shouldSkipTag(tag)) return;

                if (lvl := headingLevel(tag)) {
                    try _.renderHeading(id, lvl, out);
                    return;
                }
                if (std.mem.eql(u8, tag, "p")) {
                    try _.renderParagraph(id, out);
                    return;
                }
                if (std.mem.eql(u8, tag, "br")) {
                    try out.appendSlice("  \n");
                    return;
                }
                if (std.mem.eql(u8, tag, "hr")) {
                    try _.ensureBlankLine(out);
                    try out.appendSlice(_.cfg.hr_str);
                    try out.appendSlice("\n\n");
                    return;
                }
                if (std.mem.eql(u8, tag, "blockquote")) {
                    try _.renderBlockquote(id, out);
                    return;
                }
                if (std.mem.eql(u8, tag, "pre")) {
                    try _.renderPreBlock(id, out);
                    return;
                }
                if (std.mem.eql(u8, tag, "code")) {
                    try _.renderInlineCode(id, out);
                    return;
                }
                if (std.mem.eql(u8, tag, "strong") || std.mem.eql(u8, tag, "b")) {
                    try _.renderWrappedInline(id, _.cfg.strong_delimiter, out);
                    return;
                }
                if (std.mem.eql(u8, tag, "em") || std.mem.eql(u8, tag, "i")) {
                    try _.renderWrappedInline(id, _.cfg.em_delimiter, out);
                    return;
                }
                if (std.mem.eql(u8, tag, "del") || std.mem.eql(u8, tag, "s") || std.mem.eql(u8, tag, "strike")) {
                    try _.renderWrappedInline(id, "~~", out);
                    return;
                }
                if (std.mem.eql(u8, tag, "a")) {
                    try _.renderLink(id, out);
                    return;
                }
                if (std.mem.eql(u8, tag, "img")) {
                    try _.renderImage(id, out);
                    return;
                }
                if (std.mem.eql(u8, tag, "ul")) {
                    try _.renderList(id, false, out);
                    return;
                }
                if (std.mem.eql(u8, tag, "ol")) {
                    try _.renderList(id, true, out);
                    return;
                }
                if (std.mem.eql(u8, tag, "table")) {
                    if (_.cfg.include_tables) {
                        try _.renderTable(id, out);
                    }
                    return;
                }
                if (std.mem.eql(u8, tag, "div") || std.mem.eql(u8, tag, "section") ||
                    std.mem.eql(u8, tag, "article") || std.mem.eql(u8, tag, "main") ||
                    std.mem.eql(u8, tag, "header") || std.mem.eql(u8, tag, "footer") ||
                    std.mem.eql(u8, tag, "aside") || std.mem.eql(u8, tag, "nav"))
                {
                    try _.ensureBlankLine(out);
                    try _.renderChildren(id, out);
                    try _.ensureBlankLine(out);
                    return;
                }
                // Default inline/container passthrough
                try _.renderChildren(id, out);
            },
        }
    }

    fn renderHeading(*_, id: NodeId, level: u8, out: *OwnedBytes): !void {
        const inner = try _.renderChildrenToString(id);
        defer { unsafe { _.alloc.free(inner); } }
        const text = trimHtmlWhitespace(inner);
        if (text.len == 0) return;

        try _.ensureBlankLine(out);
        if (_.cfg.heading_style == HeadingStyle.Setext && (level == 1 || level == 2)) {
            try out.appendSlice(text);
            try out.appendByte('\n');
            const ch: u8 = if (level == 1) '=' else '-';
            const rep = if (text.len < 3) 3 else text.len;
            let i: usize = 0;
            while (i < rep) {
                try out.appendByte(ch);
                i += 1;
            }
            try out.appendSlice("\n\n");
            return;
        }
        let i: u8 = 0;
        while (i < level) {
            try out.appendByte('#');
            i += 1;
        }
        try out.appendByte(' ');
        try out.appendSlice(text);
        try out.appendSlice("\n\n");
    }

    fn renderParagraph(*_, id: NodeId, out: *OwnedBytes): !void {
        const inner = try _.renderChildrenToString(id);
        defer { unsafe { _.alloc.free(inner); } }
        const text = trimHtmlWhitespace(inner);
        if (text.len == 0) return;
        try _.ensureBlankLine(out);
        try out.appendSlice(text);
        try out.appendSlice("\n\n");
    }

    fn renderBlockquote(*_, id: NodeId, out: *OwnedBytes): !void {
        const inner = try _.renderChildrenToString(id);
        defer { unsafe { _.alloc.free(inner); } }
        const norm = try normalizeMdOutput(_.alloc, inner);
        defer { unsafe { _.alloc.free(norm); } }
        if (norm.len == 0) return;

        const quoted = try prefixLines(_.alloc, norm, "> ");
        defer { unsafe { _.alloc.free(quoted); } }
        try _.ensureBlankLine(out);
        try out.appendSlice(quoted);
        try out.appendSlice("\n\n");
    }

    fn renderPreBlock(*_, id: NodeId, out: *OwnedBytes): !void {
        const node = _.tree.get(id) orelse return;
        // Detect nested <code> element for language class
        let lang: ([]const u8)? = extractCodeLanguage(node.getAttr("class"));
        let code_id = id;
        let cur = node.first_child;
        while (cid := cur) {
            const cn = _.tree.get(cid) orelse break;
            if (cn.hasTagName("code")) {
                code_id = cid;
                if (lang == null) lang = extractCodeLanguage(cn.getAttr("class"));
                break;
            }
            cur = cn.next_sibling;
        }

        const raw_code = try extractText(_.alloc, _.tree, code_id);
        defer { unsafe { _.alloc.free(raw_code); } }
        try _.ensureBlankLine(out);

        if (_.cfg.code_block_style == CodeBlockStyle.Indented && lang == null) {
            const indented = try prefixLines(_.alloc, raw_code, "    ");
            defer { unsafe { _.alloc.free(indented); } }
            try out.appendSlice(indented);
            try out.appendSlice("\n\n");
            return;
        }

        const fence_len = computeBacktickFenceLen(raw_code, 3);
        let i: usize = 0;
        while (i < fence_len) { try out.appendByte('`'); i += 1; }
        if (l := lang) try out.appendSlice(l);
        try out.appendByte('\n');
        try out.appendSlice(raw_code);
        if (raw_code.len > 0 && raw_code[raw_code.len - 1] != '\n') try out.appendByte('\n');
        i = 0;
        while (i < fence_len) { try out.appendByte('`'); i += 1; }
        try out.appendSlice("\n\n");
    }

    fn renderInlineCode(*_, id: NodeId, out: *OwnedBytes): !void {
        const raw = try extractText(_.alloc, _.tree, id);
        defer { unsafe { _.alloc.free(raw); } }
        if (raw.len == 0) return;
        const fence_len = computeBacktickFenceLen(raw, 1);
        const pad = raw[0] == '`' || raw[raw.len - 1] == '`';
        let i: usize = 0;
        while (i < fence_len) { try out.appendByte('`'); i += 1; }
        if (pad) try out.appendByte(' ');
        try out.appendSlice(raw);
        if (pad) try out.appendByte(' ');
        i = 0;
        while (i < fence_len) { try out.appendByte('`'); i += 1; }
    }

    fn renderWrappedInline(*_, id: NodeId, delim: []const u8, out: *OwnedBytes): !void {
        const inner = try _.renderChildrenToString(id);
        defer { unsafe { _.alloc.free(inner); } }
        const trimmed = trimHtmlWhitespace(inner);
        if (trimmed.len == 0) return;
        const lead_sp = inner.len > 0 && isHtmlWhitespace(inner[0]);
        const trail_sp = inner.len > 0 && isHtmlWhitespace(inner[inner.len - 1]);
        if (lead_sp && out.items.len > 0 && out.items[out.items.len - 1] != ' ' && out.items[out.items.len - 1] != '\n') {
            try out.appendByte(' ');
        }
        try out.appendSlice(delim);
        try out.appendSlice(trimmed);
        try out.appendSlice(delim);
        if (trail_sp) try out.appendByte(' ');
    }

    fn renderLink(*_, id: NodeId, out: *OwnedBytes): !void {
        const node = _.tree.get(id) orelse return;
        const inner = try _.renderChildrenToString(id);
        defer { unsafe { _.alloc.free(inner); } }
        const text = trimHtmlWhitespace(inner);
        const href = node.getAttr("href") orelse {
            try out.appendSlice(text);
            return;
        };
        const url = try formatMdUrl(_.alloc, href);
        defer { unsafe { _.alloc.free(url); } }
        try out.appendByte('[');
        try out.appendSlice(if (text.len > 0) text else url);
        try out.appendSlice("](");
        try out.appendSlice(url);
        if (title := node.getAttr("title")) {
            const t = trimHtmlWhitespace(title);
            if (t.len > 0) {
                try out.appendSlice(" \"");
                try out.appendSlice(t);
                try out.appendByte('"');
            }
        }
        try out.appendByte(')');
    }

    fn renderImage(*_, id: NodeId, out: *OwnedBytes): !void {
        const node = _.tree.get(id) orelse return;
        const src = node.getAttr("src") orelse return;
        const alt = trimHtmlWhitespace(node.getAttr("alt") orelse "");
        const url = try formatMdUrl(_.alloc, src);
        defer { unsafe { _.alloc.free(url); } }
        try out.appendSlice("![");
        try out.appendSlice(alt);
        try out.appendSlice("](");
        try out.appendSlice(url);
        if (title := node.getAttr("title")) {
            const t = trimHtmlWhitespace(title);
            if (t.len > 0) {
                try out.appendSlice(" \"");
                try out.appendSlice(t);
                try out.appendByte('"');
            }
        }
        try out.appendByte(')');
    }

    fn renderList(*_, id: NodeId, ordered: bool, out: *OwnedBytes): !void {
        const node = _.tree.get(id) orelse return;
        if (_.list_depth == 0) {
            try _.ensureBlankLine(out);
        } else if (out.items.len > 0 && out.items[out.items.len - 1] != '\n') {
            try out.appendByte('\n');
        }

        let index: usize = 1;
        if (ordered) {
            if (start_s := node.getAttr("start")) {
                index = std.fmt.parseInt(usize, trimHtmlWhitespace(start_s), 10) catch 1;
            }
        }

        _.list_depth += 1;
        defer _.list_depth -= 1;

        let cur = node.first_child;
        while (cid := cur) {
            const cn = _.tree.get(cid) orelse break;
            if (cn.hasTagName("li")) {
                let d: usize = 1;
                while (d < _.list_depth) {
                    try out.appendSlice("  ");
                    d += 1;
                }
                if (ordered) {
                    const num = try std.fmt.allocPrint(_.alloc, "{d}. ", .{index});
                    defer { unsafe { _.alloc.free(num); } }
                    try out.appendSlice(num);
                    index += 1;
                } else {
                    try out.appendByte(_.cfg.bullet_marker.char());
                    try out.appendByte(' ');
                }
                const item_raw = try _.renderChildrenToString(cid);
                defer { unsafe { _.alloc.free(item_raw); } }
                const item_norm = try normalizeMdOutput(_.alloc, item_raw);
                defer { unsafe { _.alloc.free(item_norm); } }
                try out.appendSlice(item_norm);
                try out.appendByte('\n');
            }
            cur = cn.next_sibling;
        }
        if (_.list_depth == 1) try out.appendByte('\n');
    }

    fn renderTable(*_, id: NodeId, out: *OwnedBytes): !void {
        let rows = ManagedVec<NodeId>.init(_.alloc);
        try _.collectTableRows(id, &rows);
        if (rows.items.len == 0) return;

        try _.ensureBlankLine(out);
        let row_idx: usize = 0;
        let col_count: usize = 0;
        while (row_idx < rows.items.len) {
            const tr = _.tree.get(rows.items[row_idx]) orelse { row_idx += 1; continue; };
            let cells = ManagedVec<[]u8>.init(_.alloc);
            defer {
                for (c of cells.items) unsafe { _.alloc.free(c); }
            }
            let cur = tr.first_child;
            while (cid := cur) {
                const cn = _.tree.get(cid) orelse break;
                if (cn.hasTagName("th") || cn.hasTagName("td")) {
                    const cell_raw = try _.renderChildrenToString(cid);
                    defer { unsafe { _.alloc.free(cell_raw); } }
                    const cell_clean = try collapseInlineWhitespace(_.alloc, trimHtmlWhitespace(cell_raw));
                    try cells.push(cell_clean);
                }
                cur = cn.next_sibling;
            }
            if (cells.items.len > col_count) col_count = cells.items.len;
            if (cells.items.len > 0) {
                try out.appendByte('|');
                for (cell of cells.items) {
                    try out.appendByte(' ');
                    try out.appendSlice(cell);
                    try out.appendSlice(" |");
                }
                try out.appendByte('\n');

                if (row_idx == 0) {
                    try out.appendByte('|');
                    let ci: usize = 0;
                    while (ci < col_count) {
                        try out.appendSlice(" --- |");
                        ci += 1;
                    }
                    try out.appendByte('\n');
                }
            }
            row_idx += 1;
        }
        try out.appendByte('\n');
    }

    fn collectTableRows(*_, id: NodeId, rows: *ManagedVec<NodeId>): !void {
        const node = _.tree.get(id) orelse return;
        let cur = node.first_child;
        while (cid := cur) {
            const cn = _.tree.get(cid) orelse break;
            if (cn.hasTagName("tr")) {
                try rows.push(cid);
            } else if (cn.hasTagName("thead") || cn.hasTagName("tbody") || cn.hasTagName("tfoot")) {
                try _.collectTableRows(cid, rows);
            }
            cur = cn.next_sibling;
        }
    }
}
