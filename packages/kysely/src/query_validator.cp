// AST Validator, Dialect Compatibility Linter, PreparedQueryCache, and QueryBatcher for kysely.
// Validates SELECT, INSERT, UPDATE, DELETE, MERGE, and DDL AST nodes before compilation,
// checks dialect-specific feature compatibility (PostgreSQL / MySQL / SQLite / MSSQL),
// caches compiled queries, and batches multi-statement scripts.

import { strEq, eqIgnoreCase } from "cap:ascii";
import {
    SqlValue,
    OperationNodeKind,
    CoreNodePtr,
} from "./operation_nodes_core.cp";
import {
    SelectQueryNode,
    InsertQueryNode,
    UpdateQueryNode,
    DeleteQueryNode,
    MergeQueryNode,
    WithNode,
} from "./operation_nodes_dml.cp";
import {
    CreateTableNode,
    AlterTableNode,
    CreateIndexNode,
    DdlNode,
} from "./operation_nodes_ddl.cp";
import { OperationNode } from "./node_visitor.cp";
import { CompiledQuery } from "./query_compiler.cp";
import { Dialect, DialectKind } from "./dialects.cp";
const std = @import("std");

// ============================================================================
// AST Validation Diagnostics
// ============================================================================

pub enum ValidationSeverity {
    Error,
    Warning,
}

pub enum ValidationCode {
    EmptyIdentifier,
    MissingSelections,
    MissingFromTable,
    MissingInsertTarget,
    MissingInsertValues,
    InsertColumnValueMismatch,
    MissingUpdateTarget,
    MissingUpdateAssignments,
    UnguardedUpdate,
    MissingDeleteTarget,
    UnguardedDelete,
    MissingMergeUsing,
    MissingMergeWhenClauses,
    DuplicateCteName,
    NegativeLimit,
    NegativeOffset,
    EmptyCreateTableColumns,
    DuplicateColumnDefinition,
    MissingIndexTable,
    MissingIndexColumns,
    UnsupportedReturningInDialect,
    UnsupportedOutputInDialect,
    UnsupportedDistinctOnInDialect,
    UnsupportedOnConflictInDialect,
    UnsupportedOnDuplicateKeyInDialect,
    UnsupportedNullsOrderingInDialect,
}

pub struct AstValidationIssue {
    severity: ValidationSeverity,
    code: ValidationCode,
    message: string,
}

pub struct AstValidationResult {
    issues: []const AstValidationIssue = [],

    fn isValid(): bool {
        let i: usize = 0;
        while (i < _.issues.len) : (i += 1) {
            if (_.issues[i].severity == .Error) return false;
        }
        return true;
    }

    fn errorCount(): usize {
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.issues.len) : (i += 1) {
            if (_.issues[i].severity == .Error) count += 1;
        }
        return count;
    }

    fn warningCount(): usize {
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.issues.len) : (i += 1) {
            if (_.issues[i].severity == .Warning) count += 1;
        }
        return count;
    }

    fn hasCode(code: ValidationCode): bool {
        let i: usize = 0;
        while (i < _.issues.len) : (i += 1) {
            if (_.issues[i].code == code) return true;
        }
        return false;
    }
}

// ============================================================================
// AstValidator
// ============================================================================

pub struct AstValidator {
    allocator: std.mem.Allocator,
    dialect: Dialect,
    strict_dml_guards: bool = false,

    static fn create(allocator: std.mem.Allocator, dialect: Dialect): AstValidator {
        return AstValidator{
            allocator: allocator,
            dialect: dialect,
            strict_dml_guards: false,
        };
    }

    static fn createStrict(allocator: std.mem.Allocator, dialect: Dialect): AstValidator {
        return AstValidator{
            allocator: allocator,
            dialect: dialect,
            strict_dml_guards: true,
        };
    }

