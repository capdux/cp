// SQL DDL Generator for PostgreSQL, MySQL, SQLite/Turso, and SingleStore.
// Converts `JsonStatement` lists into dialect-accurate SQL DDL with optional
// `--> statement-breakpoint` separators.
// Ported from drizzle-kit@0.31.11 (src/sqlgenerator.ts).
const std = @import("std");
import {
    DEFAULT_PG_SCHEMA,
    BREAKPOINT,
    Dialect,
    SqlBuilder,
    eqlIgnoreCase,
    joinStatementsWithBreakpoints,
} from "./types.cp";
import {
    JsonStatement,
    JsonStatementKind,
    StmtColumnDef,
} from "./json_statements.cp";

// ============================================================================
// Top-Level SQL Generation Entrypoints
// ============================================================================

/// Generates a list of SQL strings from a slice of `JsonStatement` items.
pub fn fromJson(
    allocator: std.mem.Allocator,
    statements: []const JsonStatement,
): !std.ArrayListUnmanaged([]u8) {
    let out = std.ArrayListUnmanaged([]u8).empty;
    errdefer {
        for (s of out.items) unsafe { allocator.free(s); }
        out.deinit(allocator);
    }

    for (st of statements) {
        if (st.kind == .sqlite_recreate_table) {
            try emitSqliteRecreateStatements(allocator, &out, st);
        } else {
            const sql = try generateStatementSql(allocator, st);
            if (sql.len > 0) {
                try out.append(allocator, sql);
            } else {
                unsafe { allocator.free(sql); }
            }
        }
    }
    return out;
}

/// Generates a single combined migration SQL script with optional `--> statement-breakpoint` markers.
pub fn generateMigrationSql(
    allocator: std.mem.Allocator,
    statements: []const JsonStatement,
    breakpoints: bool,
): ![]u8 {
    let sql_list = try fromJson(allocator, statements);
    defer {
        for (s of sql_list.items) unsafe { allocator.free(s); }
        sql_list.deinit(allocator);
    }
    return try joinStatementsWithBreakpoints(allocator, sql_list.items, breakpoints);
}

/// Generates SQL DDL for a single `JsonStatement` according to its dialect.
pub fn generateStatementSql(allocator: std.mem.Allocator, st: JsonStatement): ![]u8 {
    return switch (st.dialect) {
        .postgresql, .gel => try generatePgSql(allocator, st),
        .mysql => try generateMysqlSql(allocator, st),
        .sqlite, .turso => try generateSqliteSql(allocator, st),
        .singlestore => try generateSingleStoreSql(allocator, st),
    };
}

// ============================================================================
// PostgreSQL SQL DDL Generator
// ============================================================================

