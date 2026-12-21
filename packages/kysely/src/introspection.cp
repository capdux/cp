// Database Introspection Engine, Schema Diffing, and Metadata-to-DDL Synthesis for kysely.
// Parses raw driver introspection rows (PostgreSQL pg_catalog, MySQL information_schema,
// SQLite sqlite_master / pragma table_info, MSSQL sys.tables / sys.columns) into structured
// SchemaMetadata / TableMetadata / ColumnMetadata, compares DatabaseMetadata snapshots,
// and generates CREATE/ALTER/DROP DDL statements.

import { strEq, eqIgnoreCase, trim } from "cap:ascii";
import {
    SqlValue,
    SqlRow,
    QueryResult,
} from "./operation_nodes_core.cp";
import { CompiledQuery } from "./query_compiler.cp";
import {
    Dialect,
    DialectKind,
    SchemaMetadata,
    ColumnMetadata,
    TableMetadata,
    DatabaseMetadata,
    DatabaseMetadataOptions,
} from "./dialects.cp";
import {
    SchemaModule,
    ColumnDefinitionBuilder,
    CreateTableBuilder,
    AlterTableBuilder,
    DropTableBuilder,
} from "./schema_builder.cp";
import {
    DEFAULT_MIGRATION_TABLE,
    DEFAULT_MIGRATION_LOCK_TABLE,
} from "./migration.cp";
const std = @import("std");

// ============================================================================
// Internal Kysely Table Filter
// ============================================================================

pub fn isInternalKyselyTable(table_name: string): bool {
    return strEq(table_name, DEFAULT_MIGRATION_TABLE) || strEq(table_name, DEFAULT_MIGRATION_LOCK_TABLE);
}

// ============================================================================
// Introspection Row Parsers (PG / MySQL / SQLite / MSSQL)
// ============================================================================

/// Parses rows returned by a `getSchemas()` query (`{ name: string }`) into `[]const SchemaMetadata`.
pub fn parseSchemaRows(allocator: std.mem.Allocator, rows: []const SqlRow): ([]const SchemaMetadata)! {
    let out: std.ArrayListUnmanaged(SchemaMetadata) = .empty;
    let i: usize = 0;
    while (i < rows.len) : (i += 1) {
        if (name := rows[i].getString("name")) {
            try out.append(allocator, SchemaMetadata.create(try unsafe { allocator.dupe(u8, name) }));
        }
    }
    return try out.toOwnedSlice(allocator);
}

/// Parses a single column metadata row across PostgreSQL, MySQL, SQLite (`pragma table_info`), or MSSQL.
pub fn parseColumnRow(allocator: std.mem.Allocator, row: SqlRow, dialect_kind: DialectKind): ColumnMetadata! {
    let name: string = "";
    let data_type: string = "text";
    let is_nullable: bool = true;
    let is_auto_inc: bool = false;
    let has_default: bool = false;
    let comment_opt: string? = null;

    if (dialect_kind == .Sqlite) {
        // pragma table_info columns: cid, name, type, notnull, dflt_value, pk
        if (n := row.getString("name")) name = try unsafe { allocator.dupe(u8, n) };
        if (dt := row.getString("type")) data_type = try unsafe { allocator.dupe(u8, dt) };
        if (nn := row.getInt("notnull")) {
            is_nullable = nn == 0;
        } else if (nb := row.getBool("notnull")) {
            is_nullable = !nb;
        }
        if (dv := row.get("dflt_value")) {
            has_default = !dv.isNull();
        }
        if (pk := row.getInt("pk")) {
            if (pk == 1 && eqIgnoreCase(data_type, "integer")) {
                is_auto_inc = true;
            }
        }
    } else {
        // Unified column names produced by PostgresIntrospector / MysqlIntrospector / MssqlIntrospector
        if (n := row.getString("column")) {
            name = try unsafe { allocator.dupe(u8, n) };
        } else if (n2 := row.getString("name")) {
            name = try unsafe { allocator.dupe(u8, n2) };
        }
        if (dt := row.getString("type")) {
            data_type = try unsafe { allocator.dupe(u8, dt) };
        } else if (dt2 := row.getString("data_type")) {
            data_type = try unsafe { allocator.dupe(u8, dt2) };
        }
        if (nb := row.getBool("nullable")) {
            is_nullable = nb;
        } else if (ni := row.getInt("nullable")) {
            is_nullable = ni != 0;
        }
        if (ai := row.getBool("auto_increment")) {
            is_auto_inc = ai;
        } else if (aii := row.getInt("auto_increment")) {
            is_auto_inc = aii != 0;
        }
        if (hd := row.getBool("has_default")) {
            has_default = hd;
        } else if (hdi := row.getInt("has_default")) {
            has_default = hdi != 0;
        }
        if (cm := row.getString("comment")) {
            comment_opt = try unsafe { allocator.dupe(u8, cm) };
        }
    }

    return ColumnMetadata{
        name: name,
        data_type: data_type,
        is_nullable: is_nullable,
        is_auto_incrementing: is_auto_inc,
        has_default_value: has_default,
        comment: comment_opt,
    };
}

