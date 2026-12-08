// Streaming iterable grid renderer (`IterGrid`).
// Supports both non-spanned (`printGridGeneral`) and spanned (`printGridSpanned`) tables
// with full borders, border colors, offset overrides, margins, padding, alignment,
// trim, line alignment, and justification.
//
// Ported from `papergrid/src/grid/iterable.rs`.

const std = @import("std");
import { ActiveColor, ANSIBuf, ANSIStr, finishAnsiColoring, prepareAnsiColoring } from "./ansi.cp";
import { ColorsView } from "./colors.cp";
import { GridShape, SpannedConfig } from "./config_spanned.cp";
import {
    AlignmentHorizontal,
    AlignmentVertical,
    Formatting,
    Indent,
    Offset,
    Position,
    SidesIndent,
    SidesOptAnsiBuf,
} from "./config_types.cp";
import { DimensionView } from "./dimension.cp";
import { IterRecords } from "./records.cp";
import {
    countEmptyLines,
    getLines,
    getLineWidth,
    LinesIter,
    repeatChar,
    textWidthWithTrim,
    trimText,
    writeChar,
} from "./util.cp";

struct GridCtx {
    pub cfg: *const SpannedConfig,
    pub dims: DimensionView,
    pub colors: ColorsView,
}

struct RowLine {
    pub row: usize,
    pub line: usize,

    pub static fn init(row: usize, line: usize): RowLine {
        return RowLine { row: row, line: line };
    }
}

struct RowHeightInfo {
    pub value: usize,
    pub total: usize?,

    pub static fn init(value: usize, total: usize?): RowHeightInfo {
        return RowHeightInfo { value: value, total: total };
    }
}

struct HIndent {
    pub left: usize = 0,
    pub right: usize = 0,
}

/// Streaming stateful line emitter for a single cell (supports row-spanned multi-row rendering).
/// Mirrors `papergrid::grid::iterable::Cell` + `LinesIter`.
struct IterCell {
    pub lines_iter: LinesIter,
    pub skip_leading: usize = 0,
    pub lines_emitted: usize = 0,
    pub cell_height: usize = 1,
    pub cell_width: usize = 0,
    pub width: usize = 0,
    pub top_indent: usize = 0,
    pub pad: SidesIndent,
    pub pad_color: SidesOptAnsiBuf,
    pub alignment_h: AlignmentHorizontal,
    pub formatting: Formatting,
    pub color: ANSIStr?,
    pub justification: u21,
    pub justification_color: ANSIStr?,
    pub current_line: usize = 0,
    pub rowspan: usize = 1,
    pub colspan: usize = 1,
    pub col: usize = 0,

    pub static fn init(
        text: []const u8,
        width: usize,
        height: usize,
        cfg: *const SpannedConfig,
        color: ANSIStr?,
        pos: Position,
        rowspan: usize,
        colspan: usize,
    ): IterCell {
        const formatting = cfg.getFormatting(pos);
        const empty_info = countEmptyLines(text);
        let cell_h = empty_info.total;
        let skip_lead: usize = 0;

        if (formatting.vertical_trim) {
            const trimmed = empty_info.at_start + empty_info.at_end;
            cell_h = if (cell_h > trimmed) cell_h - trimmed else 0;
            skip_lead = empty_info.at_start;
        }
        if (cell_h > height) {
            cell_h = height;
        }

        const pad = cfg.getPadding(pos);
        const pad_color = cfg.getPaddingColor(pos);
        const align_v = cfg.getAlignmentVertical(pos);
        const t_indent = topIndent(pad, align_v, cell_h, height);

        const c_width = if (formatting.allow_lines_alignment) 0 else textWidthWithTrim(text, formatting.horizontal_trim);

        let lines_it = getLines(text);
        let k: usize = 0;
        while (k < skip_lead) {
            defer k += 1;
            * = k;
            * = lines_it.next();
        }

        return IterCell {
            lines_iter: lines_it,
            skip_leading: skip_lead,
            lines_emitted: 0,
            cell_height: cell_h,
            cell_width: c_width,
            width: width,
            top_indent: t_indent,
            pad: pad,
            pad_color: pad_color,
            alignment_h: cfg.getAlignmentHorizontal(pos),
            formatting: formatting,
            color: color,
            justification: cfg.getJustification(pos),
            justification_color: optBufToStr(cfg.getJustificationColor(pos)),
            current_line: 0,
            rowspan: rowspan,
            colspan: colspan,
            col: pos.col,
        };
    }

