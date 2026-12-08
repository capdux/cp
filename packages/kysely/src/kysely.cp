// Root Kysely client, QueryCreator, QueryExecutor, Driver/Connection/Transaction
// abstractions, ConnectionProvider, LogEvent/LogConfig, and MemoryDriver.

import { strEq } from "cap:ascii";
import {
    SqlValue,
    SqlField,
    SqlRow,
    QueryResult,
} from "./operation_nodes_core.cp";
import { OperationNode } from "./node_visitor.cp";
import { QueryId, CompiledQuery } from "./query_compiler.cp";
import { Dialect, DialectKind } from "./dialects.cp";
import { FunctionModule, DynamicModule, ExpressionBuilder } from "./expression.cp";
import { SelectQueryBuilder } from "./select_builder.cp";
import {
    InsertQueryBuilder,
    UpdateQueryBuilder,
    DeleteQueryBuilder,
    MergeQueryBuilder,
    WithSchema,
} from "./dml_builder.cp";
import { SchemaModule } from "./schema_builder.cp";
import { KyselyPlugin, PluginPipeline } from "./plugins.cp";
import { Migrator, MigratorProps } from "./migration.cp";
const std = @import("std");

// ============================================================================
// Errors & Transaction Settings
// ============================================================================

pub err KyselyError {
    AbortedTransaction,
    ConnectionDestroyed,
    NotInTransaction,
    NoResult,
    QueryExecutionFailed,
}

pub enum IsolationLevel {
    ReadUncommitted,
    ReadCommitted,
    RepeatableRead,
    Serializable,
    Snapshot,
}

pub fn isolationLevelSql(level: IsolationLevel): string {
    switch (level) {
        .ReadUncommitted => return "read uncommitted",
        .ReadCommitted => return "read committed",
        .RepeatableRead => return "repeatable read",
        .Serializable => return "serializable",
        .Snapshot => return "snapshot",
    }
}

pub enum AccessMode {
    ReadOnly,
    ReadWrite,
}

pub fn accessModeSql(mode: AccessMode): string {
    switch (mode) {
        .ReadOnly => return "read only",
        .ReadWrite => return "read write",
    }
}

pub struct TransactionSettings {
    isolation_level: IsolationLevel? = null,
    access_mode: AccessMode? = null,

    static fn defaultSettings(): TransactionSettings {
        return TransactionSettings{};
    }

    fn beginSql(allocator: std.mem.Allocator, dialect: Dialect): string! {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        if (dialect.kind == .Mssql) {
            try out.appendSlice(allocator, "begin transaction");
            return try out.toOwnedSlice(allocator);
        }
        try out.appendSlice(allocator, "begin");
        if (lvl := _.isolation_level) {
            try out.appendSlice(allocator, " isolation level ");
            try out.appendSlice(allocator, isolationLevelSql(lvl));
        }
        if (am := _.access_mode) {
            try out.appendSlice(allocator, " ");
            try out.appendSlice(allocator, accessModeSql(am));
        }
        return try out.toOwnedSlice(allocator);
    }
}

// ============================================================================
// Logging Events
// ============================================================================

pub enum LogLevel {
    Query,
    Error,
}

pub struct LogEvent {
    level: LogLevel = .Query,
    query: CompiledQuery,
    query_duration_ms: f64 = 0.0,
    error_message: string? = null,
}

pub type LogFn = *const fn(LogEvent) void;

// ============================================================================
// DatabaseConnection & MemoryDriver (In-Memory Query Recording & Stubbed Results)
// ============================================================================

pub struct RecordedQuery {
    sql: string,
    parameters: []const SqlValue = [],
    query_id: string = "",
}

pub struct MemoryConnection {
    allocator: std.mem.Allocator,
    history: std.ArrayListUnmanaged(RecordedQuery) = .empty,
    canned_results: std.ArrayListUnmanaged(QueryResult) = .empty,
    canned_cursor: usize = 0,
    in_transaction: bool = false,
    destroyed: bool = false,

