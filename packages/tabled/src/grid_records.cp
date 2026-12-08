// Grid record wrappers and resizable record storage for `tabled`.
// Ported from `tabled/src/grid/records/{mod.rs, empty_records.rs, records_mut.rs, resizable.rs}`
// and `tabled/src/grid/records/into_records/{buf_records.rs, limit_row_records.rs, limit_column_records.rs, skip_row_records.rs, truncate_records.rs}`.

const std = @import("std");
import {
    IterRecords,
    Position,
    Text,
    VecRecords,
    countLines,
    getLineAt,
    getLineWidth,
    getTextWidth,
} from "../../papergrid/src/index.cp";
import { truncateMultiline } from "./util.cp";

/// Empty records with a fixed logical shape `(rows, cols)` where every cell is `""`.
/// Mirrors `tabled::grid::records::EmptyRecords`.
pub struct EmptyRecords {
    pub rows: usize = 0,
    pub cols: usize = 0,

    pub static fn init(rows: usize, cols: usize): EmptyRecords {
        return EmptyRecords { .rows = rows, .cols = cols };
    }

    pub static fn empty(): EmptyRecords {
        return EmptyRecords {};
    }

    pub fn countRows(): usize {
        return _.rows;
    }

    pub fn countColumns(): usize {
        return _.cols;
    }

    pub fn hintCountRows(): usize? {
        return _.rows;
    }

    pub fn isEmpty(): bool {
        return _.rows == 0 || _.cols == 0;
    }

    pub fn getText(pos: Position): []const u8 {
        * = pos;
        return "";
    }

    pub fn getWidth(pos: Position): usize {
        * = pos;
        return 0;
    }

    pub fn countLines(pos: Position): usize {
        * = pos;
        return 1;
    }

    pub fn getLine(pos: Position, line: usize): []const u8 {
        * = pos;
        * = line;
        return "";
    }

    pub fn getLineWidth(pos: Position, line: usize): usize {
        * = pos;
        * = line;
        return 0;
    }

    pub fn pushRow(*_) {
        _.rows += 1;
    }

    pub fn pushColumn(*_) {
        _.cols += 1;
    }

    pub fn removeRow(*_, row: usize) {
        if (row < _.rows && _.rows > 0) {
            _.rows -= 1;
        }
    }

    pub fn removeColumn(*_, col: usize) {
        if (col < _.cols && _.cols > 0) {
            _.cols -= 1;
        }
    }
}

/// Buffered records that sniff the first `buf_size` rows of an underlying `IterRecords`
/// to estimate column widths before streaming the rest.
/// Mirrors `tabled::grid::records::into_records::BufRecords`.
pub struct BufRecords {
    pub inner: IterRecords,
    pub sniff_limit: usize,

    pub static fn init(inner: IterRecords, sniff_limit: usize): BufRecords {
        return BufRecords {
            .inner = inner,
            .sniff_limit = sniff_limit,
        };
    }

    pub fn countColumns(): usize {
        return _.inner.countColumns();
    }

    pub fn countRows(): usize {
        return _.inner.countRows();
    }

    pub fn hintCountRows(): usize? {
        return _.inner.hintCountRows();
    }

    pub fn sniffedRowCount(): usize {
        const total = _.inner.countRows();
        return if (_.sniff_limit < total) _.sniff_limit else total;
    }

    pub fn getText(pos: Position): []const u8 {
        return _.inner.getText(pos);
    }

    pub fn getWidth(pos: Position): usize {
        return _.inner.getWidth(pos);
    }

    pub fn countLines(pos: Position): usize {
        return _.inner.countLines(pos);
    }

    pub fn getLine(pos: Position, line: usize): []const u8 {
        return _.inner.getLine(pos, line);
    }

    pub fn getLineWidth(pos: Position, line: usize): usize {
        return _.inner.getLineWidth(pos, line);
    }

