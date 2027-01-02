// Virtual scrolling `TableViewport` (with frozen header/left columns and cursor highlight)
// and interactive `TableSearch` with match highlighting.

const std = @import("std");
import { ManagedVec } from "cap:col";

import { Entity, Position } from "../../papergrid/src/index.cp";
import { Builder } from "./builder.cp";
import { Color } from "./color.cp";
import { CellQuery, containsAsciiIgnoreCase, globMatch } from "./settings_pipeline.cp";
import { Style } from "./style.cp";
import { Table } from "./tables.cp";

/// Scrollable 2D viewport over a `Table` supporting frozen header rows, frozen left columns,
/// and an active `(cursor_row, cursor_col)` highlight for TUI table browsers.
pub struct TableViewport {
    pub source: *const Table,
    pub scroll_row: usize = 0,
    pub scroll_col: usize = 0,
    pub visible_rows: usize = 20,
    pub visible_cols: usize = 8,
    pub freeze_header: bool = true,
    pub freeze_first_col: bool = false,
    pub cursor_row: usize? = null,
    pub cursor_col: usize? = null,
    pub cursor_color: Color = Color.REVERSE,
    pub style: Style = Style.rounded(),

    pub static fn init(source: *const Table, visible_rows: usize, visible_cols: usize): TableViewport {
        return TableViewport {
            .source = source,
            .visible_rows = if (visible_rows == 0) 1 else visible_rows,
            .visible_cols = if (visible_cols == 0) 1 else visible_cols,
        };
    }

    pub fn withFreeze(*_, header: bool, first_col: bool): *TableViewport {
        _.freeze_header = header;
        _.freeze_first_col = first_col;
        return _;
    }

    pub fn withStyle(*_, s: Style): *TableViewport {
        _.style = s;
        return _;
    }

    pub fn setCursor(*_, row: usize, col: usize): *TableViewport {
        _.cursor_row = row;
        _.cursor_col = col;
        return _;
    }

    pub fn scrollDown(*_, delta: usize) {
        const max_r = _.maxScrollRow();
        _.scroll_row = if (_.scroll_row + delta > max_r) max_r else _.scroll_row + delta;
    }

    pub fn scrollUp(*_, delta: usize) {
        _.scroll_row = if (delta >= _.scroll_row) 0 else _.scroll_row - delta;
    }

    pub fn scrollRight(*_, delta: usize) {
        const max_c = _.maxScrollCol();
        _.scroll_col = if (_.scroll_col + delta > max_c) max_c else _.scroll_col + delta;
    }

    pub fn scrollLeft(*_, delta: usize) {
        _.scroll_col = if (delta >= _.scroll_col) 0 else _.scroll_col - delta;
    }

    pub fn maxScrollRow(): usize {
        const total = _.source.countRows();
        const frozen: usize = if (_.freeze_header && total > 0) 1 else 0;
        const body = total - frozen;
        if (body <= _.visible_rows) return 0;
        return body - _.visible_rows;
    }

    pub fn maxScrollCol(): usize {
        const total = _.source.countColumns();
        const frozen: usize = if (_.freeze_first_col && total > 0) 1 else 0;
        const body = total - frozen;
        if (body <= _.visible_cols) return 0;
        return body - _.visible_cols;
    }

    /// Builds a standalone `Table` representing the currently visible viewport slice.
    pub fn buildSlice(alloc: std.mem.Allocator): !Table {
        const n_rows = _.source.countRows();
        const n_cols = _.source.countColumns();
        if (n_rows == 0 || n_cols == 0) return try Table.empty(alloc);

        // Determine visible column indices
        let vis_cols = ManagedVec<usize>.init(alloc);
        const col_start_body: usize = if (_.freeze_first_col) 1 else 0;
        if (_.freeze_first_col) try vis_cols.push(0);

        let c = col_start_body + _.scroll_col;
        let added_c: usize = 0;
        while (c < n_cols && added_c < _.visible_cols) {
            try vis_cols.push(c);
            c += 1;
            added_c += 1;
        }

        // Determine visible row indices
        let vis_rows = ManagedVec<usize>.init(alloc);
        const row_start_body: usize = if (_.freeze_header) 1 else 0;
        if (_.freeze_header) try vis_rows.push(0);

        let r = row_start_body + _.scroll_row;
        let added_r: usize = 0;
        while (r < n_rows && added_r < _.visible_rows) {
            try vis_rows.push(r);
            r += 1;
            added_r += 1;
        }

        let b = Builder.new();
        defer b.deinit(alloc);
        for (sr of vis_rows.items) {
            let row_cells = ManagedVec<[]const u8>.init(alloc);
            for (sc of vis_cols.items) {
                try row_cells.push(_.source.records.getText(Position.init(sr, sc)));
            }
            * = try b.pushRecord(alloc, row_cells.items);
        }

        let tbl = try b.build(alloc);
        errdefer tbl.deinit(alloc);
        * = try tbl.withStyle(alloc, _.style);

        // Highlight cursor if inside visible window
        if (cr := _.cursor_row) {
            let vi_r: usize = 0;
            while (vi_r < vis_rows.items.len) {
                defer vi_r += 1;
                if (vis_rows.items[vi_r] == cr) {
                    if (cc := _.cursor_col) {
                        let vi_c: usize = 0;
                        while (vi_c < vis_cols.items.len) {
                            defer vi_c += 1;
                            if (vis_cols.items[vi_c] == cc) {
                                try _.cursor_color.applyEntity(alloc, &tbl.cfg, Entity.cell(vi_r, vi_c));
                            }
                        }
                    } else {
                        try _.cursor_color.applyEntity(alloc, &tbl.cfg, Entity.row(vi_r));
                    }
                }
            }
        }

        return tbl;
    }

