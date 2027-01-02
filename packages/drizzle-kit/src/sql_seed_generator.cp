// SQL Data Seeding, Bulk INSERT / UPSERT Generator, and Deterministic Fixture Synthesizer
// across PostgreSQL, MySQL, SQLite/Turso, and SingleStore.
// Supports `ON CONFLICT ... DO UPDATE` (PG/SQLite), `ON DUPLICATE KEY UPDATE` (MySQL),
// `COPY ... FROM STDIN` (PG), and deterministic typed mock value generation from schemas.
const std = @import("std");
import { ManagedVec } from "cap:col";

import {
    DEFAULT_PG_SCHEMA,
    Dialect,
    SqlBuilder,
    StringPair,
    generateUuidV4Alloc,
    eqlIgnoreCase,
    startsWithIgnoreCase,
    containsIgnoreCase,
} from "./types.cp";
import { PgSchema, PgTable, PgColumn } from "./pg_schema.cp";
import { MysqlSchema, MysqlTable, MysqlColumn } from "./mysql_schema.cp";
import { SqliteSchema, SqliteTable, SqliteColumn } from "./sqlite_schema.cp";
import { WordRng, ADJECTIVES, HEROES } from "./words.cp";

// ============================================================================
// Typed SQL Value Representation
// ============================================================================

pub enum SqlValueKind {
    null_val,
    boolean_val,
    int_val,
    float_val,
    string_val,
    raw_expr,
    json_val,
}

pub struct SqlValue {
    pub kind: SqlValueKind = .null_val,
    pub bool_v: bool = false,
    pub int_v: i64 = 0,
    pub float_v: f64 = 0.0,
    pub str_v: []const u8 = "",

    pub static fn nullVal(): SqlValue {
        return SqlValue{ .kind = .null_val };
    }

    pub static fn boolVal(v: bool): SqlValue {
        return SqlValue{ .kind = .boolean_val, .bool_v = v };
    }

    pub static fn intVal(v: i64): SqlValue {
        return SqlValue{ .kind = .int_val, .int_v = v };
    }

    pub static fn floatVal(v: f64): SqlValue {
        return SqlValue{ .kind = .float_val, .float_v = v };
    }

    pub static fn strVal(v: []const u8): SqlValue {
        return SqlValue{ .kind = .string_val, .str_v = v };
    }

    pub static fn rawExpr(expr: []const u8): SqlValue {
        return SqlValue{ .kind = .raw_expr, .str_v = expr };
    }

    pub static fn jsonVal(json: []const u8): SqlValue {
        return SqlValue{ .kind = .json_val, .str_v = json };
    }

    /// Appends this value formatted as a SQL literal for `dialect`.
    pub fn appendSql(allocator: std.mem.Allocator, sb: *SqlBuilder, dialect: Dialect): !void {
        switch (_.kind) {
            .null_val => try sb.append(allocator, "NULL"),
            .boolean_val => {
                if (dialect == .sqlite or dialect == .turso) {
                    try sb.append(allocator, if (_.bool_v) "1" else "0");
                } else {
                    try sb.append(allocator, if (_.bool_v) "TRUE" else "FALSE");
                }
            },
            .int_val => try sb.appendInt(allocator, _.int_v),
            .float_val => {
                let buf: [64]u8 = undefined;
                const s = std.fmt.bufPrint(&buf, "{d}", .{_.float_v}) catch "0";
                try sb.append(allocator, s);
            },
            .string_val => try sb.appendSqlString(allocator, _.str_v),
            .raw_expr => try sb.append(allocator, _.str_v),
            .json_val => {
                try sb.appendSqlString(allocator, _.str_v);
                if (dialect == .postgresql or dialect == .gel) {
                    try sb.append(allocator, "::jsonb");
                }
            },
        }
    }
}

pub struct SeedColumnEntry {
    pub column: []const u8 = "",
    pub value: SqlValue = SqlValue.nullVal(),
}

pub struct SeedRow {
    pub entries: ManagedVec<SeedColumnEntry> = ManagedVec<SeedColumnEntry>.init(std.heap.smp_allocator),