/// Parses raw table rows + per-table column rows into a `[]const TableMetadata` list.
pub fn parseTableRows(
    allocator: std.mem.Allocator,
    table_rows: []const SqlRow,
    column_rows: []const SqlRow,
    dialect_kind: DialectKind,
    opts: DatabaseMetadataOptions,
): ([]const TableMetadata)! {
    let tables: std.ArrayListUnmanaged(TableMetadata) = .empty;

    let i: usize = 0;
    while (i < table_rows.len) : (i += 1) {
        const trow = table_rows[i];
        const tname = trow.getString("name") ?? continue;
        if (!opts.with_internal_kysely_tables && isInternalKyselyTable(tname)) {
            continue;
        }

        let schema_opt: string? = null;
        if (sc := trow.getString("schema")) {
            schema_opt = try unsafe { allocator.dupe(u8, sc) };
        }

        let is_view = false;
        if (iv := trow.getBool("is_view")) {
            is_view = iv;
        } else if (ivi := trow.getInt("is_view")) {
            is_view = ivi != 0;
        }

        // Collect columns belonging to this table
        let cols: std.ArrayListUnmanaged(ColumnMetadata) = .empty;
        let c: usize = 0;
        while (c < column_rows.len) : (c += 1) {
            const crow = column_rows[c];
            if (ctbl := crow.getString("table")) {
                if (!strEq(ctbl, tname)) continue;
            }
            if (csc := crow.getString("schema")) {
                if (tsc := schema_opt) {
                    if (!strEq(csc, tsc)) continue;
                }
            }
            try cols.append(allocator, try parseColumnRow(allocator, crow, dialect_kind));
        }

        try tables.append(allocator, TableMetadata{
            name: try unsafe { allocator.dupe(u8, tname) },
            schema: schema_opt,
            is_view: is_view,
            columns: try cols.toOwnedSlice(allocator),
        });
    }

    return try tables.toOwnedSlice(allocator);
}

// ============================================================================
// DatabaseIntrospector — Unified Introspection Helper
// ============================================================================

pub struct DatabaseIntrospector {
    allocator: std.mem.Allocator,
    dialect: Dialect,

    static fn create(allocator: std.mem.Allocator, dialect: Dialect): DatabaseIntrospector {
        return DatabaseIntrospector{
            allocator: allocator,
            dialect: dialect,
        };
    }

    fn getSchemasQuery(): CompiledQuery {
        switch (_.dialect.kind) {
            .Postgres, .Pglite => return CompiledQuery.raw(
                "select nspname as \"name\" from pg_catalog.pg_namespace where nspname !~ '^pg_' and nspname <> 'information_schema'",
                [],
            ),
            .Mysql => return CompiledQuery.raw(
                "select `SCHEMA_NAME` as `name` from `information_schema`.`SCHEMATA`",
                [],
            ),
            .Sqlite => return CompiledQuery.raw("", []),
            .Mssql => return CompiledQuery.raw(
                "select [name] from [sys].[schemas]",
                [],
            ),
        }
    }

