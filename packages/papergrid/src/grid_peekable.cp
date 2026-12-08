// Peekable grid renderer (`PeekableGrid`) with three specialized rendering paths:
//   1. `basic`       — fast path with no spans, margins, colors, justification, or offset overrides
//   2. `not_spanned` — full styling, colors, margins, justification, and border overrides without spans
//   3. `spanned`     — full column/row span rendering, split-line span-aware intersections,
//                      alignments, trim, line alignment, padding, margins, justification, and colors
//
// Ported from `papergrid/src/grid/peekable.rs`.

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
} from "./config_types.cp";
import { DimensionView } from "./dimension.cp";
import { VecRecords } from "./records.cp";
import { getLineWidth, isBlankLine, repeatChar, trimText, writeChar } from "./util.cp";

struct HIndent {
    pub left: usize = 0,
    pub right: usize = 0,
}

struct ColoredChar {
    pub data: u21 = ' ',
    pub color: ANSIStr? = null,
}

struct TextRenderCfg {
    pub alignment: AlignmentHorizontal,
    pub color: ANSIStr?,
    pub justification: ColoredChar,
    pub formatting: Formatting,
}

struct PrintCtx {
    pub records: *const VecRecords,
    pub cfg: *const SpannedConfig,
    pub dims: DimensionView,
    pub colors: ColorsView,
}

/// Full-featured grid renderer for `VecRecords` (random-access peekable records).
/// Mirrors `papergrid::grid::peekable::PeekableGrid`.
pub struct PeekableGrid {
    pub records: *const VecRecords,
    pub config: *const SpannedConfig,
    pub dimension: DimensionView,
    pub colors: ColorsView,

    /// Constructs a new `PeekableGrid`.
    pub static fn init(
        records: *const VecRecords,
        config: *const SpannedConfig,
        dimension: DimensionView,
        colors: ColorsView,
    ): PeekableGrid {
        return PeekableGrid {
            records: records,
            config: config,
            dimension: dimension,
            colors: colors,
        };
    }

    /// Returns a copy of this grid with a different `ColorsView`.
    pub fn withColors(colors: ColorsView): PeekableGrid {
        return PeekableGrid {
            records: _.records,
            config: _.config,
            dimension: _.dimension,
            colors: colors,
        };
    }

    /// Builds the rendered table into `out`.
    pub fn build(alloc: std.mem.Allocator, out: *std.ArrayList(u8)): !void {
        if (_.records.countColumns() == 0 || _.records.countRows() == 0) {
            return;
        }
        const ctx = PrintCtx {
            records: _.records,
            cfg: _.config,
            dims: _.dimension,
            colors: _.colors,
        };
        try printPeekableGrid(alloc, out, ctx);
    }

    /// Builds the rendered table into a newly allocated UTF-8 string slice.
    pub fn toString(alloc: std.mem.Allocator): ![]u8 {
        let buf: std.ArrayList(u8) = .empty;
        errdefer buf.deinit(alloc);
        try _.build(alloc, &buf);
        return try buf.toOwnedSlice(alloc);
    }
}

fn printPeekableGrid(alloc: std.mem.Allocator, out: *std.ArrayList(u8), ctx: PrintCtx): !void {
    const is_spanned = ctx.cfg.hasColumnSpans() || ctx.cfg.hasRowSpans();
    if (is_spanned) {
        try buildGridSpanned(alloc, out, ctx);
        return;
    }

    const is_basic = ctx.colors.isEmpty() &&
        !ctx.cfg.hasMargin() &&
        !ctx.cfg.hasBorderColors() &&
        !ctx.cfg.hasPaddingColor() &&
        !ctx.cfg.hasOffsetChars() &&
        !ctx.cfg.hasJustification();

    if (is_basic) {
        try buildGridBasic(alloc, out, ctx);
    } else {
        try buildGridNotSpanned(alloc, out, ctx);
    }
}

// ============================================================================
// Shared Alignment, Trim, Indent, and Margin Helpers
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