    pub static fn init(): SeedRow {
        return SeedRow{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.entries.deinit();
    }

    pub fn set(*_, allocator: std.mem.Allocator, col: []const u8, val: SqlValue): !void {
        if (_.entries.buf.len == 0) _.entries.alloc = allocator;
        try _.entries.push(SeedColumnEntry{ .column = col, .value = val });
    }
}

pub struct SeedBatch {
    pub dialect: Dialect = .postgresql,
    pub schema: []const u8 = DEFAULT_PG_SCHEMA,
    pub table: []const u8 = "",
    pub columns: ManagedVec<[]const u8> = ManagedVec<[]const u8>.init(std.heap.smp_allocator),
    pub rows: ManagedVec<SeedRow> = ManagedVec<SeedRow>.init(std.heap.smp_allocator),

    pub static fn init(dialect: Dialect, schema: []const u8, table: []const u8): SeedBatch {
        return SeedBatch{
            .dialect = dialect,
            .schema = schema,
            .table = table,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.columns.deinit();
        for (*r of _.rows.items) r.deinit(allocator);
        _.rows.deinit();
    }

    pub fn addColumn(*_, allocator: std.mem.Allocator, col: []const u8): !void {
        if (_.columns.buf.len == 0) _.columns.alloc = allocator;
        try _.columns.push(col);
    }

    pub fn addRow(*_, allocator: std.mem.Allocator, row: SeedRow): !void {
        if (_.rows.buf.len == 0) _.rows.alloc = allocator;
        try _.rows.push(row);
    }
}

// ============================================================================
// Multi-Row INSERT, UPSERT, and Batch DELETE SQL Generators
// ============================================================================

/// Generates a multi-row `INSERT INTO ... (...) VALUES (...), (...);` statement.
pub fn generateInsertBatchSql(allocator: std.mem.Allocator, batch: SeedBatch): ![]u8 {
    if (batch.rows.items.len == 0 or batch.columns.items.len == 0) {
        return try unsafe { allocator.dupe(u8, "") };
    }
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);

    try sb.append(allocator, "INSERT INTO ");
    try appendTableTarget(allocator, &sb, batch.dialect, batch.schema, batch.table);
    try sb.append(allocator, " (");
    try appendIdentList(allocator, &sb, batch.dialect, batch.columns.items);
    try sb.append(allocator, ") VALUES\n");

    let ri: usize = 0;
    while (ri < batch.rows.items.len) {
        const row = batch.rows.items[ri];
        if (ri > 0) try sb.append(allocator, ",\n");
        try sb.append(allocator, "\t(");
        let ci: usize = 0;
        while (ci < batch.columns.items.len) {
            if (ci > 0) try sb.append(allocator, ", ");
            const val = lookupRowValue(row, batch.columns.items[ci]);
            try val.appendSql(allocator, &sb, batch.dialect);
            ci += 1;
        }
        try sb.appendByte(allocator, ')');
        ri += 1;
    }
    try sb.appendByte(allocator, ';');
    return try sb.toOwnedSlice(allocator);
}

/// Generates a dialect-native UPSERT statement:
/// - PostgreSQL / SQLite: `INSERT INTO ... VALUES ... ON CONFLICT (conflict_cols) DO UPDATE SET ...;`
/// - MySQL / SingleStore: `INSERT INTO ... VALUES ... ON DUPLICATE KEY UPDATE ...;`
pub fn generateUpsertBatchSql(
    allocator: std.mem.Allocator,
    batch: SeedBatch,
    conflict_cols: []const []const u8,
    update_cols: []const []const u8,
): ![]u8 {
    const base_insert = try generateInsertBatchSql(allocator, batch);
    if (base_insert.len == 0) return base_insert;
    defer { unsafe { allocator.free(base_insert); } }

    // Strip trailing `;` from base_insert
    const prefix = if (base_insert[base_insert.len - 1] == ';')
        base_insert[0 .. base_insert.len - 1]
    else
        base_insert;

    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, prefix);

