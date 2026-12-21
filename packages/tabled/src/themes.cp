// Themes, ColumnNames, RowNames, BorderCorrection, and Layout presets for `tabled`.
// Ported from `tabled/src/settings/themes/{mod.rs, theme.rs, column_names.rs, row_names.rs, layout.rs, border_correction.rs}`.

const std = @import("std");
import { ManagedVec } from "cap:col";

import { copyStruct } from "./util.cp";
import {
    ANSIBuf,
    AlignmentHorizontal,
    AlignmentVertical,
    BordersAnsiBuf,
    BordersChar,
    Entity,
    HorizontalLineChar,
    Offset,
    Position,
    SidesIndent,
    SpannedConfig,
    VecRecords,
    VerticalLineChar,
    getLineWidth,
} from "../../papergrid/src/index.cp";
import { Alignment, Margin, Padding } from "./alignment.cp";
import { BorderColor, Color } from "./color.cp";
import { ColoredConfig } from "./grid_config.cp";
import { ResizableRecords } from "./grid_records.cp";
import { BorderSpanCorrection, LineText, Style } from "./style.cp";

/// Border correction strategy enum.
/// Mirrors `tabled::settings::themes::BorderCorrection`.
pub enum BorderCorrection {
    Span,
    None,

    pub fn apply(alloc: std.mem.Allocator, cfg: *SpannedConfig, count_rows: usize, count_cols: usize): !void {
        switch (_) {
            .Span => try BorderSpanCorrection.apply(alloc, cfg, count_rows, count_cols),
            .None => {},
        }
    }
}

/// Complete reusable table theme bundling borders, horizontal/vertical lines, border colors,
/// cell colors, alignment, padding, and margin.
/// Mirrors `tabled::settings::themes::Theme`.
pub struct Theme {
    pub style: Style = Style.ascii(),
    pub border_color: BorderColor? = null,
    pub text_color: Color? = null,
    pub alignment_h: AlignmentHorizontal? = null,
    pub alignment_v: AlignmentVertical? = null,
    pub padding: Padding? = null,
    pub margin: Margin? = null,
    pub border_correction: BorderCorrection = .None,

    pub static fn fromStyle(style: Style): Theme {
        return Theme {
            .style = style,
        };
    }

    pub static fn default(): Theme {
        return Theme.fromStyle(Style.ascii());
    }

    pub fn setBorders(*_, borders: BordersChar) {
        _.style.borders = borders;
    }

    pub fn getBorders(): BordersChar {
        return _.style.borders;
    }

    pub fn insertHorizontalLine(*_, row: usize, line: HorizontalLineChar) {
        _.style = _.style.withHorizontalLine(row, line);
    }

    pub fn insertVerticalLine(*_, col: usize, line: VerticalLineChar) {
        _.style = _.style.withVerticalLine(col, line);
    }

    pub fn removeHorizontalLines(*_) {
        _.style.horizontals_len = 0;
        _.style.borders.horizontal = null;
    }

    pub fn removeVerticalLines(*_) {
        _.style.verticals_len = 0;
        _.style.borders.vertical = null;
    }

    pub fn setBorderColor(*_, bc: BorderColor) {
        _.border_color = bc;
    }

    pub fn setTextColor(*_, clr: Color) {
        _.text_color = clr;
    }

    pub fn setAlignmentHorizontal(*_, a: AlignmentHorizontal) {
        _.alignment_h = a;
    }

    pub fn setAlignmentVertical(*_, a: AlignmentVertical) {
        _.alignment_v = a;
    }

    pub fn setPadding(*_, p: Padding) {
        _.padding = p;
    }

    pub fn setMargin(*_, m: Margin) {
        _.margin = m;
    }

    pub fn setBorderCorrection(*_, bc: BorderCorrection) {
        _.border_correction = bc;
    }

    /// Applies all configured theme attributes to `cfg`.
    pub fn apply(alloc: std.mem.Allocator, records: *const VecRecords, cfg: *ColoredConfig): !void {
        try _.style.apply(alloc, cfg);

        if (bc := _.border_color) {
            bc.applyGlobal(cfg.asSpannedMut());
        }
        if (tc := _.text_color) {
            try tc.applyGlobal(alloc, cfg);
        }
        if (ah := _.alignment_h) {
            try cfg.setAlignmentHorizontal(alloc, Entity.global(), ah);
        }
        if (av := _.alignment_v) {
            try cfg.setAlignmentVertical(alloc, Entity.global(), av);
        }
        if (pad := _.padding) {
            try pad.applyGlobal(alloc, cfg.asSpannedMut());
        }
        if (m := _.margin) {
            m.apply(cfg.asSpannedMut());
        }
        try _.border_correction.apply(alloc, cfg.asSpannedMut(), records.countRows(), records.countColumns());
    }
}

