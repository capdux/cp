// Dialect abstractions and built-in SQL dialect implementations for kysely.
// Includes PostgreSQL, MySQL, SQLite, MSSQL, and PGlite query compilers, adapters,
// database introspectors, metadata models, and DummyDriver.

import { strEq } from "cap:ascii";
import {
    SqlValue,
    SqlRow,
    QueryResult,
} from "./operation_nodes_core.cp";
import {
    OperationNode,
} from "./node_visitor.cp";
import {
    CompiledQuery,
    QueryCompilerConfig,
    DefaultQueryCompiler,
} from "./query_compiler.cp";
const std = @import("std");

import { OwnedBytes } from "cap:col";

// ============================================================================
// Database Introspection Metadata Types
// ============================================================================

pub struct SchemaMetadata {
    name: string,

    static fn create(name: string): SchemaMetadata {
        return SchemaMetadata{ name: name };
    }
}

pub struct ColumnMetadata {
    name: string,
    data_type: string,
    is_nullable: bool = true,
    is_auto_incrementing: bool = false,
    has_default_value: bool = false,
    comment: string? = null,

    static fn create(name: string, data_type: string): ColumnMetadata {
        return ColumnMetadata{
            name: name,
            data_type: data_type,
        };
    }
}

pub struct TableMetadata {
    name: string,
    schema: string? = null,
    is_view: bool = false,
    columns: []const ColumnMetadata = [],

    static fn create(name: string, schema: string?, columns: []const ColumnMetadata): TableMetadata {
        return TableMetadata{
            name: name,
            schema: schema,
            is_view: false,
            columns: columns,
        };
    }

    fn findColumn(col_name: string): ColumnMetadata? {
        let i: usize = 0;
        while (i < _.columns.len) : (i += 1) {
            if (strEq(_.columns[i].name, col_name)) return _.columns[i];
        }
        return null;
    }
}

pub struct DatabaseMetadata {
    tables: []const TableMetadata = [],
}

pub struct DatabaseMetadataOptions {
    with_internal_kysely_tables: bool = false,
}

// ============================================================================
// DialectKind & DialectAdapterBase
// ============================================================================

pub enum DialectKind {
    Postgres,
    Mysql,
    Sqlite,
    Mssql,
    Pglite,
}

pub fn dialectKindName(kind: DialectKind): string {
    switch (kind) {
        .Postgres => return "postgres",
        .Mysql => return "mysql",
        .Sqlite => return "sqlite",
        .Mssql => return "mssql",
        .Pglite => return "pglite",
    }
}

pub struct DialectAdapterBase {
    supports_transactional_ddl: bool = false,
    supports_returning: bool = false,
    migration_lock_id: i64 = 3853314791062309107,
    migration_lock_name: string = "kysely_migration_lock",

    fn supportsTransactionalDdl(): bool {
        return _.supports_transactional_ddl;
    }

    fn supportsReturning(): bool {
        return _.supports_returning;
    }

    fn acquireMigrationLockSql(allocator: std.mem.Allocator): string! {
        * = allocator;
        return "";
    }

    fn releaseMigrationLockSql(allocator: std.mem.Allocator): string! {
        * = allocator;
        return "";
    }
}

// ============================================================================
// PostgreSQL Dialect
// ============================================================================

pub struct PostgresQueryCompiler {
    inner: DefaultQueryCompiler,

    static fn init(allocator: std.mem.Allocator): PostgresQueryCompiler {
        return PostgresQueryCompiler{
            inner: DefaultQueryCompiler.initWithConfig(allocator, QueryCompilerConfig.postgres()),
        };
    }

    fn deinit(*_) {
        _.inner.deinit();
    }

    fn compileQuery(*_, node: OperationNode): CompiledQuery! {
        return try _.inner.compileQuery(node);
    }

    fn getCurrentParameterPlaceholder(index: usize, allocator: std.mem.Allocator): string! {
        return try std.fmt.allocPrint(allocator, "${d}", .{index});
    }

    fn getLeftIdentifierWrapper(): string {
        return "\"";
    }

    fn getRightIdentifierWrapper(): string {
        return "\"";
    }

    fn sanitizeIdentifier(allocator: std.mem.Allocator, id: string): string! {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        let i: usize = 0;
        while (i < id.len) : (i += 1) {
            if (id[i] == '"') {
                try out.appendSlice(allocator, "\"\"");
            } else {
                try out.append(allocator, id[i]);
            }
        }
        return try out.toOwnedSlice(allocator);
    }
}

