// BlockTextBuilder: nested block, list, table, and transformer stack for HTML-to-text layout
const std = @import("std");
import { Options, HtmlToTextError, maxLineLengthFromOptions } from "./options.cp";
import { InlineTextBuilder } from "./inline_builder.cp";
import { WhitespaceProcessor, WordTransform } from "./whitespace.cp";
import { TableCellData, TableRowData, tableToString } from "./table.cp";

pub enum BlockTransform {
    none,
    blockquote_prefix,
}

pub enum StackItemKind {
    block_item,
    list_item_container,
    list_item,
    table_item,
    table_row_item,
    table_cell_item,
}

pub struct StackItem {
    pub kind: StackItemKind,
    pub inline_builder: InlineTextBuilder,
    pub raw_text: std.ArrayListUnmanaged(u8) = .empty,
    pub leading_line_breaks: usize = 0,
    pub trailing_line_breaks: usize = 0,
    pub stashed_line_breaks: usize = 0,
    pub is_pre: bool = false,
    pub block_transform: BlockTransform = BlockTransform.none,
    pub trim_empty_lines: bool = true,
    // List item prefix
    pub item_prefix: []u8 = "",
    pub max_prefix_length: usize = 0,
    pub inter_row_line_breaks: usize = 1,
    // Table fields
    pub rows: std.ArrayListUnmanaged(TableRowData) = .empty,
    pub current_row: TableRowData = TableRowData {},
    pub cell_colspan: usize = 1,
    pub cell_rowspan: usize = 1,
    pub max_line_length: usize = 80,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.inline_builder.deinit();
        _.raw_text.deinit(alloc);
        if (_.item_prefix.len > 0) alloc.free(_.item_prefix);
        for (i of 0.._.rows.items.len) _.rows.items[i].deinit(alloc);
        _.rows.deinit(alloc);
        _.current_row.deinit(alloc);
    }

    pub fn hasContent(): bool {
        return _.raw_text.items.len > 0 || !_.inline_builder.isEmpty();
    }
}

pub struct BlockOpenOpts {
    pub leading_line_breaks: usize = 1,
    pub trailing_line_breaks: usize = 1,
    pub reserved_line_length: usize = 0,
    pub is_pre: bool = false,
    pub block_transform: BlockTransform = BlockTransform.none,
    pub trim_empty_lines: bool = true,
}

pub struct ListOpenOpts {
    pub inter_row_line_breaks: usize = 1,
    pub leading_line_breaks: usize = 2,
    pub trailing_line_breaks: usize = 2,
    pub max_prefix_length: usize = 0,
}

pub struct BlockTextBuilder {
    pub alloc: std.mem.Allocator,
    pub options: *const Options,
    pub whitespace_processor: WhitespaceProcessor,
    pub stack: std.ArrayListUnmanaged(StackItem) = .empty,
    pub word_transforms: std.ArrayListUnmanaged(WordTransform) = .empty,
    pub default_max_line_length: usize,

    pub static fn init(alloc: std.mem.Allocator, options: *const Options): BlockTextBuilder ! HtmlToTextError {
        const max_len = maxLineLengthFromOptions(options);
        let b = BlockTextBuilder {
            alloc: alloc,
            options: options,
            whitespace_processor: WhitespaceProcessor.init(options),
            default_max_line_length: max_len,
        };
        try b.stack.append(alloc, StackItem {
            kind: StackItemKind.block_item,
            inline_builder: InlineTextBuilder.init(alloc, options, max_len),
            max_line_length: max_len,
        });
        return b;
    }

    pub fn deinit(*_) {
        for (i of 0.._.stack.items.len) {
            _.stack.items[i].deinit(_.alloc);
        }
        _.stack.deinit(_.alloc);
        _.word_transforms.deinit(_.alloc);
    }

    fn top(*_): *StackItem {
        return &_.stack.items[_.stack.items.len - 1];
    }

    fn currentWordTransform(): WordTransform {
        if (_.word_transforms.items.len == 0) return WordTransform.none;
        return _.word_transforms.items[_.word_transforms.items.len - 1];
    }