    fn checkWithNode(
        issues: *std.ArrayListUnmanaged(AstValidationIssue),
        w: WithNode,
    )! {
        let i: usize = 0;
        while (i < w.expressions.len) : (i += 1) {
            const name_i = w.expressions[i].name.table.table.name.name;
            if (name_i.len == 0) {
                try issues.append(_.allocator, AstValidationIssue{
                    severity: .Error,
                    code: .EmptyIdentifier,
                    message: "CTE name cannot be empty",
                });
            }
            let j: usize = i + 1;
            while (j < w.expressions.len) : (j += 1) {
                const name_j = w.expressions[j].name.table.table.name.name;
                if (strEq(name_i, name_j)) {
                    try issues.append(_.allocator, AstValidationIssue{
                        severity: .Error,
                        code: .DuplicateCteName,
                        message: "Duplicate CTE name in WITH clause",
                    });
                }
            }
        }
    }

    fn validateSelect(q: SelectQueryNode): AstValidationResult! {
        let issues: std.ArrayListUnmanaged(AstValidationIssue) = .empty;

        if (w := q.with_node) {
            try _.checkWithNode(&issues, w);
        }

        if (q.selections.len == 0) {
            try issues.append(_.allocator, AstValidationIssue{
                severity: .Warning,
                code: .MissingSelections,
                message: "SELECT query has no explicit column selections",
            });
        }

        if (q.distinct_on != null && (_.dialect.kind == .Mysql || _.dialect.kind == .Sqlite || _.dialect.kind == .Mssql)) {
            try issues.append(_.allocator, AstValidationIssue{
                severity: .Warning,
                code: .UnsupportedDistinctOnInDialect,
                message: "DISTINCT ON is only supported in PostgreSQL/PGlite",
            });
        }

        if (lim := q.limit) {
            if (lim.limit.kind == .ValueNode) {
                if (iv := lim.limit.value_node.value.asInt()) {
                    if (iv < 0) {
                        try issues.append(_.allocator, AstValidationIssue{
                            severity: .Error,
                            code: .NegativeLimit,
                            message: "LIMIT value cannot be negative",
                        });
                    }
                }
            }
        }

        if (off := q.offset) {
            if (off.offset.kind == .ValueNode) {
                if (iv := off.offset.value_node.value.asInt()) {
                    if (iv < 0) {
                        try issues.append(_.allocator, AstValidationIssue{
                            severity: .Error,
                            code: .NegativeOffset,
                            message: "OFFSET value cannot be negative",
                        });
                    }
                }
            }
        }

        if (ob := q.order_by) {
            if (!_.dialect.config.nulls_ordering_supported) {
                let i: usize = 0;
                while (i < ob.items.len) : (i += 1) {
                    if (ob.items[i].nulls != .Default) {
                        try issues.append(_.allocator, AstValidationIssue{
                            severity: .Warning,
                            code: .UnsupportedNullsOrderingInDialect,
                            message: "NULLS FIRST / NULLS LAST is not natively supported in this dialect",
                        });
                        break;
                    }
                }
            }
        }

        return AstValidationResult{ issues: try issues.toOwnedSlice(_.allocator) };
    }

