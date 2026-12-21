// Rollback / DOWN migration SQL generator & reversibility analyzer.
// Inverts forward `JsonStatement` lists in reverse order to produce rollback DDL
// and reports any irreversible operations (e.g., DROP TABLE, DROP COLUMN).
const std = @import("std");
import {
    Dialect,
    SqlBuilder,
    joinStatementsWithBreakpoints,
} from "./types.cp";
import {
    JsonStatement,
    JsonStatementKind,
    makeDropSchemaStmt,
    makeRenameSchemaStmt,
    makeDropTableStmt,
    makeRenameTableStmt,
    makeDropColumnStmt,
    makeRenameColumnStmt,
    makeDropIndexStmt,
    makeDropFkStmt,
    makeDropUniqueStmt,
    makeDropCheckStmt,
    makeDropPkStmt,
    makeRlsStmt,
    makeDropViewStmt,
    makeDropEnumStmt,
    makeDropSequenceStmt,
    makeDropRoleStmt,
} from "./json_statements.cp";
import { generateStatementSql } from "./sql_generator.cp";

pub struct RollbackPlan {
    pub fully_reversible: bool = true,
    pub down_statements: std.ArrayListUnmanaged([]u8) = std.ArrayListUnmanaged([]u8).empty,
    pub irreversible_notes: std.ArrayListUnmanaged([]u8) = std.ArrayListUnmanaged([]u8).empty,