    pub fn render(alloc: std.mem.Allocator): ![]u8 {
        let slice = try _.buildSlice(alloc);
        defer slice.deinit(alloc);
        return try slice.toString(alloc);
    }
}

/// Match mode for `TableSearch`.
pub enum SearchMode {
    Exact,
    Contains,
    ContainsIgnoreCase,
    Glob,
}

/// Interactive search index over a `Table` with match navigation and ANSI match highlighting.
pub struct TableSearch {
    pub matches: ManagedVec<Position>? = null,
    pub current: usize = 0,

    pub static fn init(): TableSearch {
        return TableSearch {};
    }

    fn ensureMatches(*_, alloc: std.mem.Allocator): *ManagedVec<Position> {
        if (_.matches == null) {
            _.matches = ManagedVec<Position>.init(alloc);
        }
        return &_.matches.?;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.matches != null) {
            _.matches.?.deinit();
            _.matches = null;
        }
    }

    /// Scans `table` for all cells matching `needle` according to `mode`.
    pub fn search(
        *_,
        alloc: std.mem.Allocator,
        table: *const Table,
        needle: []const u8,
        mode: SearchMode,
        skip_header: bool,
    ): !usize {
        const ms = _.ensureMatches(alloc);
        ms.clearRetainingCapacity();
        _.current = 0;

        const n_rows = table.countRows();
        const n_cols = table.countColumns();
        const start: usize = if (skip_header) 1 else 0;

        let r = start;
        while (r < n_rows) {
            defer r += 1;
            let c: usize = 0;
            while (c < n_cols) {
                defer c += 1;
                const pos = Position.init(r, c);
                const txt = table.records.getText(pos);
                const hit = switch (mode) {
                    .Exact => std.mem.eql(u8, txt, needle),
                    .Contains => std.mem.indexOf(u8, txt, needle) != null,
                    .ContainsIgnoreCase => containsAsciiIgnoreCase(txt, needle),
                    .Glob => globMatch(needle, txt),
                };
                if (hit) {
                    try ms.push(pos);
                }
            }
        }
        return ms.items.len;
    }

    pub fn count(): usize {
        if (ms := _.matches) return ms.items.len;
        return 0;
    }

    pub fn currentMatch(): Position? {
        if (_.matches == null) return null;
        const items = _.matches.?.items;
        if (items.len == 0) return null;
        return items[_.current % items.len];
    }

    pub fn nextMatch(*_): Position? {
        if (_.matches == null) return null;
        const items = _.matches.?.items;
        if (items.len == 0) return null;
        _.current = (_.current + 1) % items.len;
        return items[_.current];
    }

    pub fn prevMatch(*_): Position? {
        if (_.matches == null) return null;
        const items = _.matches.?.items;
        if (items.len == 0) return null;
        if (_.current == 0) {
            _.current = items.len - 1;
        } else {
            _.current -= 1;
        }
        return items[_.current];
    }

    /// Highlights all matched cells in `table` using `match_color` (and `active_color` for the current match).
    pub fn highlightMatches(
        alloc: std.mem.Allocator,
        table: *Table,
        match_color: Color,
        active_color: Color,
    ): !void {
        if (_.matches == null) return;
        const items = _.matches.?.items;
        let i: usize = 0;
        while (i < items.len) {
            defer i += 1;
            const pos = items[i];
            const clr = if (i == _.current) active_color else match_color;
            try clr.applyEntity(alloc, &table.cfg, Entity.cell(pos.row, pos.col));
        }
    }
}