    /// Materializes up to `sniff_limit` rows into a `VecRecords` for width estimation.
    pub fn materializeSniffed(alloc: std.mem.Allocator): !VecRecords {
        let recs = VecRecords.empty();
        errdefer recs.deinit(alloc);
        const n_rows = _.sniffedRowCount();
        const n_cols = _.countColumns();
        let r: usize = 0;
        while (r < n_rows) {
            defer r += 1;
            let row_list: std.ArrayList([]const u8) = .empty;
            defer row_list.deinit(alloc);
            let c: usize = 0;
            while (c < n_cols) {
                defer c += 1;
                try row_list.append(alloc, _.getText(Position.init(r, c)));
            }
            try recs.pushRowOwned(alloc, row_list.items);
        }
        return recs;
    }
}

/// Limits the number of rows exposed from an underlying `IterRecords`.
/// Mirrors `tabled::grid::records::into_records::LimitRows`.
pub struct LimitRowRecords {
    pub inner: IterRecords,
    pub limit: usize,

    pub static fn init(inner: IterRecords, limit: usize): LimitRowRecords {
        return LimitRowRecords {
            .inner = inner,
            .limit = limit,
        };
    }

    pub fn countRows(): usize {
        const n = _.inner.countRows();
        return if (_.limit < n) _.limit else n;
    }

    pub fn countColumns(): usize {
        return _.inner.countColumns();
    }

    pub fn hintCountRows(): usize? {
        return _.countRows();
    }

    pub fn getText(pos: Position): []const u8 {
        if (pos.row >= _.limit) return "";
        return _.inner.getText(pos);
    }

    pub fn getWidth(pos: Position): usize {
        if (pos.row >= _.limit) return 0;
        return _.inner.getWidth(pos);
    }

    pub fn countLines(pos: Position): usize {
        if (pos.row >= _.limit) return 1;
        return _.inner.countLines(pos);
    }
}

/// Limits the number of columns exposed from an underlying `IterRecords`.
/// Mirrors `tabled::grid::records::into_records::LimitColumns`.
pub struct LimitColumnRecords {
    pub inner: IterRecords,
    pub limit: usize,

    pub static fn init(inner: IterRecords, limit: usize): LimitColumnRecords {
        return LimitColumnRecords {
            .inner = inner,
            .limit = limit,
        };
    }

    pub fn countRows(): usize {
        return _.inner.countRows();
    }

    pub fn countColumns(): usize {
        const n = _.inner.countColumns();
        return if (_.limit < n) _.limit else n;
    }

    pub fn hintCountRows(): usize? {
        return _.inner.hintCountRows();
    }

    pub fn getText(pos: Position): []const u8 {
        if (pos.col >= _.limit) return "";
        return _.inner.getText(pos);
    }

    pub fn getWidth(pos: Position): usize {
        if (pos.col >= _.limit) return 0;
        return _.inner.getWidth(pos);
    }

    pub fn countLines(pos: Position): usize {
        if (pos.col >= _.limit) return 1;
        return _.inner.countLines(pos);
    }
}

/// Skips the first `skip` rows of an underlying `IterRecords`.
/// Mirrors `tabled::grid::records::into_records::SkipRows`.
pub struct SkipRowRecords {
    pub inner: IterRecords,
    pub skip: usize,

    pub static fn init(inner: IterRecords, skip: usize): SkipRowRecords {
        return SkipRowRecords {
            .inner = inner,
            .skip = skip,
        };
    }

    pub fn countRows(): usize {
        const n = _.inner.countRows();
        if (_.skip >= n) return 0;
        return n - _.skip;
    }

    pub fn countColumns(): usize {
        return _.inner.countColumns();
    }

    pub fn hintCountRows(): usize? {
        return _.countRows();
    }

    pub fn getText(pos: Position): []const u8 {
        return _.inner.getText(Position.init(pos.row + _.skip, pos.col));
    }

