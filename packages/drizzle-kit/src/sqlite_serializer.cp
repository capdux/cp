// SQLite / Turso schema serialization, type affinity resolution, default value formatting,
// table recreation detection, constraint naming, squashing, and validation.
// Ported from drizzle-kit@0.31.11 (src/serializer/sqliteSerializer.ts).
const std = @import("std");
import {
    CasingType,
    SqlBuilder,
    Diagnostic,
    applyCasing,
    trimSpaces,
    eqlIgnoreCase,
    startsWithIgnoreCase,
    containsIgnoreCase,
    matchesTablesFilter,
} from "./types.cp";
import {
    SqliteColumn,
    SqliteIndex,
    SqliteForeignKey,
    SqlitePrimaryKey,
    SqliteUniqueConstraint,
    SqliteCheckConstraint,
    SqliteView,
    SqliteTable,
    SqliteSchema,
} from "./sqlite_schema.cp";

// ============================================================================
// SQLite Type Affinity (SQLite3 Datatypes Spec Section 3.1)
// ============================================================================

pub enum SqliteAffinity {
    integer,
    text,
    blob,
    real,
    numeric,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .integer => "INTEGER",
            .text => "TEXT",
            .blob => "BLOB",
            .real => "REAL",
            .numeric => "NUMERIC",
        };
    }
}

/// Determines SQLite column type affinity per SQLite3 Type Affinity Rules 1-5.
pub fn resolveSqliteAffinity(raw_type: []const u8): SqliteAffinity {
    const t = trimSpaces(raw_type);
    if (t.len == 0) return .blob;
    if (containsIgnoreCase(t, "INT")) return .integer;
    if (containsIgnoreCase(t, "CHAR") or containsIgnoreCase(t, "CLOB") or containsIgnoreCase(t, "TEXT")) {
        return .text;
    }
    if (containsIgnoreCase(t, "BLOB")) return .blob;
    if (containsIgnoreCase(t, "REAL") or containsIgnoreCase(t, "FLOA") or containsIgnoreCase(t, "DOUB")) {
        return .real;
    }
    return .numeric;
}

/// Normalizes a SQLite type name into canonical Drizzle SQLite type strings.
pub fn normalizeSqliteType(allocator: std.mem.Allocator, raw: []const u8): ![]u8 {
    const t = trimSpaces(raw);
    if (eqlIgnoreCase(t, "int") or eqlIgnoreCase(t, "integer") or
        eqlIgnoreCase(t, "bigint") or eqlIgnoreCase(t, "smallint") or
        eqlIgnoreCase(t, "tinyint") or eqlIgnoreCase(t, "mediumint") or
        eqlIgnoreCase(t, "boolean") or eqlIgnoreCase(t, "bool"))
    {
        return try unsafe { allocator.dupe(u8, "integer") };
    }
    if (eqlIgnoreCase(t, "text") or startsWithIgnoreCase(t, "varchar") or
        startsWithIgnoreCase(t, "char") or eqlIgnoreCase(t, "clob") or
        eqlIgnoreCase(t, "json"))
    {
        return try unsafe { allocator.dupe(u8, "text") };
    }
    if (eqlIgnoreCase(t, "real") or eqlIgnoreCase(t, "double") or
        eqlIgnoreCase(t, "float") or eqlIgnoreCase(t, "double precision"))
    {
        return try unsafe { allocator.dupe(u8, "real") };
    }
    if (eqlIgnoreCase(t, "blob") or eqlIgnoreCase(t, "binary") or eqlIgnoreCase(t, "varbinary")) {
        return try unsafe { allocator.dupe(u8, "blob") };
    }
    if (eqlIgnoreCase(t, "numeric") or startsWithIgnoreCase(t, "decimal") or
        eqlIgnoreCase(t, "date") or eqlIgnoreCase(t, "datetime") or eqlIgnoreCase(t, "timestamp"))
    {
        return try unsafe { allocator.dupe(u8, "numeric") };
    }
    return try unsafe { allocator.dupe(u8, t) };
}

