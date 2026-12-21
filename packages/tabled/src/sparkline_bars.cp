// Terminal data-visualization cell renderers for CLI dashboards built with `tabled`:
// Unicode horizontal bar charts, sparklines, progress bars, status badges, and RGB heatmaps.

const std = @import("std");
import { copyStruct } from "./util.cp";
import { Entity, Position, repeatChar, writeChar } from "../../papergrid/src/index.cp";
import { Color } from "./color.cp";
import { Rgb } from "./color_ansi_extended.cp";
import { parseLooseFloat } from "./settings_pipeline.cp";
import { Table } from "./tables.cp";

/// Unicode 1/8th fractional block glyphs from 1/8 (`▏`) to 8/8 (`█`).
pub const BLOCK_EIGHTHS: [8]u21 = [
    '▏', '▎', '▍', '▌', '▋', '▊', '▉', '█',
];

/// Unicode sparkline level glyphs from lowest (`▁`) to highest (`█`).
pub const SPARK_LEVELS: [8]u21 = [
    '▁', '▂', '▃', '▄', '▅', '▆', '▇', '█',
];

/// Renders a horizontal Unicode bar chart cell (e.g. `█████▍     67.5%`).
pub struct BarChartCell {
    pub width: usize = 16,
    pub show_percent: bool = true,
    pub fill_char: u21 = '█',
    pub empty_char: u21 = ' ',
    pub color: Color? = null,

    pub static fn init(width: usize): BarChartCell {
        return BarChartCell { .width = width };
    }

    pub fn withPercent(on: bool): BarChartCell {
        let copy = copyStruct(BarChartCell, _);
        copy.show_percent = on;
        return copy;
    }

    pub fn withColor(clr: Color): BarChartCell {
        let copy = copyStruct(BarChartCell, _);
        copy.color = clr;
        return copy;
    }

    pub fn withEmptyChar(c: u21): BarChartCell {
        let copy = copyStruct(BarChartCell, _);
        copy.empty_char = c;
        return copy;
    }

    /// Formats `ratio` (clamped to `0.0..=1.0`) into a bar string.
    pub fn format(alloc: std.mem.Allocator, ratio_in: f64): ![]u8 {
        const ratio = if (ratio_in < 0.0) 0.0 else if (ratio_in > 1.0) 1.0 else ratio_in;
        const total_eighths: usize = @intFromFloat(ratio * @as(f64, @floatFromInt(_.width * 8)) + 0.5);
        const full_blocks = total_eighths / 8;
        const rem_eighths = total_eighths % 8;

        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(alloc);

        if (clr := _.color) try out.appendSlice(alloc, clr.getPrefix());

        try repeatChar(alloc, &out, _.fill_char, full_blocks);
        let used = full_blocks;
        if (rem_eighths > 0 && used < _.width) {
            try writeChar(alloc, &out, BLOCK_EIGHTHS[rem_eighths - 1]);
            used += 1;
        }
        if (_.width > used) {
            try repeatChar(alloc, &out, _.empty_char, _.width - used);
        }

        if (clr := _.color) try out.appendSlice(alloc, clr.getSuffix());

        if (_.show_percent) {
            const pct_str = try std.fmt.allocPrint(alloc, " {d:5.1}%", .{ ratio * 100.0 });
            defer { unsafe { alloc.free(pct_str); } }
            try out.appendSlice(alloc, pct_str);
        }

        return try out.toOwnedSlice(alloc);
    }
}

/// Renders an inline Unicode sparkline (`▁▂▄▆█▇▃▁`) from a slice of `f64` samples.
pub struct SparklineCell {
    pub color: Color? = null,
    pub min_override: f64? = null,
    pub max_override: f64? = null,

    pub static fn init(): SparklineCell {
        return SparklineCell {};
    }

    pub fn withColor(clr: Color): SparklineCell {
        let copy = copyStruct(SparklineCell, _);
        copy.color = clr;
        return copy;
    }

    pub fn withRange(lo: f64, hi: f64): SparklineCell {
        let copy = copyStruct(SparklineCell, _);
        copy.min_override = lo;
        copy.max_override = hi;
        return copy;
    }

    pub fn format(alloc: std.mem.Allocator, samples: []const f64): ![]u8 {
        if (samples.len == 0) return try unsafe { alloc.dupe(u8, "") };

        let lo: f64 = samples[0];
        let hi: f64 = samples[0];
        for (v of samples[1..]) {
            if (v < lo) lo = v;
            if (v > hi) hi = v;
        }
        if (m := _.min_override) lo = m;
        if (m := _.max_override) hi = m;

        const span = hi - lo;
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(alloc);

        if (clr := _.color) try out.appendSlice(alloc, clr.getPrefix());

        for (v of samples) {
            let norm: f64 = if (span <= 0.0) 0.5 else (v - lo) / span;
            if (norm < 0.0) norm = 0.0;
            if (norm > 1.0) norm = 1.0;
            let idx: usize = @intFromFloat(norm * 7.0 + 0.5);
            if (idx > 7) idx = 7;
            try writeChar(alloc, &out, SPARK_LEVELS[idx]);
        }

        if (clr := _.color) try out.appendSlice(alloc, clr.getSuffix());
        return try out.toOwnedSlice(alloc);
    }
}

