// SQLite / Turso database metadata introspection queries, CREATE TABLE DDL helpers,
// row-to-snapshot builder, and Drizzle ORM TypeScript (`drizzle-orm/sqlite-core`) codegen.
// Ported from drizzle-kit@0.31.11 (src/introspect-sqlite.ts, src/cli/commands/sqliteIntrospect.ts).
const std = @import("std");
import {
    IntrospectCasing,
    SqlBuilder,
    eqlIgnoreCase,
    containsIgnoreCase,
    toCamelCase,
} from "./types.cp";
import {
    SqliteColumn,
    SqliteIndex,
    SqliteForeignKey,
    SqliteTable,
    SqliteView,
    SqliteSchema,
} from "./sqlite_schema.cp";
import { normalizeSqliteType } from "./sqlite_serializer.cp";

// ============================================================================
// SQLite Introspection Queries
// ============================================================================

pub const SQLITE_TABLES_QUERY: []const u8 =
    "SELECT name, sql FROM sqlite_master WHERE type = 'table' AND name NOT LIKE 'sqlite_%' ORDER BY name;";

pub const SQLITE_VIEWS_QUERY: []const u8 =
    "SELECT name, sql FROM sqlite_master WHERE type = 'view' ORDER BY name;";

pub fn buildSqliteTableInfoQuery(allocator: std.mem.Allocator, table_name: []const u8): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, "PRAGMA table_xinfo(");
    try sb.appendBacktickIdent(allocator, table_name);
    try sb.append(allocator, ");");
    return try sb.toOwnedSlice(allocator);
}

pub fn buildSqliteIndexListQuery(allocator: std.mem.Allocator, table_name: []const u8): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, "PRAGMA index_list(");
    try sb.appendBacktickIdent(allocator, table_name);
    try sb.append(allocator, ");");
    return try sb.toOwnedSlice(allocator);
}

pub fn buildSqliteForeignKeyListQuery(allocator: std.mem.Allocator, table_name: []const u8): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, "PRAGMA foreign_key_list(");
    try sb.appendBacktickIdent(allocator, table_name);
    try sb.append(allocator, ");");
    return try sb.toOwnedSlice(allocator);
}

/// Detects whether a SQLite `CREATE TABLE` DDL string declares `AUTOINCREMENT`.
pub fn sqliteDdlHasAutoincrement(create_sql: []const u8): bool {
    return containsIgnoreCase(create_sql, "AUTOINCREMENT");
}

// ============================================================================
// SQLite Introspection Rows -> SqliteSchema Builder
// ============================================================================

pub struct SqliteIntrospectColumnRow {
    pub table: []const u8 = "",
    pub column: []const u8 = "",
    pub col_type: []const u8 = "text",
    pub not_null: bool = false,
    pub is_primary_key: bool = false,
    pub is_autoincrement: bool = false,
    pub default_val: ([]const u8)? = null,
}

pub struct SqliteIntrospectFkRow {
    pub name: []const u8 = "",
    pub table_from: []const u8 = "",
    pub col_from: []const u8 = "",
    pub table_to: []const u8 = "",
    pub col_to: []const u8 = "",
    pub on_delete: ([]const u8)? = null,
    pub on_update: ([]const u8)? = null,
}

pub fn buildSqliteSchemaFromRows(
    allocator: std.mem.Allocator,
    col_rows: []const SqliteIntrospectColumnRow,
    fk_rows: []const SqliteIntrospectFkRow,
): !SqliteSchema {
    let schema = SqliteSchema.init();
    errdefer schema.deinit(allocator);

    for (cr of col_rows) {
        let col = SqliteColumn.init(cr.column, try normalizeSqliteType(allocator, cr.col_type));
        col.primary_key = cr.is_primary_key;
        col.not_null = cr.not_null or cr.is_primary_key;
        col.autoincrement = cr.is_autoincrement;
        col.default_val = cr.default_val;

        let found = false;
        for (*t of schema.tables.items) {
            if (std.mem.eql(u8, t.name, cr.table)) {
                try t.addColumn(allocator, col);
                found = true;
                break;
            }
        }
        if (!found) {
            let t = SqliteTable.init(cr.table);
            try t.addColumn(allocator, col);
            try schema.addTable(allocator, t);
        }
    }

    for (fr of fk_rows) {
        for (*t of schema.tables.items) {
            if (std.mem.eql(u8, t.name, fr.table_from)) {
                let fk = SqliteForeignKey.init(fr.name, fr.table_from, fr.table_to);
                fk.on_delete = fr.on_delete;
                fk.on_update = fr.on_update;
                try fk.addMapping(allocator, fr.col_from, fr.col_to);
                try t.addForeignKey(allocator, fk);
                break;
            }
        }
    }

    return schema;
}

