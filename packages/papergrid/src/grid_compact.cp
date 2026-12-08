// Compact grid renderer (`CompactGrid`).
// Ported from `papergrid/src/grid/compact.rs`.

const std = @import("std");
import { ActiveColor, ANSIStr, finishAnsiColoring, prepareAnsiColoring } from "./ansi.cp";
import { ColorsView } from "./colors.cp";
import { CompactConfig } from "./config_compact.cp";
import {
    AlignmentHorizontal,
    BordersAnsiStr,
    BordersChar,
    HorizontalLine,
    HorizontalLineAnsiStr,
    HorizontalLineChar,
    Indent,
    Position,
} from "./config_types.cp";
import { DimensionView } from "./dimension.cp";
import { IterRecords } from "./records.cp";
import { getLineWidth, repeatChar, StdLinesIter, writeChar } from "./util.cp";

/// An indent paired with an optional ANSI color.
struct ColoredIndent {
    pub space: Indent = Indent.zero(),
    pub color: ANSIStr? = null,

    pub static fn init(width: usize, c: u21, color: ANSIStr?): ColoredIndent {
        return ColoredIndent {
            space: Indent.init(width, c),
            color: color,
        };
    }

    pub static fn fromIndent(indent: Indent, color: ANSIStr): ColoredIndent {
        return ColoredIndent {
            space: indent,
            color: createOptColor(color),
        };
    }
}

struct SidesColoredIndent {
    pub left: ColoredIndent = ColoredIndent {},
    pub right: ColoredIndent = ColoredIndent {},
    pub top: ColoredIndent = ColoredIndent {},
    pub bottom: ColoredIndent = ColoredIndent {},
}

struct RowConfig {
    pub margin: SidesColoredIndent,
    pub pad: SidesColoredIndent,
    pub verticals: HorizontalLine(ColoredIndent),
    pub alignment: AlignmentHorizontal,
    pub dims: DimensionView,
    pub colors: ColorsView,
    pub count_columns: usize,

    pub static fn init(cfg: CompactConfig, dims: DimensionView, colors: ColorsView, count_columns: usize): RowConfig {
        const borders_chars = cfg.getBorders();
        const borders_colors = cfg.getBordersColor();
        return RowConfig {
            margin: createMargin(cfg),
            pad: createPadding(cfg),
            verticals: createVerticalBorders(borders_chars, borders_colors),
            alignment: cfg.getAlignmentHorizontal(),
            dims: dims,
            colors: colors,
            count_columns: count_columns,
        };
    }
}

struct HIndent {
    pub left: usize = 0,
    pub right: usize = 0,
}

/// Compact grid renderer for fast, single-line-per-row tables with borders, padding, margins, and colors.
/// Mirrors `papergrid::grid::compact::CompactGrid`.
pub struct CompactGrid {
    pub records: IterRecords,
    pub config: CompactConfig,
    pub dimension: DimensionView,
    pub colors: ColorsView,

    /// Constructs a new `CompactGrid`.
    pub static fn init(
        records: IterRecords,
        config: CompactConfig,
        dimension: DimensionView,
        colors: ColorsView,
    ): CompactGrid {
        return CompactGrid {
            records: records,
            config: config,
            dimension: dimension,
            colors: colors,
        };
    }

    /// Returns a copy of this `CompactGrid` with a new `ColorsView`.
    pub fn withColors(colors: ColorsView): CompactGrid {
        return CompactGrid {
            records: _.records,
            config: _.config,
            dimension: _.dimension,
            colors: colors,
        };
    }

    /// Renders the table into `out`.
    pub fn build(alloc: std.mem.Allocator, out: *std.ArrayList(u8)): !void {
        if (_.records.countColumns() == 0) {
            return;
        }
        try printCompactGrid(alloc, out, _.records, _.config, _.dimension, _.colors);
    }

    /// Renders the table into a newly allocated UTF-8 string slice.
    pub fn toString(alloc: std.mem.Allocator): ![]u8 {
        let buf: std.ArrayList(u8) = .empty;
        errdefer buf.deinit(alloc);
        try _.build(alloc, &buf);
        return try buf.toOwnedSlice(alloc);
    }
}

