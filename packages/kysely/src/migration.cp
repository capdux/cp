// Database Migration Engine for kysely.
// Implements Migrator, Migration, MigrationContext, MigrationInfo, MigrationResult,
// MigrationResultSet, MigrationLock, MemoryMigrationProvider, NO_MIGRATIONS,
// migrateToLatest, migrateUp, migrateDown, migrateTo, and getMigrations.

import { strEq } from "cap:ascii";
import { SqlValue, SqlField } from "./operation_nodes_core.cp";
import { CompiledQuery } from "./query_compiler.cp";
import { Dialect } from "./dialects.cp";
import { SelectQueryBuilder } from "./select_builder.cp";
import { InsertQueryBuilder, UpdateQueryBuilder, DeleteQueryBuilder } from "./dml_builder.cp";
import { SchemaModule, ColumnDefinitionBuilder } from "./schema_builder.cp";
const std = @import("std");

// ============================================================================
// Constants & Enums
// ============================================================================

pub const DEFAULT_MIGRATION_TABLE: string = "kysely_migration";
pub const DEFAULT_MIGRATION_LOCK_TABLE: string = "kysely_migration_lock";
pub const MIGRATION_LOCK_ID: string = "migration_lock";
pub const NO_MIGRATIONS: string = "__kysely_no_migrations__";

pub enum MigrationDirection {
    Up,
    Down,
}

pub enum MigrationStatus {
    Success,
    Error,
    NotExecuted,
}

pub err MigrationError {
    AlreadyLocked,
    TargetMigrationNotFound,
    UnorderedMigrationDetected,
    DownNotSupported,
    MigrationFailed,
}

// ============================================================================
// MigrationContext — Passed into Migration Up/Down Callbacks
// ============================================================================

pub struct MigrationContext {
    allocator: std.mem.Allocator,
    dialect: Dialect,
    executed_queries: std.ArrayListUnmanaged(CompiledQuery) = .empty,

    static fn init(allocator: std.mem.Allocator, dialect: Dialect): MigrationContext {
        return MigrationContext{
            allocator: allocator,
            dialect: dialect,
        };
    }

    fn deinit(*_) {
        _.executed_queries.deinit(_.allocator);
    }

    fn schema(): SchemaModule {
        return SchemaModule.create(_.allocator, _.dialect);
    }

    fn selectFrom(table: string): SelectQueryBuilder! {
        return try SelectQueryBuilder.createFrom(_.allocator, _.dialect, table);
    }

    fn insertInto(table: string): InsertQueryBuilder {
        return InsertQueryBuilder.create(_.allocator, _.dialect, table);
    }

    fn updateTable(table: string): UpdateQueryBuilder! {
        return try UpdateQueryBuilder.create(_.allocator, _.dialect, table);
    }

    fn deleteFrom(table: string): DeleteQueryBuilder! {
        return try DeleteQueryBuilder.create(_.allocator, _.dialect, table);
    }

    fn executeCompiled(*_, compiled: CompiledQuery)! {
        try _.executed_queries.append(_.allocator, compiled);
    }

    fn executeSql(*_, sql_text: string)! {
        try _.executed_queries.append(_.allocator, CompiledQuery.raw(sql_text, []));
    }
}

pub type MigrationFn = *const fn(*MigrationContext) anyerror!void;

// ============================================================================
// Migration, MigrationInfo, MigrationResult, MigrationResultSet
// ============================================================================

pub struct Migration {
    name: string,
    up_fn: MigrationFn? = null,
    down_fn: MigrationFn? = null,
    up_sql: []const string = [],
    down_sql: []const string = [],

    static fn fromFunctions(name: string, up_fn: MigrationFn, down_fn: MigrationFn?): Migration {
        return Migration{
            name: name,
            up_fn: up_fn,
            down_fn: down_fn,
        };
    }

    static fn fromSql(name: string, up_sql: []const string, down_sql: []const string): Migration {
        return Migration{
            name: name,
            up_sql: up_sql,
            down_sql: down_sql,
        };
    }

    fn hasDown(): bool {
        return _.down_fn != null || _.down_sql.len > 0;
    }

    fn runUp(ctx: *MigrationContext)! {
        if (f := _.up_fn) {
            try f(ctx);
        }
        let i: usize = 0;
        while (i < _.up_sql.len) : (i += 1) {
            try ctx.executeSql(_.up_sql[i]);
        }
    }

    fn runDown(ctx: *MigrationContext)! {
        if (f := _.down_fn) {
            try f(ctx);
            return;
        }
        if (_.down_sql.len > 0) {
            let i: usize = 0;
            while (i < _.down_sql.len) : (i += 1) {
                try ctx.executeSql(_.down_sql[i]);
            }
            return;
        }
        return err.DownNotSupported;
    }
}

