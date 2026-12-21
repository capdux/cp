// Generic and HTML element formatters + recursive DOM walker
const std = @import("std");
import { Options, FormatOptions, SelectorDef, SelectorFormat, HtmlToTextError } from "./options.cp";
import { DomNode, DomNodeKind, pickSelector, isVoidElement } from "./dom.cp";
import { BlockTextBuilder, BlockOpenOpts, ListOpenOpts, BlockTransform } from "./block_builder.cp";
import { WordTransform } from "./whitespace.cp";
import {
    eqlIgnoreCase,
    numberToLetterSequence,
    numberToRoman,
    asciiLower,
    withBrackets,
    rewritePath,
    isDataTableMatch,
    trimCharacter,
} from "./helpers.cp";

pub struct WalkContext {
    pub alloc: std.mem.Allocator,
    pub options: *const Options,
    pub selectors: []const SelectorDef,
    pub depth: usize = 0,
}

pub fn walkChildren(ctx: *WalkContext, nodes: []const *DomNode, builder: *BlockTextBuilder): void ! HtmlToTextError {
    if (max_d := ctx.options.limits.max_depth) {
        if (ctx.depth >= max_d) {
            if (ctx.options.limits.ellipsis.len > 0) {
                try builder.addInline(ctx.options.limits.ellipsis, false);
            }
            return;
        }
    }
    const total = nodes.len;
    let limit = total;
    if (mc := ctx.options.limits.max_child_nodes) {
        if (mc < total) limit = mc;
    }
    ctx.depth += 1;
    defer ctx.depth -= 1;

    for (i of 0..limit) {
        const node = nodes[i];
        if (node.kind == DomNodeKind.text) {
            try builder.addInline(node.data, false);
        } else if (node.kind == DomNodeKind.element) {
            const def = pickSelector(node, ctx.selectors);
            try dispatchFormatter(ctx, node, builder, def.format, def.options);
        } else if (node.kind == DomNodeKind.document) {
            try walkChildren(ctx, node.children.items, builder);
        }
    }
    if (limit < total && ctx.options.limits.ellipsis.len > 0) {
        try builder.addInline(ctx.options.limits.ellipsis, false);
    }
}

fn dispatchFormatter(
    ctx: *WalkContext,
    elem: *DomNode,
    builder: *BlockTextBuilder,
    fmt: SelectorFormat,
    fopts: FormatOptions,
): void ! HtmlToTextError {
    switch (fmt) {
        SelectorFormat.skip_fmt => { return; },
        SelectorFormat.inline_fmt => { try walkChildren(ctx, elem.children.items, builder); },
        SelectorFormat.block_fmt => { try formatBlock(ctx, elem, builder, fopts); },
        SelectorFormat.inline_string_fmt => { try builder.addInline(fopts.text_string, false); },
        SelectorFormat.block_string_fmt => {
            try builder.openBlock(BlockOpenOpts {
                leading_line_breaks: fopts.leading_line_breaks,
                trailing_line_breaks: fopts.trailing_line_breaks,
            });
            try builder.addInline(fopts.text_string, false);
            try builder.closeBlock();
        },
        SelectorFormat.inline_tag_fmt => { try formatInlineTag(ctx, elem, builder); },
        SelectorFormat.block_tag_fmt => { try formatBlockTag(ctx, elem, builder, fopts); },
        SelectorFormat.inline_html_fmt => { try formatInlineHtml(ctx, elem, builder); },
        SelectorFormat.block_html_fmt => { try formatBlockHtml(ctx, elem, builder, fopts); },
        SelectorFormat.inline_surround_fmt => {
            try builder.addInline(fopts.prefix, false);
            try walkChildren(ctx, elem.children.items, builder);
            try builder.addInline(fopts.suffix, false);
        },
        SelectorFormat.line_break_fmt => { try builder.addLineBreak(); },
        SelectorFormat.wbr_fmt => { builder.addWordBreakOpportunity(); },
        SelectorFormat.horizontal_line_fmt => { try formatHorizontalLine(ctx, builder, fopts); },
        SelectorFormat.paragraph_fmt => { try formatBlock(ctx, elem, builder, fopts); },
        SelectorFormat.pre_fmt => { try formatPre(ctx, elem, builder, fopts); },
        SelectorFormat.heading_fmt => { try formatHeading(ctx, elem, builder, fopts); },
        SelectorFormat.blockquote_fmt => { try formatBlockquote(ctx, elem, builder, fopts); },
        SelectorFormat.image_fmt => { try formatImage(ctx, elem, builder, fopts); },
        SelectorFormat.anchor_fmt => { try formatAnchor(ctx, elem, builder, fopts); },
        SelectorFormat.unordered_list_fmt => { try formatUnorderedList(ctx, elem, builder, fopts); },
        SelectorFormat.ordered_list_fmt => { try formatOrderedList(ctx, elem, builder, fopts); },
        SelectorFormat.table_fmt => { try formatTable(ctx, elem, builder, fopts); },
        SelectorFormat.data_table_fmt => { try formatDataTable(ctx, elem, builder, fopts); },
    }
}

