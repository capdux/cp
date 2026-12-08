// Table data algorithms: Sort, Filter, Aggregate/SummaryRow, CSV/TSV/HTML/JSON/Markdown
// serializers & parsers, and ANSI-highlighted TableDiff.

const std = @import("std");
import { copyStruct } from "./util.cp";
import { Entity, Position } from "../../papergrid/src/index.cp";
import { Builder } from "./builder.cp";
import { Color } from "./color.cp";
import { ResizableRecords } from "./grid_records.cp";
import { CellQuery, parseLooseFloat } from "./settings_pipeline.cp";
import { Table } from "./tables.cp";

/// Sort ordering direction.
pub enum SortOrder {
    Ascending,
    Descending,
}

/// Comparison mode for sorting table rows by a column.
pub enum SortMode {
    Lexicographic,
    CaseInsensitive,
    Numeric,
}

/// Sorts table rows in-place by `column` while optionally keeping header row 0 pinned.
pub struct TableSort {
    pub column: usize = 0,
    pub order: SortOrder = .Ascending,
    pub mode: SortMode = .Lexicographic,
    pub keep_header: bool = true,

    pub static fn byColumn(col: usize, order: SortOrder): TableSort {
        return TableSort { .column = col, .order = order, .mode = .Lexicographic, .keep_header = true };
    }

    pub static fn byColumnNumeric(col: usize, order: SortOrder): TableSort {
        return TableSort { .column = col, .order = order, .mode = .Numeric, .keep_header = true };
    }

    pub static fn byColumnIgnoreCase(col: usize, order: SortOrder): TableSort {
        return TableSort { .column = col, .order = order, .mode = .CaseInsensitive, .keep_header = true };
    }

    pub fn includeHeader(): TableSort {
        let copy = copyStruct(TableSort, _);
        copy.keep_header = false;
        return copy;
    }

    /// Sorts `table` rows using insertion/selection stable sort over row indices.
    pub fn apply(alloc: std.mem.Allocator, table: *Table): !void {
        const n_rows = table.countRows();
        const start_row: usize = if (_.keep_header) 1 else 0;
        if (n_rows <= start_row + 1 || _.column >= table.countColumns()) return;

        let idx = start_row + 1;
        while (idx < n_rows) {
            defer idx += 1;
            let j = idx;
            while (j > start_row) {
                const a = table.records.getText(Position.init(j - 1, _.column));
                const b = table.records.getText(Position.init(j, _.column));
                const ord = compareCells(a, b, _.mode);
                const should_swap = switch (_.order) {
                    .Ascending => ord == .gt,
                    .Descending => ord == .lt,
                };
                if (!should_swap) break;
                table.records.swapRow(j - 1, j);
                j -= 1;
            }
        }
        * = alloc;
        table.dims.clear();
    }
}

fn compareCells(a: []const u8, b: []const u8, mode: SortMode): std.math.Order {
    switch (mode) {
        .Lexicographic => return std.mem.order(u8, a, b),
        .CaseInsensitive => return std.ascii.orderIgnoreCase(a, b),
        .Numeric => {
            const na = parseLooseFloat(a);
            const nb = parseLooseFloat(b);
            if (va := na) {
                if (vb := nb) {
                    if (va < vb) return .lt;
                    if (va > vb) return .gt;
                    return .eq;
                }
                return .lt;
            }
            if (nb != null) return .gt;
            return std.mem.order(u8, a, b);
        },
    }
}

/// Filters rows in a `Table` by matching a `CellQuery` against a specific column,
/// or dropping completely empty rows/columns.
pub struct TableFilter {
    /// Retains only rows where `col` satisfies `query` (optionally preserving header row 0).
    pub static fn keepRowsMatching(
        alloc: std.mem.Allocator,
        table: *Table,
        col: usize,
        query: CellQuery,
        keep_header: bool,
    ): !usize {
        const n_rows = table.countRows();
        if (col >= table.countColumns()) return 0;
        const start: usize = if (keep_header) 1 else 0;
        let removed: usize = 0;

        let r = n_rows;
        while (r > start) {
            r -= 1;
            const txt = table.records.getText(Position.init(r, col));
            if (!query.matches(txt)) {
                table.records.removeRow(alloc, r);
                removed += 1;
            }
        }
        if (removed > 0) table.dims.clear();
        return removed;
    }

