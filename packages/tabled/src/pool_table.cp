// PoolTable and TablePool for rendering irregular/jagged tables where each row
// can have a different number of cells, with full border, alignment, padding, and margin support.
// Ported from `tabled/src/tables/table_pool.rs`.

const std = @import("std");
import {
    AlignmentHorizontal,
    AlignmentVertical,
    BordersChar,
    Indent,
    SidesIndent,
    countLines,
    getLineAt,
    getLineWidth,
    getTextDimension,
    repeatChar,
    writeChar,
} from "../../papergrid/src/index.cp";
import { Alignment, Margin, Padding } from "./alignment.cp";
import { DimensionPriority, PoolTableDimension } from "./grid_config.cp";
import { Style } from "./style.cp";

/// A single row in a `PoolTable` containing owned cell strings.
pub struct PoolRow {
    pub cells: std.ArrayList([]u8) = .empty,

    pub static fn init(): PoolRow {
        return PoolRow {};
    }

    pub static fn fromSlices(alloc: std.mem.Allocator, items: []const []const u8): !PoolRow {
        let row = PoolRow {};
        errdefer row.deinit(alloc);
        for (s of items) {
            try row.cells.append(alloc, try unsafe { alloc.dupe(u8, s) });
        }
        return row;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (s of _.cells.items) {
            unsafe { alloc.free(s); }
        }
        _.cells.deinit(alloc);
    }

    pub fn push(*_, alloc: std.mem.Allocator, text: []const u8): !void {
        try _.cells.append(alloc, try unsafe { alloc.dupe(u8, text) });
    }

    pub fn len(): usize {
        return _.cells.items.len;
    }
}

/// Configuration for `PoolTable` layout and borders.
pub struct PoolTableConfig {
    pub borders: BordersChar = Style.ascii().borders,
    pub padding: SidesIndent = Padding.default().sides,
    pub margin: SidesIndent = Margin.zero().sides,
    pub alignment_h: AlignmentHorizontal = .Left,
    pub alignment_v: AlignmentVertical = .Top,
    pub width_priority: DimensionPriority = .First,
    pub height_priority: DimensionPriority = .First,
    pub min_width: usize = 0,

    pub static fn default(): PoolTableConfig {
        return PoolTableConfig {};
    }
}

/// A table renderer supporting rows with different numbers of columns (jagged/pool layout).
/// Automatically aligns outer edges and draws proper box-drawing intersections between adjacent rows
/// whose column boundaries do not match.
/// Mirrors `tabled::tables::PoolTable`.
pub struct PoolTable {
    pub rows: std.ArrayList(PoolRow) = .empty,
    pub cfg: PoolTableConfig = PoolTableConfig.default(),

    pub static fn empty(): PoolTable {
        return PoolTable {};
    }