    static fn init(allocator: std.mem.Allocator): MemoryConnection {
        return MemoryConnection{ allocator: allocator };
    }

    fn deinit(*_) {
        _.history.deinit(_.allocator);
        _.canned_results.deinit(_.allocator);
    }

    fn pushCannedResult(*_, res: QueryResult)! {
        try _.canned_results.append(_.allocator, res);
    }

    fn executeQuery(*_, compiled: CompiledQuery): QueryResult! {
        if (_.destroyed) return err.ConnectionDestroyed;
        try _.history.append(_.allocator, RecordedQuery{
            sql: try _.allocator.dupe(u8, compiled.sql),
            parameters: compiled.parameters,
            query_id: compiled.query_id.query_id,
        });
        if (_.canned_cursor < _.canned_results.items.len) {
            const res = _.canned_results.items[_.canned_cursor];
            _.canned_cursor += 1;
            return res;
        }
        return QueryResult.empty();
    }

    fn queryCount(): usize {
        return _.history.items.len;
    }

    fn lastQuery(): RecordedQuery? {
        if (_.history.items.len == 0) return null;
        return _.history.items[_.history.items.len - 1];
    }

    fn clearHistory(*_) {
        _.history.clearRetainingCapacity();
    }
}

pub struct MemoryDriver {
    allocator: std.mem.Allocator,
    conn: MemoryConnection,
    dialect: Dialect,
    initialized: bool = false,
    destroyed: bool = false,

    static fn init(allocator: std.mem.Allocator, dialect: Dialect): MemoryDriver {
        return MemoryDriver{
            allocator: allocator,
            conn: MemoryConnection.init(allocator),
            dialect: dialect,
        };
    }

    fn deinit(*_) {
        _.conn.deinit();
    }

    fn initDriver(*_)! {
        _.initialized = true;
    }

    fn beginTransaction(*_, settings: TransactionSettings)! {
        const sql_text = try settings.beginSql(_.allocator, _.dialect);
        * = try _.conn.executeQuery(CompiledQuery.raw(sql_text, []));
        _.conn.in_transaction = true;
    }

    fn commitTransaction(*_)! {
        * = try _.conn.executeQuery(CompiledQuery.raw("commit", []));
        _.conn.in_transaction = false;
    }

    fn rollbackTransaction(*_)! {
        * = try _.conn.executeQuery(CompiledQuery.raw("rollback", []));
        _.conn.in_transaction = false;
    }

    fn destroy(*_)! {
        _.destroyed = true;
        _.conn.destroyed = true;
    }
}

// ============================================================================
// QueryExecutor (DefaultQueryExecutor & NoopQueryExecutor)
// ============================================================================

pub struct DefaultQueryExecutor {
    allocator: std.mem.Allocator,
    dialect: Dialect,
    plugins: PluginPipeline = PluginPipeline.empty(),
    log_fn: LogFn? = null,

    static fn create(allocator: std.mem.Allocator, dialect: Dialect): DefaultQueryExecutor {
        return DefaultQueryExecutor{
            allocator: allocator,
            dialect: dialect,
            plugins: PluginPipeline.empty(),
            log_fn: null,
        };
    }

    fn withPlugin(plugin: KyselyPlugin): DefaultQueryExecutor! {
        let next = @as(@This(), _);
        next.plugins = try _.plugins.withPlugin(_.allocator, plugin);
        return next;
    }

    fn withoutPlugins(): DefaultQueryExecutor {
        let next = @as(@This(), _);
        next.plugins = PluginPipeline.empty();
        return next;
    }

    fn transformQuery(node: OperationNode, query_id: QueryId): OperationNode! {
        return try _.plugins.transformQuery(_.allocator, node, query_id);
    }

    fn compileQuery(node: OperationNode, query_id: QueryId): CompiledQuery! {
        const transformed = try _.transformQuery(node, query_id);
        let compiled = try _.dialect.compile(_.allocator, transformed);
        compiled.query_id = query_id;
        return compiled;
    }

