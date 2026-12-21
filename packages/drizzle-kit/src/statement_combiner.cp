// DDL Statement Combiner, Phase Sorter, and Destructive Change Analyzer.
// Combines multiple ALTER TABLE clauses on the same table where supported (PostgreSQL/MySQL),
// sorts statements by safe dependency phase, and extracts data-loss warnings for `push`.
// Ported from drizzle-kit@0.31.11 (src/statementCombiner.ts, src/cli/commands/*PushUtils.ts).
const std = @import("std");
import {
    Dialect,
    SqlBuilder,
    eqlIgnoreCase,
    startsWithIgnoreCase,
    trimSpaces,
} from "./types.cp";
import {
    JsonStatement,
    JsonStatementKind,
} from "./json_statements.cp";
import { generateStatementSql } from "./sql_generator.cp";
import { isPgTypeChangeLossy } from "./pg_serializer.cp";

// ============================================================================
// Destructive Warning & Push Safety Analysis
// ============================================================================

pub enum WarningKind {
    drop_table,
    drop_column,
    drop_schema,
    drop_enum,
    drop_enum_value,
    drop_sequence,
    drop_view,
    type_narrowing,
    not_null_without_default,
    table_recreation,
    unique_constraint_added,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .drop_table => "drop_table",
            .drop_column => "drop_column",
            .drop_schema => "drop_schema",
            .drop_enum => "drop_enum",
            .drop_enum_value => "drop_enum_value",
            .drop_sequence => "drop_sequence",
            .drop_view => "drop_view",
            .type_narrowing => "type_narrowing",
            .not_null_without_default => "not_null_without_default",
            .table_recreation => "table_recreation",
            .unique_constraint_added => "unique_constraint_added",
        };
    }
}

pub struct DataLossWarning {
    pub kind: WarningKind = .drop_table,
    pub target: []const u8 = "",
    pub message: []u8 = &.{},

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.message.len > 0) unsafe { allocator.free(_.message); }
    }
}

pub struct PushSafetyReport {
    pub has_data_loss: bool = false,
    pub warnings: std.ArrayListUnmanaged(DataLossWarning) = std.ArrayListUnmanaged(DataLossWarning).empty,

