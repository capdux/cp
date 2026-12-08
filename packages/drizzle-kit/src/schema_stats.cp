// Schema Analytics, Health Audits (unindexed FKs, missing PKs),
// and Mermaid ER Diagram Generators for PostgreSQL, MySQL, and SQLite.
const std = @import("std");
import { SqlBuilder } from "./types.cp";
import { PgSchema, PgTable } from "./pg_schema.cp";
import { MysqlSchema } from "./mysql_schema.cp";
import { SqliteSchema } from "./sqlite_schema.cp";

pub struct SchemaSummary {
    pub table_count: usize = 0,
    pub column_count: usize = 0,
    pub index_count: usize = 0,
    pub foreign_key_count: usize = 0,
    pub unique_constraint_count: usize = 0,
    pub check_constraint_count: usize = 0,
    pub view_count: usize = 0,
    pub enum_count: usize = 0,
    pub sequence_count: usize = 0,
    pub policy_count: usize = 0,
    pub rls_enabled_tables: usize = 0,
}

pub fn computePgSchemaSummary(schema: PgSchema): SchemaSummary {
    let s = SchemaSummary{
        .table_count = schema.tables.items.len,
        .view_count = schema.views.items.len,
        .enum_count = schema.enums.items.len,
        .sequence_count = schema.sequences.items.len,
    };
    for (t of schema.tables.items) {
        s.column_count += t.columns.items.len;
        s.index_count += t.indexes.items.len;
        s.foreign_key_count += t.foreign_keys.items.len;
        s.unique_constraint_count += t.unique_constraints.items.len;
        s.check_constraint_count += t.check_constraints.items.len;
        s.policy_count += t.policies.items.len;
        if (t.is_rls_enabled) s.rls_enabled_tables += 1;
    }
    return s;
}

pub fn computeMysqlSchemaSummary(schema: MysqlSchema): SchemaSummary {
    let s = SchemaSummary{
        .table_count = schema.tables.items.len,
        .view_count = schema.views.items.len,
    };
    for (t of schema.tables.items) {
        s.column_count += t.columns.items.len;
        s.index_count += t.indexes.items.len;
        s.foreign_key_count += t.foreign_keys.items.len;
        s.unique_constraint_count += t.unique_constraints.items.len;
        s.check_constraint_count += t.check_constraints.items.len;
    }
    return s;
}

pub fn computeSqliteSchemaSummary(schema: SqliteSchema): SchemaSummary {
    let s = SchemaSummary{
        .table_count = schema.tables.items.len,
        .view_count = schema.views.items.len,
    };
    for (t of schema.tables.items) {
        s.column_count += t.columns.items.len;
        s.index_count += t.indexes.items.len;
        s.foreign_key_count += t.foreign_keys.items.len;
        s.unique_constraint_count += t.unique_constraints.items.len;
        s.check_constraint_count += t.check_constraints.items.len;
    }
    return s;
}

/// Finds PostgreSQL tables that have neither an inline `primary_key` column nor a `composite_primary_keys` entry.
pub fn findPgTablesWithoutPrimaryKey(
    allocator: std.mem.Allocator,
    schema: PgSchema,
): !std.ArrayListUnmanaged([]const u8) {
    let out = std.ArrayListUnmanaged([]const u8).empty;
    errdefer out.deinit(allocator);
    for (t of schema.tables.items) {
        if (t.composite_primary_keys.items.len > 0) continue;
        let has_pk = false;
        for (c of t.columns.items) {
            if (c.primary_key) {
                has_pk = true;
                break;
            }
        }
        if (!has_pk) try out.append(allocator, t.name);
    }
    return out;
}

/// Finds PostgreSQL foreign keys whose leading source column is not covered by any index or PK.
pub fn findPgUnindexedForeignKeys(
    allocator: std.mem.Allocator,
    schema: PgSchema,
): !std.ArrayListUnmanaged([]const u8) {
    let out = std.ArrayListUnmanaged([]const u8).empty;
    errdefer out.deinit(allocator);
    for (t of schema.tables.items) {
        for (fk of t.foreign_keys.items) {
            if (fk.columns_from.items.len == 0) continue;
            const lead_col = fk.columns_from.items[0];
            let covered = false;
            if (col := t.findColumn(lead_col)) {
                if (col.primary_key) covered = true;
            }
            if (!covered) {
                for (idx of t.indexes.items) {
                    if (idx.columns.items.len > 0 and std.mem.eql(u8, idx.columns.items[0].expression, lead_col)) {
                        covered = true;
                        break;
                    }
                }
            }
            if (!covered) {
                for (uq of t.unique_constraints.items) {
                    if (uq.columns.items.len > 0 and std.mem.eql(u8, uq.columns.items[0], lead_col)) {
                        covered = true;
                        break;
                    }
                }
            }
            if (!covered) try out.append(allocator, fk.name);
        }
    }
    return out;
}

/// Generates a Mermaid `erDiagram` visualizing all tables, columns, and foreign key relationships
/// in a `PgSchema`.
pub fn pgSchemaToMermaidEr(allocator: std.mem.Allocator, schema: PgSchema): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, "erDiagram\n");

    for (t of schema.tables.items) {
        try sb.append(allocator, "    ");
        try sb.append(allocator, t.name);
        try sb.append(allocator, " {\n");
        for (col of t.columns.items) {
            try sb.append(allocator, "        ");
            try sb.append(allocator, sanitizeMermaidType(col.col_type));
            try sb.appendByte(allocator, ' ');
            try sb.append(allocator, col.name);
            if (col.primary_key) try sb.append(allocator, " PK");
            try sb.appendByte(allocator, '\n');
        }
        try sb.append(allocator, "    }\n");
    }

    for (t of schema.tables.items) {
        for (fk of t.foreign_keys.items) {
            try sb.append(allocator, "    ");
            try sb.append(allocator, fk.table_to);
            try sb.append(allocator, " ||--o{ ");
            try sb.append(allocator, fk.table_from);
            try sb.append(allocator, " : ");
            try sb.append(allocator, fk.name);
            try sb.appendByte(allocator, '\n');
        }
    }

    return try sb.toOwnedSlice(allocator);
}

fn sanitizeMermaidType(raw: []const u8): []const u8 {
    if (std.mem.indexOfScalar(u8, raw, ' ') != null) return "custom";
    if (std.mem.indexOfScalar(u8, raw, '(') != null) {
        const lp = std.mem.indexOfScalar(u8, raw, '(').?;
        return raw[0..lp];
    }
    return raw;
}