    pub fn getWidth(pos: Position): usize {
        return _.inner.getWidth(Position.init(pos.row + _.skip, pos.col));
    }

    pub fn countLines(pos: Position): usize {
        return _.inner.countLines(Position.init(pos.row + _.skip, pos.col));
    }
}

/// Truncates every cell in an underlying `VecRecords` to at most `max_width` display columns.
/// Mirrors `tabled::grid::records::into_records::TruncateContent`.
pub struct TruncateRecords {
    pub inner: VecRecords,
    pub max_width: usize,

    pub static fn fromRecords(
        alloc: std.mem.Allocator,
        src: *const VecRecords,
        max_width: usize,
        suffix: []const u8,
    ): !TruncateRecords {
        let out = VecRecords.empty();
        errdefer out.deinit(alloc);

        const n_rows = src.countRows();
        const n_cols = src.countColumns();
        let r: usize = 0;
        while (r < n_rows) {
            defer r += 1;
            let row_cells: std.ArrayList([]u8) = .empty;
            defer {
                for (s of row_cells.items) alloc.free(s);
                row_cells.deinit(alloc);
            }
            let row_slices: std.ArrayList([]const u8) = .empty;
            defer row_slices.deinit(alloc);

            let c: usize = 0;
            while (c < n_cols) {
                defer c += 1;
                const orig = src.getText(Position.init(r, c));
                const trunc = try truncateMultiline(alloc, orig, max_width, suffix, null);
                try row_cells.append(alloc, trunc);
                try row_slices.append(alloc, trunc);
            }
            try out.pushRowOwned(alloc, row_slices.items);
        }

        return TruncateRecords {
            .inner = out,
            .max_width = max_width,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.inner.deinit(alloc);
    }

    pub fn countRows(): usize {
        return _.inner.countRows();
    }

    pub fn countColumns(): usize {
        return _.inner.countColumns();
    }

    pub fn getText(pos: Position): []const u8 {
        return _.inner.getText(pos);
    }
}

/// Full-featured mutable, resizable 2D record table wrapping `papergrid.VecRecords`.
/// Implements all operations from `tabled::grid::records::{Records, ExactRecords, RecordsMut, Resizable}`.
pub struct ResizableRecords {
    pub inner: VecRecords,

    /// Creates an empty `ResizableRecords`.
    pub static fn empty(): ResizableRecords {
        return ResizableRecords {
            .inner = VecRecords.empty(),
        };
    }

    /// Creates `ResizableRecords` wrapping an existing `VecRecords`.
    pub static fn fromVecRecords(recs: VecRecords): ResizableRecords {
        return ResizableRecords {
            .inner = recs,
        };
    }

    /// Creates `ResizableRecords` from a 2D slice of string slices (owning all copies).
    pub static fn fromSlices(alloc: std.mem.Allocator, rows: []const []const []const u8): !ResizableRecords {
        let recs = try VecRecords.fromSlicesOwned(alloc, rows);
        return ResizableRecords {
            .inner = recs,
        };
    }

    /// Creates `ResizableRecords` with `rows` rows and `cols` columns filled with `fill`.
    pub static fn filled(alloc: std.mem.Allocator, rows: usize, cols: usize, fill: []const u8): !ResizableRecords {
        let res = ResizableRecords.empty();
        errdefer res.deinit(alloc);
        let r: usize = 0;
        while (r < rows) {
            defer r += 1;
            let row_slices: std.ArrayList([]const u8) = .empty;
            defer row_slices.deinit(alloc);
            let c: usize = 0;
            while (c < cols) {
                defer c += 1;
                try row_slices.append(alloc, fill);
            }
            try res.inner.pushRowOwned(alloc, row_slices.items);
        }
        return res;
    }

    /// Releases all memory owned by this record store.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.inner.deinit(alloc);
    }