pub struct MigrationInfo {
    name: string,
    executed_at: string? = null,

    fn isExecuted(): bool {
        return _.executed_at != null;
    }
}

pub struct MigrationResult {
    migration_name: string,
    direction: MigrationDirection,
    status: MigrationStatus,
    error_message: string? = null,
}

pub struct MigrationResultSet {
    results: []const MigrationResult = [],
    error_message: string? = null,

    fn hasError(): bool {
        if (_.error_message != null) return true;
        let i: usize = 0;
        while (i < _.results.len) : (i += 1) {
            if (_.results[i].status == .Error) return true;
        }
        return false;
    }

    fn successCount(): usize {
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.results.len) : (i += 1) {
            if (_.results[i].status == .Success) count += 1;
        }
        return count;
    }
}

// ============================================================================
// MigrationLock
// ============================================================================

pub struct MigrationLock {
    is_locked: bool = false,
    lock_id: string = MIGRATION_LOCK_ID,

    static fn create(): MigrationLock {
        return MigrationLock{};
    }

    fn acquire(*_)! {
        if (_.is_locked) return err.AlreadyLocked;
        _.is_locked = true;
    }

    fn release(*_) {
        _.is_locked = false;
    }
}

// ============================================================================
// MemoryMigrationProvider
// ============================================================================

fn compareStringLex(a: string, b: string): i32 {
    const min_len = if (a.len < b.len) a.len else b.len;
    let i: usize = 0;
    while (i < min_len) : (i += 1) {
        if (a[i] < b[i]) return -1;
        if (a[i] > b[i]) return 1;
    }
    if (a.len < b.len) return -1;
    if (a.len > b.len) return 1;
    return 0;
}

pub struct MemoryMigrationProvider {
    allocator: std.mem.Allocator,
    migrations: std.ArrayListUnmanaged(Migration) = .empty,

    static fn init(allocator: std.mem.Allocator): MemoryMigrationProvider {
        return MemoryMigrationProvider{ allocator: allocator };
    }

    fn deinit(*_) {
        _.migrations.deinit(_.allocator);
    }

    fn add(*_, m: Migration)! {
        try _.migrations.append(_.allocator, m);
    }

    fn getSortedMigrations(allocator: std.mem.Allocator): ([]const Migration)! {
        let out = try unsafe { allocator.dupe(Migration, _.migrations.items) };
        // Insertion sort lexicographically by migration name (matches Kysely's Object.keys().sort())
        let i: usize = 1;
        while (i < out.len) : (i += 1) {
            const key = out[i];
            let j: usize = i;
            while (j > 0 && compareStringLex(out[j - 1].name, key.name) > 0) {
                out[j] = out[j - 1];
                j -= 1;
            }
            out[j] = key;
        }
        return out;
    }
}

// ============================================================================
// Migrator
// ============================================================================

pub struct MigratorProps {
    dialect: Dialect = Dialect.postgres(),
    migration_table_name: string = DEFAULT_MIGRATION_TABLE,
    migration_lock_table_name: string = DEFAULT_MIGRATION_LOCK_TABLE,
    migration_table_schema: string? = null,
    allow_unordered_migrations: bool = false,
}

struct ExecutedMigrationRecord {
    name: string,
    timestamp: string,
}

pub struct Migrator {
    allocator: std.mem.Allocator,
    props: MigratorProps,
    provider: MemoryMigrationProvider,
    lock: MigrationLock = MigrationLock.create(),
    executed: std.ArrayListUnmanaged(ExecutedMigrationRecord) = .empty,
    ctx: MigrationContext,
    tables_ensured: bool = false,
    clock_tick: u64 = 1,

    static fn init(allocator: std.mem.Allocator, props: MigratorProps): Migrator {
        return Migrator{
            allocator: allocator,
            props: props,
            provider: MemoryMigrationProvider.init(allocator),
            lock: MigrationLock.create(),
            ctx: MigrationContext.init(allocator, props.dialect),
        };
    }

    fn deinit(*_) {
        _.provider.deinit();
        _.executed.deinit(_.allocator);
        _.ctx.deinit();
    }

    fn registerMigration(*_, m: Migration)! {
        try _.provider.add(m);
    }

    fn isExecuted(name: string): string? {
        let i: usize = 0;
        while (i < _.executed.items.len) : (i += 1) {
            if (strEq(_.executed.items[i].name, name)) {
                return _.executed.items[i].timestamp;
            }
        }
        return null;
    }

