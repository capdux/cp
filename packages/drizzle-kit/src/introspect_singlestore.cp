// SingleStore schema serialization, type normalization, database introspection queries,
// row-to-snapshot builder, and Drizzle ORM TypeScript (`drizzle-orm/singlestore-core`) codegen.
// Ported from drizzle-kit@0.31.11 (src/serializer/singlestoreSerializer.ts, src/introspect-singlestore.ts).
const std = @import("std");
import {
    CasingType,
    IntrospectCasing,
    SqlBuilder,
    applyCasing,
    trimSpaces,
    eqlIgnoreCase,
    startsWithIgnoreCase,
    toCamelCase,
    matchesTablesFilter,
} from "./types.cp";
import {
    SingleStoreColumn,
    SingleStoreIndex,
    SingleStorePrimaryKey,
    SingleStoreUniqueConstraint,
    SingleStoreTable,
    SingleStoreSchema,
    isSingleStoreVectorType,
} from "./singlestore_schema.cp";
import { parseMysqlType } from "./mysql_serializer.cp";

// ============================================================================
// SingleStore Introspection SQL Queries
// ============================================================================

pub fn buildSingleStoreTablesQuery(allocator: std.mem.Allocator, db_name: []const u8): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, "SELECT TABLE_NAME, STORAGE_TYPE FROM INFORMATION_SCHEMA.TABLES WHERE TABLE_TYPE = 'BASE TABLE' AND TABLE_SCHEMA = ");
    try sb.appendSqlString(allocator, db_name);
    try sb.append(allocator, " ORDER BY TABLE_NAME;");
    return try sb.toOwnedSlice(allocator);
}

pub fn buildSingleStoreColumnsQuery(allocator: std.mem.Allocator, db_name: []const u8): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, "SELECT TABLE_NAME, COLUMN_NAME, COLUMN_TYPE, IS_NULLABLE, COLUMN_KEY, COLUMN_DEFAULT, EXTRA FROM INFORMATION_SCHEMA.COLUMNS WHERE TABLE_SCHEMA = ");
    try sb.appendSqlString(allocator, db_name);
    try sb.append(allocator, " ORDER BY TABLE_NAME, ORDINAL_POSITION;");
    return try sb.toOwnedSlice(allocator);
}

pub fn buildSingleStoreIndexesQuery(allocator: std.mem.Allocator, db_name: []const u8): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, "SELECT TABLE_NAME, INDEX_NAME, COLUMN_NAME, NON_UNIQUE, INDEX_TYPE FROM INFORMATION_SCHEMA.STATISTICS WHERE TABLE_SCHEMA = ");
    try sb.appendSqlString(allocator, db_name);
    try sb.append(allocator, " AND INDEX_NAME != 'PRIMARY' ORDER BY TABLE_NAME, INDEX_NAME, SEQ_IN_INDEX;");
    return try sb.toOwnedSlice(allocator);
}

// ============================================================================
// SingleStore Type Normalization & Serializer
// ============================================================================

