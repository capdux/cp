// Relational & structural table transformations: TableJoin (inner/left/right/outer),
// TableDeduplicate, TableNormalize (select/reorder/rename/fill/trim), and TableWindow (head/tail/slice/sample).

const std = @import("std");
import { copyStruct } from "./util.cp";
import { Position } from "../../papergrid/src/index.cp";
import { Builder } from "./builder.cp";
import { Table } from "./tables.cp";

/// Join kind for `TableJoin`.
pub enum JoinKind {
    Inner,
    Left,
    Right,
    FullOuter,
}

/// Relational hash-free join between two `Table`s on specified key columns.
pub struct TableJoin {
    pub kind: JoinKind = .Inner,
    pub lhs_key_col: usize = 0,
    pub rhs_key_col: usize = 0,
    pub has_header: bool = true,
    pub missing_fill: []const u8 = "",

    pub static fn inner(lhs_col: usize, rhs_col: usize): TableJoin {
        return TableJoin { .kind = .Inner, .lhs_key_col = lhs_col, .rhs_key_col = rhs_col };
    }

    pub static fn left(lhs_col: usize, rhs_col: usize): TableJoin {
        return TableJoin { .kind = .Left, .lhs_key_col = lhs_col, .rhs_key_col = rhs_col };
    }

    pub static fn right(lhs_col: usize, rhs_col: usize): TableJoin {
        return TableJoin { .kind = .Right, .lhs_key_col = lhs_col, .rhs_key_col = rhs_col };
    }

    pub static fn fullOuter(lhs_col: usize, rhs_col: usize): TableJoin {
        return TableJoin { .kind = .FullOuter, .lhs_key_col = lhs_col, .rhs_key_col = rhs_col };
    }

    pub fn withMissingFill(fill: []const u8): TableJoin {
        let copy = copyStruct(TableJoin, _);
        copy.missing_fill = fill;
        return copy;
    }

    pub fn execute(alloc: std.mem.Allocator, lhs: *const Table, rhs: *const Table): !Table {
        let b = Builder.new();
        defer b.deinit(alloc);

        const l_rows = lhs.countRows();
        const l_cols = lhs.countColumns();
        const r_rows = rhs.countRows();
        const r_cols = rhs.countColumns();
        if (l_cols == 0 || r_cols == 0) return try Table.empty(alloc);
        if (_.lhs_key_col >= l_cols || _.rhs_key_col >= r_cols) return try Table.empty(alloc);

        const start_row: usize = if (_.has_header) 1 else 0;

        // Build combined header (lhs columns + rhs non-key columns)
        if (_.has_header && l_rows > 0 && r_rows > 0) {
            let hdr: std.ArrayList([]const u8) = .empty;
            defer hdr.deinit(alloc);
            let lc: usize = 0;
            while (lc < l_cols) {
                defer lc += 1;
                try hdr.append(alloc, lhs.records.getText(Position.init(0, lc)));
            }
            let rc: usize = 0;
            while (rc < r_cols) {
                defer rc += 1;
                if (rc == _.rhs_key_col) continue;
                try hdr.append(alloc, rhs.records.getText(Position.init(0, rc)));
            }
            * = try b.pushRecord(alloc, hdr.items);
        }

        let rhs_matched = try alloc.alloc(bool, r_rows);
        defer alloc.free(rhs_matched);
        @memset(rhs_matched, false);

        // Scan lhs rows
        let lr = start_row;
        while (lr < l_rows) {
            defer lr += 1;
            const lkey = lhs.records.getText(Position.init(lr, _.lhs_key_col));
            let matched_any = false;

            let rr = start_row;
            while (rr < r_rows) {
                defer rr += 1;
                const rkey = rhs.records.getText(Position.init(rr, _.rhs_key_col));
                if (std.mem.eql(u8, lkey, rkey)) {
                    matched_any = true;
                    rhs_matched[rr] = true;
                    try appendJoinedRow(alloc, &b, lhs, rhs, lr, rr, _.rhs_key_col);
                }
            }

            if (!matched_any && (_.kind == .Left || _.kind == .FullOuter)) {
                try appendLeftOnlyRow(alloc, &b, lhs, lr, r_cols, _.rhs_key_col, _.missing_fill);
            }
        }

        // Unmatched rhs rows for Right / FullOuter joins
        if (_.kind == .Right || _.kind == .FullOuter) {
            let rr = start_row;
            while (rr < r_rows) {
                defer rr += 1;
                if (!rhs_matched[rr]) {
                    try appendRightOnlyRow(alloc, &b, rhs, rr, l_cols, _.lhs_key_col, _.rhs_key_col, _.missing_fill);
                }
            }
        }

        return try b.build(alloc);
    }
}