fn createOptColor(color: ANSIStr): ANSIStr? {
    if (color.isEmpty()) {
        return null;
    }
    return color;
}

fn createMargin(cfg: CompactConfig): SidesColoredIndent {
    const m = cfg.getMargin();
    const mc = cfg.getMarginColor();
    return SidesColoredIndent {
        left: ColoredIndent.fromIndent(m.left, mc.left),
        right: ColoredIndent.fromIndent(m.right, mc.right),
        top: ColoredIndent.fromIndent(m.top, mc.top),
        bottom: ColoredIndent.fromIndent(m.bottom, mc.bottom),
    };
}

fn createPadding(cfg: CompactConfig): SidesColoredIndent {
    const p = cfg.getPadding();
    const pc = cfg.getPaddingColor();
    return SidesColoredIndent {
        left: ColoredIndent.init(p.left.size, p.left.fill, createOptColor(pc.left)),
        right: ColoredIndent.init(p.right.size, p.right.fill, createOptColor(pc.right)),
        top: ColoredIndent.init(p.top.size, p.top.fill, createOptColor(pc.top)),
        bottom: ColoredIndent.init(p.bottom.size, p.bottom.fill, createOptColor(pc.bottom)),
    };
}

fn createVerticalBorders(borders: BordersChar, colors: BordersAnsiStr): HorizontalLine(ColoredIndent) {
    const intersect: ColoredIndent? = if (c := borders.vertical) ColoredIndent.init(0, c, colors.vertical) else null;
    const left: ColoredIndent? = if (c := borders.left) ColoredIndent.init(0, c, colors.left) else null;
    const right: ColoredIndent? = if (c := borders.right) ColoredIndent.init(0, c, colors.right) else null;
    return HorizontalLine(ColoredIndent).init(null, intersect, left, right);
}

fn createHorizontal(b: BordersChar): HorizontalLineChar {
    return HorizontalLineChar.init(b.horizontal, b.intersection, b.left_intersection, b.right_intersection);
}

fn createHorizontalTop(b: BordersChar): HorizontalLineChar {
    return HorizontalLineChar.init(b.top, b.top_intersection, b.top_left, b.top_right);
}

fn createHorizontalBottom(b: BordersChar): HorizontalLineChar {
    return HorizontalLineChar.init(b.bottom, b.bottom_intersection, b.bottom_left, b.bottom_right);
}

fn createHorizontalColors(b: BordersAnsiStr): HorizontalLineAnsiStr {
    return HorizontalLineAnsiStr.init(b.horizontal, b.intersection, b.left_intersection, b.right_intersection);
}

fn createHorizontalTopColors(b: BordersAnsiStr): HorizontalLineAnsiStr {
    return HorizontalLineAnsiStr.init(b.top, b.top_intersection, b.top_left, b.top_right);
}

fn createHorizontalBottomColors(b: BordersAnsiStr): HorizontalLineAnsiStr {
    return HorizontalLineAnsiStr.init(b.bottom, b.bottom_intersection, b.bottom_left, b.bottom_right);
}

fn totalColumnsWidth(dims: DimensionView, count_columns: usize): usize {
    let total: usize = 0;
    let i: usize = 0;
    while (i < count_columns) {
        defer i += 1;
        total += dims.getWidth(i);
    }
    return total;
}

fn countVerticals(cfg: CompactConfig, count_columns: usize): usize {
    if (count_columns == 0) {
        return 0;
    }
    const inner = count_columns - 1;
    const borders = cfg.getBorders();
    const v_count: usize = if (borders.hasVertical()) inner else 0;
    const l_count: usize = if (borders.hasLeft()) 1 else 0;
    const r_count: usize = if (borders.hasRight()) 1 else 0;
    return v_count + l_count + r_count;
}

fn totalWidth(cfg: CompactConfig, dims: DimensionView, count_columns: usize): usize {
    return totalColumnsWidth(dims, count_columns) + countVerticals(cfg, count_columns);
}