    pub fn pushWordTransform(*_, t: WordTransform): void ! HtmlToTextError {
        try _.word_transforms.append(_.alloc, t);
    }

    pub fn popWordTransform(*_) {
        if (_.word_transforms.items.len > 0) {
            * = _.word_transforms.pop();
        }
    }

    static fn flushInlineItem(alloc: std.mem.Allocator, item: *StackItem): void ! HtmlToTextError {
        if (item.inline_builder.isEmpty()) return;
        const inline_str = try item.inline_builder.toString(alloc);
        defer alloc.free(inline_str);
        item.inline_builder.clear();
        try BlockTextBuilder.appendTextToItem(alloc, item, inline_str, 0, 0);
    }

    fn flushTopInline(*_): void ! HtmlToTextError {
        const idx = _.stack.items.len - 1;
        try BlockTextBuilder.flushInlineItem(_.alloc, &_.stack.items[idx]);
    }

    static fn appendTextToItem(
        alloc: std.mem.Allocator,
        item: *StackItem,
        text: []const u8,
        leading_lb: usize,
        trailing_lb: usize,
    ): void ! HtmlToTextError {
        if (text.len == 0 && leading_lb == 0 && trailing_lb == 0) return;
        if (text.len == 0) {
            if (item.raw_text.items.len > 0) {
                if (leading_lb > item.stashed_line_breaks) item.stashed_line_breaks = leading_lb;
                if (trailing_lb > item.stashed_line_breaks) item.stashed_line_breaks = trailing_lb;
            }
            return;
        }
        if (item.raw_text.items.len > 0) {
            const needed = if (leading_lb > item.stashed_line_breaks) leading_lb else item.stashed_line_breaks;
            const breaks = if (needed == 0) @as(usize, 1) else needed;
            for (k of 0..breaks) {
                * = k;
                try item.raw_text.append(alloc, '\n');
            }
        }
        try item.raw_text.appendSlice(alloc, text);
        item.stashed_line_breaks = trailing_lb;
    }

    fn appendTextToTop(*_, text: []const u8, leading_lb: usize, trailing_lb: usize): void ! HtmlToTextError {
        const idx = _.stack.items.len - 1;
        try BlockTextBuilder.appendTextToItem(_.alloc, &_.stack.items[idx], text, leading_lb, trailing_lb);
    }

    pub fn addInline(*_, text: []const u8, no_wrap: bool): void ! HtmlToTextError {
        if (text.len == 0) return;
        const wt = _.currentWordTransform();
        const alloc = _.alloc;
        let cur = _.top();
        if (cur.is_pre) {
            try _.whitespace_processor.addLiteral(text, &cur.inline_builder, true);
        } else {
            try _.whitespace_processor.shrinkWrapAdd(
                alloc,
                text,
                &cur.inline_builder,
                wt,
                no_wrap,
            );
        }
    }

    pub fn addLiteral(*_, text: []const u8): void ! HtmlToTextError {
        if (text.len == 0) return;
        let cur = _.top();
        try _.whitespace_processor.addLiteral(text, &cur.inline_builder, true);
    }

    pub fn addLineBreak(*_): void ! HtmlToTextError {
        let cur = _.top();
        if (!cur.inline_builder.isEmpty()) {
            try cur.inline_builder.startNewLine(1);
        } else if (cur.raw_text.items.len > 0) {
            cur.stashed_line_breaks += 1;
        } else {
            try cur.inline_builder.startNewLine(1);
        }
        cur.inline_builder.stashed_space = false;
    }

    pub fn addWordBreakOpportunity(*_) {
        let cur = _.top();
        cur.inline_builder.word_break_opportunity = true;
    }

    pub fn openBlock(*_, opts: BlockOpenOpts): void ! HtmlToTextError {
        try _.flushTopInline();
        const top_idx = _.stack.items.len - 1;
        const parent_max = _.stack.items[top_idx].max_line_length;
        const parent_pre = _.stack.items[top_idx].is_pre;
        const next_max = if (parent_max > opts.reserved_line_length + 1)
            parent_max - opts.reserved_line_length
        else
            1;
        try _.stack.append(_.alloc, StackItem {
            kind: StackItemKind.block_item,
            inline_builder: InlineTextBuilder.init(_.alloc, _.options, next_max),
            leading_line_breaks: opts.leading_line_breaks,
            trailing_line_breaks: opts.trailing_line_breaks,
            is_pre: opts.is_pre || parent_pre,
            block_transform: opts.block_transform,
            trim_empty_lines: opts.trim_empty_lines,
            max_line_length: next_max,
        });
    }