    pub static fn init(): PushSafetyReport {
        return PushSafetyReport{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (*w of _.warnings.items) {
            w.deinit(allocator);
        }
        _.warnings.deinit(allocator);
    }

    pub fn warningCount(): usize {
        return _.warnings.items.len;
    }
}

/// Analyzes a list of `JsonStatement` operations for potential data loss or runtime failures
/// during `drizzle-kit push`.
pub fn analyzePushSafety(
    allocator: std.mem.Allocator,
    statements: []const JsonStatement,
): !PushSafetyReport {
    let report = PushSafetyReport.init();
    errdefer report.deinit(allocator);

    for (st of statements) {
        switch (st.kind) {
            .drop_table => {
                report.has_data_loss = true;
                try report.warnings.append(allocator, DataLossWarning{
                    .kind = .drop_table,
                    .target = st.table_name,
                    .message = try std.fmt.allocPrint(
                        allocator,
                        "You're about to delete '{s}' table with all its data",
                        .{st.table_name},
                    ),
                });
            },
            .alter_table_drop_column => {
                report.has_data_loss = true;
                try report.warnings.append(allocator, DataLossWarning{
                    .kind = .drop_column,
                    .target = st.column.name,
                    .message = try std.fmt.allocPrint(
                        allocator,
                        "You're about to delete '{s}' column in '{s}' table",
                        .{ st.column.name, st.table_name },
                    ),
                });
            },
            .drop_schema => {
                report.has_data_loss = true;
                try report.warnings.append(allocator, DataLossWarning{
                    .kind = .drop_schema,
                    .target = st.name,
                    .message = try std.fmt.allocPrint(
                        allocator,
                        "You're about to drop schema '{s}' and all contained objects",
                        .{st.name},
                    ),
                });
            },
            .drop_type_enum => {
                report.has_data_loss = true;
                try report.warnings.append(allocator, DataLossWarning{
                    .kind = .drop_enum,
                    .target = st.name,
                    .message = try std.fmt.allocPrint(
                        allocator,
                        "You're about to drop enum type '{s}'",
                        .{st.name},
                    ),
                });
            },
            .alter_type_drop_value => {
                report.has_data_loss = true;
                try report.warnings.append(allocator, DataLossWarning{
                    .kind = .drop_enum_value,
                    .target = st.old_name,
                    .message = try std.fmt.allocPrint(
                        allocator,
                        "You're about to remove value '{s}' from enum '{s}'",
                        .{ st.old_name, st.name },
                    ),
                });
            },
            .drop_sequence => {
                report.has_data_loss = true;
                try report.warnings.append(allocator, DataLossWarning{
                    .kind = .drop_sequence,
                    .target = st.name,
                    .message = try std.fmt.allocPrint(
                        allocator,
                        "You're about to drop sequence '{s}'",
                        .{st.name},
                    ),
                });
            },
            .drop_view => {
                try report.warnings.append(allocator, DataLossWarning{
                    .kind = .drop_view,
                    .target = st.name,
                    .message = try std.fmt.allocPrint(
                        allocator,
                        "You're about to drop view '{s}'",
                        .{st.name},
                    ),
                });
            },
            .alter_table_alter_column_set_type => {
                if (isPgTypeChangeLossy(st.old_type, st.new_type)) {
                    report.has_data_loss = true;
                    try report.warnings.append(allocator, DataLossWarning{
                        .kind = .type_narrowing,
                        .target = st.column.name,
                        .message = try std.fmt.allocPrint(
                            allocator,
                            "Column '{s}.{s}' type change from '{s}' to '{s}' may truncate or fail on existing data",
                            .{ st.table_name, st.column.name, st.old_type, st.new_type },
                        ),
                    });
                }
            },
            .alter_table_add_column => {
                if (st.column.not_null and st.column.default_val == null and !st.column.primary_key) {
                    try report.warnings.append(allocator, DataLossWarning{
                        .kind = .not_null_without_default,
                        .target = st.column.name,
                        .message = try std.fmt.allocPrint(
                            allocator,
                            "Adding NOT NULL column '{s}' to '{s}' without a DEFAULT will fail if the table is non-empty",
                            .{ st.column.name, st.table_name },
                        ),
                    });
                }
            },
            .sqlite_recreate_table => {
                try report.warnings.append(allocator, DataLossWarning{
                    .kind = .table_recreation,
                    .target = st.table_name,
                    .message = try std.fmt.allocPrint(
                        allocator,
                        "Table '{s}' will be recreated via temporary table '__new_{s}'",
                        .{ st.table_name, st.table_name },
                    ),
                });
            },
            .create_unique => {
                try report.warnings.append(allocator, DataLossWarning{
                    .kind = .unique_constraint_added,
                    .target = st.name,
                    .message = try std.fmt.allocPrint(
                        allocator,
                        "Adding unique constraint '{s}' on '{s}' will fail if duplicate rows exist",
                        .{ st.name, st.table_name },
                    ),
                });
            },
            else => {},
        }
    }

    return report;
}

// ============================================================================
// Stable Phase-Based Statement Ordering
// ============================================================================

/// Returns a new index permutation sorting `statements` by `JsonStatementKind.executionPhase()`,
/// preserving relative order within each phase (insertion sort for stability).
pub fn sortStatementIndicesByPhase(
    allocator: std.mem.Allocator,
    statements: []const JsonStatement,
): ![]usize {
    let indices = try unsafe { allocator.alloc(usize, statements.len) };
    let i: usize = 0;
    while (i < statements.len) {
        indices[i] = i;
        i += 1;
    }

    // Stable insertion sort by executionPhase()
    let k: usize = 1;
    while (k < indices.len) {
        const key_idx = indices[k];
        const key_phase = statements[key_idx].kind.executionPhase();
        let j: usize = k;
        while (j > 0 and statements[indices[j - 1]].kind.executionPhase() > key_phase) {
            indices[j] = indices[j - 1];
            j -= 1;
        }
        indices[j] = key_idx;
        k += 1;
    }

    return indices;
}

// ============================================================================
// Compound ALTER TABLE Combiner (PostgreSQL & MySQL)
// ============================================================================

/// Combines consecutive `ALTER TABLE <target> <action>;` SQL statements that share
/// the exact same `ALTER TABLE <target>` prefix into a single multi-clause `ALTER TABLE`
/// statement when the dialect supports compound ALTER TABLE (PostgreSQL, MySQL, SingleStore).
pub fn combineAlterTableSql(
    allocator: std.mem.Allocator,
    dialect: Dialect,
    sql_statements: []const []const u8,
): !std.ArrayListUnmanaged([]u8) {
    let out = std.ArrayListUnmanaged([]u8).empty;
    errdefer {
        for (s of out.items) unsafe { allocator.free(s); }
        out.deinit(allocator);
    }

    // SQLite does not support multiple actions in a single ALTER TABLE statement
    if (dialect == .sqlite or dialect == .turso) {
        for (stmt of sql_statements) {
            try out.append(allocator, try unsafe { allocator.dupe(u8, stmt) });
        }
        return out;
    }

    let i: usize = 0;
    while (i < sql_statements.len) {
        const cur = trimSpaces(sql_statements[i]);
        if (parsed_cur := parseAlterTablePrefix(cur)) {
            if (!isCombinableAlterClause(parsed_cur.clause)) {
                try out.append(allocator, try unsafe { allocator.dupe(u8, cur) });
                i += 1;
                continue;
            }
            let sb = SqlBuilder.init();
            errdefer sb.deinit(allocator);
            try sb.append(allocator, "ALTER TABLE ");
            try sb.append(allocator, parsed_cur.target);
            try sb.appendByte(allocator, ' ');
            try sb.append(allocator, parsed_cur.clause);

            let j: usize = i + 1;
            while (j < sql_statements.len) {
                const next = trimSpaces(sql_statements[j]);
                if (parsed_next := parseAlterTablePrefix(next)) {
                    if (std.mem.eql(u8, parsed_cur.target, parsed_next.target) and
                        isCombinableAlterClause(parsed_next.clause))
                    {
                        try sb.append(allocator, ", ");
                        try sb.append(allocator, parsed_next.clause);
                        j += 1;
                        continue;
                    }
                }
                break;
            }
            try sb.appendByte(allocator, ';');
            try out.append(allocator, try sb.toOwnedSlice(allocator));
            i = j;
        } else {
            try out.append(allocator, try unsafe { allocator.dupe(u8, cur) });
            i += 1;
        }
    }

    return out;
}

pub struct ParsedAlterTable {
    pub target: []const u8,
    pub clause: []const u8,
}

/// Parses `ALTER TABLE <target> <clause>;` into `target` and `clause` (without trailing `;`).
pub fn parseAlterTablePrefix(sql: []const u8): ParsedAlterTable? {
    const t = trimSpaces(sql);
    if (!startsWithIgnoreCase(t, "ALTER TABLE ")) return null;
    const after = trimSpaces(t["ALTER TABLE ".len..]);
    if (after.len == 0) return null;

    // Scan target identifier (handles `"schema"."table"`, `"table"`, `` `table` ``, or bare ident)
    let pos: usize = 0;
    let in_quote: u8 = 0;
    while (pos < after.len) {
        const c = after[pos];
        if (in_quote != 0) {
            if (c == in_quote) in_quote = 0;
        } else {
            if (c == '"' or c == '`') {
                in_quote = c;
            } else if (c == ' ' or c == '\t' or c == '\n') {
                break;
            }
        }
        pos += 1;
    }
    if (pos == 0 or pos >= after.len) return null;
    const target = after[0..pos];
    let clause = trimSpaces(after[pos..]);
    if (clause.len == 0) return null;
    if (clause[clause.len - 1] == ';') {
        clause = trimSpaces(clause[0 .. clause.len - 1]);
    }
    if (clause.len == 0) return null;
    return ParsedAlterTable{
        .target = target,
        .clause = clause,
    };
}

fn isCombinableAlterClause(clause: []const u8): bool {
    // RENAME TABLE / RENAME COLUMN / SET SCHEMA / ENABLE ROW LEVEL SECURITY are not combined
    if (startsWithIgnoreCase(clause, "RENAME ")) return false;
    if (startsWithIgnoreCase(clause, "SET SCHEMA ")) return false;
    if (startsWithIgnoreCase(clause, "ENABLE ROW LEVEL")) return false;
    if (startsWithIgnoreCase(clause, "DISABLE ROW LEVEL")) return false;
    return startsWithIgnoreCase(clause, "ADD ") or
        startsWithIgnoreCase(clause, "DROP ") or
        startsWithIgnoreCase(clause, "ALTER COLUMN ") or
        startsWithIgnoreCase(clause, "MODIFY COLUMN ");
}

/// Runs the full optimization pipeline: phase-sort `JsonStatement`s, generate SQL,
/// deduplicate identical consecutive statements, and optionally combine ALTER TABLE clauses.
pub fn optimizeAndGenerateSql(
    allocator: std.mem.Allocator,
    dialect: Dialect,
    statements: []const JsonStatement,
    combine_alters: bool,
): !std.ArrayListUnmanaged([]u8) {
    const order = try sortStatementIndicesByPhase(allocator, statements);
    defer { unsafe { allocator.free(order); } }

    let raw_sql = std.ArrayListUnmanaged([]u8).empty;
    defer {
        for (s of raw_sql.items) unsafe { allocator.free(s); }
        raw_sql.deinit(allocator);
    }

    for (idx of order) {
        const st = statements[idx];
        const sql = try generateStatementSql(allocator, st);
        if (sql.len == 0) {
            unsafe { allocator.free(sql); }
            continue;
        }
        // Deduplicate identical consecutive SQL strings
        if (raw_sql.items.len > 0 and std.mem.eql(u8, raw_sql.items[raw_sql.items.len - 1], sql)) {
            unsafe { allocator.free(sql); }
            continue;
        }
        try raw_sql.append(allocator, sql);
    }

    if (combine_alters) {
        return try combineAlterTableSql(allocator, dialect, raw_sql.items);
    }

    let out = std.ArrayListUnmanaged([]u8).empty;
    errdefer {
        for (s of out.items) unsafe { allocator.free(s); }
        out.deinit(allocator);
    }
    for (s of raw_sql.items) {
        try out.append(allocator, try unsafe { allocator.dupe(u8, s) });
    }
    return out;
}
