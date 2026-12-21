// MySQL database metadata introspection queries, row-to-snapshot builder,
// and Drizzle ORM TypeScript (`drizzle-orm/mysql-core`) schema & relations code generator.
// Ported from drizzle-kit@0.31.11 (src/introspect-mysql.ts, src/cli/commands/mysqlIntrospect.ts).
const std = @import("std");
import {
    IntrospectCasing,
    SqlBuilder,
    eqlIgnoreCase,
    toCamelCase,
} from "./types.cp";
import {
    MysqlColumn,
    MysqlIndex,
    MysqlForeignKey,
    MysqlTable,
    MysqlView,
    MysqlSchema,
} from "./mysql_schema.cp";
import { parseMysqlType, normalizeMysqlType } from "./mysql_serializer.cp";

// ============================================================================
// MySQL Introspection SQL Queries (INFORMATION_SCHEMA)
// ============================================================================

pub fn buildMysqlTablesQuery(allocator: std.mem.Allocator, db_name: []const u8): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, "SELECT TABLE_NAME FROM INFORMATION_SCHEMA.TABLES WHERE TABLE_TYPE = 'BASE TABLE' AND TABLE_SCHEMA = ");
    try sb.appendSqlString(allocator, db_name);
    try sb.append(allocator, " ORDER BY TABLE_NAME;");
    return try sb.toOwnedSlice(allocator);
}

pub fn buildMysqlColumnsQuery(allocator: std.mem.Allocator, db_name: []const u8): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, "SELECT TABLE_NAME, COLUMN_NAME, COLUMN_TYPE, IS_NULLABLE, COLUMN_KEY, COLUMN_DEFAULT, EXTRA FROM INFORMATION_SCHEMA.COLUMNS WHERE TABLE_SCHEMA = ");
    try sb.appendSqlString(allocator, db_name);
    try sb.append(allocator, " ORDER BY TABLE_NAME, ORDINAL_POSITION;");
    return try sb.toOwnedSlice(allocator);
}

pub fn buildMysqlIndexesQuery(allocator: std.mem.Allocator, db_name: []const u8): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, "SELECT TABLE_NAME, INDEX_NAME, COLUMN_NAME, NON_UNIQUE, INDEX_TYPE FROM INFORMATION_SCHEMA.STATISTICS WHERE TABLE_SCHEMA = ");
    try sb.appendSqlString(allocator, db_name);
    try sb.append(allocator, " AND INDEX_NAME != 'PRIMARY' ORDER BY TABLE_NAME, INDEX_NAME, SEQ_IN_INDEX;");
    return try sb.toOwnedSlice(allocator);
}

pub fn buildMysqlForeignKeysQuery(allocator: std.mem.Allocator, db_name: []const u8): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, "SELECT kcu.CONSTRAINT_NAME, kcu.TABLE_NAME, kcu.COLUMN_NAME, kcu.REFERENCED_TABLE_NAME, kcu.REFERENCED_COLUMN_NAME, rc.UPDATE_RULE, rc.DELETE_RULE FROM INFORMATION_SCHEMA.KEY_COLUMN_USAGE kcu JOIN INFORMATION_SCHEMA.REFERENTIAL_CONSTRAINTS rc ON kcu.CONSTRAINT_NAME = rc.CONSTRAINT_NAME AND kcu.TABLE_SCHEMA = rc.CONSTRAINT_SCHEMA WHERE kcu.TABLE_SCHEMA = ");
    try sb.appendSqlString(allocator, db_name);
    try sb.append(allocator, " AND kcu.REFERENCED_TABLE_NAME IS NOT NULL ORDER BY kcu.TABLE_NAME, kcu.CONSTRAINT_NAME;");
    return try sb.toOwnedSlice(allocator);
}

pub fn buildMysqlViewsQuery(allocator: std.mem.Allocator, db_name: []const u8): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, "SELECT TABLE_NAME, VIEW_DEFINITION, CHECK_OPTION, SECURITY_TYPE FROM INFORMATION_SCHEMA.VIEWS WHERE TABLE_SCHEMA = ");
    try sb.appendSqlString(allocator, db_name);
    try sb.append(allocator, " ORDER BY TABLE_NAME;");
    return try sb.toOwnedSlice(allocator);
}

// ============================================================================
// MySQL Introspection Rows -> MysqlSchema Builder
// ============================================================================

pub struct MysqlIntrospectColumnRow {
    pub table: []const u8 = "",
    pub column: []const u8 = "",
    pub column_type: []const u8 = "varchar(255)",
    pub is_nullable: bool = true,
    pub is_primary_key: bool = false,
    pub is_autoincrement: bool = false,
    pub default_val: ([]const u8)? = null,
    pub on_update: bool = false,
}

pub struct MysqlIntrospectFkRow {
    pub name: []const u8 = "",
    pub table_from: []const u8 = "",
    pub col_from: []const u8 = "",
    pub table_to: []const u8 = "",
    pub col_to: []const u8 = "",
    pub on_delete: ([]const u8)? = null,
    pub on_update: ([]const u8)? = null,
}