    /// Deep-clones all rows and cells.
    pub fn clone(alloc: std.mem.Allocator): !ResizableRecords {
        let out = ResizableRecords.empty();
        errdefer out.deinit(alloc);
        const n_rows = _.countRows();
        const n_cols = _.countColumns();
        let r: usize = 0;
        while (r < n_rows) {
            defer r += 1;
            let row_slices: std.ArrayList([]const u8) = .empty;
            defer row_slices.deinit(alloc);
            let c: usize = 0;
            while (c < n_cols) {
                defer c += 1;
                try row_slices.append(alloc, _.getText(Position.init(r, c)));
            }
            try out.inner.pushRowOwned(alloc, row_slices.items);
        }
        return out;
    }

    // ---- Queries ----

    pub fn countRows(): usize {
        return _.inner.countRows();
    }

    pub fn countColumns(): usize {
        return _.inner.countColumns();
    }

    pub fn isEmpty(): bool {
        return _.inner.countRows() == 0 || _.inner.countColumns() == 0;
    }

    pub fn hintCountRows(): usize? {
        return _.inner.hintCountRows();
    }

    pub fn getText(pos: Position): []const u8 {
        return _.inner.getText(pos);
    }

    pub fn getWidth(pos: Position): usize {
        return _.inner.getWidth(pos);
    }

    pub fn countLines(pos: Position): usize {
        return _.inner.countLines(pos);
    }

    pub fn getLine(pos: Position, line: usize): []const u8 {
        return _.inner.getLine(pos, line);
    }

    pub fn getLineWidth(pos: Position, line: usize): usize {
        return _.inner.getLineWidth(pos, line);
    }

    pub fn asVecRecords(*_): *const VecRecords {
        return &_.inner;
    }

    pub fn asVecRecordsMut(*_): *VecRecords {
        return &_.inner;
    }

    // ---- Cell Mutation ----

    /// Updates cell text at `pos` (duplicating `new_text` so it is owned).
    pub fn setCell(*_, alloc: std.mem.Allocator, pos: Position, new_text: []const u8): !void {
        if (pos.row >= _.inner.data.items.len) return;
        const row_list = &_.inner.data.items[pos.row];
        if (pos.col >= row_list.items.len) return;
        row_list.items[pos.col].deinit(alloc);
        row_list.items[pos.col] = try Text.initOwned(alloc, new_text);
    }

    /// Swaps the contents of two cells `lhs` and `rhs`.
    pub fn swap(*_, lhs: Position, rhs: Position) {
        if (lhs.row >= _.inner.data.items.len || rhs.row >= _.inner.data.items.len) return;
        if (lhs.col >= _.inner.data.items[lhs.row].items.len || rhs.col >= _.inner.data.items[rhs.row].items.len) return;
        const tmp = _.inner.data.items[lhs.row].items[lhs.col];
        _.inner.data.items[lhs.row].items[lhs.col] = _.inner.data.items[rhs.row].items[rhs.col];
        _.inner.data.items[rhs.row].items[rhs.col] = tmp;
    }

    // ---- Row Operations ----

    /// Appends a new row at the bottom, padding existing rows or the new row with `""` to stay rectangular.
    pub fn pushRow(*_, alloc: std.mem.Allocator, cells: []const []const u8): !void {
        const target_cols = if (cells.len > _.inner.count_cols) cells.len else _.inner.count_cols;

        // Pad existing rows if new row is wider
        if (target_cols > _.inner.count_cols) {
            let r: usize = 0;
            while (r < _.inner.data.items.len) {
                defer r += 1;
                while (_.inner.data.items[r].items.len < target_cols) {
                    try _.inner.data.items[r].append(alloc, Text.empty());
                }
            }
            _.inner.count_cols = target_cols;
        }

        let row_vec: std.ArrayList(Text) = .empty;
        errdefer {
            for (*t of row_vec.items) t.deinit(alloc);
            row_vec.deinit(alloc);
        }
        try row_vec.ensureTotalCapacity(alloc, target_cols);

        let c: usize = 0;
        while (c < target_cols) {
            defer c += 1;
            const text_val = if (c < cells.len) cells[c] else "";
            try row_vec.append(alloc, try Text.initOwned(alloc, text_val));
        }

        try _.inner.data.append(alloc, row_vec);
        _.inner.count_rows = _.inner.data.items.len;
    }