    /// Removes all rows where every cell is empty or whitespace-only.
    pub static fn dropEmptyRows(alloc: std.mem.Allocator, table: *Table): usize {
        const n_cols = table.countColumns();
        let removed: usize = 0;
        let r = table.countRows();
        while (r > 0) {
            r -= 1;
            let all_empty = true;
            let c: usize = 0;
            while (c < n_cols) {
                defer c += 1;
                if (std.mem.trim(u8, table.records.getText(Position.init(r, c)), " \t\r\n").len > 0) {
                    all_empty = false;
                    break;
                }
            }
            if (all_empty) {
                table.records.removeRow(alloc, r);
                removed += 1;
            }
        }
        if (removed > 0) table.dims.clear();
        return removed;
    }

    /// Removes all columns where every cell is empty or whitespace-only.
    pub static fn dropEmptyColumns(alloc: std.mem.Allocator, table: *Table): usize {
        const n_rows = table.countRows();
        let removed: usize = 0;
        let c = table.countColumns();
        while (c > 0) {
            c -= 1;
            let all_empty = true;
            let r: usize = 0;
            while (r < n_rows) {
                defer r += 1;
                if (std.mem.trim(u8, table.records.getText(Position.init(r, c)), " \t\r\n").len > 0) {
                    all_empty = false;
                    break;
                }
            }
            if (all_empty) {
                table.records.removeColumn(alloc, c);
                removed += 1;
            }
        }
        if (removed > 0) table.dims.clear();
        return removed;
    }
}

/// Column aggregation functions for `SummaryRow`.
pub enum AggregateOp {
    None,
    Label,
    Count,
    Sum,
    Avg,
    Min,
    Max,
}

/// Summary statistics computed over a single numeric column.
pub struct ColumnStats {
    pub count: usize = 0,
    pub sum: f64 = 0.0,
    pub min: f64 = 0.0,
    pub max: f64 = 0.0,

    pub fn avg(): f64 {
        if (_.count == 0) return 0.0;
        return _.sum / @as(f64, @floatFromInt(_.count));
    }

    /// Computes numeric statistics over `col` starting at `start_row`.
    pub static fn compute(records: *const ResizableRecords, col: usize, start_row: usize): ColumnStats {
        let stats = ColumnStats {};
        if (col >= records.countColumns()) return stats;
        let r = start_row;
        while (r < records.countRows()) {
            defer r += 1;
            if (v := parseLooseFloat(records.getText(Position.init(r, col)))) {
                if (stats.count == 0) {
                    stats.min = v;
                    stats.max = v;
                } else {
                    if (v < stats.min) stats.min = v;
                    if (v > stats.max) stats.max = v;
                }
                stats.sum += v;
                stats.count += 1;
            }
        }
        return stats;
    }
}

/// Appends a computed summary/totals row to the bottom of a `Table`.
pub struct SummaryRow {
    pub static fn appendTotals(
        alloc: std.mem.Allocator,
        table: *Table,
        label: []const u8,
        ops: []const AggregateOp,
        skip_header: bool,
    ): !void {
        const n_cols = table.countColumns();
        if (n_cols == 0) return;
        const start_row: usize = if (skip_header) 1 else 0;

        let owned: std.ArrayList([]u8) = .empty;
        defer {
            for (s of owned.items) alloc.free(s);
            owned.deinit(alloc);
        }
        let slices: std.ArrayList([]const u8) = .empty;
        defer slices.deinit(alloc);

        let c: usize = 0;
        while (c < n_cols) {
            defer c += 1;
            const op: AggregateOp = if (c < ops.len) ops[c] else .None;
            switch (op) {
                .None => try slices.append(alloc, ""),
                .Label => try slices.append(alloc, label),
                .Count => {
                    const stats = ColumnStats.compute(&table.records, c, start_row);
                    const s = try std.fmt.allocPrint(alloc, "{d}", .{ stats.count });
                    try owned.append(alloc, s);
                    try slices.append(alloc, s);
                },
                .Sum => {
                    const stats = ColumnStats.compute(&table.records, c, start_row);
                    const s = try std.fmt.allocPrint(alloc, "{d:.2}", .{ stats.sum });
                    try owned.append(alloc, s);
                    try slices.append(alloc, s);
                },
                .Avg => {
                    const stats = ColumnStats.compute(&table.records, c, start_row);
                    const s = try std.fmt.allocPrint(alloc, "{d:.2}", .{ stats.avg() });
                    try owned.append(alloc, s);
                    try slices.append(alloc, s);
                },
                .Min => {
                    const stats = ColumnStats.compute(&table.records, c, start_row);
                    const s = try std.fmt.allocPrint(alloc, "{d:.2}", .{ stats.min });
                    try owned.append(alloc, s);
                    try slices.append(alloc, s);
                },
                .Max => {
                    const stats = ColumnStats.compute(&table.records, c, start_row);
                    const s = try std.fmt.allocPrint(alloc, "{d:.2}", .{ stats.max });
                    try owned.append(alloc, s);
                    try slices.append(alloc, s);
                },
            }
        }

        try table.records.pushRow(alloc, slices.items);
        table.dims.clear();
    }
}

