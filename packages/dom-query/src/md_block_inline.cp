// Rich HTML-to-Markdown block & inline processor with smart escaping, task lists, definition lists,
// aligned GFM tables, reference-style links, and semantic elements (<figure>, <details>, <kbd>, <mark>).
// Mirrors crates.io/dom_query serializing/md/{block,inline,text_utils}.rs.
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
    formatMdUrl,
    prefixLines,
    normalizeMdOutput,
    extractCodeLanguage,
    headingLevel,
} from "./md_config.cp";
import {
    TableAlignment,
    MdTableRow,
    MdTableBuilder,
    MdLinkCollector,
    escapeTableCell,
} from "./md_elements.cp";

/// Options extending `MdConfig` for rich Markdown output (reference links, task lists, smart escaping).
pub struct RichMdOptions {
    base: MdConfig,
    reference_links: bool,
    smart_escape: bool,
    render_task_lists: bool,
    render_definition_lists: bool,

    pub static fn defaultOptions(): RichMdOptions {
        return RichMdOptions {
            base: MdConfig.defaultConfig(),
            reference_links: false,
            smart_escape: true,
            render_task_lists: true,
            render_definition_lists: true,
        };
    }
}

/// Context-sensitive Markdown escaping that only escapes characters where they could trigger syntax.
pub fn escapeMdSmart(alloc: std.mem.Allocator, text: []const u8, at_line_start: bool): ![]u8 {
    let out = OwnedBytes.init(alloc);

    let line_start = at_line_start;
    let i: usize = 0;
    while (i < text.len) {
        const c = text[i];
        if (c == '\n') {
            try out.appendByte('\n');
            line_start = true;
            i += 1;
            continue;
        }
        if (line_start && (c == '#' || c == '>' || c == '+' || c == '-')) {
            if (i + 1 < text.len && (text[i + 1] == ' ' || text[i + 1] == '\t' || text[i + 1] == c)) {
                try out.appendByte('\\');
            }
            try out.appendByte(c);
            line_start = false;
            i += 1;
            continue;
        }
        switch (c) {
            '\\', '`', '*', '[', ']' => {
                try out.appendByte('\\');
                try out.appendByte(c);
            },
            '_' => {
                // Only escape underscore at word boundaries (not inside snake_case)
                const prev_alnum = i > 0 && std.ascii.isAlphanumeric(text[i - 1]);
                const next_alnum = i + 1 < text.len && std.ascii.isAlphanumeric(text[i + 1]);
                if (!(prev_alnum && next_alnum)) try out.appendByte('\\');
                try out.appendByte('_');
            },
            else => try out.appendByte(c),
        }
        if (!isHtmlWhitespace(c)) line_start = false;
        i += 1;
    }
    return try out.toOwnedSlice();
}

/// Returns true if `url` is a clean http/https/mailto URL suitable for `<autolink>` syntax.
pub fn isAutolinkUrl(url: []const u8): bool {
    if (!(std.mem.startsWith(u8, url, "http://") ||
        std.mem.startsWith(u8, url, "https://") ||
        std.mem.startsWith(u8, url, "mailto:")))
    {
        return false;
    }
    for (c of url) {
        if (isHtmlWhitespace(c) || c == '<' || c == '>') return false;
    }
    return true;
}

/// Serialize `root_id` in `tree` to rich Markdown with aligned GFM tables, task lists,
/// definition lists, `<figure>`, `<details>`, `<kbd>`, `<mark>`, and optional reference links.
pub fn serializeToMarkdownRich(alloc: std.mem.Allocator, tree: *const Tree, root_id: NodeId, opts: RichMdOptions): ![]u8 {
    let links = MdLinkCollector.init(alloc);
    defer links.deinit();

    let ctx = RichMdSerializer {
        alloc: alloc,
        tree: tree,
        opts: opts,
        links: &links,
        list_depth: 0,
    };

    let out = OwnedBytes.init(alloc);
    try ctx.renderNode(root_id, &out);

    if (opts.reference_links && links.links.items.len > 0) {
        const footer = try links.renderFooter(alloc);
        defer { unsafe { alloc.free(footer); } }
        try ctx.ensureBlankLine(&out);
        try out.appendSlice(footer);
    }

    return try normalizeMdOutput(alloc, out.items);
}