    /// Appends a blank row of `""` cells.
    pub fn pushEmptyRow(*_, alloc: std.mem.Allocator): !void {
        let row_vec: std.ArrayList(Text) = .empty;
        errdefer {
            for (*t of row_vec.items) t.deinit(alloc);
            row_vec.deinit(alloc);
        }
        let c: usize = 0;
        while (c < _.inner.count_cols) {
            defer c += 1;
            try row_vec.append(alloc, Text.empty());
        }
        try _.inner.data.append(alloc, row_vec);
        _.inner.count_rows = _.inner.data.items.len;
    }

    /// Inserts a row at index `index` (clamped to `countRows()`).
    pub fn insertRow(*_, alloc: std.mem.Allocator, index: usize, cells: []const []const u8): !void {
        const target_cols = if (cells.len > _.inner.count_cols) cells.len else _.inner.count_cols;

        if (target_cols > _.inner.count_cols) {
            let r: usize = 0;
            while (r < _.inner.data.items.len) {
                defer r += 1;
                while (_.inner.data.items[r].items.len < target_cols) {
                    try _.inner.data.items[r].append(alloc, Text.empty());
                }
            }
            _.inner.count_cols = target_cols;
        }

        let row_vec: std.ArrayList(Text) = .empty;
        errdefer {
            for (*t of row_vec.items) t.deinit(alloc);
            row_vec.deinit(alloc);
        }
        try row_vec.ensureTotalCapacity(alloc, target_cols);

        let c: usize = 0;
        while (c < target_cols) {
            defer c += 1;
            const text_val = if (c < cells.len) cells[c] else "";
            try row_vec.append(alloc, try Text.initOwned(alloc, text_val));
        }

        const pos = if (index > _.inner.data.items.len) _.inner.data.items.len else index;
        try _.inner.data.insert(alloc, pos, row_vec);
        _.inner.count_rows = _.inner.data.items.len;
    }

    /// Inserts an empty row at `index`.
    pub fn insertEmptyRow(*_, alloc: std.mem.Allocator, index: usize): !void {
        const empty_list: std.ArrayList([]const u8) = .empty;
        try _.insertRow(alloc, index, empty_list.items);
    }

    /// Removes the row at `index`, freeing its cells.
    pub fn removeRow(*_, alloc: std.mem.Allocator, index: usize) {
        if (index >= _.inner.data.items.len) return;
        let removed = _.inner.data.orderedRemove(index);
        _.inner.count_rows = _.inner.data.items.len;
        for (*t of removed.items) {
            t.deinit(alloc);
        }
        removed.deinit(alloc);
    }

    /// Swaps two rows `lhs` and `rhs`.
    pub fn swapRow(*_, lhs: usize, rhs: usize) {
        if (lhs >= _.inner.data.items.len || rhs >= _.inner.data.items.len || lhs == rhs) return;
        const tmp = _.inner.data.items[lhs];
        _.inner.data.items[lhs] = _.inner.data.items[rhs];
        _.inner.data.items[rhs] = tmp;
    }

    /// Truncates the record table to at most `len` rows.
    pub fn truncateRows(*_, alloc: std.mem.Allocator, len: usize) {
        while (_.inner.data.items.len > len) {
            _.removeRow(alloc, _.inner.data.items.len - 1);
        }
    }

    // ---- Column Operations ----