    fn nextTimestamp(*_): string! {
        const t = _.clock_tick;
        _.clock_tick += 1;
        return try std.fmt.allocPrint(_.allocator, "2026-01-01T00:00:{d:0>2}.000Z", .{t});
    }

    fn ensureMigrationTables(*_)! {
        if (_.tables_ensured) return;
        let schema_mod = SchemaModule.create(_.allocator, _.props.dialect);
        if (sc := _.props.migration_table_schema) {
            schema_mod = schema_mod.withSchema(sc);
        }

        // CREATE TABLE IF NOT EXISTS kysely_migration
        let mig_tbl = try schema_mod.createTable(_.props.migration_table_name);
        mig_tbl = mig_tbl.ifNotExists();
        mig_tbl = try mig_tbl.addColumnDef(
            ColumnDefinitionBuilder.create(_.allocator, "name", "varchar(255)").notNull().primaryKey(),
        );
        mig_tbl = try mig_tbl.addColumnDef(
            ColumnDefinitionBuilder.create(_.allocator, "timestamp", "varchar(255)").notNull(),
        );
        try _.ctx.executeCompiled(try mig_tbl.compile());

        // CREATE TABLE IF NOT EXISTS kysely_migration_lock
        let lock_tbl = try schema_mod.createTable(_.props.migration_lock_table_name);
        lock_tbl = lock_tbl.ifNotExists();
        lock_tbl = try lock_tbl.addColumnDef(
            ColumnDefinitionBuilder.create(_.allocator, "id", "varchar(255)").notNull().primaryKey(),
        );
        lock_tbl = try lock_tbl.addColumnDef(
            ColumnDefinitionBuilder.create(_.allocator, "is_locked", "integer").notNull(),
        );
        try _.ctx.executeCompiled(try lock_tbl.compile());

        _.tables_ensured = true;
    }

    fn recordMigrationUp(*_, name: string)! {
        const ts = try _.nextTimestamp();
        try _.executed.append(_.allocator, ExecutedMigrationRecord{
            name: try unsafe { _.allocator.dupe(u8, name) },
            timestamp: ts,
        });
        const fields: []const SqlField = [
            SqlField{ key: "name", value: SqlValue.fromString(name) },
            SqlField{ key: "timestamp", value: SqlValue.fromString(ts) },
        ];
        const ins = try InsertQueryBuilder.create(_.allocator, _.props.dialect, _.props.migration_table_name).values(fields);
        try _.ctx.executeCompiled(try ins.compile());
    }

    fn recordMigrationDown(*_, name: string)! {
        let i: usize = 0;
        while (i < _.executed.items.len) : (i += 1) {
            if (strEq(_.executed.items[i].name, name)) {
                * = _.executed.orderedRemove(i);
                break;
            }
        }
        let del = try DeleteQueryBuilder.create(_.allocator, _.props.dialect, _.props.migration_table_name);
        del = try del.where("name", "=", SqlValue.fromString(name));
        try _.ctx.executeCompiled(try del.compile());
    }

    fn getMigrations(*_): ([]const MigrationInfo)! {
        const sorted = try _.provider.getSortedMigrations(_.allocator);
        let infos = try unsafe { _.allocator.alloc(MigrationInfo, sorted.len) };
        let i: usize = 0;
        while (i < sorted.len) : (i += 1) {
            infos[i] = MigrationInfo{
                name: sorted[i].name,
                executed_at: _.isExecuted(sorted[i].name),
            };
        }
        return infos;
    }

    fn migrateToLatest(*_): MigrationResultSet! {
        try _.ensureMigrationTables();
        try _.lock.acquire();
        defer _.lock.release();

        const sorted = try _.provider.getSortedMigrations(_.allocator);
        let results: std.ArrayListUnmanaged(MigrationResult) = .empty;

        let i: usize = 0;
        while (i < sorted.len) : (i += 1) {
            const m = sorted[i];
            if (_.isExecuted(m.name) != null) continue;
            m.runUp(&_.ctx) catch {
                try results.append(_.allocator, MigrationResult{
                    migration_name: m.name,
                    direction: .Up,
                    status: .Error,
                    error_message: "Migration up failed",
                });
                return MigrationResultSet{
                    results: try results.toOwnedSlice(_.allocator),
                    error_message: "Migration failed",
                };
            };
            try _.recordMigrationUp(m.name);
            try results.append(_.allocator, MigrationResult{
                migration_name: m.name,
                direction: .Up,
                status: .Success,
            });
        }

        return MigrationResultSet{
            results: try results.toOwnedSlice(_.allocator),
            error_message: null,
        };
    }