pub fn generatePgSql(allocator: std.mem.Allocator, st: JsonStatement): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);

    switch (st.kind) {
        .create_schema => {
            try sb.append(allocator, "CREATE SCHEMA ");
            try sb.appendPgIdent(allocator, st.name);
            try sb.appendByte(allocator, ';');
        },
        .drop_schema => {
            try sb.append(allocator, "DROP SCHEMA ");
            try sb.appendPgIdent(allocator, st.name);
            try sb.appendByte(allocator, ';');
        },
        .rename_schema => {
            try sb.append(allocator, "ALTER SCHEMA ");
            try sb.appendPgIdent(allocator, st.old_name);
            try sb.append(allocator, " RENAME TO ");
            try sb.appendPgIdent(allocator, st.new_name);
            try sb.appendByte(allocator, ';');
        },
        .create_type_enum => {
            try sb.append(allocator, "CREATE TYPE ");
            try sb.appendPgQualified(allocator, st.schema, st.name);
            try sb.append(allocator, " AS ENUM(");
            let i: usize = 0;
            while (i < st.values.items.len) {
                if (i > 0) try sb.append(allocator, ", ");
                try sb.appendSqlString(allocator, st.values.items[i]);
                i += 1;
            }
            try sb.append(allocator, ");");
        },
        .drop_type_enum => {
            try sb.append(allocator, "DROP TYPE ");
            try sb.appendPgQualified(allocator, st.schema, st.name);
            try sb.appendByte(allocator, ';');
        },
        .rename_type_enum => {
            try sb.append(allocator, "ALTER TYPE ");
            try sb.appendPgQualified(allocator, st.schema, st.old_name);
            try sb.append(allocator, " RENAME TO ");
            try sb.appendPgIdent(allocator, st.new_name);
            try sb.appendByte(allocator, ';');
        },
        .move_type_enum => {
            try sb.append(allocator, "ALTER TYPE ");
            try sb.appendPgQualified(allocator, st.schema_from, st.name);
            try sb.append(allocator, " SET SCHEMA ");
            try sb.appendPgIdent(allocator, st.schema_to);
            try sb.appendByte(allocator, ';');
        },
        .alter_type_add_value => {
            try sb.append(allocator, "ALTER TYPE ");
            try sb.appendPgQualified(allocator, st.schema, st.name);
            try sb.append(allocator, " ADD VALUE ");
            try sb.appendSqlString(allocator, st.new_name);
            if (bv := st.before_value) {
                try sb.append(allocator, " BEFORE ");
                try sb.appendSqlString(allocator, bv);
            }
            try sb.appendByte(allocator, ';');
        },
        .alter_type_rename_value => {
            try sb.append(allocator, "ALTER TYPE ");
            try sb.appendPgQualified(allocator, st.schema, st.name);
            try sb.append(allocator, " RENAME VALUE ");
            try sb.appendSqlString(allocator, st.old_name);
            try sb.append(allocator, " TO ");
            try sb.appendSqlString(allocator, st.new_name);
            try sb.appendByte(allocator, ';');
        },
        .alter_type_drop_value => {
            // PostgreSQL cannot drop an enum value directly; recreate type comment + DDL
            try sb.append(allocator, "DROP TYPE ");
            try sb.appendPgQualified(allocator, st.schema, st.name);
            try sb.append(allocator, ";\nCREATE TYPE ");
            try sb.appendPgQualified(allocator, st.schema, st.name);
            try sb.append(allocator, " AS ENUM(");
            let i: usize = 0;
            while (i < st.values.items.len) {
                if (i > 0) try sb.append(allocator, ", ");
                try sb.appendSqlString(allocator, st.values.items[i]);
                i += 1;
            }
            try sb.append(allocator, ");");
        },
        .create_sequence => {
            try sb.append(allocator, "CREATE SEQUENCE ");
            try sb.appendPgQualified(allocator, st.schema, st.name);
            try sb.append(allocator, " INCREMENT BY ");
            try sb.append(allocator, st.increment);
            try sb.append(allocator, " MINVALUE ");
            try sb.append(allocator, st.min_value);
            try sb.append(allocator, " MAXVALUE ");
            try sb.append(allocator, st.max_value);
            try sb.append(allocator, " START WITH ");
            try sb.append(allocator, st.start_with);
            try sb.append(allocator, " CACHE ");
            try sb.append(allocator, st.cache);
            if (st.cycle) try sb.append(allocator, " CYCLE");
            try sb.appendByte(allocator, ';');
        },
        .alter_sequence => {
            try sb.append(allocator, "ALTER SEQUENCE ");
            try sb.appendPgQualified(allocator, st.schema, st.name);
            try sb.append(allocator, " INCREMENT BY ");
            try sb.append(allocator, st.increment);
            try sb.append(allocator, " MINVALUE ");
            try sb.append(allocator, st.min_value);
            try sb.append(allocator, " MAXVALUE ");
            try sb.append(allocator, st.max_value);
            try sb.append(allocator, " START WITH ");
            try sb.append(allocator, st.start_with);
            try sb.append(allocator, " CACHE ");
            try sb.append(allocator, st.cache);
            try sb.append(allocator, if (st.cycle) " CYCLE;" else " NO CYCLE;");
        },
        .drop_sequence => {
            try sb.append(allocator, "DROP SEQUENCE ");
            try sb.appendPgQualified(allocator, st.schema, st.name);
            try sb.appendByte(allocator, ';');
        },
        .rename_sequence => {
            try sb.append(allocator, "ALTER SEQUENCE ");
            try sb.appendPgQualified(allocator, st.schema, st.old_name);
            try sb.append(allocator, " RENAME TO ");
            try sb.appendPgIdent(allocator, st.new_name);
            try sb.appendByte(allocator, ';');
        },
        .move_sequence => {
            try sb.append(allocator, "ALTER SEQUENCE ");
            try sb.appendPgQualified(allocator, st.schema_from, st.name);
            try sb.append(allocator, " SET SCHEMA ");
            try sb.appendPgIdent(allocator, st.schema_to);
            try sb.appendByte(allocator, ';');
        },
        .create_role => {
            try sb.append(allocator, "CREATE ROLE ");
            try sb.appendPgIdent(allocator, st.name);
            try sb.append(allocator, " WITH");
            try sb.append(allocator, if (st.create_db) " CREATEDB" else " NOCREATEDB");
            try sb.append(allocator, if (st.create_role) " CREATEROLE" else " NOCREATEROLE");
            try sb.append(allocator, if (st.inherit) " INHERIT;" else " NOINHERIT;");
        },
        .alter_role => {
            try sb.append(allocator, "ALTER ROLE ");
            try sb.appendPgIdent(allocator, st.name);
            try sb.append(allocator, " WITH");
            try sb.append(allocator, if (st.create_db) " CREATEDB" else " NOCREATEDB");
            try sb.append(allocator, if (st.create_role) " CREATEROLE" else " NOCREATEROLE");
            try sb.append(allocator, if (st.inherit) " INHERIT;" else " NOINHERIT;");
        },
        .drop_role => {
            try sb.append(allocator, "DROP ROLE ");
            try sb.appendPgIdent(allocator, st.name);
            try sb.appendByte(allocator, ';');
        },
        .create_table => {
            try sb.append(allocator, "CREATE TABLE ");
            try sb.appendPgQualified(allocator, st.schema, st.table_name);
            try sb.append(allocator, " (\n");
            let item_count: usize = 0;
            for (col of st.columns.items) {
                if (item_count > 0) try sb.append(allocator, ",\n");
                try sb.appendByte(allocator, '\t');
                try appendPgColumnDef(allocator, &sb, col);
                item_count += 1;
            }
            for (pk of st.composite_pks.items) {
                if (item_count > 0) try sb.append(allocator, ",\n");
                try sb.append(allocator, "\tCONSTRAINT ");
                try sb.appendPgIdent(allocator, pk.name);
                try sb.append(allocator, " PRIMARY KEY(");
                try appendPgIdentList(allocator, &sb, pk.columns.items);
                try sb.appendByte(allocator, ')');
                item_count += 1;
            }
            for (uq of st.uniques.items) {
                if (item_count > 0) try sb.append(allocator, ",\n");
                try sb.append(allocator, "\tCONSTRAINT ");
                try sb.appendPgIdent(allocator, uq.name);
                try sb.append(allocator, if (uq.nulls_not_distinct) " UNIQUE NULLS NOT DISTINCT(" else " UNIQUE(");
                try appendPgIdentList(allocator, &sb, uq.columns.items);
                try sb.appendByte(allocator, ')');
                item_count += 1;
            }
            for (chk of st.checks.items) {
                if (item_count > 0) try sb.append(allocator, ",\n");
                try sb.append(allocator, "\tCONSTRAINT ");
                try sb.appendPgIdent(allocator, chk.name);
                try sb.append(allocator, " CHECK (");
                try sb.append(allocator, chk.value);
                try sb.appendByte(allocator, ')');
                item_count += 1;
            }
            try sb.append(allocator, "\n);");
        },
        .drop_table => {
            try sb.append(allocator, "DROP TABLE ");
            try sb.appendPgQualified(allocator, st.schema, st.table_name);
            try sb.append(allocator, " CASCADE;");
        },
        .rename_table => {
            try sb.append(allocator, "ALTER TABLE ");
            try sb.appendPgQualified(allocator, st.schema, st.table_name_from);
            try sb.append(allocator, " RENAME TO ");
            try sb.appendPgIdent(allocator, st.table_name_to);
            try sb.appendByte(allocator, ';');
        },
        .alter_table_set_schema => {
            try sb.append(allocator, "ALTER TABLE ");
            try sb.appendPgQualified(allocator, st.schema_from, st.table_name);
            try sb.append(allocator, " SET SCHEMA ");
            try sb.appendPgIdent(allocator, st.schema_to);
            try sb.appendByte(allocator, ';');
        },
        .alter_table_add_column => {
            try sb.append(allocator, "ALTER TABLE ");
            try sb.appendPgQualified(allocator, st.schema, st.table_name);
            try sb.append(allocator, " ADD COLUMN ");
            try appendPgColumnDef(allocator, &sb, st.column);
            try sb.appendByte(allocator, ';');
        },
        .alter_table_drop_column => {
            try sb.append(allocator, "ALTER TABLE ");
            try sb.appendPgQualified(allocator, st.schema, st.table_name);
            try sb.append(allocator, " DROP COLUMN ");
            try sb.appendPgIdent(allocator, st.column.name);
            try sb.appendByte(allocator, ';');
        },
        .alter_table_rename_column => {
            try sb.append(allocator, "ALTER TABLE ");
            try sb.appendPgQualified(allocator, st.schema, st.table_name);
            try sb.append(allocator, " RENAME COLUMN ");
            try sb.appendPgIdent(allocator, st.old_name);
            try sb.append(allocator, " TO ");
            try sb.appendPgIdent(allocator, st.new_name);
            try sb.appendByte(allocator, ';');
        },
        .alter_table_alter_column_set_type => {
            try sb.append(allocator, "ALTER TABLE ");
            try sb.appendPgQualified(allocator, st.schema, st.table_name);
            try sb.append(allocator, " ALTER COLUMN ");
            try sb.appendPgIdent(allocator, st.column.name);
            try sb.append(allocator, " SET DATA TYPE ");
            try appendPgColType(allocator, &sb, st.column);
            if (u := st.using_expr) {
                try sb.append(allocator, " USING ");
                try sb.appendPgIdent(allocator, u);
                try sb.append(allocator, "::");
                try appendPgColType(allocator, &sb, st.column);
            }
            try sb.appendByte(allocator, ';');
        },
        .alter_table_alter_column_set_notnull => {
            try sb.append(allocator, "ALTER TABLE ");
            try sb.appendPgQualified(allocator, st.schema, st.table_name);
            try sb.append(allocator, " ALTER COLUMN ");
            try sb.appendPgIdent(allocator, st.column.name);
            try sb.append(allocator, " SET NOT NULL;");
        },
        .alter_table_alter_column_drop_notnull => {
            try sb.append(allocator, "ALTER TABLE ");
            try sb.appendPgQualified(allocator, st.schema, st.table_name);
            try sb.append(allocator, " ALTER COLUMN ");
            try sb.appendPgIdent(allocator, st.column.name);
            try sb.append(allocator, " DROP NOT NULL;");
        },
        .alter_table_alter_column_set_default => {
            try sb.append(allocator, "ALTER TABLE ");
            try sb.appendPgQualified(allocator, st.schema, st.table_name);
            try sb.append(allocator, " ALTER COLUMN ");
            try sb.appendPgIdent(allocator, st.column.name);
            try sb.append(allocator, " SET DEFAULT ");
            if (dv := st.column.default_val) {
                try sb.append(allocator, dv);
            }
            try sb.appendByte(allocator, ';');
        },
        .alter_table_alter_column_drop_default => {
            try sb.append(allocator, "ALTER TABLE ");
            try sb.appendPgQualified(allocator, st.schema, st.table_name);
            try sb.append(allocator, " ALTER COLUMN ");
            try sb.appendPgIdent(allocator, st.column.name);
            try sb.append(allocator, " DROP DEFAULT;");
        },
        .alter_table_alter_column_set_identity => {
            try sb.append(allocator, "ALTER TABLE ");
            try sb.appendPgQualified(allocator, st.schema, st.table_name);
            try sb.append(allocator, " ALTER COLUMN ");
            try sb.appendPgIdent(allocator, st.column.name);
            try sb.append(allocator, " ADD GENERATED ");
            try sb.append(allocator, st.column.identity_type orelse "BY DEFAULT");
            try sb.append(allocator, " AS IDENTITY;");
        },
        .alter_table_alter_column_drop_identity => {
            try sb.append(allocator, "ALTER TABLE ");
            try sb.appendPgQualified(allocator, st.schema, st.table_name);
            try sb.append(allocator, " ALTER COLUMN ");
            try sb.appendPgIdent(allocator, st.column.name);
            try sb.append(allocator, " DROP IDENTITY;");
        },
        .alter_table_alter_column_drop_generated => {
            try sb.append(allocator, "ALTER TABLE ");
            try sb.appendPgQualified(allocator, st.schema, st.table_name);
            try sb.append(allocator, " ALTER COLUMN ");
            try sb.appendPgIdent(allocator, st.column.name);
            try sb.append(allocator, " DROP EXPRESSION;");
        },
        .create_index => {
            try sb.append(allocator, if (st.is_unique) "CREATE UNIQUE INDEX " else "CREATE INDEX ");
            if (st.concurrently) try sb.append(allocator, "CONCURRENTLY ");
            try sb.appendPgIdent(allocator, st.name);
            try sb.append(allocator, " ON ");
            try sb.appendPgQualified(allocator, st.schema, st.table_name);
            if (st.method.len > 0) {
                try sb.append(allocator, " USING ");
                try sb.append(allocator, st.method);
            }
            try sb.append(allocator, " (");
            if (st.index_cols.items.len > 0) {
                let i: usize = 0;
                while (i < st.index_cols.items.len) {
                    const ic = st.index_cols.items[i];
                    if (i > 0) try sb.append(allocator, ", ");
                    if (ic.is_expression) {
                        try sb.append(allocator, ic.expression);
                    } else {
                        try sb.appendPgIdent(allocator, ic.expression);
                    }
                    if (op := ic.opclass) {
                        try sb.appendByte(allocator, ' ');
                        try sb.append(allocator, op);
                    }
                    if (!ic.asc) try sb.append(allocator, " DESC");
                    if (ic.nulls_first) try sb.append(allocator, " NULLS FIRST");
                    i += 1;
                }
            } else {
                try appendPgIdentList(allocator, &sb, st.col_names.items);
            }
            try sb.appendByte(allocator, ')');
            if (w := st.where_clause) {
                try sb.append(allocator, " WHERE ");
                try sb.append(allocator, w);
            }
            try sb.appendByte(allocator, ';');
        },
        .drop_index => {
            try sb.append(allocator, "DROP INDEX ");
            try sb.appendPgQualified(allocator, st.schema, st.name);
            try sb.appendByte(allocator, ';');
        },
        .create_pk => {
            try sb.append(allocator, "ALTER TABLE ");
            try sb.appendPgQualified(allocator, st.schema, st.table_name);
            try sb.append(allocator, " ADD CONSTRAINT ");
            try sb.appendPgIdent(allocator, st.name);
            try sb.append(allocator, " PRIMARY KEY(");
            try appendPgIdentList(allocator, &sb, st.col_names.items);
            try sb.append(allocator, ");");
        },
        .drop_pk, .drop_fk, .drop_unique, .drop_check => {
            try sb.append(allocator, "ALTER TABLE ");
            try sb.appendPgQualified(allocator, st.schema, st.table_name);
            try sb.append(allocator, " DROP CONSTRAINT ");
            try sb.appendPgIdent(allocator, st.name);
            try sb.appendByte(allocator, ';');
        },
        .create_fk => {
            try sb.append(allocator, "ALTER TABLE ");
            try sb.appendPgQualified(allocator, st.schema, st.table_name);
            try sb.append(allocator, " ADD CONSTRAINT ");
            try sb.appendPgIdent(allocator, st.name);
            try sb.append(allocator, " FOREIGN KEY (");
            try appendPgIdentList(allocator, &sb, st.col_names.items);
            try sb.append(allocator, ") REFERENCES ");
            try sb.appendPgQualified(allocator, st.ref_schema, st.ref_table);
            try sb.appendByte(allocator, '(');
            try appendPgIdentList(allocator, &sb, st.ref_col_names.items);
            try sb.appendByte(allocator, ')');
            if (od := st.on_delete) {
                try sb.append(allocator, " ON DELETE ");
                try sb.append(allocator, od);
            }
            if (ou := st.on_update) {
                try sb.append(allocator, " ON UPDATE ");
                try sb.append(allocator, ou);
            }
            try sb.appendByte(allocator, ';');
        },
        .create_unique => {
            try sb.append(allocator, "ALTER TABLE ");
            try sb.appendPgQualified(allocator, st.schema, st.table_name);
            try sb.append(allocator, " ADD CONSTRAINT ");
            try sb.appendPgIdent(allocator, st.name);
            try sb.append(allocator, if (st.nulls_not_distinct) " UNIQUE NULLS NOT DISTINCT(" else " UNIQUE(");
            try appendPgIdentList(allocator, &sb, st.col_names.items);
            try sb.append(allocator, ");");
        },
        .create_check => {
            try sb.append(allocator, "ALTER TABLE ");
            try sb.appendPgQualified(allocator, st.schema, st.table_name);
            try sb.append(allocator, " ADD CONSTRAINT ");
            try sb.appendPgIdent(allocator, st.name);
            try sb.append(allocator, " CHECK (");
            try sb.append(allocator, st.check_value);
            try sb.append(allocator, ");");
        },
        .enable_rls => {
            try sb.append(allocator, "ALTER TABLE ");
            try sb.appendPgQualified(allocator, st.schema, st.table_name);
            try sb.append(allocator, " ENABLE ROW LEVEL SECURITY;");
        },
        .disable_rls => {
            try sb.append(allocator, "ALTER TABLE ");
            try sb.appendPgQualified(allocator, st.schema, st.table_name);
            try sb.append(allocator, " DISABLE ROW LEVEL SECURITY;");
        },
        .create_policy => {
            try sb.append(allocator, "CREATE POLICY ");
            try sb.appendPgIdent(allocator, st.name);
            try sb.append(allocator, " ON ");
            try sb.appendPgQualified(allocator, st.schema, st.table_name);
            try sb.append(allocator, " AS ");
            try sb.append(allocator, st.policy_as);
            try sb.append(allocator, " FOR ");
            try sb.append(allocator, st.policy_for);
            if (st.values.items.len > 0) {
                try sb.append(allocator, " TO ");
                let i: usize = 0;
                while (i < st.values.items.len) {
                    if (i > 0) try sb.append(allocator, ", ");
                    try sb.append(allocator, st.values.items[i]);
                    i += 1;
                }
            }
            if (u := st.using_expr) {
                try sb.append(allocator, " USING (");
                try sb.append(allocator, u);
                try sb.appendByte(allocator, ')');
            }
            if (wc := st.with_check_expr) {
                try sb.append(allocator, " WITH CHECK (");
                try sb.append(allocator, wc);
                try sb.appendByte(allocator, ')');
            }
            try sb.appendByte(allocator, ';');
        },
        .alter_policy => {
            try sb.append(allocator, "ALTER POLICY ");
            try sb.appendPgIdent(allocator, st.name);
            try sb.append(allocator, " ON ");
            try sb.appendPgQualified(allocator, st.schema, st.table_name);
            if (st.values.items.len > 0) {
                try sb.append(allocator, " TO ");
                let i: usize = 0;
                while (i < st.values.items.len) {
                    if (i > 0) try sb.append(allocator, ", ");
                    try sb.append(allocator, st.values.items[i]);
                    i += 1;
                }
            }
            if (u := st.using_expr) {
                try sb.append(allocator, " USING (");
                try sb.append(allocator, u);
                try sb.appendByte(allocator, ')');
            }
            if (wc := st.with_check_expr) {
                try sb.append(allocator, " WITH CHECK (");
                try sb.append(allocator, wc);
                try sb.appendByte(allocator, ')');
            }
            try sb.appendByte(allocator, ';');
        },
        .drop_policy => {
            try sb.append(allocator, "DROP POLICY ");
            try sb.appendPgIdent(allocator, st.name);
            try sb.append(allocator, " ON ");
            try sb.appendPgQualified(allocator, st.schema, st.table_name);
            try sb.appendByte(allocator, ';');
        },
        .rename_policy => {
            try sb.append(allocator, "ALTER POLICY ");
            try sb.appendPgIdent(allocator, st.old_name);
            try sb.append(allocator, " ON ");
            try sb.appendPgQualified(allocator, st.schema, st.table_name);
            try sb.append(allocator, " RENAME TO ");
            try sb.appendPgIdent(allocator, st.new_name);
            try sb.appendByte(allocator, ';');
        },
        .create_view => {
            try sb.append(allocator, if (st.materialized) "CREATE MATERIALIZED VIEW " else "CREATE VIEW ");
            try sb.appendPgQualified(allocator, st.schema, st.name);
            if (ts := st.tablespace) {
                try sb.append(allocator, " TABLESPACE ");
                try sb.appendPgIdent(allocator, ts);
            }
            try sb.append(allocator, " AS (");
            try sb.append(allocator, st.definition);
            try sb.appendByte(allocator, ')');
            if (st.materialized and st.with_no_data) {
                try sb.append(allocator, " WITH NO DATA");
            }
            try sb.appendByte(allocator, ';');
        },
        .drop_view => {
            try sb.append(allocator, if (st.materialized) "DROP MATERIALIZED VIEW " else "DROP VIEW ");
            try sb.appendPgQualified(allocator, st.schema, st.name);
            try sb.appendByte(allocator, ';');
        },
        .rename_view => {
            try sb.append(allocator, if (st.materialized) "ALTER MATERIALIZED VIEW " else "ALTER VIEW ");
            try sb.appendPgQualified(allocator, st.schema, st.old_name);
            try sb.append(allocator, " RENAME TO ");
            try sb.appendPgIdent(allocator, st.new_name);
            try sb.appendByte(allocator, ';');
        },
        else => {},
    }

    return try sb.toOwnedSlice(allocator);
}

