// Schema Diff Report Generator (Markdown / JSON / Plaintext) and
// Foreign-Key Dependency Topological Table Sorter (Kahn's Algorithm).
const std = @import("std");
import { ManagedVec } from "cap:col";
import {
    Dialect,
    SqlBuilder,
} from "./types.cp";
import { PgSchema } from "./pg_schema.cp";
import { MysqlSchema } from "./mysql_schema.cp";
import { SqliteSchema } from "./sqlite_schema.cp";
import { JsonStatement, JsonStatementKind } from "./json_statements.cp";

// ============================================================================
// Migration Impact Score & Diff Summary Metrics
// ============================================================================

pub enum ImpactLevel {
    none,
    low,
    medium,
    high,
    critical,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .none => "NONE",
            .low => "LOW",
            .medium => "MEDIUM",
            .high => "HIGH",
            .critical => "CRITICAL",
        };
    }
}

pub struct DiffReportStats {
    pub total_statements: usize = 0,
    pub tables_created: usize = 0,
    pub tables_dropped: usize = 0,
    pub tables_renamed: usize = 0,
    pub columns_added: usize = 0,
    pub columns_dropped: usize = 0,
    pub columns_altered: usize = 0,
    pub indexes_changed: usize = 0,
    pub constraints_changed: usize = 0,
    pub views_changed: usize = 0,
    pub enums_changed: usize = 0,
    pub destructive_count: usize = 0,
    pub impact: ImpactLevel = .none,
}

/// Computes aggregate diff metrics and overall migration impact level.
pub fn computeDiffReportStats(stmts: []const JsonStatement): DiffReportStats {
    let stats = DiffReportStats{};
    stats.total_statements = stmts.len;

    for (st of stmts) {
        if (st.isDestructive()) stats.destructive_count += 1;
        switch (st.kind) {
            .create_table => stats.tables_created += 1,
            .drop_table => stats.tables_dropped += 1,
            .rename_table => stats.tables_renamed += 1,
            .alter_table_add_column => stats.columns_added += 1,
            .alter_table_drop_column => stats.columns_dropped += 1,
            .alter_table_rename_column,
            .alter_table_alter_column_set_type,
            .alter_table_alter_column_set_notnull,
            .alter_table_alter_column_drop_notnull,
            .alter_table_alter_column_set_default,
            .alter_table_alter_column_drop_default,
            .alter_table_modify_column,
            .sqlite_recreate_table,
            => stats.columns_altered += 1,
            .create_index, .drop_index => stats.indexes_changed += 1,
            .create_fk, .drop_fk, .create_pk, .drop_pk, .create_unique, .drop_unique, .create_check, .drop_check => stats.constraints_changed += 1,
            .create_view, .drop_view, .rename_view => stats.views_changed += 1,
            .create_type_enum, .drop_type_enum, .rename_type_enum, .alter_type_add_value, .alter_type_drop_value => stats.enums_changed += 1,
            else => {},
        }
    }

    if (stats.total_statements == 0) {
        stats.impact = .none;
    } else if (stats.tables_dropped > 0 or stats.columns_dropped > 0) {
        stats.impact = .critical;
    } else if (stats.destructive_count > 0 or stats.columns_altered > 0) {
        stats.impact = .high;
    } else if (stats.constraints_changed > 0 or stats.tables_renamed > 0) {
        stats.impact = .medium;
    } else {
        stats.impact = .low;
    }

    return stats;
}