    pub static fn fromRows(alloc: std.mem.Allocator, input_rows: []const []const []const u8): !PoolTable {
        let pt = PoolTable.empty();
        errdefer pt.deinit(alloc);
        for (r of input_rows) {
            try pt.pushRow(alloc, r);
        }
        return pt;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*r of _.rows.items) {
            r.deinit(alloc);
        }
        _.rows.deinit(alloc);
    }

    pub fn pushRow(*_, alloc: std.mem.Allocator, cells: []const []const u8): !void {
        try _.rows.append(alloc, try PoolRow.fromSlices(alloc, cells));
    }

    pub fn pushRowSingle(*_, alloc: std.mem.Allocator, text: []const u8): !void {
        const one: [1][]const u8 = [text];
        try _.pushRow(alloc, &one);
    }

    pub fn countRows(): usize {
        return _.rows.items.len;
    }

    pub fn isEmpty(): bool {
        return _.rows.items.len == 0;
    }

    pub fn withStyle(*_, style: Style): *PoolTable {
        _.cfg.borders = style.borders;
        return _;
    }

    pub fn withBorders(*_, borders: BordersChar): *PoolTable {
        _.cfg.borders = borders;
        return _;
    }

    pub fn withPadding(*_, pad: Padding): *PoolTable {
        _.cfg.padding = pad.sides;
        return _;
    }

    pub fn withMargin(*_, m: Margin): *PoolTable {
        _.cfg.margin = m.sides;
        return _;
    }

    pub fn withAlignment(*_, a: Alignment): *PoolTable {
        switch (a) {
            .Horizontal => |h| _.cfg.alignment_h = h,
            .Vertical => |v| _.cfg.alignment_v = v,
        }
        return _;
    }

    pub fn withWidthPriority(*_, p: DimensionPriority): *PoolTable {
        _.cfg.width_priority = p;
        return _;
    }

    pub fn withMinWidth(*_, w: usize): *PoolTable {
        _.cfg.min_width = w;
        return _;
    }

    /// Renders this `PoolTable` into an owned UTF-8 string.
    pub fn toString(alloc: std.mem.Allocator): ![]u8 {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(alloc);
        try _.fmt(alloc, &out);
        return try out.toOwnedSlice(alloc);
    }

    /// Writes the rendered `PoolTable` into `out`.
    pub fn fmt(alloc: std.mem.Allocator, out: *std.ArrayList(u8)): !void {
        if (_.rows.items.len == 0) return;

        const pad_h = _.cfg.padding.left.size + _.cfg.padding.right.size;
        const pad_v = _.cfg.padding.top.size + _.cfg.padding.bottom.size;
        const has_v_sep = _.cfg.borders.vertical != null;
        const has_left = _.cfg.borders.left != null;
        const has_right = _.cfg.borders.right != null;
        const has_top = _.cfg.borders.top != null;
        const has_bottom = _.cfg.borders.bottom != null;
        const has_hor = _.cfg.borders.horizontal != null;

        // Compute per-row cell widths and row heights
        let row_widths: std.ArrayList(std.ArrayList(usize)) = .empty;
        defer {
            for (*rw of row_widths.items) rw.deinit(alloc);
            row_widths.deinit(alloc);
        }
        let row_heights: std.ArrayList(usize) = .empty;
        defer row_heights.deinit(alloc);

        let max_inner_w: usize = _.cfg.min_width;

        for (r of _.rows.items) {
            let widths: std.ArrayList(usize) = .empty;
            errdefer widths.deinit(alloc);
            let rh: usize = @as(usize, 1) + pad_v;
            let total: usize = 0;

            for (cell of r.cells.items) {
                const dim = getTextDimension(cell);
                const cw = dim.max_width + pad_h;
                const ch = dim.count_lines + pad_v;
                try widths.append(alloc, cw);
                total += cw;
                if (ch > rh) rh = ch;
            }
            if (has_v_sep && r.cells.items.len > 1) {
                total += r.cells.items.len - 1;
            }
            if (total > max_inner_w) max_inner_w = total;

            try row_widths.append(alloc, widths);
            try row_heights.append(alloc, rh);
        }

        // Normalize every row to `max_inner_w`
        let r_idx: usize = 0;
        while (r_idx < row_widths.items.len) {
            defer r_idx += 1;
            const rw = &row_widths.items[r_idx];
            if (rw.items.len == 0) continue;
            let cur: usize = 0;
            for (w of rw.items) cur += w;
            if (has_v_sep && rw.items.len > 1) cur += rw.items.len - 1;

            if (cur < max_inner_w) {
                const extra = max_inner_w - cur;
                switch (_.cfg.width_priority) {
                    .First => rw.items[0] += extra,
                    .Last => rw.items[rw.items.len - 1] += extra,
                    .List => {
                        const base = extra / rw.items.len;
                        let rem = extra % rw.items.len;
                        let i: usize = 0;
                        while (i < rw.items.len) {
                            defer i += 1;
                            rw.items[i] += base;
                            if (rem > 0) {
                                rw.items[i] += 1;
                                rem -= 1;
                            }
                        }
                    },
                }
            }
        }

        const total_line_w = max_inner_w + (if (has_left) @as(usize, 1) else 0) + (if (has_right) @as(usize, 1) else 0);
        const m_left = _.cfg.margin.left;
        const m_right = _.cfg.margin.right;
        const m_top = _.cfg.margin.top;
        const m_bottom = _.cfg.margin.bottom;

        // Top margin
        let mt: usize = 0;
        while (mt < m_top.size) {
            defer mt += 1;
            try repeatChar(alloc, out, m_top.fill, m_left.size + total_line_w + m_right.size);
            try out.append(alloc, '\n');
        }

        let wrote_any_line = false;

        // Top border
        if (has_top) {
            try repeatChar(alloc, out, m_left.fill, m_left.size);
            try writePoolHorizontalBorder(
                alloc,
                out,
                _.cfg.borders,
                null,
                row_widths.items[0].items,
                max_inner_w,
                has_v_sep,
                .Top,
            );
            try repeatChar(alloc, out, m_right.fill, m_right.size);
            wrote_any_line = true;
        }

        // Data rows + intermediate horizontal borders
        let ri: usize = 0;
        while (ri < _.rows.items.len) {
            defer ri += 1;
            const row_data = &_.rows.items[ri];
            const widths = row_widths.items[ri].items;
            const rh = row_heights.items[ri];

            let line_i: usize = 0;
            while (line_i < rh) {
                defer line_i += 1;
                if (wrote_any_line) {
                    try out.append(alloc, '\n');
                }
                wrote_any_line = true;

                try repeatChar(alloc, out, m_left.fill, m_left.size);
                if (lc := _.cfg.borders.left) {
                    try writeChar(alloc, out, lc);
                }

                let ci: usize = 0;
                while (ci < row_data.cells.items.len) {
                    defer ci += 1;
                    if (ci > 0) {
                        if (vc := _.cfg.borders.vertical) {
                            try writeChar(alloc, out, vc);
                        }
                    }
                    const cell_txt = row_data.cells.items[ci];
                    const cell_w = widths[ci];
                    try writePoolCellLine(
                        alloc,
                        out,
                        cell_txt,
                        cell_w,
                        rh,
                        line_i,
                        _.cfg.padding,
                        _.cfg.alignment_h,
                        _.cfg.alignment_v,
                    );
                }

                if (row_data.cells.items.len == 0) {
                    try repeatChar(alloc, out, ' ', max_inner_w);
                }

                if (rc := _.cfg.borders.right) {
                    try writeChar(alloc, out, rc);
                }
                try repeatChar(alloc, out, m_right.fill, m_right.size);
            }

            // Inner horizontal separator between row ri and row ri+1
            if (ri + 1 < _.rows.items.len && has_hor) {
                if (wrote_any_line) {
                    try out.append(alloc, '\n');
                }
                wrote_any_line = true;
                try repeatChar(alloc, out, m_left.fill, m_left.size);
                try writePoolHorizontalBorder(
                    alloc,
                    out,
                    _.cfg.borders,
                    widths,
                    row_widths.items[ri + 1].items,
                    max_inner_w,
                    has_v_sep,
                    .Middle,
                );
                try repeatChar(alloc, out, m_right.fill, m_right.size);
            }
        }

        // Bottom border
        if (has_bottom) {
            if (wrote_any_line) {
                try out.append(alloc, '\n');
            }
            wrote_any_line = true;
            try repeatChar(alloc, out, m_left.fill, m_left.size);
            try writePoolHorizontalBorder(
                alloc,
                out,
                _.cfg.borders,
                row_widths.items[_.rows.items.len - 1].items,
                null,
                max_inner_w,
                has_v_sep,
                .Bottom,
            );
            try repeatChar(alloc, out, m_right.fill, m_right.size);
        }

        // Bottom margin
        let mb: usize = 0;
        while (mb < m_bottom.size) {
            defer mb += 1;
            try out.append(alloc, '\n');
            try repeatChar(alloc, out, m_bottom.fill, m_left.size + total_line_w + m_right.size);
        }
    }
}