/// Progress bar style presets (`Ascii`: `[===>   ]`, `Modern`: `━━━╸───`, `Block`: `▓▓▓░░░`).
pub enum ProgressBarStyle {
    Ascii,
    Modern,
    Block,
}

/// Renders an inline progress bar cell.
pub struct ProgressBarCell {
    pub width: usize = 12,
    pub style: ProgressBarStyle = .Modern,
    pub show_percent: bool = true,

    pub static fn init(width: usize, style: ProgressBarStyle): ProgressBarCell {
        return ProgressBarCell { .width = width, .style = style };
    }

    pub fn format(alloc: std.mem.Allocator, ratio_in: f64): ![]u8 {
        const ratio = if (ratio_in < 0.0) 0.0 else if (ratio_in > 1.0) 1.0 else ratio_in;
        const filled: usize = @intFromFloat(ratio * @as(f64, @floatFromInt(_.width)) + 0.5);
        const clamped = if (filled > _.width) _.width else filled;
        const empty = _.width - clamped;

        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(alloc);

        switch (_.style) {
            .Ascii => {
                try out.append(alloc, '[');
                if (clamped > 0 && empty > 0) {
                    try repeatChar(alloc, &out, '=', clamped - 1);
                    try out.append(alloc, '>');
                } else {
                    try repeatChar(alloc, &out, '=', clamped);
                }
                try repeatChar(alloc, &out, ' ', empty);
                try out.append(alloc, ']');
            },
            .Modern => {
                try repeatChar(alloc, &out, '━', clamped);
                if (empty > 0) {
                    try writeChar(alloc, &out, '╸');
                    try repeatChar(alloc, &out, '─', empty - 1);
                }
            },
            .Block => {
                try repeatChar(alloc, &out, '▓', clamped);
                try repeatChar(alloc, &out, '░', empty);
            },
        }

        if (_.show_percent) {
            const pct = try std.fmt.allocPrint(alloc, " {d:3.0}%", .{ ratio * 100.0 });
            defer { unsafe { alloc.free(pct); } }
            try out.appendSlice(alloc, pct);
        }

        return try out.toOwnedSlice(alloc);
    }
}

/// Severity / status badge helper for status columns (`OK`, `WARN`, `ERR`, `INFO`, `SKIP`).
pub enum BadgeKind {
    Ok,
    Warn,
    Error,
    Info,
    Skip,

    pub fn color(): Color {
        switch (_) {
            .Ok => return Color.FG_GREEN,
            .Warn => return Color.FG_YELLOW,
            .Error => return Color.FG_RED,
            .Info => return Color.FG_CYAN,
            .Skip => return Color.FG_BRIGHT_BLACK,
        }
    }

    pub fn format(alloc: std.mem.Allocator, label: []const u8): ![]u8 {
        const bracketed = try std.fmt.allocPrint(alloc, "[{s}]", .{ label });
        defer { unsafe { alloc.free(bracketed); } }
        return try _.color().colorize(alloc, bracketed);
    }
}

/// Applies a 2-stop or 3-stop RGB heatmap color scale across all numeric cells in a column.
pub struct HeatmapColorizer {
    pub low: Rgb = Rgb.init(46, 204, 113),
    pub mid: Rgb? = Rgb.init(241, 196, 15),
    pub high: Rgb = Rgb.init(231, 76, 60),
    pub skip_header: bool = true,

    pub static fn greenYellowRed(): HeatmapColorizer {
        return HeatmapColorizer {};
    }

    pub static fn blueToRed(): HeatmapColorizer {
        return HeatmapColorizer {
            .low = Rgb.init(52, 152, 219),
            .mid = null,
            .high = Rgb.init(231, 76, 60),
        };
    }

    /// Scans `col` in `table` for numeric bounds `[min, max]` and assigns an interpolated RGB foreground
    /// color to each numeric cell.
    pub fn applyColumn(alloc: std.mem.Allocator, table: *Table, col: usize): !void {
        const n_rows = table.countRows();
        if (col >= table.countColumns()) return;
        const start: usize = if (_.skip_header) 1 else 0;

        let found = false;
        let lo: f64 = 0.0;
        let hi: f64 = 0.0;

        let r = start;
        while (r < n_rows) {
            defer r += 1;
            if (v := parseLooseFloat(table.records.getText(Position.init(r, col)))) {
                if (!found) {
                    lo = v;
                    hi = v;
                    found = true;
                } else {
                    if (v < lo) lo = v;
                    if (v > hi) hi = v;
                }
            }
        }
        if (!found) return;

        const span = hi - lo;
        r = start;
        while (r < n_rows) {
            defer r += 1;
            if (v := parseLooseFloat(table.records.getText(Position.init(r, col)))) {
                const t: f64 = if (span <= 0.0) 0.5 else (v - lo) / span;
                const rgb: Rgb = if (m := _.mid)
                    (if (t < 0.5) _.low.lerp(m, t * 2.0) else m.lerp(_.high, (t - 0.5) * 2.0))
                else
                    _.low.lerp(_.high, t);

                let clr = try rgb.toFgColor(alloc);
                defer clr.deinit(alloc);
                try clr.applyEntity(alloc, &table.cfg, Entity.cell(r, col));
            }
        }
    }
}
