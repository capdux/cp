// Curated ThemePresets, 4-way neighbor SpanBorderSolver for complex overlapping spans,
// and extended ColumnNames/RowNames multi-column styling.
// Ported and extended from `tabled/src/settings/themes/{theme.rs, border_correction.rs, column_names.rs, row_names.rs}`.

const std = @import("std");
import {
    AlignmentHorizontal,
    AlignmentVertical,
    BorderChar,
    BordersChar,
    Entity,
    GridShape,
    HorizontalLineChar,
    Position,
    SpannedConfig,
    VecRecords,
} from "../../papergrid/src/index.cp";
import { Alignment, Margin, Padding } from "./alignment.cp";
import { BorderColor, Color, Colorization } from "./color.cp";
import { ColoredConfig } from "./grid_config.cp";
import { Style } from "./style.cp";
import { BoxFamily } from "./style_extended.cp";
import { Table, TableOption } from "./tables.cp";
import { BorderCorrection, Theme } from "./themes.cp";

/// Curated ready-to-use table themes modeling real-world CLI tools and reports.
pub struct ThemePresets {
    /// GitHub-flavored Markdown table theme.
    pub static fn githubMarkdown(): Theme {
        let t = Theme.fromStyle(Style.markdown());
        t.setPadding(Padding.new(1, 1, 0, 0));
        return t;
    }

    /// PostgreSQL `psql` terminal theme.
    pub static fn postgresPsql(): Theme {
        let t = Theme.fromStyle(Style.psql());
        t.setPadding(Padding.new(1, 1, 0, 0));
        return t;
    }

    /// MySQL CLI classic ASCII theme.
    pub static fn mysqlCli(): Theme {
        let s = Style.ascii()
            .removeHorizontal()
            .withHorizontalLine(1, HorizontalLineChar.full('-', '+', '+', '+'));
        let t = Theme.fromStyle(s);
        t.setPadding(Padding.new(1, 1, 0, 0));
        return t;
    }

    /// SQLite `.mode box` UTF-8 box theme.
    pub static fn sqliteBox(): Theme {
        let t = Theme.fromStyle(Style.sharp());
        t.setPadding(Padding.new(1, 1, 0, 0));
        return t;
    }

    /// SQLite `.mode column` borderless theme with horizontal header underline.
    pub static fn sqliteColumn(): Theme {
        let s = Style.blank()
            .withHorizontalLine(1, HorizontalLineChar.init('-', ' ', null, null));
        let t = Theme.fromStyle(s);
        t.setPadding(Padding.new(0, 2, 0, 0));
        return t;
    }

    /// Minimal borderless report theme with clean whitespace padding.
    pub static fn minimalBorderless(): Theme {
        let t = Theme.fromStyle(Style.empty());
        t.setPadding(Padding.new(0, 2, 0, 0));
        return t;
    }

    /// Compact rounded theme with zero vertical padding and tight horizontal padding.
    pub static fn compactRounded(): Theme {
        let t = Theme.fromStyle(Style.rounded());
        t.setPadding(Padding.new(1, 1, 0, 0));
        return t;
    }

    /// Double-line frame (`╔══╗`) with single-line inner grid.
    pub static fn doubleFrame(): Theme {
        let s = Style.modern()
            .top('═')
            .bottom('═')
            .left('║')
            .right('║')
            .cornerTopLeft('╔')
            .cornerTopRight('╗')
            .cornerBottomLeft('╚')
            .cornerBottomRight('╝')
            .intersectionTop('╤')
            .intersectionBottom('╧')
            .intersectionLeft('╟')
            .intersectionRight('╢');
        let t = Theme.fromStyle(s);
        t.setPadding(Padding.new(1, 1, 0, 0));
        return t;
    }

    /// Heavy outer border with light inner separators.
    pub static fn heavyFrame(): Theme {
        let s = Style.modern()
            .top('━')
            .bottom('━')
            .left('┃')
            .right('┃')
            .cornerTopLeft('┏')
            .cornerTopRight('┓')
            .cornerBottomLeft('┗')
            .cornerBottomRight('┛')
            .intersectionTop('┯')
            .intersectionBottom('┷')
            .intersectionLeft('┠')
            .intersectionRight('┨');
        let t = Theme.fromStyle(s);
        t.setPadding(Padding.new(1, 1, 0, 0));
        return t;
    }