enum PoolBorderPosition {
    Top,
    Middle,
    Bottom,
}

fn hasSplitAt(widths: ([]const usize)?, pos: usize, has_v_sep: bool): bool {
    if (!has_v_sep) return false;
    if (ws := widths) {
        if (ws.len <= 1) return false;
        let acc: usize = 0;
        let i: usize = 0;
        while (i + 1 < ws.len) {
            defer i += 1;
            acc += ws[i];
            if (acc == pos) return true;
            acc += 1; // vertical separator column
        }
    }
    return false;
}

fn writePoolHorizontalBorder(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    borders: BordersChar,
    above: ([]const usize)?,
    below: ([]const usize)?,
    inner_w: usize,
    has_v_sep: bool,
    pos_kind: PoolBorderPosition,
): !void {
    const main_ch: u21 = switch (pos_kind) {
        .Top => borders.top ?? ' ',
        .Middle => borders.horizontal ?? ' ',
        .Bottom => borders.bottom ?? ' ',
    };

    if (borders.left != null) {
        const left_ch: u21 = switch (pos_kind) {
            .Top => borders.top_left ?? main_ch,
            .Middle => borders.left_intersection ?? main_ch,
            .Bottom => borders.bottom_left ?? main_ch,
        };
        try writeChar(alloc, out, left_ch);
    }

    let x: usize = 0;
    while (x < inner_w) {
        defer x += 1;
        const up = hasSplitAt(above, x, has_v_sep);
        const down = hasSplitAt(below, x, has_v_sep);
        if (up && down) {
            try writeChar(alloc, out, borders.intersection ?? main_ch);
        } else if (up) {
            try writeChar(alloc, out, borders.bottom_intersection ?? main_ch);
        } else if (down) {
            try writeChar(alloc, out, borders.top_intersection ?? main_ch);
        } else {
            try writeChar(alloc, out, main_ch);
        }
    }

    if (borders.right != null) {
        const right_ch: u21 = switch (pos_kind) {
            .Top => borders.top_right ?? main_ch,
            .Middle => borders.right_intersection ?? main_ch,
            .Bottom => borders.bottom_right ?? main_ch,
        };
        try writeChar(alloc, out, right_ch);
    }
}