fn appendJoinedRow(
    alloc: std.mem.Allocator,
    b: *Builder,
    lhs: *const Table,
    rhs: *const Table,
    lr: usize,
    rr: usize,
    rhs_key_col: usize,
): !void {
    let row: std.ArrayList([]const u8) = .empty;
    defer row.deinit(alloc);
    let lc: usize = 0;
    while (lc < lhs.countColumns()) {
        defer lc += 1;
        try row.append(alloc, lhs.records.getText(Position.init(lr, lc)));
    }
    let rc: usize = 0;
    while (rc < rhs.countColumns()) {
        defer rc += 1;
        if (rc == rhs_key_col) continue;
        try row.append(alloc, rhs.records.getText(Position.init(rr, rc)));
    }
    * = try b.pushRecord(alloc, row.items);
}

fn appendLeftOnlyRow(
    alloc: std.mem.Allocator,
    b: *Builder,
    lhs: *const Table,
    lr: usize,
    r_cols: usize,
    rhs_key_col: usize,
    fill: []const u8,
): !void {
    let row: std.ArrayList([]const u8) = .empty;
    defer row.deinit(alloc);
    let lc: usize = 0;
    while (lc < lhs.countColumns()) {
        defer lc += 1;
        try row.append(alloc, lhs.records.getText(Position.init(lr, lc)));
    }
    let rc: usize = 0;
    while (rc < r_cols) {
        defer rc += 1;
        if (rc == rhs_key_col) continue;
        try row.append(alloc, fill);
    }
    * = try b.pushRecord(alloc, row.items);
}

fn appendRightOnlyRow(
    alloc: std.mem.Allocator,
    b: *Builder,
    rhs: *const Table,
    rr: usize,
    l_cols: usize,
    lhs_key_col: usize,
    rhs_key_col: usize,
    fill: []const u8,
): !void {
    let row: std.ArrayList([]const u8) = .empty;
    defer row.deinit(alloc);
    let lc: usize = 0;
    while (lc < l_cols) {
        defer lc += 1;
        if (lc == lhs_key_col) {
            try row.append(alloc, rhs.records.getText(Position.init(rr, rhs_key_col)));
        } else {
            try row.append(alloc, fill);
        }
    }
    let rc: usize = 0;
    while (rc < rhs.countColumns()) {
        defer rc += 1;
        if (rc == rhs_key_col) continue;
        try row.append(alloc, rhs.records.getText(Position.init(rr, rc)));
    }
    * = try b.pushRecord(alloc, row.items);
}

/// Deduplicates rows in a `Table` by a key column or by full row equality.
pub struct TableDeduplicate {
    /// Removes duplicate rows sharing the same value in `col`, keeping the first occurrence.
    pub static fn byColumn(alloc: std.mem.Allocator, table: *Table, col: usize, keep_header: bool): !usize {
        if (col >= table.countColumns()) return 0;
        const start: usize = if (keep_header) 1 else 0;
        let seen: std.StringHashMapUnmanaged(void) = .{};
        defer seen.deinit(alloc);

        let to_remove: std.ArrayList(usize) = .empty;
        defer to_remove.deinit(alloc);

        let r = start;
        while (r < table.countRows()) {
            defer r += 1;
            const key = table.records.getText(Position.init(r, col));
            if (seen.get(key) != null) {
                try to_remove.append(alloc, r);
            } else {
                try seen.put(alloc, key, std.mem.zeroes(void));
            }
        }

        // Remove in reverse order
        let i = to_remove.items.len;
        while (i > 0) {
            i -= 1;
            table.records.removeRow(alloc, to_remove.items[i]);
        }
        if (to_remove.items.len > 0) table.dims.clear();
        return to_remove.items.len;
    }