    pub static fn init(): RollbackPlan {
        return RollbackPlan{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (s of _.down_statements.items) unsafe { allocator.free(s); }
        _.down_statements.deinit(allocator);
        for (n of _.irreversible_notes.items) unsafe { allocator.free(n); }
        _.irreversible_notes.deinit(allocator);
    }

    pub fn toSql(allocator: std.mem.Allocator, breakpoints: bool): ![]u8 {
        return try joinStatementsWithBreakpoints(allocator, _.down_statements.items, breakpoints);
    }
}

/// Generates a `RollbackPlan` (DOWN migration SQL) by inverting each `JsonStatement`
/// in reverse execution order.
pub fn generateRollbackPlan(
    allocator: std.mem.Allocator,
    forward_stmts: []const JsonStatement,
): !RollbackPlan {
    let plan = RollbackPlan.init();
    errdefer plan.deinit(allocator);

    let idx: usize = forward_stmts.len;
    while (idx > 0) {
        idx -= 1;
        const st = forward_stmts[idx];
        switch (st.kind) {
            .create_schema => {
                const inv = makeDropSchemaStmt(st.name);
                try plan.down_statements.append(allocator, try generateStatementSql(allocator, inv));
            },
            .rename_schema => {
                const inv = makeRenameSchemaStmt(st.new_name, st.old_name);
                try plan.down_statements.append(allocator, try generateStatementSql(allocator, inv));
            },
            .create_type_enum => {
                const inv = makeDropEnumStmt(st.schema, st.name);
                try plan.down_statements.append(allocator, try generateStatementSql(allocator, inv));
            },
            .rename_type_enum => {
                let inv = JsonStatement.init(.rename_type_enum, st.dialect);
                inv.schema = st.schema;
                inv.old_name = st.new_name;
                inv.new_name = st.old_name;
                try plan.down_statements.append(allocator, try generateStatementSql(allocator, inv));
            },
            .create_sequence => {
                const inv = makeDropSequenceStmt(st.schema, st.name);
                try plan.down_statements.append(allocator, try generateStatementSql(allocator, inv));
            },
            .rename_sequence => {
                let inv = JsonStatement.init(.rename_sequence, st.dialect);
                inv.schema = st.schema;
                inv.old_name = st.new_name;
                inv.new_name = st.old_name;
                try plan.down_statements.append(allocator, try generateStatementSql(allocator, inv));
            },
            .create_role => {
                const inv = makeDropRoleStmt(st.name);
                try plan.down_statements.append(allocator, try generateStatementSql(allocator, inv));
            },
            .create_table => {
                const inv = makeDropTableStmt(st.dialect, st.schema, st.table_name);
                try plan.down_statements.append(allocator, try generateStatementSql(allocator, inv));
            },
            .rename_table => {
                const inv = makeRenameTableStmt(st.dialect, st.schema, st.table_name_to, st.table_name_from);
                try plan.down_statements.append(allocator, try generateStatementSql(allocator, inv));
            },
            .alter_table_add_column => {
                const inv = makeDropColumnStmt(st.dialect, st.schema, st.table_name, st.column.name);
                try plan.down_statements.append(allocator, try generateStatementSql(allocator, inv));
            },
            .alter_table_rename_column => {
                const inv = makeRenameColumnStmt(st.dialect, st.schema, st.table_name, st.new_name, st.old_name);
                try plan.down_statements.append(allocator, try generateStatementSql(allocator, inv));
            },
            .alter_table_alter_column_set_notnull => {
                let inv = JsonStatement.init(.alter_table_alter_column_drop_notnull, st.dialect);
                inv.schema = st.schema;
                inv.table_name = st.table_name;
                inv.column = st.column;
                try plan.down_statements.append(allocator, try generateStatementSql(allocator, inv));
            },
            .alter_table_alter_column_drop_notnull => {
                let inv = JsonStatement.init(.alter_table_alter_column_set_notnull, st.dialect);
                inv.schema = st.schema;
                inv.table_name = st.table_name;
                inv.column = st.column;
                try plan.down_statements.append(allocator, try generateStatementSql(allocator, inv));
            },
            .alter_table_alter_column_set_default => {
                let inv = JsonStatement.init(.alter_table_alter_column_drop_default, st.dialect);
                inv.schema = st.schema;
                inv.table_name = st.table_name;
                inv.column = st.column;
                try plan.down_statements.append(allocator, try generateStatementSql(allocator, inv));
            },
            .alter_table_alter_column_set_type => {
                if (st.old_type.len > 0) {
                    let inv = JsonStatement.init(.alter_table_alter_column_set_type, st.dialect);
                    inv.schema = st.schema;
                    inv.table_name = st.table_name;
                    inv.column = st.column;
                    inv.column.col_type = st.old_type;
                    try plan.down_statements.append(allocator, try generateStatementSql(allocator, inv));
                } else {
                    plan.fully_reversible = false;
                    try plan.irreversible_notes.append(allocator, try std.fmt.allocPrint(
                        allocator,
                        "Cannot reverse SET DATA TYPE on '{s}.{s}' without previous column type",
                        .{ st.table_name, st.column.name },
                    ));
                }
            },
            .create_index => {
                const inv = makeDropIndexStmt(st.dialect, st.schema, st.table_name, st.name);
                try plan.down_statements.append(allocator, try generateStatementSql(allocator, inv));
            },
            .create_fk => {
                const inv = makeDropFkStmt(st.dialect, st.schema, st.table_name, st.name);
                try plan.down_statements.append(allocator, try generateStatementSql(allocator, inv));
            },
            .create_unique => {
                const inv = makeDropUniqueStmt(st.dialect, st.schema, st.table_name, st.name);
                try plan.down_statements.append(allocator, try generateStatementSql(allocator, inv));
            },
            .create_check => {
                const inv = makeDropCheckStmt(st.dialect, st.schema, st.table_name, st.name);
                try plan.down_statements.append(allocator, try generateStatementSql(allocator, inv));
            },
            .create_pk => {
                const inv = makeDropPkStmt(st.dialect, st.schema, st.table_name, st.name);
                try plan.down_statements.append(allocator, try generateStatementSql(allocator, inv));
            },
            .enable_rls => {
                const inv = makeRlsStmt(false, st.schema, st.table_name);
                try plan.down_statements.append(allocator, try generateStatementSql(allocator, inv));
            },
            .disable_rls => {
                const inv = makeRlsStmt(true, st.schema, st.table_name);
                try plan.down_statements.append(allocator, try generateStatementSql(allocator, inv));
            },
            .create_policy => {
                let inv = JsonStatement.init(.drop_policy, st.dialect);
                inv.schema = st.schema;
                inv.table_name = st.table_name;
                inv.name = st.name;
                try plan.down_statements.append(allocator, try generateStatementSql(allocator, inv));
            },
            .create_view => {
                const inv = makeDropViewStmt(st.dialect, st.schema, st.name, st.materialized);
                try plan.down_statements.append(allocator, try generateStatementSql(allocator, inv));
            },
            .rename_view => {
                let inv = JsonStatement.init(.rename_view, st.dialect);
                inv.schema = st.schema;
                inv.old_name = st.new_name;
                inv.new_name = st.old_name;
                inv.materialized = st.materialized;
                try plan.down_statements.append(allocator, try generateStatementSql(allocator, inv));
            },
            else => {
                plan.fully_reversible = false;
                try plan.irreversible_notes.append(allocator, try std.fmt.allocPrint(
                    allocator,
                    "Operation '{s}' on '{s}' is not automatically reversible",
                    .{ st.kind.asStr(), if (st.table_name.len > 0) st.table_name else st.name },
                ));
            },
        }
    }

    return plan;
}