fn formatBlock(ctx: *WalkContext, elem: *DomNode, builder: *BlockTextBuilder, fopts: FormatOptions): void ! HtmlToTextError {
    try builder.openBlock(BlockOpenOpts {
        leading_line_breaks: fopts.leading_line_breaks,
        trailing_line_breaks: fopts.trailing_line_breaks,
    });
    try walkChildren(ctx, elem.children.items, builder);
    try builder.closeBlock();
}

fn renderOpenTag(alloc: std.mem.Allocator, elem: *const DomNode): ([]u8) ! HtmlToTextError {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.append(alloc, '<');
    try out.appendSlice(alloc, elem.name);
    for (a of elem.attrs.items) {
        try out.append(alloc, ' ');
        try out.appendSlice(alloc, a.name);
        if (a.value.len > 0) {
            try out.appendSlice(alloc, "=\"");
            try out.appendSlice(alloc, a.value);
            try out.append(alloc, '"');
        }
    }
    try out.append(alloc, '>');
    return out.toOwnedSlice(alloc);
}

fn renderCloseTag(alloc: std.mem.Allocator, elem: *const DomNode): ([]u8) ! HtmlToTextError {
    return std.fmt.allocPrint(alloc, "</{s}>", .{ elem.name });
}

fn formatInlineTag(ctx: *WalkContext, elem: *DomNode, builder: *BlockTextBuilder): void ! HtmlToTextError {
    const open_s = try renderOpenTag(ctx.alloc, elem);
    defer { unsafe { ctx.alloc.free(open_s); } }
    try builder.addInline(open_s, true);
    if (!isVoidElement(elem.name)) {
        try walkChildren(ctx, elem.children.items, builder);
        const close_s = try renderCloseTag(ctx.alloc, elem);
        defer { unsafe { ctx.alloc.free(close_s); } }
        try builder.addInline(close_s, true);
    }
}

fn formatBlockTag(ctx: *WalkContext, elem: *DomNode, builder: *BlockTextBuilder, fopts: FormatOptions): void ! HtmlToTextError {
    try builder.openBlock(BlockOpenOpts {
        leading_line_breaks: fopts.leading_line_breaks,
        trailing_line_breaks: fopts.trailing_line_breaks,
    });
    try formatInlineTag(ctx, elem, builder);
    try builder.closeBlock();
}

fn serializeHtml(alloc: std.mem.Allocator, node: *const DomNode, out: *std.ArrayListUnmanaged(u8)): void ! HtmlToTextError {
    if (node.kind == DomNodeKind.text) {
        try out.appendSlice(alloc, node.data);
    } else if (node.kind == DomNodeKind.element) {
        const open_s = try renderOpenTag(alloc, node);
        defer { unsafe { alloc.free(open_s); } }
        try out.appendSlice(alloc, open_s);
        if (!isVoidElement(node.name)) {
            for (c of node.children.items) try serializeHtml(alloc, c, out);
            const close_s = try renderCloseTag(alloc, node);
            defer { unsafe { alloc.free(close_s); } }
            try out.appendSlice(alloc, close_s);
        }
    }
}

fn formatInlineHtml(ctx: *WalkContext, elem: *DomNode, builder: *BlockTextBuilder): void ! HtmlToTextError {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    defer out.deinit(ctx.alloc);
    try serializeHtml(ctx.alloc, elem, &out);
    try builder.addLiteral(out.items);
}