fn appendPgColType(allocator: std.mem.Allocator, sb: *SqlBuilder, col: StmtColumnDef): !void {
    if (ts := col.type_schema) {
        try sb.appendPgQualified(allocator, ts, col.col_type);
    } else {
        try sb.append(allocator, col.col_type);
    }
}

fn appendPgColumnDef(allocator: std.mem.Allocator, sb: *SqlBuilder, col: StmtColumnDef): !void {
    try sb.appendPgIdent(allocator, col.name);
    try sb.appendByte(allocator, ' ');
    try appendPgColType(allocator, sb, col);
    if (col.primary_key) {
        try sb.append(allocator, " PRIMARY KEY");
    }
    if (id_type := col.identity_type) {
        try sb.append(allocator, " GENERATED ");
        try sb.append(allocator, id_type);
        try sb.append(allocator, " AS IDENTITY");
    }
    if (gen := col.generated_expr) {
        try sb.append(allocator, " GENERATED ALWAYS AS (");
        try sb.append(allocator, gen);
        try sb.append(allocator, ") STORED");
    }
    if (dv := col.default_val) {
        try sb.append(allocator, " DEFAULT ");
        try sb.append(allocator, dv);
    }
    if (col.not_null) {
        try sb.append(allocator, " NOT NULL");
    }
}

