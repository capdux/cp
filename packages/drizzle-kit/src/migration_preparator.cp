// Migration artifact preparator: builds complete migration output bundles
// (SQL file, snapshot JSON, updated _journal.json, relative output paths, SHA-256 hash,
// custom empty migrations, and dry-run diff summaries) for all supported SQL dialects.
// Ported from drizzle-kit@0.31.11 (src/migrationPreparator.ts).
const std = @import("std");
import { OwnedBytes } from "cap:col";
import {
    ORIGIN_UUID,
    DEFAULT_OUT_DIR,
    Dialect,
    Prefix,
    CasingType,
    Config,
    Journal,
    JournalEntry,
    SqlBuilder,
    generateUuidV4Alloc,
    fnv1a64,
} from "./types.cp";
import { PgSchema } from "./pg_schema.cp";
import { MysqlSchema } from "./mysql_schema.cp";
import { SqliteSchema } from "./sqlite_schema.cp";
import { SingleStoreSchema } from "./singlestore_schema.cp";
import {
    DiffOptions,
    diffPgSnapshots,
    diffMysqlSnapshots,
    diffSqliteSnapshots,
    diffSingleStoreSnapshots,
} from "./snapshots_differ.cp";
import { JsonStatement, deinitStatementList } from "./json_statements.cp";
import { generateMigrationSql } from "./sql_generator.cp";
import { prepareMigrationMetadata } from "./words.cp";
import {
    serializeJournalJson,
    computeMigrationHash,
    formatMigrationSqlPath,
    formatSnapshotJsonPath,
    formatJournalPath,
} from "./migrations.cp";

// ============================================================================
// Prepared Migration Bundle
// ============================================================================

pub struct PreparedMigrationBundle {
    pub has_changes: bool = false,
    pub is_custom: bool = false,
    pub dialect: Dialect = .postgresql,
    pub idx: usize = 0,
    pub when_ms: i64 = 0,
    pub tag: []u8 = &.{},
    pub snapshot_id: []u8 = &.{},
    pub prev_snapshot_id: []const u8 = ORIGIN_UUID,
    pub sql_path: []u8 = &.{},
    pub snapshot_path: []u8 = &.{},
    pub journal_path: []u8 = &.{},
    pub sql_content: []u8 = &.{},
    pub snapshot_json: []u8 = &.{},
    pub journal_json: []u8 = &.{},
    pub sql_hash: [64]u8 = std.mem.zeroes([64]u8),
    pub statement_count: usize = 0,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe {
            if (_.tag.len > 0) allocator.free(_.tag);
            if (_.snapshot_id.len > 0) allocator.free(_.snapshot_id);
            if (_.sql_path.len > 0) allocator.free(_.sql_path);
            if (_.snapshot_path.len > 0) allocator.free(_.snapshot_path);
            if (_.journal_path.len > 0) allocator.free(_.journal_path);
            if (_.sql_content.len > 0) allocator.free(_.sql_content);
            if (_.snapshot_json.len > 0) allocator.free(_.snapshot_json);
            if (_.journal_json.len > 0) allocator.free(_.journal_json);
        }
    }

    /// Formats a human-readable summary of the prepared migration bundle.
    pub fn formatSummary(allocator: std.mem.Allocator): ![]u8 {
        if (!_.has_changes and !_.is_custom) {
            let msg = try OwnedBytes.fromSlice(allocator, "No schema changes, nothing to migrate");
            return try msg.toOwnedSlice();
        }
        return try std.fmt.allocPrint(
            allocator,
            "[{s}] Migration #{d} ({s}): {d} statement(s)\n  SQL:      {s}\n  Snapshot: {s}\n  Journal:  {s}",
            .{
                _.dialect.asStr(),
                _.idx,
                _.tag,
                _.statement_count,
                _.sql_path,
                _.snapshot_path,
                _.journal_path,
            },
        );
    }
}

pub struct PrepareOptions {
    pub out_dir: []const u8 = DEFAULT_OUT_DIR,
    pub prefix: Prefix = .index,
    pub custom_name: ([]const u8)? = null,
    pub breakpoints: bool = true,
    pub epoch_secs: i64 = 1700000000,
    pub seed: u64 = 42,
    pub diff_opts: DiffOptions = DiffOptions{},
}

// ============================================================================
// Multi-Dialect Migration Bundle Preparators
// ============================================================================

