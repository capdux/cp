// Fluent `Builder` and `IndexBuilder` for programmatically constructing tables.
// Ported from `tabled/src/builder/{mod.rs, table_builder.rs, index_builder.rs}`.

const std = @import("std");
import { Position } from "../../papergrid/src/index.cp";
import { ResizableRecords } from "./grid_records.cp";
import { PoolTable } from "./pool_table.cp";
import { CompactTable, ExtendedTable, IterTable, Table } from "./tables.cp";
import { formatUsize } from "./util.cp";

/// Imperative table builder supporting row/column insertion, removal, headers,
/// transposition, indexing (`IndexBuilder`), and building any `tabled` table type.
/// Mirrors `tabled::builder::Builder`.
pub struct Builder {
    pub records: ResizableRecords = ResizableRecords.empty(),
    pub has_header: bool = false,

    /// Creates an empty `Builder`.
    pub static fn new(): Builder {
        return Builder {
            .records = ResizableRecords.empty(),
            .has_header = false,
        };
    }

    /// Creates a `Builder` initialized from a 2D slice of string slices.
    pub static fn fromRows(alloc: std.mem.Allocator, rows: []const []const []const u8): !Builder {
        return Builder {
            .records = try ResizableRecords.fromSlices(alloc, rows),
            .has_header = false,
        };
    }

    /// Creates a `Builder` with `header` as row 0 followed by `rows`.
    pub static fn withHeaderAndRows(
        alloc: std.mem.Allocator,
        header: []const []const u8,
        rows: []const []const []const u8,
    ): !Builder {
        let b = Builder.new();
        errdefer b.deinit(alloc);
        try b.pushRecord(alloc, header);
        b.has_header = true;
        for (r of rows) {
            try b.pushRecord(alloc, r);
        }
        return b;
    }

    /// Releases all memory owned by this builder.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.records.deinit(alloc);
    }

    /// Clones this builder.
    pub fn clone(alloc: std.mem.Allocator): !Builder {
        return Builder {
            .records = try _.records.clone(alloc),
            .has_header = _.has_header,
        };
    }

    // ---- Row / Record Mutations ----

    /// Appends a record (row) at the bottom of the builder.
    pub fn pushRecord(*_, alloc: std.mem.Allocator, record: []const []const u8): !*Builder {
        try _.records.pushRow(alloc, record);
        return _;
    }

    /// Inserts a record (row) at `row_idx`.
    pub fn insertRecord(*_, alloc: std.mem.Allocator, row_idx: usize, record: []const []const u8): !*Builder {
        try _.records.insertRow(alloc, row_idx, record);
        return _;
    }

    /// Removes the record (row) at `row_idx`.
    pub fn removeRecord(*_, alloc: std.mem.Allocator, row_idx: usize): *Builder {
        _.records.removeRow(alloc, row_idx);
        if (row_idx == 0) {
            _.has_header = false;
        }
        return _;
    }

    /// Sets or inserts a header row at index 0.
    pub fn setHeader(*_, alloc: std.mem.Allocator, header: []const []const u8): !*Builder {
        if (_.has_header && _.records.countRows() > 0) {
            _.records.removeRow(alloc, 0);
        }
        try _.records.insertRow(alloc, 0, header);
        _.has_header = true;
        return _;
    }

    /// Removes the header row if one was set.
    pub fn removeHeader(*_, alloc: std.mem.Allocator): *Builder {
        if (_.has_header && _.records.countRows() > 0) {
            _.records.removeRow(alloc, 0);
            _.has_header = false;
        }
        return _;
    }

    // ---- Column Mutations ----

    /// Appends a column on the right.
    pub fn pushColumn(*_, alloc: std.mem.Allocator, col: []const []const u8): !*Builder {
        try _.records.pushColumn(alloc, col);
        return _;
    }

    /// Inserts a column at `col_idx`.
    pub fn insertColumn(*_, alloc: std.mem.Allocator, col_idx: usize, col: []const []const u8): !*Builder {
        try _.records.insertColumn(alloc, col_idx, col);
        return _;
    }

    /// Removes the column at `col_idx`.
    pub fn removeColumn(*_, alloc: std.mem.Allocator, col_idx: usize): *Builder {
        _.records.removeColumn(alloc, col_idx);
        return _;
    }

    /// Clears all rows and columns.
    pub fn clear(*_, alloc: std.mem.Allocator): *Builder {
        _.records.clear(alloc);
        _.has_header = false;
        return _;
    }

    /// Transposes rows and columns in-place.
    pub fn transpose(*_, alloc: std.mem.Allocator): !*Builder {
        try _.records.transpose(alloc);
        return _;
    }

    // ---- Queries ----

    pub fn countRecords(): usize {
        return _.records.countRows();
    }

    pub fn countColumns(): usize {
        return _.records.countColumns();
    }

    pub fn isEmpty(): bool {
        return _.records.isEmpty();
    }

    // ---- IndexBuilder Transition ----

    /// Creates an `IndexBuilder` borrowing/cloning the current builder's records.
    pub fn index(alloc: std.mem.Allocator): !IndexBuilder {
        return IndexBuilder {
            .records = try _.records.clone(alloc),
            .index_col = 0,
            .index_row = null,
            .index_name = null,
            .hidden = false,
            .transposed = false,
            .has_header = _.has_header,
        };
    }

    // ---- Build Targets ----

    /// Builds a full-featured `Table` (cloning records so the builder remains reusable).
    pub fn build(alloc: std.mem.Allocator): !Table {
        const cloned = try _.records.clone(alloc);
        return try Table.fromRecords(alloc, cloned);
    }

    /// Builds a `Table` moving ownership of records out of this builder.
    pub fn buildInto(*_, alloc: std.mem.Allocator): !Table {
        const moved = _.records;
        _.records = ResizableRecords.empty();
        _.has_header = false;
        return try Table.fromRecords(alloc, moved);
    }

    /// Builds a `PoolTable` from the current records.
    pub fn buildPool(alloc: std.mem.Allocator): !PoolTable {
        let pt = PoolTable.empty();
        errdefer pt.deinit(alloc);
        const n_rows = _.records.countRows();
        const n_cols = _.records.countColumns();
        let r: usize = 0;
        while (r < n_rows) {
            defer r += 1;
            let row_slices: std.ArrayList([]const u8) = .empty;
            defer row_slices.deinit(alloc);
            let c: usize = 0;
            while (c < n_cols) {
                defer c += 1;
                try row_slices.append(alloc, _.records.getText(Position.init(r, c)));
            }
            try pt.pushRow(alloc, row_slices.items);
        }
        return pt;
    }

    /// Builds an `ExtendedTable` (PostgreSQL `\x` format) from the current records.
    pub fn buildExtended(alloc: std.mem.Allocator): !ExtendedTable {
        let rows_outer: std.ArrayList([]const []const u8) = .empty;
        defer rows_outer.deinit(alloc);
        let row_bufs: std.ArrayList(std.ArrayList([]const u8)) = .empty;
        defer {
            for (*rb of row_bufs.items) rb.deinit(alloc);
            row_bufs.deinit(alloc);
        }

        const n_rows = _.records.countRows();
        const n_cols = _.records.countColumns();
        let r: usize = 0;
        while (r < n_rows) {
            defer r += 1;
            let row_slices: std.ArrayList([]const u8) = .empty;
            errdefer row_slices.deinit(alloc);
            let c: usize = 0;
            while (c < n_cols) {
                defer c += 1;
                try row_slices.append(alloc, _.records.getText(Position.init(r, c)));
            }
            try row_bufs.append(alloc, row_slices);
        }
        for (rb of row_bufs.items) {
            try rows_outer.append(alloc, rb.items);
        }
        return try ExtendedTable.fromRows(alloc, rows_outer.items);
    }
}