/// Normalizes SingleStore column types including `VECTOR(N, F32)` and integer widths.
pub fn normalizeSingleStoreType(allocator: std.mem.Allocator, raw: []const u8): ![]u8 {
    const t = trimSpaces(raw);
    if (isSingleStoreVectorType(t)) {
        return try unsafe { allocator.dupe(u8, t) };
    }
    const p = parseMysqlType(t);
    const b = p.base_type;
    let canonical: []const u8 = b;
    let keep_params = p.params.len > 0;

    if (eqlIgnoreCase(b, "integer") or eqlIgnoreCase(b, "int")) {
        canonical = "int";
        keep_params = false;
    } else if (eqlIgnoreCase(b, "bigint")) {
        canonical = "bigint";
        keep_params = false;
    } else if (eqlIgnoreCase(b, "smallint")) {
        canonical = "smallint";
        keep_params = false;
    } else if (eqlIgnoreCase(b, "tinyint")) {
        if (std.mem.eql(u8, p.params, "1") and !p.is_unsigned) {
            return try unsafe { allocator.dupe(u8, "boolean") };
        }
        canonical = "tinyint";
        keep_params = false;
    } else if (eqlIgnoreCase(b, "bool") or eqlIgnoreCase(b, "boolean")) {
        return try unsafe { allocator.dupe(u8, "boolean") };
    } else if (eqlIgnoreCase(b, "varchar")) {
        canonical = "varchar";
    } else if (eqlIgnoreCase(b, "text") or eqlIgnoreCase(b, "longtext")) {
        canonical = if (eqlIgnoreCase(b, "longtext")) "longtext" else "text";
        keep_params = false;
    } else if (eqlIgnoreCase(b, "json")) {
        canonical = "json";
        keep_params = false;
    } else if (eqlIgnoreCase(b, "decimal") or eqlIgnoreCase(b, "numeric")) {
        canonical = "decimal";
    } else if (eqlIgnoreCase(b, "float")) {
        canonical = "float";
    } else if (eqlIgnoreCase(b, "double")) {
        canonical = "double";
    } else if (eqlIgnoreCase(b, "datetime")) {
        canonical = "datetime";
    } else if (eqlIgnoreCase(b, "timestamp")) {
        canonical = "timestamp";
    } else if (eqlIgnoreCase(b, "date")) {
        canonical = "date";
        keep_params = false;
    }

    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, canonical);
    if (keep_params) {
        try sb.appendByte(allocator, '(');
        try sb.append(allocator, p.params);
        try sb.appendByte(allocator, ')');
    }
    if (p.is_unsigned) {
        try sb.append(allocator, " unsigned");
    }
    return try sb.toOwnedSlice(allocator);
}

/// Normalizes a `SingleStoreSchema` with casing and table filters.
pub fn normalizeSingleStoreSchema(
    allocator: std.mem.Allocator,
    src: SingleStoreSchema,
    casing: CasingType,
    tables_filter: []const []const u8,
): !SingleStoreSchema {
    let dst = SingleStoreSchema.init();
    dst.version = src.version;
    dst.dialect = src.dialect;
    dst.id = src.id;
    dst.prev_id = src.prev_id;

    for (t of src.tables.items) {
        if (!matchesTablesFilter(t.name, tables_filter)) continue;
        const tname = if (casing == .none) t.name else try applyCasing(allocator, t.name, casing);
        let t2 = SingleStoreTable.init(tname);
        for (col of t.columns.items) {
            let c2 = col;
            if (casing != .none) c2.name = try applyCasing(allocator, col.name, casing);
            c2.col_type = try normalizeSingleStoreType(allocator, col.col_type);
            try t2.addColumn(allocator, c2);
        }
        for (idx of t.indexes.items) {
            let idx2 = SingleStoreIndex.init(idx.name);
            idx2.is_unique = idx.is_unique;
            idx2.using_method = idx.using_method;
            for (c of idx.columns.items) try idx2.addColumn(allocator, c);
            try t2.addIndex(allocator, idx2);
        }
        try dst.addTable(allocator, t2);
    }
    return dst;
}

// ============================================================================
// SingleStore Introspection Rows -> Snapshot & TypeScript Codegen
// ============================================================================

pub struct SingleStoreIntrospectColumnRow {
    pub table: []const u8 = "",
    pub column: []const u8 = "",
    pub column_type: []const u8 = "varchar(255)",
    pub is_nullable: bool = true,
    pub is_primary_key: bool = false,
    pub is_autoincrement: bool = false,
    pub default_val: ([]const u8)? = null,
}

pub fn buildSingleStoreSchemaFromRows(
    allocator: std.mem.Allocator,
    col_rows: []const SingleStoreIntrospectColumnRow,
): !SingleStoreSchema {
    let schema = SingleStoreSchema.init();
    errdefer schema.deinit(allocator);

    for (cr of col_rows) {
        let col = SingleStoreColumn.init(cr.column, try normalizeSingleStoreType(allocator, cr.column_type));
        col.primary_key = cr.is_primary_key;
        col.not_null = !cr.is_nullable or cr.is_primary_key;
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
            let t = SingleStoreTable.init(cr.table);
            try t.addColumn(allocator, col);
            try schema.addTable(allocator, t);
        }
    }
    return schema;
}