fn appendPgIdentList(allocator: std.mem.Allocator, sb: *SqlBuilder, cols: []const []const u8): !void {
    let i: usize = 0;
    while (i < cols.len) {
        if (i > 0) try sb.appendByte(allocator, ',');
        try sb.appendPgIdent(allocator, cols[i]);
        i += 1;
    }
}

// ============================================================================
// MySQL SQL DDL Generator
// ============================================================================

pub fn generateMysqlSql(allocator: std.mem.Allocator, st: JsonStatement): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);

    switch (st.kind) {
        .create_table => {
            try sb.append(allocator, "CREATE TABLE ");
            try sb.appendBacktickIdent(allocator, st.table_name);
            try sb.append(allocator, " (\n");
            let item_count: usize = 0;
            for (col of st.columns.items) {
                if (item_count > 0) try sb.append(allocator, ",\n");
                try sb.appendByte(allocator, '\t');
                try appendMysqlColumnDef(allocator, &sb, col);
                item_count += 1;
            }
            for (pk of st.composite_pks.items) {
                if (item_count > 0) try sb.append(allocator, ",\n");
                try sb.append(allocator, "\tCONSTRAINT ");
                try sb.appendBacktickIdent(allocator, pk.name);
                try sb.append(allocator, " PRIMARY KEY(");
                try appendBacktickIdentList(allocator, &sb, pk.columns.items);
                try sb.appendByte(allocator, ')');
                item_count += 1;
            }
            for (uq of st.uniques.items) {
                if (item_count > 0) try sb.append(allocator, ",\n");
                try sb.append(allocator, "\tCONSTRAINT ");
                try sb.appendBacktickIdent(allocator, uq.name);
                try sb.append(allocator, " UNIQUE(");
                try appendBacktickIdentList(allocator, &sb, uq.columns.items);
                try sb.appendByte(allocator, ')');
                item_count += 1;
            }
            for (chk of st.checks.items) {
                if (item_count > 0) try sb.append(allocator, ",\n");
                try sb.append(allocator, "\tCONSTRAINT ");
                try sb.appendBacktickIdent(allocator, chk.name);
                try sb.append(allocator, " CHECK(");
                try sb.append(allocator, chk.value);
                try sb.appendByte(allocator, ')');
                item_count += 1;
            }
            try sb.append(allocator, "\n);");
        },
        .drop_table => {
            try sb.append(allocator, "DROP TABLE ");
            try sb.appendBacktickIdent(allocator, st.table_name);
            try sb.appendByte(allocator, ';');
        },
        .rename_table => {
            try sb.append(allocator, "RENAME TABLE ");
            try sb.appendBacktickIdent(allocator, st.table_name_from);
            try sb.append(allocator, " TO ");
            try sb.appendBacktickIdent(allocator, st.table_name_to);
            try sb.appendByte(allocator, ';');
        },
        .alter_table_add_column => {
            try sb.append(allocator, "ALTER TABLE ");
            try sb.appendBacktickIdent(allocator, st.table_name);
            try sb.append(allocator, " ADD ");
            try appendMysqlColumnDef(allocator, &sb, st.column);
            try sb.appendByte(allocator, ';');
        },
        .alter_table_drop_column => {
            try sb.append(allocator, "ALTER TABLE ");
            try sb.appendBacktickIdent(allocator, st.table_name);
            try sb.append(allocator, " DROP COLUMN ");
            try sb.appendBacktickIdent(allocator, st.column.name);
            try sb.appendByte(allocator, ';');
        },
        .alter_table_rename_column => {
            try sb.append(allocator, "ALTER TABLE ");
            try sb.appendBacktickIdent(allocator, st.table_name);
            try sb.append(allocator, " RENAME COLUMN ");
            try sb.appendBacktickIdent(allocator, st.old_name);
            try sb.append(allocator, " TO ");
            try sb.appendBacktickIdent(allocator, st.new_name);
            try sb.appendByte(allocator, ';');
        },
        .alter_table_modify_column => {
            try sb.append(allocator, "ALTER TABLE ");
            try sb.appendBacktickIdent(allocator, st.table_name);
            try sb.append(allocator, " MODIFY COLUMN ");
            try appendMysqlColumnDef(allocator, &sb, st.column);
            try sb.appendByte(allocator, ';');
        },
        .create_index => {
            try sb.append(allocator, if (st.is_unique) "CREATE UNIQUE INDEX " else "CREATE INDEX ");
            try sb.appendBacktickIdent(allocator, st.name);
            try sb.append(allocator, " ON ");
            try sb.appendBacktickIdent(allocator, st.table_name);
            try sb.append(allocator, " (");
            try appendBacktickIdentList(allocator, &sb, st.col_names.items);
            try sb.appendByte(allocator, ')');
            if (st.method.len > 0) {
                try sb.append(allocator, " USING ");
                try sb.append(allocator, st.method);
            }
            if (alg := st.algorithm) {
                try sb.append(allocator, " ALGORITHM=");
                try sb.append(allocator, alg);
            }
            if (lk := st.lock) {
                try sb.append(allocator, " LOCK=");
                try sb.append(allocator, lk);
            }
            try sb.appendByte(allocator, ';');
        },
        .drop_index => {
            try sb.append(allocator, "DROP INDEX ");
            try sb.appendBacktickIdent(allocator, st.name);
            try sb.append(allocator, " ON ");
            try sb.appendBacktickIdent(allocator, st.table_name);
            try sb.appendByte(allocator, ';');
        },
        .create_fk => {
            try sb.append(allocator, "ALTER TABLE ");
            try sb.appendBacktickIdent(allocator, st.table_name);
            try sb.append(allocator, " ADD CONSTRAINT ");
            try sb.appendBacktickIdent(allocator, st.name);
            try sb.append(allocator, " FOREIGN KEY (");
            try appendBacktickIdentList(allocator, &sb, st.col_names.items);
            try sb.append(allocator, ") REFERENCES ");
            try sb.appendBacktickIdent(allocator, st.ref_table);
            try sb.appendByte(allocator, '(');
            try appendBacktickIdentList(allocator, &sb, st.ref_col_names.items);
            try sb.appendByte(allocator, ')');
            if (od := st.on_delete) {
                try sb.append(allocator, " ON DELETE ");
                try sb.append(allocator, od);
            }
            if (ou := st.on_update) {
                try sb.append(allocator, " ON UPDATE ");
                try sb.append(allocator, ou);
            }
            try sb.appendByte(allocator, ';');
        },
        .drop_fk => {
            try sb.append(allocator, "ALTER TABLE ");
            try sb.appendBacktickIdent(allocator, st.table_name);
            try sb.append(allocator, " DROP FOREIGN KEY ");
            try sb.appendBacktickIdent(allocator, st.name);
            try sb.appendByte(allocator, ';');
        },
        .create_view => {
            try sb.append(allocator, if (st.view_replace) "CREATE OR REPLACE " else "CREATE ");
            if (alg := st.algorithm) {
                try sb.append(allocator, "ALGORITHM = ");
                try sb.append(allocator, alg);
                try sb.appendByte(allocator, ' ');
            }
            if (st.sql_security.len > 0) {
                try sb.append(allocator, "SQL SECURITY ");
                try sb.append(allocator, st.sql_security);
                try sb.appendByte(allocator, ' ');
            }
            try sb.append(allocator, "VIEW ");
            try sb.appendBacktickIdent(allocator, st.name);
            try sb.append(allocator, " AS (");
            try sb.append(allocator, st.definition);
            try sb.appendByte(allocator, ')');
            if (wco := st.with_check_option) {
                try sb.append(allocator, " WITH ");
                try sb.append(allocator, wco);
                try sb.append(allocator, " CHECK OPTION");
            }
            try sb.appendByte(allocator, ';');
        },
        .drop_view => {
            try sb.append(allocator, "DROP VIEW ");
            try sb.appendBacktickIdent(allocator, st.name);
            try sb.appendByte(allocator, ';');
        },
        else => {},
    }

    return try sb.toOwnedSlice(allocator);
}