/// Prepares a complete PostgreSQL migration bundle from `prev` -> `cur` and appends to `journal`.
pub fn preparePgMigrationBundle(
    allocator: std.mem.Allocator,
    journal: *Journal,
    prev: PgSchema,
    cur: PgSchema,
    opts: PrepareOptions,
): !PreparedMigrationBundle {
    let stmts = try diffPgSnapshots(allocator, prev, cur, opts.diff_opts);
    defer deinitStatementList(allocator, &stmts);

    if (stmts.items.len == 0) {
        return PreparedMigrationBundle{
            .has_changes = false,
            .dialect = .postgresql,
        };
    }

    const sql_content = try generateMigrationSql(allocator, stmts.items, opts.breakpoints);
    errdefer { unsafe { allocator.free(sql_content); } }

    let cur_copy = (&cur).*;
    const snap_seed = fnv1a64(sql_content) ^ opts.seed;
    const snap_id = try generateUuidV4Alloc(allocator, snap_seed);
    errdefer { unsafe { allocator.free(snap_id); } }
    cur_copy.id = snap_id;
    cur_copy.prev_id = prev.id;

    const snap_json = try cur_copy.toJson(allocator);
    errdefer { unsafe { allocator.free(snap_json); } }

    return try finalizeBundle(
        allocator,
        journal,
        .postgresql,
        prev.id,
        snap_id,
        sql_content,
        snap_json,
        stmts.items.len,
        false,
        opts,
    );
}

/// Prepares a complete MySQL migration bundle from `prev` -> `cur` and appends to `journal`.
pub fn prepareMysqlMigrationBundle(
    allocator: std.mem.Allocator,
    journal: *Journal,
    prev: MysqlSchema,
    cur: MysqlSchema,
    opts: PrepareOptions,
): !PreparedMigrationBundle {
    let stmts = try diffMysqlSnapshots(allocator, prev, cur, opts.diff_opts);
    defer deinitStatementList(allocator, &stmts);

    if (stmts.items.len == 0) {
        return PreparedMigrationBundle{
            .has_changes = false,
            .dialect = .mysql,
        };
    }

    const sql_content = try generateMigrationSql(allocator, stmts.items, opts.breakpoints);
    errdefer { unsafe { allocator.free(sql_content); } }

    let cur_copy = (&cur).*;
    const snap_seed = fnv1a64(sql_content) ^ opts.seed;
    const snap_id = try generateUuidV4Alloc(allocator, snap_seed);
    errdefer { unsafe { allocator.free(snap_id); } }
    cur_copy.id = snap_id;
    cur_copy.prev_id = prev.id;

    const snap_json = try cur_copy.toJson(allocator);
    errdefer { unsafe { allocator.free(snap_json); } }

    return try finalizeBundle(
        allocator,
        journal,
        .mysql,
        prev.id,
        snap_id,
        sql_content,
        snap_json,
        stmts.items.len,
        false,
        opts,
    );
}

/// Prepares a complete SQLite / Turso migration bundle from `prev` -> `cur` and appends to `journal`.
pub fn prepareSqliteMigrationBundle(
    allocator: std.mem.Allocator,
    journal: *Journal,
    prev: SqliteSchema,
    cur: SqliteSchema,
    opts: PrepareOptions,
): !PreparedMigrationBundle {
    let stmts = try diffSqliteSnapshots(allocator, prev, cur, opts.diff_opts);
    defer deinitStatementList(allocator, &stmts);

    if (stmts.items.len == 0) {
        return PreparedMigrationBundle{
            .has_changes = false,
            .dialect = .sqlite,
        };
    }

    const sql_content = try generateMigrationSql(allocator, stmts.items, opts.breakpoints);
    errdefer { unsafe { allocator.free(sql_content); } }

    let cur_copy = (&cur).*;
    const snap_seed = fnv1a64(sql_content) ^ opts.seed;
    const snap_id = try generateUuidV4Alloc(allocator, snap_seed);
    errdefer { unsafe { allocator.free(snap_id); } }
    cur_copy.id = snap_id;
    cur_copy.prev_id = prev.id;

    const snap_json = try cur_copy.toJson(allocator);
    errdefer { unsafe { allocator.free(snap_json); } }

    return try finalizeBundle(
        allocator,
        journal,
        .sqlite,
        prev.id,
        snap_id,
        sql_content,
        snap_json,
        stmts.items.len,
        false,
        opts,
    );
}

