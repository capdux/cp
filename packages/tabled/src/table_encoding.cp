// Structured format exporters & fixed-width parser for `tabled`:
// Fixed-width column parser, SQL DDL/DML exporter, YAML array-of-objects, and TOML array-of-tables.

const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";

import { copyStruct } from "./util.cp";
import { Position } from "../../papergrid/src/index.cp";
import { Builder } from "./builder.cp";
import { Table } from "./tables.cp";

/// Owned list of inferred column start byte offsets.
pub struct ColumnStartsList {
    pub inner: ManagedVec<usize>,
    pub items: []usize,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.inner.deinit();
        _.items = &.{};
    }
}

/// Parses fixed-width columnar text (such as `ps`, `df`, `ls -l`, or mainframe reports)
/// using explicit byte/column split boundaries into a `Table`.
pub struct FixedWidthParser {
    pub col_starts: []const usize,
    pub trim_cells: bool = true,

    pub static fn init(col_starts: []const usize): FixedWidthParser {
        return FixedWidthParser { .col_starts = col_starts };
    }

    pub fn withTrim(on: bool): FixedWidthParser {
        let copy = copyStruct(FixedWidthParser, _);
        copy.trim_cells = on;
        return copy;
    }

    /// Automatically infers column start offsets from a header line where columns are separated
    /// by two or more spaces.
    pub static fn inferColumnStarts(alloc: std.mem.Allocator, header_line: []const u8): !ColumnStartsList {
        let starts = ManagedVec<usize>.init(alloc);
        if (header_line.len == 0) {
            const items = starts.items;
            return ColumnStartsList { .inner = starts, .items = items };
        }

        let i: usize = 0;
        while (i < header_line.len && header_line[i] == ' ') i += 1;
        if (i < header_line.len) try starts.push(i);

        let space_run: usize = 0;
        while (i < header_line.len) {
            defer i += 1;
            if (header_line[i] == ' ') {
                space_run += 1;
            } else {
                if (space_run >= 2) {
                    try starts.push(i);
                }
                space_run = 0;
            }
        }
        const items = starts.items;
        return ColumnStartsList { .inner = starts, .items = items };
    }

    /// Parses fixed-width lines into a `Table`.
    pub fn parse(alloc: std.mem.Allocator, input: []const u8): !Table {
        let b = Builder.new();
        defer b.deinit(alloc);
        if (_.col_starts.len == 0) return try Table.empty(alloc);

        let it = std.mem.splitScalar(u8, input, '\n');
        while (raw_ln := it.next()) {
            const ln = std.mem.trimRight(u8, raw_ln, "\r");
            if (ln.len == 0) continue;

            let cells = ManagedVec<[]const u8>.init(alloc);

            let ci: usize = 0;
            while (ci < _.col_starts.len) {
                defer ci += 1;
                const s = _.col_starts[ci];
                const e = if (ci + 1 < _.col_starts.len) _.col_starts[ci + 1] else ln.len;
                const slice: []const u8 = if (s >= ln.len)
                    ""
                else if (e > ln.len)
                    ln[s..]
                else
                    ln[s..e];
                try cells.push(if (_.trim_cells) std.mem.trim(u8, slice, " \t") else slice);
            }
            * = try b.pushRecord(alloc, cells.items);
        }

        return try b.build(alloc);
    }
}

/// Exports a `Table` into SQL `CREATE TABLE` and `INSERT INTO` statements.
pub struct SqlExporter {
    pub table_name: []const u8,
    pub quote_identifiers: bool = true,

    pub static fn init(table_name: []const u8): SqlExporter {
        return SqlExporter { .table_name = table_name };
    }

    pub fn withQuoteIdentifiers(on: bool): SqlExporter {
        let copy = copyStruct(SqlExporter, _);
        copy.quote_identifiers = on;
        return copy;
    }

    /// Generates a `CREATE TABLE` DDL statement using row 0 as column names.
    pub fn toCreateTable(alloc: std.mem.Allocator, table: *const Table): ![]u8 {
        if (table.countRows() == 0 || table.countColumns() == 0) return try unsafe { alloc.dupe(u8, "") };

        let out = OwnedBytes.init(alloc);

        try out.appendSlice("CREATE TABLE ");
        try appendSqlIdent(&out, _.table_name, _.quote_identifiers);
        try out.appendSlice(" (\n");

        const n_cols = table.countColumns();
        let c: usize = 0;
        while (c < n_cols) {
            defer c += 1;
            try out.appendSlice("  ");
            try appendSqlIdent(&out, table.records.getText(Position.init(0, c)), _.quote_identifiers);
            try out.appendSlice(" TEXT");
            if (c + 1 < n_cols) try out.appendByte(',');
            try out.appendByte('\n');
        }
        try out.appendSlice(");");
        return try out.toOwnedSlice();
    }