fn calculateHIndent(alignment: AlignmentHorizontal, width: usize, available: usize): HIndent {
    const diff = if (available > width) available - width else 0;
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

fn countEmptyLinesAtStart(records: *const VecRecords, pos: Position): usize {
    const total = records.countLines(pos);
    let count: usize = 0;
    let i: usize = 0;
    while (i < total) {
        if (isBlankLine(records.getLine(pos, i))) {
            count += 1;
            i += 1;
        } else {
            break;
        }
    }
    return count;
}

fn countEmptyLinesAtEnd(records: *const VecRecords, pos: Position): usize {
    const total = records.countLines(pos);
    let count: usize = 0;
    let i: usize = total;
    while (i > 0) {
        i -= 1;
        if (isBlankLine(records.getLine(pos, i))) {
            count += 1;
        } else {
            break;
        }
    }
    return count;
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

fn printTextColored(alloc: std.mem.Allocator, out: *std.ArrayList(u8), text: []const u8, color: ANSIStr?): !void {
    if (clr := color) {
        try clr.fmtWrapped(alloc, out, text);
    } else {
        try out.appendSlice(alloc, text);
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

fn printMarginVertical(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    indent: Indent,
    offset: Offset,
    color: ANSIStr?,
    line: usize,
    height: usize,
): !void {
    if (indent.size == 0) {
        return;
    }
    switch (offset) {
        .Start => |off| {
            const clamped = if (off < height) off else height;
            if (line >= clamped) {
                try printColoredIndent(alloc, out, indent.fill, indent.size, color);
            } else {
                try repeatChar(alloc, out, ' ', indent.size);
            }
        },
        .End => |off| {
            const clamped = if (off < height) off else height;
            const pos = height - clamped;
            if (line >= pos) {
                try repeatChar(alloc, out, ' ', indent.size);
            } else {
                try printColoredIndent(alloc, out, indent.fill, indent.size, color);
            }
        },
    }
}

fn printMarginLeft(alloc: std.mem.Allocator, out: *std.ArrayList(u8), cfg: *const SpannedConfig, line: usize, height: usize): !void {
    const indent = cfg.getMargin().left;
    const offset = cfg.getMarginOffset().left;
    const color = optBufToStr(cfg.getMarginColor().left);
    try printMarginVertical(alloc, out, indent, offset, color, line, height);
}

fn printMarginRight(alloc: std.mem.Allocator, out: *std.ArrayList(u8), cfg: *const SpannedConfig, line: usize, height: usize): !void {
    const indent = cfg.getMargin().right;
    const offset = cfg.getMarginOffset().right;
    const color = optBufToStr(cfg.getMarginColor().right);
    try printMarginVertical(alloc, out, indent, offset, color, line, height);
}

// ============================================================================
// Path 1: gridBasic (fast path: no spans, no margins, no colors, no overrides)
// ============================================================================

fn buildGridBasic(alloc: std.mem.Allocator, out: *std.ArrayList(u8), ctx: PrintCtx): !void {
    const shape = GridShape.init(ctx.records.countRows(), ctx.records.countColumns());
    let prev_empty_horizontal = false;

    let row: usize = 0;
    while (row < shape.count_rows) {
        defer row += 1;
        const count_lines = ctx.dims.getHeight(row);

        if (ctx.cfg.hasHorizontal(row, shape.count_rows)) {
            if (prev_empty_horizontal) {
                try out.append(alloc, '\n');
            }
            try printBasicSplitLine(alloc, out, ctx.cfg, ctx.dims, row, shape);
            if (count_lines > 0) {
                try out.append(alloc, '\n');
                prev_empty_horizontal = false;
            } else {
                prev_empty_horizontal = true;
            }
        } else if (count_lines > 0 && prev_empty_horizontal) {
            try out.append(alloc, '\n');
            prev_empty_horizontal = false;
        }

        let i: usize = 0;
        while (i < count_lines) {
            defer i += 1;
            try printBasicGridLine(alloc, out, ctx, row, i, shape);
            const is_last_line = i + 1 == count_lines;
            const is_last_row = row + 1 == shape.count_rows;
            if (!(is_last_line && is_last_row)) {
                try out.append(alloc, '\n');
            }
        }
    }

    if (ctx.cfg.hasHorizontal(shape.count_rows, shape.count_rows)) {
        try out.append(alloc, '\n');
        try printBasicSplitLine(alloc, out, ctx.cfg, ctx.dims, shape.count_rows, shape);
    }
}

fn printBasicGridLine(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    ctx: PrintCtx,
    row: usize,
    line: usize,
    shape: GridShape,
): !void {
    const height = ctx.dims.getHeight(row);
    let col: usize = 0;
    while (col < shape.count_cols) {
        defer col += 1;
        const pos = Position.init(row, col);
        try printBasicVerticalChar(alloc, out, ctx.cfg, pos, shape.count_cols);

        const width = ctx.dims.getWidth(col);
        try printBasicCellLine(alloc, out, ctx, width, height, pos, line);

        if (col + 1 == shape.count_cols) {
            try printBasicVerticalChar(alloc, out, ctx.cfg, Position.init(row, col + 1), shape.count_cols);
        }
    }
}

fn printBasicSplitLine(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    cfg: *const SpannedConfig,
    dims: DimensionView,
    row: usize,
    shape: GridShape,
): !void {
    try printBasicVerticalIntersection(alloc, out, cfg, Position.init(row, 0), shape);

    let col: usize = 0;
    while (col < shape.count_cols) {
        defer col += 1;
        const width = dims.getWidth(col);
        if (width > 0) {
            const pos = Position.init(row, col);
            const main_c = cfg.getHorizontal(pos, shape.count_rows) orelse ' ';
            try repeatChar(alloc, out, main_c, width);
        }
        try printBasicVerticalIntersection(alloc, out, cfg, Position.init(row, col + 1), shape);
    }
}

fn printBasicVerticalIntersection(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    cfg: *const SpannedConfig,
    pos: Position,
    shape: GridShape,
): !void {
    const intersection = cfg.getIntersection(pos, shape) orelse return;
    if (!cfg.hasVertical(pos.col, shape.count_cols)) {
        return;
    }
    try writeChar(alloc, out, intersection);
}

fn printBasicVerticalChar(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    cfg: *const SpannedConfig,
    pos: Position,
    count_columns: usize,
): !void {
    const symbol = cfg.getVertical(pos, count_columns) orelse return;
    try writeChar(alloc, out, symbol);
}

fn printBasicCellLine(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    ctx: PrintCtx,
    width: usize,
    height: usize,
    pos: Position,
    line: usize,
): !void {
    let cell_height = ctx.records.countLines(pos);
    const formatting = ctx.cfg.getFormatting(pos);
    if (formatting.vertical_trim) {
        const trimmed = countEmptyLinesAtStart(ctx.records, pos) + countEmptyLinesAtEnd(ctx.records, pos);
        cell_height = if (cell_height > trimmed) cell_height - trimmed else 0;
    }
    if (cell_height > height) {
        cell_height = height;
    }

    const pad = ctx.cfg.getPadding(pos);
    const alignment_v = ctx.cfg.getAlignmentVertical(pos);
    const indent = topIndent(pad, alignment_v, cell_height, height);
    if (indent > line) {
        try repeatChar(alloc, out, pad.top.fill, width);
        return;
    }

    let index = line - indent;
    if (cell_height <= index) {
        try repeatChar(alloc, out, pad.bottom.fill, width);
        return;
    }

    if (formatting.vertical_trim) {
        index += countEmptyLinesAtStart(ctx.records, pos);
        if (index >= ctx.records.countLines(pos)) {
            try repeatChar(alloc, out, pad.top.fill, width);
            return;
        }
    }

    try repeatChar(alloc, out, pad.left.fill, pad.left.size);

    const avail_w = if (width > pad.left.size + pad.right.size) width - pad.left.size - pad.right.size else 0;
    const alignment_h = ctx.cfg.getAlignmentHorizontal(pos);
    try printBasicLine(alloc, out, ctx.records, pos, index, avail_w, alignment_h, formatting);

    try repeatChar(alloc, out, pad.right.fill, pad.right.size);
}

fn printBasicLine(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    records: *const VecRecords,
    pos: Position,
    index: usize,
    available: usize,
    alignment: AlignmentHorizontal,
    formatting: Formatting,
): !void {
    const raw_line = records.getLine(pos, index);
    const line_text = if (formatting.horizontal_trim) trimText(raw_line) else raw_line;
    const line_width = if (formatting.horizontal_trim) getLineWidth(line_text) else records.getLineWidth(pos, index);

    if (formatting.allow_lines_alignment) {
        const ind = calculateHIndent(alignment, line_width, available);
        try repeatChar(alloc, out, ' ', ind.left);
        try out.appendSlice(alloc, line_text);
        try repeatChar(alloc, out, ' ', ind.right);
        return;
    }

    let cell_width: usize = 0;
    if (formatting.horizontal_trim) {
        const n = records.countLines(pos);
        let i: usize = 0;
        while (i < n) {
            defer i += 1;
            const w = getLineWidth(trimText(records.getLine(pos, i)));
            if (w > cell_width) {
                cell_width = w;
            }
        }
    } else {
        cell_width = records.getWidth(pos);
    }

    const ind = calculateHIndent(alignment, cell_width, available);
    try repeatChar(alloc, out, ' ', ind.left);
    try out.appendSlice(alloc, line_text);
    try repeatChar(alloc, out, ' ', ind.right);

    const rest_width = if (cell_width > line_width) cell_width - line_width else 0;
    try repeatChar(alloc, out, ' ', rest_width);
}

// ============================================================================
// Path 2: gridNotSpanned (full styling, margins, colors, overrides; no spans)
// ============================================================================

fn buildGridNotSpanned(alloc: std.mem.Allocator, out: *std.ArrayList(u8), ctx: PrintCtx): !void {
    const shape = GridShape.init(ctx.records.countRows(), ctx.records.countColumns());
    const tw = totalWidth(ctx.cfg, ctx.dims, shape.count_cols);
    const margin = ctx.cfg.getMargin();
    const tw_with_margin = tw + margin.left.size + margin.right.size;
    const th = totalHeight(ctx.cfg, ctx.dims, shape.count_rows);

    if (margin.top.size > 0) {
        try printMarginTop(alloc, out, ctx.cfg, tw_with_margin);
        try out.append(alloc, '\n');
    }

    let table_line: usize = 0;
    let prev_empty_horizontal = false;

    let row: usize = 0;
    while (row < shape.count_rows) {
        defer row += 1;
        const count_lines = ctx.dims.getHeight(row);

        if (ctx.cfg.hasHorizontal(row, shape.count_rows)) {
            if (prev_empty_horizontal) {
                try out.append(alloc, '\n');
            }
            try printMarginLeft(alloc, out, ctx.cfg, table_line, th);
            try printStyledSplitLine(alloc, out, ctx.cfg, ctx.dims, row, shape);
            try printMarginRight(alloc, out, ctx.cfg, table_line, th);

            if (count_lines > 0) {
                try out.append(alloc, '\n');
                prev_empty_horizontal = false;
            } else {
                prev_empty_horizontal = true;
            }
            table_line += 1;
        } else if (count_lines > 0 && prev_empty_horizontal) {
            try out.append(alloc, '\n');
            prev_empty_horizontal = false;
        }

        let i: usize = 0;
        while (i < count_lines) {
            defer i += 1;
            try printMarginLeft(alloc, out, ctx.cfg, table_line, th);

            let col: usize = 0;
            while (col < shape.count_cols) {
                defer col += 1;
                const pos = Position.init(row, col);
                try printStyledVerticalChar(alloc, out, ctx.cfg, pos, i, count_lines, shape.count_cols);

                const width = ctx.dims.getWidth(col);
                try printStyledCellLine(alloc, out, ctx, width, count_lines, pos, i);

                if (col + 1 == shape.count_cols) {
                    try printStyledVerticalChar(alloc, out, ctx.cfg, Position.init(row, col + 1), i, count_lines, shape.count_cols);
                }
            }

            try printMarginRight(alloc, out, ctx.cfg, table_line, th);

            const is_last_line = i + 1 == count_lines;
            const is_last_row = row + 1 == shape.count_rows;
            if (!(is_last_line && is_last_row)) {
                try out.append(alloc, '\n');
            }
            table_line += 1;
        }
    }

    if (ctx.cfg.hasHorizontal(shape.count_rows, shape.count_rows)) {
        try out.append(alloc, '\n');
        try printMarginLeft(alloc, out, ctx.cfg, table_line, th);
        try printStyledSplitLine(alloc, out, ctx.cfg, ctx.dims, shape.count_rows, shape);
        try printMarginRight(alloc, out, ctx.cfg, table_line, th);
    }

    if (margin.bottom.size > 0) {
        try out.append(alloc, '\n');
        try printMarginBottom(alloc, out, ctx.cfg, tw_with_margin);
    }
}

fn printStyledSplitLine(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    cfg: *const SpannedConfig,
    dims: DimensionView,
    row: usize,
    shape: GridShape,
): !void {
    let active = ActiveColor.init();
    try printStyledVerticalIntersection(alloc, out, cfg, Position.init(row, 0), shape, &active);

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
        try printStyledVerticalIntersection(alloc, out, cfg, Position.init(row, col + 1), shape, &active);
    }

    try finishAnsiColoring(alloc, out, &active);
}

fn printStyledVerticalIntersection(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    cfg: *const SpannedConfig,
    pos: Position,
    shape: GridShape,
    active: *ActiveColor,
): !void {
    const intersection = cfg.getIntersection(pos, shape) orelse return;
    if (!cfg.hasVertical(pos.col, shape.count_cols)) {
        return;
    }
    const clr = optBufToStr(cfg.getIntersectionColor(pos, shape));
    try prepareAnsiColoring(alloc, out, clr, active);
    try writeChar(alloc, out, intersection);
}

fn printStyledVerticalChar(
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

fn printStyledCellLine(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    ctx: PrintCtx,
    width: usize,
    height: usize,
    pos: Position,
    line: usize,
): !void {
    let cell_height = ctx.records.countLines(pos);
    const formatting = ctx.cfg.getFormatting(pos);
    if (formatting.vertical_trim) {
        const trimmed = countEmptyLinesAtStart(ctx.records, pos) + countEmptyLinesAtEnd(ctx.records, pos);
        cell_height = if (cell_height > trimmed) cell_height - trimmed else 0;
    }
    if (cell_height > height) {
        cell_height = height;
    }

    const pad = ctx.cfg.getPadding(pos);
    const pad_color = ctx.cfg.getPaddingColor(pos);
    const alignment_v = ctx.cfg.getAlignmentVertical(pos);
    const indent = topIndent(pad, alignment_v, cell_height, height);
    if (indent > line) {
        try printColoredIndent(alloc, out, pad.top.fill, width, optBufToStr(pad_color.top));
        return;
    }

    let index = line - indent;
    if (cell_height <= index) {
        try printColoredIndent(alloc, out, pad.bottom.fill, width, optBufToStr(pad_color.bottom));
        return;
    }

    if (formatting.vertical_trim) {
        index += countEmptyLinesAtStart(ctx.records, pos);
        if (index >= ctx.records.countLines(pos)) {
            try printColoredIndent(alloc, out, pad.top.fill, width, optBufToStr(pad_color.top));
            return;
        }
    }

    try printColoredIndent(alloc, out, pad.left.fill, pad.left.size, optBufToStr(pad_color.left));

    const avail_w = if (width > pad.left.size + pad.right.size) width - pad.left.size - pad.right.size else 0;
    const line_cfg = TextRenderCfg {
        alignment: ctx.cfg.getAlignmentHorizontal(pos),
        color: ctx.colors.getColor(pos),
        justification: ColoredChar {
            data: ctx.cfg.getJustification(pos),
            color: optBufToStr(ctx.cfg.getJustificationColor(pos)),
        },
        formatting: formatting,
    };

    try printStyledLine(alloc, out, ctx.records, pos, index, avail_w, line_cfg);
    try printColoredIndent(alloc, out, pad.right.fill, pad.right.size, optBufToStr(pad_color.right));
}

fn printStyledLine(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    records: *const VecRecords,
    pos: Position,
    index: usize,
    available: usize,
    text_cfg: TextRenderCfg,
): !void {
    const raw_line = records.getLine(pos, index);
    const line_text = if (text_cfg.formatting.horizontal_trim) trimText(raw_line) else raw_line;
    const line_width = if (text_cfg.formatting.horizontal_trim) getLineWidth(line_text) else records.getLineWidth(pos, index);

    if (text_cfg.formatting.allow_lines_alignment) {
        const ind = calculateHIndent(text_cfg.alignment, line_width, available);
        try printTextWithPad(alloc, out, line_text, text_cfg.color, text_cfg.justification, ind);
        return;
    }

    let cell_width: usize = 0;
    if (text_cfg.formatting.horizontal_trim) {
        const n = records.countLines(pos);
        let i: usize = 0;
        while (i < n) {
            defer i += 1;
            const w = getLineWidth(trimText(records.getLine(pos, i)));
            if (w > cell_width) {
                cell_width = w;
            }
        }
    } else {
        cell_width = records.getWidth(pos);
    }

    const ind = calculateHIndent(text_cfg.alignment, cell_width, available);
    try printTextWithPad(alloc, out, line_text, text_cfg.color, text_cfg.justification, ind);

    const rest_width = if (cell_width > line_width) cell_width - line_width else 0;
    try printColoredIndent(alloc, out, text_cfg.justification.data, rest_width, text_cfg.justification.color);
}

fn printTextWithPad(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    text: []const u8,
    text_color: ANSIStr?,
    space: ColoredChar,
    indent: HIndent,
): !void {
    try printColoredIndent(alloc, out, space.data, indent.left, space.color);
    try printTextColored(alloc, out, text, text_color);
    try printColoredIndent(alloc, out, space.data, indent.right, space.color);
}

// ============================================================================
// Path 3: gridSpanned (full column & row spans + all styling features)
// ============================================================================

fn rangeWidth(dims: DimensionView, start: usize, end: usize): usize {
    let w: usize = 0;
    let i: usize = start;
    while (i < end) {
        w += dims.getWidth(i);
        i += 1;
    }
    return w;
}

fn rangeHeight(dims: DimensionView, start: usize, end: usize): usize {
    let h: usize = 0;
    let i: usize = start;
    while (i < end) {
        h += dims.getHeight(i);
        i += 1;
    }
    return h;
}

fn countVerticalsRange(cfg: *const SpannedConfig, start: usize, end: usize, max_cols: usize): usize {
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

fn countHorizontalsRange(cfg: *const SpannedConfig, start: usize, end: usize, max_rows: usize): usize {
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

fn getCellWidth(cfg: *const SpannedConfig, dims: DimensionView, pos: Position, max_cols: usize): usize {
    if (span := cfg.getColumnSpan(pos)) {
        const end = if (pos.col + span <= max_cols) pos.col + span else max_cols;
        return rangeWidth(dims, pos.col, end) + countVerticalsRange(cfg, pos.col, end, max_cols);
    }
    return dims.getWidth(pos.col);
}

fn getCellHeight(cfg: *const SpannedConfig, dims: DimensionView, pos: Position, max_rows: usize): usize {
    if (span := cfg.getRowSpan(pos)) {
        const end = if (pos.row + span <= max_rows) pos.row + span else max_rows;
        return rangeHeight(dims, pos.row, end) + countHorizontalsRange(cfg, pos.row, end, max_rows);
    }
    return dims.getHeight(pos.row);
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

fn buildGridSpanned(alloc: std.mem.Allocator, out: *std.ArrayList(u8), ctx: PrintCtx): !void {
    const shape = GridShape.init(ctx.records.countRows(), ctx.records.countColumns());
    const tw = totalWidth(ctx.cfg, ctx.dims, shape.count_cols);
    const margin = ctx.cfg.getMargin();
    const tw_with_margin = tw + margin.left.size + margin.right.size;
    const th = totalHeight(ctx.cfg, ctx.dims, shape.count_rows);

    if (margin.top.size > 0) {
        try printMarginTop(alloc, out, ctx.cfg, tw_with_margin);
        try out.append(alloc, '\n');
    }

    let table_line: usize = 0;
    let prev_empty_horizontal = false;

    let row: usize = 0;
    while (row < shape.count_rows) {
        defer row += 1;
        const count_lines = ctx.dims.getHeight(row);

        if (ctx.cfg.hasHorizontal(row, shape.count_rows)) {
            if (prev_empty_horizontal) {
                try out.append(alloc, '\n');
            }
            try printMarginLeft(alloc, out, ctx.cfg, table_line, th);
            try printSplitLineSpanned(alloc, out, ctx, row, shape);
            try printMarginRight(alloc, out, ctx.cfg, table_line, th);

            if (count_lines > 0) {
                try out.append(alloc, '\n');
                prev_empty_horizontal = false;
            } else {
                prev_empty_horizontal = true;
            }
            table_line += 1;
        } else if (count_lines > 0 && prev_empty_horizontal) {
            try out.append(alloc, '\n');
            prev_empty_horizontal = false;
        }

        let i: usize = 0;
        while (i < count_lines) {
            defer i += 1;
            try printMarginLeft(alloc, out, ctx.cfg, table_line, th);

            let col: usize = 0;
            while (col < shape.count_cols) {
                defer col += 1;
                const pos = Position.init(row, col);

                if (ctx.cfg.isCellCoveredByBothSpans(pos)) {
                    if (col + 1 == shape.count_cols) {
                        try printStyledVerticalChar(alloc, out, ctx.cfg, Position.init(row, col + 1), i, count_lines, shape.count_cols);
                    }
                    continue;
                }

                if (ctx.cfg.isCellCoveredByColumnSpan(pos)) {
                    if (col + 1 == shape.count_cols) {
                        try printStyledVerticalChar(alloc, out, ctx.cfg, Position.init(row, col + 1), i, count_lines, shape.count_cols);
                    }
                    continue;
                }

                try printStyledVerticalChar(alloc, out, ctx.cfg, pos, i, count_lines, shape.count_cols);

                if (ctx.cfg.isCellCoveredByRowSpan(pos)) {
                    const original_row = closestVisibleRow(ctx.cfg, pos) orelse 0;
                    let skip_lines: usize = rangeHeight(ctx.dims, original_row, row);
                    let r_idx: usize = original_row + 1;
                    while (r_idx <= row) {
                        if (ctx.cfg.hasHorizontal(r_idx, shape.count_rows)) {
                            skip_lines += 1;
                        }
                        r_idx += 1;
                    }
                    const line_idx = i + skip_lines;
                    const orig_pos = Position.init(original_row, col);
                    const width = getCellWidth(ctx.cfg, ctx.dims, orig_pos, shape.count_cols);
                    const height = getCellHeight(ctx.cfg, ctx.dims, orig_pos, shape.count_rows);
                    try printStyledCellLine(alloc, out, ctx, width, height, orig_pos, line_idx);
                } else {
                    const width = getCellWidth(ctx.cfg, ctx.dims, pos, shape.count_cols);
                    const height = getCellHeight(ctx.cfg, ctx.dims, pos, shape.count_rows);
                    try printStyledCellLine(alloc, out, ctx, width, height, pos, i);
                }

                if (col + 1 == shape.count_cols) {
                    try printStyledVerticalChar(alloc, out, ctx.cfg, Position.init(row, col + 1), i, count_lines, shape.count_cols);
                }
            }

            try printMarginRight(alloc, out, ctx.cfg, table_line, th);

            const is_last_line = i + 1 == count_lines;
            const is_last_row = row + 1 == shape.count_rows;
            if (!(is_last_line && is_last_row)) {
                try out.append(alloc, '\n');
            }
            table_line += 1;
        }
    }

    if (ctx.cfg.hasHorizontal(shape.count_rows, shape.count_rows)) {
        try out.append(alloc, '\n');
        try printMarginLeft(alloc, out, ctx.cfg, table_line, th);
        try printStyledSplitLine(alloc, out, ctx.cfg, ctx.dims, shape.count_rows, shape);
        try printMarginRight(alloc, out, ctx.cfg, table_line, th);
    }

    if (margin.bottom.size > 0) {
        try out.append(alloc, '\n');
        try printMarginBottom(alloc, out, ctx.cfg, tw_with_margin);
    }
}

fn printSplitLineSpanned(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    ctx: PrintCtx,
    row: usize,
    shape: GridShape,
): !void {
    let active = ActiveColor.init();
    try printStyledVerticalIntersection(alloc, out, ctx.cfg, Position.init(row, 0), shape, &active);

    let col: usize = 0;
    while (col < shape.count_cols) {
        defer col += 1;
        const pos = Position.init(row, col);
        if (ctx.cfg.isCellCoveredByBothSpans(pos)) {
            continue;
        }

        if (ctx.cfg.isCellCoveredByRowSpan(pos)) {
            try prepareAnsiColoring(alloc, out, null, &active);

            const original_row = closestVisibleRow(ctx.cfg, pos) orelse 0;
            let skip_lines: usize = rangeHeight(ctx.dims, original_row, row);
            if (row > 0) {
                let r_idx: usize = original_row;
                while (r_idx < row - 1) {
                    if (ctx.cfg.hasHorizontal(r_idx + 1, shape.count_rows)) {
                        skip_lines += 1;
                    }
                    r_idx += 1;
                }
            }

            const orig_pos = Position.init(original_row, col);
            const height = getCellHeight(ctx.cfg, ctx.dims, orig_pos, shape.count_rows);
            const width = getCellWidth(ctx.cfg, ctx.dims, orig_pos, shape.count_cols);
            try printStyledCellLine(alloc, out, ctx, width, height, orig_pos, skip_lines);

            let right_col = col;
            if (cspan := ctx.cfg.getColumnSpan(orig_pos)) {
                if (cspan > 1) {
                    right_col += cspan - 1;
                }
            }
            try printStyledVerticalIntersection(alloc, out, ctx.cfg, Position.init(row, right_col + 1), shape, &active);
            continue;
        }

        const width = ctx.dims.getWidth(col);
        if (width > 0) {
            if (main_c := ctx.cfg.getHorizontal(pos, shape.count_rows)) {
                const clr = optBufToStr(ctx.cfg.getHorizontalColor(pos, shape.count_rows));
                try prepareAnsiColoring(alloc, out, clr, &active);
                try printHorizontalBorder(alloc, out, ctx.cfg, pos, width, main_c, active.current);
            } else {
                try repeatChar(alloc, out, ' ', width);
            }
        }

        try printStyledVerticalIntersection(alloc, out, ctx.cfg, Position.init(row, col + 1), shape, &active);
    }

    try finishAnsiColoring(alloc, out, &active);
}