/// Prepares a complete SingleStore migration bundle from `prev` -> `cur` and appends to `journal`.
pub fn prepareSingleStoreMigrationBundle(
    allocator: std.mem.Allocator,
    journal: *Journal,
    prev: SingleStoreSchema,
    cur: SingleStoreSchema,
    opts: PrepareOptions,
): !PreparedMigrationBundle {
    let stmts = try diffSingleStoreSnapshots(allocator, prev, cur, opts.diff_opts);
    defer deinitStatementList(allocator, &stmts);

    if (stmts.items.len == 0) {
        return PreparedMigrationBundle{
            .has_changes = false,
            .dialect = .singlestore,
        };
    }

    const sql_content = try generateMigrationSql(allocator, stmts.items, opts.breakpoints);
    errdefer { unsafe { allocator.free(sql_content); } }

    let cur_copy = (&cur).*;
    const snap_seed = fnv1a64(sql_content) ^ opts.seed;
    const snap_id = try generateUuidV4Alloc(allocator, snap_seed);
    errdefer { unsafe { allocator.free(snap_id); } }
    cur_copy.id = snap_id;
    cur_copy.prev_id = prev.id;

    const snap_json = try cur_copy.toJson(allocator);
    errdefer { unsafe { allocator.free(snap_json); } }

    return try finalizeBundle(
        allocator,
        journal,
        .singlestore,
        prev.id,
        snap_id,
        sql_content,
        snap_json,
        stmts.items.len,
        false,
        opts,
    );
}

/// Prepares a custom empty SQL migration (`drizzle-kit generate --custom`).
pub fn prepareCustomEmptyMigration(
    allocator: std.mem.Allocator,
    journal: *Journal,
    dialect: Dialect,
    opts: PrepareOptions,
): !PreparedMigrationBundle {
    let sql_buf = try OwnedBytes.fromSlice(
        allocator,
        "-- Custom SQL migration file, put your code below! --\n",
    );
    const sql_content = try sql_buf.toOwnedSlice();
    errdefer { unsafe { allocator.free(sql_content); } }

    const snap_id = try generateUuidV4Alloc(allocator, opts.seed ^ @as(u64, @intCast(journal.nextIndex() + 1)));
    errdefer { unsafe { allocator.free(snap_id); } }

    let snap_buf = try OwnedBytes.fromSlice(allocator, "{}");
    const snap_json = try snap_buf.toOwnedSlice();
    errdefer { unsafe { allocator.free(snap_json); } }

    return try finalizeBundle(
        allocator,
        journal,
        dialect,
        ORIGIN_UUID,
        snap_id,
        sql_content,
        snap_json,
        0,
        true,
        opts,
    );
}

fn finalizeBundle(
    allocator: std.mem.Allocator,
    journal: *Journal,
    dialect: Dialect,
    prev_id: []const u8,
    snap_id: []u8,
    sql_content: []u8,
    snap_json: []u8,
    stmt_count: usize,
    is_custom: bool,
    opts: PrepareOptions,
): !PreparedMigrationBundle {
    const idx = journal.nextIndex();
    const when_ms = opts.epoch_secs * 1000;

    let tag_meta = try prepareMigrationMetadata(
        allocator,
        idx,
        opts.prefix,
        opts.custom_name,
        opts.epoch_secs,
        opts.seed,
    );
    defer {
        unsafe {
            allocator.free(tag_meta.prefix);
            allocator.free(tag_meta.suffix);
        }
    }
    const tag = tag_meta.tag;
    errdefer { unsafe { allocator.free(tag); } }

    const sql_path = try formatMigrationSqlPath(allocator, opts.out_dir, tag);
    errdefer { unsafe { allocator.free(sql_path); } }
    const snap_path = try formatSnapshotJsonPath(allocator, opts.out_dir, idx);
    errdefer { unsafe { allocator.free(snap_path); } }
    const journal_path = try formatJournalPath(allocator, opts.out_dir);
    errdefer { unsafe { allocator.free(journal_path); } }

    try journal.addEntry(allocator, JournalEntry{
        .idx = idx,
        .version = dialect.snapshotVersion(),
        .when = when_ms,
        .tag = tag,
        .breakpoints = opts.breakpoints,
    });

    const journal_json = try serializeJournalJson(allocator, journal.*);
    errdefer { unsafe { allocator.free(journal_json); } }

    return PreparedMigrationBundle{
        .has_changes = true,
        .is_custom = is_custom,
        .dialect = dialect,
        .idx = idx,
        .when_ms = when_ms,
        .tag = tag,
        .snapshot_id = snap_id,
        .prev_snapshot_id = prev_id,
        .sql_path = sql_path,
        .snapshot_path = snap_path,
        .journal_path = journal_path,
        .sql_content = sql_content,
        .snapshot_json = snap_json,
        .journal_json = journal_json,
        .sql_hash = computeMigrationHash(sql_content),
        .statement_count = stmt_count,
    };
}