/// Formats a SQLite default value for SQL DDL emission.
pub fn formatSqliteDefaultValue(allocator: std.mem.Allocator, col: SqliteColumn): ![]u8 {
    const raw = col.default_val orelse return try unsafe { allocator.dupe(u8, "") };
    const t = trimSpaces(raw);
    if (t.len == 0) return try unsafe { allocator.dupe(u8, "''") };

    if (t[0] == '\'' or t[0] == '(' or
        eqlIgnoreCase(t, "null") or
        eqlIgnoreCase(t, "true") or
        eqlIgnoreCase(t, "false") or
        eqlIgnoreCase(t, "current_timestamp") or
        eqlIgnoreCase(t, "current_date") or
        eqlIgnoreCase(t, "current_time"))
    {
        return try unsafe { allocator.dupe(u8, t) };
    }

    const aff = resolveSqliteAffinity(col.col_type);
    if (aff == .integer or aff == .real or aff == .numeric) {
        return try unsafe { allocator.dupe(u8, t) };
    }

    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.appendSqlString(allocator, t);
    return try sb.toOwnedSlice(allocator);
}

// ============================================================================
// SQLite Table Recreation Analysis
// ============================================================================

/// Determines whether altering `prev` table into `cur` table requires full SQLite
/// 12-step table recreation (`CREATE TABLE __new_...; INSERT INTO ...; DROP TABLE ...; ALTER TABLE RENAME`).
pub fn sqliteRequiresTableRecreation(prev: SqliteTable, cur: SqliteTable): bool {
    // 1. Any foreign key added, removed, or modified requires recreation in SQLite
    if (prev.foreign_keys.items.len != cur.foreign_keys.items.len) return true;
    for (fk of cur.foreign_keys.items) {
        if (prev_fk := prev.findForeignKey(fk.name)) {
            if (!fk.eql(prev_fk)) return true;
        } else {
            return true;
        }
    }

    // 2. Any composite PK added, removed, or modified requires recreation
    if (prev.composite_primary_keys.items.len != cur.composite_primary_keys.items.len) return true;
    for (pk of cur.composite_primary_keys.items) {
        if (prev_pk := prev.findCompositePk(pk.name)) {
            if (!pk.eql(prev_pk)) return true;
        } else {
            return true;
        }
    }

    // 3. Any CHECK constraint added, removed, or modified requires recreation
    if (prev.check_constraints.items.len != cur.check_constraints.items.len) return true;
    for (chk of cur.check_constraints.items) {
        if (prev_chk := prev.findCheck(chk.name)) {
            if (!chk.eql(prev_chk)) return true;
        } else {
            return true;
        }
    }

    // 4. Any existing column whose type, notNull, primaryKey, autoincrement, default, or generated changed
    for (col of cur.columns.items) {
        if (prev_col := prev.findColumn(col.name)) {
            if (!col.eql(prev_col)) return true;
        } else {
            // Adding a PRIMARY KEY or NOT NULL column without default or generated column requires recreation
            if (col.primary_key or col.generated != null) return true;
            if (col.not_null and col.default_val == null) return true;
        }
    }

    // 5. Dropping a column that is primaryKey, referenced by index, or unique requires recreation
    for (pcol of prev.columns.items) {
        if (cur.findColumn(pcol.name) == null) {
            if (pcol.primary_key) return true;
            for (idx of prev.indexes.items) {
                for (ic of idx.columns.items) {
                    if (std.mem.eql(u8, ic, pcol.name)) return true;
                }
            }
        }
    }

    return false;
}

/// Generates SQLite default unique index name: `{table}_{cols}_unique`.
pub fn sqliteUniqueName(allocator: std.mem.Allocator, table: []const u8, cols: []const []const u8): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, table);
    for (c of cols) {
        try sb.appendByte(allocator, '_');
        try sb.append(allocator, c);
    }
    try sb.append(allocator, "_unique");
    return try sb.toOwnedSlice(allocator);
}

/// Generates SQLite default foreign key name: `{table}_{cols}_{refTable}_{refCols}_fk`.
pub fn sqliteFkName(
    allocator: std.mem.Allocator,
    table_from: []const u8,
    cols_from: []const []const u8,
    table_to: []const u8,
    cols_to: []const []const u8,
): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, table_from);
    for (c of cols_from) {
        try sb.appendByte(allocator, '_');
        try sb.append(allocator, c);
    }
    try sb.appendByte(allocator, '_');
    try sb.append(allocator, table_to);
    for (c of cols_to) {
        try sb.appendByte(allocator, '_');
        try sb.append(allocator, c);
    }
    try sb.append(allocator, "_fk");
    return try sb.toOwnedSlice(allocator);
}