    /// Modern rounded theme with dim cyan borders and automatic span border correction.
    pub static fn dashboardCard(): Theme {
        let t = Theme.fromStyle(Style.modernRounded());
        t.setBorderColor(BorderColor.filled(Color.FG_CYAN));
        t.setPadding(Padding.new(1, 1, 0, 0));
        t.setBorderCorrection(.Span);
        return t;
    }

    /// Financial report theme with double header/footer rules and right-aligned numbers.
    pub static fn financialReport(): Theme {
        let s = Style.empty()
            .top('═')
            .bottom('═')
            .withHorizontalLine(1, HorizontalLineChar.init('─', ' ', null, null));
        let t = Theme.fromStyle(s);
        t.setPadding(Padding.new(1, 2, 0, 0));
        return t;
    }

    /// Applies a zebra-striped modern theme (bold cyan header + alternating row colors) directly to `table`.
    pub static fn applyZebraModern(alloc: std.mem.Allocator, table: *Table): !void {
        * = try table.withStyle(alloc, Style.rounded());
        * = try table.with(alloc, TableOption.borderColor(BorderColor.filled(Color.FG_BRIGHT_BLACK)));
        if (table.countRows() > 0) {
            try Color.FG_CYAN.applyEntity(alloc, &table.cfg, Entity.row(0));
        }
        const stripe_colors: [2]Color = [Color.FG_WHITE, Color.FG_BRIGHT_WHITE];
        let r: usize = 1;
        while (r < table.countRows()) {
            defer r += 1;
            try stripe_colors[r % 2].applyEntity(alloc, &table.cfg, Entity.row(r));
        }
    }
}

/// 4-way neighbor connectivity solver for complex spanning tables.
/// Given a `SpannedConfig` and grid dimensions `(count_rows, count_cols)`, determines for every
/// intersection point `(r, c)` (`0 <= r <= count_rows`, `0 <= c <= count_cols`) whether an edge
/// exists going Up, Right, Down, or Left without crossing through the interior of any spanned cell,
/// and assigns the exact matching glyph from `family`.
pub struct SpanBorderSolver {
    pub family: BoxFamily = .Light,

    pub static fn init(family: BoxFamily): SpanBorderSolver {
        return SpanBorderSolver { .family = family };
    }

    /// Returns the owning anchor cell `(row, col)` covering `(r, c)` (accounting for row & column spans).
    pub static fn ownerOf(cfg: *const SpannedConfig, r: usize, c: usize): Position {
        // Check column spans on row `r`
        let cs: usize = 0;
        while (cs < cfg.span_columns.slotCount()) : (cs += 1) {
            if (!cfg.span_columns.isOccupied(cs)) continue;
            const p = cfg.span_columns.keyAt(cs);
            const cspan = cfg.span_columns.valueAt(cs);
            const rspan = cfg.getRowSpan(p) ?? 1;
            if (r >= p.row && r < p.row + rspan && c >= p.col && c < p.col + cspan) {
                return p;
            }
        }
        // Check row spans on column `c`
        let rs: usize = 0;
        while (rs < cfg.span_rows.slotCount()) : (rs += 1) {
            if (!cfg.span_rows.isOccupied(rs)) continue;
            const p = cfg.span_rows.keyAt(rs);
            const rspan = cfg.span_rows.valueAt(rs);
            const cspan = cfg.getColumnSpan(p) ?? 1;
            if (r >= p.row && r < p.row + rspan && c >= p.col && c < p.col + cspan) {
                return p;
            }
        }
        return Position.init(r, c);
    }

    /// Returns `true` if there is a visible vertical border segment between `(r, c-1)` and `(r, c)`.
    pub static fn hasVerticalEdge(cfg: *const SpannedConfig, r: usize, c: usize, n_rows: usize, n_cols: usize): bool {
        if (r >= n_rows || c > n_cols) return false;
        if (!cfg.hasVertical(c, n_cols)) return false;
        if (c == 0 || c == n_cols) return true;
        const left_owner = ownerOf(cfg, r, c - 1);
        const right_owner = ownerOf(cfg, r, c);
        return !left_owner.eql(right_owner);
    }