    /// Removes completely identical rows, keeping the first occurrence.
    pub static fn fullRows(alloc: std.mem.Allocator, table: *Table, keep_header: bool): !usize {
        const n_cols = table.countColumns();
        if (n_cols == 0) return 0;
        const start: usize = if (keep_header) 1 else 0;

        let keys: std.ArrayList([]u8) = .empty;
        defer {
            for (k of keys.items) alloc.free(k);
            keys.deinit(alloc);
        }
        let seen: std.StringHashMapUnmanaged(void) = .{};
        defer seen.deinit(alloc);
        let to_remove: std.ArrayList(usize) = .empty;
        defer to_remove.deinit(alloc);

        let r = start;
        while (r < table.countRows()) {
            defer r += 1;
            let kbuf: std.ArrayList(u8) = .empty;
            errdefer kbuf.deinit(alloc);
            let c: usize = 0;
            while (c < n_cols) {
                defer c += 1;
                if (c > 0) try kbuf.append(alloc, 0x1f); // ASCII unit separator
                try kbuf.appendSlice(alloc, table.records.getText(Position.init(r, c)));
            }
            const key = try kbuf.toOwnedSlice(alloc);
            if (seen.get(key) != null) {
                alloc.free(key);
                try to_remove.append(alloc, r);
            } else {
                try keys.append(alloc, key);
                try seen.put(alloc, key, std.mem.zeroes(void));
            }
        }

        let i = to_remove.items.len;
        while (i > 0) {
            i -= 1;
            table.records.removeRow(alloc, to_remove.items[i]);
        }
        if (to_remove.items.len > 0) table.dims.clear();
        return to_remove.items.len;
    }
}

/// Structural normalization, column selection/reordering, and cell cleaning helpers.
pub struct TableNormalize {
    /// Trims leading and trailing whitespace from every cell in `table`.
    pub static fn trimAllCells(alloc: std.mem.Allocator, table: *Table): !void {
        let r: usize = 0;
        while (r < table.countRows()) {
            defer r += 1;
            let c: usize = 0;
            while (c < table.countColumns()) {
                defer c += 1;
                const pos = Position.init(r, c);
                const orig = table.records.getText(pos);
                const trimmed = std.mem.trim(u8, orig, " \t\r\n");
                if (trimmed.len != orig.len) {
                    const dup = try alloc.dupe(u8, trimmed);
                    defer alloc.free(dup);
                    try table.records.setCell(alloc, pos, dup);
                }
            }
        }
        table.dims.clear();
    }

    /// Replaces all empty cells with `fill`.
    pub static fn fillEmpty(alloc: std.mem.Allocator, table: *Table, fill: []const u8): !usize {
        let count: usize = 0;
        let r: usize = 0;
        while (r < table.countRows()) {
            defer r += 1;
            let c: usize = 0;
            while (c < table.countColumns()) {
                defer c += 1;
                const pos = Position.init(r, c);
                if (table.records.getText(pos).len == 0) {
                    try table.records.setCell(alloc, pos, fill);
                    count += 1;
                }
            }
        }
        if (count > 0) table.dims.clear();
        return count;
    }

    /// Renames a header cell in row 0 from `old_name` to `new_name`. Returns `true` if found.
    pub static fn renameHeader(alloc: std.mem.Allocator, table: *Table, old_name: []const u8, new_name: []const u8): !bool {
        if (table.countRows() == 0) return false;
        let c: usize = 0;
        while (c < table.countColumns()) {
            defer c += 1;
            const pos = Position.init(0, c);
            if (std.mem.eql(u8, table.records.getText(pos), old_name)) {
                try table.records.setCell(alloc, pos, new_name);
                table.dims.clear();
                return true;
            }
        }
        return false;
    }

    /// Builds a new `Table` containing only the specified column indices in the given order.
    pub static fn selectColumns(alloc: std.mem.Allocator, src: *const Table, col_indices: []const usize): !Table {
        let b = Builder.new();
        defer b.deinit(alloc);
        const n_rows = src.countRows();
        const n_cols = src.countColumns();

        let r: usize = 0;
        while (r < n_rows) {
            defer r += 1;
            let row: std.ArrayList([]const u8) = .empty;
            defer row.deinit(alloc);
            for (ci of col_indices) {
                const txt = if (ci < n_cols) src.records.getText(Position.init(r, ci)) else "";
                try row.append(alloc, txt);
            }
            * = try b.pushRecord(alloc, row.items);
        }
        return try b.build(alloc);
    }

