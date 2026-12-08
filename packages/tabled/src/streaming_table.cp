// PagedTable pagination, StreamingTableWriter incremental output, FixedWidthTable viewport fitter,
// and TableSnapshot state capture.

const std = @import("std");
import { copyStruct } from "./util.cp";
import {
    AlignmentHorizontal,
    BordersChar,
    Position,
    getLineWidth,
    repeatChar,
    writeChar,
} from "../../papergrid/src/index.cp";
import { Margin, Padding } from "./alignment.cp";
import { Builder } from "./builder.cp";
import { Panel } from "./layout_ext.cp";
import { Peaker } from "./peaker.cp";
import { Style } from "./style.cp";
import { Table, TableOption } from "./tables.cp";
import { Width, Wrap } from "./width.cp";
import { TableWidthBudget } from "./width_wrap_engine.cp";

/// Paginates a large `Table` into fixed-size pages, repeating the header row on every page
/// and optionally attaching a `Page X / Y` footer panel.
pub struct PagedTable {
    pub source: *const Table,
    pub rows_per_page: usize = 20,
    pub repeat_header: bool = true,
    pub show_page_footer: bool = true,
    pub style: Style = Style.modern(),

    pub static fn init(source: *const Table, rows_per_page: usize): PagedTable {
        return PagedTable {
            .source = source,
            .rows_per_page = if (rows_per_page == 0) 1 else rows_per_page,
        };
    }

    pub fn withStyle(s: Style): PagedTable {
        let copy = copyStruct(PagedTable, _);
        copy.style = s;
        return copy;
    }

    pub fn withRepeatHeader(on: bool): PagedTable {
        let copy = copyStruct(PagedTable, _);
        copy.repeat_header = on;
        return copy;
    }

    pub fn withPageFooter(on: bool): PagedTable {
        let copy = copyStruct(PagedTable, _);
        copy.show_page_footer = on;
        return copy;
    }

    /// Returns the total number of pages (at least 1 if the table has any rows).
    pub fn pageCount(): usize {
        const total_rows = _.source.countRows();
        if (total_rows == 0) return 0;
        const data_rows = if (_.repeat_header && total_rows > 0) total_rows - 1 else total_rows;
        if (data_rows == 0) return 1;
        return (data_rows + _.rows_per_page - 1) / _.rows_per_page;
    }

    /// Builds a standalone `Table` for 0-based `page_index`.
    pub fn buildPage(alloc: std.mem.Allocator, page_index: usize): !Table {
        const total_pages = _.pageCount();
        let b = Builder.new();
        defer b.deinit(alloc);

        if (total_pages == 0 || page_index >= total_pages) {
            return try Table.empty(alloc);
        }

        const n_cols = _.source.countColumns();
        const data_start_offset: usize = if (_.repeat_header) 1 else 0;

        if (_.repeat_header && _.source.countRows() > 0) {
            let hdr: std.ArrayList([]const u8) = .empty;
            defer hdr.deinit(alloc);
            let c: usize = 0;
            while (c < n_cols) {
                defer c += 1;
                try hdr.append(alloc, _.source.records.getText(Position.init(0, c)));
            }
            * = try b.pushRecord(alloc, hdr.items);
        }

        const row_lo = data_start_offset + page_index * _.rows_per_page;
        let row_hi = row_lo + _.rows_per_page;
        if (row_hi > _.source.countRows()) row_hi = _.source.countRows();

        let r = row_lo;
        while (r < row_hi) {
            defer r += 1;
            let row_cells: std.ArrayList([]const u8) = .empty;
            defer row_cells.deinit(alloc);
            let c: usize = 0;
            while (c < n_cols) {
                defer c += 1;
                try row_cells.append(alloc, _.source.records.getText(Position.init(r, c)));
            }
            * = try b.pushRecord(alloc, row_cells.items);
        }

        let tbl = try b.build(alloc);
        errdefer tbl.deinit(alloc);
        * = try tbl.withStyle(alloc, _.style);

        if (_.show_page_footer) {
            const footer_txt = try std.fmt.allocPrint(alloc, "Page {d} / {d}", .{ page_index + 1, total_pages });
            defer alloc.free(footer_txt);
            * = try tbl.withPanel(alloc, Panel.footer(footer_txt).alignHorizontal(.Right));
        }

        return tbl;
    }

    /// Renders 0-based `page_index` directly to an owned UTF-8 string.
    pub fn renderPage(alloc: std.mem.Allocator, page_index: usize): ![]u8 {
        let page = try _.buildPage(alloc, page_index);
        defer page.deinit(alloc);
        return try page.toString(alloc);
    }
}

/// Incremental row-by-row streaming table writer with fixed column widths.
/// Emits rows directly into an output `ArrayList(u8)` without retaining the full dataset in memory.
pub struct StreamingTableWriter {
    pub col_widths: std.ArrayList(usize) = .empty,
    pub borders: BordersChar = Style.ascii().borders,
    pub pad_left: usize = 1,
    pub pad_right: usize = 1,
    pub started: bool = false,
    pub rows_written: usize = 0,

    pub static fn init(alloc: std.mem.Allocator, widths: []const usize, style: Style): !StreamingTableWriter {
        let w = StreamingTableWriter {
            .borders = style.borders,
        };
        errdefer w.deinit(alloc);
        try w.col_widths.appendSlice(alloc, widths);
        return w;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.col_widths.deinit(alloc);
    }