    fn validateInsert(q: InsertQueryNode): AstValidationResult! {
        let issues: std.ArrayListUnmanaged(AstValidationIssue) = .empty;

        if (w := q.with_node) {
            try _.checkWithNode(&issues, w);
        }

        if (into := q.into) {
            if (into.table.name.name.len == 0) {
                try issues.append(_.allocator, AstValidationIssue{
                    severity: .Error,
                    code: .EmptyIdentifier,
                    message: "INSERT target table name cannot be empty",
                });
            }
        } else {
            try issues.append(_.allocator, AstValidationIssue{
                severity: .Error,
                code: .MissingInsertTarget,
                message: "INSERT query is missing INTO target table",
            });
        }

        if (!q.default_values && q.values == null && q.values_node == null) {
            try issues.append(_.allocator, AstValidationIssue{
                severity: .Error,
                code: .MissingInsertValues,
                message: "INSERT query must specify VALUES, DEFAULT VALUES, or a SELECT expression",
            });
        }

        if (vn := q.values_node) {
            if (vn.rows.len == 0) {
                try issues.append(_.allocator, AstValidationIssue{
                    severity: .Error,
                    code: .MissingInsertValues,
                    message: "INSERT VALUES list cannot be empty",
                });
            } else if (q.columns.len > 0) {
                let r: usize = 0;
                while (r < vn.rows.len) : (r += 1) {
                    const row_node = vn.rows[r];
                    if (row_node.kind == .PrimitiveValueListNode) {
                        if (row_node.primitive_value_list.values.len != q.columns.len) {
                            try issues.append(_.allocator, AstValidationIssue{
                                severity: .Error,
                                code: .InsertColumnValueMismatch,
                                message: "INSERT row value count does not match column count",
                            });
                        }
                    } else if (row_node.kind == .ValueListNode) {
                        if (row_node.value_list.values.len != q.columns.len) {
                            try issues.append(_.allocator, AstValidationIssue{
                                severity: .Error,
                                code: .InsertColumnValueMismatch,
                                message: "INSERT expression row count does not match column count",
                            });
                        }
                    }
                }
            }
        }

        if (q.on_conflict != null && (_.dialect.kind == .Mysql || _.dialect.kind == .Mssql)) {
            try issues.append(_.allocator, AstValidationIssue{
                severity: .Warning,
                code: .UnsupportedOnConflictInDialect,
                message: "ON CONFLICT is supported in PostgreSQL/SQLite; use ON DUPLICATE KEY UPDATE in MySQL or MERGE in MSSQL",
            });
        }

        if (q.on_duplicate_key != null && _.dialect.kind != .Mysql) {
            try issues.append(_.allocator, AstValidationIssue{
                severity: .Warning,
                code: .UnsupportedOnDuplicateKeyInDialect,
                message: "ON DUPLICATE KEY UPDATE is specific to MySQL",
            });
        }

        if (q.returning != null && !_.dialect.config.supports_returning) {
            try issues.append(_.allocator, AstValidationIssue{
                severity: .Warning,
                code: .UnsupportedReturningInDialect,
                message: "RETURNING clause is not supported in this dialect",
            });
        }

        if (q.output != null && !_.dialect.config.supports_output) {
            try issues.append(_.allocator, AstValidationIssue{
                severity: .Warning,
                code: .UnsupportedOutputInDialect,
                message: "OUTPUT clause is specific to MSSQL",
            });
        }

        return AstValidationResult{ issues: try issues.toOwnedSlice(_.allocator) };
    }

    fn validateUpdate(q: UpdateQueryNode): AstValidationResult! {
        let issues: std.ArrayListUnmanaged(AstValidationIssue) = .empty;

        if (w := q.with_node) {
            try _.checkWithNode(&issues, w);
        }

        if (q.table == null) {
            try issues.append(_.allocator, AstValidationIssue{
                severity: .Error,
                code: .MissingUpdateTarget,
                message: "UPDATE query is missing target table",
            });
        }

        if (q.updates.len == 0) {
            try issues.append(_.allocator, AstValidationIssue{
                severity: .Error,
                code: .MissingUpdateAssignments,
                message: "UPDATE query must have at least one SET assignment",
            });
        }

        if (q.where == null) {
            try issues.append(_.allocator, AstValidationIssue{
                severity: if (_.strict_dml_guards) .Error else .Warning,
                code: .UnguardedUpdate,
                message: "UPDATE query has no WHERE clause and will affect all rows",
            });
        }

        if (q.returning != null && !_.dialect.config.supports_returning) {
            try issues.append(_.allocator, AstValidationIssue{
                severity: .Warning,
                code: .UnsupportedReturningInDialect,
                message: "RETURNING clause is not supported in this dialect",
            });
        }

        return AstValidationResult{ issues: try issues.toOwnedSlice(_.allocator) };
    }