    /// Appends a new column on the right with values from `cells` (padded with `""`).
    pub fn pushColumn(*_, alloc: std.mem.Allocator, cells: []const []const u8): !void {
        if (_.inner.data.items.len == 0 && cells.len > 0) {
            let r: usize = 0;
            while (r < cells.len) {
                defer r += 1;
                let row_vec: std.ArrayList(Text) = .empty;
                errdefer {
                    for (*t of row_vec.items) t.deinit(alloc);
                    row_vec.deinit(alloc);
                }
                try row_vec.append(alloc, try Text.initOwned(alloc, cells[r]));
                try _.inner.data.append(alloc, row_vec);
            }
            _.inner.count_rows = _.inner.data.items.len;
            _.inner.count_cols = 1;
            return;
        }

        // If `cells` has more rows than existing table, append empty rows first
        while (_.inner.data.items.len < cells.len) {
            try _.pushEmptyRow(alloc);
        }

        let r: usize = 0;
        while (r < _.inner.data.items.len) {
            defer r += 1;
            const val = if (r < cells.len) cells[r] else "";
            try _.inner.data.items[r].append(alloc, try Text.initOwned(alloc, val));
        }
        _.inner.count_cols += 1;
    }

    /// Appends an empty column on the right.
    pub fn pushEmptyColumn(*_, alloc: std.mem.Allocator): !void {
        let r: usize = 0;
        while (r < _.inner.data.items.len) {
            defer r += 1;
            try _.inner.data.items[r].append(alloc, Text.empty());
        }
        _.inner.count_cols += 1;
    }

    /// Inserts a column at index `index` (clamped to `countColumns()`).
    pub fn insertColumn(*_, alloc: std.mem.Allocator, index: usize, cells: []const []const u8): !void {
        if (_.inner.data.items.len == 0 && cells.len > 0) {
            try _.pushColumn(alloc, cells);
            return;
        }
        while (_.inner.data.items.len < cells.len) {
            try _.pushEmptyRow(alloc);
        }
        const col_pos = if (index > _.inner.count_cols) _.inner.count_cols else index;
        let r: usize = 0;
        while (r < _.inner.data.items.len) {
            defer r += 1;
            const val = if (r < cells.len) cells[r] else "";
            try _.inner.data.items[r].insert(alloc, col_pos, try Text.initOwned(alloc, val));
        }
        _.inner.count_cols += 1;
    }

    /// Inserts an empty column at `index`.
    pub fn insertEmptyColumn(*_, alloc: std.mem.Allocator, index: usize): !void {
        const empty_list: std.ArrayList([]const u8) = .empty;
        try _.insertColumn(alloc, index, empty_list.items);
    }

    /// Removes the column at `index`, freeing its cells.
    pub fn removeColumn(*_, alloc: std.mem.Allocator, index: usize) {
        if (index >= _.inner.count_cols) return;
        let r: usize = 0;
        while (r < _.inner.data.items.len) {
            defer r += 1;
            if (index < _.inner.data.items[r].items.len) {
                let removed = _.inner.data.items[r].orderedRemove(index);
                removed.deinit(alloc);
            }
        }
        if (_.inner.count_cols > 0) {
            _.inner.count_cols -= 1;
        }
    }

    /// Swaps two columns `lhs` and `rhs`.
    pub fn swapColumn(*_, lhs: usize, rhs: usize) {
        if (lhs >= _.inner.count_cols || rhs >= _.inner.count_cols || lhs == rhs) return;
        let r: usize = 0;
        while (r < _.inner.data.items.len) {
            defer r += 1;
            let row_items = _.inner.data.items[r].items;
            if (lhs < row_items.len && rhs < row_items.len) {
                const tmp = row_items[lhs];
                row_items[lhs] = row_items[rhs];
                row_items[rhs] = tmp;
            }
        }
    }

    /// Truncates the record table to at most `len` columns.
    pub fn truncateColumns(*_, alloc: std.mem.Allocator, len: usize) {
        while (_.inner.count_cols > len) {
            _.removeColumn(alloc, _.inner.count_cols - 1);
        }
    }