pub struct PostgresAdapter {
    base: DialectAdapterBase = DialectAdapterBase{
        supports_transactional_ddl: true,
        supports_returning: true,
    },

    static fn create(): PostgresAdapter {
        return PostgresAdapter{};
    }

    fn supportsTransactionalDdl(): bool {
        return true;
    }

    fn supportsReturning(): bool {
        return true;
    }

    fn acquireMigrationLockSql(allocator: std.mem.Allocator): string! {
        return try std.fmt.allocPrint(allocator, "select pg_advisory_xact_lock({d})", .{_.base.migration_lock_id});
    }

    fn releaseMigrationLockSql(allocator: std.mem.Allocator): string! {
        return try unsafe { allocator.dupe(u8, "") };
    }
}

pub struct PostgresIntrospector {
    default_schema: string = "public",

    static fn create(): PostgresIntrospector {
        return PostgresIntrospector{};
    }

    fn getSchemasSql(): string {
        return "select nspname as \"name\" from pg_catalog.pg_namespace where nspname !~ '^pg_' and nspname <> 'information_schema'";
    }

    fn getTablesSql(): string {
        return "select c.relname as \"name\", n.nspname as \"schema\", c.relkind = 'v' as \"is_view\" from pg_catalog.pg_class c join pg_catalog.pg_namespace n on n.oid = c.relnamespace where c.relkind in ('r', 'v', 'p') and n.nspname not in ('pg_catalog', 'information_schema')";
    }

    fn getColumnsSql(): string {
        return "select a.attname as \"column\", t.typname as \"type\", not a.attnotnull as \"nullable\", a.atthasdef as \"has_default\" from pg_catalog.pg_attribute a join pg_catalog.pg_type t on a.atttypid = t.oid where a.attnum > 0 and not a.attisdropped";
    }
}

pub struct PostgresDialect {
    adapter: PostgresAdapter = PostgresAdapter.create(),
    introspector: PostgresIntrospector = PostgresIntrospector.create(),

    static fn create(): PostgresDialect {
        return PostgresDialect{};
    }

    fn createQueryCompiler(allocator: std.mem.Allocator): PostgresQueryCompiler {
        return PostgresQueryCompiler.init(allocator);
    }

    fn createAdapter(): PostgresAdapter {
        return _.adapter;
    }

    fn createIntrospector(): PostgresIntrospector {
        return _.introspector;
    }

    fn compilerConfig(): QueryCompilerConfig {
        return QueryCompilerConfig.postgres();
    }
}

// ============================================================================
// MySQL Dialect
// ============================================================================

pub struct MysqlQueryCompiler {
    inner: DefaultQueryCompiler,

    static fn init(allocator: std.mem.Allocator): MysqlQueryCompiler {
        return MysqlQueryCompiler{
            inner: DefaultQueryCompiler.initWithConfig(allocator, QueryCompilerConfig.mysql()),
        };
    }

    fn deinit(*_) {
        _.inner.deinit();
    }

    fn compileQuery(*_, node: OperationNode): CompiledQuery! {
        return try _.inner.compileQuery(node);
    }

    fn getCurrentParameterPlaceholder(): string {
        return "?";
    }

    fn getLeftIdentifierWrapper(): string {
        return "`";
    }

    fn getRightIdentifierWrapper(): string {
        return "`";
    }

    fn sanitizeIdentifier(allocator: std.mem.Allocator, id: string): string! {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        let i: usize = 0;
        while (i < id.len) : (i += 1) {
            if (id[i] == '`') {
                try out.appendSlice(allocator, "``");
            } else {
                try out.append(allocator, id[i]);
            }
        }
        return try out.toOwnedSlice(allocator);
    }
}

pub struct MysqlAdapter {
    base: DialectAdapterBase = DialectAdapterBase{
        supports_transactional_ddl: false,
        supports_returning: false,
    },

    static fn create(): MysqlAdapter {
        return MysqlAdapter{};
    }

    fn supportsTransactionalDdl(): bool {
        return false;
    }

    fn supportsReturning(): bool {
        return false;
    }

    fn acquireMigrationLockSql(allocator: std.mem.Allocator): string! {
        return try std.fmt.allocPrint(allocator, "select get_lock('{s}', 60) as `lock_acquired`", .{_.base.migration_lock_name});
    }