    /// Generates `INSERT INTO ... VALUES (...);` statements for rows `1..countRows()`.
    pub fn toInserts(alloc: std.mem.Allocator, table: *const Table): ![]u8 {
        const n_rows = table.countRows();
        const n_cols = table.countColumns();
        if (n_rows <= 1 || n_cols == 0) return try unsafe { alloc.dupe(u8, "") };

        let out = OwnedBytes.init(alloc);

        let r: usize = 1;
        while (r < n_rows) {
            defer r += 1;
            if (r > 1) try out.appendByte('\n');
            try out.appendSlice("INSERT INTO ");
            try appendSqlIdent(&out, _.table_name, _.quote_identifiers);
            try out.appendSlice(" (");
            let c: usize = 0;
            while (c < n_cols) {
                defer c += 1;
                if (c > 0) try out.appendSlice(", ");
                try appendSqlIdent(&out, table.records.getText(Position.init(0, c)), _.quote_identifiers);
            }
            try out.appendSlice(") VALUES (");
            c = 0;
            while (c < n_cols) {
                defer c += 1;
                if (c > 0) try out.appendSlice(", ");
                try appendSqlString(&out, table.records.getText(Position.init(r, c)));
            }
            try out.appendSlice(");");
        }
        return try out.toOwnedSlice();
    }
}

fn appendSqlIdent(out: *OwnedBytes, ident: []const u8, quote: bool): !void {
    if (quote) try out.appendByte('"');
    for (ch of ident) {
        if (quote && ch == '"') try out.appendByte('"');
        try out.appendByte(ch);
    }
    if (quote) try out.appendByte('"');
}

fn appendSqlString(out: *OwnedBytes, val: []const u8): !void {
    try out.appendByte('\'');
    for (ch of val) {
        if (ch == '\'') try out.appendByte('\'');
        try out.appendByte(ch);
    }
    try out.appendByte('\'');
}

/// Exports a `Table` into YAML (sequence of mappings) or TOML (`[[rows]]` array of tables).
pub struct StructuredExporters {
    /// Serializes `table` as a YAML sequence of mappings using row 0 as keys.
    pub static fn toYaml(alloc: std.mem.Allocator, table: *const Table): ![]u8 {
        const n_rows = table.countRows();
        const n_cols = table.countColumns();
        if (n_rows <= 1 || n_cols == 0) return try unsafe { alloc.dupe(u8, "[]") };

        let out = OwnedBytes.init(alloc);

        let r: usize = 1;
        while (r < n_rows) {
            defer r += 1;
            if (r > 1) try out.appendByte('\n');
            let c: usize = 0;
            while (c < n_cols) {
                defer c += 1;
                if (c == 0) {
                    try out.appendSlice("- ");
                } else {
                    try out.appendSlice("\n  ");
                }
                try out.appendSlice(table.records.getText(Position.init(0, c)));
                try out.appendSlice(": ");
                try appendYamlScalar(&out, table.records.getText(Position.init(r, c)));
            }
        }
        return try out.toOwnedSlice();
    }

    /// Serializes `table` as a TOML array of tables (`[[table_name]]`).
    pub static fn toToml(alloc: std.mem.Allocator, table: *const Table, array_name: []const u8): ![]u8 {
        const n_rows = table.countRows();
        const n_cols = table.countColumns();
        if (n_rows <= 1 || n_cols == 0) return try unsafe { alloc.dupe(u8, "") };

        let out = OwnedBytes.init(alloc);

        let r: usize = 1;
        while (r < n_rows) {
            defer r += 1;
            if (r > 1) try out.appendByte('\n');
            try out.appendSlice("[[");
            try out.appendSlice(array_name);
            try out.appendSlice("]]\n");

            let c: usize = 0;
            while (c < n_cols) {
                defer c += 1;
                try out.appendSlice(table.records.getText(Position.init(0, c)));
                try out.appendSlice(" = ");
                try appendTomlString(&out, table.records.getText(Position.init(r, c)));
                try out.appendByte('\n');
            }
        }
        return try out.toOwnedSlice();
    }
}

fn appendYamlScalar(out: *OwnedBytes, s: []const u8): !void {
    const needs_quote = s.len == 0 ||
        std.mem.indexOfScalar(u8, s, ':') != null ||
        std.mem.indexOfScalar(u8, s, '#') != null ||
        std.mem.indexOfScalar(u8, s, '\n') != null ||
        s[0] == ' ' || s[s.len - 1] == ' ';
    if (!needs_quote) {
        try out.appendSlice(s);
        return;
    }
    try out.appendByte('"');
    for (ch of s) {
        if (ch == '"') try out.appendSlice("\\\"")
        else if (ch == '\\') try out.appendSlice("\\\\")
        else if (ch == '\n') try out.appendSlice("\\n")
        else try out.appendByte(ch);
    }
    try out.appendByte('"');
}

fn appendTomlString(out: *OwnedBytes, s: []const u8): !void {
    try out.appendByte('"');
    for (ch of s) {
        if (ch == '"') try out.appendSlice("\\\"")
        else if (ch == '\\') try out.appendSlice("\\\\")
        else if (ch == '\n') try out.appendSlice("\\n")
        else if (ch == '\t') try out.appendSlice("\\t")
        else try out.appendByte(ch);
    }
    try out.appendByte('"');
}