    /// Clears all rows and resets column count to 0.
    pub fn clear(*_, alloc: std.mem.Allocator) {
        for (*row of _.inner.data.items) {
            for (*t of row.items) {
                t.deinit(alloc);
            }
            row.deinit(alloc);
        }
        _.inner.data.clearRetainingCapacity();
        _.inner.count_rows = 0;
        _.inner.count_cols = 0;
    }

    // ---- Geometric Transformations ----

    /// Transposes rows and columns in-place (a `R x C` table becomes `C x R`).
    pub fn transpose(*_, alloc: std.mem.Allocator): !void {
        const old_rows = _.countRows();
        const old_cols = _.countColumns();
        if (old_rows == 0 || old_cols == 0) {
            return;
        }

        let new_recs = ResizableRecords.empty();
        errdefer new_recs.deinit(alloc);

        let c: usize = 0;
        while (c < old_cols) {
            defer c += 1;
            let row_slices: std.ArrayList([]const u8) = .empty;
            defer row_slices.deinit(alloc);
            let r: usize = 0;
            while (r < old_rows) {
                defer r += 1;
                try row_slices.append(alloc, _.getText(Position.init(r, c)));
            }
            try new_recs.pushRow(alloc, row_slices.items);
        }

        _.deinit(alloc);
        _.* = new_recs;
    }

    /// Reverses the order of rows in-place.
    pub fn reverseRows(*_) {
        const n = _.inner.data.items.len;
        if (n < 2) return;
        let lo: usize = 0;
        let hi: usize = n - 1;
        while (lo < hi) {
            _.swapRow(lo, hi);
            lo += 1;
            hi -= 1;
        }
    }

    /// Reverses the order of columns in-place.
    pub fn reverseColumns(*_) {
        const n = _.inner.count_cols;
        if (n < 2) return;
        let lo: usize = 0;
        let hi: usize = n - 1;
        while (lo < hi) {
            _.swapColumn(lo, hi);
            lo += 1;
            hi -= 1;
        }
    }

    /// Rotates the table 90 degrees counter-clockwise (`Rotate::Left`).
    pub fn rotateLeft(*_, alloc: std.mem.Allocator): !void {
        const old_rows = _.countRows();
        const old_cols = _.countColumns();
        if (old_rows == 0 || old_cols == 0) return;

        let new_recs = ResizableRecords.empty();
        errdefer new_recs.deinit(alloc);

        let c_rev: usize = 0;
        while (c_rev < old_cols) {
            defer c_rev += 1;
            const c = old_cols - 1 - c_rev;
            let row_slices: std.ArrayList([]const u8) = .empty;
            defer row_slices.deinit(alloc);
            let r: usize = 0;
            while (r < old_rows) {
                defer r += 1;
                try row_slices.append(alloc, _.getText(Position.init(r, c)));
            }
            try new_recs.pushRow(alloc, row_slices.items);
        }

        _.deinit(alloc);
        _.* = new_recs;
    }

    /// Rotates the table 90 degrees clockwise (`Rotate::Right`).
    pub fn rotateRight(*_, alloc: std.mem.Allocator): !void {
        const old_rows = _.countRows();
        const old_cols = _.countColumns();
        if (old_rows == 0 || old_cols == 0) return;

        let new_recs = ResizableRecords.empty();
        errdefer new_recs.deinit(alloc);

        let c: usize = 0;
        while (c < old_cols) {
            defer c += 1;
            let row_slices: std.ArrayList([]const u8) = .empty;
            defer row_slices.deinit(alloc);
            let r_rev: usize = 0;
            while (r_rev < old_rows) {
                defer r_rev += 1;
                const r = old_rows - 1 - r_rev;
                try row_slices.append(alloc, _.getText(Position.init(r, c)));
            }
            try new_recs.pushRow(alloc, row_slices.items);
        }

        _.deinit(alloc);
        _.* = new_recs;
    }

    /// Flips the table vertically (`Rotate::Top` / `Rotate::Bottom` — reverses rows).
    pub fn rotateTop(*_) {
        _.reverseRows();
    }