    switch (batch.dialect) {
        .postgresql, .gel, .sqlite, .turso => {
            try sb.append(allocator, "\nON CONFLICT (");
            try appendIdentList(allocator, &sb, batch.dialect, conflict_cols);
            if (update_cols.len == 0) {
                try sb.append(allocator, ") DO NOTHING;");
            } else {
                try sb.append(allocator, ") DO UPDATE SET ");
                let i: usize = 0;
                while (i < update_cols.len) {
                    if (i > 0) try sb.append(allocator, ", ");
                    try sb.appendDialectIdent(allocator, batch.dialect, update_cols[i]);
                    try sb.append(allocator, " = EXCLUDED.");
                    try sb.appendDialectIdent(allocator, batch.dialect, update_cols[i]);
                    i += 1;
                }
                try sb.appendByte(allocator, ';');
            }
        },
        .mysql, .singlestore => {
            if (update_cols.len == 0) {
                try sb.appendByte(allocator, ';');
            } else {
                try sb.append(allocator, "\nON DUPLICATE KEY UPDATE ");
                let i: usize = 0;
                while (i < update_cols.len) {
                    if (i > 0) try sb.append(allocator, ", ");
                    try sb.appendBacktickIdent(allocator, update_cols[i]);
                    try sb.append(allocator, " = VALUES(");
                    try sb.appendBacktickIdent(allocator, update_cols[i]);
                    try sb.appendByte(allocator, ')');
                    i += 1;
                }
                try sb.appendByte(allocator, ';');
            }
        },
    }

    return try sb.toOwnedSlice(allocator);
}

/// Generates a `DELETE FROM <table> WHERE <pk_col> IN (...);` batch deletion statement.
pub fn generateDeleteByIdsSql(
    allocator: std.mem.Allocator,
    dialect: Dialect,
    schema: []const u8,
    table: []const u8,
    pk_col: []const u8,
    ids: []const SqlValue,
): ![]u8 {
    if (ids.len == 0) return try unsafe { allocator.dupe(u8, "") };
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);

    try sb.append(allocator, "DELETE FROM ");
    try appendTableTarget(allocator, &sb, dialect, schema, table);
    try sb.append(allocator, " WHERE ");
    try sb.appendDialectIdent(allocator, dialect, pk_col);
    try sb.append(allocator, " IN (");
    let i: usize = 0;
    while (i < ids.len) {
        if (i > 0) try sb.append(allocator, ", ");
        try ids[i].appendSql(allocator, &sb, dialect);
        i += 1;
    }
    try sb.append(allocator, ");");
    return try sb.toOwnedSlice(allocator);
}

/// Generates a PostgreSQL `COPY "schema"."table" ("c1", "c2") FROM STDIN WITH (FORMAT csv, HEADER true);` statement.
pub fn generatePgCopyFromStdinSql(
    allocator: std.mem.Allocator,
    schema: []const u8,
    table: []const u8,
    columns: []const []const u8,
): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, "COPY ");
    try sb.appendPgQualified(allocator, schema, table);
    try sb.append(allocator, " (");
    try appendIdentList(allocator, &sb, .postgresql, columns);
    try sb.append(allocator, ") FROM STDIN WITH (FORMAT csv, HEADER true);");
    return try sb.toOwnedSlice(allocator);
}

// ============================================================================
// Deterministic Mock Seed SQL Synthesizer for PostgreSQL Tables
// ============================================================================

/// Generates `row_count` deterministic seed INSERT rows for a `PgTable` based on column types
/// and column naming heuristics (`email`, `name`, `title`, `slug`, `status`, `created_at`, etc.).
pub fn generateDeterministicPgSeedSql(
    allocator: std.mem.Allocator,
    table: PgTable,
    row_count: usize,
    seed: u64,
): ![]u8 {
    if (row_count == 0 or table.columns.items.len == 0) {
        return try unsafe { allocator.dupe(u8, "") };
    }

    let rng = WordRng.init(seed);
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);

    // Collect insertable columns (skip serial / bigserial / smallserial / generated)
    let cols = ManagedVec<PgColumn>.init(allocator);
    for (col of table.columns.items) {
        if (col.isSerial() or col.generated != null) continue;
        try cols.push(col);
    }
    if (cols.items.len == 0) return try unsafe { allocator.dupe(u8, "") };

    try sb.append(allocator, "INSERT INTO ");
    try sb.appendPgQualified(allocator, table.schema, table.name);
    try sb.append(allocator, " (");
    let ci: usize = 0;
    while (ci < cols.items.len) {
        if (ci > 0) try sb.append(allocator, ", ");
        try sb.appendPgIdent(allocator, cols.items[ci].name);
        ci += 1;
    }
    try sb.append(allocator, ") VALUES\n");

    let r: usize = 0;
    while (r < row_count) {
        if (r > 0) try sb.append(allocator, ",\n");
        try sb.append(allocator, "\t(");
        let k: usize = 0;
        while (k < cols.items.len) {
            if (k > 0) try sb.append(allocator, ", ");
            try appendMockPgValue(allocator, &sb, cols.items[k], r, &rng);
            k += 1;
        }
        try sb.appendByte(allocator, ')');
        r += 1;
    }
    try sb.appendByte(allocator, ';');
    return try sb.toOwnedSlice(allocator);
}