pub fn singleStoreTypeToDrizzleBuilder(col_type: []const u8): []const u8 {
    if (isSingleStoreVectorType(col_type)) return "vector";
    const p = parseMysqlType(col_type);
    const b = p.base_type;
    if (eqlIgnoreCase(b, "serial")) return "serial";
    if (eqlIgnoreCase(b, "int")) return "int";
    if (eqlIgnoreCase(b, "bigint")) return "bigint";
    if (eqlIgnoreCase(b, "smallint")) return "smallint";
    if (eqlIgnoreCase(b, "tinyint")) return "tinyint";
    if (eqlIgnoreCase(b, "boolean")) return "boolean";
    if (eqlIgnoreCase(b, "decimal")) return "decimal";
    if (eqlIgnoreCase(b, "float")) return "float";
    if (eqlIgnoreCase(b, "double")) return "double";
    if (eqlIgnoreCase(b, "varchar")) return "varchar";
    if (eqlIgnoreCase(b, "char")) return "char";
    if (eqlIgnoreCase(b, "text")) return "text";
    if (eqlIgnoreCase(b, "longtext")) return "longtext";
    if (eqlIgnoreCase(b, "json")) return "json";
    if (eqlIgnoreCase(b, "datetime")) return "datetime";
    if (eqlIgnoreCase(b, "timestamp")) return "timestamp";
    if (eqlIgnoreCase(b, "date")) return "date";
    return "text";
}

pub fn singleStoreSchemaToTypeScript(
    allocator: std.mem.Allocator,
    schema: SingleStoreSchema,
    casing: IntrospectCasing,
): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);

    let imports = std.ArrayListUnmanaged([]const u8).empty;
    defer imports.deinit(allocator);
    try addUniqueStr(allocator, &imports, "singlestoreTable");
    for (t of schema.tables.items) {
        for (col of t.columns.items) {
            try addUniqueStr(allocator, &imports, singleStoreTypeToDrizzleBuilder(col.col_type));
        }
    }

    try sb.append(allocator, "import { ");
    let ii: usize = 0;
    while (ii < imports.items.len) {
        if (ii > 0) try sb.append(allocator, ", ");
        try sb.append(allocator, imports.items[ii]);
        ii += 1;
    }
    try sb.append(allocator, " } from \"drizzle-orm/singlestore-core\";\n\n");

    for (t of schema.tables.items) {
        const t_var = if (casing == .camel) try toCamelCase(allocator, t.name) else try unsafe { allocator.dupe(u8, t.name) };
        defer { unsafe { allocator.free(t_var); } }
        try sb.append(allocator, "export const ");
        try sb.append(allocator, t_var);
        try sb.append(allocator, " = singlestoreTable(\"");
        try sb.append(allocator, t.name);
        try sb.append(allocator, "\", {\n");
        for (col of t.columns.items) {
            const c_var = if (casing == .camel) try toCamelCase(allocator, col.name) else try unsafe { allocator.dupe(u8, col.name) };
            defer { unsafe { allocator.free(c_var); } }
            const builder = singleStoreTypeToDrizzleBuilder(col.col_type);
            try sb.append(allocator, "\t");
            try sb.append(allocator, c_var);
            try sb.append(allocator, ": ");
            try sb.append(allocator, builder);
            try sb.append(allocator, "(\"");
            try sb.append(allocator, col.name);
            try sb.append(allocator, "\")");
            if (col.autoincrement) try sb.append(allocator, ".autoincrement()");
            if (col.primary_key) try sb.append(allocator, ".primaryKey()");
            if (col.not_null and !col.primary_key) try sb.append(allocator, ".notNull()");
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