    /// Flips the table vertically (`Rotate::Bottom` — reverses rows).
    pub fn rotateBottom(*_) {
        _.reverseRows();
    }

    /// Extracts a sub-rectangle `[row_start..row_end) x [col_start..col_end)` in-place.
    pub fn extractRange(
        *_,
        alloc: std.mem.Allocator,
        row_start: usize,
        row_end: usize,
        col_start: usize,
        col_end: usize,
    ): !void {
        const n_rows = _.countRows();
        const n_cols = _.countColumns();
        const r0 = if (row_start > n_rows) n_rows else row_start;
        const r1 = if (row_end > n_rows) n_rows else row_end;
        const c0 = if (col_start > n_cols) n_cols else col_start;
        const c1 = if (col_end > n_cols) n_cols else col_end;

        let new_recs = ResizableRecords.empty();
        errdefer new_recs.deinit(alloc);

        if (r0 < r1 && c0 < c1) {
            let r = r0;
            while (r < r1) {
                defer r += 1;
                let row_slices: std.ArrayList([]const u8) = .empty;
                defer row_slices.deinit(alloc);
                let c = c0;
                while (c < c1) {
                    defer c += 1;
                    try row_slices.append(alloc, _.getText(Position.init(r, c)));
                }
                try new_recs.pushRow(alloc, row_slices.items);
            }
        }

        _.deinit(alloc);
        _.* = new_recs;
    }

    /// Appends another `ResizableRecords` horizontally (side by side), padding shorter height with `default_cell`.
    pub fn concatHorizontal(*_, alloc: std.mem.Allocator, other: *const ResizableRecords, default_cell: []const u8): !void {
        const my_rows = _.countRows();
        const other_rows = other.countRows();
        const max_rows = if (my_rows > other_rows) my_rows else other_rows;
        const my_cols = _.countColumns();
        const other_cols = other.countColumns();

        while (_.countRows() < max_rows) {
            let empty_row: std.ArrayList([]const u8) = .empty;
            defer empty_row.deinit(alloc);
            let c: usize = 0;
            while (c < my_cols) {
                defer c += 1;
                try empty_row.append(alloc, default_cell);
            }
            try _.pushRow(alloc, empty_row.items);
        }

        let r: usize = 0;
        while (r < max_rows) {
            defer r += 1;
            let c: usize = 0;
            while (c < other_cols) {
                defer c += 1;
                const val = if (r < other_rows) other.getText(Position.init(r, c)) else default_cell;
                try _.inner.data.items[r].append(alloc, try Text.initOwned(alloc, val));
            }
        }
        _.inner.count_cols = my_cols + other_cols;
    }

    /// Appends another `ResizableRecords` vertically (stacked below), padding narrower width with `default_cell`.
    pub fn concatVertical(*_, alloc: std.mem.Allocator, other: *const ResizableRecords, default_cell: []const u8): !void {
        const my_cols = _.countColumns();
        const other_cols = other.countColumns();
        const max_cols = if (my_cols > other_cols) my_cols else other_cols;

        if (max_cols > my_cols) {
            let r: usize = 0;
            while (r < _.inner.data.items.len) {
                defer r += 1;
                while (_.inner.data.items[r].items.len < max_cols) {
                    try _.inner.data.items[r].append(alloc, try Text.initOwned(alloc, default_cell));
                }
            }
            _.inner.count_cols = max_cols;
        }

        let r: usize = 0;
        while (r < other.countRows()) {
            defer r += 1;
            let row_slices: std.ArrayList([]const u8) = .empty;
            defer row_slices.deinit(alloc);
            let c: usize = 0;
            while (c < max_cols) {
                defer c += 1;
                const val = if (c < other_cols) other.getText(Position.init(r, c)) else default_cell;
                try row_slices.append(alloc, val);
            }
            try _.pushRow(alloc, row_slices.items);
        }
    }
}