/// Renders column header names embedded directly into a horizontal border line (typically line 0).
/// Mirrors `tabled::settings::themes::ColumnNames`.
pub struct ColumnNames {
    pub names: []const []const u8 = &.{},
    pub use_first_row: bool = false,
    pub line: usize = 0,
    pub alignment: AlignmentHorizontal = .Left,
    pub color: Color? = null,

    pub static fn new(names: []const []const u8): ColumnNames {
        return ColumnNames {
            .names = names,
            .use_first_row = false,
            .line = 0,
            .alignment = .Left,
        };
    }

    /// Uses row 0 of the table as the embedded column names and removes row 0 from data.
    pub static fn fromHeader(): ColumnNames {
        const empty: std.ArrayList([]const u8) = .empty;
        return ColumnNames {
            .names = empty.items,
            .use_first_row = true,
            .line = 0,
            .alignment = .Left,
        };
    }

    pub fn setLine(line: usize): ColumnNames {
        let copy = copyStruct(ColumnNames, _);
        copy.line = line;
        return copy;
    }

    pub fn setAlignment(alignment: AlignmentHorizontal): ColumnNames {
        let copy = copyStruct(ColumnNames, _);
        copy.alignment = alignment;
        return copy;
    }

    pub fn setColor(color: Color): ColumnNames {
        let copy = copyStruct(ColumnNames, _);
        copy.color = color;
        return copy;
    }

    /// Applies column names onto the specified horizontal border line of `cfg`.
    pub fn apply(
        alloc: std.mem.Allocator,
        records: *ResizableRecords,
        cfg: *SpannedConfig,
        col_widths: []const usize,
    ): !void {
        const n_cols = records.countColumns();
        if (n_cols == 0) return;

        let extracted = ManagedVec<[]u8>.init(alloc);
        defer {
            for (s of extracted.items) unsafe { alloc.free(s); }
            extracted.deinit();
        }

        if (_.use_first_row && records.countRows() > 0) {
            let c: usize = 0;
            while (c < n_cols) {
                defer c += 1;
                try extracted.push(try unsafe { alloc.dupe(u8, records.getText(Position.init(0, c))) });
            }
            records.removeRow(alloc, 0);
        }

        const has_left = cfg.hasVertical(0, n_cols);
        let x_offset: usize = if (has_left) 1 else 0;

        let c: usize = 0;
        while (c < n_cols) {
            defer c += 1;
            const col_w = if (c < col_widths.len) col_widths[c] else 0;
            const label: []const u8 = if (_.use_first_row)
                (if (c < extracted.items.len) extracted.items[c] else "")
            else
                (if (c < _.names.len) _.names[c] else "");

            if (label.len > 0) {
                const lw = getLineWidth(label);
                let inner_off: usize = 0;
                if (col_w > lw) {
                    switch (_.alignment) {
                        .Left => inner_off = 0,
                        .Right => inner_off = col_w - lw,
                        .Center => inner_off = (col_w - lw) / 2,
                    }
                }
                let lt = LineText.horizontal(label, _.line).withOffset(Offset.start(x_offset + inner_off));
                if (clr := _.color) {
                    lt = lt.withColor(clr.toAnsiBuf());
                }
                try lt.apply(alloc, cfg);
            }

            x_offset += col_w;
            if (cfg.hasVertical(c + 1, n_cols)) {
                x_offset += 1;
            }
        }
    }
}

/// Renders row names embedded directly into a vertical border line (typically column 0).
/// Mirrors `tabled::settings::themes::RowNames`.
pub struct RowNames {
    pub names: []const []const u8 = &.{},
    pub use_first_column: bool = false,
    pub line: usize = 0,
    pub alignment: AlignmentVertical = .Top,
    pub color: Color? = null,

    pub static fn new(names: []const []const u8): RowNames {
        return RowNames {
            .names = names,
            .use_first_column = false,
            .line = 0,
            .alignment = .Top,
        };
    }