    /// Emits the next rendered line of this cell into `out`.
    pub fn display(*_, alloc: std.mem.Allocator, out: *std.ArrayList(u8)): !void {
        const line_idx = _.current_line;
        _.current_line += 1;

        if (_.top_indent > line_idx) {
            try printColoredIndent(alloc, out, _.pad.top.fill, _.width, optBufToStr(_.pad_color.top));
            return;
        }

        const content_idx = line_idx - _.top_indent;
        if (content_idx >= _.cell_height) {
            try printColoredIndent(alloc, out, _.pad.bottom.fill, _.width, optBufToStr(_.pad_color.bottom));
            return;
        }

        const raw_line = _.lines_iter.next() orelse "";
        const line_text = if (_.formatting.horizontal_trim) trimText(raw_line) else raw_line;
        const line_width = getLineWidth(line_text);

        try printColoredIndent(alloc, out, _.pad.left.fill, _.pad.left.size, optBufToStr(_.pad_color.left));

        const pad_sum = _.pad.left.size + _.pad.right.size;
        const available = if (_.width > pad_sum) _.width - pad_sum else 0;

        if (_.formatting.allow_lines_alignment) {
            const ind = calculateHIndent(_.alignment_h, line_width, available);
            try printColoredIndent(alloc, out, _.justification, ind.left, _.justification_color);
            try printTextColored(alloc, out, line_text, _.color);
            try printColoredIndent(alloc, out, _.justification, ind.right, _.justification_color);
        } else {
            const cw = if (_.cell_width > line_width) _.cell_width else line_width;
            const ind = calculateHIndent(_.alignment_h, cw, available);
            try printColoredIndent(alloc, out, _.justification, ind.left, _.justification_color);
            try printTextColored(alloc, out, line_text, _.color);
            try printColoredIndent(alloc, out, _.justification, ind.right, _.justification_color);

            const rest_width = if (cw > line_width) cw - line_width else 0;
            try printColoredIndent(alloc, out, _.justification, rest_width, _.justification_color);
        }

        try printColoredIndent(alloc, out, _.pad.right.fill, _.pad.right.size, optBufToStr(_.pad_color.right));
    }
}

/// Streaming grid renderer over `IterRecords`.
/// Mirrors `papergrid::grid::iterable::IterGrid`.
pub struct IterGrid {
    pub records: IterRecords,
    pub config: *const SpannedConfig,
    pub dimension: DimensionView,
    pub colors: ColorsView,

    /// Constructs a new `IterGrid`.
    pub static fn init(
        records: IterRecords,
        config: *const SpannedConfig,
        dimension: DimensionView,
        colors: ColorsView,
    ): IterGrid {
        return IterGrid {
            records: records,
            config: config,
            dimension: dimension,
            colors: colors,
        };
    }

    /// Returns a copy of this grid with a different `ColorsView`.
    pub fn withColors(colors: ColorsView): IterGrid {
        return IterGrid {
            records: _.records,
            config: _.config,
            dimension: _.dimension,
            colors: colors,
        };
    }

    /// Builds the rendered table into `out`.
    pub fn build(alloc: std.mem.Allocator, out: *std.ArrayList(u8)): !void {
        if (_.records.countColumns() == 0 || _.records.rows.len == 0) {
            return;
        }
        const ctx = GridCtx {
            cfg: _.config,
            dims: _.dimension,
            colors: _.colors,
        };
        try printIterGrid(alloc, out, _.records, ctx);
    }

    /// Builds the rendered table into a newly allocated UTF-8 string slice.
    pub fn toString(alloc: std.mem.Allocator): ![]u8 {
        let buf: std.ArrayList(u8) = .empty;
        errdefer buf.deinit(alloc);
        try _.build(alloc, &buf);
        return try buf.toOwnedSlice(alloc);
    }
}

fn printIterGrid(alloc: std.mem.Allocator, out: *std.ArrayList(u8), records: IterRecords, ctx: GridCtx): !void {
    if (ctx.cfg.hasColumnSpans() || ctx.cfg.hasRowSpans()) {
        try printGridSpanned(alloc, out, records, ctx);
    } else {
        try printGridGeneral(alloc, out, records, ctx);
    }
}

// ============================================================================
// General (Non-Spanned) Streaming Path
// ============================================================================

