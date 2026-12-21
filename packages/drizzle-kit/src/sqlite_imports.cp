// SQLite Drizzle ORM import registry, rich column/relations TypeScript codegen,
// and CP schema builder codegen.
// Ported from drizzle-kit@0.31.11 (src/serializer/sqliteImports.ts, src/introspect-sqlite.ts).
const std = @import("std");
import {
    IntrospectCasing,
    SqlBuilder,
    eqlIgnoreCase,
    toCamelCase,
} from "./types.cp";
import {
    SqliteColumn,
    SqliteTable,
    SqliteSchema,
} from "./sqlite_schema.cp";

pub const SQLITE_CORE_IMPORTS: []const []const u8 = &.{
    "sqliteTable",
    "sqliteView",
    "integer",
    "real",
    "text",
    "blob",
    "numeric",
    "index",
    "uniqueIndex",
    "unique",
    "primaryKey",
    "foreignKey",
    "check",
};

pub fn isSqliteCoreImport(symbol: []const u8): bool {
    for (s of SQLITE_CORE_IMPORTS) {
        if (std.mem.eql(u8, s, symbol)) return true;
    }
    return false;
}

/// Formats a rich Drizzle ORM TypeScript column expression for a `SqliteColumn`.
pub fn formatSqliteColumnTs(allocator: std.mem.Allocator, col: SqliteColumn): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);

    const builder: []const u8 = if (eqlIgnoreCase(col.col_type, "integer") or eqlIgnoreCase(col.col_type, "int"))
        "integer"
    else if (eqlIgnoreCase(col.col_type, "real"))
        "real"
    else if (eqlIgnoreCase(col.col_type, "blob"))
        "blob"
    else if (eqlIgnoreCase(col.col_type, "numeric"))
        "numeric"
    else
        "text";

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
    } else if (col.not_null) {
        try sb.append(allocator, ".notNull()");
    }

    if (gen := col.generated) {
        try sb.append(allocator, ".generatedAlwaysAs(sql`");
        try sb.append(allocator, gen.as_expr);
        try sb.append(allocator, "`, { mode: \"");
        try sb.append(allocator, gen.gen_type.asStr());
        try sb.append(allocator, "\" })");
    }

    if (dv := col.default_val) {
        if (eqlIgnoreCase(dv, "current_timestamp")) {
            try sb.append(allocator, ".default(sql`(CURRENT_TIMESTAMP)`)");
        } else {
            try sb.append(allocator, ".default(");
            try sb.append(allocator, dv);
            try sb.appendByte(allocator, ')');
        }
    }

    return try sb.toOwnedSlice(allocator);
}

/// Generates Drizzle ORM `relations.ts` for a `SqliteSchema`.
pub fn sqliteRelationsToTypeScript(
    allocator: std.mem.Allocator,
    schema: SqliteSchema,
    casing: IntrospectCasing,
): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, "import { relations } from \"drizzle-orm/relations\";\n");

    let has_fks = false;
    for (t of schema.tables.items) {
        if (t.foreign_keys.items.len > 0) {
            has_fks = true;
            break;
        }
    }
    if (!has_fks) return try sb.toOwnedSlice(allocator);

    try sb.append(allocator, "import { ");
    let ti: usize = 0;
    while (ti < schema.tables.items.len) {
        if (ti > 0) try sb.append(allocator, ", ");
        const v = if (casing == .camel) try toCamelCase(allocator, schema.tables.items[ti].name) else try unsafe { allocator.dupe(u8, schema.tables.items[ti].name) };
        defer { unsafe { allocator.free(v); } }
        try sb.append(allocator, v);
        ti += 1;
    }
    try sb.append(allocator, " } from \"./schema\";\n\n");

    for (t of schema.tables.items) {
        if (t.foreign_keys.items.len == 0) continue;
        const tv = if (casing == .camel) try toCamelCase(allocator, t.name) else try unsafe { allocator.dupe(u8, t.name) };
        defer { unsafe { allocator.free(tv); } }
        try sb.append(allocator, "export const ");
        try sb.append(allocator, tv);
        try sb.append(allocator, "Relations = relations(");
        try sb.append(allocator, tv);
        try sb.append(allocator, ", ({ one }) => ({\n");
        for (fk of t.foreign_keys.items) {
            const rv = if (casing == .camel) try toCamelCase(allocator, fk.table_to) else try unsafe { allocator.dupe(u8, fk.table_to) };
            defer { unsafe { allocator.free(rv); } }
            try sb.append(allocator, "\t");
            try sb.append(allocator, rv);
            try sb.append(allocator, ": one(");
            try sb.append(allocator, rv);
            try sb.append(allocator, ", { fields: [");
            let ci: usize = 0;
            while (ci < fk.columns_from.items.len) {
                if (ci > 0) try sb.append(allocator, ", ");
                const cf = if (casing == .camel) try toCamelCase(allocator, fk.columns_from.items[ci]) else try unsafe { allocator.dupe(u8, fk.columns_from.items[ci]) };
                defer { unsafe { allocator.free(cf); } }
                try sb.append(allocator, tv);
                try sb.appendByte(allocator, '.');
                try sb.append(allocator, cf);
                ci += 1;
            }
            try sb.append(allocator, "], references: [");
            let ri: usize = 0;
            while (ri < fk.columns_to.items.len) {
                if (ri > 0) try sb.append(allocator, ", ");
                const ct = if (casing == .camel) try toCamelCase(allocator, fk.columns_to.items[ri]) else try unsafe { allocator.dupe(u8, fk.columns_to.items[ri]) };
                defer { unsafe { allocator.free(ct); } }
                try sb.append(allocator, rv);
                try sb.appendByte(allocator, '.');
                try sb.append(allocator, ct);
                ri += 1;
            }
            try sb.append(allocator, "] }),\n");
        }
        try sb.append(allocator, "}));\n\n");
    }

    return try sb.toOwnedSlice(allocator);
}

/// Generates a CP-native builder snippet representing a `SqliteSchema`.
pub fn sqliteSchemaToCpCode(allocator: std.mem.Allocator, schema: SqliteSchema): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, "// Auto-generated CP SQLite schema definition (drizzle-kit@0.31.11)\n");
    try sb.append(allocator, "const std = @import(\"std\");\n");
    try sb.append(allocator, "import { SqliteSchema, SqliteTable, SqliteColumn } from \"drizzle-kit\";\n\n");
    try sb.append(allocator, "pub fn buildSqliteSchema(allocator: std.mem.Allocator): !SqliteSchema {\n");
    try sb.append(allocator, "    let schema = SqliteSchema.init();\n");
    for (t of schema.tables.items) {
        try sb.append(allocator, "    {\n        let tbl = SqliteTable.init(");
        try sb.appendJsonString(allocator, t.name);
        try sb.append(allocator, ");\n");
        for (col of t.columns.items) {
            try sb.append(allocator, "        try tbl.addColumn(allocator, SqliteColumn.init(");
            try sb.appendJsonString(allocator, col.name);
            try sb.append(allocator, ", ");
            try sb.appendJsonString(allocator, col.col_type);
            try sb.append(allocator, ")");
            if (col.primary_key) try sb.append(allocator, ".withPrimaryKey()");
            if (col.autoincrement) try sb.append(allocator, ".withAutoIncrement()");
            if (col.not_null and !col.primary_key) try sb.append(allocator, ".withNotNull()");
            try sb.append(allocator, ");\n");
        }
        try sb.append(allocator, "        try schema.addTable(allocator, tbl);\n    }\n");
    }
    try sb.append(allocator, "    return schema;\n}\n");
    return try sb.toOwnedSlice(allocator);
}
