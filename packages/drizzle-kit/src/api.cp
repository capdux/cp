// Programmatic API mirroring `drizzle-kit/api` (`src/api.ts`).
// Exposes generateDrizzleJson, generateMigration, generateSQL, generateMySQLDrizzleJson,
// generateMySQLMigration, generateSQLiteDrizzleJson, generateSQLiteMigration,
// generateSingleStoreDrizzleJson, generateSingleStoreMigration, pushSchema,
// pushMySQLSchema, pushSQLiteSchema, pushSingleStoreSchema, upPgSnapshot, and Studio server configs.
const std = @import("std");
import { ManagedVec } from "cap:col";
import {
    Dialect,
    CasingType,
    ORIGIN_UUID,
    SqlBuilder,
    generateUuidV4Alloc,
    fnv1a64,
} from "./types.cp";
import { PgSchema } from "./pg_schema.cp";
import { MysqlSchema } from "./mysql_schema.cp";
import { SqliteSchema } from "./sqlite_schema.cp";
import { SingleStoreSchema } from "./singlestore_schema.cp";
import { normalizePgSchema } from "./pg_serializer.cp";
import { normalizeMysqlSchema } from "./mysql_serializer.cp";
import { normalizeSqliteSchema } from "./sqlite_serializer.cp";
import {
    DiffOptions,
    diffPgSnapshots,
    diffMysqlSnapshots,
    diffSqliteSnapshots,
    diffSingleStoreSnapshots,
} from "./snapshots_differ.cp";
import { deinitStatementList } from "./json_statements.cp";
import { fromJson, generateMigrationSql } from "./sql_generator.cp";
import { analyzePushSafety, PushSafetyReport } from "./statement_combiner.cp";
import { upPgSnapshot, UpgradeResult } from "./migrations.cp";
import { StudioServerConfig } from "./studio.cp";

// ============================================================================
// Push Result Structure (mirroring `drizzle-kit/api` pushSchema return type)
// ============================================================================

pub struct PushResult {
    pub has_data_loss: bool = false,
    pub warnings: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.smp_allocator),
    pub statements_to_execute: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.smp_allocator),

    pub static fn init(): PushResult {
        return PushResult{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (w of _.warnings.items) unsafe { allocator.free(w); }
        _.warnings.deinit();
        for (s of _.statements_to_execute.items) unsafe { allocator.free(s); }
        _.statements_to_execute.deinit();
    }

    pub fn statementCount(): usize {
        return _.statements_to_execute.items.len;
    }

    pub fn warningCount(): usize {
        return _.warnings.items.len;
    }
}

// ============================================================================
// PostgreSQL Programmatic API
// ============================================================================

/// Serializes a `PgSchema` into Drizzle v7 JSON (with deterministic UUID if unset).
pub fn generateDrizzleJson(
    allocator: std.mem.Allocator,
    schema: PgSchema,
    prev_id: ([]const u8)?,
    casing: CasingType,
): ![]u8 {
    let norm = try normalizePgSchema(allocator, schema, casing, &.{}, &.{}, false);
    defer norm.deinit(allocator);

    let generated_id: ([]u8)? = null;
    defer if (gid := generated_id) unsafe { allocator.free(gid); }

    if (std.mem.eql(u8, norm.id, ORIGIN_UUID)) {
        const tmp_json = try norm.toJson(allocator);
        const seed = fnv1a64(tmp_json);
        unsafe { allocator.free(tmp_json); }
        generated_id = try generateUuidV4Alloc(allocator, seed);
        norm.id = generated_id.?;
    }
    if (pid := prev_id) {
        norm.prev_id = pid;
    }
    return try norm.toJson(allocator);
}

/// Generates PostgreSQL migration SQL statement list between two `PgSchema` snapshots.
pub fn generateMigration(
    allocator: std.mem.Allocator,
    prev: PgSchema,
    cur: PgSchema,
): !ManagedVec<[]u8> {
    let stmts = try diffPgSnapshots(allocator, prev, cur, DiffOptions{});
    defer deinitStatementList(allocator, &stmts);
    return try fromJson(allocator, stmts.items);
}

