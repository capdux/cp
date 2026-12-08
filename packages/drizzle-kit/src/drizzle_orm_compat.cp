// Drizzle ORM Type Mapping Matrix & `drizzle.config.ts` Scaffolding Generator.
// Maps Drizzle ORM column types across PostgreSQL, MySQL, SQLite, SingleStore, and Gel
// to canonical SQL types, TypeScript runtime types, and CP native types.
const std = @import("std");
import {
    DEFAULT_OUT_DIR,
    Dialect,
    Driver,
    SqlBuilder,
    eqlIgnoreCase,
} from "./types.cp";

pub struct DrizzleTypeMapping {
    pub dialect: Dialect,
    pub drizzle_builder: []const u8,
    pub sql_type: []const u8,
    pub ts_type: []const u8,
    pub cp_type: []const u8,
    pub supports_autoincrement: bool = false,
    pub supports_length: bool = false,
    pub supports_precision: bool = false,
}

pub const DRIZZLE_TYPE_MATRIX: []const DrizzleTypeMapping = &.{
    // PostgreSQL
    .{ .dialect = .postgresql, .drizzle_builder = "serial", .sql_type = "serial", .ts_type = "number", .cp_type = "i32", .supports_autoincrement = true },
    .{ .dialect = .postgresql, .drizzle_builder = "smallserial", .sql_type = "smallserial", .ts_type = "number", .cp_type = "i16", .supports_autoincrement = true },
    .{ .dialect = .postgresql, .drizzle_builder = "bigserial", .sql_type = "bigserial", .ts_type = "number", .cp_type = "i64", .supports_autoincrement = true },
    .{ .dialect = .postgresql, .drizzle_builder = "integer", .sql_type = "integer", .ts_type = "number", .cp_type = "i32" },
    .{ .dialect = .postgresql, .drizzle_builder = "smallint", .sql_type = "smallint", .ts_type = "number", .cp_type = "i16" },
    .{ .dialect = .postgresql, .drizzle_builder = "bigint", .sql_type = "bigint", .ts_type = "bigint", .cp_type = "i64" },
    .{ .dialect = .postgresql, .drizzle_builder = "boolean", .sql_type = "boolean", .ts_type = "boolean", .cp_type = "bool" },
    .{ .dialect = .postgresql, .drizzle_builder = "real", .sql_type = "real", .ts_type = "number", .cp_type = "f32" },
    .{ .dialect = .postgresql, .drizzle_builder = "doublePrecision", .sql_type = "double precision", .ts_type = "number", .cp_type = "f64" },
    .{ .dialect = .postgresql, .drizzle_builder = "numeric", .sql_type = "numeric", .ts_type = "string", .cp_type = "[]const u8", .supports_precision = true },
    .{ .dialect = .postgresql, .drizzle_builder = "varchar", .sql_type = "varchar", .ts_type = "string", .cp_type = "[]const u8", .supports_length = true },
    .{ .dialect = .postgresql, .drizzle_builder = "char", .sql_type = "char", .ts_type = "string", .cp_type = "[]const u8", .supports_length = true },
    .{ .dialect = .postgresql, .drizzle_builder = "text", .sql_type = "text", .ts_type = "string", .cp_type = "[]const u8" },
    .{ .dialect = .postgresql, .drizzle_builder = "uuid", .sql_type = "uuid", .ts_type = "string", .cp_type = "[36]u8" },
    .{ .dialect = .postgresql, .drizzle_builder = "json", .sql_type = "json", .ts_type = "unknown", .cp_type = "[]const u8" },
    .{ .dialect = .postgresql, .drizzle_builder = "jsonb", .sql_type = "jsonb", .ts_type = "unknown", .cp_type = "[]const u8" },
    .{ .dialect = .postgresql, .drizzle_builder = "date", .sql_type = "date", .ts_type = "string", .cp_type = "[]const u8" },
    .{ .dialect = .postgresql, .drizzle_builder = "timestamp", .sql_type = "timestamp", .ts_type = "Date", .cp_type = "i64", .supports_precision = true },
    .{ .dialect = .postgresql, .drizzle_builder = "time", .sql_type = "time", .ts_type = "string", .cp_type = "[]const u8", .supports_precision = true },
    .{ .dialect = .postgresql, .drizzle_builder = "interval", .sql_type = "interval", .ts_type = "string", .cp_type = "[]const u8" },
    .{ .dialect = .postgresql, .drizzle_builder = "inet", .sql_type = "inet", .ts_type = "string", .cp_type = "[]const u8" },
    .{ .dialect = .postgresql, .drizzle_builder = "cidr", .sql_type = "cidr", .ts_type = "string", .cp_type = "[]const u8" },
    .{ .dialect = .postgresql, .drizzle_builder = "macaddr", .sql_type = "macaddr", .ts_type = "string", .cp_type = "[]const u8" },
    .{ .dialect = .postgresql, .drizzle_builder = "vector", .sql_type = "vector", .ts_type = "number[]", .cp_type = "[]const f32", .supports_length = true },

    // MySQL
    .{ .dialect = .mysql, .drizzle_builder = "serial", .sql_type = "serial", .ts_type = "number", .cp_type = "u64", .supports_autoincrement = true },
    .{ .dialect = .mysql, .drizzle_builder = "int", .sql_type = "int", .ts_type = "number", .cp_type = "i32", .supports_autoincrement = true },
    .{ .dialect = .mysql, .drizzle_builder = "bigint", .sql_type = "bigint", .ts_type = "bigint", .cp_type = "i64", .supports_autoincrement = true },
    .{ .dialect = .mysql, .drizzle_builder = "smallint", .sql_type = "smallint", .ts_type = "number", .cp_type = "i16" },
    .{ .dialect = .mysql, .drizzle_builder = "tinyint", .sql_type = "tinyint", .ts_type = "number", .cp_type = "i8" },
    .{ .dialect = .mysql, .drizzle_builder = "boolean", .sql_type = "boolean", .ts_type = "boolean", .cp_type = "bool" },
    .{ .dialect = .mysql, .drizzle_builder = "decimal", .sql_type = "decimal", .ts_type = "string", .cp_type = "[]const u8", .supports_precision = true },
    .{ .dialect = .mysql, .drizzle_builder = "float", .sql_type = "float", .ts_type = "number", .cp_type = "f32" },
    .{ .dialect = .mysql, .drizzle_builder = "double", .sql_type = "double", .ts_type = "number", .cp_type = "f64" },
    .{ .dialect = .mysql, .drizzle_builder = "varchar", .sql_type = "varchar", .ts_type = "string", .cp_type = "[]const u8", .supports_length = true },
    .{ .dialect = .mysql, .drizzle_builder = "char", .sql_type = "char", .ts_type = "string", .cp_type = "[]const u8", .supports_length = true },
    .{ .dialect = .mysql, .drizzle_builder = "text", .sql_type = "text", .ts_type = "string", .cp_type = "[]const u8" },
    .{ .dialect = .mysql, .drizzle_builder = "json", .sql_type = "json", .ts_type = "unknown", .cp_type = "[]const u8" },
    .{ .dialect = .mysql, .drizzle_builder = "datetime", .sql_type = "datetime", .ts_type = "Date", .cp_type = "i64" },
    .{ .dialect = .mysql, .drizzle_builder = "timestamp", .sql_type = "timestamp", .ts_type = "Date", .cp_type = "i64" },
    .{ .dialect = .mysql, .drizzle_builder = "date", .sql_type = "date", .ts_type = "Date", .cp_type = "[]const u8" },

    // SQLite / Turso
    .{ .dialect = .sqlite, .drizzle_builder = "integer", .sql_type = "integer", .ts_type = "number", .cp_type = "i64", .supports_autoincrement = true },
    .{ .dialect = .sqlite, .drizzle_builder = "real", .sql_type = "real", .ts_type = "number", .cp_type = "f64" },
    .{ .dialect = .sqlite, .drizzle_builder = "text", .sql_type = "text", .ts_type = "string", .cp_type = "[]const u8" },
    .{ .dialect = .sqlite, .drizzle_builder = "blob", .sql_type = "blob", .ts_type = "Buffer", .cp_type = "[]const u8" },
    .{ .dialect = .sqlite, .drizzle_builder = "numeric", .sql_type = "numeric", .ts_type = "string", .cp_type = "[]const u8" },

    // SingleStore
    .{ .dialect = .singlestore, .drizzle_builder = "int", .sql_type = "int", .ts_type = "number", .cp_type = "i32", .supports_autoincrement = true },
    .{ .dialect = .singlestore, .drizzle_builder = "bigint", .sql_type = "bigint", .ts_type = "bigint", .cp_type = "i64", .supports_autoincrement = true },
    .{ .dialect = .singlestore, .drizzle_builder = "varchar", .sql_type = "varchar", .ts_type = "string", .cp_type = "[]const u8", .supports_length = true },
    .{ .dialect = .singlestore, .drizzle_builder = "text", .sql_type = "text", .ts_type = "string", .cp_type = "[]const u8" },
    .{ .dialect = .singlestore, .drizzle_builder = "json", .sql_type = "json", .ts_type = "unknown", .cp_type = "[]const u8" },
    .{ .dialect = .singlestore, .drizzle_builder = "vector", .sql_type = "vector", .ts_type = "number[]", .cp_type = "[]const f32", .supports_length = true },
};