fn printGridGeneral(alloc: std.mem.Allocator, out: *std.ArrayList(u8), records: IterRecords, ctx: GridCtx): !void {
    const count_columns = records.countColumns();
    if (count_columns == 0 || records.rows.len == 0) {
        return;
    }

    const tw = totalWidth(ctx.cfg, ctx.dims, count_columns);
    const margin = ctx.cfg.getMargin();
    const tw_with_margin = tw + margin.left.size + margin.right.size;

    const total_h: usize? = if (hint := records.hintCountRows()) totalHeight(ctx.cfg, ctx.dims, hint) else null;

    if (margin.top.size > 0) {
        try printMarginTop(alloc, out, ctx.cfg, tw_with_margin);
        try out.append(alloc, '\n');
    }

    let need_new_line = false;
    let line: usize = 0;
    let row: usize = 0;

    while (row < records.rows.len) {
        const columns = records.rows[row];
        const is_last_row = row + 1 == records.rows.len;

        const height = ctx.dims.getHeight(row);
        const count_rows = convertCountRows(row, is_last_row);
        const shape = GridShape.init(count_rows, count_columns);

        const has_horizontal = ctx.cfg.hasHorizontal(row, count_rows);
        if (need_new_line && (has_horizontal || height > 0)) {
            try out.append(alloc, '\n');
            need_new_line = false;
        }

        if (has_horizontal) {
            try printHorizontalLine(alloc, out, ctx, RowLine.init(row, line), shape, total_h);
            line += 1;
            if (height > 0) {
                try out.append(alloc, '\n');
            }
        }

        if (height == 1) {
            try printSingleLineColumns(alloc, out, columns, ctx, RowLine.init(row, line), total_h, count_columns);
        } else if (height > 1) {
            let cell_buf = try collectColumns(alloc, columns, ctx, row, height, count_columns);
            defer cell_buf.deinit(alloc);
            try printColumnsLines(alloc, out, cell_buf.items, ctx, RowLine.init(row, line), RowHeightInfo.init(height, total_h), count_columns);
        }

        if (has_horizontal || height > 0) {
            need_new_line = true;
        }

        line += height;
        row += 1;
    }

    if (row > 0) {
        if (ctx.cfg.hasHorizontal(row, row)) {
            try out.append(alloc, '\n');
            const shape = GridShape.init(row, count_columns);
            try printHorizontalLine(alloc, out, ctx, RowLine.init(row, line), shape, total_h);
        }
        if (margin.bottom.size > 0) {
            try out.append(alloc, '\n');
            try printMarginBottom(alloc, out, ctx.cfg, tw_with_margin);
        }
    }
}

fn printHorizontalLine(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    ctx: GridCtx,
    rline: RowLine,
    shape: GridShape,
    total_h: usize?,
): !void {
    try printMarginLeft(alloc, out, ctx.cfg, rline.line, total_h);
    try printSplitLine(alloc, out, ctx.cfg, ctx.dims, rline.row, shape);
    try printMarginRight(alloc, out, ctx.cfg, rline.line, total_h);
}

fn printSingleLineColumns(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    columns: []const []const u8,
    ctx: GridCtx,
    rline: RowLine,
    total_h: usize?,
    count_columns: usize,
): !void {
    try printMarginLeft(alloc, out, ctx.cfg, rline.line, total_h);

    let col: usize = 0;
    while (col < count_columns) {
        defer col += 1;
        const pos = Position.init(rline.row, col);
        try printVerticalChar(alloc, out, ctx.cfg, pos, 0, 1, count_columns);

        const text = if (col < columns.len) columns[col] else "";
        const width = ctx.dims.getWidth(col);
        const color = ctx.colors.getColor(pos);
        try printSingleLineColumn(alloc, out, text, width, ctx.cfg, color, pos);
    }

    try printVerticalChar(alloc, out, ctx.cfg, Position.init(rline.row, count_columns), 0, 1, count_columns);
    try printMarginRight(alloc, out, ctx.cfg, rline.line, total_h);
}

fn printSingleLineColumn(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    text: []const u8,
    width: usize,
    cfg: *const SpannedConfig,
    color: ANSIStr?,
    pos: Position,
): !void {
    let cell = IterCell.init(text, width, 1, cfg, color, pos, 1, 1);
    try cell.display(alloc, out);
}