    fn getTablesQuery(): CompiledQuery {
        switch (_.dialect.kind) {
            .Postgres, .Pglite => return CompiledQuery.raw(
                "select c.relname as \"name\", n.nspname as \"schema\", c.relkind = 'v' as \"is_view\" from pg_catalog.pg_class c join pg_catalog.pg_namespace n on n.oid = c.relnamespace where c.relkind in ('r', 'v', 'p') and n.nspname not in ('pg_catalog', 'information_schema')",
                [],
            ),
            .Mysql => return CompiledQuery.raw(
                "select `TABLE_NAME` as `name`, `TABLE_SCHEMA` as `schema`, `TABLE_TYPE` = 'VIEW' as `is_view` from `information_schema`.`TABLES` where `TABLE_SCHEMA` = database()",
                [],
            ),
            .Sqlite => return CompiledQuery.raw(
                "select \"name\", \"type\" = 'view' as \"is_view\" from \"sqlite_master\" where \"type\" in ('table', 'view') and \"name\" not like 'sqlite_%' order by \"name\"",
                [],
            ),
            .Mssql => return CompiledQuery.raw(
                "select [t].[name], [s].[name] as [schema], 0 as [is_view] from [sys].[tables] as [t] inner join [sys].[schemas] as [s] on [s].[schema_id] = [t].[schema_id]",
                [],
            ),
        }
    }

    fn parseMetadata(
        table_rows: []const SqlRow,
        column_rows: []const SqlRow,
        opts: DatabaseMetadataOptions,
    ): DatabaseMetadata! {
        const tbls = try parseTableRows(_.allocator, table_rows, column_rows, _.dialect.kind, opts);
        return DatabaseMetadata{ tables: tbls };
    }
}

// ============================================================================
// Schema Diff Engine & DDL Synthesizer
// ============================================================================

pub enum ColumnDiffKind {
    Added,
    Removed,
    TypeChanged,
    NullabilityChanged,
}

pub struct ColumnDiff {
    column_name: string,
    kind: ColumnDiffKind,
    old_type: string? = null,
    new_type: string? = null,
    old_nullable: bool? = null,
    new_nullable: bool? = null,
}

pub struct TableDiff {
    table_name: string,
    added_columns: []const ColumnMetadata = [],
    removed_columns: []const string = [],
    column_diffs: []const ColumnDiff = [],

    fn hasChanges(): bool {
        return _.added_columns.len > 0 || _.removed_columns.len > 0 || _.column_diffs.len > 0;
    }
}

pub struct SchemaDiff {
    added_tables: []const TableMetadata = [],
    removed_tables: []const string = [],
    modified_tables: []const TableDiff = [],

    fn isEmpty(): bool {
        return _.added_tables.len == 0 && _.removed_tables.len == 0 && _.modified_tables.len == 0;
    }

    fn totalChangeCount(): usize {
        let count: usize = _.added_tables.len + _.removed_tables.len;
        let i: usize = 0;
        while (i < _.modified_tables.len) : (i += 1) {
            count += _.modified_tables[i].added_columns.len +
                _.modified_tables[i].removed_columns.len +
                _.modified_tables[i].column_diffs.len;
        }
        return count;
    }
}

fn findTableInMetadata(meta: DatabaseMetadata, name: string): TableMetadata? {
    let i: usize = 0;
    while (i < meta.tables.len) : (i += 1) {
        if (strEq(meta.tables[i].name, name)) return meta.tables[i];
    }
    return null;
}