/// Renders a Markdown changelog report for a list of `JsonStatement` operations.
pub fn renderDiffMarkdownReport(
    allocator: std.mem.Allocator,
    dialect: Dialect,
    stmts: []const JsonStatement,
): ![]u8 {
    const stats = computeDiffReportStats(stmts);
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);

    try sb.append(allocator, "# Drizzle Migration Diff Report (");
    try sb.append(allocator, dialect.asStr());
    try sb.append(allocator, ")\n\n");
    try sb.append(allocator, "- **Impact Level**: ");
    try sb.append(allocator, stats.impact.asStr());
    try sb.append(allocator, "\n- **Total Statements**: ");
    try sb.appendUsize(allocator, stats.total_statements);
    try sb.append(allocator, "\n- **Destructive Operations**: ");
    try sb.appendUsize(allocator, stats.destructive_count);
    try sb.append(allocator, "\n- **Tables**: +");
    try sb.appendUsize(allocator, stats.tables_created);
    try sb.append(allocator, " / -");
    try sb.appendUsize(allocator, stats.tables_dropped);
    try sb.append(allocator, " / ~");
    try sb.appendUsize(allocator, stats.tables_renamed);
    try sb.append(allocator, "\n- **Columns**: +");
    try sb.appendUsize(allocator, stats.columns_added);
    try sb.append(allocator, " / -");
    try sb.appendUsize(allocator, stats.columns_dropped);
    try sb.append(allocator, " / ~");
    try sb.appendUsize(allocator, stats.columns_altered);
    try sb.append(allocator, "\n\n## Operations\n\n");

    if (stmts.len == 0) {
        try sb.append(allocator, "_No schema changes detected._\n");
    } else {
        let i: usize = 0;
        while (i < stmts.len) {
            const st = stmts[i];
            try sb.appendUsize(allocator, i + 1);
            try sb.append(allocator, ". `");
            try sb.append(allocator, st.kind.asStr());
            try sb.appendByte(allocator, '`');
            if (st.table_name.len > 0) {
                try sb.append(allocator, " on `");
                try sb.append(allocator, st.table_name);
                try sb.appendByte(allocator, '`');
            } else if (st.name.len > 0) {
                try sb.append(allocator, " `");
                try sb.append(allocator, st.name);
                try sb.appendByte(allocator, '`');
            }
            if (st.isDestructive()) {
                try sb.append(allocator, " **[DESTRUCTIVE]**");
            }
            try sb.appendByte(allocator, '\n');
            i += 1;
        }
    }

    return try sb.toOwnedSlice(allocator);
}

// ============================================================================
// Foreign-Key Topological Table Orderer (Kahn's Algorithm)
// ============================================================================

/// Returns table names of a `PgSchema` in safe topological creation order
/// (referenced parent tables appear before child tables that hold foreign keys to them).
pub fn topologicalSortPgTables(
    allocator: std.mem.Allocator,
    schema: PgSchema,
): !ManagedVec<[]const u8> {
    const n = schema.tables.items.len;
    let result = ManagedVec<[]const u8>.init(allocator);
    errdefer result.deinit();
    if (n == 0) return result;

    let in_degree = try unsafe { allocator.alloc(usize, n) };
    defer { unsafe { allocator.free(in_degree); } }
    @memset(in_degree, 0);

    // Count how many distinct in-schema parent tables each table references
    let i: usize = 0;
    while (i < n) {
        const t = schema.tables.items[i];
        for (fk of t.foreign_keys.items) {
            if (std.mem.eql(u8, fk.table_to, t.name)) continue; // self-reference
            if (findPgTableIdx(schema, fk.table_to) != null) {
                in_degree[i] += 1;
            }
        }
        i += 1;
    }

    let visited = try unsafe { allocator.alloc(bool, n) };
    defer { unsafe { allocator.free(visited); } }
    @memset(visited, false);

    let step: usize = 0;
    while (step < n) {
        let picked: usize? = null;
        let k: usize = 0;
        while (k < n) {
            if (!visited[k] and in_degree[k] == 0) {
                picked = k;
                break;
            }
            k += 1;
        }
        // Cycle fallback: pick first unvisited table
        if (picked == null) {
            k = 0;
            while (k < n) {
                if (!visited[k]) {
                    picked = k;
                    break;
                }
                k += 1;
            }
        }
        const cur_idx = picked.?;
        visited[cur_idx] = true;
        const cur_name = schema.tables.items[cur_idx].name;
        try result.push(cur_name);

        // Decrement in_degree of children referencing cur_name
        let c: usize = 0;
        while (c < n) {
            if (!visited[c]) {
                for (fk of schema.tables.items[c].foreign_keys.items) {
                    if (std.mem.eql(u8, fk.table_to, cur_name) and !std.mem.eql(u8, fk.table_from, cur_name)) {
                        if (in_degree[c] > 0) in_degree[c] -= 1;
                    }
                }
            }
            c += 1;
        }
        step += 1;
    }

    return result;
}

fn findPgTableIdx(schema: PgSchema, name: []const u8): usize? {
    let i: usize = 0;
    while (i < schema.tables.items.len) {
        if (std.mem.eql(u8, schema.tables.items[i].name, name)) return i;
        i += 1;
    }
    return null;
}