fn collectColumns(
    alloc: std.mem.Allocator,
    columns: []const []const u8,
    ctx: GridCtx,
    row: usize,
    height: usize,
    count_columns: usize,
): !std.ArrayList(IterCell) {
    let list: std.ArrayList(IterCell) = .empty;
    errdefer list.deinit(alloc);
    try list.ensureTotalCapacity(alloc, count_columns);

    let col: usize = 0;
    while (col < count_columns) {
        defer col += 1;
        const pos = Position.init(row, col);
        const text = if (col < columns.len) columns[col] else "";
        const width = ctx.dims.getWidth(col);
        const color = ctx.colors.getColor(pos);
        try list.append(alloc, IterCell.init(text, width, height, ctx.cfg, color, pos, 1, 1));
    }

    return list;
}

fn printColumnsLines(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    cells: []IterCell,
    ctx: GridCtx,
    rline: RowLine,
    height: RowHeightInfo,
    count_columns: usize,
): !void {
    let i: usize = 0;
    while (i < height.value) {
        defer i += 1;
        const exact_line = rline.line + i;
        try printMarginLeft(alloc, out, ctx.cfg, exact_line, height.total);

        let col: usize = 0;
        while (col < cells.len) {
            defer col += 1;
            const pos = Position.init(rline.row, col);
            try printVerticalChar(alloc, out, ctx.cfg, pos, i, height.value, count_columns);
            try cells[col].display(alloc, out);
        }

        try printVerticalChar(alloc, out, ctx.cfg, Position.init(rline.row, count_columns), i, height.value, count_columns);
        try printMarginRight(alloc, out, ctx.cfg, exact_line, height.total);

        if (i + 1 != height.value) {
            try out.append(alloc, '\n');
        }
    }
}

// ============================================================================
// Spanned Streaming Path
// ============================================================================

fn cellOrderByCol(ctx: void, a: IterCell, b: IterCell): bool {
    * = ctx;
    return a.col < b.col;
}

fn findCellByCol(buf: []IterCell, col: usize): usize? {
    let i: usize = 0;
    while (i < buf.len) {
        defer i += 1;
        if (buf[i].col == col) {
            return i;
        }
    }
    return null;
}

fn printGridSpanned(alloc: std.mem.Allocator, out: *std.ArrayList(u8), records: IterRecords, ctx: GridCtx): !void {
    const count_columns = records.countColumns();
    if (count_columns == 0 || records.rows.len == 0) {
        return;
    }

    const tw = totalWidth(ctx.cfg, ctx.dims, count_columns);
    const margin = ctx.cfg.getMargin();
    const tw_with_margin = tw + margin.left.size + margin.right.size;

    const total_h: usize? = if (hint := records.hintCountRows()) totalHeight(ctx.cfg, ctx.dims, hint) else null;

    if (margin.top.size > 0) {
        try printMarginTop(alloc, out, ctx.cfg, tw_with_margin);
        try out.append(alloc, '\n');
    }

    let buf: std.ArrayList(IterCell) = .empty;
    defer buf.deinit(alloc);

    let need_new_line = false;
    let line: usize = 0;
    let row: usize = 0;

    while (row < records.rows.len) {
        const columns = records.rows[row];
        const is_last_row = row + 1 == records.rows.len;

        const height = ctx.dims.getHeight(row);
        const count_rows = convertCountRows(row, is_last_row);
        const shape = GridShape.init(count_rows, count_columns);

        const has_horizontal = ctx.cfg.hasHorizontal(row, count_rows);
        if (need_new_line && (has_horizontal || height > 0)) {
            try out.append(alloc, '\n');
            need_new_line = false;
        }

        if (has_horizontal) {
            try printMarginLeft(alloc, out, ctx.cfg, line, total_h);
            try printSplitLineSpanned(alloc, out, buf.items, ctx.cfg, ctx.dims, row, shape);
            try printMarginRight(alloc, out, ctx.cfg, line, total_h);

            line += 1;
            if (height > 0) {
                try out.append(alloc, '\n');
            }
        }

        try printSpannedColumns(
            alloc,
            out,
            columns,
            &buf,
            ctx,
            RowLine.init(row, line),
            RowHeightInfo.init(height, total_h),
            shape,
        );

        if (has_horizontal || height > 0) {
            need_new_line = true;
        }

        line += height;
        row += 1;
    }

    if (row > 0) {
        if (ctx.cfg.hasHorizontal(row, row)) {
            try out.append(alloc, '\n');
            const shape = GridShape.init(row, count_columns);
            try printHorizontalLine(alloc, out, ctx, RowLine.init(row, line), shape, total_h);
        }
        if (margin.bottom.size > 0) {
            try out.append(alloc, '\n');
            try printMarginBottom(alloc, out, ctx.cfg, tw_with_margin);
        }
    }
}