    fn transformResult(result: QueryResult, query_id: QueryId): QueryResult! {
        return try _.plugins.transformResult(_.allocator, result, query_id);
    }

    fn executeQuery(conn: *MemoryConnection, node: OperationNode): QueryResult! {
        const qid = try QueryId.create(_.allocator);
        const compiled = try _.compileQuery(node, qid);
        const raw_res = try conn.executeQuery(compiled);
        if (lf := _.log_fn) {
            lf(LogEvent{
                level: .Query,
                query: compiled,
                query_duration_ms: 0.0,
                error_message: null,
            });
        }
        return try _.transformResult(raw_res, qid);
    }
}

pub struct NoopQueryExecutor {
    allocator: std.mem.Allocator,
    dialect: Dialect,

    static fn create(allocator: std.mem.Allocator, dialect: Dialect): NoopQueryExecutor {
        return NoopQueryExecutor{
            allocator: allocator,
            dialect: dialect,
        };
    }

    fn compileQuery(node: OperationNode): CompiledQuery! {
        return try _.dialect.compile(_.allocator, node);
    }

    fn executeQuery(node: OperationNode): QueryResult! {
        * = node;
        return QueryResult.empty();
    }
}

// ============================================================================
// QueryCreator — Shared Builder Entrypoint for Kysely & Transaction
// ============================================================================

pub struct QueryCreator {
    allocator: std.mem.Allocator,
    dialect: Dialect,
    executor: DefaultQueryExecutor,

    static fn create(allocator: std.mem.Allocator, dialect: Dialect, executor: DefaultQueryExecutor): QueryCreator {
        return QueryCreator{
            allocator: allocator,
            dialect: dialect,
            executor: executor,
        };
    }

    fn selectFrom(table: string): SelectQueryBuilder! {
        return try SelectQueryBuilder.createFrom(_.allocator, _.dialect, table);
    }

    fn selectFromTables(tables: []const string): SelectQueryBuilder! {
        return try SelectQueryBuilder.createFromTables(_.allocator, _.dialect, tables);
    }

    fn selectNoFrom(): SelectQueryBuilder {
        return SelectQueryBuilder.create(_.allocator, _.dialect);
    }

    fn insertInto(table: string): InsertQueryBuilder {
        return InsertQueryBuilder.create(_.allocator, _.dialect, table);
    }

    fn replaceInto(table: string): InsertQueryBuilder {
        return InsertQueryBuilder.createReplace(_.allocator, _.dialect, table);
    }

    fn updateTable(table: string): UpdateQueryBuilder! {
        return try UpdateQueryBuilder.create(_.allocator, _.dialect, table);
    }

    fn deleteFrom(table: string): DeleteQueryBuilder! {
        return try DeleteQueryBuilder.create(_.allocator, _.dialect, table);
    }

    fn mergeInto(table: string): MergeQueryBuilder! {
        return try MergeQueryBuilder.create(_.allocator, _.dialect, table);
    }

    fn withSchema(schema_name: string): WithSchema {
        return WithSchema.create(_.allocator, _.dialect, schema_name);
    }

    fn compileNode(node: OperationNode): CompiledQuery! {
        const qid = try QueryId.create(_.allocator);
        return try _.executor.compileQuery(node, qid);
    }
}

// ============================================================================
// Transaction & TransactionBuilder
// ============================================================================

pub struct Transaction {
    allocator: std.mem.Allocator,
    dialect: Dialect,
    executor: DefaultQueryExecutor,
    driver: *MemoryDriver,
    active: bool = true,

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

    fn schema(): SchemaModule {
        return SchemaModule.create(_.allocator, _.dialect);
    }

    fn executeNode(*_, node: OperationNode): QueryResult! {
        if (!_.active) return err.NotInTransaction;
        return try _.executor.executeQuery(&_.driver.conn, node);
    }

    fn commit(*_)! {
        if (!_.active) return err.NotInTransaction;
        try _.driver.commitTransaction();
        _.active = false;
    }

    fn rollback(*_)! {
        if (!_.active) return err.NotInTransaction;
        try _.driver.rollbackTransaction();
        _.active = false;
    }

