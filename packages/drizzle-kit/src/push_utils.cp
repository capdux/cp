// Dialect-specific `drizzle-kit push` utilities: statement filtering, data-loss
// assessment, table-empty checks, truncation detection, and confirmation plan rendering.
// Ported from drizzle-kit@0.31.11 (src/cli/commands/pgPushUtils.ts, mysqlPushUtils.ts,
// sqlitePushUtils.ts, singlestorePushUtils.ts).
const std = @import("std");
import { ManagedVec } from "cap:col";
import {
    Dialect,
    SqlBuilder,
    eqlIgnoreCase,
    startsWithIgnoreCase,
} from "./types.cp";
import {
    JsonStatement,
    JsonStatementKind,
} from "./json_statements.cp";
import { generateStatementSql } from "./sql_generator.cp";
import { analyzePushSafety, WarningKind } from "./statement_combiner.cp";

// ============================================================================
// Push Hint & Execution Plan Models
// ============================================================================

pub enum PushHintSeverity {
    info,
    warning,
    danger,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .info => "INFO",
            .warning => "WARNING",
            .danger => "DANGER",
        };
    }
}

pub struct PushHint {
    pub severity: PushHintSeverity = .warning,
    pub table: []const u8 = "",
    pub column: []const u8 = "",
    pub statement_sql: []u8 = &.{},
    pub reason: []u8 = &.{},

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.statement_sql.len > 0) unsafe { allocator.free(_.statement_sql); }
        if (_.reason.len > 0) unsafe { allocator.free(_.reason); }
    }
}

pub struct PushPlan {
    pub dialect: Dialect = .postgresql,
    pub statements_to_execute: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.smp_allocator),
    pub hints: ManagedVec<PushHint> = ManagedVec<PushHint>.init(std.heap.smp_allocator),
    pub should_ask_for_approve: bool = false,
    pub has_data_loss: bool = false,
    pub tables_to_truncate: ManagedVec<[]const u8> = ManagedVec<[]const u8>.init(std.heap.smp_allocator),

    pub static fn init(dialect: Dialect): PushPlan {
        return PushPlan{ .dialect = dialect };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (s of _.statements_to_execute.items) unsafe { allocator.free(s); }
        _.statements_to_execute.deinit();
        for (*h of _.hints.items) h.deinit(allocator);
        _.hints.deinit();
        _.tables_to_truncate.deinit();
    }

    pub fn isEmpty(): bool {
        return _.statements_to_execute.items.len == 0;
    }

    /// Renders a formatted human-readable confirmation prompt for `drizzle-kit push`.
    pub fn formatConfirmationPrompt(allocator: std.mem.Allocator, verbose: bool): ![]u8 {
        let sb = SqlBuilder.init();
        errdefer sb.deinit(allocator);

        if (_.isEmpty()) {
            try sb.append(allocator, "[i] No changes detected");
            return try sb.toOwnedSlice(allocator);
        }

        if (_.hints.items.len > 0) {
            try sb.append(allocator, "Warning: Data-loss or destructive changes detected:\n");
            for (h of _.hints.items) {
                try sb.append(allocator, "  [");
                try sb.append(allocator, h.severity.asStr());
                try sb.append(allocator, "] ");
                try sb.append(allocator, h.reason);
                try sb.appendByte(allocator, '\n');
            }
        }

        if (verbose or _.should_ask_for_approve) {
            try sb.append(allocator, "\nStatements to execute (");
            try sb.appendUsize(allocator, _.statements_to_execute.items.len);
            try sb.append(allocator, "):\n");
            let i: usize = 0;
            while (i < _.statements_to_execute.items.len) {
                try sb.append(allocator, "  ");
                try sb.appendUsize(allocator, i + 1);
                try sb.append(allocator, ". ");
                try sb.append(allocator, _.statements_to_execute.items[i]);
                try sb.appendByte(allocator, '\n');
                i += 1;
            }
        }

        return try sb.toOwnedSlice(allocator);
    }
}

/// Row-count probe result for a table (supplied by caller or DB driver).
pub struct TableRowCount {
    pub schema: []const u8 = "",
    pub table: []const u8 = "",
    pub row_count: u64 = 0,
}

// ============================================================================
// Dialect-Specific Push Plan Builders
// ============================================================================

/// Builds a `PushPlan` for PostgreSQL, inspecting table row counts to flag NOT NULL
/// additions without default, unique constraint additions, and destructive drops.
pub fn buildPgPushPlan(
    allocator: std.mem.Allocator,
    statements: []const JsonStatement,
    row_counts: []const TableRowCount,
    strict: bool,
): !PushPlan {
    return try buildDialectPushPlan(allocator, .postgresql, statements, row_counts, strict);
}

/// Builds a `PushPlan` for MySQL.
pub fn buildMysqlPushPlan(
    allocator: std.mem.Allocator,
    statements: []const JsonStatement,
    row_counts: []const TableRowCount,
    strict: bool,
): !PushPlan {
    return try buildDialectPushPlan(allocator, .mysql, statements, row_counts, strict);
}

/// Builds a `PushPlan` for SQLite / Turso.
pub fn buildSqlitePushPlan(
    allocator: std.mem.Allocator,
    statements: []const JsonStatement,
    row_counts: []const TableRowCount,
    strict: bool,
): !PushPlan {
    return try buildDialectPushPlan(allocator, .sqlite, statements, row_counts, strict);
}

/// Builds a `PushPlan` for SingleStore.
pub fn buildSingleStorePushPlan(
    allocator: std.mem.Allocator,
    statements: []const JsonStatement,
    row_counts: []const TableRowCount,
    strict: bool,
): !PushPlan {
    return try buildDialectPushPlan(allocator, .singlestore, statements, row_counts, strict);
}