    pub fn writeTopBorder(*_, alloc: std.mem.Allocator, out: *std.ArrayList(u8)): !void {
        if (_.borders.top == null) return;
        if (_.started) try out.append(alloc, '\n');
        _.started = true;
        try _.writeHLine(alloc, out, _.borders.top, _.borders.top_left, _.borders.top_right, _.borders.top_intersection);
    }

    pub fn writeSeparator(*_, alloc: std.mem.Allocator, out: *std.ArrayList(u8)): !void {
        const main_ch = _.borders.horizontal ?? _.borders.top;
        if (main_ch == null) return;
        if (_.started) try out.append(alloc, '\n');
        _.started = true;
        try _.writeHLine(alloc, out, main_ch, _.borders.left_intersection ?? _.borders.left, _.borders.right_intersection ?? _.borders.right, _.borders.intersection ?? _.borders.vertical);
    }

    pub fn writeRow(*_, alloc: std.mem.Allocator, out: *std.ArrayList(u8), cells: []const []const u8): !void {
        if (_.rows_written > 0 && _.borders.horizontal != null) {
            try _.writeSeparator(alloc, out);
        }
        if (_.started) try out.append(alloc, '\n');
        _.started = true;

        if (lc := _.borders.left) try writeChar(alloc, out, lc);
        let c: usize = 0;
        while (c < _.col_widths.items.len) {
            defer c += 1;
            if (c > 0) {
                if (vc := _.borders.vertical) try writeChar(alloc, out, vc);
            }
            try repeatChar(alloc, out, ' ', _.pad_left);
            const cell = if (c < cells.len) cells[c] else "";
            const cw = _.col_widths.items[c];
            const tw = getLineWidth(cell);
            if (tw <= cw) {
                try out.appendSlice(alloc, cell);
                try repeatChar(alloc, out, ' ', cw - tw);
            } else {
                const limit = if (cell.len > cw) cw else cell.len;
                try out.appendSlice(alloc, cell[0..limit]);
            }
            try repeatChar(alloc, out, ' ', _.pad_right);
        }
        if (rc := _.borders.right) try writeChar(alloc, out, rc);
        _.rows_written += 1;
    }

    pub fn finish(*_, alloc: std.mem.Allocator, out: *std.ArrayList(u8)): !void {
        if (_.borders.bottom == null) return;
        if (_.started) try out.append(alloc, '\n');
        _.started = true;
        try _.writeHLine(alloc, out, _.borders.bottom, _.borders.bottom_left, _.borders.bottom_right, _.borders.bottom_intersection);
    }

    fn writeHLine(
        alloc: std.mem.Allocator,
        out: *std.ArrayList(u8),
        main: u21?,
        left: u21?,
        right: u21?,
        inter: u21?,
    ): !void {
        const m = main ?? ' ';
        if (_.borders.left != null) try writeChar(alloc, out, left ?? m);
        let c: usize = 0;
        while (c < _.col_widths.items.len) {
            defer c += 1;
            if (c > 0 && _.borders.vertical != null) {
                try writeChar(alloc, out, inter ?? m);
            }
            try repeatChar(alloc, out, m, _.col_widths.items[c] + _.pad_left + _.pad_right);
        }
        if (_.borders.right != null) try writeChar(alloc, out, right ?? m);
    }
}

/// Fits a `Table` cleanly into a fixed terminal viewport width (`max_width`) by choosing
/// word-wrapping if feasible, or falling back to ellipsis truncation if too narrow.
pub struct FixedWidthTable {
    pub max_width: usize = 80,
    pub prefer_wrap: bool = true,
    pub keep_words: bool = true,
    pub truncate_suffix: []const u8 = "...",
    pub priority: Peaker = Peaker.max(true),

    pub static fn init(max_width: usize): FixedWidthTable {
        return FixedWidthTable { .max_width = max_width };
    }

    pub fn preferTruncate(suffix: []const u8): FixedWidthTable {
        let copy = copyStruct(FixedWidthTable, _);
        copy.prefer_wrap = false;
        copy.truncate_suffix = suffix;
        return copy;
    }

    pub fn apply(alloc: std.mem.Allocator, table: *Table): !void {
        const budget = try TableWidthBudget.analyze(alloc, table.records.asVecRecords(), table.cfg.asSpanned());
        if (budget.total_width <= _.max_width) return;

        if (_.prefer_wrap && budget.canFit(_.max_width)) {
            const w = Wrap.new(_.max_width).keepWords(_.keep_words).setPriority(_.priority);
            * = try table.withWidth(alloc, Width { .Wrap = w });
        } else {
            * = try table.withWidth(alloc, Width.truncateWithSuffix(_.max_width, _.truncate_suffix));
        }
    }
}

/// Immutable lightweight snapshot of a table's rendered text and geometry for regression testing.
pub struct TableSnapshot {
    pub rendered: []u8,
    pub count_rows: usize,
    pub count_cols: usize,
    pub width: usize,
    pub height: usize,

    pub static fn capture(alloc: std.mem.Allocator, table: *Table): !TableSnapshot {
        const txt = try table.toString(alloc);
        errdefer alloc.free(txt);
        const w = try table.totalWidth(alloc);
        const h = try table.totalHeight(alloc);
        return TableSnapshot {
            .rendered = txt,
            .count_rows = table.countRows(),
            .count_cols = table.countColumns(),
            .width = w,
            .height = h,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        alloc.free(_.rendered);
    }

    pub fn eql(other: TableSnapshot): bool {
        return _.count_rows == other.count_rows &&
            _.count_cols == other.count_cols &&
            std.mem.eql(u8, _.rendered, other.rendered);
    }
}