fn printCompactGrid(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    records: IterRecords,
    cfg: CompactConfig,
    dims: DimensionView,
    colors: ColorsView,
): !void {
    const count_columns = records.countColumns();
    if (count_columns == 0 || records.rows.len == 0) {
        return;
    }
    if (hint := records.hintCountRows()) {
        if (hint == 0) {
            return;
        }
    }

    const wtotal = totalWidth(cfg, dims, count_columns);
    const borders_chars = cfg.getBorders();
    const borders_colors = cfg.getBordersColor();

    const horizontal_borders = createHorizontal(borders_chars);
    const horizontal_colors = createHorizontalColors(borders_colors);
    const margin = createMargin(cfg);
    const rowcfg = RowConfig.init(cfg, dims, colors, count_columns);

    let new_line = false;

    if (margin.top.space.size > 0) {
        const width_total = wtotal + margin.left.space.size + margin.right.space.size;
        const indent = ColoredIndent.init(width_total, margin.top.space.fill, margin.top.color);
        try printIndentLines(alloc, out, indent, margin.top.space.size);
        new_line = true;
    }

    if (borders_chars.hasTop()) {
        if (new_line) {
            try out.append(alloc, '\n');
        }
        const top_b = createHorizontalTop(borders_chars);
        const top_c = createHorizontalTopColors(borders_colors);
        try printHorizontalLine(alloc, out, dims, top_b, top_c, margin, count_columns);
        new_line = true;
    }

    if (borders_chars.hasHorizontal()) {
        if (new_line) {
            try out.append(alloc, '\n');
        }
        try printGridRow(alloc, out, records.rows[0], 0, rowcfg);

        let r: usize = 1;
        while (r < records.rows.len) {
            try out.append(alloc, '\n');
            try printHorizontalLine(alloc, out, dims, horizontal_borders, horizontal_colors, margin, count_columns);
            try out.append(alloc, '\n');
            try printGridRow(alloc, out, records.rows[r], r, rowcfg);
            r += 1;
        }
    } else {
        if (new_line) {
            try out.append(alloc, '\n');
        }
        try printGridRow(alloc, out, records.rows[0], 0, rowcfg);

        let r: usize = 1;
        while (r < records.rows.len) {
            try out.append(alloc, '\n');
            try printGridRow(alloc, out, records.rows[r], r, rowcfg);
            r += 1;
        }
    }

    if (borders_chars.hasBottom()) {
        try out.append(alloc, '\n');
        const bot_b = createHorizontalBottom(borders_chars);
        const bot_c = createHorizontalBottomColors(borders_colors);
        try printHorizontalLine(alloc, out, dims, bot_b, bot_c, margin, count_columns);
    }

    if (cfg.getMargin().bottom.size > 0) {
        try out.append(alloc, '\n');
        const width_total = wtotal + margin.left.space.size + margin.right.space.size;
        const indent = ColoredIndent.init(width_total, margin.bottom.space.fill, margin.bottom.color);
        try printIndentLines(alloc, out, indent, margin.bottom.space.size);
    }
}

fn printHorizontalLine(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    dims: DimensionView,
    borders: HorizontalLineChar,
    borders_colors: HorizontalLineAnsiStr,
    margin: SidesColoredIndent,
    count_columns: usize,
): !void {
    try printIndent(alloc, out, margin.left);
    if (borders_colors.isEmpty()) {
        try printSplitLine(alloc, out, dims, borders, count_columns);
    } else {
        try printSplitLineColored(alloc, out, dims, borders, borders_colors, count_columns);
    }
    try printIndent(alloc, out, margin.right);
}

fn printGridRow(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    cells: []const []const u8,
    row_idx: usize,
    rowcfg: RowConfig,
): !void {
    let k: usize = 0;
    while (k < rowcfg.pad.top.space.size) {
        defer k += 1;
        * = k;
        try printIndent(alloc, out, rowcfg.margin.left);
        try printRowColumnsEmpty(alloc, out, rowcfg, rowcfg.pad.top.color);
        try printIndent(alloc, out, rowcfg.margin.right);
        try out.append(alloc, '\n');
    }

    try printIndent(alloc, out, rowcfg.margin.left);
    try printRowColumns(alloc, out, cells, row_idx, rowcfg);
    try printIndent(alloc, out, rowcfg.margin.right);

    let kb: usize = 0;
    while (kb < rowcfg.pad.bottom.space.size) {
        defer kb += 1;
        * = kb;
        try out.append(alloc, '\n');
        try printIndent(alloc, out, rowcfg.margin.left);
        try printRowColumnsEmpty(alloc, out, rowcfg, rowcfg.pad.bottom.color);
        try printIndent(alloc, out, rowcfg.margin.right);
    }
}