fn printSplitLineSpanned(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    buf: []IterCell,
    cfg: *const SpannedConfig,
    dims: DimensionView,
    row: usize,
    shape: GridShape,
): !void {
    let active = ActiveColor.init();
    try printVerticalIntersection(alloc, out, cfg, Position.init(row, 0), shape, &active);

    let col: usize = 0;
    while (col < shape.count_cols) {
        defer col += 1;
        const pos = Position.init(row, col);
        if (cfg.isCellCoveredByBothSpans(pos)) {
            continue;
        }

        let cur_col = col;
        if (cfg.isCellCoveredByRowSpan(pos)) {
            try prepareAnsiColoring(alloc, out, null, &active);
            if (idx := findCellByCol(buf, col)) {
                try buf[idx].display(alloc, out);
            }
            if (orig_row := closestVisibleRow(cfg, pos)) {
                if (cspan := cfg.getColumnSpan(Position.init(orig_row, col))) {
                    if (cspan > 1) {
                        cur_col += cspan - 1;
                    }
                }
            }
        } else {
            const width = dims.getWidth(col);
            if (width > 0) {
                if (main_c := cfg.getHorizontal(pos, shape.count_rows)) {
                    const clr = optBufToStr(cfg.getHorizontalColor(pos, shape.count_rows));
                    try prepareAnsiColoring(alloc, out, clr, &active);
                    try printHorizontalBorder(alloc, out, cfg, pos, width, main_c, active.current);
                } else {
                    try repeatChar(alloc, out, ' ', width);
                }
            }
        }

        try printVerticalIntersection(alloc, out, cfg, Position.init(row, cur_col + 1), shape, &active);
    }

    try finishAnsiColoring(alloc, out, &active);
}

fn printSpannedColumns(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    columns: []const []const u8,
    buf: *std.ArrayList(IterCell),
    ctx: GridCtx,
    rline: RowLine,
    height: RowHeightInfo,
    shape: GridShape,
): !void {
    if (height.value == 0) {
        let skip: usize = 0;
        let col: usize = 0;
        while (col < shape.count_cols) {
            defer col += 1;
            if (skip > 0) {
                skip -= 1;
                continue;
            }
            if (idx := findCellByCol(buf.items, col)) {
                skip = if (buf.items[idx].colspan > 0) buf.items[idx].colspan - 1 else 0;
                continue;
            }
            const pos = Position.init(rline.row, col);
            const rowspan = ctx.cfg.getRowSpan(pos) orelse 1;
            if (rowspan < 2) {
                continue;
            }
            const cell_h = rangeHeight(ctx.cfg, ctx.dims, rline.row, rline.row + rowspan, shape.count_rows);
            const colspan = ctx.cfg.getColumnSpan(pos) orelse 1;
            skip = if (colspan > 0) colspan - 1 else 0;
            const cell_w = if (colspan > 1)
                rangeWidth(ctx.cfg, ctx.dims, col, col + colspan, shape.count_cols)
            else
                ctx.dims.getWidth(col);
            const text = if (col < columns.len) columns[col] else "";
            const color = ctx.colors.getColor(pos);
            try buf.append(alloc, IterCell.init(text, cell_w, cell_h, ctx.cfg, color, pos, rowspan, colspan));
        }

        std.mem.sortUnstable(IterCell, buf.items, {}, cellOrderByCol);
        retainActiveCells(buf);
        return;
    }

    let skip: usize = 0;
    let col: usize = 0;
    while (col < shape.count_cols) {
        defer col += 1;
        if (skip > 0) {
            skip -= 1;
            continue;
        }
        if (idx := findCellByCol(buf.items, col)) {
            skip = if (buf.items[idx].colspan > 0) buf.items[idx].colspan - 1 else 0;
            continue;
        }
        const pos = Position.init(rline.row, col);
        const colspan = ctx.cfg.getColumnSpan(pos) orelse 1;
        skip = if (colspan > 0) colspan - 1 else 0;

        const cell_w = if (colspan > 1)
            rangeWidth(ctx.cfg, ctx.dims, col, col + colspan, shape.count_cols)
        else
            ctx.dims.getWidth(col);

        const rowspan = ctx.cfg.getRowSpan(pos) orelse 1;
        const cell_h = if (rowspan > 1)
            rangeHeight(ctx.cfg, ctx.dims, rline.row, rline.row + rowspan, shape.count_rows)
        else
            height.value;

        const text = if (col < columns.len) columns[col] else "";
        const color = ctx.colors.getColor(pos);
        try buf.append(alloc, IterCell.init(text, cell_w, cell_h, ctx.cfg, color, pos, rowspan, colspan));
    }

    std.mem.sortUnstable(IterCell, buf.items, {}, cellOrderByCol);

    let i: usize = 0;
    while (i < height.value) {
        defer i += 1;
        const exact_line = rline.line + i;
        try printMarginLeft(alloc, out, ctx.cfg, exact_line, height.total);

        let ci: usize = 0;
        while (ci < buf.items.len) {
            defer ci += 1;
            const pos = Position.init(rline.row, buf.items[ci].col);
            try printVerticalChar(alloc, out, ctx.cfg, pos, i, height.value, shape.count_cols);
            try buf.items[ci].display(alloc, out);
        }

        try printVerticalChar(alloc, out, ctx.cfg, Position.init(rline.row, shape.count_cols), i, height.value, shape.count_cols);
        try printMarginRight(alloc, out, ctx.cfg, exact_line, height.total);

        if (i + 1 != height.value) {
            try out.append(alloc, '\n');
        }
    }

    retainActiveCells(buf);
}