fn appendMysqlColumnDef(allocator: std.mem.Allocator, sb: *SqlBuilder, col: StmtColumnDef): !void {
    try sb.appendBacktickIdent(allocator, col.name);
    try sb.appendByte(allocator, ' ');
    try sb.append(allocator, col.col_type);
    if (col.autoincrement) {
        try sb.append(allocator, " AUTO_INCREMENT");
    }
    if (gen := col.generated_expr) {
        try sb.append(allocator, " GENERATED ALWAYS AS (");
        try sb.append(allocator, gen);
        try sb.append(allocator, ") ");
        try sb.append(allocator, col.generated_type);
    }
    if (col.not_null) {
        try sb.append(allocator, " NOT NULL");
    }
    if (dv := col.default_val) {
        try sb.append(allocator, " DEFAULT ");
        try sb.append(allocator, dv);
    }
    if (col.on_update) {
        try sb.append(allocator, " ON UPDATE CURRENT_TIMESTAMP");
    }
    if (col.primary_key) {
        try sb.append(allocator, " PRIMARY KEY");
    }
}

fn appendBacktickIdentList(allocator: std.mem.Allocator, sb: *SqlBuilder, cols: []const []const u8): !void {
    let i: usize = 0;
    while (i < cols.len) {
        if (i > 0) try sb.appendByte(allocator, ',');
        try sb.appendBacktickIdent(allocator, cols[i]);
        i += 1;
    }
}