    fn validateDelete(q: DeleteQueryNode): AstValidationResult! {
        let issues: std.ArrayListUnmanaged(AstValidationIssue) = .empty;

        if (w := q.with_node) {
            try _.checkWithNode(&issues, w);
        }

        if (q.from.froms.len == 0) {
            try issues.append(_.allocator, AstValidationIssue{
                severity: .Error,
                code: .MissingDeleteTarget,
                message: "DELETE query is missing FROM table",
            });
        }

        if (q.where == null) {
            try issues.append(_.allocator, AstValidationIssue{
                severity: if (_.strict_dml_guards) .Error else .Warning,
                code: .UnguardedDelete,
                message: "DELETE query has no WHERE clause and will delete all rows",
            });
        }

        if (q.returning != null && !_.dialect.config.supports_returning) {
            try issues.append(_.allocator, AstValidationIssue{
                severity: .Warning,
                code: .UnsupportedReturningInDialect,
                message: "RETURNING clause is not supported in this dialect",
            });
        }

        return AstValidationResult{ issues: try issues.toOwnedSlice(_.allocator) };
    }

    fn validateMerge(q: MergeQueryNode): AstValidationResult! {
        let issues: std.ArrayListUnmanaged(AstValidationIssue) = .empty;
        if (q.using == null) {
            try issues.append(_.allocator, AstValidationIssue{
                severity: .Error,
                code: .MissingMergeUsing,
                message: "MERGE query requires a USING source clause",
            });
        }
        if (q.whens.len == 0) {
            try issues.append(_.allocator, AstValidationIssue{
                severity: .Error,
                code: .MissingMergeWhenClauses,
                message: "MERGE query requires at least one WHEN clause",
            });
        }
        return AstValidationResult{ issues: try issues.toOwnedSlice(_.allocator) };
    }

    fn validateCreateTable(ct: CreateTableNode): AstValidationResult! {
        let issues: std.ArrayListUnmanaged(AstValidationIssue) = .empty;
        if (ct.table.table.name.name.len == 0) {
            try issues.append(_.allocator, AstValidationIssue{
                severity: .Error,
                code: .EmptyIdentifier,
                message: "CREATE TABLE name cannot be empty",
            });
        }
        if (ct.columns.len == 0 && ct.select_query_sql == null) {
            try issues.append(_.allocator, AstValidationIssue{
                severity: .Error,
                code: .EmptyCreateTableColumns,
                message: "CREATE TABLE must define at least one column or AS SELECT query",
            });
        }
        let i: usize = 0;
        while (i < ct.columns.len) : (i += 1) {
            const ci = ct.columns[i].column.column.name;
            let j: usize = i + 1;
            while (j < ct.columns.len) : (j += 1) {
                if (eqIgnoreCase(ci, ct.columns[j].column.column.name)) {
                    try issues.append(_.allocator, AstValidationIssue{
                        severity: .Error,
                        code: .DuplicateColumnDefinition,
                        message: "Duplicate column name in CREATE TABLE definition",
                    });
                }
            }
        }
        return AstValidationResult{ issues: try issues.toOwnedSlice(_.allocator) };
    }

    fn validateCreateIndex(ci: CreateIndexNode): AstValidationResult! {
        let issues: std.ArrayListUnmanaged(AstValidationIssue) = .empty;
        if (ci.name.name.len == 0) {
            try issues.append(_.allocator, AstValidationIssue{
                severity: .Error,
                code: .EmptyIdentifier,
                message: "CREATE INDEX name cannot be empty",
            });
        }
        if (ci.table == null) {
            try issues.append(_.allocator, AstValidationIssue{
                severity: .Error,
                code: .MissingIndexTable,
                message: "CREATE INDEX requires an ON table target",
            });
        }
        if (ci.columns.len == 0 && ci.expression == null) {
            try issues.append(_.allocator, AstValidationIssue{
                severity: .Error,
                code: .MissingIndexColumns,
                message: "CREATE INDEX requires at least one column or expression",
            });
        }
        return AstValidationResult{ issues: try issues.toOwnedSlice(_.allocator) };
    }

