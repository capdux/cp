// Migration Execution Runner, Transaction Script Builder, Advisory Lock SQL,
// and Dry-Run Execution Audit Log.
const std = @import("std");
import { ManagedVec } from "cap:col";
import {
    Dialect,
    MigrationsConfig,
    SqlBuilder,
    splitStatementsByBreakpoint,
} from "./types.cp";
import {
    MigrationFile,
    AppliedMigration,
    MigrationPlan,
    planPendingMigrations,
    buildCreateMigrationsTableSql,
    buildInsertMigrationRecordSql,
} from "./migrations.cp";

// ============================================================================
// Migration Lock SQL (PostgreSQL advisory lock / MySQL GET_LOCK)
// ============================================================================

pub const DEFAULT_PG_ADVISORY_LOCK_KEY: i64 = 724891234;
pub const DEFAULT_MYSQL_LOCK_NAME: []const u8 = "drizzle_kit_migrate_lock";

/// Generates SQL to acquire a distributed migration lock for `dialect`.
pub fn buildAcquireMigrationLockSql(allocator: std.mem.Allocator, dialect: Dialect): ![]u8 {
    return switch (dialect) {
        .postgresql, .gel => try std.fmt.allocPrint(
            allocator,
            "SELECT pg_advisory_lock({d});",
            .{DEFAULT_PG_ADVISORY_LOCK_KEY},
        ),
        .mysql, .singlestore => try std.fmt.allocPrint(
            allocator,
            "SELECT GET_LOCK('{s}', 30);",
            .{DEFAULT_MYSQL_LOCK_NAME},
        ),
        .sqlite, .turso => try unsafe { allocator.dupe(u8, "BEGIN IMMEDIATE;") },
    };
}

/// Generates SQL to release a distributed migration lock for `dialect`.
pub fn buildReleaseMigrationLockSql(allocator: std.mem.Allocator, dialect: Dialect): ![]u8 {
    return switch (dialect) {
        .postgresql, .gel => try std.fmt.allocPrint(
            allocator,
            "SELECT pg_advisory_unlock({d});",
            .{DEFAULT_PG_ADVISORY_LOCK_KEY},
        ),
        .mysql, .singlestore => try std.fmt.allocPrint(
            allocator,
            "SELECT RELEASE_LOCK('{s}');",
            .{DEFAULT_MYSQL_LOCK_NAME},
        ),
        .sqlite, .turso => try unsafe { allocator.dupe(u8, "COMMIT;") },
    };
}

// ============================================================================
// Migration Execution Step & Script Builder
// ============================================================================

pub struct MigrationExecutionStep {
    pub tag: []const u8 = "",
    pub hash: [64]u8 = std.mem.zeroes([64]u8),
    pub when: i64 = 0,
    pub statements: ManagedVec<[]const u8> = ManagedVec<[]const u8>.init(std.heap.smp_allocator),
    pub record_insert_sql: []u8 = &.{},

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.statements.deinit();
        if (_.record_insert_sql.len > 0) unsafe { allocator.free(_.record_insert_sql); }
    }
}

pub struct MigrationExecutionPlan {
    pub dialect: Dialect = .postgresql,
    pub init_table_sql: []u8 = &.{},
    pub steps: ManagedVec<MigrationExecutionStep> = ManagedVec<MigrationExecutionStep>.init(std.heap.smp_allocator),
    pub skipped_count: usize = 0,

    pub static fn init(dialect: Dialect): MigrationExecutionPlan {
        return MigrationExecutionPlan{ .dialect = dialect };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.init_table_sql.len > 0) unsafe { allocator.free(_.init_table_sql); }
        for (*s of _.steps.items) s.deinit(allocator);
        _.steps.deinit();
    }

    pub fn totalStatementsToRun(): usize {
        let total: usize = 0;
        for (s of _.steps.items) {
            total += s.statements.items.len;
        }
        return total;
    }

    /// Renders a single transactional SQL script for all pending migrations (useful for `--dry-run` or CI).
    pub fn renderTransactionalScript(allocator: std.mem.Allocator): ![]u8 {
        let sb = SqlBuilder.init();
        errdefer sb.deinit(allocator);

        try sb.append(allocator, "-- Drizzle-Kit Migration Execution Script (");
        try sb.append(allocator, _.dialect.asStr());
        try sb.append(allocator, ")\n");
        try sb.append(allocator, _.init_table_sql);
        try sb.append(allocator, "\n\n");

        for (step of _.steps.items) {
            try sb.append(allocator, "-- Migration: ");
            try sb.append(allocator, step.tag);
            try sb.appendByte(allocator, '\n');
            if (_.dialect.supportsMultipleAlterInOneTx()) {
                try sb.append(allocator, "BEGIN;\n");
            }
            for (stmt of step.statements.items) {
                try sb.append(allocator, stmt);
                try sb.appendByte(allocator, '\n');
            }
            try sb.append(allocator, step.record_insert_sql);
            try sb.appendByte(allocator, '\n');
            if (_.dialect.supportsMultipleAlterInOneTx()) {
                try sb.append(allocator, "COMMIT;\n");
            }
            try sb.appendByte(allocator, '\n');
        }

        return try sb.toOwnedSlice(allocator);
    }
}

/// Builds a complete `MigrationExecutionPlan` from local migration files and already-applied DB records.
pub fn buildMigrationExecutionPlan(
    allocator: std.mem.Allocator,
    dialect: Dialect,
    cfg: MigrationsConfig,
    files: []const MigrationFile,
    applied: []const AppliedMigration,
): !MigrationExecutionPlan {
    let exec_plan = MigrationExecutionPlan.init(dialect);
    errdefer exec_plan.deinit(allocator);

    exec_plan.init_table_sql = try buildCreateMigrationsTableSql(allocator, dialect, cfg);

    let pending_plan = try planPendingMigrations(allocator, files, applied);
    defer pending_plan.deinit(allocator);
    exec_plan.skipped_count = pending_plan.already_applied_count;

    for (mf of pending_plan.pending.items) {
        let raw_stmts = try splitStatementsByBreakpoint(allocator, mf.sql);
        defer raw_stmts.deinit();
        let stmts_vec = ManagedVec<[]const u8>.init(allocator);
        for (st of raw_stmts.items) {
            try stmts_vec.push(st);
        }
        let step = MigrationExecutionStep{
            .tag = mf.tag,
            .hash = mf.hash,
            .when = mf.when,
            .statements = stmts_vec,
            .record_insert_sql = try buildInsertMigrationRecordSql(allocator, dialect, cfg, &mf.hash, mf.when),
        };
        if (exec_plan.steps.buf.len == 0) exec_plan.steps.alloc = allocator;
        try exec_plan.steps.push(step);
    }

    return exec_plan;
}