/// Export / import serializers for `Table` (CSV, TSV, HTML, JSON).
pub struct TableExport {
    /// Serializes `table` to RFC 4180 CSV.
    pub static fn toCsv(alloc: std.mem.Allocator, table: *const Table): ![]u8 {
        return try toDelimited(alloc, &table.records, ',');
    }

    /// Serializes `table` to TSV (tab-separated values).
    pub static fn toTsv(alloc: std.mem.Allocator, table: *const Table): ![]u8 {
        return try toDelimited(alloc, &table.records, '\t');
    }

    /// Parses RFC 4180 CSV text into a `Table`.
    pub static fn fromCsv(alloc: std.mem.Allocator, csv_text: []const u8): !Table {
        return try fromDelimited(alloc, csv_text, ',');
    }

    /// Parses TSV text into a `Table`.
    pub static fn fromTsv(alloc: std.mem.Allocator, tsv_text: []const u8): !Table {
        return try fromDelimited(alloc, tsv_text, '\t');
    }

    /// Serializes `table` as a clean semantic HTML `<table>` element.
    pub static fn toHtml(alloc: std.mem.Allocator, table: *const Table, has_header: bool): ![]u8 {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(alloc);

        const n_rows = table.countRows();
        const n_cols = table.countColumns();
        try out.appendSlice(alloc, "<table>\n");

        let r: usize = 0;
        if (has_header && n_rows > 0) {
            try out.appendSlice(alloc, "  <thead>\n    <tr>");
            let c: usize = 0;
            while (c < n_cols) {
                defer c += 1;
                try out.appendSlice(alloc, "<th>");
                try appendHtmlEscaped(alloc, &out, table.records.getText(Position.init(0, c)));
                try out.appendSlice(alloc, "</th>");
            }
            try out.appendSlice(alloc, "</tr>\n  </thead>\n");
            r = 1;
        }

        try out.appendSlice(alloc, "  <tbody>\n");
        while (r < n_rows) {
            defer r += 1;
            try out.appendSlice(alloc, "    <tr>");
            let c: usize = 0;
            while (c < n_cols) {
                defer c += 1;
                try out.appendSlice(alloc, "<td>");
                try appendHtmlEscaped(alloc, &out, table.records.getText(Position.init(r, c)));
                try out.appendSlice(alloc, "</td>");
            }
            try out.appendSlice(alloc, "</tr>\n");
        }
        try out.appendSlice(alloc, "  </tbody>\n</table>");
        return try out.toOwnedSlice(alloc);
    }