    fn validate(node: OperationNode): AstValidationResult! {
        switch (node.category) {
            .Dml => {
                if (d := node.dml) {
                    switch (d.kind) {
                        .SelectQueryNode => {
                            if (q := d.select_query) return try _.validateSelect(q);
                        },
                        .InsertQueryNode => {
                            if (q := d.insert_query) return try _.validateInsert(q);
                        },
                        .UpdateQueryNode => {
                            if (q := d.update_query) return try _.validateUpdate(q);
                        },
                        .DeleteQueryNode => {
                            if (q := d.delete_query) return try _.validateDelete(q);
                        },
                        .MergeQueryNode => {
                            if (q := d.merge_query) return try _.validateMerge(q);
                        },
                        else => {},
                    }
                }
            },
            .Ddl => {
                if (d := node.ddl) {
                    switch (d.kind) {
                        .CreateTableNode => {
                            if (ct := d.create_table) return try _.validateCreateTable(ct);
                        },
                        .CreateIndexNode => {
                            if (ci := d.create_index) return try _.validateCreateIndex(ci);
                        },
                        else => {},
                    }
                }
            },
            else => {},
        }
        return AstValidationResult{ issues: [] };
    }
}

// ============================================================================
// PreparedQueryCache & QueryBatcher
// ============================================================================

struct CachedQueryEntry {
    key: string,
    compiled: CompiledQuery,
    hit_count: u64 = 0,
}

pub struct PreparedQueryCache {
    allocator: std.mem.Allocator,
    max_entries: usize = 256,
    entries: std.ArrayListUnmanaged(CachedQueryEntry) = .empty,

    static fn init(allocator: std.mem.Allocator, max_entries: usize): PreparedQueryCache {
        return PreparedQueryCache{
            allocator: allocator,
            max_entries: if (max_entries == 0) 64 else max_entries,
        };
    }

    fn deinit(*_) {
        _.entries.deinit(_.allocator);
    }

    fn get(*_, key: string): CompiledQuery? {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (strEq(_.entries.items[i].key, key)) {
                _.entries.items[i].hit_count += 1;
                return _.entries.items[i].compiled;
            }
        }
        return null;
    }

    fn put(*_, key: string, compiled: CompiledQuery)! {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (strEq(_.entries.items[i].key, key)) {
                _.entries.items[i].compiled = compiled;
                return;
            }
        }
        if (_.entries.items.len >= _.max_entries) {
            * = _.entries.orderedRemove(0);
        }
        try _.entries.append(_.allocator, CachedQueryEntry{
            key: try _.allocator.dupe(u8, key),
            compiled: compiled,
            hit_count: 0,
        });
    }

    fn size(): usize {
        return _.entries.items.len;
    }

    fn clear(*_) {
        _.entries.clearRetainingCapacity();
    }
}

pub struct QueryBatcher {
    allocator: std.mem.Allocator,
    queries: std.ArrayListUnmanaged(CompiledQuery) = .empty,

    static fn init(allocator: std.mem.Allocator): QueryBatcher {
        return QueryBatcher{ allocator: allocator };
    }

    fn deinit(*_) {
        _.queries.deinit(_.allocator);
    }

    fn add(*_, compiled: CompiledQuery)! {
        try _.queries.append(_.allocator, compiled);
    }

    fn len(): usize {
        return _.queries.items.len;
    }

    fn clear(*_) {
        _.queries.clearRetainingCapacity();
    }

    /// Concatenates all queued compiled queries into a single `;`-delimited SQL script,
    /// optionally wrapped in `begin; ... commit;`.
    fn toSqlScript(wrap_in_transaction: bool): string! {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        if (wrap_in_transaction) {
            try out.appendSlice(_.allocator, "begin;\n");
        }
        let i: usize = 0;
        while (i < _.queries.items.len) : (i += 1) {
            try out.appendSlice(_.allocator, _.queries.items[i].sql);
            try out.appendSlice(_.allocator, ";\n");
        }
        if (wrap_in_transaction) {
            try out.appendSlice(_.allocator, "commit;\n");
        }
        return try out.toOwnedSlice(_.allocator);
    }
}