    fn releaseMigrationLockSql(allocator: std.mem.Allocator): string! {
        return try std.fmt.allocPrint(allocator, "select release_lock('{s}')", .{_.base.migration_lock_name});
    }
}

pub struct MysqlIntrospector {
    static fn create(): MysqlIntrospector {
        return MysqlIntrospector{};
    }

    fn getSchemasSql(): string {
        return "select `SCHEMA_NAME` as `name` from `information_schema`.`SCHEMATA`";
    }

    fn getTablesSql(): string {
        return "select `TABLE_NAME` as `name`, `TABLE_SCHEMA` as `schema`, `TABLE_TYPE` = 'VIEW' as `is_view` from `information_schema`.`TABLES` where `TABLE_SCHEMA` = database()";
    }

    fn getColumnsSql(): string {
        return "select `COLUMN_NAME` as `column`, `DATA_TYPE` as `type`, `IS_NULLABLE` = 'YES' as `nullable`, `EXTRA` like '%auto_increment%' as `auto_increment` from `information_schema`.`COLUMNS` where `TABLE_SCHEMA` = database()";
    }
}

pub struct MysqlDialect {
    adapter: MysqlAdapter = MysqlAdapter.create(),
    introspector: MysqlIntrospector = MysqlIntrospector.create(),

    static fn create(): MysqlDialect {
        return MysqlDialect{};
    }

    fn createQueryCompiler(allocator: std.mem.Allocator): MysqlQueryCompiler {
        return MysqlQueryCompiler.init(allocator);
    }

    fn createAdapter(): MysqlAdapter {
        return _.adapter;
    }

    fn createIntrospector(): MysqlIntrospector {
        return _.introspector;
    }

    fn compilerConfig(): QueryCompilerConfig {
        return QueryCompilerConfig.mysql();
    }
}

// ============================================================================
// SQLite Dialect
// ============================================================================

pub struct SqliteQueryCompiler {
    inner: DefaultQueryCompiler,

    static fn init(allocator: std.mem.Allocator): SqliteQueryCompiler {
        return SqliteQueryCompiler{
            inner: DefaultQueryCompiler.initWithConfig(allocator, QueryCompilerConfig.sqlite()),
        };
    }

    fn deinit(*_) {
        _.inner.deinit();
    }

    fn compileQuery(*_, node: OperationNode): CompiledQuery! {
        return try _.inner.compileQuery(node);
    }

    fn getCurrentParameterPlaceholder(): string {
        return "?";
    }

    fn getLeftIdentifierWrapper(): string {
        return "\"";
    }

    fn getRightIdentifierWrapper(): string {
        return "\"";
    }

    fn sanitizeIdentifier(allocator: std.mem.Allocator, id: string): string! {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        let i: usize = 0;
        while (i < id.len) : (i += 1) {
            if (id[i] == '"') {
                try out.appendSlice(allocator, "\"\"");
            } else {
                try out.append(allocator, id[i]);
            }
        }
        return try out.toOwnedSlice(allocator);
    }
}

pub struct SqliteAdapter {
    base: DialectAdapterBase = DialectAdapterBase{
        supports_transactional_ddl: true,
        supports_returning: true,
    },

    static fn create(): SqliteAdapter {
        return SqliteAdapter{};
    }

    fn supportsTransactionalDdl(): bool {
        return true;
    }

    fn supportsReturning(): bool {
        return true;
    }

    fn acquireMigrationLockSql(allocator: std.mem.Allocator): string! {
        return try unsafe { allocator.dupe(u8, "") };
    }

    fn releaseMigrationLockSql(allocator: std.mem.Allocator): string! {
        return try unsafe { allocator.dupe(u8, "") };
    }
}

pub struct SqliteIntrospector {
    static fn create(): SqliteIntrospector {
        return SqliteIntrospector{};
    }

    fn getSchemasSql(): string {
        return "";
    }

    fn getTablesSql(): string {
        return "select \"name\", \"type\" = 'view' as \"is_view\" from \"sqlite_master\" where \"type\" in ('table', 'view') and \"name\" not like 'sqlite_%' order by \"name\"";
    }

    fn getColumnsSql(allocator: std.mem.Allocator, table_name: string): string! {
        return try std.fmt.allocPrint(allocator, "pragma table_info(\"{s}\")", .{table_name});
    }
}

pub struct SqliteDialect {
    adapter: SqliteAdapter = SqliteAdapter.create(),
    introspector: SqliteIntrospector = SqliteIntrospector.create(),

