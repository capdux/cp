// Advanced PoolTable layout engine: per-cell styling, colored rendering,
// nested horizontal/vertical pool composition, title/footer bands, wrapping, and truncation.
// Ported and extended from `tabled/src/tables/table_pool.rs`.

const std = @import("std");
import { ManagedVec } from "cap:col";

import {
    ANSIBuf,
    ANSIStr,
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
import { BorderColor, Color } from "./color.cp";
import { DimensionPriority } from "./grid_config.cp";
import { PoolRow, PoolTable, PoolTableConfig } from "./pool_table.cp";
import { Style } from "./style.cp";
import { BoxFamily, StylePreset } from "./style_extended.cp";
import { truncateMultiline, wrapText, copyStruct } from "./util.cp";

/// Per-cell styling override inside a `StyledPoolTable`.
pub struct PoolCellStyle {
    pub align_h: AlignmentHorizontal? = null,
    pub align_v: AlignmentVertical? = null,
    pub color: Color? = null,
    pub padding: SidesIndent? = null,

    pub static fn default(): PoolCellStyle {
        return PoolCellStyle {};
    }

    pub fn withAlignHorizontal(a: AlignmentHorizontal): PoolCellStyle {
        let copy = copyStruct(PoolCellStyle, _);
        copy.align_h = a;
        return copy;
    }

    pub fn withAlignVertical(a: AlignmentVertical): PoolCellStyle {
        let copy = copyStruct(PoolCellStyle, _);
        copy.align_v = a;
        return copy;
    }

    pub fn withColor(c: Color): PoolCellStyle {
        let copy = copyStruct(PoolCellStyle, _);
        copy.color = c;
        return copy;
    }

    pub fn withPadding(p: Padding): PoolCellStyle {
        let copy = copyStruct(PoolCellStyle, _);
        copy.padding = p.sides;
        return copy;
    }
}

/// A single styled cell inside a `StyledPoolRow`.
pub struct StyledPoolCell {
    pub text: []u8,
    pub style: PoolCellStyle = PoolCellStyle.default(),

    pub static fn init(alloc: std.mem.Allocator, text: []const u8): !StyledPoolCell {
        return StyledPoolCell {
            .text = try unsafe { alloc.dupe(u8, text) },
            .style = PoolCellStyle.default(),
        };
    }

    pub static fn initStyled(alloc: std.mem.Allocator, text: []const u8, st: PoolCellStyle): !StyledPoolCell {
        return StyledPoolCell {
            .text = try unsafe { alloc.dupe(u8, text) },
            .style = st,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.text); }
    }

    pub fn setText(*_, alloc: std.mem.Allocator, new_text: []const u8): !void {
        const dup = try unsafe { alloc.dupe(u8, new_text) };
        unsafe { alloc.free(_.text); }
        _.text = dup;
    }
}

/// A row of `StyledPoolCell`s with optional row-level alignment and color defaults.
pub struct StyledPoolRow {
    pub cells: std.ArrayList(StyledPoolCell) = .empty,
    pub row_color: Color? = null,
    pub row_align_h: AlignmentHorizontal? = null,
    pub row_align_v: AlignmentVertical? = null,
    pub min_height: usize = 1,

    pub static fn init(): StyledPoolRow {
        return StyledPoolRow {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*c of _.cells.items) c.deinit(alloc);
        _.cells.deinit(alloc);
    }

    pub fn push(*_, alloc: std.mem.Allocator, text: []const u8): !void {
        try _.cells.append(alloc, try StyledPoolCell.init(alloc, text));
    }

    pub fn pushStyled(*_, alloc: std.mem.Allocator, text: []const u8, st: PoolCellStyle): !void {
        try _.cells.append(alloc, try StyledPoolCell.initStyled(alloc, text, st));
    }

    pub fn len(): usize {
        return _.cells.items.len;
    }
}

/// Computed layout metrics for a `StyledPoolTable` prior to rendering.
pub struct PoolLayoutMetrics {
    pub row_widths: std.ArrayList(std.ArrayList(usize)) = .empty,
    pub row_heights: std.ArrayList(usize) = .empty,
    pub inner_width: usize = 0,
    pub total_width: usize = 0,
    pub total_height: usize = 0,

    pub static fn init(): PoolLayoutMetrics {
        return PoolLayoutMetrics {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*rw of _.row_widths.items) rw.deinit(alloc);
        _.row_widths.deinit(alloc);
        _.row_heights.deinit(alloc);
    }
}