/// Looks up a `DrizzleTypeMapping` by dialect and Drizzle builder name.
pub fn lookupDrizzleType(dialect: Dialect, builder_name: []const u8): DrizzleTypeMapping? {
    const eff_dialect: Dialect = if (dialect == .turso) .sqlite else dialect;
    for (entry of DRIZZLE_TYPE_MATRIX) {
        if (entry.dialect == eff_dialect and eqlIgnoreCase(entry.drizzle_builder, builder_name)) {
            return entry;
        }
    }
    return null;
}

/// Generates a starter `drizzle.config.ts` file for a given dialect, schema path, and out folder.
pub fn generateDrizzleConfigTs(
    allocator: std.mem.Allocator,
    dialect: Dialect,
    schema_path: []const u8,
    out_dir: []const u8,
    driver: Driver,
): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);

    try sb.append(allocator, "import { defineConfig } from \"drizzle-kit\";\n\n");
    try sb.append(allocator, "export default defineConfig({\n");
    try sb.append(allocator, "  out: ");
    try sb.appendJsonString(allocator, if (out_dir.len == 0) DEFAULT_OUT_DIR else out_dir);
    try sb.append(allocator, ",\n  schema: ");
    try sb.appendJsonString(allocator, if (schema_path.len == 0) "./src/db/schema.ts" else schema_path);
    try sb.append(allocator, ",\n  dialect: ");
    try sb.appendJsonString(allocator, dialect.asStr());
    if (driver != .none) {
        try sb.append(allocator, ",\n  driver: ");
        try sb.appendJsonString(allocator, driver.asStr());
    }
    try sb.append(allocator, ",\n  dbCredentials: {\n");
    switch (dialect) {
        .postgresql => try sb.append(allocator, "    url: process.env.DATABASE_URL!,\n"),
        .mysql, .singlestore => try sb.append(allocator, "    url: process.env.DATABASE_URL!,\n"),
        .sqlite => try sb.append(allocator, "    url: process.env.DB_FILE_NAME!,\n"),
        .turso => try sb.append(allocator, "    url: process.env.TURSO_DATABASE_URL!,\n    authToken: process.env.TURSO_AUTH_TOKEN,\n"),
        .gel => {},
    }
    try sb.append(allocator, "  },\n});\n");

    return try sb.toOwnedSlice(allocator);
}