fn retainActiveCells(buf: *std.ArrayList(IterCell)) {
    let write_idx: usize = 0;
    let read_idx: usize = 0;
    while (read_idx < buf.items.len) {
        defer read_idx += 1;
        if (buf.items[read_idx].rowspan > 1) {
            buf.items[read_idx].rowspan -= 1;
            buf.items[write_idx] = buf.items[read_idx];
            write_idx += 1;
        }
    }
    buf.items.len = write_idx;
}

// ============================================================================
// Shared Border, Color, Alignment, and Margin Helpers for IterGrid
// ============================================================================

fn optBufToStr(opt: ANSIBuf?): ANSIStr? {
    if (b := opt) {
        if (b.isEmpty()) {
            return null;
        }
        return b.asRef();
    }
    return null;
}

fn printSplitLine(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    cfg: *const SpannedConfig,
    dims: DimensionView,
    row: usize,
    shape: GridShape,
): !void {
    let active = ActiveColor.init();
    try printVerticalIntersection(alloc, out, cfg, Position.init(row, 0), shape, &active);

    let col: usize = 0;
    while (col < shape.count_cols) {
        defer col += 1;
        const width = dims.getWidth(col);
        if (width > 0) {
            const pos = Position.init(row, col);
            if (main_c := cfg.getHorizontal(pos, shape.count_rows)) {
                const clr = optBufToStr(cfg.getHorizontalColor(pos, shape.count_rows));
                try prepareAnsiColoring(alloc, out, clr, &active);
                try printHorizontalBorder(alloc, out, cfg, pos, width, main_c, active.current);
            } else {
                try repeatChar(alloc, out, ' ', width);
            }
        }
        try printVerticalIntersection(alloc, out, cfg, Position.init(row, col + 1), shape, &active);
    }

    try finishAnsiColoring(alloc, out, &active);
}

fn printVerticalIntersection(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    cfg: *const SpannedConfig,
    pos: Position,
    shape: GridShape,
    active: *ActiveColor,
): !void {
    if (!cfg.hasVertical(pos.col, shape.count_cols)) {
        return;
    }
    const intersection = cfg.getIntersection(pos, shape) orelse return;
    const clr = optBufToStr(cfg.getIntersectionColor(pos, shape));
    try prepareAnsiColoring(alloc, out, clr, active);
    try writeChar(alloc, out, intersection);
}

fn printVerticalChar(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    cfg: *const SpannedConfig,
    pos: Position,
    line: usize,
    count_lines: usize,
    count_columns: usize,
): !void {
    const base_symbol = cfg.getVertical(pos, count_columns) orelse return;
    const symbol = cfg.lookupVerticalChar(pos, line, count_lines) orelse base_symbol;
    const base_clr = optBufToStr(cfg.getVerticalColor(pos, count_columns));
    const color = base_clr orelse optBufToStr(cfg.lookupVerticalColor(pos, line, count_lines));

    if (clr := color) {
        try clr.fmtAnsiPrefix(alloc, out);
        try writeChar(alloc, out, symbol);
        try clr.fmtAnsiSuffix(alloc, out);
    } else {
        try writeChar(alloc, out, symbol);
    }
}

