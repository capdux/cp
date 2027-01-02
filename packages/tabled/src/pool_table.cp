// PoolTable and TablePool for rendering irregular/jagged tables where each row
// can have a different number of cells, with full border, alignment, padding, and margin support.
// Ported from `tabled/src/tables/table_pool.rs`.

const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";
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
} from "../../papergrid/src/index.cp";
import { Alignment, Margin, Padding } from "./alignment.cp";
import { DimensionPriority, PoolTableDimension } from "./grid_config.cp";
import { Style } from "./style.cp";

/// A single row in a `PoolTable` containing owned cell strings.
pub struct PoolRow {
    pub cells: ManagedVec<[]u8>? = null,

    pub static fn init(): PoolRow {
        return PoolRow {};
    }

    fn ensureCells(*_, alloc: std.mem.Allocator): *ManagedVec<[]u8> {
        if (_.cells == null) {
            _.cells = ManagedVec<[]u8>.init(alloc);
        }
        return &_.cells.?;
    }

    pub static fn fromSlices(alloc: std.mem.Allocator, items: []const []const u8): !PoolRow {
        let row = PoolRow {};
        errdefer row.deinit(alloc);
        for (s of items) {
            try row.ensureCells(alloc).push(try unsafe { alloc.dupe(u8, s) });
        }
        return row;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.cells != null) {
            for (s of _.cells.?.items) {
                unsafe { alloc.free(s); }
            }
            _.cells.?.deinit();
            _.cells = null;
        }
    }

    pub fn push(*_, alloc: std.mem.Allocator, text: []const u8): !void {
        try _.ensureCells(alloc).push(try unsafe { alloc.dupe(u8, text) });
    }

    pub fn len(): usize {
        if (cs := _.cells) return cs.items.len;
        return 0;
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
    pub rows: ManagedVec<PoolRow>? = null,
    pub cfg: PoolTableConfig = PoolTableConfig.default(),

    pub static fn empty(): PoolTable {
        return PoolTable {};
    }

    fn ensureRows(*_, alloc: std.mem.Allocator): *ManagedVec<PoolRow> {
        if (_.rows == null) {
            _.rows = ManagedVec<PoolRow>.init(alloc);
        }
        return &_.rows.?;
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
        if (_.rows != null) {
            for (*r of _.rows.?.items) {
                r.deinit(alloc);
            }
            _.rows.?.deinit();
            _.rows = null;
        }
    }

    pub fn pushRow(*_, alloc: std.mem.Allocator, cells: []const []const u8): !void {
        try _.ensureRows(alloc).push(try PoolRow.fromSlices(alloc, cells));
    }

    pub fn pushRowSingle(*_, alloc: std.mem.Allocator, text: []const u8): !void {
        const one: [1][]const u8 = [text];
        try _.pushRow(alloc, &one);
    }

    pub fn countRows(): usize {
        if (rs := _.rows) return rs.items.len;
        return 0;
    }

    pub fn isEmpty(): bool {
        return _.countRows() == 0;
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
        let out = OwnedBytes.init(alloc);
        try _.fmt(alloc, &out);
        return try out.toOwnedSlice();
    }

    /// Writes the rendered `PoolTable` into `out`.
    pub fn fmt(alloc: std.mem.Allocator, out: *OwnedBytes): !void {
        const rows_slice: []const PoolRow = if (rs := _.rows) rs.items else &.{};
        if (rows_slice.len == 0) return;

        const pad_h = _.cfg.padding.left.size + _.cfg.padding.right.size;
        const pad_v = _.cfg.padding.top.size + _.cfg.padding.bottom.size;
        const has_v_sep = _.cfg.borders.vertical != null;
        const has_left = _.cfg.borders.left != null;
        const has_right = _.cfg.borders.right != null;
        const has_top = _.cfg.borders.top != null;
        const has_bottom = _.cfg.borders.bottom != null;
        const has_hor = _.cfg.borders.horizontal != null;

        // Compute per-row cell widths and row heights
        let row_widths = ManagedVec<[]usize>.init(alloc);
        defer {
            for (rw of row_widths.items) unsafe { alloc.free(rw); }
        }
        let row_heights = ManagedVec<usize>.init(alloc);

        let max_inner_w: usize = _.cfg.min_width;

        for (r of rows_slice) {
            const cells_slice: []const []u8 = if (cs := r.cells) cs.items else &.{};
            let widths = ManagedVec<usize>.init(alloc);
            let rh: usize = @as(usize, 1) + pad_v;
            let total: usize = 0;

            for (cell of cells_slice) {
                const dim = getTextDimension(cell);
                const cw = dim.max_width + pad_h;
                const ch = dim.count_lines + pad_v;
                try widths.push(cw);
                total += cw;
                if (ch > rh) rh = ch;
            }
            if (has_v_sep && cells_slice.len > 1) {
                total += cells_slice.len - 1;
            }
            if (total > max_inner_w) max_inner_w = total;

            try row_widths.push(try widths.toOwnedSlice());
            try row_heights.push(rh);
        }

        // Normalize every row to `max_inner_w`
        let r_idx: usize = 0;
        while (r_idx < row_widths.items.len) {
            defer r_idx += 1;
            let rw = row_widths.items[r_idx];
            if (rw.len == 0) continue;
            let cur: usize = 0;
            for (w of rw) cur += w;
            if (has_v_sep && rw.len > 1) cur += rw.len - 1;

            if (cur < max_inner_w) {
                const extra = max_inner_w - cur;
                switch (_.cfg.width_priority) {
                    .First => rw[0] += extra,
                    .Last => rw[rw.len - 1] += extra,
                    .List => {
                        const base = extra / rw.len;
                        let rem = extra % rw.len;
                        let i: usize = 0;
                        while (i < rw.len) {
                            defer i += 1;
                            rw[i] += base;
                            if (rem > 0) {
                                rw[i] += 1;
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
            try repeatCharBuf(out, m_top.fill, m_left.size + total_line_w + m_right.size);
            try out.appendByte('\n');
        }

        let wrote_any_line = false;

        // Top border
        if (has_top) {
            try repeatCharBuf(out, m_left.fill, m_left.size);
            try writePoolHorizontalBorder(
                out,
                _.cfg.borders,
                null,
                row_widths.items[0],
                max_inner_w,
                has_v_sep,
                .Top,
            );
            try repeatCharBuf(out, m_right.fill, m_right.size);
            wrote_any_line = true;
        }

        // Data rows + intermediate horizontal borders
        let ri: usize = 0;
        while (ri < rows_slice.len) {
            defer ri += 1;
            const row_data = &rows_slice[ri];
            const cells_slice: []const []u8 = if (cs := row_data.cells) cs.items else &.{};
            const widths = row_widths.items[ri];
            const rh = row_heights.items[ri];

            let line_i: usize = 0;
            while (line_i < rh) {
                defer line_i += 1;
                if (wrote_any_line) {
                    try out.appendByte('\n');
                }
                wrote_any_line = true;

                try repeatCharBuf(out, m_left.fill, m_left.size);
                if (lc := _.cfg.borders.left) {
                    try writeCharBuf(out, lc);
                }

                let ci: usize = 0;
                while (ci < cells_slice.len) {
                    defer ci += 1;
                    if (ci > 0) {
                        if (vc := _.cfg.borders.vertical) {
                            try writeCharBuf(out, vc);
                        }
                    }
                    const cell_txt = cells_slice[ci];
                    const cell_w = widths[ci];
                    try writePoolCellLine(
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

                if (cells_slice.len == 0) {
                    try repeatCharBuf(out, ' ', max_inner_w);
                }

                if (rc := _.cfg.borders.right) {
                    try writeCharBuf(out, rc);
                }
                try repeatCharBuf(out, m_right.fill, m_right.size);
            }

            // Inner horizontal separator between row ri and row ri+1
            if (ri + 1 < rows_slice.len && has_hor) {
                if (wrote_any_line) {
                    try out.appendByte('\n');
                }
                wrote_any_line = true;
                try repeatCharBuf(out, m_left.fill, m_left.size);
                try writePoolHorizontalBorder(
                    out,
                    _.cfg.borders,
                    widths,
                    row_widths.items[ri + 1],
                    max_inner_w,
                    has_v_sep,
                    .Middle,
                );
                try repeatCharBuf(out, m_right.fill, m_right.size);
            }
        }

        // Bottom border
        if (has_bottom) {
            if (wrote_any_line) {
                try out.appendByte('\n');
            }
            wrote_any_line = true;
            try repeatCharBuf(out, m_left.fill, m_left.size);
            try writePoolHorizontalBorder(
                out,
                _.cfg.borders,
                row_widths.items[rows_slice.len - 1],
                null,
                max_inner_w,
                has_v_sep,
                .Bottom,
            );
            try repeatCharBuf(out, m_right.fill, m_right.size);
        }

        // Bottom margin
        let mb: usize = 0;
        while (mb < m_bottom.size) {
            defer mb += 1;
            try out.appendByte('\n');
            try repeatCharBuf(out, m_bottom.fill, m_left.size + total_line_w + m_right.size);
        }
    }
}

fn writeCharBuf(out: *OwnedBytes, c: u21): !void {
    if (c < 0x80) {
        try out.appendByte(@intCast(c));
        return;
    }
    let buf: [4]u8 = undefined;
    const len = std.unicode.utf8Encode(c, &buf) catch {
        try out.appendSlice("\xef\xbf\xbd");
        return;
    };
    try out.appendSlice(buf[0..len]);
}

fn repeatCharBuf(out: *OwnedBytes, c: u21, n: usize): !void {
    if (n == 0) return;
    if (c < 0x80) {
        let k: usize = 0;
        while (k < n) {
            defer k += 1;
            try out.appendByte(@intCast(c));
        }
        return;
    }
    let buf: [4]u8 = undefined;
    const len = std.unicode.utf8Encode(c, &buf) catch {
        let k: usize = 0;
        while (k < n) {
            defer k += 1;
            try out.appendSlice("\xef\xbf\xbd");
        }
        return;
    };
    let k: usize = 0;
    while (k < n) {
        defer k += 1;
        try out.appendSlice(buf[0..len]);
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
    out: *OwnedBytes,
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
        try writeCharBuf(out, left_ch);
    }

    let x: usize = 0;
    while (x < inner_w) {
        defer x += 1;
        const up = hasSplitAt(above, x, has_v_sep);
        const down = hasSplitAt(below, x, has_v_sep);
        if (up && down) {
            try writeCharBuf(out, borders.intersection ?? main_ch);
        } else if (up) {
            try writeCharBuf(out, borders.bottom_intersection ?? main_ch);
        } else if (down) {
            try writeCharBuf(out, borders.top_intersection ?? main_ch);
        } else {
            try writeCharBuf(out, main_ch);
        }
    }

    if (borders.right != null) {
        const right_ch: u21 = switch (pos_kind) {
            .Top => borders.top_right ?? main_ch,
            .Middle => borders.right_intersection ?? main_ch,
            .Bottom => borders.bottom_right ?? main_ch,
        };
        try writeCharBuf(out, right_ch);
    }
}

fn writePoolCellLine(
    out: *OwnedBytes,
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
        try repeatCharBuf(out, pad.top.fill, cell_w);
        return;
    }
    if (line_i >= row_h - pad.bottom.size) {
        try repeatCharBuf(out, pad.bottom.fill, cell_w);
        return;
    }

    try repeatCharBuf(out, pad.left.fill, pad.left.size);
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
        try repeatCharBuf(out, ' ', left_sp);
        try out.appendSlice(txt_line);
        try repeatCharBuf(out, ' ', right_sp);
    } else {
        try repeatCharBuf(out, ' ', inner_w);
    }

    try repeatCharBuf(out, pad.right.fill, pad.right.size);
}

/// Alias for `PoolTable` matching upstream `TablePool`.
pub type TablePool = PoolTable;