    /// Builds a new `Table` selecting columns by their header names in row 0.
    pub static fn selectColumnsByName(alloc: std.mem.Allocator, src: *const Table, names: []const []const u8): !Table {
        if (src.countRows() == 0) return try Table.empty(alloc);
        let indices: std.ArrayList(usize) = .empty;
        defer indices.deinit(alloc);

        for (name of names) {
            let c: usize = 0;
            while (c < src.countColumns()) {
                defer c += 1;
                if (std.mem.eql(u8, src.records.getText(Position.init(0, c)), name)) {
                    try indices.append(alloc, c);
                    break;
                }
            }
        }
        return try selectColumns(alloc, src, indices.items);
    }
}

/// Windowing & slicing helpers (`head`, `tail`, `sliceRows`, `sampleEvery`).
pub struct TableWindow {
    /// Returns a new `Table` with the header (if `keep_header`) plus the first `n` data rows.
    pub static fn head(alloc: std.mem.Allocator, src: *const Table, n: usize, keep_header: bool): !Table {
        const limit = if (keep_header) n + 1 else n;
        const end = if (limit > src.countRows()) src.countRows() else limit;
        return try sliceRows(alloc, src, 0, end, false);
    }

    /// Returns a new `Table` with the header (if `keep_header`) plus the last `n` data rows.
    pub static fn tail(alloc: std.mem.Allocator, src: *const Table, n: usize, keep_header: bool): !Table {
        const total = src.countRows();
        const data_start: usize = if (keep_header && total > 0) 1 else 0;
        const data_len = total - data_start;
        const skip = if (data_len > n) data_len - n else 0;
        return try sliceRows(alloc, src, data_start + skip, total, keep_header);
    }

    /// Returns a new `Table` containing rows `[lo..hi)` (optionally prepending row 0 header).
    pub static fn sliceRows(
        alloc: std.mem.Allocator,
        src: *const Table,
        lo_in: usize,
        hi_in: usize,
        prepend_header: bool,
    ): !Table {
        let b = Builder.new();
        defer b.deinit(alloc);

        const n_rows = src.countRows();
        const n_cols = src.countColumns();
        if (n_rows == 0 || n_cols == 0) return try Table.empty(alloc);

        if (prepend_header) {
            let hdr: std.ArrayList([]const u8) = .empty;
            defer hdr.deinit(alloc);
            let c: usize = 0;
            while (c < n_cols) {
                defer c += 1;
                try hdr.append(alloc, src.records.getText(Position.init(0, c)));
            }
            * = try b.pushRecord(alloc, hdr.items);
        }

        const lo = if (lo_in > n_rows) n_rows else lo_in;
        const hi = if (hi_in > n_rows) n_rows else hi_in;
        let r = lo;
        while (r < hi) {
            defer r += 1;
            let row: std.ArrayList([]const u8) = .empty;
            defer row.deinit(alloc);
            let c: usize = 0;
            while (c < n_cols) {
                defer c += 1;
                try row.append(alloc, src.records.getText(Position.init(r, c)));
            }
            * = try b.pushRecord(alloc, row.items);
        }

        return try b.build(alloc);
    }

    /// Keeps every `step`-th data row (downsampling large tables).
    pub static fn sampleEvery(alloc: std.mem.Allocator, src: *const Table, step_in: usize, keep_header: bool): !Table {
        const step = if (step_in == 0) 1 else step_in;
        let b = Builder.new();
        defer b.deinit(alloc);

        const n_rows = src.countRows();
        const n_cols = src.countColumns();
        if (n_rows == 0 || n_cols == 0) return try Table.empty(alloc);

        let r: usize = 0;
        if (keep_header) {
            let hdr: std.ArrayList([]const u8) = .empty;
            defer hdr.deinit(alloc);
            let c: usize = 0;
            while (c < n_cols) {
                defer c += 1;
                try hdr.append(alloc, src.records.getText(Position.init(0, c)));
            }
            * = try b.pushRecord(alloc, hdr.items);
            r = 1;
        }

        while (r < n_rows) {
            let row: std.ArrayList([]const u8) = .empty;
            defer row.deinit(alloc);
            let c: usize = 0;
            while (c < n_cols) {
                defer c += 1;
                try row.append(alloc, src.records.getText(Position.init(r, c)));
            }
            * = try b.pushRecord(alloc, row.items);
            r += step;
        }

        return try b.build(alloc);
    }
}