    /// Serializes `table` as a JSON array of objects (using row 0 as keys) or array of arrays.
    pub static fn toJson(alloc: std.mem.Allocator, table: *const Table, use_header_keys: bool): ![]u8 {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(alloc);

        const n_rows = table.countRows();
        const n_cols = table.countColumns();
        try out.append(alloc, '[');

        if (use_header_keys && n_rows > 0) {
            let r: usize = 1;
            while (r < n_rows) {
                defer r += 1;
                if (r > 1) try out.append(alloc, ',');
                try out.append(alloc, '{');
                let c: usize = 0;
                while (c < n_cols) {
                    defer c += 1;
                    if (c > 0) try out.append(alloc, ',');
                    try appendJsonString(alloc, &out, table.records.getText(Position.init(0, c)));
                    try out.append(alloc, ':');
                    try appendJsonString(alloc, &out, table.records.getText(Position.init(r, c)));
                }
                try out.append(alloc, '}');
            }
        } else {
            let r: usize = 0;
            while (r < n_rows) {
                defer r += 1;
                if (r > 0) try out.append(alloc, ',');
                try out.append(alloc, '[');
                let c: usize = 0;
                while (c < n_cols) {
                    defer c += 1;
                    if (c > 0) try out.append(alloc, ',');
                    try appendJsonString(alloc, &out, table.records.getText(Position.init(r, c)));
                }
                try out.append(alloc, ']');
            }
        }

        try out.append(alloc, ']');
        return try out.toOwnedSlice(alloc);
    }
}

fn toDelimited(alloc: std.mem.Allocator, records: *const ResizableRecords, delim: u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);

    const n_rows = records.countRows();
    const n_cols = records.countColumns();
    let r: usize = 0;
    while (r < n_rows) {
        defer r += 1;
        if (r > 0) try out.append(alloc, '\n');
        let c: usize = 0;
        while (c < n_cols) {
            defer c += 1;
            if (c > 0) try out.append(alloc, delim);
            const cell = records.getText(Position.init(r, c));
            const needs_quote = std.mem.indexOfScalar(u8, cell, delim) != null ||
                std.mem.indexOfScalar(u8, cell, '"') != null ||
                std.mem.indexOfScalar(u8, cell, '\n') != null ||
                std.mem.indexOfScalar(u8, cell, '\r') != null;
            if (needs_quote) {
                try out.append(alloc, '"');
                for (ch of cell) {
                    if (ch == '"') try out.append(alloc, '"');
                    try out.append(alloc, ch);
                }
                try out.append(alloc, '"');
            } else {
                try out.appendSlice(alloc, cell);
            }
        }
    }
    return try out.toOwnedSlice(alloc);
}

fn fromDelimited(alloc: std.mem.Allocator, input: []const u8, delim: u8): !Table {
    let builder = Builder.new();
    defer builder.deinit(alloc);

    let i: usize = 0;
    while (i < input.len) {
        let row_owned: std.ArrayList([]u8) = .empty;
        defer {
            for (s of row_owned.items) alloc.free(s);
            row_owned.deinit(alloc);
        }
        let row_slices: std.ArrayList([]const u8) = .empty;
        defer row_slices.deinit(alloc);

        while (true) {
            let field: std.ArrayList(u8) = .empty;
            errdefer field.deinit(alloc);

            if (i < input.len && input[i] == '"') {
                i += 1;
                while (i < input.len) {
                    if (input[i] == '"') {
                        if (i + 1 < input.len && input[i + 1] == '"') {
                            try field.append(alloc, '"');
                            i += 2;
                        } else {
                            i += 1;
                            break;
                        }
                    } else {
                        try field.append(alloc, input[i]);
                        i += 1;
                    }
                }
                while (i < input.len && input[i] != delim && input[i] != '\n' && input[i] != '\r') {
                    i += 1;
                }
            } else {
                while (i < input.len && input[i] != delim && input[i] != '\n' && input[i] != '\r') {
                    try field.append(alloc, input[i]);
                    i += 1;
                }
            }

            const owned_slice = try field.toOwnedSlice(alloc);
            try row_owned.append(alloc, owned_slice);
            try row_slices.append(alloc, owned_slice);

            if (i < input.len && input[i] == delim) {
                i += 1;
                continue;
            }
            if (i < input.len && input[i] == '\r') i += 1;
            if (i < input.len && input[i] == '\n') i += 1;
            break;
        }

        if (row_slices.items.len > 0) {
            * = try builder.pushRecord(alloc, row_slices.items);
        }
    }

    return try builder.build(alloc);
}