/// Full-featured styled `PoolTable` supporting jagged rows, per-row/per-cell ANSI colors
/// and alignments, colored borders, title/footer banners, width wrapping/truncation, and
/// box-drawing intersection synthesis.
pub struct StyledPoolTable {
    pub rows: std.ArrayList(StyledPoolRow) = .empty,
    pub cfg: PoolTableConfig = PoolTableConfig.default(),
    pub border_color: Color? = null,
    pub box_family: BoxFamily = .Ascii,

    pub static fn empty(): StyledPoolTable {
        return StyledPoolTable {};
    }

    pub static fn fromPoolTable(alloc: std.mem.Allocator, pt: *const PoolTable): !StyledPoolTable {
        let spt = StyledPoolTable {
            .cfg = pt.cfg,
        };
        errdefer spt.deinit(alloc);
        for (r of pt.rows.items) {
            let sr = StyledPoolRow.init();
            errdefer sr.deinit(alloc);
            for (c of r.cells.items) {
                try sr.push(alloc, c);
            }
            try spt.rows.append(alloc, sr);
        }
        return spt;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*r of _.rows.items) r.deinit(alloc);
        _.rows.deinit(alloc);
    }

    pub fn countRows(): usize {
        return _.rows.items.len;
    }

    pub fn isEmpty(): bool {
        return _.rows.items.len == 0;
    }

    pub fn pushRow(*_, alloc: std.mem.Allocator, cells: []const []const u8): !*StyledPoolTable {
        let sr = StyledPoolRow.init();
        errdefer sr.deinit(alloc);
        for (c of cells) {
            try sr.push(alloc, c);
        }
        try _.rows.append(alloc, sr);
        return _;
    }

    pub fn pushBanner(*_, alloc: std.mem.Allocator, text: []const u8, align_h: AlignmentHorizontal, clr: Color?): !*StyledPoolTable {
        let sr = StyledPoolRow.init();
        errdefer sr.deinit(alloc);
        let st = PoolCellStyle.default().withAlignHorizontal(align_h);
        if (c := clr) st = st.withColor(c);
        try sr.pushStyled(alloc, text, st);
        try _.rows.append(alloc, sr);
        return _;
    }

    pub fn insertTitle(*_, alloc: std.mem.Allocator, text: []const u8, clr: Color?): !*StyledPoolTable {
        let sr = StyledPoolRow.init();
        errdefer sr.deinit(alloc);
        let st = PoolCellStyle.default().withAlignHorizontal(.Center);
        if (c := clr) st = st.withColor(c);
        try sr.pushStyled(alloc, text, st);
        try _.rows.insert(alloc, 0, sr);
        return _;
    }

    pub fn pushFooter(*_, alloc: std.mem.Allocator, text: []const u8, clr: Color?): !*StyledPoolTable {
        return try _.pushBanner(alloc, text, .Center, clr);
    }

    pub fn withStyle(*_, style: Style): *StyledPoolTable {
        _.cfg.borders = style.borders;
        return _;
    }

    pub fn withPreset(*_, preset: StylePreset): *StyledPoolTable {
        _.cfg.borders = preset.toStyle().borders;
        return _;
    }

    pub fn withBoxFamily(*_, family: BoxFamily): *StyledPoolTable {
        _.box_family = family;
        _.cfg.borders = family.toStyle().borders;
        return _;
    }

    pub fn withBorderColor(*_, clr: Color): *StyledPoolTable {
        _.border_color = clr;
        return _;
    }

    pub fn withPadding(*_, p: Padding): *StyledPoolTable {
        _.cfg.padding = p.sides;
        return _;
    }

    pub fn withMargin(*_, m: Margin): *StyledPoolTable {
        _.cfg.margin = m.sides;
        return _;
    }

    pub fn withAlignment(*_, a: Alignment): *StyledPoolTable {
        switch (a) {
            .Horizontal => |h| _.cfg.alignment_h = h,
            .Vertical => |v| _.cfg.alignment_v = v,
        }
        return _;
    }

    pub fn withWidthPriority(*_, p: DimensionPriority): *StyledPoolTable {
        _.cfg.width_priority = p;
        return _;
    }

    pub fn withMinWidth(*_, w: usize): *StyledPoolTable {
        _.cfg.min_width = w;
        return _;
    }

    pub fn setRowColor(*_, row_idx: usize, clr: Color): *StyledPoolTable {
        if (row_idx < _.rows.items.len) {
            _.rows.items[row_idx].row_color = clr;
        }
        return _;
    }

    pub fn setRowAlignment(*_, row_idx: usize, a: AlignmentHorizontal): *StyledPoolTable {
        if (row_idx < _.rows.items.len) {
            _.rows.items[row_idx].row_align_h = a;
        }
        return _;
    }

    pub fn setCellColor(*_, row_idx: usize, col_idx: usize, clr: Color): *StyledPoolTable {
        if (row_idx < _.rows.items.len && col_idx < _.rows.items[row_idx].cells.items.len) {
            _.rows.items[row_idx].cells.items[col_idx].style.color = clr;
        }
        return _;
    }

    pub fn setCellAlignment(*_, row_idx: usize, col_idx: usize, a: AlignmentHorizontal): *StyledPoolTable {
        if (row_idx < _.rows.items.len && col_idx < _.rows.items[row_idx].cells.items.len) {
            _.rows.items[row_idx].cells.items[col_idx].style.align_h = a;
        }
        return _;
    }

    /// Appends all rows from `other` vertically below this `StyledPoolTable`.
    pub fn concatVertical(*_, alloc: std.mem.Allocator, other: *const StyledPoolTable): !*StyledPoolTable {
        for (r of other.rows.items) {
            let sr = StyledPoolRow.init();
            errdefer sr.deinit(alloc);
            sr.row_color = r.row_color;
            sr.row_align_h = r.row_align_h;
            sr.row_align_v = r.row_align_v;
            sr.min_height = r.min_height;
            for (c of r.cells.items) {
                try sr.pushStyled(alloc, c.text, c.style);
            }
            try _.rows.append(alloc, sr);
        }
        return _;
    }

    /// Wraps every cell wider than `max_cell_w` display columns.
    pub fn wrapCells(*_, alloc: std.mem.Allocator, max_cell_w: usize, keep_words: bool): !*StyledPoolTable {
        for (*r of _.rows.items) {
            for (*c of r.cells.items) {
                const wrapped = try wrapText(alloc, c.text, max_cell_w, keep_words);
                defer { unsafe { alloc.free(wrapped); } }
                try c.setText(alloc, wrapped);
            }
        }
        return _;
    }

    /// Truncates every cell wider than `max_cell_w` display columns with `suffix`.
    pub fn truncateCells(*_, alloc: std.mem.Allocator, max_cell_w: usize, suffix: []const u8): !*StyledPoolTable {
        for (*r of _.rows.items) {
            for (*c of r.cells.items) {
                const cut = try truncateMultiline(alloc, c.text, max_cell_w, suffix, null);
                defer { unsafe { alloc.free(cut); } }
                try c.setText(alloc, cut);
            }
        }
        return _;
    }

    /// Computes full layout metrics without emitting output.
    pub fn computeLayout(alloc: std.mem.Allocator): !PoolLayoutMetrics {
        let m = PoolLayoutMetrics.init();
        errdefer m.deinit(alloc);
        if (_.rows.items.len == 0) return m;

        const has_v_sep = _.cfg.borders.vertical != null;
        const has_left = _.cfg.borders.left != null;
        const has_right = _.cfg.borders.right != null;
        const has_top = _.cfg.borders.top != null;
        const has_bottom = _.cfg.borders.bottom != null;
        const has_hor = _.cfg.borders.horizontal != null;

        let max_inner_w: usize = _.cfg.min_width;

        for (r of _.rows.items) {
            let widths = ManagedVec<usize>.init(alloc);
            let rh: usize = r.min_height;
            let row_total: usize = 0;

            for (c of r.cells.items) {
                const pad = c.style.padding ?? _.cfg.padding;
                const pad_h = pad.left.size + pad.right.size;
                const pad_v = pad.top.size + pad.bottom.size;
                const dim = getTextDimension(c.text);
                const cw = dim.max_width + pad_h;
                const ch = dim.count_lines + pad_v;
                try widths.push(cw);
                row_total += cw;
                if (ch > rh) rh = ch;
            }

            if (has_v_sep && r.cells.items.len > 1) {
                row_total += r.cells.items.len - 1;
            }
            if (row_total > max_inner_w) max_inner_w = row_total;

            try m.row_widths.append(alloc, widths);
            try m.row_heights.append(alloc, rh);
        }

        // Distribute extra width on narrower rows
        let ri: usize = 0;
        while (ri < m.row_widths.items.len) {
            defer ri += 1;
            const rw = &m.row_widths.items[ri];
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

        m.inner_width = max_inner_w;
        m.total_width = max_inner_w +
            (if (has_left) @as(usize, 1) else 0) +
            (if (has_right) @as(usize, 1) else 0) +
            _.cfg.margin.left.size + _.cfg.margin.right.size;

        let h_sum: usize = _.cfg.margin.top.size + _.cfg.margin.bottom.size;
        if (has_top) h_sum += 1;
        if (has_bottom) h_sum += 1;
        if (has_hor && _.rows.items.len > 1) h_sum += _.rows.items.len - 1;
        for (rh of m.row_heights.items) h_sum += rh;
        m.total_height = h_sum;
        return m;
    }

    /// Renders this `StyledPoolTable` into an owned UTF-8 string.
    pub fn toString(alloc: std.mem.Allocator): ![]u8 {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(alloc);
        try _.fmt(alloc, &out);
        return try out.toOwnedSlice(alloc);
    }

    /// Writes the rendered `StyledPoolTable` into `out`.
    pub fn fmt(alloc: std.mem.Allocator, out: *std.ArrayList(u8)): !void {
        if (_.rows.items.len == 0) return;

        let layout = try _.computeLayout(alloc);
        defer layout.deinit(alloc);

        const has_v_sep = _.cfg.borders.vertical != null;
        const has_left = _.cfg.borders.left != null;
        const has_right = _.cfg.borders.right != null;
        const has_top = _.cfg.borders.top != null;
        const has_bottom = _.cfg.borders.bottom != null;
        const has_hor = _.cfg.borders.horizontal != null;

        const m_left = _.cfg.margin.left;
        const m_right = _.cfg.margin.right;
        const m_top = _.cfg.margin.top;
        const m_bottom = _.cfg.margin.bottom;
        const line_w = layout.inner_width + (if (has_left) @as(usize, 1) else 0) + (if (has_right) @as(usize, 1) else 0);

        let mt: usize = 0;
        while (mt < m_top.size) {
            defer mt += 1;
            try repeatChar(alloc, out, m_top.fill, m_left.size + line_w + m_right.size);
            try out.append(alloc, '\n');
        }

        let wrote_any = false;

        if (has_top) {
            try repeatChar(alloc, out, m_left.fill, m_left.size);
            try writeStyledPoolBorder(alloc, out, _.cfg.borders, _.border_color, null, layout.row_widths.items[0].items, layout.inner_width, has_v_sep, 0);
            try repeatChar(alloc, out, m_right.fill, m_right.size);
            wrote_any = true;
        }

        let ri: usize = 0;
        while (ri < _.rows.items.len) {
            defer ri += 1;
            const row = &_.rows.items[ri];
            const widths = layout.row_widths.items[ri].items;
            const rh = layout.row_heights.items[ri];

            let li: usize = 0;
            while (li < rh) {
                defer li += 1;
                if (wrote_any) try out.append(alloc, '\n');
                wrote_any = true;

                try repeatChar(alloc, out, m_left.fill, m_left.size);
                if (lc := _.cfg.borders.left) {
                    try writeColoredBorderChar(alloc, out, lc, _.border_color);
                }

                let ci: usize = 0;
                while (ci < row.cells.items.len) {
                    defer ci += 1;
                    if (ci > 0) {
                        if (vc := _.cfg.borders.vertical) {
                            try writeColoredBorderChar(alloc, out, vc, _.border_color);
                        }
                    }
                    const cell = &row.cells.items[ci];
                    const pad = cell.style.padding ?? _.cfg.padding;
                    const ah = cell.style.align_h ?? row.row_align_h ?? _.cfg.alignment_h;
                    const av = cell.style.align_v ?? row.row_align_v ?? _.cfg.alignment_v;
                    const clr = cell.style.color ?? row.row_color;
                    try writeStyledPoolCellLine(alloc, out, cell.text, widths[ci], rh, li, pad, ah, av, clr);
                }

                if (row.cells.items.len == 0) {
                    try repeatChar(alloc, out, ' ', layout.inner_width);
                }

                if (rc := _.cfg.borders.right) {
                    try writeColoredBorderChar(alloc, out, rc, _.border_color);
                }
                try repeatChar(alloc, out, m_right.fill, m_right.size);
            }

            if (ri + 1 < _.rows.items.len && has_hor) {
                if (wrote_any) try out.append(alloc, '\n');
                wrote_any = true;
                try repeatChar(alloc, out, m_left.fill, m_left.size);
                try writeStyledPoolBorder(alloc, out, _.cfg.borders, _.border_color, widths, layout.row_widths.items[ri + 1].items, layout.inner_width, has_v_sep, 1);
                try repeatChar(alloc, out, m_right.fill, m_right.size);
            }
        }

        if (has_bottom) {
            if (wrote_any) try out.append(alloc, '\n');
            wrote_any = true;
            try repeatChar(alloc, out, m_left.fill, m_left.size);
            try writeStyledPoolBorder(alloc, out, _.cfg.borders, _.border_color, layout.row_widths.items[_.rows.items.len - 1].items, null, layout.inner_width, has_v_sep, 2);
            try repeatChar(alloc, out, m_right.fill, m_right.size);
        }

        let mb: usize = 0;
        while (mb < m_bottom.size) {
            defer mb += 1;
            try out.append(alloc, '\n');
            try repeatChar(alloc, out, m_bottom.fill, m_left.size + line_w + m_right.size);
        }
    }
}