struct RichMdSerializer {
    alloc: std.mem.Allocator,
    tree: *const Tree,
    opts: RichMdOptions,
    links: *MdLinkCollector,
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

    fn renderChildrenStr(*_, parent_id: NodeId): ![]u8 {
        let tmp = OwnedBytes.init(_.alloc);
        try _.renderChildren(parent_id, &tmp);
        return try tmp.toOwnedSlice();
    }

    fn renderNode(*_, id: NodeId, out: *OwnedBytes): !void {
        const node = _.tree.get(id) orelse return;
        switch (node.data.kind) {
            NodeKind.Document, NodeKind.Fragment => try _.renderChildren(id, out),
            NodeKind.Doctype, NodeKind.Comment, NodeKind.ProcessingInstruction => {},
            NodeKind.Text => {
                const collapsed = try collapseInlineWhitespace(_.alloc, node.data.text);
                defer { unsafe { _.alloc.free(collapsed); } }
                if (collapsed.len == 0) return;
                const at_start = out.items.len == 0 || out.items[out.items.len - 1] == '\n';
                if (std.mem.eql(u8, collapsed, " ") && (at_start || out.items[out.items.len - 1] == ' ')) return;
                if (_.opts.smart_escape) {
                    const esc = try escapeMdSmart(_.alloc, collapsed, at_start);
                    defer { unsafe { _.alloc.free(esc); } }
                    try out.appendSlice(esc);
                } else {
                    try out.appendSlice(collapsed);
                }
            },
            NodeKind.Element => {
                const tag = node.tagName() orelse return;
                if (_.opts.base.shouldSkipTag(tag)) return;

                if (lvl := headingLevel(tag)) {
                    try _.renderHeading(id, lvl, out);
                    return;
                }
                if (std.mem.eql(u8, tag, "p")) {
                    const inner = try _.renderChildrenStr(id);
                    defer { unsafe { _.alloc.free(inner); } }
                    const text = trimHtmlWhitespace(inner);
                    if (text.len > 0) {
                        try _.ensureBlankLine(out);
                        try out.appendSlice(text);
                        try out.appendSlice("\n\n");
                    }
                    return;
                }
                if (std.mem.eql(u8, tag, "br")) {
                    try out.appendSlice("  \n");
                    return;
                }
                if (std.mem.eql(u8, tag, "hr")) {
                    try _.ensureBlankLine(out);
                    try out.appendSlice(_.opts.base.hr_str);
                    try out.appendSlice("\n\n");
                    return;
                }
                if (std.mem.eql(u8, tag, "blockquote")) {
                    const inner = try _.renderChildrenStr(id);
                    defer { unsafe { _.alloc.free(inner); } }
                    const norm = try normalizeMdOutput(_.alloc, inner);
                    defer { unsafe { _.alloc.free(norm); } }
                    if (norm.len > 0) {
                        const q = try prefixLines(_.alloc, norm, "> ");
                        defer { unsafe { _.alloc.free(q); } }
                        try _.ensureBlankLine(out);
                        try out.appendSlice(q);
                        try out.appendSlice("\n\n");
                    }
                    return;
                }
                if (std.mem.eql(u8, tag, "pre")) {
                    try _.renderPre(id, out);
                    return;
                }
                if (std.mem.eql(u8, tag, "code") || std.mem.eql(u8, tag, "kbd") || std.mem.eql(u8, tag, "samp")) {
                    const raw = try extractText(_.alloc, _.tree, id);
                    defer { unsafe { _.alloc.free(raw); } }
                    if (raw.len == 0) return;
                    const fl = computeBacktickFenceLen(raw, 1);
                    let i: usize = 0;
                    while (i < fl) { try out.appendByte('`'); i += 1; }
                    try out.appendSlice(raw);
                    i = 0;
                    while (i < fl) { try out.appendByte('`'); i += 1; }
                    return;
                }
                if (std.mem.eql(u8, tag, "strong") || std.mem.eql(u8, tag, "b")) {
                    try _.renderDelimited(id, _.opts.base.strong_delimiter, out);
                    return;
                }
                if (std.mem.eql(u8, tag, "em") || std.mem.eql(u8, tag, "i")) {
                    try _.renderDelimited(id, _.opts.base.em_delimiter, out);
                    return;
                }
                if (std.mem.eql(u8, tag, "del") || std.mem.eql(u8, tag, "s") || std.mem.eql(u8, tag, "strike")) {
                    try _.renderDelimited(id, "~~", out);
                    return;
                }
                if (std.mem.eql(u8, tag, "mark")) {
                    try _.renderDelimited(id, "==", out);
                    return;
                }
                if (std.mem.eql(u8, tag, "sub")) {
                    try _.renderDelimited(id, "~", out);
                    return;
                }
                if (std.mem.eql(u8, tag, "sup")) {
                    try _.renderDelimited(id, "^", out);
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
                if (std.mem.eql(u8, tag, "dl") && _.opts.render_definition_lists) {
                    try _.renderDefinitionList(id, out);
                    return;
                }
                if (std.mem.eql(u8, tag, "table") && _.opts.base.include_tables) {
                    try _.renderAlignedTable(id, out);
                    return;
                }
                if (std.mem.eql(u8, tag, "figure") || std.mem.eql(u8, tag, "details")) {
                    try _.ensureBlankLine(out);
                    try _.renderChildren(id, out);
                    try _.ensureBlankLine(out);
                    return;
                }
                if (std.mem.eql(u8, tag, "figcaption") || std.mem.eql(u8, tag, "summary")) {
                    const inner = try _.renderChildrenStr(id);
                    defer { unsafe { _.alloc.free(inner); } }
                    const text = trimHtmlWhitespace(inner);
                    if (text.len > 0) {
                        try _.ensureBlankLine(out);
                        try out.appendSlice("*");
                        try out.appendSlice(text);
                        try out.appendSlice("*\n\n");
                    }
                    return;
                }
                if (std.mem.eql(u8, tag, "div") || std.mem.eql(u8, tag, "section") ||
                    std.mem.eql(u8, tag, "article") || std.mem.eql(u8, tag, "main"))
                {
                    try _.ensureBlankLine(out);
                    try _.renderChildren(id, out);
                    try _.ensureBlankLine(out);
                    return;
                }
                try _.renderChildren(id, out);
            },
        }
    }

    fn renderHeading(*_, id: NodeId, level: u8, out: *OwnedBytes): !void {
        const inner = try _.renderChildrenStr(id);
        defer { unsafe { _.alloc.free(inner); } }
        const text = trimHtmlWhitespace(inner);
        if (text.len == 0) return;
        try _.ensureBlankLine(out);
        if (_.opts.base.heading_style == HeadingStyle.Setext && (level == 1 || level == 2)) {
            try out.appendSlice(text);
            try out.appendByte('\n');
            const ch: u8 = if (level == 1) '=' else '-';
            const rep = if (text.len < 3) 3 else text.len;
            let i: usize = 0;
            while (i < rep) { try out.appendByte(ch); i += 1; }
            try out.appendSlice("\n\n");
            return;
        }
        let i: u8 = 0;
        while (i < level) { try out.appendByte('#'); i += 1; }
        try out.appendByte(' ');
        try out.appendSlice(text);
        try out.appendSlice("\n\n");
    }

    fn renderDelimited(*_, id: NodeId, delim: []const u8, out: *OwnedBytes): !void {
        const inner = try _.renderChildrenStr(id);
        defer { unsafe { _.alloc.free(inner); } }
        const trimmed = trimHtmlWhitespace(inner);
        if (trimmed.len == 0) return;
        try out.appendSlice(delim);
        try out.appendSlice(trimmed);
        try out.appendSlice(delim);
    }

    fn renderPre(*_, id: NodeId, out: *OwnedBytes): !void {
        const node = _.tree.get(id) orelse return;
        let lang = extractCodeLanguage(node.getAttr("class"));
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
        const raw = try extractText(_.alloc, _.tree, code_id);
        defer { unsafe { _.alloc.free(raw); } }
        try _.ensureBlankLine(out);
        const fl = computeBacktickFenceLen(raw, 3);
        let i: usize = 0;
        while (i < fl) { try out.appendByte('`'); i += 1; }
        if (l := lang) try out.appendSlice(l);
        try out.appendByte('\n');
        try out.appendSlice(raw);
        if (raw.len > 0 && raw[raw.len - 1] != '\n') try out.appendByte('\n');
        i = 0;
        while (i < fl) { try out.appendByte('`'); i += 1; }
        try out.appendSlice("\n\n");
    }

    fn renderLink(*_, id: NodeId, out: *OwnedBytes): !void {
        const node = _.tree.get(id) orelse return;
        const inner = try _.renderChildrenStr(id);
        defer { unsafe { _.alloc.free(inner); } }
        const text = trimHtmlWhitespace(inner);
        const href = node.getAttr("href") orelse {
            try out.appendSlice(text);
            return;
        };
        const title = node.getAttr("title");

        if (_.opts.reference_links) {
            const ref_id = try _.links.addLink(href, title);
            const s = try std.fmt.allocPrint(_.alloc, "[{s}][{d}]", .{ if (text.len > 0) text else href, ref_id });
            defer { unsafe { _.alloc.free(s); } }
            try out.appendSlice(s);
            return;
        }

        if (title == null && std.mem.eql(u8, text, trimHtmlWhitespace(href)) && isAutolinkUrl(text)) {
            try out.appendByte('<');
            try out.appendSlice(text);
            try out.appendByte('>');
            return;
        }

        const url = try formatMdUrl(_.alloc, href);
        defer { unsafe { _.alloc.free(url); } }
        try out.appendByte('[');
        try out.appendSlice(if (text.len > 0) text else url);
        try out.appendSlice("](");
        try out.appendSlice(url);
        if (t := title) {
            const tr = trimHtmlWhitespace(t);
            if (tr.len > 0) {
                try out.appendSlice(" \"");
                try out.appendSlice(tr);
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
        try out.appendByte(')');
    }

    fn detectTaskCheckbox(*_, li_id: NodeId): bool? {
        if (!_.opts.render_task_lists) return null;
        const li = _.tree.get(li_id) orelse return null;
        let cur = li.first_child;
        while (cid := cur) {
            const cn = _.tree.get(cid) orelse break;
            if (cn.isElement() && cn.hasTagName("input")) {
                if (ty := cn.getAttr("type")) {
                    if (std.ascii.eqlIgnoreCase(ty, "checkbox")) {
                        return cn.hasAttr("checked");
                    }
                }
            }
            if (cn.isElement()) break;
            cur = cn.next_sibling;
        }
        return null;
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
            if (st := node.getAttr("start")) {
                index = std.fmt.parseInt(usize, trimHtmlWhitespace(st), 10) catch 1;
            }
        }

        _.list_depth += 1;
        defer _.list_depth -= 1;

        let cur = node.first_child;
        while (cid := cur) {
            const cn = _.tree.get(cid) orelse break;
            if (cn.hasTagName("li")) {
                let d: usize = 1;
                while (d < _.list_depth) { try out.appendSlice("  "); d += 1; }
                if (ordered) {
                    const num = try std.fmt.allocPrint(_.alloc, "{d}. ", .{index});
                    defer { unsafe { _.alloc.free(num); } }
                    try out.appendSlice(num);
                    index += 1;
                } else {
                    try out.appendByte(_.opts.base.bullet_marker.char());
                    try out.appendByte(' ');
                }
                if (checked := _.detectTaskCheckbox(cid)) {
                    try out.appendSlice(if (checked) "[x] " else "[ ] ");
                }
                const item_raw = try _.renderChildrenStr(cid);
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

    fn renderDefinitionList(*_, id: NodeId, out: *OwnedBytes): !void {
        const node = _.tree.get(id) orelse return;
        try _.ensureBlankLine(out);
        let cur = node.first_child;
        while (cid := cur) {
            const cn = _.tree.get(cid) orelse break;
            if (cn.hasTagName("dt")) {
                const t = try _.renderChildrenStr(cid);
                defer { unsafe { _.alloc.free(t); } }
                const tr = trimHtmlWhitespace(t);
                if (tr.len > 0) {
                    try out.appendSlice("**");
                    try out.appendSlice(tr);
                    try out.appendSlice("**\n");
                }
            } else if (cn.hasTagName("dd")) {
                const t = try _.renderChildrenStr(cid);
                defer { unsafe { _.alloc.free(t); } }
                const tr = trimHtmlWhitespace(t);
                if (tr.len > 0) {
                    try out.appendSlice(": ");
                    try out.appendSlice(tr);
                    try out.appendSlice("\n\n");
                }
            }
            cur = cn.next_sibling;
        }
    }

    fn renderAlignedTable(*_, id: NodeId, out: *OwnedBytes): !void {
        let rows = ManagedVec<NodeId>.init(_.alloc);
        try _.collectRows(id, &rows);
        if (rows.items.len == 0) return;

        let tb = MdTableBuilder.init(_.alloc);
        defer tb.deinit();

        let ri: usize = 0;
        while (ri < rows.items.len) {
            const tr = _.tree.get(rows.items[ri]) orelse { ri += 1; continue; };
            let row = MdTableRow.init(_.alloc);
            errdefer row.deinit(_.alloc);
            let col: usize = 0;
            let cur = tr.first_child;
            while (cid := cur) {
                const cn = _.tree.get(cid) orelse break;
                if (cn.hasTagName("th") || cn.hasTagName("td")) {
                    if (ri == 0) {
                        const al = TableAlignment.fromHtmlAttr(cn.getAttr("align"));
                        if (al != TableAlignment.Default) try tb.setAlignment(col, al);
                    }
                    const raw_cell = try _.renderChildrenStr(cid);
                    defer { unsafe { _.alloc.free(raw_cell); } }
                    const clean_cell = try escapeTableCell(_.alloc, raw_cell);
                    try row.cells.push(clean_cell);
                    col += 1;
                }
                cur = cn.next_sibling;
            }
            if (row.cells.items.len > 0) {
                try tb.addRow(row);
            } else {
                row.deinit(_.alloc);
            }
            ri += 1;
        }

        const rendered = try tb.render(_.alloc);
        defer { unsafe { _.alloc.free(rendered); } }
        if (rendered.len > 0) {
            try _.ensureBlankLine(out);
            try out.appendSlice(rendered);
            try out.appendByte('\n');
        }
    }

    fn collectRows(*_, id: NodeId, rows: *ManagedVec<NodeId>): !void {
        const node = _.tree.get(id) orelse return;
        let cur = node.first_child;
        while (cid := cur) {
            const cn = _.tree.get(cid) orelse break;
            if (cn.hasTagName("tr")) {
                try rows.push(cid);
            } else if (cn.hasTagName("thead") || cn.hasTagName("tbody") || cn.hasTagName("tfoot")) {
                try _.collectRows(cid, rows);
            }
            cur = cn.next_sibling;
        }
    }
}
