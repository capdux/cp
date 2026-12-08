// Extended PostgreSQL `pg_catalog` Introspection SQL Query Builders.
// Covers primary keys, unique constraints, check constraints, materialized views,
// RLS status, roles, extensions, identity columns, generated columns, and schemas.
// Ported from drizzle-kit@0.31.11 (src/serializer/pgSerializer.ts).
const std = @import("std");
import {
    DEFAULT_PG_SCHEMA,
    SqlBuilder,
} from "./types.cp";

pub fn buildPgSchemasQuery(): []const u8 {
    return "SELECT nspname AS schema_name FROM pg_catalog.pg_namespace WHERE nspname NOT LIKE 'pg_%' AND nspname != 'information_schema' ORDER BY nspname;";
}

pub fn buildPgRolesQuery(): []const u8 {
    return "SELECT rolname, rolcreatedb, rolcreaterole, rolinherit FROM pg_catalog.pg_roles WHERE rolname NOT LIKE 'pg_%' ORDER BY rolname;";
}

pub fn buildPgExtensionsQuery(): []const u8 {
    return "SELECT extname, extversion FROM pg_catalog.pg_extension ORDER BY extname;";
}

pub fn buildPgPrimaryKeysQuery(allocator: std.mem.Allocator, schemas: []const []const u8): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, "SELECT tc.table_schema, tc.table_name, tc.constraint_name, kcu.column_name FROM information_schema.table_constraints tc JOIN information_schema.key_column_usage kcu ON tc.constraint_name = kcu.constraint_name AND tc.table_schema = kcu.table_schema WHERE tc.constraint_type = 'PRIMARY KEY' AND tc.table_schema IN (");
    try appendPgStrList(allocator, &sb, schemas);
    try sb.append(allocator, ") ORDER BY tc.table_schema, tc.table_name, kcu.ordinal_position;");
    return try sb.toOwnedSlice(allocator);
}

pub fn buildPgUniqueConstraintsQuery(allocator: std.mem.Allocator, schemas: []const []const u8): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, "SELECT n.nspname AS table_schema, c.relname AS table_name, con.conname AS constraint_name, pg_catalog.pg_get_constraintdef(con.oid) AS definition FROM pg_catalog.pg_constraint con JOIN pg_catalog.pg_class c ON c.oid = con.conrelid JOIN pg_catalog.pg_namespace n ON n.oid = c.relnamespace WHERE con.contype = 'u' AND n.nspname IN (");
    try appendPgStrList(allocator, &sb, schemas);
    try sb.append(allocator, ") ORDER BY n.nspname, c.relname, con.conname;");
    return try sb.toOwnedSlice(allocator);
}

pub fn buildPgCheckConstraintsQuery(allocator: std.mem.Allocator, schemas: []const []const u8): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, "SELECT n.nspname AS table_schema, c.relname AS table_name, con.conname AS constraint_name, pg_catalog.pg_get_constraintdef(con.oid) AS definition FROM pg_catalog.pg_constraint con JOIN pg_catalog.pg_class c ON c.oid = con.conrelid JOIN pg_catalog.pg_namespace n ON n.oid = c.relnamespace WHERE con.contype = 'c' AND n.nspname IN (");
    try appendPgStrList(allocator, &sb, schemas);
    try sb.append(allocator, ") ORDER BY n.nspname, c.relname, con.conname;");
    return try sb.toOwnedSlice(allocator);
}

pub fn buildPgMaterializedViewsQuery(allocator: std.mem.Allocator, schemas: []const []const u8): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, "SELECT schemaname, matviewname, tablespace, ispopulated, definition FROM pg_catalog.pg_matviews WHERE schemaname IN (");
    try appendPgStrList(allocator, &sb, schemas);
    try sb.append(allocator, ") ORDER BY schemaname, matviewname;");
    return try sb.toOwnedSlice(allocator);
}

pub fn buildPgRlsStatusQuery(allocator: std.mem.Allocator, schemas: []const []const u8): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, "SELECT n.nspname AS table_schema, c.relname AS table_name, c.relrowsecurity AS rls_enabled, c.relforcerowsecurity AS rls_forced FROM pg_catalog.pg_class c JOIN pg_catalog.pg_namespace n ON n.oid = c.relnamespace WHERE c.relkind = 'r' AND n.nspname IN (");
    try appendPgStrList(allocator, &sb, schemas);
    try sb.append(allocator, ") ORDER BY n.nspname, c.relname;");
    return try sb.toOwnedSlice(allocator);
}

pub fn buildPgIdentityColumnsQuery(allocator: std.mem.Allocator, schemas: []const []const u8): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, "SELECT table_schema, table_name, column_name, identity_generation, identity_start, identity_increment, identity_maximum, identity_minimum, identity_cycle FROM information_schema.columns WHERE is_identity = 'YES' AND table_schema IN (");
    try appendPgStrList(allocator, &sb, schemas);
    try sb.append(allocator, ") ORDER BY table_schema, table_name, ordinal_position;");
    return try sb.toOwnedSlice(allocator);
}

pub fn buildPgGeneratedColumnsQuery(allocator: std.mem.Allocator, schemas: []const []const u8): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, "SELECT table_schema, table_name, column_name, is_generated, generation_expression FROM information_schema.columns WHERE is_generated != 'NEVER' AND table_schema IN (");
    try appendPgStrList(allocator, &sb, schemas);
    try sb.append(allocator, ") ORDER BY table_schema, table_name, ordinal_position;");
    return try sb.toOwnedSlice(allocator);
}

pub fn buildPgTriggersQuery(allocator: std.mem.Allocator, schemas: []const []const u8): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, "SELECT trigger_schema, event_object_table, trigger_name, event_manipulation, action_timing FROM information_schema.triggers WHERE trigger_schema IN (");
    try appendPgStrList(allocator, &sb, schemas);
    try sb.append(allocator, ") ORDER BY trigger_schema, event_object_table, trigger_name;");
    return try sb.toOwnedSlice(allocator);
}

fn appendPgStrList(allocator: std.mem.Allocator, sb: *SqlBuilder, schemas: []const []const u8): !void {
    const list: []const []const u8 = if (schemas.len == 0) &.{DEFAULT_PG_SCHEMA} else schemas;
    let i: usize = 0;
    while (i < list.len) {
        if (i > 0) try sb.append(allocator, ", ");
        try sb.appendSqlString(allocator, list[i]);
        i += 1;
    }
}