pub fn buildMysqlSchemaFromRows(
    allocator: std.mem.Allocator,
    col_rows: []const MysqlIntrospectColumnRow,
    fk_rows: []const MysqlIntrospectFkRow,
): !MysqlSchema {
    let schema = MysqlSchema.init();
    errdefer schema.deinit(allocator);

    for (cr of col_rows) {
        let col = MysqlColumn.init(cr.column, try normalizeMysqlType(allocator, cr.column_type));
        col.primary_key = cr.is_primary_key;
        col.not_null = !cr.is_nullable or cr.is_primary_key;
        col.autoincrement = cr.is_autoincrement;
        col.default_val = cr.default_val;
        col.on_update = cr.on_update;

        let found = false;
        for (*t of schema.tables.items) {
            if (std.mem.eql(u8, t.name, cr.table)) {
                try t.addColumn(allocator, col);
                found = true;
                break;
            }
        }
        if (!found) {
            let t = MysqlTable.init(cr.table);
            try t.addColumn(allocator, col);
            try schema.addTable(allocator, t);
        }
    }

    for (fr of fk_rows) {
        for (*t of schema.tables.items) {
            if (std.mem.eql(u8, t.name, fr.table_from)) {
                let fk = MysqlForeignKey.init(fr.name, fr.table_from, fr.table_to);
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
// Drizzle ORM MySQL TypeScript Code Generator
// ============================================================================

pub fn mysqlTypeToDrizzleBuilder(col_type: []const u8): []const u8 {
    const p = parseMysqlType(col_type);
    const b = p.base_type;
    if (eqlIgnoreCase(b, "serial")) return "serial";
    if (eqlIgnoreCase(b, "int") or eqlIgnoreCase(b, "integer")) return "int";
    if (eqlIgnoreCase(b, "bigint")) return "bigint";
    if (eqlIgnoreCase(b, "smallint")) return "smallint";
    if (eqlIgnoreCase(b, "mediumint")) return "mediumint";
    if (eqlIgnoreCase(b, "tinyint")) return "tinyint";
    if (eqlIgnoreCase(b, "boolean") or eqlIgnoreCase(b, "bool")) return "boolean";
    if (eqlIgnoreCase(b, "decimal") or eqlIgnoreCase(b, "numeric")) return "decimal";
    if (eqlIgnoreCase(b, "float")) return "float";
    if (eqlIgnoreCase(b, "double")) return "double";
    if (eqlIgnoreCase(b, "varchar")) return "varchar";
    if (eqlIgnoreCase(b, "char")) return "char";
    if (eqlIgnoreCase(b, "text")) return "text";
    if (eqlIgnoreCase(b, "tinytext")) return "tinytext";
    if (eqlIgnoreCase(b, "mediumtext")) return "mediumtext";
    if (eqlIgnoreCase(b, "longtext")) return "longtext";
    if (eqlIgnoreCase(b, "json")) return "json";
    if (eqlIgnoreCase(b, "datetime")) return "datetime";
    if (eqlIgnoreCase(b, "timestamp")) return "timestamp";
    if (eqlIgnoreCase(b, "date")) return "date";
    if (eqlIgnoreCase(b, "time")) return "time";
    if (eqlIgnoreCase(b, "year")) return "year";
    if (eqlIgnoreCase(b, "binary")) return "binary";
    if (eqlIgnoreCase(b, "varbinary")) return "varbinary";
    if (eqlIgnoreCase(b, "enum")) return "mysqlEnum";
    return "text";
}

pub fn mysqlSchemaToTypeScript(
    allocator: std.mem.Allocator,
    schema: MysqlSchema,
    casing: IntrospectCasing,
): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);

    let imports = std.ArrayListUnmanaged([]const u8).empty;
    defer imports.deinit(allocator);
    try addUniqueStr(allocator, &imports, "mysqlTable");
    for (t of schema.tables.items) {
        for (col of t.columns.items) {
            try addUniqueStr(allocator, &imports, mysqlTypeToDrizzleBuilder(col.col_type));
        }
    }

    try sb.append(allocator, "import { ");
    let ii: usize = 0;
    while (ii < imports.items.len) {
        if (ii > 0) try sb.append(allocator, ", ");
        try sb.append(allocator, imports.items[ii]);
        ii += 1;
    }
    try sb.append(allocator, " } from \"drizzle-orm/mysql-core\";\n\n");

    for (t of schema.tables.items) {
        const t_var = if (casing == .camel) try toCamelCase(allocator, t.name) else try unsafe { allocator.dupe(u8, t.name) };
        defer { unsafe { allocator.free(t_var); } }
        try sb.append(allocator, "export const ");
        try sb.append(allocator, t_var);
        try sb.append(allocator, " = mysqlTable(\"");
        try sb.append(allocator, t.name);
        try sb.append(allocator, "\", {\n");
        for (col of t.columns.items) {
            const c_var = if (casing == .camel) try toCamelCase(allocator, col.name) else try unsafe { allocator.dupe(u8, col.name) };
            defer { unsafe { allocator.free(c_var); } }
            const builder = mysqlTypeToDrizzleBuilder(col.col_type);
            const p = parseMysqlType(col.col_type);
            try sb.append(allocator, "\t");
            try sb.append(allocator, c_var);
            try sb.append(allocator, ": ");
            try sb.append(allocator, builder);
            try sb.append(allocator, "(\"");
            try sb.append(allocator, col.name);
            if (eqlIgnoreCase(builder, "varchar") and p.params.len > 0) {
                try sb.append(allocator, "\", { length: ");
                try sb.append(allocator, p.params);
                try sb.append(allocator, " })");
            } else {
                try sb.append(allocator, "\")");
            }
            if (col.autoincrement) try sb.append(allocator, ".autoincrement()");
            if (col.primary_key) try sb.append(allocator, ".primaryKey()");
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