// ============================================================================
// SQLite / Turso SQL DDL Generator
// ============================================================================

pub fn generateSqliteSql(allocator: std.mem.Allocator, st: JsonStatement): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);

    switch (st.kind) {
        .create_table => {
            try appendSqliteCreateTable(allocator, &sb, st.table_name, st);
        },
        .drop_table => {
            try sb.append(allocator, "DROP TABLE ");
            try sb.appendBacktickIdent(allocator, st.table_name);
            try sb.appendByte(allocator, ';');
        },
        .rename_table => {
            try sb.append(allocator, "ALTER TABLE ");
            try sb.appendBacktickIdent(allocator, st.table_name_from);
            try sb.append(allocator, " RENAME TO ");
            try sb.appendBacktickIdent(allocator, st.table_name_to);
            try sb.appendByte(allocator, ';');
        },
        .alter_table_add_column => {
            try sb.append(allocator, "ALTER TABLE ");
            try sb.appendBacktickIdent(allocator, st.table_name);
            try sb.append(allocator, " ADD ");
            try appendSqliteColumnDef(allocator, &sb, st.column);
            try sb.appendByte(allocator, ';');
        },
        .alter_table_drop_column => {
            try sb.append(allocator, "ALTER TABLE ");
            try sb.appendBacktickIdent(allocator, st.table_name);
            try sb.append(allocator, " DROP COLUMN ");
            try sb.appendBacktickIdent(allocator, st.column.name);
            try sb.appendByte(allocator, ';');
        },
        .alter_table_rename_column => {
            try sb.append(allocator, "ALTER TABLE ");
            try sb.appendBacktickIdent(allocator, st.table_name);
            try sb.append(allocator, " RENAME COLUMN ");
            try sb.appendBacktickIdent(allocator, st.old_name);
            try sb.append(allocator, " TO ");
            try sb.appendBacktickIdent(allocator, st.new_name);
            try sb.appendByte(allocator, ';');
        },
        .create_index => {
            try sb.append(allocator, if (st.is_unique) "CREATE UNIQUE INDEX " else "CREATE INDEX ");
            try sb.appendBacktickIdent(allocator, st.name);
            try sb.append(allocator, " ON ");
            try sb.appendBacktickIdent(allocator, st.table_name);
            try sb.append(allocator, " (");
            try appendBacktickIdentList(allocator, &sb, st.col_names.items);
            try sb.appendByte(allocator, ')');
            if (w := st.where_clause) {
                try sb.append(allocator, " WHERE ");
                try sb.append(allocator, w);
            }
            try sb.appendByte(allocator, ';');
        },
        .drop_index => {
            try sb.append(allocator, "DROP INDEX ");
            try sb.appendBacktickIdent(allocator, st.name);
            try sb.appendByte(allocator, ';');
        },
        .create_view => {
            try sb.append(allocator, "CREATE VIEW ");
            try sb.appendBacktickIdent(allocator, st.name);
            try sb.append(allocator, " AS ");
            try sb.append(allocator, st.definition);
            try sb.appendByte(allocator, ';');
        },
        .drop_view => {
            try sb.append(allocator, "DROP VIEW ");
            try sb.appendBacktickIdent(allocator, st.name);
            try sb.appendByte(allocator, ';');
        },
        else => {},
    }

    return try sb.toOwnedSlice(allocator);
}