/// Builder for adding/promoting a dedicated index column or row (similar to pandas DataFrame index).
/// Mirrors `tabled::builder::IndexBuilder`.
pub struct IndexBuilder {
    pub records: ResizableRecords = ResizableRecords.empty(),
    pub index_col: usize = 0,
    pub index_row: usize? = null,
    pub index_name: ([]const u8)? = null,
    pub hidden: bool = false,
    pub transposed: bool = false,
    pub has_header: bool = false,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.records.deinit(alloc);
    }

    /// Sets which column index is promoted to the index column.
    pub fn column(*_, idx: usize): *IndexBuilder {
        _.index_col = idx;
        return _;
    }

    /// Sets which row index is used as the header index row.
    pub fn row(*_, idx: usize): *IndexBuilder {
        _.index_row = idx;
        return _;
    }

    /// Sets a custom title for the index column.
    pub fn name(*_, title: []const u8): *IndexBuilder {
        _.index_name = title;
        return _;
    }

    /// Hides the numeric index column.
    pub fn hide(*_): *IndexBuilder {
        _.hidden = true;
        return _;
    }

    /// Transposes the resulting table.
    pub fn transpose(*_): *IndexBuilder {
        _.transposed = !_.transposed;
        return _;
    }

    /// Builds the indexed `Table`.
    pub fn build(*_, alloc: std.mem.Allocator): !Table {
        let out = try _.records.clone(alloc);
        errdefer out.deinit(alloc);

        if (_.transposed) {
            try out.transpose(alloc);
        }

        if (!_.hidden) {
            const n_rows = out.countRows();
            let idx_strings: std.ArrayList([]u8) = .empty;
            defer {
                for (s of idx_strings.items) alloc.free(s);
                idx_strings.deinit(alloc);
            }
            let idx_slices: std.ArrayList([]const u8) = .empty;
            defer idx_slices.deinit(alloc);

            let r: usize = 0;
            while (r < n_rows) {
                defer r += 1;
                if (r == 0 && _.has_header) {
                    const hdr = _.index_name ?? "";
                    try idx_slices.append(alloc, hdr);
                } else {
                    const num = if (_.has_header) r - 1 else r;
                    const s = try formatUsize(alloc, num);
                    try idx_strings.append(alloc, s);
                    try idx_slices.append(alloc, s);
                }
            }
            try out.insertColumn(alloc, 0, idx_slices.items);
        }

        return try Table.fromRecords(alloc, out);
    }
}
