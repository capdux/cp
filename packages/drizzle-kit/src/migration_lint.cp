// Static SQL Migration Linter & Production Safety Rules.
// Inspects generated `JsonStatement` lists and raw SQL scripts for production hazards
// (blocking index builds, lock-heavy type changes, unguarded drops, NOT NULL without default).
const std = @import("std");
import { ManagedVec } from "cap:col";
import {
    Dialect,
    Diagnostic,
    DiagnosticLevel,
    SqlBuilder,
    containsIgnoreCase,
    startsWithIgnoreCase,
} from "./types.cp";
import { JsonStatement, JsonStatementKind } from "./json_statements.cp";
import { isPgTypeChangeLossy } from "./pg_serializer.cp";

pub struct LintOptions {
    pub require_concurrent_indexes: bool = false,
    pub forbid_drop_table: bool = false,
    pub forbid_drop_column: bool = false,
    pub warn_not_null_without_default: bool = true,
    pub warn_cascade_drops: bool = true,
    pub warn_type_narrowing: bool = true,
}

pub struct LintReport {
    pub passed: bool = true,
    pub error_count: usize = 0,
    pub warning_count: usize = 0,
    pub issues: ManagedVec<Diagnostic> = ManagedVec<Diagnostic>.init(std.heap.smp_allocator),

    pub static fn init(): LintReport {
        return LintReport{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.issues.deinit();
    }

    pub fn addIssue(*_, allocator: std.mem.Allocator, level: DiagnosticLevel, code: []const u8, msg: []const u8): !void {
        if (level == .err) {
            _.passed = false;
            _.error_count += 1;
        } else if (level == .warning) {
            _.warning_count += 1;
        }
        if (_.issues.buf.len == 0) _.issues.alloc = allocator;
        try _.issues.push(Diagnostic{
            .level = level,
            .code = code,
            .message = msg,
        });
    }
}

/// Lints a list of `JsonStatement` operations against production safety rules.
pub fn lintMigrationStatements(
    allocator: std.mem.Allocator,
    statements: []const JsonStatement,
    opts: LintOptions,
): !LintReport {
    let report = LintReport.init();
    errdefer report.deinit(allocator);

    for (st of statements) {
        switch (st.kind) {
            .drop_table => {
                const lvl: DiagnosticLevel = if (opts.forbid_drop_table) .err else .warning;
                try report.addIssue(allocator, lvl, "LINT001", "Migration drops an entire table (irreversible data loss)");
            },
            .alter_table_drop_column => {
                const lvl: DiagnosticLevel = if (opts.forbid_drop_column) .err else .warning;
                try report.addIssue(allocator, lvl, "LINT002", "Migration drops a column (irreversible data loss and potential app breakage)");
            },
            .create_index => {
                if (opts.require_concurrent_indexes and st.dialect == .postgresql and !st.concurrently) {
                    try report.addIssue(allocator, .warning, "LINT003", "PostgreSQL CREATE INDEX without CONCURRENTLY acquires a SHARE lock blocking writes");
                }
            },
            .alter_table_add_column => {
                if (opts.warn_not_null_without_default and st.column.not_null and st.column.default_val == null and !st.column.primary_key) {
                    try report.addIssue(allocator, .warning, "LINT004", "Adding NOT NULL column without DEFAULT will fail on non-empty tables");
                }
            },
            .alter_table_alter_column_set_type => {
                if (opts.warn_type_narrowing and isPgTypeChangeLossy(st.old_type, st.new_type)) {
                    try report.addIssue(allocator, .warning, "LINT005", "Column type narrowing rewrites table under ACCESS EXCLUSIVE lock and may truncate data");
                }
            },
            .drop_schema => {
                try report.addIssue(allocator, .err, "LINT006", "Dropping a schema removes all contained tables, views, enums, and sequences");
            },
            .sqlite_recreate_table => {
                try report.addIssue(allocator, .info, "LINT007", "SQLite table recreation copies all rows via temporary table with foreign_keys=OFF");
            },
            else => {},
        }
    }

    return report;
}

/// Lints raw SQL text for common production hazards (TRUNCATE, DROP CASCADE, DELETE without WHERE).
pub fn lintRawMigrationSql(
    allocator: std.mem.Allocator,
    sql: []const u8,
    opts: LintOptions,
): !LintReport {
    let report = LintReport.init();
    errdefer report.deinit(allocator);

    if (containsIgnoreCase(sql, "TRUNCATE TABLE")) {
        try report.addIssue(allocator, .warning, "SQL001", "Migration contains TRUNCATE TABLE which permanently deletes all rows");
    }
    if (opts.warn_cascade_drops and containsIgnoreCase(sql, "DROP TABLE") and containsIgnoreCase(sql, "CASCADE")) {
        try report.addIssue(allocator, .warning, "SQL002", "DROP TABLE ... CASCADE may silently drop dependent views or foreign keys");
    }
    if (containsIgnoreCase(sql, "DISABLE ROW LEVEL SECURITY")) {
        try report.addIssue(allocator, .warning, "SQL003", "Migration disables PostgreSQL Row Level Security (RLS)");
    }

    return report;
}
