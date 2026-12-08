// Derived/computed table columns and numeric column formatting helpers
// (thousands grouping, SI units, currency, signed delta coloring, rank, percent-of-total, running total).

const std = @import("std");
import { Entity, Position } from "../../papergrid/src/index.cp";
import { Color } from "./color.cp";
import { parseLooseFloat } from "./settings_pipeline.cp";
import { BarChartCell } from "./sparkline_bars.cp";
import { Table } from "./tables.cp";

/// Adds computed/derived columns to an existing `Table`.
pub struct ComputedColumn {
    /// Prepends a 1-based row number column (with header `title` if `has_header`).
    pub static fn addRowNumber(alloc: std.mem.Allocator, table: *Table, title: []const u8, has_header: bool): !void {
        const n_rows = table.countRows();
        if (n_rows == 0) return;

        let owned: std.ArrayList([]u8) = .empty;
        defer {
            for (s of owned.items) alloc.free(s);
            owned.deinit(alloc);
        }
        let slices: std.ArrayList([]const u8) = .empty;
        defer slices.deinit(alloc);

        let r: usize = 0;
        while (r < n_rows) {
            defer r += 1;
            if (has_header && r == 0) {
                try slices.append(alloc, title);
            } else {
                const num = if (has_header) r else r + 1;
                const s = try std.fmt.allocPrint(alloc, "{d}", .{ num });
                try owned.append(alloc, s);
                try slices.append(alloc, s);
            }
        }
        try table.records.insertColumn(alloc, 0, slices.items);
        table.dims.clear();
    }

    /// Appends a `% of Total` column computed from numeric `source_col`.
    pub static fn addPercentOfTotal(
        alloc: std.mem.Allocator,
        table: *Table,
        source_col: usize,
        header_name: []const u8,
        has_header: bool,
    ): !void {
        const n_rows = table.countRows();
        if (n_rows == 0 || source_col >= table.countColumns()) return;
        const start: usize = if (has_header) 1 else 0;

        let sum: f64 = 0.0;
        let r = start;
        while (r < n_rows) {
            defer r += 1;
            if (v := parseLooseFloat(table.records.getText(Position.init(r, source_col)))) {
                sum += v;
            }
        }

        let owned: std.ArrayList([]u8) = .empty;
        defer {
            for (s of owned.items) alloc.free(s);
            owned.deinit(alloc);
        }
        let slices: std.ArrayList([]const u8) = .empty;
        defer slices.deinit(alloc);

        if (has_header) try slices.append(alloc, header_name);

        r = start;
        while (r < n_rows) {
            defer r += 1;
            if (v := parseLooseFloat(table.records.getText(Position.init(r, source_col)))) {
                const pct = if (sum == 0.0) 0.0 else (v / sum) * 100.0;
                const s = try std.fmt.allocPrint(alloc, "{d:.1}%", .{ pct });
                try owned.append(alloc, s);
                try slices.append(alloc, s);
            } else {
                try slices.append(alloc, "-");
            }
        }

        try table.records.pushColumn(alloc, slices.items);
        table.dims.clear();
    }

    /// Appends a cumulative running-total column computed from numeric `source_col`.
    pub static fn addRunningTotal(
        alloc: std.mem.Allocator,
        table: *Table,
        source_col: usize,
        header_name: []const u8,
        has_header: bool,
    ): !void {
        const n_rows = table.countRows();
        if (n_rows == 0 || source_col >= table.countColumns()) return;
        const start: usize = if (has_header) 1 else 0;

        let owned: std.ArrayList([]u8) = .empty;
        defer {
            for (s of owned.items) alloc.free(s);
            owned.deinit(alloc);
        }
        let slices: std.ArrayList([]const u8) = .empty;
        defer slices.deinit(alloc);

        if (has_header) try slices.append(alloc, header_name);

        let running: f64 = 0.0;
        let r = start;
        while (r < n_rows) {
            defer r += 1;
            if (v := parseLooseFloat(table.records.getText(Position.init(r, source_col)))) {
                running += v;
                const s = try std.fmt.allocPrint(alloc, "{d:.2}", .{ running });
                try owned.append(alloc, s);
                try slices.append(alloc, s);
            } else {
                try slices.append(alloc, "-");
            }
        }

        try table.records.pushColumn(alloc, slices.items);
        table.dims.clear();
    }

    /// Appends a delta column (`col_b - col_a`), optionally coloring positive values green and negative red.
    pub static fn addDeltaColumn(
        alloc: std.mem.Allocator,
        table: *Table,
        col_a: usize,
        col_b: usize,
        header_name: []const u8,
        has_header: bool,
        colorize: bool,
    ): !void {
        const n_rows = table.countRows();
        const n_cols = table.countColumns();
        if (n_rows == 0 || col_a >= n_cols || col_b >= n_cols) return;
        const start: usize = if (has_header) 1 else 0;
        const new_col = n_cols;

        let owned: std.ArrayList([]u8) = .empty;
        defer {
            for (s of owned.items) alloc.free(s);
            owned.deinit(alloc);
        }
        let slices: std.ArrayList([]const u8) = .empty;
        defer slices.deinit(alloc);

        if (has_header) try slices.append(alloc, header_name);

        let r = start;
        while (r < n_rows) {
            defer r += 1;
            const va = parseLooseFloat(table.records.getText(Position.init(r, col_a)));
            const vb = parseLooseFloat(table.records.getText(Position.init(r, col_b)));
            if (a := va) {
                if (b := vb) {
                    const diff = b - a;
                    const s = if (diff > 0.0)
                        try std.fmt.allocPrint(alloc, "+{d:.2}", .{ diff })
                    else
                        try std.fmt.allocPrint(alloc, "{d:.2}", .{ diff });
                    try owned.append(alloc, s);
                    try slices.append(alloc, s);
                    if (colorize) {
                        if (diff > 0.0) {
                            try Color.FG_GREEN.applyEntity(alloc, &table.cfg, Entity.cell(r, new_col));
                        } else if (diff < 0.0) {
                            try Color.FG_RED.applyEntity(alloc, &table.cfg, Entity.cell(r, new_col));
                        }
                    }
                    continue;
                }
            }
            try slices.append(alloc, "-");
        }

        try table.records.pushColumn(alloc, slices.items);
        table.dims.clear();
    }