fn appendHtmlEscaped(alloc: std.mem.Allocator, out: *std.ArrayList(u8), s: []const u8): !void {
    for (ch of s) {
        if (ch == '&') {
            try out.appendSlice(alloc, "&amp;");
        } else if (ch == '<') {
            try out.appendSlice(alloc, "&lt;");
        } else if (ch == '>') {
            try out.appendSlice(alloc, "&gt;");
        } else if (ch == '"') {
            try out.appendSlice(alloc, "&quot;");
        } else {
            try out.append(alloc, ch);
        }
    }
}

fn appendJsonString(alloc: std.mem.Allocator, out: *std.ArrayList(u8), s: []const u8): !void {
    try out.append(alloc, '"');
    for (ch of s) {
        if (ch == '"') {
            try out.appendSlice(alloc, "\\\"");
        } else if (ch == '\\') {
            try out.appendSlice(alloc, "\\\\");
        } else if (ch == '\n') {
            try out.appendSlice(alloc, "\\n");
        } else if (ch == '\r') {
            try out.appendSlice(alloc, "\\r");
        } else if (ch == '\t') {
            try out.appendSlice(alloc, "\\t");
        } else {
            try out.append(alloc, ch);
        }
    }
    try out.append(alloc, '"');
}

/// Cell-level diff entry between two tables.
pub struct CellDiff {
    pub pos: Position,
    pub left: []const u8,
    pub right: []const u8,
}

/// Compares two `Table` instances cell-by-cell and can render a diff table with ANSI colors.
pub struct TableDiff {
    /// Collects all positions where `lhs` and `rhs` differ in text.
    pub static fn diffPositions(
        alloc: std.mem.Allocator,
        lhs: *const Table,
        rhs: *const Table,
    ): !std.ArrayList(CellDiff) {
        let diffs: std.ArrayList(CellDiff) = .empty;
        errdefer diffs.deinit(alloc);

        const max_r = if (lhs.countRows() > rhs.countRows()) lhs.countRows() else rhs.countRows();
        const max_c = if (lhs.countColumns() > rhs.countColumns()) lhs.countColumns() else rhs.countColumns();

        let r: usize = 0;
        while (r < max_r) {
            defer r += 1;
            let c: usize = 0;
            while (c < max_c) {
                defer c += 1;
                const pos = Position.init(r, c);
                const lt = if (r < lhs.countRows() && c < lhs.countColumns()) lhs.records.getText(pos) else "";
                const rt = if (r < rhs.countRows() && c < rhs.countColumns()) rhs.records.getText(pos) else "";
                if (!std.mem.eql(u8, lt, rt)) {
                    try diffs.append(alloc, CellDiff { .pos = pos, .left = lt, .right = rt });
                }
            }
        }
        return diffs;
    }

    /// Builds a visual diff `Table` showing changed cells as `old -> new` highlighted in yellow.
    pub static fn buildDiffTable(alloc: std.mem.Allocator, lhs: *const Table, rhs: *const Table): !Table {
        const max_r = if (lhs.countRows() > rhs.countRows()) lhs.countRows() else rhs.countRows();
        const max_c = if (lhs.countColumns() > rhs.countColumns()) lhs.countColumns() else rhs.countColumns();

        let out = try Table.empty(alloc);
        errdefer out.deinit(alloc);

        let r: usize = 0;
        while (r < max_r) {
            defer r += 1;
            let owned: std.ArrayList([]u8) = .empty;
            defer {
                for (s of owned.items) alloc.free(s);
                owned.deinit(alloc);
            }
            let slices: std.ArrayList([]const u8) = .empty;
            defer slices.deinit(alloc);

            let c: usize = 0;
            while (c < max_c) {
                defer c += 1;
                const pos = Position.init(r, c);
                const lt = if (r < lhs.countRows() && c < lhs.countColumns()) lhs.records.getText(pos) else "";
                const rt = if (r < rhs.countRows() && c < rhs.countColumns()) rhs.records.getText(pos) else "";
                if (std.mem.eql(u8, lt, rt)) {
                    try slices.append(alloc, lt);
                } else {
                    const combined = try std.fmt.allocPrint(alloc, "{s} -> {s}", .{ lt, rt });
                    try owned.append(alloc, combined);
                    try slices.append(alloc, combined);
                    try Color.FG_YELLOW.applyEntity(alloc, &out.cfg, Entity.cell(r, c));
                }
            }
            try out.records.pushRow(alloc, slices.items);
        }

        return out;
    }
}