fn buildDialectPushPlan(
    allocator: std.mem.Allocator,
    dialect: Dialect,
    statements: []const JsonStatement,
    row_counts: []const TableRowCount,
    strict: bool,
): !PushPlan {
    let plan = PushPlan.init(dialect);
    plan.statements_to_execute.alloc = allocator;
    plan.hints.alloc = allocator;
    plan.tables_to_truncate.alloc = allocator;
    errdefer plan.deinit(allocator);
    plan.should_ask_for_approve = strict;

    let safety = try analyzePushSafety(allocator, statements);
    defer safety.deinit(allocator);
    plan.has_data_loss = safety.has_data_loss;
    if (safety.has_data_loss) plan.should_ask_for_approve = true;

    for (st of statements) {
        const sql = try generateStatementSql(allocator, st);
        if (sql.len == 0) {
            unsafe { allocator.free(sql); }
            continue;
        }
        try plan.statements_to_execute.push(sql);

        const rows = lookupTableRowCount(row_counts, st.schema, st.table_name);
        switch (st.kind) {
            .drop_table => {
                plan.should_ask_for_approve = true;
                plan.has_data_loss = true;
                try plan.hints.push(PushHint{
                    .severity = .danger,
                    .table = st.table_name,
                    .statement_sql = try unsafe { allocator.dupe(u8, sql) },
                    .reason = try std.fmt.allocPrint(
                        allocator,
                        "Dropping table '{s}' ({d} existing row(s))",
                        .{ st.table_name, rows },
                    ),
                });
            },
            .alter_table_drop_column => {
                plan.should_ask_for_approve = true;
                plan.has_data_loss = true;
                try plan.hints.push(PushHint{
                    .severity = .danger,
                    .table = st.table_name,
                    .column = st.column.name,
                    .statement_sql = try unsafe { allocator.dupe(u8, sql) },
                    .reason = try std.fmt.allocPrint(
                        allocator,
                        "Dropping column '{s}' from table '{s}'",
                        .{ st.column.name, st.table_name },
                    ),
                });
            },
            .alter_table_add_column => {
                if (st.column.not_null and st.column.default_val == null and rows > 0) {
                    plan.should_ask_for_approve = true;
                    plan.has_data_loss = true;
                    try plan.tables_to_truncate.push(st.table_name);
                    try plan.hints.push(PushHint{
                        .severity = .danger,
                        .table = st.table_name,
                        .column = st.column.name,
                        .statement_sql = try unsafe { allocator.dupe(u8, sql) },
                        .reason = try std.fmt.allocPrint(
                            allocator,
                            "Adding NOT NULL column '{s}' without default to non-empty table '{s}' ({d} rows) requires TRUNCATE or DEFAULT",
                            .{ st.column.name, st.table_name, rows },
                        ),
                    });
                }
            },
            .create_unique => {
                if (rows > 0) {
                    plan.should_ask_for_approve = true;
                    try plan.hints.push(PushHint{
                        .severity = .warning,
                        .table = st.table_name,
                        .statement_sql = try unsafe { allocator.dupe(u8, sql) },
                        .reason = try std.fmt.allocPrint(
                            allocator,
                            "Adding unique constraint '{s}' on populated table '{s}' ({d} rows)",
                            .{ st.name, st.table_name, rows },
                        ),
                    });
                }
            },
            .sqlite_recreate_table => {
                plan.should_ask_for_approve = true;
                try plan.hints.push(PushHint{
                    .severity = .warning,
                    .table = st.table_name,
                    .statement_sql = try unsafe { allocator.dupe(u8, sql) },
                    .reason = try std.fmt.allocPrint(
                        allocator,
                        "SQLite table '{s}' requires full table recreation to apply schema changes",
                        .{st.table_name},
                    ),
                });
            },
            else => {},
        }
    }

    return plan;
}

/// Builds a `SELECT COUNT(*) FROM ... LIMIT 1;` probe query to check whether a table is non-empty.
pub fn buildTableRowCountQuery(
    allocator: std.mem.Allocator,
    dialect: Dialect,
    schema: []const u8,
    table: []const u8,
): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, "SELECT COUNT(*) AS count FROM ");
    if (dialect == .postgresql or dialect == .gel) {
        try sb.appendPgQualified(allocator, schema, table);
    } else {
        try sb.appendBacktickIdent(allocator, table);
    }
    try sb.appendByte(allocator, ';');
    return try sb.toOwnedSlice(allocator);
}

/// Builds a `TRUNCATE TABLE` (or `DELETE FROM` on SQLite) statement for non-empty table resets.
pub fn buildTruncateTableSql(
    allocator: std.mem.Allocator,
    dialect: Dialect,
    schema: []const u8,
    table: []const u8,
): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    if (dialect == .sqlite or dialect == .turso) {
        try sb.append(allocator, "DELETE FROM ");
        try sb.appendBacktickIdent(allocator, table);
        try sb.appendByte(allocator, ';');
    } else if (dialect == .postgresql or dialect == .gel) {
        try sb.append(allocator, "TRUNCATE TABLE ");
        try sb.appendPgQualified(allocator, schema, table);
        try sb.append(allocator, " CASCADE;");
    } else {
        try sb.append(allocator, "TRUNCATE TABLE ");
        try sb.appendBacktickIdent(allocator, table);
        try sb.appendByte(allocator, ';');
    }
    return try sb.toOwnedSlice(allocator);
}

fn lookupTableRowCount(counts: []const TableRowCount, schema: []const u8, table: []const u8): u64 {
    for (rc of counts) {
        const schema_match = rc.schema.len == 0 or schema.len == 0 or std.mem.eql(u8, rc.schema, schema);
        if (schema_match and std.mem.eql(u8, rc.table, table)) return rc.row_count;
    }
    return 0;
}