    fn applyBlockTransform(
        *_,
        raw: []const u8,
        transform: BlockTransform,
        trim_empty: bool,
    ): ([]u8) ! HtmlToTextError {
        if (transform == BlockTransform.none) {
            return _.alloc.dupe(u8, raw);
        }
        // blockquote_prefix: prefix every line with "> "
        let src = raw;
        if (trim_empty) {
            src = std.mem.trim(u8, src, "\n");
        }
        if (src.len == 0) return _.alloc.dupe(u8, "");
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(_.alloc);
        let it = std.mem.splitScalar(u8, src, '\n');
        let first = true;
        while (line := it.next()) {
            if (!first) try out.append(_.alloc, '\n');
            first = false;
            if (line.len == 0) {
                try out.appendSlice(_.alloc, ">");
            } else {
                try out.appendSlice(_.alloc, "> ");
                try out.appendSlice(_.alloc, line);
            }
        }
        return out.toOwnedSlice(_.alloc);
    }

    pub fn closeBlock(*_): void ! HtmlToTextError {
        if (_.stack.items.len <= 1) return;
        let item = _.stack.pop().?;
        defer item.deinit(_.alloc);
        try BlockTextBuilder.flushInlineItem(_.alloc, &item);
        const transformed = try _.applyBlockTransform(item.raw_text.items, item.block_transform, item.trim_empty_lines);
        defer _.alloc.free(transformed);
        try _.appendTextToTop(transformed, item.leading_line_breaks, item.trailing_line_breaks);
    }

    pub fn openList(*_, opts: ListOpenOpts): void ! HtmlToTextError {
        try _.flushTopInline();
        const next_max = _.stack.items[_.stack.items.len - 1].max_line_length;
        try _.stack.append(_.alloc, StackItem {
            kind: StackItemKind.list_item_container,
            inline_builder: InlineTextBuilder.init(_.alloc, _.options, next_max),
            leading_line_breaks: opts.leading_line_breaks,
            trailing_line_breaks: opts.trailing_line_breaks,
            inter_row_line_breaks: opts.inter_row_line_breaks,
            max_prefix_length: opts.max_prefix_length,
            max_line_length: next_max,
        });
    }

    pub fn closeList(*_): void ! HtmlToTextError {
        if (_.stack.items.len <= 1) return;
        let item = _.stack.pop().?;
        defer item.deinit(_.alloc);
        try BlockTextBuilder.flushInlineItem(_.alloc, &item);
        try _.appendTextToTop(item.raw_text.items, item.leading_line_breaks, item.trailing_line_breaks);
    }

    pub fn openListItem(*_, prefix: []const u8): void ! HtmlToTextError {
        try _.flushTopInline();
        const top_idx = _.stack.items.len - 1;
        const parent_max_pref = _.stack.items[top_idx].max_prefix_length;
        const parent_max_len = _.stack.items[top_idx].max_line_length;
        const parent_inter = _.stack.items[top_idx].inter_row_line_breaks;
        const indent_len = if (parent_max_pref > prefix.len) parent_max_pref else prefix.len;
        const next_max = if (parent_max_len > indent_len + 1)
            parent_max_len - indent_len
        else
            1;
        try _.stack.append(_.alloc, StackItem {
            kind: StackItemKind.list_item,
            inline_builder: InlineTextBuilder.init(_.alloc, _.options, next_max),
            item_prefix: try _.alloc.dupe(u8, prefix),
            max_prefix_length: indent_len,
            leading_line_breaks: parent_inter,
            trailing_line_breaks: parent_inter,
            max_line_length: next_max,
        });
    }