fn appendSqliteCreateTable(
    allocator: std.mem.Allocator,
    sb: *SqlBuilder,
    target_name: []const u8,
    st: JsonStatement,
): !void {
    try sb.append(allocator, "CREATE TABLE ");
    try sb.appendBacktickIdent(allocator, target_name);
    try sb.append(allocator, " (\n");
    let item_count: usize = 0;
    for (col of st.columns.items) {
        if (item_count > 0) try sb.append(allocator, ",\n");
        try sb.appendByte(allocator, '\t');
        try appendSqliteColumnDef(allocator, sb, col);
        item_count += 1;
    }
    for (pk of st.composite_pks.items) {
        if (item_count > 0) try sb.append(allocator, ",\n");
        try sb.append(allocator, "\tPRIMARY KEY(");
        try appendBacktickIdentList(allocator, sb, pk.columns.items);
        try sb.appendByte(allocator, ')');
        item_count += 1;
    }
    for (fk of st.foreign_keys.items) {
        if (item_count > 0) try sb.append(allocator, ",\n");
        try sb.append(allocator, "\tFOREIGN KEY (");
        try appendBacktickIdentList(allocator, sb, fk.columns_from.items);
        try sb.append(allocator, ") REFERENCES ");
        try sb.appendBacktickIdent(allocator, fk.table_to);
        try sb.appendByte(allocator, '(');
        try appendBacktickIdentList(allocator, sb, fk.columns_to.items);
        try sb.appendByte(allocator, ')');
        if (ou := fk.on_update) {
            try sb.append(allocator, " ON UPDATE ");
            try sb.append(allocator, ou);
        }
        if (od := fk.on_delete) {
            try sb.append(allocator, " ON DELETE ");
            try sb.append(allocator, od);
        }
        item_count += 1;
    }
    for (chk of st.checks.items) {
        if (item_count > 0) try sb.append(allocator, ",\n");
        try sb.append(allocator, "\tCONSTRAINT ");
        try sb.appendBacktickIdent(allocator, chk.name);
        try sb.append(allocator, " CHECK(");
        try sb.append(allocator, chk.value);
        try sb.appendByte(allocator, ')');
        item_count += 1;
    }
    try sb.append(allocator, "\n);");
}