fn appendMockPgValue(
    allocator: std.mem.Allocator,
    sb: *SqlBuilder,
    col: PgColumn,
    row_idx: usize,
    rng: *WordRng,
): !void {
    const t = col.col_type;
    if (eqlIgnoreCase(t, "uuid")) {
        const u = try generateUuidV4Alloc(allocator, rng.nextU64());
        defer { unsafe { allocator.free(u); } }
        try sb.appendSqlString(allocator, u);
        return;
    }
    if (eqlIgnoreCase(t, "boolean") or eqlIgnoreCase(t, "bool")) {
        try sb.append(allocator, if (rng.nextU64() % 2 == 0) "TRUE" else "FALSE");
        return;
    }
    if (eqlIgnoreCase(t, "integer") or eqlIgnoreCase(t, "smallint") or eqlIgnoreCase(t, "bigint")) {
        try sb.appendInt(allocator, @intCast(row_idx + 1));
        return;
    }
    if (eqlIgnoreCase(t, "real") or eqlIgnoreCase(t, "double precision") or startsWithIgnoreCase(t, "numeric")) {
        const val_str = try std.fmt.allocPrint(allocator, "{d}.50", .{(row_idx + 1) * 10});
        defer { unsafe { allocator.free(val_str); } }
        try sb.append(allocator, val_str);
        return;
    }
    if (startsWithIgnoreCase(t, "timestamp")) {
        try sb.append(allocator, "NOW()");
        return;
    }
    if (eqlIgnoreCase(t, "date")) {
        try sb.append(allocator, "CURRENT_DATE");
        return;
    }
    if (eqlIgnoreCase(t, "json") or eqlIgnoreCase(t, "jsonb")) {
        try sb.append(allocator, "'{}'::jsonb");
        return;
    }

    // String / text / varchar heuristics by column name
    const adj = rng.randomAdjective();
    const hero = rng.randomHero();
    if (containsIgnoreCase(col.name, "email")) {
        const email = try std.fmt.allocPrint(allocator, "{s}.{s}.{d}@example.com", .{ adj, hero, row_idx + 1 });
        defer { unsafe { allocator.free(email); } }
        try sb.appendSqlString(allocator, email);
    } else if (containsIgnoreCase(col.name, "slug")) {
        const slug = try std.fmt.allocPrint(allocator, "{s}-{s}-{d}", .{ adj, hero, row_idx + 1 });
        defer { unsafe { allocator.free(slug); } }
        try sb.appendSqlString(allocator, slug);
    } else if (containsIgnoreCase(col.name, "url") or containsIgnoreCase(col.name, "link")) {
        const url = try std.fmt.allocPrint(allocator, "https://example.com/{s}/{d}", .{ hero, row_idx + 1 });
        defer { unsafe { allocator.free(url); } }
        try sb.appendSqlString(allocator, url);
    } else {
        const txt = try std.fmt.allocPrint(allocator, "{s}_{s}_{d}", .{ adj, hero, row_idx + 1 });
        defer { unsafe { allocator.free(txt); } }
        try sb.appendSqlString(allocator, txt);
    }
}

// ============================================================================
// Internal Helpers
// ============================================================================

fn lookupRowValue(row: SeedRow, col_name: []const u8): SqlValue {
    for (e of row.entries.items) {
        if (std.mem.eql(u8, e.column, col_name)) return e.value;
    }
    return SqlValue.nullVal();
}

fn appendTableTarget(
    allocator: std.mem.Allocator,
    sb: *SqlBuilder,
    dialect: Dialect,
    schema: []const u8,
    table: []const u8,
): !void {
    if (dialect == .postgresql or dialect == .gel) {
        try sb.appendPgQualified(allocator, schema, table);
    } else {
        try sb.appendBacktickIdent(allocator, table);
    }
}

fn appendIdentList(
    allocator: std.mem.Allocator,
    sb: *SqlBuilder,
    dialect: Dialect,
    cols: []const []const u8,
): !void {
    let i: usize = 0;
    while (i < cols.len) {
        if (i > 0) try sb.append(allocator, ", ");
        try sb.appendDialectIdent(allocator, dialect, cols[i]);
        i += 1;
    }
}