    fn isTransaction(): bool {
        return true;
    }
}

pub struct TransactionBuilder {
    allocator: std.mem.Allocator,
    dialect: Dialect,
    executor: DefaultQueryExecutor,
    driver: *MemoryDriver,
    settings: TransactionSettings = TransactionSettings.defaultSettings(),

    fn setIsolationLevel(level: IsolationLevel): TransactionBuilder {
        let next = @as(@This(), _);
        next.settings.isolation_level = level;
        return next;
    }

    fn setAccessMode(mode: AccessMode): TransactionBuilder {
        let next = @as(@This(), _);
        next.settings.access_mode = mode;
        return next;
    }

    fn begin(): Transaction! {
        try _.driver.beginTransaction(_.settings);
        return Transaction{
            allocator: _.allocator,
            dialect: _.dialect,
            executor: _.executor,
            driver: _.driver,
            active: true,
        };
    }
}

// ============================================================================
// Kysely Root Client
// ============================================================================

pub struct KyselyConfig {
    dialect: Dialect = Dialect.postgres(),
    plugins: []const KyselyPlugin = [],
    log_fn: LogFn? = null,
}

pub struct Kysely {
    allocator: std.mem.Allocator,
    dialect: Dialect,
    executor: DefaultQueryExecutor,
    driver: MemoryDriver,
    is_transaction: bool = false,

    static fn init(allocator: std.mem.Allocator, config: KyselyConfig): Kysely! {
        let exec = DefaultQueryExecutor.create(allocator, config.dialect);
        exec.log_fn = config.log_fn;
        let i: usize = 0;
        while (i < config.plugins.len) : (i += 1) {
            exec = try exec.withPlugin(config.plugins[i]);
        }
        return Kysely{
            allocator: allocator,
            dialect: config.dialect,
            executor: exec,
            driver: MemoryDriver.init(allocator, config.dialect),
            is_transaction: false,
        };
    }

    static fn postgres(allocator: std.mem.Allocator): Kysely! {
        return try Kysely.init(allocator, KyselyConfig{ dialect: Dialect.postgres() });
    }

    static fn mysql(allocator: std.mem.Allocator): Kysely! {
        return try Kysely.init(allocator, KyselyConfig{ dialect: Dialect.mysql() });
    }

    static fn sqlite(allocator: std.mem.Allocator): Kysely! {
        return try Kysely.init(allocator, KyselyConfig{ dialect: Dialect.sqlite() });
    }

    static fn mssql(allocator: std.mem.Allocator): Kysely! {
        return try Kysely.init(allocator, KyselyConfig{ dialect: Dialect.mssql() });
    }

    fn deinit(*_) {
        _.driver.deinit();
    }

    // ------------------------------------------------------------------------
    // Query Builders
    // ------------------------------------------------------------------------

    fn selectFrom(table: string): SelectQueryBuilder! {
        return try SelectQueryBuilder.createFrom(_.allocator, _.dialect, table);
    }

    fn selectFromTables(tables: []const string): SelectQueryBuilder! {
        return try SelectQueryBuilder.createFromTables(_.allocator, _.dialect, tables);
    }

    fn selectNoFrom(): SelectQueryBuilder {
        return SelectQueryBuilder.create(_.allocator, _.dialect);
    }

    fn insertInto(table: string): InsertQueryBuilder {
        return InsertQueryBuilder.create(_.allocator, _.dialect, table);
    }

    fn replaceInto(table: string): InsertQueryBuilder {
        return InsertQueryBuilder.createReplace(_.allocator, _.dialect, table);
    }

    fn updateTable(table: string): UpdateQueryBuilder! {
        return try UpdateQueryBuilder.create(_.allocator, _.dialect, table);
    }

    fn deleteFrom(table: string): DeleteQueryBuilder! {
        return try DeleteQueryBuilder.create(_.allocator, _.dialect, table);
    }

    fn mergeInto(table: string): MergeQueryBuilder! {
        return try MergeQueryBuilder.create(_.allocator, _.dialect, table);
    }