fn firstLineOf(text: []const u8): []const u8 {
    let it = StdLinesIter.init(text);
    return it.next() orelse "";
}

fn printRowColumns(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    cells: []const []const u8,
    row_idx: usize,
    rowcfg: RowConfig,
): !void {
    if (left := rowcfg.verticals.left) {
        try printCharColored(alloc, out, left.space.fill, left.color);
    }

    const first_raw = if (cells.len > 0) cells[0] else "";
    const first_line = firstLineOf(first_raw);
    const first_w = rowcfg.dims.getWidth(0);
    const first_clr = rowcfg.colors.getColor(Position.init(row_idx, 0));
    try printCell(alloc, out, first_line, first_clr, rowcfg.pad, rowcfg.alignment, first_w);

    if (sep := rowcfg.verticals.intersection) {
        let col: usize = 1;
        while (col < rowcfg.count_columns) {
            const raw = if (col < cells.len) cells[col] else "";
            const line = firstLineOf(raw);
            const w = rowcfg.dims.getWidth(col);
            const clr = rowcfg.colors.getColor(Position.init(row_idx, col));

            try printCharColored(alloc, out, sep.space.fill, sep.color);
            try printCell(alloc, out, line, clr, rowcfg.pad, rowcfg.alignment, w);
            col += 1;
        }
    } else {
        let col: usize = 1;
        while (col < rowcfg.count_columns) {
            const raw = if (col < cells.len) cells[col] else "";
            const line = firstLineOf(raw);
            const w = rowcfg.dims.getWidth(col);
            const clr = rowcfg.colors.getColor(Position.init(row_idx, col));

            try printCell(alloc, out, line, clr, rowcfg.pad, rowcfg.alignment, w);
            col += 1;
        }
    }

    if (right := rowcfg.verticals.right) {
        try printCharColored(alloc, out, right.space.fill, right.color);
    }
}

fn printRowColumnsEmpty(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    rowcfg: RowConfig,
    color: ANSIStr?,
): !void {
    if (left := rowcfg.verticals.left) {
        try printCharColored(alloc, out, left.space.fill, left.color);
    }

    const w0 = rowcfg.dims.getWidth(0);
    try printIndent(alloc, out, ColoredIndent.init(w0, ' ', color));

    if (sep := rowcfg.verticals.intersection) {
        let col: usize = 1;
        while (col < rowcfg.count_columns) {
            const w = rowcfg.dims.getWidth(col);
            try printCharColored(alloc, out, sep.space.fill, sep.color);
            try printIndent(alloc, out, ColoredIndent.init(w, ' ', color));
            col += 1;
        }
    } else {
        let col: usize = 1;
        while (col < rowcfg.count_columns) {
            const w = rowcfg.dims.getWidth(col);
            try printIndent(alloc, out, ColoredIndent.init(w, ' ', color));
            col += 1;
        }
    }

    if (right := rowcfg.verticals.right) {
        try printCharColored(alloc, out, right.space.fill, right.color);
    }
}

fn printCell(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    text: []const u8,
    color: ANSIStr?,
    padding: SidesColoredIndent,
    alignment: AlignmentHorizontal,
    width: usize,
): !void {
    const pad_sum = padding.left.space.size + padding.right.space.size;
    const available = if (width > pad_sum) width - pad_sum else 0;
    const text_width = getLineWidth(text);

    const indent = if (available > text_width)
        calculateHIndent(alignment, text_width, available)
    else
        HIndent { left: 0, right: 0 };

    try printIndent(alloc, out, padding.left);
    try repeatChar(alloc, out, ' ', indent.left);
    try printTextColored(alloc, out, text, color);
    try repeatChar(alloc, out, ' ', indent.right);
    try printIndent(alloc, out, padding.right);
}