    /// Returns `true` if there is a visible horizontal border segment between `(r-1, c)` and `(r, c)`.
    pub static fn hasHorizontalEdge(cfg: *const SpannedConfig, r: usize, c: usize, n_rows: usize, n_cols: usize): bool {
        if (r > n_rows || c >= n_cols) return false;
        if (!cfg.hasHorizontal(r, n_rows)) return false;
        if (r == 0 || r == n_rows) return true;
        const top_owner = ownerOf(cfg, r - 1, c);
        const bot_owner = ownerOf(cfg, r, c);
        return !top_owner.eql(bot_owner);
    }

    /// Solves and writes exact corner/junction glyphs onto every cell border in `cfg`.
    pub fn solve(alloc: std.mem.Allocator, cfg: *SpannedConfig, n_rows: usize, n_cols: usize): !void {
        if (n_rows == 0 || n_cols == 0) return;
        const shape = GridShape.init(n_rows, n_cols);

        let r: usize = 0;
        while (r < n_rows) {
            defer r += 1;
            let c: usize = 0;
            while (c < n_cols) {
                defer c += 1;
                const pos = Position.init(r, c);
                let b = cfg.getBorder(pos, shape);

                // Top-left corner at intersection (r, c)
                const tl_up = r > 0 && hasVerticalEdge(cfg, r - 1, c, n_rows, n_cols);
                const tl_dn = hasVerticalEdge(cfg, r, c, n_rows, n_cols);
                const tl_lt = c > 0 && hasHorizontalEdge(cfg, r, c - 1, n_rows, n_cols);
                const tl_rt = hasHorizontalEdge(cfg, r, c, n_rows, n_cols);
                if (tl_up || tl_dn || tl_lt || tl_rt) {
                    b.left_top_corner = _.family.glyphForMask(tl_up, tl_rt, tl_dn, tl_lt);
                }

                // Top-right corner at intersection (r, c + 1)
                const tr_up = r > 0 && hasVerticalEdge(cfg, r - 1, c + 1, n_rows, n_cols);
                const tr_dn = hasVerticalEdge(cfg, r, c + 1, n_rows, n_cols);
                const tr_lt = hasHorizontalEdge(cfg, r, c, n_rows, n_cols);
                const tr_rt = (c + 1 < n_cols) && hasHorizontalEdge(cfg, r, c + 1, n_rows, n_cols);
                if (tr_up || tr_dn || tr_lt || tr_rt) {
                    b.right_top_corner = _.family.glyphForMask(tr_up, tr_rt, tr_dn, tr_lt);
                }

                // Bottom-left corner at intersection (r + 1, c)
                const bl_up = hasVerticalEdge(cfg, r, c, n_rows, n_cols);
                const bl_dn = (r + 1 < n_rows) && hasVerticalEdge(cfg, r + 1, c, n_rows, n_cols);
                const bl_lt = c > 0 && hasHorizontalEdge(cfg, r + 1, c - 1, n_rows, n_cols);
                const bl_rt = hasHorizontalEdge(cfg, r + 1, c, n_rows, n_cols);
                if (bl_up || bl_dn || bl_lt || bl_rt) {
                    b.left_bottom_corner = _.family.glyphForMask(bl_up, bl_rt, bl_dn, bl_lt);
                }

                // Bottom-right corner at intersection (r + 1, c + 1)
                const br_up = hasVerticalEdge(cfg, r, c + 1, n_rows, n_cols);
                const br_dn = (r + 1 < n_rows) && hasVerticalEdge(cfg, r + 1, c + 1, n_rows, n_cols);
                const br_lt = hasHorizontalEdge(cfg, r + 1, c, n_rows, n_cols);
                const br_rt = (c + 1 < n_cols) && hasHorizontalEdge(cfg, r + 1, c + 1, n_rows, n_cols);
                if (br_up || br_dn || br_lt || br_rt) {
                    b.right_bottom_corner = _.family.glyphForMask(br_up, br_rt, br_dn, br_lt);
                }

                try cfg.setBorder(alloc, pos, b);
            }
        }
    }
}