fn formatBlockHtml(ctx: *WalkContext, elem: *DomNode, builder: *BlockTextBuilder, fopts: FormatOptions): void ! HtmlToTextError {
    try builder.openBlock(BlockOpenOpts {
        leading_line_breaks: fopts.leading_line_breaks,
        trailing_line_breaks: fopts.trailing_line_breaks,
    });
    try formatInlineHtml(ctx, elem, builder);
    try builder.closeBlock();
}

fn formatHorizontalLine(ctx: *WalkContext, builder: *BlockTextBuilder, fopts: FormatOptions): void ! HtmlToTextError {
    const len = fopts.line_length orelse (ctx.options.wordwrap orelse 40);
    const actual_len = if (len == 0) @as(usize, 40) else len;
    let line = try unsafe { ctx.alloc.alloc(u8, actual_len) };
    defer { unsafe { ctx.alloc.free(line); } }
    @memset(line, '-');
    try builder.openBlock(BlockOpenOpts {
        leading_line_breaks: fopts.leading_line_breaks,
        trailing_line_breaks: fopts.trailing_line_breaks,
    });
    try builder.addInline(line, true);
    try builder.closeBlock();
}

fn formatPre(ctx: *WalkContext, elem: *DomNode, builder: *BlockTextBuilder, fopts: FormatOptions): void ! HtmlToTextError {
    try builder.openBlock(BlockOpenOpts {
        leading_line_breaks: fopts.leading_line_breaks,
        trailing_line_breaks: fopts.trailing_line_breaks,
        is_pre: true,
    });
    try walkChildren(ctx, elem.children.items, builder);
    try builder.closeBlock();
}

fn formatHeading(ctx: *WalkContext, elem: *DomNode, builder: *BlockTextBuilder, fopts: FormatOptions): void ! HtmlToTextError {
    try builder.openBlock(BlockOpenOpts {
        leading_line_breaks: fopts.leading_line_breaks,
        trailing_line_breaks: fopts.trailing_line_breaks,
    });
    if (fopts.uppercase) {
        try builder.pushWordTransform(WordTransform.uppercase);
        try walkChildren(ctx, elem.children.items, builder);
        builder.popWordTransform();
    } else {
        try walkChildren(ctx, elem.children.items, builder);
    }
    try builder.closeBlock();
}

fn formatBlockquote(ctx: *WalkContext, elem: *DomNode, builder: *BlockTextBuilder, fopts: FormatOptions): void ! HtmlToTextError {
    try builder.openBlock(BlockOpenOpts {
        leading_line_breaks: fopts.leading_line_breaks,
        trailing_line_breaks: fopts.trailing_line_breaks,
        reserved_line_length: 2,
        block_transform: BlockTransform.blockquote_prefix,
        trim_empty_lines: fopts.trim_empty_lines,
    });
    try walkChildren(ctx, elem.children.items, builder);
    try builder.closeBlock();
}

fn formatImage(ctx: *WalkContext, elem: *DomNode, builder: *BlockTextBuilder, fopts: FormatOptions): void ! HtmlToTextError {
    const alt = elem.getAttr("alt") orelse "";
    const src_opt = elem.getAttr("src");
    if (alt.len > 0) {
        try builder.addInline(alt, false);
    }
    if (src := src_opt) {
        if (src.len > 0) {
            const rewritten = try rewritePath(ctx.alloc, src, fopts.base_url);
            defer { unsafe { ctx.alloc.free(rewritten); } }
            const bracketed = try withBrackets(
                ctx.alloc,
                rewritten,
                fopts.use_link_brackets,
                fopts.link_bracket_left,
                fopts.link_bracket_right,
            );
            defer { unsafe { ctx.alloc.free(bracketed); } }
            if (alt.len > 0) try builder.addInline(" ", false);
            try builder.addInline(bracketed, true);
        }
    }
}

fn extractPlainText(alloc: std.mem.Allocator, elem: *const DomNode, out: *std.ArrayListUnmanaged(u8)): void ! HtmlToTextError {
    if (elem.kind == DomNodeKind.text) {
        try out.appendSlice(alloc, elem.data);
    } else {
        for (c of elem.children.items) try extractPlainText(alloc, c, out);
    }
}