    fn migrateUp(*_): MigrationResultSet! {
        try _.ensureMigrationTables();
        try _.lock.acquire();
        defer _.lock.release();

        const sorted = try _.provider.getSortedMigrations(_.allocator);
        let results: std.ArrayListUnmanaged(MigrationResult) = .empty;

        let i: usize = 0;
        while (i < sorted.len) : (i += 1) {
            const m = sorted[i];
            if (_.isExecuted(m.name) != null) continue;
            m.runUp(&_.ctx) catch {
                try results.append(_.allocator, MigrationResult{
                    migration_name: m.name,
                    direction: .Up,
                    status: .Error,
                    error_message: "Migration up failed",
                });
                return MigrationResultSet{
                    results: try results.toOwnedSlice(_.allocator),
                    error_message: "Migration failed",
                };
            };
            try _.recordMigrationUp(m.name);
            try results.append(_.allocator, MigrationResult{
                migration_name: m.name,
                direction: .Up,
                status: .Success,
            });
            break;
        }

        return MigrationResultSet{
            results: try results.toOwnedSlice(_.allocator),
            error_message: null,
        };
    }

    fn migrateDown(*_): MigrationResultSet! {
        try _.ensureMigrationTables();
        try _.lock.acquire();
        defer _.lock.release();

        const sorted = try _.provider.getSortedMigrations(_.allocator);
        let results: std.ArrayListUnmanaged(MigrationResult) = .empty;

        let i: usize = sorted.len;
        while (i > 0) {
            i -= 1;
            const m = sorted[i];
            if (_.isExecuted(m.name) == null) continue;
            m.runDown(&_.ctx) catch {
                try results.append(_.allocator, MigrationResult{
                    migration_name: m.name,
                    direction: .Down,
                    status: .Error,
                    error_message: "Migration down failed",
                });
                return MigrationResultSet{
                    results: try results.toOwnedSlice(_.allocator),
                    error_message: "Migration rollback failed",
                };
            };
            try _.recordMigrationDown(m.name);
            try results.append(_.allocator, MigrationResult{
                migration_name: m.name,
                direction: .Down,
                status: .Success,
            });
            break;
        }

        return MigrationResultSet{
            results: try results.toOwnedSlice(_.allocator),
            error_message: null,
        };
    }

    fn migrateTo(*_, target_name: string): MigrationResultSet! {
        try _.ensureMigrationTables();
        try _.lock.acquire();
        defer _.lock.release();

        const sorted = try _.provider.getSortedMigrations(_.allocator);
        let results: std.ArrayListUnmanaged(MigrationResult) = .empty;

        if (strEq(target_name, NO_MIGRATIONS)) {
            let i: usize = sorted.len;
            while (i > 0) {
                i -= 1;
                const m = sorted[i];
                if (_.isExecuted(m.name) == null) continue;
                try m.runDown(&_.ctx);
                try _.recordMigrationDown(m.name);
                try results.append(_.allocator, MigrationResult{
                    migration_name: m.name,
                    direction: .Down,
                    status: .Success,
                });
            }
            return MigrationResultSet{
                results: try results.toOwnedSlice(_.allocator),
                error_message: null,
            };
        }

        let target_idx: usize? = null;
        let idx: usize = 0;
        while (idx < sorted.len) : (idx += 1) {
            if (strEq(sorted[idx].name, target_name)) {
                target_idx = idx;
                break;
            }
        }
        const t_idx = target_idx ?? return err.TargetMigrationNotFound;

        // Run up migrations up to and including t_idx
        let u: usize = 0;
        while (u <= t_idx) : (u += 1) {
            const m = sorted[u];
            if (_.isExecuted(m.name) != null) continue;
            try m.runUp(&_.ctx);
            try _.recordMigrationUp(m.name);
            try results.append(_.allocator, MigrationResult{
                migration_name: m.name,
                direction: .Up,
                status: .Success,
            });
        }

        // Roll back any executed migrations strictly after t_idx
        let d: usize = sorted.len;
        while (d > t_idx + 1) {
            d -= 1;
            const m = sorted[d];
            if (_.isExecuted(m.name) == null) continue;
            try m.runDown(&_.ctx);
            try _.recordMigrationDown(m.name);
            try results.append(_.allocator, MigrationResult{
                migration_name: m.name,
                direction: .Down,
                status: .Success,
            });
        }

        return MigrationResultSet{
            results: try results.toOwnedSlice(_.allocator),
            error_message: null,
        };
    }

    fn executedQueries(): []const CompiledQuery {
        return _.ctx.executed_queries.items;
    }
}
