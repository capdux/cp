// packages/postgres/src/build.cp
// Pure-CP port of `postgres@4.2.0` `src/build.js`: SQL template builder, identifier escaping,
// dynamic INSERT/UPDATE/IN/VALUES helpers, and parameter placeholder numbering ($1, $2, ...).

const std = @import("std");
import { trim, eqIgnoreCase } from "cap:ascii";
import { PgValue, inferOid } from "./types.cp";

/// Escaped SQL identifier (`sql("table_name")` / `new Identifier(...)` in `src/build.js`).
pub struct SqlIdentifier {
    pub value: string = "";
}

/// Escape a PostgreSQL identifier with double quotes, doubling embedded `"` (`escapeIdentifiers`).
pub fn escapeIdentifier(alloc: std.mem.Allocator, ident: string): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    // Support schema.table dotted identifiers
    let it = std.mem.splitScalar(u8, ident, '.');
    let first = true;
    while (part := it.next()) {
        if (!first) try out.append(alloc, '.');
        first = false;
        try out.append(alloc, '"');
        let i: usize = 0;
        while (i < part.len) {
            if (part[i] == '"') {
                try out.appendSlice(alloc, "\"\"");
            } else {
                try out.append(alloc, part[i]);
            }
            i += 1;
        }
        try out.append(alloc, '"');
    }
    return out.toOwnedSlice(alloc);
}

/// Escape a PostgreSQL single-quoted string literal (`'foo''bar'`).
pub fn escapeLiteral(alloc: std.mem.Allocator, literal: string): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.append(alloc, '\'');
    let i: usize = 0;
    while (i < literal.len) {
        if (literal[i] == '\'') {
            try out.appendSlice(alloc, "''");
        } else {
            try out.append(alloc, literal[i]);
        }
        i += 1;
    }
    try out.append(alloc, '\'');
    return out.toOwnedSlice(alloc);
}

/// Key-value column assignment for dynamic INSERT / UPDATE helpers.
pub struct ColumnValue {
    pub column: string = "";
    pub value: PgValue = PgValue.nullVal();
}

/// Built SQL string + ordered bound parameter list (`build()` result).
pub struct BuiltQuery {
    pub sql: []u8 = "";
    pub params: std.ArrayListUnmanaged(PgValue) = .empty,
    pub paramOids: std.ArrayListUnmanaged(u32) = .empty,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.sql.len > 0) alloc.free(_.sql);
        _.params.deinit(alloc);
        _.paramOids.deinit(alloc);
    }
}

/// Incremental SQL query builder matching Postgres.js `Builder` (`src/build.js`).
pub struct SqlBuilder {
    pub sql: std.ArrayListUnmanaged(u8);
    pub params: std.ArrayListUnmanaged(PgValue);
    pub paramOids: std.ArrayListUnmanaged(u32);