fn formatAnchor(ctx: *WalkContext, elem: *DomNode, builder: *BlockTextBuilder, fopts: FormatOptions): void ! HtmlToTextError {
    const raw_href = elem.getAttr("href");
    try walkChildren(ctx, elem.children.items, builder);
    if (fopts.ignore_href) return;
    const href = raw_href orelse return;
    const trimmed = trimCharacter(href, ' ');
    if (trimmed.len == 0) return;
    if (fopts.no_anchor_url && trimmed[0] == '#') return;
    if (std.mem.startsWith(u8, trimmed, "mailto:")) {
        const addr = trimmed[7..];
        let child_txt: std.ArrayListUnmanaged(u8) = .empty;
        defer child_txt.deinit(ctx.alloc);
        try extractPlainText(ctx.alloc, elem, &child_txt);
        const clean_txt = std.mem.trim(u8, child_txt.items, " \t\r\n");
        if (fopts.hide_link_href_if_same_as_text && std.mem.eql(u8, clean_txt, addr)) return;
        const bracketed = try withBrackets(ctx.alloc, addr, fopts.use_link_brackets, fopts.link_bracket_left, fopts.link_bracket_right);
        defer { unsafe { ctx.alloc.free(bracketed); } }
        if (clean_txt.len > 0) try builder.addInline(" ", false);
        try builder.addInline(bracketed, true);
        return;
    }

    const rewritten = try rewritePath(ctx.alloc, trimmed, fopts.base_url);
    defer { unsafe { ctx.alloc.free(rewritten); } }

    let child_txt: std.ArrayListUnmanaged(u8) = .empty;
    defer child_txt.deinit(ctx.alloc);
    try extractPlainText(ctx.alloc, elem, &child_txt);
    const clean_txt = std.mem.trim(u8, child_txt.items, " \t\r\n");

    if (fopts.hide_link_href_if_same_as_text && std.mem.eql(u8, clean_txt, rewritten)) {
        return;
    }
    const bracketed = try withBrackets(
        ctx.alloc,
        rewritten,
        fopts.use_link_brackets,
        fopts.link_bracket_left,
        fopts.link_bracket_right,
    );
    defer { unsafe { ctx.alloc.free(bracketed); } }
    if (clean_txt.len > 0) try builder.addInline(" ", false);
    try builder.addInline(bracketed, true);
}

fn formatUnorderedList(ctx: *WalkContext, elem: *DomNode, builder: *BlockTextBuilder, fopts: FormatOptions): void ! HtmlToTextError {
    try builder.openList(ListOpenOpts {
        inter_row_line_breaks: 1,
        leading_line_breaks: fopts.leading_line_breaks,
        trailing_line_breaks: fopts.trailing_line_breaks,
        max_prefix_length: fopts.item_prefix.len,
    });
    for (child of elem.children.items) {
        if (child.kind == DomNodeKind.element && eqlIgnoreCase(child.name, "li")) {
            try builder.openListItem(fopts.item_prefix);
            try walkChildren(ctx, child.children.items, builder);
            try builder.closeListItem();
        } else if (child.kind == DomNodeKind.element) {
            const def = pickSelector(child, ctx.selectors);
            try dispatchFormatter(ctx, child, builder, def.format, def.options);
        }
    }
    try builder.closeList();
}

fn formatOrderedMarker(alloc: std.mem.Allocator, ol_type: []const u8, index: usize): ([]u8) ! HtmlToTextError {
    if (std.mem.eql(u8, ol_type, "a")) {
        const s = try numberToLetterSequence(alloc, index, 'a', 26);
        defer { unsafe { alloc.free(s); } }
        return std.fmt.allocPrint(alloc, " {s}. ", .{ s });
    }
    if (std.mem.eql(u8, ol_type, "A")) {
        const s = try numberToLetterSequence(alloc, index, 'A', 26);
        defer { unsafe { alloc.free(s); } }
        return std.fmt.allocPrint(alloc, " {s}. ", .{ s });
    }
    if (std.mem.eql(u8, ol_type, "i")) {
        const r = try numberToRoman(alloc, index);
        defer { unsafe { alloc.free(r); } }
        const low = try asciiLower(alloc, r);
        defer { unsafe { alloc.free(low); } }
        return std.fmt.allocPrint(alloc, " {s}. ", .{ low });
    }
    if (std.mem.eql(u8, ol_type, "I")) {
        const r = try numberToRoman(alloc, index);
        defer { unsafe { alloc.free(r); } }
        return std.fmt.allocPrint(alloc, " {s}. ", .{ r });
    }
    return std.fmt.allocPrint(alloc, " {d}. ", .{ index });
}