fn printHorizontalBorder(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    cfg: *const SpannedConfig,
    pos: Position,
    width: usize,
    c: u21,
    used_color: ANSIStr?,
): !void {
    if (!cfg.isOverriddenHorizontal(pos)) {
        try repeatChar(alloc, out, c, width);
        return;
    }

    let i: usize = 0;
    while (i < width) {
        defer i += 1;
        const ch = cfg.lookupHorizontalChar(pos, i, width) orelse c;
        const ov_clr = optBufToStr(cfg.lookupHorizontalColor(pos, i, width));
        if (clr := ov_clr) {
            if (prev := used_color) {
                try prev.fmtAnsiSuffix(alloc, out);
                try clr.fmtAnsiPrefix(alloc, out);
                try writeChar(alloc, out, ch);
                try clr.fmtAnsiSuffix(alloc, out);
                try prev.fmtAnsiPrefix(alloc, out);
            } else {
                try clr.fmtAnsiPrefix(alloc, out);
                try writeChar(alloc, out, ch);
                try clr.fmtAnsiSuffix(alloc, out);
            }
        } else {
            try writeChar(alloc, out, ch);
        }
    }
}

fn printTextColored(alloc: std.mem.Allocator, out: *std.ArrayList(u8), text: []const u8, color: ANSIStr?): !void {
    if (clr := color) {
        try clr.fmtWrapped(alloc, out, text);
    } else {
        try out.appendSlice(alloc, text);
    }
}

fn printColoredIndent(alloc: std.mem.Allocator, out: *std.ArrayList(u8), c: u21, n: usize, color: ANSIStr?): !void {
    if (n == 0) {
        return;
    }
    if (clr := color) {
        try clr.fmtAnsiPrefix(alloc, out);
        try repeatChar(alloc, out, c, n);
        try clr.fmtAnsiSuffix(alloc, out);
    } else {
        try repeatChar(alloc, out, c, n);
    }
}

fn indentFromTop(alignment: AlignmentVertical, available: usize, real: usize): usize {
    if (real >= available) {
        return 0;
    }
    return switch (alignment) {
        .Top => 0,
        .Bottom => available - real,
        .Center => (available - real) / 2,
    };
}

fn topIndent(pad: SidesIndent, alignment: AlignmentVertical, cell_height: usize, available: usize): usize {
    const height = if (available > pad.top.size) available - pad.top.size else 0;
    const indent = indentFromTop(alignment, height, cell_height);
    return indent + pad.top.size;
}

fn calculateHIndent(alignment: AlignmentHorizontal, got: usize, max_w: usize): HIndent {
    const diff = if (max_w > got) max_w - got else 0;
    return switch (alignment) {
        .Left => HIndent { left: 0, right: diff },
        .Right => HIndent { left: diff, right: 0 },
        .Center => blk: {
            const left = diff / 2;
            const right = diff - left;
            break :blk HIndent { left: left, right: right };
        },
    };
}

fn printMarginTop(alloc: std.mem.Allocator, out: *std.ArrayList(u8), cfg: *const SpannedConfig, width: usize): !void {
    const indent = cfg.getMargin().top;
    const offset = cfg.getMarginOffset().top;
    const color = optBufToStr(cfg.getMarginColor().top);
    try printIndentLines(alloc, out, indent, offset, color, width);
}

fn printMarginBottom(alloc: std.mem.Allocator, out: *std.ArrayList(u8), cfg: *const SpannedConfig, width: usize): !void {
    const indent = cfg.getMargin().bottom;
    const offset = cfg.getMarginOffset().bottom;
    const color = optBufToStr(cfg.getMarginColor().bottom);
    try printIndentLines(alloc, out, indent, offset, color, width);
}

fn printMarginLeft(alloc: std.mem.Allocator, out: *std.ArrayList(u8), cfg: *const SpannedConfig, line: usize, height: usize?): !void {
    const indent = cfg.getMargin().left;
    const offset = cfg.getMarginOffset().left;
    const color = optBufToStr(cfg.getMarginColor().left);
    try printMarginVertical(alloc, out, indent, offset, color, line, height);
}

fn printMarginRight(alloc: std.mem.Allocator, out: *std.ArrayList(u8), cfg: *const SpannedConfig, line: usize, height: usize?): !void {
    const indent = cfg.getMargin().right;
    const offset = cfg.getMarginOffset().right;
    const color = optBufToStr(cfg.getMarginColor().right);
    try printMarginVertical(alloc, out, indent, offset, color, line, height);
}