fn writeColoredBorderChar(alloc: std.mem.Allocator, out: *std.ArrayList(u8), c: u21, clr: Color?): !void {
    if (bc := clr) {
        try out.appendSlice(alloc, bc.getPrefix());
        try writeChar(alloc, out, c);
        try out.appendSlice(alloc, bc.getSuffix());
    } else {
        try writeChar(alloc, out, c);
    }
}

fn poolSplitAt(widths: ([]const usize)?, pos: usize, has_v: bool): bool {
    if (!has_v) return false;
    if (ws := widths) {
        if (ws.len <= 1) return false;
        let acc: usize = 0;
        let i: usize = 0;
        while (i + 1 < ws.len) {
            defer i += 1;
            acc += ws[i];
            if (acc == pos) return true;
            acc += 1;
        }
    }
    return false;
}

fn writeStyledPoolBorder(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    borders: BordersChar,
    clr: Color?,
    above: ([]const usize)?,
    below: ([]const usize)?,
    inner_w: usize,
    has_v: bool,
    pos_kind: u8,
): !void {
    if (bc := clr) try out.appendSlice(alloc, bc.getPrefix());

    const main_ch: u21 = if (pos_kind == 0)
        (borders.top ?? ' ')
    else if (pos_kind == 1)
        (borders.horizontal ?? ' ')
    else
        (borders.bottom ?? ' ');

    if (borders.left != null) {
        const lch: u21 = if (pos_kind == 0)
            (borders.top_left ?? main_ch)
        else if (pos_kind == 1)
            (borders.left_intersection ?? main_ch)
        else
            (borders.bottom_left ?? main_ch);
        try writeChar(alloc, out, lch);
    }

    let x: usize = 0;
    while (x < inner_w) {
        defer x += 1;
        const up = poolSplitAt(above, x, has_v);
        const down = poolSplitAt(below, x, has_v);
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
        const rch: u21 = if (pos_kind == 0)
            (borders.top_right ?? main_ch)
        else if (pos_kind == 1)
            (borders.right_intersection ?? main_ch)
        else
            (borders.bottom_right ?? main_ch);
        try writeChar(alloc, out, rch);
    }

    if (bc := clr) try out.appendSlice(alloc, bc.getSuffix());
}

fn writeStyledPoolCellLine(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    cell_txt: []const u8,
    cell_w: usize,
    row_h: usize,
    line_i: usize,
    pad: SidesIndent,
    align_h: AlignmentHorizontal,
    align_v: AlignmentVertical,
    clr: Color?,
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
        if (c := clr) {
            try out.appendSlice(alloc, c.getPrefix());
            try out.appendSlice(alloc, txt_line);
            try out.appendSlice(alloc, c.getSuffix());
        } else {
            try out.appendSlice(alloc, txt_line);
        }
        try repeatChar(alloc, out, ' ', right_sp);
    } else {
        try repeatChar(alloc, out, ' ', inner_w);
    }

    try repeatChar(alloc, out, pad.right.fill, pad.right.size);
}