fn formatOrderedList(ctx: *WalkContext, elem: *DomNode, builder: *BlockTextBuilder, fopts: FormatOptions): void ! HtmlToTextError {
    const ol_type = elem.getAttr("type") orelse "1";
    const start_str = elem.getAttr("start") orelse "1";
    const start_idx = std.fmt.parseInt(usize, start_str, 10) catch 1;
    let li_count: usize = 0;
    for (child of elem.children.items) {
        if (child.kind == DomNodeKind.element && eqlIgnoreCase(child.name, "li")) li_count += 1;
    }
    let max_pref: usize = 4;
    let m_idx: usize = 0;
    while (m_idx < li_count) {
        const m_str = try formatOrderedMarker(ctx.alloc, ol_type, start_idx + m_idx);
        if (m_str.len > max_pref) max_pref = m_str.len;
        unsafe { ctx.alloc.free(m_str); }
        m_idx += 1;
    }

    try builder.openList(ListOpenOpts {
        inter_row_line_breaks: 1,
        leading_line_breaks: fopts.leading_line_breaks,
        trailing_line_breaks: fopts.trailing_line_breaks,
        max_prefix_length: max_pref,
    });
    let idx = start_idx;
    for (child of elem.children.items) {
        if (child.kind == DomNodeKind.element && eqlIgnoreCase(child.name, "li")) {
            const marker = try formatOrderedMarker(ctx.alloc, ol_type, idx);
            defer { unsafe { ctx.alloc.free(marker); } }
            try builder.openListItem(marker);
            try walkChildren(ctx, child.children.items, builder);
            try builder.closeListItem();
            idx += 1;
        } else if (child.kind == DomNodeKind.element) {
            const def = pickSelector(child, ctx.selectors);
            try dispatchFormatter(ctx, child, builder, def.format, def.options);
        }
    }
    try builder.closeList();
}

fn formatTable(ctx: *WalkContext, elem: *DomNode, builder: *BlockTextBuilder, fopts: FormatOptions): void ! HtmlToTextError {
    if (ctx.options.tables.len > 0 && isDataTableMatch(elem.getAttr("class"), elem.getAttr("id"), ctx.options.tables)) {
        try formatDataTable(ctx, elem, builder, fopts);
    } else {
        try formatBlock(ctx, elem, builder, fopts);
    }
}

fn collectTableRows(
    ctx: *WalkContext,
    node: *DomNode,
    builder: *BlockTextBuilder,
    fopts: FormatOptions,
): void ! HtmlToTextError {
    for (child of node.children.items) {
        if (child.kind != DomNodeKind.element) continue;
        if (eqlIgnoreCase(child.name, "thead") || eqlIgnoreCase(child.name, "tbody") || eqlIgnoreCase(child.name, "tfoot")) {
            try collectTableRows(ctx, child, builder, fopts);
        } else if (eqlIgnoreCase(child.name, "tr")) {
            try builder.openTableRow();
            for (cell of child.children.items) {
                if (cell.kind != DomNodeKind.element) continue;
                const is_th = eqlIgnoreCase(cell.name, "th");
                const is_td = eqlIgnoreCase(cell.name, "td");
                if (!is_th && !is_td) continue;
                let cspan: usize = 1;
                if (cs := cell.getAttr("colspan")) cspan = std.fmt.parseInt(usize, cs, 10) catch 1;
                let rspan: usize = 1;
                if (rs := cell.getAttr("rowspan")) rspan = std.fmt.parseInt(usize, rs, 10) catch 1;
                try builder.openTableCell(fopts.max_column_width, cspan, rspan);
                if (is_th && fopts.uppercase_header_cells) {
                    try builder.pushWordTransform(WordTransform.uppercase);
                    try walkChildren(ctx, cell.children.items, builder);
                    builder.popWordTransform();
                } else {
                    try walkChildren(ctx, cell.children.items, builder);
                }
                try builder.closeTableCell();
            }
            try builder.closeTableRow();
        }
    }
}

fn formatDataTable(ctx: *WalkContext, elem: *DomNode, builder: *BlockTextBuilder, fopts: FormatOptions): void ! HtmlToTextError {
    try builder.openTable(fopts.leading_line_breaks, fopts.trailing_line_breaks);
    try collectTableRows(ctx, elem, builder, fopts);
    try builder.closeTable(fopts.row_spacing, fopts.col_spacing);
}