    pub static fn fromFirstColumn(): RowNames {
        const empty: std.ArrayList([]const u8) = .empty;
        return RowNames {
            .names = empty.items,
            .use_first_column = true,
            .line = 0,
            .alignment = .Top,
        };
    }

    pub fn setLine(line: usize): RowNames {
        let copy = copyStruct(RowNames, _);
        copy.line = line;
        return copy;
    }

    pub fn setAlignment(alignment: AlignmentVertical): RowNames {
        let copy = copyStruct(RowNames, _);
        copy.alignment = alignment;
        return copy;
    }

    pub fn setColor(color: Color): RowNames {
        let copy = copyStruct(RowNames, _);
        copy.color = color;
        return copy;
    }

    pub fn apply(
        alloc: std.mem.Allocator,
        records: *ResizableRecords,
        cfg: *SpannedConfig,
        row_heights: []const usize,
    ): !void {
        const n_rows = records.countRows();
        if (n_rows == 0) return;

        let extracted = ManagedVec<[]u8>.init(alloc);
        defer {
            for (s of extracted.items) unsafe { alloc.free(s); }
            extracted.deinit();
        }

        if (_.use_first_column && records.countColumns() > 0) {
            let r: usize = 0;
            while (r < n_rows) {
                defer r += 1;
                try extracted.push(try unsafe { alloc.dupe(u8, records.getText(Position.init(r, 0))) });
            }
            records.removeColumn(alloc, 0);
        }

        const has_top = cfg.hasHorizontal(0, n_rows);
        let y_offset: usize = if (has_top) 1 else 0;

        let r: usize = 0;
        while (r < n_rows) {
            defer r += 1;
            const row_h = if (r < row_heights.len) row_heights[r] else 1;
            const label: []const u8 = if (_.use_first_column)
                (if (r < extracted.items.len) extracted.items[r] else "")
            else
                (if (r < _.names.len) _.names[r] else "");

            if (label.len > 0) {
                let lt = LineText.vertical(label, _.line).withOffset(Offset.start(y_offset));
                if (clr := _.color) {
                    lt = lt.withColor(clr.toAnsiBuf());
                }
                try lt.apply(alloc, cfg);
            }

            y_offset += row_h;
            if (cfg.hasHorizontal(r + 1, n_rows)) {
                y_offset += 1;
            }
        }
    }
}

/// Layout theme that places a banner/title cell spanning the top or bottom row with custom alignment.
/// Mirrors `tabled::settings::themes::Layout`.
pub struct Layout {
    pub text: []const u8,
    pub alignment: AlignmentHorizontal = .Center,
    pub is_footer: bool = false,

    pub static fn header(text: []const u8): Layout {
        return Layout {
            .text = text,
            .alignment = .Center,
            .is_footer = false,
        };
    }

    pub static fn footer(text: []const u8): Layout {
        return Layout {
            .text = text,
            .alignment = .Center,
            .is_footer = true,
        };
    }

    pub fn setAlignment(alignment: AlignmentHorizontal): Layout {
        let copy = copyStruct(Layout, _);
        copy.alignment = alignment;
        return copy;
    }

    pub fn apply(alloc: std.mem.Allocator, records: *ResizableRecords, cfg: *SpannedConfig): !void {
        const n_cols = records.countColumns();
        if (n_cols == 0) {
            const single: [1][]const u8 = [_.text];
            try records.pushRow(alloc, &single);
            return;
        }

        let row_cells = ManagedVec<[]const u8>.init(alloc);
        try row_cells.push(_.text);
        let c: usize = 1;
        while (c < n_cols) {
            defer c += 1;
            try row_cells.push("");
        }

        if (_.is_footer) {
            const target_row = records.countRows();
            try records.pushRow(alloc, row_cells.items);
            try cfg.setColumnSpan(alloc, Position.init(target_row, 0), n_cols);
            try cfg.setAlignmentHorizontal(alloc, Entity.cell(target_row, 0), _.alignment);
        } else {
            try records.insertRow(alloc, 0, row_cells.items);
            try cfg.setColumnSpan(alloc, Position.init(0, 0), n_cols);
            try cfg.setAlignmentHorizontal(alloc, Entity.cell(0, 0), _.alignment);
        }
    }
}