/// Computes a structural `SchemaDiff` between `before` and `after` database metadata snapshots.
pub fn diffDatabaseMetadata(
    allocator: std.mem.Allocator,
    before: DatabaseMetadata,
    after: DatabaseMetadata,
): SchemaDiff! {
    let added_tables: std.ArrayListUnmanaged(TableMetadata) = .empty;
    let removed_tables: std.ArrayListUnmanaged(string) = .empty;
    let modified_tables: std.ArrayListUnmanaged(TableDiff) = .empty;

    // Detect removed tables
    let bi: usize = 0;
    while (bi < before.tables.len) : (bi += 1) {
        if (findTableInMetadata(after, before.tables[bi].name) == null) {
            try removed_tables.append(allocator, before.tables[bi].name);
        }
    }

    // Detect added & modified tables
    let ai: usize = 0;
    while (ai < after.tables.len) : (ai += 1) {
        const after_tbl = after.tables[ai];
        if (before_tbl := findTableInMetadata(before, after_tbl.name)) {
            let added_cols: std.ArrayListUnmanaged(ColumnMetadata) = .empty;
            let removed_cols: std.ArrayListUnmanaged(string) = .empty;
            let col_diffs: std.ArrayListUnmanaged(ColumnDiff) = .empty;

            let bc: usize = 0;
            while (bc < before_tbl.columns.len) : (bc += 1) {
                const old_col = before_tbl.columns[bc];
                if (after_tbl.findColumn(old_col.name) == null) {
                    try removed_cols.append(allocator, old_col.name);
                }
            }

            let ac: usize = 0;
            while (ac < after_tbl.columns.len) : (ac += 1) {
                const new_col = after_tbl.columns[ac];
                if (old_col := before_tbl.findColumn(new_col.name)) {
                    if (!eqIgnoreCase(old_col.data_type, new_col.data_type)) {
                        try col_diffs.append(allocator, ColumnDiff{
                            column_name: new_col.name,
                            kind: .TypeChanged,
                            old_type: old_col.data_type,
                            new_type: new_col.data_type,
                        });
                    }
                    if (old_col.is_nullable != new_col.is_nullable) {
                        try col_diffs.append(allocator, ColumnDiff{
                            column_name: new_col.name,
                            kind: .NullabilityChanged,
                            old_nullable: old_col.is_nullable,
                            new_nullable: new_col.is_nullable,
                        });
                    }
                } else {
                    try added_cols.append(allocator, new_col);
                }
            }

            const tdiff = TableDiff{
                table_name: after_tbl.name,
                added_columns: try added_cols.toOwnedSlice(allocator),
                removed_columns: try removed_cols.toOwnedSlice(allocator),
                column_diffs: try col_diffs.toOwnedSlice(allocator),
            };
            if (tdiff.hasChanges()) {
                try modified_tables.append(allocator, tdiff);
            }
        } else {
            try added_tables.append(allocator, after_tbl);
        }
    }

    return SchemaDiff{
        added_tables: try added_tables.toOwnedSlice(allocator),
        removed_tables: try removed_tables.toOwnedSlice(allocator),
        modified_tables: try modified_tables.toOwnedSlice(allocator),
    };
}

/// Generates a `CREATE TABLE` compiled query from a `TableMetadata` descriptor.
pub fn generateCreateTableFromMetadata(
    allocator: std.mem.Allocator,
    dialect: Dialect,
    meta: TableMetadata,
): CompiledQuery! {
    let schema_mod = SchemaModule.create(allocator, dialect);
    if (sc := meta.schema) {
        schema_mod = schema_mod.withSchema(sc);
    }
    let ct = try schema_mod.createTable(meta.name);
    let i: usize = 0;
    while (i < meta.columns.len) : (i += 1) {
        const col = meta.columns[i];
        let cdef = ColumnDefinitionBuilder.create(allocator, col.name, col.data_type);
        if (!col.is_nullable) cdef = cdef.notNull();
        if (col.is_auto_incrementing) cdef = cdef.autoIncrement();
        ct = try ct.addColumnDef(cdef);
    }
    return try ct.compile();
}

/// Generates migration DDL queries (`CREATE TABLE`, `ALTER TABLE`, `DROP TABLE`) from a `SchemaDiff`.
pub fn generateMigrationDdlFromDiff(
    allocator: std.mem.Allocator,
    dialect: Dialect,
    diff: SchemaDiff,
): ([]const CompiledQuery)! {
    let queries: std.ArrayListUnmanaged(CompiledQuery) = .empty;
    const schema_mod = SchemaModule.create(allocator, dialect);

    let i: usize = 0;
    while (i < diff.added_tables.len) : (i += 1) {
        try queries.append(allocator, try generateCreateTableFromMetadata(allocator, dialect, diff.added_tables[i]));
    }

    let j: usize = 0;
    while (j < diff.modified_tables.len) : (j += 1) {
        const td = diff.modified_tables[j];
        let at = try schema_mod.alterTable(td.table_name);
        let ac: usize = 0;
        while (ac < td.added_columns.len) : (ac += 1) {
            const col = td.added_columns[ac];
            let cdef = ColumnDefinitionBuilder.create(allocator, col.name, col.data_type);
            if (!col.is_nullable) cdef = cdef.notNull();
            at = try at.addColumnDef(cdef);
        }
        let rc: usize = 0;
        while (rc < td.removed_columns.len) : (rc += 1) {
            at = try at.dropColumn(td.removed_columns[rc]);
        }
        try queries.append(allocator, try at.compile());
    }

    let k: usize = 0;
    while (k < diff.removed_tables.len) : (k += 1) {
        const dt = (try schema_mod.dropTable(diff.removed_tables[k])).ifExists();
        try queries.append(allocator, try dt.compile());
    }

    return try queries.toOwnedSlice(allocator);
}