/// Generates a single combined PostgreSQL SQL migration string with optional breakpoints.
pub fn generateSQL(
    allocator: std.mem.Allocator,
    prev: PgSchema,
    cur: PgSchema,
    breakpoints: bool,
): ![]u8 {
    let stmts = try diffPgSnapshots(allocator, prev, cur, DiffOptions{});
    defer deinitStatementList(allocator, &stmts);
    return try generateMigrationSql(allocator, stmts.items, breakpoints);
}

/// Computes a PostgreSQL `pushSchema` execution plan with data-loss warnings and DDL statements.
pub fn pushSchema(
    allocator: std.mem.Allocator,
    remote_db_schema: PgSchema,
    local_schema: PgSchema,
): !PushResult {
    let stmts = try diffPgSnapshots(allocator, remote_db_schema, local_schema, DiffOptions{});
    defer deinitStatementList(allocator, &stmts);

    let safety = try analyzePushSafety(allocator, stmts.items);
    defer safety.deinit(allocator);

    let res = PushResult.init();
    res.warnings.alloc = allocator;
    res.statements_to_execute.alloc = allocator;
    errdefer res.deinit(allocator);
    res.has_data_loss = safety.has_data_loss;

    for (w of safety.warnings.items) {
        try res.warnings.push(try unsafe { allocator.dupe(u8, w.message) });
    }
    let sql_list = try fromJson(allocator, stmts.items);
    defer sql_list.deinit();
    for (s of sql_list.items) {
        try res.statements_to_execute.push(s);
    }

    return res;
}

// ============================================================================
// MySQL Programmatic API
// ============================================================================

pub fn generateMySQLDrizzleJson(
    allocator: std.mem.Allocator,
    schema: MysqlSchema,
    prev_id: ([]const u8)?,
    casing: CasingType,
): ![]u8 {
    let norm = try normalizeMysqlSchema(allocator, schema, casing, &.{});
    defer norm.deinit(allocator);
    if (pid := prev_id) norm.prev_id = pid;
    return try norm.toJson(allocator);
}

pub fn generateMySQLMigration(
    allocator: std.mem.Allocator,
    prev: MysqlSchema,
    cur: MysqlSchema,
): !ManagedVec<[]u8> {
    let stmts = try diffMysqlSnapshots(allocator, prev, cur, DiffOptions{});
    defer deinitStatementList(allocator, &stmts);
    return try fromJson(allocator, stmts.items);
}

pub fn pushMySQLSchema(
    allocator: std.mem.Allocator,
    remote_db_schema: MysqlSchema,
    local_schema: MysqlSchema,
): !PushResult {
    let stmts = try diffMysqlSnapshots(allocator, remote_db_schema, local_schema, DiffOptions{});
    defer deinitStatementList(allocator, &stmts);

    let safety = try analyzePushSafety(allocator, stmts.items);
    defer safety.deinit(allocator);

    let res = PushResult.init();
    res.warnings.alloc = allocator;
    res.statements_to_execute.alloc = allocator;
    errdefer res.deinit(allocator);
    res.has_data_loss = safety.has_data_loss;
    for (w of safety.warnings.items) {
        try res.warnings.push(try unsafe { allocator.dupe(u8, w.message) });
    }
    let sql_list = try fromJson(allocator, stmts.items);
    defer sql_list.deinit();
    for (s of sql_list.items) {
        try res.statements_to_execute.push(s);
    }
    return res;
}

// ============================================================================
// SQLite / Turso Programmatic API
// ============================================================================

pub fn generateSQLiteDrizzleJson(
    allocator: std.mem.Allocator,
    schema: SqliteSchema,
    prev_id: ([]const u8)?,
    casing: CasingType,
): ![]u8 {
    let norm = try normalizeSqliteSchema(allocator, schema, casing, &.{});
    defer norm.deinit(allocator);
    if (pid := prev_id) norm.prev_id = pid;
    return try norm.toJson(allocator);
}

pub fn generateSQLiteMigration(
    allocator: std.mem.Allocator,
    prev: SqliteSchema,
    cur: SqliteSchema,
): !ManagedVec<[]u8> {
    let stmts = try diffSqliteSnapshots(allocator, prev, cur, DiffOptions{});
    defer deinitStatementList(allocator, &stmts);
    return try fromJson(allocator, stmts.items);
}