    /// Appends a visual horizontal bar-chart column normalized to the maximum value in `source_col`.
    pub static fn addBarColumn(
        alloc: std.mem.Allocator,
        table: *Table,
        source_col: usize,
        header_name: []const u8,
        bar_width: usize,
        has_header: bool,
    ): !void {
        const n_rows = table.countRows();
        if (n_rows == 0 || source_col >= table.countColumns()) return;
        const start: usize = if (has_header) 1 else 0;

        let max_v: f64 = 0.0;
        let r = start;
        while (r < n_rows) {
            defer r += 1;
            if (v := parseLooseFloat(table.records.getText(Position.init(r, source_col)))) {
                if (v > max_v) max_v = v;
            }
        }

        let owned: std.ArrayList([]u8) = .empty;
        defer {
            for (s of owned.items) alloc.free(s);
            owned.deinit(alloc);
        }
        let slices: std.ArrayList([]const u8) = .empty;
        defer slices.deinit(alloc);

        if (has_header) try slices.append(alloc, header_name);

        const bar_fmt = BarChartCell.init(bar_width).withPercent(false);
        r = start;
        while (r < n_rows) {
            defer r += 1;
            if (v := parseLooseFloat(table.records.getText(Position.init(r, source_col)))) {
                const ratio = if (max_v <= 0.0) 0.0 else v / max_v;
                const s = try bar_fmt.format(alloc, ratio);
                try owned.append(alloc, s);
                try slices.append(alloc, s);
            } else {
                try slices.append(alloc, "");
            }
        }

        try table.records.pushColumn(alloc, slices.items);
        table.dims.clear();
    }
}

/// Numeric formatting utilities for formatting integer/float columns in-place.
pub struct NumericFormatter {
    /// Formats an integer with ASCII thousands separators (e.g. `1234567` -> `"1,234,567"`).
    pub static fn formatGroupedInt(alloc: std.mem.Allocator, val: i64, sep: u8): ![]u8 {
        const raw = try std.fmt.allocPrint(alloc, "{d}", .{ val });
        defer alloc.free(raw);

        const neg = raw.len > 0 && raw[0] == '-';
        const digits = if (neg) raw[1..] else raw;
        if (digits.len <= 3) return try alloc.dupe(u8, raw);

        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(alloc);
        if (neg) try out.append(alloc, '-');

        const first_group = digits.len % 3;
        let i: usize = 0;
        if (first_group > 0) {
            try out.appendSlice(alloc, digits[0..first_group]);
            i = first_group;
            if (i < digits.len) try out.append(alloc, sep);
        }
        while (i < digits.len) {
            try out.appendSlice(alloc, digits[i..i + 3]);
            i += 3;
            if (i < digits.len) try out.append(alloc, sep);
        }
        return try out.toOwnedSlice(alloc);
    }

    /// Formats a number in compact SI notation (`1.2K`, `3.4M`, `5.6G`, `7.8T`).
    pub static fn formatSi(alloc: std.mem.Allocator, val: f64): ![]u8 {
        const av = @abs(val);
        if (av >= 1_000_000_000_000.0) {
            return try std.fmt.allocPrint(alloc, "{d:.2}T", .{ val / 1_000_000_000_000.0 });
        }
        if (av >= 1_000_000_000.0) {
            return try std.fmt.allocPrint(alloc, "{d:.2}G", .{ val / 1_000_000_000.0 });
        }
        if (av >= 1_000_000.0) {
            return try std.fmt.allocPrint(alloc, "{d:.2}M", .{ val / 1_000_000.0 });
        }
        if (av >= 1_000.0) {
            return try std.fmt.allocPrint(alloc, "{d:.2}K", .{ val / 1_000.0 });
        }
        return try std.fmt.allocPrint(alloc, "{d:.2}", .{ val });
    }

    /// Formats all numeric cells in `col` of `table` using compact SI notation.
    pub static fn applySiToColumn(alloc: std.mem.Allocator, table: *Table, col: usize, has_header: bool): !void {
        if (col >= table.countColumns()) return;
        const start: usize = if (has_header) 1 else 0;
        let r = start;
        while (r < table.countRows()) {
            defer r += 1;
            const pos = Position.init(r, col);
            if (v := parseLooseFloat(table.records.getText(pos))) {
                const s = try formatSi(alloc, v);
                defer alloc.free(s);
                try table.records.setCell(alloc, pos, s);
            }
        }
        table.dims.clear();
    }
}