/// Squashes a `SqliteIndex` into a canonical comparison string.
pub fn squashSqliteIndex(allocator: std.mem.Allocator, idx: SqliteIndex): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, idx.name);
    try sb.appendByte(allocator, ';');
    let i: usize = 0;
    while (i < idx.columns.items.len) {
        if (i > 0) try sb.appendByte(allocator, ',');
        try sb.append(allocator, idx.columns.items[i]);
        i += 1;
    }
    try sb.appendByte(allocator, ';');
    try sb.appendBool(allocator, idx.is_unique);
    try sb.appendByte(allocator, ';');
    if (w := idx.where_clause) try sb.append(allocator, w);
    return try sb.toOwnedSlice(allocator);
}

/// Normalizes a `SqliteSchema` with casing and table filters.
pub fn normalizeSqliteSchema(
    allocator: std.mem.Allocator,
    src: SqliteSchema,
    casing: CasingType,
    tables_filter: []const []const u8,
): !SqliteSchema {
    let dst = SqliteSchema.init();
    dst.version = src.version;
    dst.dialect = src.dialect;
    dst.id = src.id;
    dst.prev_id = src.prev_id;

    for (t of src.tables.items) {
        if (!matchesTablesFilter(t.name, tables_filter)) continue;
        if (startsWithIgnoreCase(t.name, "sqlite_")) continue;
        const tname = if (casing == .none) t.name else try applyCasing(allocator, t.name, casing);
        let t2 = SqliteTable.init(tname);
        for (col of t.columns.items) {
            let c2 = col;
            if (casing != .none) {
                c2.name = try applyCasing(allocator, col.name, casing);
            }
            c2.col_type = try normalizeSqliteType(allocator, col.col_type);
            try t2.addColumn(allocator, c2);
        }
        for (idx of t.indexes.items) {
            let idx2 = SqliteIndex.init(idx.name);
            idx2.is_unique = idx.is_unique;
            idx2.where_clause = idx.where_clause;
            for (c of idx.columns.items) try idx2.addColumn(allocator, c);
            try t2.addIndex(allocator, idx2);
        }
        for (fk of t.foreign_keys.items) {
            let fk2 = SqliteForeignKey.init(fk.name, t2.name, fk.table_to);
            fk2.on_delete = fk.on_delete;
            fk2.on_update = fk.on_update;
            let k: usize = 0;
            while (k < fk.columns_from.items.len and k < fk.columns_to.items.len) {
                try fk2.addMapping(allocator, fk.columns_from.items[k], fk.columns_to.items[k]);
                k += 1;
            }
            try t2.addForeignKey(allocator, fk2);
        }
        for (pk of t.composite_primary_keys.items) {
            let pk2 = SqlitePrimaryKey.init(pk.name);
            for (c of pk.columns.items) try pk2.addColumn(allocator, c);
            try t2.addCompositePrimaryKey(allocator, pk2);
        }
        for (uq of t.unique_constraints.items) {
            let uq2 = SqliteUniqueConstraint.init(uq.name);
            for (c of uq.columns.items) try uq2.addColumn(allocator, c);
            try t2.addUniqueConstraint(allocator, uq2);
        }
        for (chk of t.check_constraints.items) {
            try t2.addCheckConstraint(allocator, chk);
        }
        try dst.addTable(allocator, t2);
    }
    for (v of src.views.items) {
        try dst.addView(allocator, v);
    }
    return dst;
}

/// Validates a SQLite schema snapshot and reports structural diagnostics.
pub fn validateSqliteSchema(
    allocator: std.mem.Allocator,
    schema: SqliteSchema,
): !std.ArrayListUnmanaged(Diagnostic) {
    let diags = std.ArrayListUnmanaged(Diagnostic).empty;
    errdefer diags.deinit(allocator);

    let i: usize = 0;
    while (i < schema.tables.items.len) {
        const t = schema.tables.items[i];
        if (t.name.len == 0) {
            try diags.append(allocator, Diagnostic{
                .level = .err,
                .code = "SQ001",
                .message = "SQLite table has an empty name",
            });
        }
        if (startsWithIgnoreCase(t.name, "sqlite_")) {
            try diags.append(allocator, Diagnostic{
                .level = .err,
                .code = "SQ002",
                .message = "SQLite table name cannot start with reserved prefix 'sqlite_'",
            });
        }
        for (col of t.columns.items) {
            if (col.autoincrement and (!col.primary_key or !eqlIgnoreCase(col.col_type, "integer"))) {
                try diags.append(allocator, Diagnostic{
                    .level = .err,
                    .code = "SQ003",
                    .message = "SQLite AUTOINCREMENT is only valid on an INTEGER PRIMARY KEY column",
                });
            }
        }
        i += 1;
    }
    return diags;
}