fn printMarginVertical(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    indent: Indent,
    offset: Offset,
    color: ANSIStr?,
    line: usize,
    height: usize?,
): !void {
    if (indent.size == 0) {
        return;
    }
    switch (offset) {
        .Start => |off| {
            let clamped = off;
            if (h := height) {
                if (h < clamped) {
                    clamped = h;
                }
            }
            if (line >= clamped) {
                try printColoredIndent(alloc, out, indent.fill, indent.size, color);
            } else {
                try repeatChar(alloc, out, ' ', indent.size);
            }
        },
        .End => |off| {
            if (h := height) {
                const clamped = if (off < h) off else h;
                const pos = h - clamped;
                if (line >= pos) {
                    try repeatChar(alloc, out, ' ', indent.size);
                } else {
                    try printColoredIndent(alloc, out, indent.fill, indent.size, color);
                }
            } else {
                try printColoredIndent(alloc, out, indent.fill, indent.size, color);
            }
        },
    }
}

fn printIndentLines(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    indent: Indent,
    offset: Offset,
    color: ANSIStr?,
    width: usize,
): !void {
    if (indent.size == 0) {
        return;
    }
    let start_offset: usize = 0;
    let end_offset: usize = 0;
    switch (offset) {
        .Start => |s| {
            start_offset = if (s < width) s else width;
        },
        .End => |e| {
            end_offset = if (e < width) e else width;
        },
    }
    const indent_size = if (width > start_offset + end_offset) width - start_offset - end_offset else 0;

    let i: usize = 0;
    while (i < indent.size) {
        defer i += 1;
        if (start_offset > 0) {
            try repeatChar(alloc, out, ' ', start_offset);
        }
        if (indent_size > 0) {
            try printColoredIndent(alloc, out, indent.fill, indent_size, color);
        }
        if (end_offset > 0) {
            try repeatChar(alloc, out, ' ', end_offset);
        }
        if (i + 1 != indent.size) {
            try out.append(alloc, '\n');
        }
    }
}

fn rangeWidth(cfg: *const SpannedConfig, dims: DimensionView, start: usize, end: usize, max_cols: usize): usize {
    let w: usize = 0;
    let i: usize = start;
    while (i < end && i < max_cols) {
        w += dims.getWidth(i);
        i += 1;
    }
    return w + countVerticalsInRange(cfg, start, end, max_cols);
}

fn rangeHeight(cfg: *const SpannedConfig, dims: DimensionView, start: usize, end: usize, max_rows: usize): usize {
    let h: usize = 0;
    let i: usize = start;
    while (i < end) {
        h += dims.getHeight(i);
        i += 1;
    }
    return h + countHorizontalsInRange(cfg, start, end, max_rows);
}

fn countHorizontalsInRange(cfg: *const SpannedConfig, start: usize, end: usize, max_rows: usize): usize {
    if (end <= start + 1) {
        return 0;
    }
    let count: usize = 0;
    let i: usize = start + 1;
    while (i < end) {
        if (cfg.hasHorizontal(i, max_rows)) {
            count += 1;
        }
        i += 1;
    }
    return count;
}

fn countVerticalsInRange(cfg: *const SpannedConfig, start: usize, end: usize, max_cols: usize): usize {
    if (end <= start + 1) {
        return 0;
    }
    let count: usize = 0;
    let i: usize = start + 1;
    while (i < end) {
        if (cfg.hasVertical(i, max_cols)) {
            count += 1;
        }
        i += 1;
    }
    return count;
}

fn closestVisibleRow(cfg: *const SpannedConfig, pos: Position): usize? {
    let cur_row = pos.row;
    while (true) {
        if (cfg.isCellVisible(Position.init(cur_row, pos.col))) {
            return cur_row;
        }
        if (cur_row == 0) {
            return null;
        }
        cur_row -= 1;
    }
}

fn convertCountRows(row: usize, is_last: bool): usize {
    if (is_last) {
        return row + 1;
    }
    return row + 2;
}

fn totalWidth(cfg: *const SpannedConfig, dims: DimensionView, count_columns: usize): usize {
    let w: usize = 0;
    let i: usize = 0;
    while (i < count_columns) {
        defer i += 1;
        w += dims.getWidth(i);
    }
    return w + cfg.countVertical(count_columns);
}

fn totalHeight(cfg: *const SpannedConfig, dims: DimensionView, count_rows: usize): usize {
    let h: usize = 0;
    let i: usize = 0;
    while (i < count_rows) {
        defer i += 1;
        h += dims.getHeight(i);
    }
    return h + cfg.countHorizontal(count_rows);
}