    pub static fn init(): SqlBuilder {
        return SqlBuilder{
            sql: .empty,
            params: .empty,
            paramOids: .empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.sql.deinit(alloc);
        _.params.deinit(alloc);
        _.paramOids.deinit(alloc);
    }

    /// Append raw SQL text fragment.
    pub fn raw(*_, alloc: std.mem.Allocator, text: string): void! {
        try _.sql.appendSlice(alloc, text);
    }

    /// Append an escaped SQL identifier (`"col"` or `"schema"."table"`).
    pub fn ident(*_, alloc: std.mem.Allocator, name: string): void! {
        const esc = try escapeIdentifier(alloc, name);
        defer alloc.free(esc);
        try _.sql.appendSlice(alloc, esc);
    }

    /// Bind a parameter and append its positional placeholder (`$1`, `$2`, ...).
    pub fn param(*_, alloc: std.mem.Allocator, val: PgValue): void! {
        try _.params.append(alloc, val);
        try _.paramOids.append(alloc, inferOid(val));
        const placeholder = try std.fmt.allocPrint(alloc, "${d}", .{ _.params.items.len });
        defer alloc.free(placeholder);
        try _.sql.appendSlice(alloc, placeholder);
    }

    /// Append comma-separated `IN ($1, $2, ...)` list (`sql(array)` in `WHERE id IN ...`).
    pub fn inList(*_, alloc: std.mem.Allocator, values: []const PgValue): void! {
        try _.sql.append(alloc, '(');
        let i: usize = 0;
        while (i < values.len) {
            if (i > 0) try _.sql.appendSlice(alloc, ", ");
            try _.param(alloc, values[i]);
            i += 1;
        }
        try _.sql.append(alloc, ')');
    }

    /// Append `("col1", "col2") VALUES ($1, $2)` for single-row `INSERT INTO tbl ...`.
    pub fn insertRow(*_, alloc: std.mem.Allocator, cols: []const ColumnValue): void! {
        try _.sql.append(alloc, '(');
        let i: usize = 0;
        while (i < cols.len) {
            if (i > 0) try _.sql.appendSlice(alloc, ", ");
            try _.ident(alloc, cols[i].column);
            i += 1;
        }
        try _.sql.appendSlice(alloc, ") VALUES (");
        i = 0;
        while (i < cols.len) {
            if (i > 0) try _.sql.appendSlice(alloc, ", ");
            try _.param(alloc, cols[i].value);
            i += 1;
        }
        try _.sql.append(alloc, ')');
    }

    /// Append multi-row `("col1", "col2") VALUES ($1, $2), ($3, $4)` for bulk `INSERT`.
    pub fn insertRows(*_, alloc: std.mem.Allocator, columns: []const string, rows: []const []const PgValue): void! {
        try _.sql.append(alloc, '(');
        let c: usize = 0;
        while (c < columns.len) {
            if (c > 0) try _.sql.appendSlice(alloc, ", ");
            try _.ident(alloc, columns[c]);
            c += 1;
        }
        try _.sql.appendSlice(alloc, ") VALUES ");
        let r: usize = 0;
        while (r < rows.len) {
            if (r > 0) try _.sql.appendSlice(alloc, ", ");
            try _.sql.append(alloc, '(');
            const row = rows[r];
            let j: usize = 0;
            while (j < row.len) {
                if (j > 0) try _.sql.appendSlice(alloc, ", ");
                try _.param(alloc, row[j]);
                j += 1;
            }
            try _.sql.append(alloc, ')');
            r += 1;
        }
    }

    /// Append `"col1" = $1, "col2" = $2` for `UPDATE tbl SET ...`.
    pub fn setClause(*_, alloc: std.mem.Allocator, cols: []const ColumnValue): void! {
        let i: usize = 0;
        while (i < cols.len) {
            if (i > 0) try _.sql.appendSlice(alloc, ", ");
            try _.ident(alloc, cols[i].column);
            try _.sql.appendSlice(alloc, " = ");
            try _.param(alloc, cols[i].value);
            i += 1;
        }
    }

    /// Append `"col1" = $1 AND "col2" = $2` for dynamic `WHERE` predicates.
    pub fn andEquals(*_, alloc: std.mem.Allocator, cols: []const ColumnValue): void! {
        let i: usize = 0;
        while (i < cols.len) {
            if (i > 0) try _.sql.appendSlice(alloc, " AND ");
            try _.ident(alloc, cols[i].column);
            if (cols[i].value.isNull()) {
                try _.sql.appendSlice(alloc, " IS NULL");
            } else {
                try _.sql.appendSlice(alloc, " = ");
                try _.param(alloc, cols[i].value);
            }
            i += 1;
        }
    }

    /// Append comma-separated escaped column names (`SELECT "a", "b"`).
    pub fn selectColumns(*_, alloc: std.mem.Allocator, columns: []const string): void! {
        let i: usize = 0;
        while (i < columns.len) {
            if (i > 0) try _.sql.appendSlice(alloc, ", ");
            try _.ident(alloc, columns[i]);
            i += 1;
        }
    }

    /// Join raw SQL fragments with a separator (`new Join(sep, items)` in `src/build.js`).
    pub fn joinFragments(*_, alloc: std.mem.Allocator, sep: string, fragments: []const string): void! {
        let i: usize = 0;
        while (i < fragments.len) {
            if (i > 0) try _.sql.appendSlice(alloc, sep);
            try _.sql.appendSlice(alloc, fragments[i]);
            i += 1;
        }
    }

    /// Finalize into an owned `BuiltQuery`.
    pub fn build(*_, alloc: std.mem.Allocator): BuiltQuery! {
        const sqlOwned = try _.sql.toOwnedSlice(alloc);
        const out = BuiltQuery{
            sql: sqlOwned,
            params: _.params,
            paramOids: _.paramOids,
        };
        _.params = .empty;
        _.paramOids = .empty;
        return out;
    }
}

/// Detect the preceding SQL keyword context (`INSERT`, `UPDATE`, `IN`, `SELECT`, `VALUES`)
/// matching `context()` in `src/build.js`.
pub enum SqlContext {
    Generic = 0,
    Insert = 1,
    UpdateSet = 2,
    WhereIn = 3,
    Values = 4,
    Select = 5,
}

pub fn detectSqlContext(prefix: string): SqlContext {
    const cleaned = trim(prefix);
    if (cleaned.len == 0) return SqlContext.Generic;
    // Scan last keyword token
    let end = cleaned.len;
    while (end > 0 && (cleaned[end - 1] == ' ' || cleaned[end - 1] == '\t' || cleaned[end - 1] == '\n' || cleaned[end - 1] == '(')) {
        end -= 1;
    }
    let start = end;
    while (start > 0 && ((cleaned[start - 1] >= 'a' && cleaned[start - 1] <= 'z') ||
        (cleaned[start - 1] >= 'A' && cleaned[start - 1] <= 'Z') || cleaned[start - 1] == '_')) {
        start -= 1;
    }
    const kw = cleaned[start..end];
    if (eqIgnoreCase(kw, "in")) return SqlContext.WhereIn;
    if (eqIgnoreCase(kw, "set")) return SqlContext.UpdateSet;
    if (eqIgnoreCase(kw, "values")) return SqlContext.Values;
    if (eqIgnoreCase(kw, "select")) return SqlContext.Select;
    if (eqIgnoreCase(kw, "into")) return SqlContext.Insert;
    return SqlContext.Generic;
}

/// Strip `--` line comments and `/* ... */` block comments from SQL (`comments()` in `src/build.js`).
pub fn stripSqlComments(alloc: std.mem.Allocator, sql: string): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    let inSingle = false;
    while (i < sql.len) {
        const ch = sql[i];
        if (inSingle) {
            try out.append(alloc, ch);
            if (ch == '\'') inSingle = false;
            i += 1;
            continue;
        }
        if (ch == '\'') {
            inSingle = true;
            try out.append(alloc, ch);
            i += 1;
        } else if (ch == '-' && i + 1 < sql.len && sql[i + 1] == '-') {
            i += 2;
            while (i < sql.len && sql[i] != '\n') i += 1;
        } else if (ch == '/' && i + 1 < sql.len && sql[i + 1] == '*') {
            i += 2;
            while (i + 1 < sql.len && !(sql[i] == '*' && sql[i + 1] == '/')) i += 1;
            if (i + 1 < sql.len) i += 2;
        } else {
            try out.append(alloc, ch);
            i += 1;
        }
    }
    return out.toOwnedSlice(alloc);
}

/// Build a parameterized query from template string segments and `PgValue` interpolations
/// (`sql\`SELECT * FROM users WHERE id = ${id}\``).
pub fn buildTemplate(alloc: std.mem.Allocator, strings: []const string, values: []const PgValue): BuiltQuery! {
    let b = SqlBuilder.init();
    defer b.deinit(alloc);
    let i: usize = 0;
    while (i < strings.len) {
        try b.raw(alloc, strings[i]);
        if (i < values.len) {
            try b.param(alloc, values[i]);
        }
        i += 1;
    }
    return b.build(alloc);
}