    static fn create(): SqliteDialect {
        return SqliteDialect{};
    }

    fn createQueryCompiler(allocator: std.mem.Allocator): SqliteQueryCompiler {
        return SqliteQueryCompiler.init(allocator);
    }

    fn createAdapter(): SqliteAdapter {
        return _.adapter;
    }

    fn createIntrospector(): SqliteIntrospector {
        return _.introspector;
    }

    fn compilerConfig(): QueryCompilerConfig {
        return QueryCompilerConfig.sqlite();
    }
}

// ============================================================================
// MSSQL (SQL Server) Dialect
// ============================================================================

pub struct MssqlQueryCompiler {
    inner: DefaultQueryCompiler,

    static fn init(allocator: std.mem.Allocator): MssqlQueryCompiler {
        return MssqlQueryCompiler{
            inner: DefaultQueryCompiler.initWithConfig(allocator, QueryCompilerConfig.mssql()),
        };
    }

    fn deinit(*_) {
        _.inner.deinit();
    }

    fn compileQuery(*_, node: OperationNode): CompiledQuery! {
        return try _.inner.compileQuery(node);
    }

    fn getCurrentParameterPlaceholder(index: usize, allocator: std.mem.Allocator): string! {
        return try std.fmt.allocPrint(allocator, "@{d}", .{index});
    }

    fn getLeftIdentifierWrapper(): string {
        return "[";
    }

    fn getRightIdentifierWrapper(): string {
        return "]";
    }

    fn sanitizeIdentifier(allocator: std.mem.Allocator, id: string): string! {
        let out = OwnedBytes.init(allocator);
        let i: usize = 0;
        while (i < id.len) : (i += 1) {
            if (id[i] == ']') {
                try out.appendSlice("]]");
            } else {
                try out.appendByte(id[i]);
            }
        }
        return try out.toOwnedSlice();
    }
}

pub struct MssqlAdapter {
    base: DialectAdapterBase = DialectAdapterBase{
        supports_transactional_ddl: true,
        supports_returning: false,
    },

    static fn create(): MssqlAdapter {
        return MssqlAdapter{};
    }

    fn supportsTransactionalDdl(): bool {
        return true;
    }

    fn supportsReturning(): bool {
        return false;
    }

    fn acquireMigrationLockSql(allocator: std.mem.Allocator): string! {
        return try std.fmt.allocPrint(
            allocator,
            "exec sp_getapplock @Resource = '{s}', @LockMode = 'Exclusive', @LockOwner = 'Transaction'",
            .{_.base.migration_lock_name},
        );
    }

    fn releaseMigrationLockSql(allocator: std.mem.Allocator): string! {
        return try std.fmt.allocPrint(
            allocator,
            "exec sp_releaseapplock @Resource = '{s}', @LockOwner = 'Transaction'",
            .{_.base.migration_lock_name},
        );
    }
}

pub struct MssqlIntrospector {
    default_schema: string = "dbo",

    static fn create(): MssqlIntrospector {
        return MssqlIntrospector{};
    }

    fn getSchemasSql(): string {
        return "select [name] from [sys].[schemas]";
    }

    fn getTablesSql(): string {
        return "select [t].[name], [s].[name] as [schema], 0 as [is_view] from [sys].[tables] as [t] inner join [sys].[schemas] as [s] on [s].[schema_id] = [t].[schema_id]";
    }

    fn getColumnsSql(): string {
        return "select [c].[name] as [column], [tp].[name] as [type], [c].[is_nullable] as [nullable], [c].[is_identity] as [auto_increment] from [sys].[columns] as [c] inner join [sys].[types] as [tp] on [tp].[user_type_id] = [c].[user_type_id]";
    }
}

pub struct MssqlDialect {
    adapter: MssqlAdapter = MssqlAdapter.create(),
    introspector: MssqlIntrospector = MssqlIntrospector.create(),

    static fn create(): MssqlDialect {
        return MssqlDialect{};
    }

    fn createQueryCompiler(allocator: std.mem.Allocator): MssqlQueryCompiler {
        return MssqlQueryCompiler.init(allocator);
    }

    fn createAdapter(): MssqlAdapter {
        return _.adapter;
    }

    fn createIntrospector(): MssqlIntrospector {
        return _.introspector;
    }

    fn compilerConfig(): QueryCompilerConfig {
        return QueryCompilerConfig.mssql();
    }
}