// ============================================================================
// Drizzle ORM SQLite TypeScript Code Generator
// ============================================================================

pub fn sqliteTypeToDrizzleBuilder(col_type: []const u8): []const u8 {
    if (eqlIgnoreCase(col_type, "integer") or eqlIgnoreCase(col_type, "int")) return "integer";
    if (eqlIgnoreCase(col_type, "real")) return "real";
    if (eqlIgnoreCase(col_type, "blob")) return "blob";
    if (eqlIgnoreCase(col_type, "numeric")) return "numeric";
    return "text";
}

pub fn sqliteSchemaToTypeScript(
    allocator: std.mem.Allocator,
    schema: SqliteSchema,
    casing: IntrospectCasing,
): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);

    let imports = std.ArrayListUnmanaged([]const u8).empty;
    defer imports.deinit(allocator);
    try addUniqueStr(allocator, &imports, "sqliteTable");
    for (t of schema.tables.items) {
        for (col of t.columns.items) {
            try addUniqueStr(allocator, &imports, sqliteTypeToDrizzleBuilder(col.col_type));
        }
    }

    try sb.append(allocator, "import { ");
    let ii: usize = 0;
    while (ii < imports.items.len) {
        if (ii > 0) try sb.append(allocator, ", ");
        try sb.append(allocator, imports.items[ii]);
        ii += 1;
    }
    try sb.append(allocator, " } from \"drizzle-orm/sqlite-core\";\n\n");

    for (t of schema.tables.items) {
        const t_var = if (casing == .camel) try toCamelCase(allocator, t.name) else try unsafe { allocator.dupe(u8, t.name) };
        defer { unsafe { allocator.free(t_var); } }
        try sb.append(allocator, "export const ");
        try sb.append(allocator, t_var);
        try sb.append(allocator, " = sqliteTable(\"");
        try sb.append(allocator, t.name);
        try sb.append(allocator, "\", {\n");
        for (col of t.columns.items) {
            const c_var = if (casing == .camel) try toCamelCase(allocator, col.name) else try unsafe { allocator.dupe(u8, col.name) };
            defer { unsafe { allocator.free(c_var); } }
            const builder = sqliteTypeToDrizzleBuilder(col.col_type);
            try sb.append(allocator, "\t");
            try sb.append(allocator, c_var);
            try sb.append(allocator, ": ");
            try sb.append(allocator, builder);
            try sb.append(allocator, "(\"");
            try sb.append(allocator, col.name);
            try sb.append(allocator, "\")");
            if (col.primary_key) {
                if (col.autoincrement) {
                    try sb.append(allocator, ".primaryKey({ autoIncrement: true })");
                } else {
                    try sb.append(allocator, ".primaryKey()");
                }
            }
            if (col.not_null and !col.primary_key) try sb.append(allocator, ".notNull()");
            if (dv := col.default_val) {
                try sb.append(allocator, ".default(");
                try sb.append(allocator, dv);
                try sb.appendByte(allocator, ')');
            }
            try sb.append(allocator, ",\n");
        }
        try sb.append(allocator, "});\n\n");
    }

    return try sb.toOwnedSlice(allocator);
}

fn addUniqueStr(allocator: std.mem.Allocator, list: *std.ArrayListUnmanaged([]const u8), val: []const u8): !void {
    for (item of list.items) {
        if (std.mem.eql(u8, item, val)) return;
    }
    try list.append(allocator, val);
}