    fn withSchema(schema_name: string): WithSchema {
        return WithSchema.create(_.allocator, _.dialect, schema_name);
    }

    // ------------------------------------------------------------------------
    // Modules: schema, dynamic, fn, eb, migrator
    // ------------------------------------------------------------------------

    fn schema(): SchemaModule {
        return SchemaModule.create(_.allocator, _.dialect);
    }

    fn dynamic(): DynamicModule {
        return DynamicModule.create(_.allocator);
    }

    fn fnMod(): FunctionModule {
        return FunctionModule.create(_.allocator);
    }

    fn eb(): ExpressionBuilder {
        return ExpressionBuilder.create(_.allocator);
    }

    fn createMigrator(): Migrator {
        return Migrator.init(_.allocator, MigratorProps{ dialect: _.dialect });
    }

    // ------------------------------------------------------------------------
    // Plugin Composition
    // ------------------------------------------------------------------------

    fn withPlugin(plugin: KyselyPlugin): Kysely! {
        let next = @as(@This(), _);
        next.executor = try _.executor.withPlugin(plugin);
        return next;
    }

    fn withoutPlugins(): Kysely {
        let next = @as(@This(), _);
        next.executor = _.executor.withoutPlugins();
        return next;
    }

    // ------------------------------------------------------------------------
    // Compilation & Execution (Applies All Registered Plugins)
    // ------------------------------------------------------------------------

    fn compileNode(node: OperationNode): CompiledQuery! {
        const qid = try QueryId.create(_.allocator);
        return try _.executor.compileQuery(node, qid);
    }

    fn compileSelect(qb: SelectQueryBuilder): CompiledQuery! {
        return try _.compileNode(qb.toOperationNode());
    }

    fn compileInsert(qb: InsertQueryBuilder): CompiledQuery! {
        return try _.compileNode(qb.toOperationNode());
    }

    fn compileUpdate(qb: UpdateQueryBuilder): CompiledQuery! {
        return try _.compileNode(qb.toOperationNode());
    }

    fn compileDelete(qb: DeleteQueryBuilder): CompiledQuery! {
        return try _.compileNode(qb.toOperationNode());
    }

    fn executeNode(*_, node: OperationNode): QueryResult! {
        return try _.executor.executeQuery(&_.driver.conn, node);
    }

    fn executeSelect(*_, qb: SelectQueryBuilder): QueryResult! {
        return try _.executeNode(qb.toOperationNode());
    }

    fn executeSelectTakeFirst(*_, qb: SelectQueryBuilder): SqlRow?! {
        const res = try _.executeSelect(qb);
        return res.first();
    }

    fn executeSelectTakeFirstOrThrow(*_, qb: SelectQueryBuilder): SqlRow! {
        const res = try _.executeSelect(qb);
        if (row := res.first()) return row;
        return err.NoResult;
    }

    fn executeInsert(*_, qb: InsertQueryBuilder): QueryResult! {
        return try _.executeNode(qb.toOperationNode());
    }

    fn executeUpdate(*_, qb: UpdateQueryBuilder): QueryResult! {
        return try _.executeNode(qb.toOperationNode());
    }

    fn executeDelete(*_, qb: DeleteQueryBuilder): QueryResult! {
        return try _.executeNode(qb.toOperationNode());
    }

    fn transformResult(result: QueryResult): QueryResult! {
        const qid = try QueryId.create(_.allocator);
        return try _.executor.transformResult(result, qid);
    }

    // ------------------------------------------------------------------------
    // Transactions & Lifecycle
    // ------------------------------------------------------------------------

    fn transaction(*_): TransactionBuilder {
        return TransactionBuilder{
            allocator: _.allocator,
            dialect: _.dialect,
            executor: _.executor,
            driver: &_.driver,
            settings: TransactionSettings.defaultSettings(),
        };
    }

    fn isTransaction(): bool {
        return _.is_transaction;
    }

    fn destroy(*_)! {
        try _.driver.destroy();
    }
}