fn writePoolCellLine(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    cell_txt: []const u8,
    cell_w: usize,
    row_h: usize,
    line_i: usize,
    pad: SidesIndent,
    align_h: AlignmentHorizontal,
    align_v: AlignmentVertical,
): !void {
    const n_lines = countLines(cell_txt);
    const avail_h = if (row_h > pad.top.size + pad.bottom.size) row_h - pad.top.size - pad.bottom.size else 0;
    const v_off: usize = switch (align_v) {
        .Top => pad.top.size,
        .Bottom => pad.top.size + (if (avail_h > n_lines) avail_h - n_lines else 0),
        .Center => pad.top.size + (if (avail_h > n_lines) (avail_h - n_lines) / 2 else 0),
    };

    if (line_i < pad.top.size) {
        try repeatChar(alloc, out, pad.top.fill, cell_w);
        return;
    }
    if (line_i >= row_h - pad.bottom.size) {
        try repeatChar(alloc, out, pad.bottom.fill, cell_w);
        return;
    }

    try repeatChar(alloc, out, pad.left.fill, pad.left.size);
    const inner_w = if (cell_w > pad.left.size + pad.right.size) cell_w - pad.left.size - pad.right.size else 0;

    if (line_i >= v_off && line_i < v_off + n_lines) {
        const txt_line = getLineAt(cell_txt, line_i - v_off) ?? "";
        const lw = getLineWidth(txt_line);
        const rem = if (inner_w > lw) inner_w - lw else 0;
        const left_sp: usize = switch (align_h) {
            .Left => 0,
            .Right => rem,
            .Center => rem / 2,
        };
        const right_sp = rem - left_sp;
        try repeatChar(alloc, out, ' ', left_sp);
        try out.appendSlice(alloc, txt_line);
        try repeatChar(alloc, out, ' ', right_sp);
    } else {
        try repeatChar(alloc, out, ' ', inner_w);
    }

    try repeatChar(alloc, out, pad.right.fill, pad.right.size);
}

/// Alias for `PoolTable` matching upstream `TablePool`.
pub type TablePool = PoolTable;