// ============================================================================
// PGlite Dialect (Postgres-compatible embedded dialect)
// ============================================================================

pub struct PgliteDialect {
    inner: PostgresDialect = PostgresDialect.create(),

    static fn create(): PgliteDialect {
        return PgliteDialect{};
    }

    fn compilerConfig(): QueryCompilerConfig {
        return QueryCompilerConfig.postgres();
    }
}

// ============================================================================
// Unified Dialect Facade
// ============================================================================

pub struct Dialect {
    kind: DialectKind = .Postgres,
    config: QueryCompilerConfig = QueryCompilerConfig.postgres(),
    supports_transactional_ddl: bool = true,
    supports_returning: bool = true,

    static fn postgres(): Dialect {
        return Dialect{
            kind: .Postgres,
            config: QueryCompilerConfig.postgres(),
            supports_transactional_ddl: true,
            supports_returning: true,
        };
    }

    static fn mysql(): Dialect {
        return Dialect{
            kind: .Mysql,
            config: QueryCompilerConfig.mysql(),
            supports_transactional_ddl: false,
            supports_returning: false,
        };
    }

    static fn sqlite(): Dialect {
        return Dialect{
            kind: .Sqlite,
            config: QueryCompilerConfig.sqlite(),
            supports_transactional_ddl: true,
            supports_returning: true,
        };
    }

    static fn mssql(): Dialect {
        return Dialect{
            kind: .Mssql,
            config: QueryCompilerConfig.mssql(),
            supports_transactional_ddl: true,
            supports_returning: false,
        };
    }

    static fn pglite(): Dialect {
        return Dialect{
            kind: .Pglite,
            config: QueryCompilerConfig.postgres(),
            supports_transactional_ddl: true,
            supports_returning: true,
        };
    }

    fn createCompiler(allocator: std.mem.Allocator): DefaultQueryCompiler {
        return DefaultQueryCompiler.initWithConfig(allocator, _.config);
    }

    fn compile(allocator: std.mem.Allocator, node: OperationNode): CompiledQuery! {
        let compiler = _.createCompiler(allocator);
        defer compiler.deinit();
        return try compiler.compileQuery(node);
    }

    fn acquireMigrationLockSql(allocator: std.mem.Allocator): string! {
        switch (_.kind) {
            .Postgres, .Pglite => return try PostgresAdapter.create().acquireMigrationLockSql(allocator),
            .Mysql => return try MysqlAdapter.create().acquireMigrationLockSql(allocator),
            .Sqlite => return try SqliteAdapter.create().acquireMigrationLockSql(allocator),
            .Mssql => return try MssqlAdapter.create().acquireMigrationLockSql(allocator),
        }
    }

    fn releaseMigrationLockSql(allocator: std.mem.Allocator): string! {
        switch (_.kind) {
            .Postgres, .Pglite => return try PostgresAdapter.create().releaseMigrationLockSql(allocator),
            .Mysql => return try MysqlAdapter.create().releaseMigrationLockSql(allocator),
            .Sqlite => return try SqliteAdapter.create().releaseMigrationLockSql(allocator),
            .Mssql => return try MssqlAdapter.create().releaseMigrationLockSql(allocator),
        }
    }
}

// ============================================================================
// DummyDriver — Compile-Only / Mock No-Op Driver
// ============================================================================

pub struct DummyConnection {
    executed_count: usize = 0,

    static fn create(): DummyConnection {
        return DummyConnection{};
    }

    fn executeQuery(*_, compiled: CompiledQuery): QueryResult! {
        * = compiled;
        _.executed_count += 1;
        return QueryResult.empty();
    }
}

pub struct DummyDriver {
    initialized: bool = false,
    destroyed: bool = false,
    in_transaction: bool = false,
    last_sql: string = "",

    static fn create(): DummyDriver {
        return DummyDriver{};
    }

    fn init(*_)! {
        _.initialized = true;
    }

    fn acquireConnection(*_): DummyConnection! {
        return DummyConnection.create();
    }

    fn beginTransaction(*_)! {
        _.in_transaction = true;
    }

    fn commitTransaction(*_)! {
        _.in_transaction = false;
    }

    fn rollbackTransaction(*_)! {
        _.in_transaction = false;
    }

    fn releaseConnection(*_, conn: DummyConnection)! {
        * = conn;
    }

    fn destroy(*_)! {
        _.destroyed = true;
    }
}