fn printSplitLineColored(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    dimension: DimensionView,
    borders: HorizontalLineChar,
    borders_colors: HorizontalLineAnsiStr,
    count_columns: usize,
): !void {
    let active = ActiveColor.init();
    const chars_main = borders.main orelse ' ';

    if (c := borders.left) {
        if (clr := borders_colors.left) {
            try prepareAnsiColoring(alloc, out, clr, &active);
        }
        try writeChar(alloc, out, c);
    }

    const w0 = dimension.getWidth(0);
    if (w0 > 0) {
        if (clr := borders_colors.main) {
            try prepareAnsiColoring(alloc, out, clr, &active);
        }
        try repeatChar(alloc, out, chars_main, w0);
    }

    let col: usize = 1;
    while (col < count_columns) {
        if (c := borders.intersection) {
            if (clr := borders_colors.intersection) {
                try prepareAnsiColoring(alloc, out, clr, &active);
            }
            try writeChar(alloc, out, c);
        }

        const w = dimension.getWidth(col);
        if (w > 0) {
            if (clr := borders_colors.main) {
                try prepareAnsiColoring(alloc, out, clr, &active);
            }
            try repeatChar(alloc, out, chars_main, w);
        }
        col += 1;
    }

    if (c := borders.right) {
        if (clr := borders_colors.right) {
            try prepareAnsiColoring(alloc, out, clr, &active);
        }
        try writeChar(alloc, out, c);
    }

    try finishAnsiColoring(alloc, out, &active);
}

fn printSplitLine(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    dims: DimensionView,
    chars: HorizontalLineChar,
    count_columns: usize,
): !void {
    const chars_main = chars.main orelse ' ';

    if (c := chars.left) {
        try writeChar(alloc, out, c);
    }

    const w0 = dims.getWidth(0);
    if (w0 > 0) {
        try repeatChar(alloc, out, chars_main, w0);
    }

    let col: usize = 1;
    while (col < count_columns) {
        if (c := chars.intersection) {
            try writeChar(alloc, out, c);
        }
        const w = dims.getWidth(col);
        if (w > 0) {
            try repeatChar(alloc, out, chars_main, w);
        }
        col += 1;
    }

    if (c := chars.right) {
        try writeChar(alloc, out, c);
    }
}

fn printTextColored(alloc: std.mem.Allocator, out: *std.ArrayList(u8), text: []const u8, color: ANSIStr?): !void {
    if (clr := color) {
        try clr.fmtWrapped(alloc, out, text);
    } else {
        try out.appendSlice(alloc, text);
    }
}

fn calculateHIndent(alignment: AlignmentHorizontal, text_width: usize, available: usize): HIndent {
    const diff = if (available > text_width) available - text_width else 0;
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

fn printCharColored(alloc: std.mem.Allocator, out: *std.ArrayList(u8), c: u21, color: ANSIStr?): !void {
    if (clr := color) {
        try clr.fmtAnsiPrefix(alloc, out);
        try writeChar(alloc, out, c);
        try clr.fmtAnsiSuffix(alloc, out);
    } else {
        try writeChar(alloc, out, c);
    }
}

fn printIndentLines(alloc: std.mem.Allocator, out: *std.ArrayList(u8), indent: ColoredIndent, lines_count: usize): !void {
    if (lines_count == 0) {
        return;
    }
    try printIndent(alloc, out, indent);
    let i: usize = 1;
    while (i < lines_count) {
        try out.append(alloc, '\n');
        try printIndent(alloc, out, indent);
        i += 1;
    }
}

fn printIndent(alloc: std.mem.Allocator, out: *std.ArrayList(u8), indent: ColoredIndent): !void {
    if (indent.space.size == 0) {
        return;
    }
    if (clr := indent.color) {
        try clr.fmtAnsiPrefix(alloc, out);
        try repeatChar(alloc, out, indent.space.fill, indent.space.size);
        try clr.fmtAnsiSuffix(alloc, out);
    } else {
        try repeatChar(alloc, out, indent.space.fill, indent.space.size);
    }
}
