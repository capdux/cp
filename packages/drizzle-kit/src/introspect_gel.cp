// Gel (formerly EdgeDB) introspection queries, row-to-snapshot builder,
// Drizzle ORM TypeScript (`drizzle-orm/gel-core`) codegen, and schema diffing helpers.
// Ported from drizzle-kit@0.31.11 (src/introspect-gel.ts, src/serializer/gelSerializer.ts).
const std = @import("std");
import {
    IntrospectCasing,
    SqlBuilder,
    eqlIgnoreCase,
    toCamelCase,
} from "./types.cp";
import {
    DEFAULT_GEL_SCHEMA,
    GelColumn,
    GelIndex,
    GelPolicy,
    GelTable,
    GelSchema,
    gelTypeToDrizzleBuilder,
    gelTypeToPgSqlType,
} from "./gel_schema.cp";

// ============================================================================
// Gel Introspection Queries (PostgreSQL wire protocol catalog)
// ============================================================================

pub const GEL_SCHEMAS_QUERY: []const u8 =
    "SELECT nspname FROM pg_namespace WHERE nspname NOT LIKE 'pg_%' AND nspname != 'information_schema' AND nspname != 'edgedb' AND nspname != 'edgedbstd' ORDER BY nspname;";

pub fn buildGelTablesQuery(allocator: std.mem.Allocator, module_name: []const u8): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, "SELECT table_schema, table_name FROM information_schema.tables WHERE table_type = 'BASE TABLE' AND table_schema = ");
    try sb.appendSqlString(allocator, if (module_name.len == 0) DEFAULT_GEL_SCHEMA else module_name);
    try sb.append(allocator, " ORDER BY table_name;");
    return try sb.toOwnedSlice(allocator);
}

pub fn buildGelColumnsQuery(allocator: std.mem.Allocator, module_name: []const u8): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, "SELECT table_schema, table_name, column_name, data_type, is_nullable, column_default FROM information_schema.columns WHERE table_schema = ");
    try sb.appendSqlString(allocator, if (module_name.len == 0) DEFAULT_GEL_SCHEMA else module_name);
    try sb.append(allocator, " ORDER BY table_name, ordinal_position;");
    return try sb.toOwnedSlice(allocator);
}

// ============================================================================
// Gel Introspection Rows -> GelSchema Builder
// ============================================================================

pub struct GelIntrospectColumnRow {
    pub schema: []const u8 = DEFAULT_GEL_SCHEMA,
    pub table: []const u8 = "",
    pub column: []const u8 = "",
    pub gel_type: []const u8 = "std::str",
    pub is_nullable: bool = true,
    pub is_primary_key: bool = false,
    pub default_val: ([]const u8)? = null,
}

pub fn buildGelSchemaFromRows(
    allocator: std.mem.Allocator,
    rows: []const GelIntrospectColumnRow,
): !GelSchema {
    let schema = GelSchema.init();
    errdefer schema.deinit(allocator);

    for (r of rows) {
        let col = GelColumn.init(r.column, gelTypeToPgSqlType(r.gel_type));
        col.primary_key = r.is_primary_key;
        col.not_null = !r.is_nullable or r.is_primary_key;
        col.default_val = r.default_val;

        let found = false;
        for (*t of schema.tables.items) {
            if (std.mem.eql(u8, t.schema, r.schema) and std.mem.eql(u8, t.name, r.table)) {
                try t.addColumn(allocator, col);
                found = true;
                break;
            }
        }
        if (!found) {
            let t = GelTable.init(r.table, r.schema);
            try t.addColumn(allocator, col);
            try schema.addTable(allocator, t);
        }
    }
    return schema;
}

// ============================================================================
// Drizzle ORM Gel TypeScript Code Generator (`drizzle-orm/gel-core`)
// ============================================================================

pub fn gelSchemaToTypeScript(
    allocator: std.mem.Allocator,
    schema: GelSchema,
    casing: IntrospectCasing,
): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);

    let imports = std.ArrayListUnmanaged([]const u8).empty;
    defer imports.deinit(allocator);
    try addUniqueStr(allocator, &imports, "gelTable");
    for (t of schema.tables.items) {
        for (col of t.columns.items) {
            try addUniqueStr(allocator, &imports, gelTypeToDrizzleBuilder(col.col_type));
        }
    }

    try sb.append(allocator, "import { ");
    let ii: usize = 0;
    while (ii < imports.items.len) {
        if (ii > 0) try sb.append(allocator, ", ");
        try sb.append(allocator, imports.items[ii]);
        ii += 1;
    }
    try sb.append(allocator, " } from \"drizzle-orm/gel-core\";\n\n");

    for (t of schema.tables.items) {
        const t_var = if (casing == .camel) try toCamelCase(allocator, t.name) else try unsafe { allocator.dupe(u8, t.name) };
        defer { unsafe { allocator.free(t_var); } }
        try sb.append(allocator, "export const ");
        try sb.append(allocator, t_var);
        try sb.append(allocator, " = gelTable(\"");
        try sb.append(allocator, t.name);
        try sb.append(allocator, "\", {\n");
        for (col of t.columns.items) {
            const c_var = if (casing == .camel) try toCamelCase(allocator, col.name) else try unsafe { allocator.dupe(u8, col.name) };
            defer { unsafe { allocator.free(c_var); } }
            const builder = gelTypeToDrizzleBuilder(col.col_type);
            try sb.append(allocator, "\t");
            try sb.append(allocator, c_var);
            try sb.append(allocator, ": ");
            try sb.append(allocator, builder);
            try sb.append(allocator, "(\"");
            try sb.append(allocator, col.name);
            try sb.append(allocator, "\")");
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