    pub fn closeListItem(*_): void ! HtmlToTextError {
        if (_.stack.items.len <= 1) return;
        let item = _.stack.pop().?;
        defer item.deinit(_.alloc);
        try BlockTextBuilder.flushInlineItem(_.alloc, &item);
        let out: std.ArrayListUnmanaged(u8) = .empty;
        defer out.deinit(_.alloc);
        const body = item.raw_text.items;
        let it = std.mem.splitScalar(u8, body, '\n');
        let line_idx: usize = 0;
        while (line := it.next()) {
            if (line_idx > 0) try out.append(_.alloc, '\n');
            if (line_idx == 0) {
                try out.appendSlice(_.alloc, item.item_prefix);
                if (item.max_prefix_length > item.item_prefix.len) {
                    const pad = item.max_prefix_length - item.item_prefix.len;
                    for (k of 0..pad) { * = k; try out.append(_.alloc, ' '); }
                }
            } else if (line.len > 0) {
                for (k of 0..item.max_prefix_length) { * = k; try out.append(_.alloc, ' '); }
            }
            try out.appendSlice(_.alloc, line);
            line_idx += 1;
        }
        try _.appendTextToTop(out.items, item.leading_line_breaks, item.trailing_line_breaks);
    }

    pub fn openTable(*_, leading_lb: usize, trailing_lb: usize): void ! HtmlToTextError {
        try _.flushTopInline();
        const parent_max = _.stack.items[_.stack.items.len - 1].max_line_length;
        try _.stack.append(_.alloc, StackItem {
            kind: StackItemKind.table_item,
            inline_builder: InlineTextBuilder.init(_.alloc, _.options, parent_max),
            leading_line_breaks: leading_lb,
            trailing_line_breaks: trailing_lb,
            max_line_length: parent_max,
        });
    }

    pub fn openTableRow(*_): void ! HtmlToTextError {
        let tbl = _.top();
        tbl.current_row = TableRowData {};
    }

    pub fn closeTableRow(*_): void ! HtmlToTextError {
        const idx = _.stack.items.len - 1;
        try _.stack.items[idx].rows.append(_.alloc, _.stack.items[idx].current_row);
        _.stack.items[idx].current_row = TableRowData {};
    }

    pub fn openTableCell(*_, max_col_width: usize, colspan: usize, rowspan: usize): void ! HtmlToTextError {
        const w = if (max_col_width > 0) max_col_width else _.default_max_line_length;
        try _.stack.append(_.alloc, StackItem {
            kind: StackItemKind.table_cell_item,
            inline_builder: InlineTextBuilder.init(_.alloc, _.options, w),
            cell_colspan: if (colspan == 0) 1 else colspan,
            cell_rowspan: if (rowspan == 0) 1 else rowspan,
            max_line_length: w,
        });
    }

    pub fn closeTableCell(*_): void ! HtmlToTextError {
        if (_.stack.items.len <= 1) return;
        let cell = _.stack.pop().?;
        defer cell.deinit(_.alloc);
        try BlockTextBuilder.flushInlineItem(_.alloc, &cell);
        const cell_text = try _.alloc.dupe(u8, cell.raw_text.items);
        const idx = _.stack.items.len - 1;
        try _.stack.items[idx].current_row.cells.append(_.alloc, TableCellData {
            text: cell_text,
            colspan: cell.cell_colspan,
            rowspan: cell.cell_rowspan,
        });
    }

    pub fn closeTable(*_, row_spacing: usize, col_spacing: usize): void ! HtmlToTextError {
        if (_.stack.items.len <= 1) return;
        let tbl = _.stack.pop().?;
        defer tbl.deinit(_.alloc);
        const rendered = try tableToString(_.alloc, tbl.rows.items, row_spacing, col_spacing);
        defer _.alloc.free(rendered);
        try _.appendTextToTop(rendered, tbl.leading_line_breaks, tbl.trailing_line_breaks);
    }

    /// Finalize root stack item and return the resulting plain text string.
    pub fn buildString(*_): ([]u8) ! HtmlToTextError {
        try BlockTextBuilder.flushInlineItem(_.alloc, &_.stack.items[0]);
        return _.alloc.dupe(u8, _.stack.items[0].raw_text.items);
    }
}