fn appendSqliteColumnDef(allocator: std.mem.Allocator, sb: *SqlBuilder, col: StmtColumnDef): !void {
    try sb.appendBacktickIdent(allocator, col.name);
    try sb.appendByte(allocator, ' ');
    try sb.append(allocator, col.col_type);
    if (col.primary_key) {
        try sb.append(allocator, " PRIMARY KEY");
        if (col.autoincrement) {
            try sb.append(allocator, " AUTOINCREMENT");
        }
    }
    if (gen := col.generated_expr) {
        try sb.append(allocator, " GENERATED ALWAYS AS (");
        try sb.append(allocator, gen);
        try sb.append(allocator, ") ");
        try sb.append(allocator, col.generated_type);
    }
    if (dv := col.default_val) {
        try sb.append(allocator, " DEFAULT ");
        try sb.append(allocator, dv);
    }
    if (col.not_null and !col.primary_key) {
        try sb.append(allocator, " NOT NULL");
    }
}

/// Emits the full 5-statement SQLite safe table recreation sequence.
fn emitSqliteRecreateStatements(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged([]u8),
    st: JsonStatement,
): !void {
    const tmp_name = try std.fmt.allocPrint(allocator, "__new_{s}", .{st.table_name});
    defer { unsafe { allocator.free(tmp_name); } }

    try out.append(allocator, try unsafe { allocator.dupe(u8, "PRAGMA foreign_keys=OFF;") });

    // CREATE TABLE `__new_<table>` (...)
    {
        let sb = SqlBuilder.init();
        errdefer sb.deinit(allocator);
        try appendSqliteCreateTable(allocator, &sb, tmp_name, st);
        try out.append(allocator, try sb.toOwnedSlice(allocator));
    }

    // INSERT INTO `__new_<table>` (cols...) SELECT cols... FROM `<table>`;
    if (st.col_names.items.len > 0) {
        let sb = SqlBuilder.init();
        errdefer sb.deinit(allocator);
        try sb.append(allocator, "INSERT INTO ");
        try sb.appendBacktickIdent(allocator, tmp_name);
        try sb.appendByte(allocator, '(');
        try appendBacktickIdentList(allocator, &sb, st.col_names.items);
        try sb.append(allocator, ") SELECT ");
        try appendBacktickIdentList(allocator, &sb, st.col_names.items);
        try sb.append(allocator, " FROM ");
        try sb.appendBacktickIdent(allocator, st.table_name);
        try sb.appendByte(allocator, ';');
        try out.append(allocator, try sb.toOwnedSlice(allocator));
    }

    // DROP TABLE `<table>`;
    {
        let sb = SqlBuilder.init();
        errdefer sb.deinit(allocator);
        try sb.append(allocator, "DROP TABLE ");
        try sb.appendBacktickIdent(allocator, st.table_name);
        try sb.appendByte(allocator, ';');
        try out.append(allocator, try sb.toOwnedSlice(allocator));
    }

    // ALTER TABLE `__new_<table>` RENAME TO `<table>`;
    {
        let sb = SqlBuilder.init();
        errdefer sb.deinit(allocator);
        try sb.append(allocator, "ALTER TABLE ");
        try sb.appendBacktickIdent(allocator, tmp_name);
        try sb.append(allocator, " RENAME TO ");
        try sb.appendBacktickIdent(allocator, st.table_name);
        try sb.appendByte(allocator, ';');
        try out.append(allocator, try sb.toOwnedSlice(allocator));
    }

    try out.append(allocator, try unsafe { allocator.dupe(u8, "PRAGMA foreign_keys=ON;") });
}

// ============================================================================
// SingleStore SQL DDL Generator
// ============================================================================

pub fn generateSingleStoreSql(allocator: std.mem.Allocator, st: JsonStatement): ![]u8 {
    // SingleStore shares MySQL's backtick syntax for CREATE/ALTER/DROP TABLE & INDEX
    return try generateMysqlSql(allocator, st);
}