pub fn pushSQLiteSchema(
    allocator: std.mem.Allocator,
    remote_db_schema: SqliteSchema,
    local_schema: SqliteSchema,
): !PushResult {
    let stmts = try diffSqliteSnapshots(allocator, remote_db_schema, local_schema, DiffOptions{});
    defer deinitStatementList(allocator, &stmts);

    let safety = try analyzePushSafety(allocator, stmts.items);
    defer safety.deinit(allocator);

    let res = PushResult.init();
    res.warnings.alloc = allocator;
    res.statements_to_execute.alloc = allocator;
    errdefer res.deinit(allocator);
    res.has_data_loss = safety.has_data_loss;
    for (w of safety.warnings.items) {
        try res.warnings.push(try unsafe { allocator.dupe(u8, w.message) });
    }
    let sql_list = try fromJson(allocator, stmts.items);
    defer sql_list.deinit();
    for (s of sql_list.items) {
        try res.statements_to_execute.push(s);
    }
    return res;
}

// ============================================================================
// SingleStore Programmatic API
// ============================================================================

pub fn generateSingleStoreDrizzleJson(
    allocator: std.mem.Allocator,
    schema: SingleStoreSchema,
    prev_id: ([]const u8)?,
): ![]u8 {
    const out_schema = SingleStoreSchema{
        .version = schema.version,
        .dialect = schema.dialect,
        .id = schema.id,
        .prev_id = prev_id orelse schema.prev_id,
        .tables = schema.tables,
        .meta = schema.meta,
    };
    return try out_schema.toJson(allocator);
}

pub fn generateSingleStoreMigration(
    allocator: std.mem.Allocator,
    prev: SingleStoreSchema,
    cur: SingleStoreSchema,
): !ManagedVec<[]u8> {
    let stmts = try diffSingleStoreSnapshots(allocator, prev, cur, DiffOptions{});
    defer deinitStatementList(allocator, &stmts);
    return try fromJson(allocator, stmts.items);
}

pub fn pushSingleStoreSchema(
    allocator: std.mem.Allocator,
    remote_db_schema: SingleStoreSchema,
    local_schema: SingleStoreSchema,
): !PushResult {
    let stmts = try diffSingleStoreSnapshots(allocator, remote_db_schema, local_schema, DiffOptions{});
    defer deinitStatementList(allocator, &stmts);

    let safety = try analyzePushSafety(allocator, stmts.items);
    defer safety.deinit(allocator);

    let res = PushResult.init();
    res.warnings.alloc = allocator;
    res.statements_to_execute.alloc = allocator;
    errdefer res.deinit(allocator);
    res.has_data_loss = safety.has_data_loss;
    for (w of safety.warnings.items) {
        try res.warnings.push(try unsafe { allocator.dupe(u8, w.message) });
    }
    let sql_list = try fromJson(allocator, stmts.items);
    defer sql_list.deinit();
    for (s of sql_list.items) {
        try res.statements_to_execute.push(s);
    }
    return res;
}

// ============================================================================
// Studio Server Config Factories
// ============================================================================

pub fn startStudioPostgresServer(host: []const u8, port: u16): StudioServerConfig {
    let cfg = StudioServerConfig.defaultFor(.postgresql);
    if (host.len > 0) cfg.host = host;
    if (port > 0) cfg.port = port;
    return cfg;
}

pub fn startStudioMySQLServer(host: []const u8, port: u16): StudioServerConfig {
    let cfg = StudioServerConfig.defaultFor(.mysql);
    if (host.len > 0) cfg.host = host;
    if (port > 0) cfg.port = port;
    return cfg;
}

pub fn startStudioSQLiteServer(host: []const u8, port: u16): StudioServerConfig {
    let cfg = StudioServerConfig.defaultFor(.sqlite);
    if (host.len > 0) cfg.host = host;
    if (port > 0) cfg.port = port;
    return cfg;
}

pub fn startStudioSingleStoreServer(host: []const u8, port: u16): StudioServerConfig {
    let cfg = StudioServerConfig.defaultFor(.singlestore);
    if (host.len > 0) cfg.host = host;
    if (port > 0) cfg.port = port;
    return cfg;
}
