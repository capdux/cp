// DML Query Builders for kysely: InsertQueryBuilder, OnConflictBuilder, UpdateQueryBuilder,
// DeleteQueryBuilder, MergeQueryBuilder, ReturningBuilder, WithSchema, and DML Result types.
// Provides immutable fluent APIs for INSERT, UPSERT (ON CONFLICT / ON DUPLICATE KEY UPDATE),
// UPDATE, DELETE, MERGE, RETURNING/OUTPUT clauses, and schema-scoped query creation.

import { strEq } from "cap:ascii";
import {
    SqlValue,
    SqlField,
    QueryResult,
    IdentifierNode,
    TableNode,
    ColumnNode,
    ReferenceNode,
    SelectionNode,
    RawNode,
    WhereNode,
    FromNode,
    JoinNode,
    JoinType,
    OnNode,
    OrderByNode,
    OrderByItemNode,
    OrderByDirection,
    LimitNode,
    TopNode,
    ReturningNode,
    OutputNode,
    CoreNode,
    CoreNodePtr,
    parseTableExpression,
    parseSelectExpression,
    parseReferenceExpression,
    combineWithAnd,
    combineWithOr,
    appendCoreNode,
    appendSelection,
    appendJoin,
    appendOrderByItem,
} from "./operation_nodes_core.cp";
import {
    CommonTableExpressionNameNode,
    CommonTableExpressionNode,
    WithNode,
    ExplainFormat,
    ExplainNode,
    UsingNode,
    ValuesNode,
    ColumnUpdateNode,
    OnConflictNode,
    OnDuplicateKeyNode,
    InsertQueryNode,
    UpdateQueryNode,
    DeleteQueryNode,
    MergeActionKind,
    MergeWhenClause,
    MatchedNode,
    MergeQueryNode,
} from "./operation_nodes_dml.cp";
import { OperationNode, OperationNodeTransformer } from "./node_visitor.cp";
import { CompiledQuery } from "./query_compiler.cp";
import { Dialect } from "./dialects.cp";
import { ExpressionBuilder } from "./expression.cp";
import { SelectQueryBuilder } from "./select_builder.cp";
const std = @import("std");

// ============================================================================
// DML Result Types & Column Assignment Helpers
// ============================================================================

pub struct InsertResult {
    insert_id: i64? = null,
    num_inserted_or_updated_rows: u64? = null,

    static fn fromQueryResult(res: QueryResult): InsertResult {
        return InsertResult{
            insert_id: res.insert_id,
            num_inserted_or_updated_rows: res.num_affected_rows,
        };
    }
}

pub struct UpdateResult {
    num_updated_rows: u64 = 0,
    num_changed_rows: u64? = null,

    static fn fromQueryResult(res: QueryResult): UpdateResult {
        return UpdateResult{
            num_updated_rows: res.num_affected_rows ?? 0,
            num_changed_rows: res.num_changed_rows,
        };
    }
}

pub struct DeleteResult {
    num_deleted_rows: u64 = 0,

    static fn fromQueryResult(res: QueryResult): DeleteResult {
        return DeleteResult{
            num_deleted_rows: res.num_affected_rows ?? 0,
        };
    }
}

pub struct MergeResult {
    num_changed_rows: u64? = null,

    static fn fromQueryResult(res: QueryResult): MergeResult {
        return MergeResult{
            num_changed_rows: res.num_affected_rows,
        };
    }
}

pub struct ColumnExprPair {
    column: string,
    expr: CoreNodePtr,

    static fn create(column: string, expr: CoreNodePtr): ColumnExprPair {
        return ColumnExprPair{ column: column, expr: expr };
    }
}

// ============================================================================
// ReturningBuilder
// ============================================================================

pub struct ReturningBuilder {
    allocator: std.mem.Allocator,
    selections: []const SelectionNode = [],

    static fn create(allocator: std.mem.Allocator): ReturningBuilder {
        return ReturningBuilder{ allocator: allocator, selections: [] };
    }

    fn returning(col: string): ReturningBuilder! {
        const sel = try parseSelectExpression(_.allocator, col);
        let next = @as(@This(), _);
        next.selections = try appendSelection(_.allocator, _.selections, sel);
        return next;
    }

    fn returningMany(cols: []const string): ReturningBuilder! {
        let cur = _.*;
        let i: usize = 0;
        while (i < cols.len) : (i += 1) {
            cur = try cur.returning(cols[i]);
        }
        return cur;
    }

    fn returningAll(): ReturningBuilder! {
        const star = try CoreNode.allocSelectAll(_.allocator);
        let next = @as(@This(), _);
        next.selections = try appendSelection(_.allocator, _.selections, SelectionNode.create(star));
        return next;
    }

    fn toReturningNode(): ReturningNode {
        return ReturningNode.create(_.selections);
    }

    fn toOutputNode(): OutputNode {
        return OutputNode.create(_.selections);
    }
}

// ============================================================================
// OnConflictBuilder (PostgreSQL & SQLite UPSERT)
// ============================================================================

pub struct OnConflictBuilder {
    allocator: std.mem.Allocator,
    node: OnConflictNode = OnConflictNode.create(),

    static fn create(allocator: std.mem.Allocator): OnConflictBuilder {
        return OnConflictBuilder{
            allocator: allocator,
            node: OnConflictNode.create(),
        };
    }

    fn column(col_name: string): OnConflictBuilder! {
        let cols = try unsafe { _.allocator.alloc(ColumnNode, 1) };
        cols[0] = ColumnNode.create(col_name);
        let next = @as(@This(), _);
        next.node.columns = cols;
        return next;
    }

    fn columns(col_names: []const string): OnConflictBuilder! {
        let cols = try unsafe { _.allocator.alloc(ColumnNode, col_names.len) };
        let i: usize = 0;
        while (i < col_names.len) : (i += 1) {
            cols[i] = ColumnNode.create(col_names[i]);
        }
        let next = @as(@This(), _);
        next.node.columns = cols;
        return next;
    }

    fn constraint(constraint_name: string): OnConflictBuilder {
        let next = @as(@This(), _);
        next.node.constraint = IdentifierNode.create(constraint_name);
        return next;
    }

    fn expression(expr: CoreNodePtr): OnConflictBuilder {
        let next = @as(@This(), _);
        next.node.index_expression = expr;
        return next;
    }

    fn indexWhere(col: string, op: string, val: SqlValue): OnConflictBuilder! {
        const lhs = try parseReferenceExpression(_.allocator, col);
        const rhs = try CoreNode.allocValue(_.allocator, val);
        const cmp = try CoreNode.allocBinaryOp(_.allocator, lhs, op, rhs);
        let next = @as(@This(), _);
        const existing: CoreNodePtr? = if (w := _.node.index_where) w.where else null;
        next.node.index_where = WhereNode.create(try combineWithAnd(_.allocator, existing, cmp));
        return next;
    }

    fn doNothing(): OnConflictBuilder {
        let next = @as(@This(), _);
        next.node.do_nothing = true;
        return next;
    }

    fn doUpdateSet(fields: []const SqlField): OnConflictBuilder! {
        let upds = try unsafe { _.allocator.alloc(ColumnUpdateNode, fields.len) };
        let i: usize = 0;
        while (i < fields.len) : (i += 1) {
            const col_n = try CoreNode.allocColumn(_.allocator, ColumnNode.create(fields[i].key));
            const val_n = try CoreNode.allocValue(_.allocator, fields[i].value);
            upds[i] = ColumnUpdateNode.create(col_n, val_n);
        }
        let next = @as(@This(), _);
        next.node.updates = upds;
        next.node.do_nothing = false;
        return next;
    }

    fn doUpdateSetExprs(pairs: []const ColumnExprPair): OnConflictBuilder! {
        let upds = try unsafe { _.allocator.alloc(ColumnUpdateNode, pairs.len) };
        let i: usize = 0;
        while (i < pairs.len) : (i += 1) {
            const col_n = try CoreNode.allocColumn(_.allocator, ColumnNode.create(pairs[i].column));
            upds[i] = ColumnUpdateNode.create(col_n, pairs[i].expr);
        }
        let next = @as(@This(), _);
        next.node.updates = upds;
        next.node.do_nothing = false;
        return next;
    }

    fn doUpdateSetExcluded(col_names: []const string): OnConflictBuilder! {
        let upds = try unsafe { _.allocator.alloc(ColumnUpdateNode, col_names.len) };
        let i: usize = 0;
        while (i < col_names.len) : (i += 1) {
            const col_n = try CoreNode.allocColumn(_.allocator, ColumnNode.create(col_names[i]));
            const excl_ref = ReferenceNode.create(ColumnNode.create(col_names[i]), TableNode.create("excluded"));
            const val_n = try CoreNode.allocReference(_.allocator, excl_ref);
            upds[i] = ColumnUpdateNode.create(col_n, val_n);
        }
        let next = @as(@This(), _);
        next.node.updates = upds;
        next.node.do_nothing = false;
        return next;
    }

    fn updateWhere(col: string, op: string, val: SqlValue): OnConflictBuilder! {
        const lhs = try parseReferenceExpression(_.allocator, col);
        const rhs = try CoreNode.allocValue(_.allocator, val);
        const cmp = try CoreNode.allocBinaryOp(_.allocator, lhs, op, rhs);
        let next = @as(@This(), _);
        const existing: CoreNodePtr? = if (w := _.node.update_where) w.where else null;
        next.node.update_where = WhereNode.create(try combineWithAnd(_.allocator, existing, cmp));
        return next;
    }

    fn toOperationNode(): OnConflictNode {
        return _.node;
    }
}

// ============================================================================
// InsertQueryBuilder
// ============================================================================

pub struct InsertQueryBuilder {
    allocator: std.mem.Allocator,
    dialect: Dialect,
    node: InsertQueryNode,

    static fn create(allocator: std.mem.Allocator, dialect: Dialect, table: string): InsertQueryBuilder {
        return InsertQueryBuilder{
            allocator: allocator,
            dialect: dialect,
            node: InsertQueryNode.create(TableNode.create(table)),
        };
    }

    static fn createReplace(allocator: std.mem.Allocator, dialect: Dialect, table: string): InsertQueryBuilder {
        return InsertQueryBuilder{
            allocator: allocator,
            dialect: dialect,
            node: InsertQueryNode.createReplace(TableNode.create(table)),
        };
    }

    fn columns(col_names: []const string): InsertQueryBuilder! {
        let cols = try unsafe { _.allocator.alloc(ColumnNode, col_names.len) };
        let i: usize = 0;
        while (i < col_names.len) : (i += 1) {
            cols[i] = ColumnNode.create(col_names[i]);
        }
        let next = @as(@This(), _);
        next.node.columns = cols;
        return next;
    }

    fn values(fields: []const SqlField): InsertQueryBuilder! {
        let cols = try unsafe { _.allocator.alloc(ColumnNode, fields.len) };
        let vals = try unsafe { _.allocator.alloc(SqlValue, fields.len) };
        let i: usize = 0;
        while (i < fields.len) : (i += 1) {
            cols[i] = ColumnNode.create(fields[i].key);
            vals[i] = fields[i].value;
        }
        let rows = try unsafe { _.allocator.alloc(CoreNodePtr, 1) };
        rows[0] = try CoreNode.allocPrimitiveValueList(_.allocator, vals);
        let next = @as(@This(), _);
        next.node.columns = cols;
        next.node.values_node = ValuesNode.create(rows);
        next.node.default_values = false;
        return next;
    }

    fn valuesRows(row_fields: []const []const SqlField): InsertQueryBuilder! {
        if (row_fields.len == 0) return _.*;
        const first_row = row_fields[0];
        let cols = try unsafe { _.allocator.alloc(ColumnNode, first_row.len) };
        let c: usize = 0;
        while (c < first_row.len) : (c += 1) {
            cols[c] = ColumnNode.create(first_row[c].key);
        }
        let rows = try unsafe { _.allocator.alloc(CoreNodePtr, row_fields.len) };
        let r: usize = 0;
        while (r < row_fields.len) : (r += 1) {
            let vals = try unsafe { _.allocator.alloc(SqlValue, row_fields[r].len) };
            let k: usize = 0;
            while (k < row_fields[r].len) : (k += 1) {
                vals[k] = row_fields[r][k].value;
            }
            rows[r] = try CoreNode.allocPrimitiveValueList(_.allocator, vals);
        }
        let next = @as(@This(), _);
        next.node.columns = cols;
        next.node.values_node = ValuesNode.create(rows);
        next.node.default_values = false;
        return next;
    }

    fn valuesExprs(pairs: []const ColumnExprPair): InsertQueryBuilder! {
        let cols = try unsafe { _.allocator.alloc(ColumnNode, pairs.len) };
        let exprs = try unsafe { _.allocator.alloc(CoreNodePtr, pairs.len) };
        let i: usize = 0;
        while (i < pairs.len) : (i += 1) {
            cols[i] = ColumnNode.create(pairs[i].column);
            exprs[i] = pairs[i].expr;
        }
        let rows = try unsafe { _.allocator.alloc(CoreNodePtr, 1) };
        rows[0] = try CoreNode.allocValueList(_.allocator, exprs);
        let next = @as(@This(), _);
        next.node.columns = cols;
        next.node.values_node = ValuesNode.create(rows);
        next.node.default_values = false;
        return next;
    }

    fn defaultValues(): InsertQueryBuilder {
        let next = @as(@This(), _);
        next.node.default_values = true;
        next.node.values_node = null;
        next.node.values = null;
        return next;
    }

    fn expression(subquery: SelectQueryBuilder): InsertQueryBuilder! {
        const compiled = try subquery.compile();
        let sub = try CoreNode.allocSubquery(_.allocator, compiled.sql, compiled.parameters);
        sub.subquery.parenthesized = false;
        let next = @as(@This(), _);
        next.node.values = sub;
        next.node.values_node = null;
        next.node.default_values = false;
        return next;
    }

    fn ignore(): InsertQueryBuilder {
        let next = @as(@This(), _);
        next.node.ignore = true;
        return next;
    }

    fn orIgnore(): InsertQueryBuilder {
        let next = @as(@This(), _);
        next.node.or_ignore = true;
        return next;
    }

    fn orReplace(): InsertQueryBuilder {
        let next = @as(@This(), _);
        next.node.or_replace = true;
        return next;
    }

    fn onConflict(oc: OnConflictBuilder): InsertQueryBuilder {
        let next = @as(@This(), _);
        next.node.on_conflict = oc.toOperationNode();
        return next;
    }

    fn onConflictNode(oc: OnConflictNode): InsertQueryBuilder {
        let next = @as(@This(), _);
        next.node.on_conflict = oc;
        return next;
    }

    fn onDuplicateKeyUpdate(fields: []const SqlField): InsertQueryBuilder! {
        let upds = try unsafe { _.allocator.alloc(ColumnUpdateNode, fields.len) };
        let i: usize = 0;
        while (i < fields.len) : (i += 1) {
            const col_n = try CoreNode.allocColumn(_.allocator, ColumnNode.create(fields[i].key));
            const val_n = try CoreNode.allocValue(_.allocator, fields[i].value);
            upds[i] = ColumnUpdateNode.create(col_n, val_n);
        }
        let next = @as(@This(), _);
        next.node.on_duplicate_key = OnDuplicateKeyNode.create(upds);
        return next;
    }

    fn returning(col: string): InsertQueryBuilder! {
        const sel = try parseSelectExpression(_.allocator, col);
        let next = @as(@This(), _);
        const existing: []const SelectionNode = if (r := _.node.returning) r.selections else [];
        next.node.returning = ReturningNode.create(try appendSelection(_.allocator, existing, sel));
        return next;
    }

    fn returningMany(cols: []const string): InsertQueryBuilder! {
        let cur = _.*;
        let i: usize = 0;
        while (i < cols.len) : (i += 1) {
            cur = try cur.returning(cols[i]);
        }
        return cur;
    }

    fn returningAll(): InsertQueryBuilder! {
        const star = try CoreNode.allocSelectAll(_.allocator);
        let next = @as(@This(), _);
        const existing: []const SelectionNode = if (r := _.node.returning) r.selections else [];
        next.node.returning = ReturningNode.create(try appendSelection(_.allocator, existing, SelectionNode.create(star)));
        return next;
    }

    fn output(col: string): InsertQueryBuilder! {
        const sel = try parseSelectExpression(_.allocator, col);
        let next = @as(@This(), _);
        const existing: []const SelectionNode = if (o := _.node.output) o.selections else [];
        next.node.output = OutputNode.create(try appendSelection(_.allocator, existing, sel));
        return next;
    }

    fn outputAll(): InsertQueryBuilder! {
        const star = try CoreNode.allocSelectAll(_.allocator);
        let next = @as(@This(), _);
        const existing: []const SelectionNode = if (o := _.node.output) o.selections else [];
        next.node.output = OutputNode.create(try appendSelection(_.allocator, existing, SelectionNode.create(star)));
        return next;
    }

    fn top(n: i64): InsertQueryBuilder {
        let next = @as(@This(), _);
        next.node.top = TopNode.create(n);
        return next;
    }

    fn withCte(name: string, cte_query: SelectQueryBuilder): InsertQueryBuilder! {
        const compiled = try cte_query.compile();
        const sub = try CoreNode.allocSubquery(_.allocator, compiled.sql, compiled.parameters);
        const cte = CommonTableExpressionNode.create(CommonTableExpressionNameNode.create(name), sub);
        let next = @as(@This(), _);
        if (w := _.node.with_node) {
            next.node.with_node = try w.withExpression(_.allocator, cte, false);
        } else {
            let arr = try unsafe { _.allocator.alloc(CommonTableExpressionNode, 1) };
            arr[0] = cte;
            next.node.with_node = WithNode.create(arr, false);
        }
        return next;
    }

    fn explain(format: ExplainFormat): InsertQueryBuilder {
        let next = @as(@This(), _);
        next.node.explain = ExplainNode.create(format, null);
        return next;
    }

    fn toOperationNode(): OperationNode {
        return OperationNode.fromInsert(_.node);
    }

    fn compile(): CompiledQuery! {
        return try _.dialect.compile(_.allocator, _.toOperationNode());
    }

    fn compileWithTransformer(transformer: OperationNodeTransformer): CompiledQuery! {
        const transformed = try transformer.transformOperationNode(_.toOperationNode());
        return try _.dialect.compile(_.allocator, transformed);
    }
}

// ============================================================================
// UpdateQueryBuilder
// ============================================================================

pub struct UpdateQueryBuilder {
    allocator: std.mem.Allocator,
    dialect: Dialect,
    node: UpdateQueryNode,

    static fn create(allocator: std.mem.Allocator, dialect: Dialect, table: string): UpdateQueryBuilder! {
        const tbl = try parseTableExpression(allocator, table);
        return UpdateQueryBuilder{
            allocator: allocator,
            dialect: dialect,
            node: UpdateQueryNode.create(tbl),
        };
    }

    fn set(fields: []const SqlField): UpdateQueryBuilder! {
        let out = try unsafe { _.allocator.alloc(ColumnUpdateNode, _.node.updates.len + fields.len) };
        let i: usize = 0;
        while (i < _.node.updates.len) : (i += 1) {
            out[i] = _.node.updates[i];
        }
        let j: usize = 0;
        while (j < fields.len) : (j += 1) {
            const col_n = try CoreNode.allocColumn(_.allocator, ColumnNode.create(fields[j].key));
            const val_n = try CoreNode.allocValue(_.allocator, fields[j].value);
            out[_.node.updates.len + j] = ColumnUpdateNode.create(col_n, val_n);
        }
        let next = @as(@This(), _);
        next.node.updates = out;
        return next;
    }

    fn setColumn(col_name: string, val: SqlValue): UpdateQueryBuilder! {
        let pair = [SqlField{ key: col_name, value: val }];
        return try _.set(&pair);
    }

    fn setColumnExpr(col_name: string, expr: CoreNodePtr): UpdateQueryBuilder! {
        let out = try unsafe { _.allocator.alloc(ColumnUpdateNode, _.node.updates.len + 1) };
        let i: usize = 0;
        while (i < _.node.updates.len) : (i += 1) {
            out[i] = _.node.updates[i];
        }
        const col_n = try CoreNode.allocColumn(_.allocator, ColumnNode.create(col_name));
        out[_.node.updates.len] = ColumnUpdateNode.create(col_n, expr);
        let next = @as(@This(), _);
        next.node.updates = out;
        return next;
    }

    fn setColumnRef(col_name: string, rhs_col: string): UpdateQueryBuilder! {
        const rhs = try parseReferenceExpression(_.allocator, rhs_col);
        return try _.setColumnExpr(col_name, rhs);
    }

    fn from(table: string): UpdateQueryBuilder! {
        const tbl = try parseTableExpression(_.allocator, table);
        let next = @as(@This(), _);
        const existing: []const CoreNodePtr = if (f := _.node.from) f.froms else [];
        next.node.from = FromNode.create(try appendCoreNode(_.allocator, existing, tbl));
        return next;
    }

    fn addJoin(join_type: JoinType, table: string, col1: string, col2: string): UpdateQueryBuilder! {
        const tbl = try parseTableExpression(_.allocator, table);
        const lhs = try parseReferenceExpression(_.allocator, col1);
        const rhs = try parseReferenceExpression(_.allocator, col2);
        const cmp = try CoreNode.allocBinaryOp(_.allocator, lhs, "=", rhs);
        let next = @as(@This(), _);
        next.node.joins = try appendJoin(_.allocator, _.node.joins, JoinNode.createWithOn(join_type, tbl, cmp));
        return next;
    }

    fn innerJoin(table: string, col1: string, col2: string): UpdateQueryBuilder! {
        return try _.addJoin(.InnerJoin, table, col1, col2);
    }

    fn leftJoin(table: string, col1: string, col2: string): UpdateQueryBuilder! {
        return try _.addJoin(.LeftJoin, table, col1, col2);
    }

    fn where(col: string, op: string, val: SqlValue): UpdateQueryBuilder! {
        const lhs = try parseReferenceExpression(_.allocator, col);
        const rhs = try CoreNode.allocValue(_.allocator, val);
        const cmp = try CoreNode.allocBinaryOp(_.allocator, lhs, op, rhs);
        return try _.whereExpr(cmp);
    }

    fn whereRef(lhs_col: string, op: string, rhs_col: string): UpdateQueryBuilder! {
        const lhs = try parseReferenceExpression(_.allocator, lhs_col);
        const rhs = try parseReferenceExpression(_.allocator, rhs_col);
        const cmp = try CoreNode.allocBinaryOp(_.allocator, lhs, op, rhs);
        return try _.whereExpr(cmp);
    }

    fn whereExpr(expr: CoreNodePtr): UpdateQueryBuilder! {
        let next = @as(@This(), _);
        const existing: CoreNodePtr? = if (w := _.node.where) w.where else null;
        next.node.where = WhereNode.create(try combineWithAnd(_.allocator, existing, expr));
        return next;
    }

    fn orWhere(col: string, op: string, val: SqlValue): UpdateQueryBuilder! {
        const lhs = try parseReferenceExpression(_.allocator, col);
        const rhs = try CoreNode.allocValue(_.allocator, val);
        const cmp = try CoreNode.allocBinaryOp(_.allocator, lhs, op, rhs);
        let next = @as(@This(), _);
        const existing: CoreNodePtr? = if (w := _.node.where) w.where else null;
        next.node.where = WhereNode.create(try combineWithOr(_.allocator, existing, cmp));
        return next;
    }

    fn whereIn(col: string, values: []const SqlValue): UpdateQueryBuilder! {
        const eb = ExpressionBuilder.create(_.allocator);
        return try _.whereExpr(try eb.inList(col, values));
    }

    fn whereNull(col: string): UpdateQueryBuilder! {
        const eb = ExpressionBuilder.create(_.allocator);
        return try _.whereExpr(try eb.isNull(col));
    }

    fn whereNotNull(col: string): UpdateQueryBuilder! {
        const eb = ExpressionBuilder.create(_.allocator);
        return try _.whereExpr(try eb.isNotNull(col));
    }

    fn returning(col: string): UpdateQueryBuilder! {
        const sel = try parseSelectExpression(_.allocator, col);
        let next = @as(@This(), _);
        const existing: []const SelectionNode = if (r := _.node.returning) r.selections else [];
        next.node.returning = ReturningNode.create(try appendSelection(_.allocator, existing, sel));
        return next;
    }

    fn returningMany(cols: []const string): UpdateQueryBuilder! {
        let cur = _.*;
        let i: usize = 0;
        while (i < cols.len) : (i += 1) {
            cur = try cur.returning(cols[i]);
        }
        return cur;
    }

    fn returningAll(): UpdateQueryBuilder! {
        const star = try CoreNode.allocSelectAll(_.allocator);
        let next = @as(@This(), _);
        const existing: []const SelectionNode = if (r := _.node.returning) r.selections else [];
        next.node.returning = ReturningNode.create(try appendSelection(_.allocator, existing, SelectionNode.create(star)));
        return next;
    }

    fn output(col: string): UpdateQueryBuilder! {
        const sel = try parseSelectExpression(_.allocator, col);
        let next = @as(@This(), _);
        const existing: []const SelectionNode = if (o := _.node.output) o.selections else [];
        next.node.output = OutputNode.create(try appendSelection(_.allocator, existing, sel));
        return next;
    }

    fn orderBy(col: string, dir: OrderByDirection?): UpdateQueryBuilder! {
        const ref_n = try parseReferenceExpression(_.allocator, col);
        let next = @as(@This(), _);
        const existing: []const OrderByItemNode = if (ob := _.node.order_by) ob.items else [];
        next.node.order_by = OrderByNode.create(try appendOrderByItem(_.allocator, existing, OrderByItemNode.create(ref_n, dir)));
        return next;
    }

    fn limit(n: i64): UpdateQueryBuilder! {
        const val_node = try CoreNode.allocValue(_.allocator, SqlValue.fromInt(n));
        let next = @as(@This(), _);
        next.node.limit = LimitNode.create(val_node);
        return next;
    }

    fn top(n: i64): UpdateQueryBuilder {
        let next = @as(@This(), _);
        next.node.top = TopNode.create(n);
        return next;
    }

    fn explain(format: ExplainFormat): UpdateQueryBuilder {
        let next = @as(@This(), _);
        next.node.explain = ExplainNode.create(format, null);
        return next;
    }

    fn toOperationNode(): OperationNode {
        return OperationNode.fromUpdate(_.node);
    }

    fn compile(): CompiledQuery! {
        return try _.dialect.compile(_.allocator, _.toOperationNode());
    }

    fn compileWithTransformer(transformer: OperationNodeTransformer): CompiledQuery! {
        const transformed = try transformer.transformOperationNode(_.toOperationNode());
        return try _.dialect.compile(_.allocator, transformed);
    }
}

// ============================================================================
// DeleteQueryBuilder
// ============================================================================

pub struct DeleteQueryBuilder {
    allocator: std.mem.Allocator,
    dialect: Dialect,
    node: DeleteQueryNode,

    static fn create(allocator: std.mem.Allocator, dialect: Dialect, table: string): DeleteQueryBuilder! {
        let froms = try unsafe { allocator.alloc(CoreNodePtr, 1) };
        froms[0] = try parseTableExpression(allocator, table);
        return DeleteQueryBuilder{
            allocator: allocator,
            dialect: dialect,
            node: DeleteQueryNode.create(froms),
        };
    }

    fn using(table: string): DeleteQueryBuilder! {
        const tbl = try parseTableExpression(_.allocator, table);
        let next = @as(@This(), _);
        const existing: []const CoreNodePtr = if (u := _.node.using) u.tables else [];
        next.node.using = UsingNode.create(try appendCoreNode(_.allocator, existing, tbl));
        return next;
    }

    fn addJoin(join_type: JoinType, table: string, col1: string, col2: string): DeleteQueryBuilder! {
        const tbl = try parseTableExpression(_.allocator, table);
        const lhs = try parseReferenceExpression(_.allocator, col1);
        const rhs = try parseReferenceExpression(_.allocator, col2);
        const cmp = try CoreNode.allocBinaryOp(_.allocator, lhs, "=", rhs);
        let next = @as(@This(), _);
        next.node.joins = try appendJoin(_.allocator, _.node.joins, JoinNode.createWithOn(join_type, tbl, cmp));
        return next;
    }

    fn innerJoin(table: string, col1: string, col2: string): DeleteQueryBuilder! {
        return try _.addJoin(.InnerJoin, table, col1, col2);
    }

    fn leftJoin(table: string, col1: string, col2: string): DeleteQueryBuilder! {
        return try _.addJoin(.LeftJoin, table, col1, col2);
    }

    fn where(col: string, op: string, val: SqlValue): DeleteQueryBuilder! {
        const lhs = try parseReferenceExpression(_.allocator, col);
        const rhs = try CoreNode.allocValue(_.allocator, val);
        const cmp = try CoreNode.allocBinaryOp(_.allocator, lhs, op, rhs);
        return try _.whereExpr(cmp);
    }

    fn whereRef(lhs_col: string, op: string, rhs_col: string): DeleteQueryBuilder! {
        const lhs = try parseReferenceExpression(_.allocator, lhs_col);
        const rhs = try parseReferenceExpression(_.allocator, rhs_col);
        const cmp = try CoreNode.allocBinaryOp(_.allocator, lhs, op, rhs);
        return try _.whereExpr(cmp);
    }

    fn whereExpr(expr: CoreNodePtr): DeleteQueryBuilder! {
        let next = @as(@This(), _);
        const existing: CoreNodePtr? = if (w := _.node.where) w.where else null;
        next.node.where = WhereNode.create(try combineWithAnd(_.allocator, existing, expr));
        return next;
    }

    fn orWhere(col: string, op: string, val: SqlValue): DeleteQueryBuilder! {
        const lhs = try parseReferenceExpression(_.allocator, col);
        const rhs = try CoreNode.allocValue(_.allocator, val);
        const cmp = try CoreNode.allocBinaryOp(_.allocator, lhs, op, rhs);
        let next = @as(@This(), _);
        const existing: CoreNodePtr? = if (w := _.node.where) w.where else null;
        next.node.where = WhereNode.create(try combineWithOr(_.allocator, existing, cmp));
        return next;
    }

    fn whereIn(col: string, values: []const SqlValue): DeleteQueryBuilder! {
        const eb = ExpressionBuilder.create(_.allocator);
        return try _.whereExpr(try eb.inList(col, values));
    }

    fn whereNotIn(col: string, values: []const SqlValue): DeleteQueryBuilder! {
        const eb = ExpressionBuilder.create(_.allocator);
        return try _.whereExpr(try eb.notInList(col, values));
    }

    fn whereNull(col: string): DeleteQueryBuilder! {
        const eb = ExpressionBuilder.create(_.allocator);
        return try _.whereExpr(try eb.isNull(col));
    }

    fn whereNotNull(col: string): DeleteQueryBuilder! {
        const eb = ExpressionBuilder.create(_.allocator);
        return try _.whereExpr(try eb.isNotNull(col));
    }

    fn returning(col: string): DeleteQueryBuilder! {
        const sel = try parseSelectExpression(_.allocator, col);
        let next = @as(@This(), _);
        const existing: []const SelectionNode = if (r := _.node.returning) r.selections else [];
        next.node.returning = ReturningNode.create(try appendSelection(_.allocator, existing, sel));
        return next;
    }

    fn returningMany(cols: []const string): DeleteQueryBuilder! {
        let cur = _.*;
        let i: usize = 0;
        while (i < cols.len) : (i += 1) {
            cur = try cur.returning(cols[i]);
        }
        return cur;
    }

    fn returningAll(): DeleteQueryBuilder! {
        const star = try CoreNode.allocSelectAll(_.allocator);
        let next = @as(@This(), _);
        const existing: []const SelectionNode = if (r := _.node.returning) r.selections else [];
        next.node.returning = ReturningNode.create(try appendSelection(_.allocator, existing, SelectionNode.create(star)));
        return next;
    }

    fn output(col: string): DeleteQueryBuilder! {
        const sel = try parseSelectExpression(_.allocator, col);
        let next = @as(@This(), _);
        const existing: []const SelectionNode = if (o := _.node.output) o.selections else [];
        next.node.output = OutputNode.create(try appendSelection(_.allocator, existing, sel));
        return next;
    }

    fn orderBy(col: string, dir: OrderByDirection?): DeleteQueryBuilder! {
        const ref_n = try parseReferenceExpression(_.allocator, col);
        let next = @as(@This(), _);
        const existing: []const OrderByItemNode = if (ob := _.node.order_by) ob.items else [];
        next.node.order_by = OrderByNode.create(try appendOrderByItem(_.allocator, existing, OrderByItemNode.create(ref_n, dir)));
        return next;
    }

    fn limit(n: i64): DeleteQueryBuilder! {
        const val_node = try CoreNode.allocValue(_.allocator, SqlValue.fromInt(n));
        let next = @as(@This(), _);
        next.node.limit = LimitNode.create(val_node);
        return next;
    }

    fn top(n: i64): DeleteQueryBuilder {
        let next = @as(@This(), _);
        next.node.top = TopNode.create(n);
        return next;
    }

    fn explain(format: ExplainFormat): DeleteQueryBuilder {
        let next = @as(@This(), _);
        next.node.explain = ExplainNode.create(format, null);
        return next;
    }

    fn toOperationNode(): OperationNode {
        return OperationNode.fromDelete(_.node);
    }

    fn compile(): CompiledQuery! {
        return try _.dialect.compile(_.allocator, _.toOperationNode());
    }

    fn compileWithTransformer(transformer: OperationNodeTransformer): CompiledQuery! {
        const transformed = try transformer.transformOperationNode(_.toOperationNode());
        return try _.dialect.compile(_.allocator, transformed);
    }
}

// ============================================================================
// MergeQueryBuilder (SQL:2003 MERGE INTO)
// ============================================================================

pub struct MergeQueryBuilder {
    allocator: std.mem.Allocator,
    dialect: Dialect,
    node: MergeQueryNode,

    static fn create(allocator: std.mem.Allocator, dialect: Dialect, target_table: string): MergeQueryBuilder! {
        const tbl = try parseTableExpression(allocator, target_table);
        return MergeQueryBuilder{
            allocator: allocator,
            dialect: dialect,
            node: MergeQueryNode.create(tbl),
        };
    }

    fn using(source_table: string, col1: string, col2: string): MergeQueryBuilder! {
        const src = try parseTableExpression(_.allocator, source_table);
        const lhs = try parseReferenceExpression(_.allocator, col1);
        const rhs = try parseReferenceExpression(_.allocator, col2);
        const cmp = try CoreNode.allocBinaryOp(_.allocator, lhs, "=", rhs);
        let next = @as(@This(), _);
        next.node.using = JoinNode.createWithOn(.Using, src, cmp);
        return next;
    }

    fn appendWhen(clause: MergeWhenClause): MergeQueryBuilder! {
        let out = try unsafe { _.allocator.alloc(MergeWhenClause, _.node.whens.len + 1) };
        let i: usize = 0;
        while (i < _.node.whens.len) : (i += 1) {
            out[i] = _.node.whens[i];
        }
        out[_.node.whens.len] = clause;
        let next = @as(@This(), _);
        next.node.whens = out;
        return next;
    }

    fn whenMatchedThenDelete(): MergeQueryBuilder! {
        return try _.appendWhen(MergeWhenClause.create(MatchedNode.create(false, false), null, .Delete));
    }

    fn whenMatchedThenDoNothing(): MergeQueryBuilder! {
        return try _.appendWhen(MergeWhenClause.create(MatchedNode.create(false, false), null, .DoNothing));
    }

    fn whenMatchedThenUpdateSet(fields: []const SqlField): MergeQueryBuilder! {
        let upds = try unsafe { _.allocator.alloc(ColumnUpdateNode, fields.len) };
        let i: usize = 0;
        while (i < fields.len) : (i += 1) {
            const col_n = try CoreNode.allocColumn(_.allocator, ColumnNode.create(fields[i].key));
            const val_n = try CoreNode.allocValue(_.allocator, fields[i].value);
            upds[i] = ColumnUpdateNode.create(col_n, val_n);
        }
        let clause = MergeWhenClause.create(MatchedNode.create(false, false), null, .UpdateSet);
        clause.updates = upds;
        return try _.appendWhen(clause);
    }

    fn whenNotMatchedThenInsertValues(fields: []const SqlField): MergeQueryBuilder! {
        let cols = try unsafe { _.allocator.alloc(ColumnNode, fields.len) };
        let vals = try unsafe { _.allocator.alloc(CoreNodePtr, fields.len) };
        let i: usize = 0;
        while (i < fields.len) : (i += 1) {
            cols[i] = ColumnNode.create(fields[i].key);
            vals[i] = try CoreNode.allocValue(_.allocator, fields[i].value);
        }
        let clause = MergeWhenClause.create(MatchedNode.create(true, false), null, .InsertValues);
        clause.insert_columns = cols;
        clause.insert_values = vals;
        return try _.appendWhen(clause);
    }

    fn whenNotMatchedThenDoNothing(): MergeQueryBuilder! {
        return try _.appendWhen(MergeWhenClause.create(MatchedNode.create(true, false), null, .DoNothing));
    }

    fn whenNotMatchedBySourceThenDelete(): MergeQueryBuilder! {
        return try _.appendWhen(MergeWhenClause.create(MatchedNode.create(true, true), null, .Delete));
    }

    fn returningAll(): MergeQueryBuilder! {
        const star = try CoreNode.allocSelectAll(_.allocator);
        let next = @as(@This(), _);
        const existing: []const SelectionNode = if (r := _.node.returning) r.selections else [];
        next.node.returning = ReturningNode.create(try appendSelection(_.allocator, existing, SelectionNode.create(star)));
        return next;
    }

    fn toOperationNode(): OperationNode {
        return OperationNode.fromMerge(_.node);
    }

    fn compile(): CompiledQuery! {
        return try _.dialect.compile(_.allocator, _.toOperationNode());
    }
}

// ============================================================================
// WithSchema — Schema-Prefixed Query Factory
// ============================================================================

pub struct WithSchema {
    allocator: std.mem.Allocator,
    dialect: Dialect,
    schema_name: string,

    static fn create(allocator: std.mem.Allocator, dialect: Dialect, schema_name: string): WithSchema {
        return WithSchema{
            allocator: allocator,
            dialect: dialect,
            schema_name: schema_name,
        };
    }

    fn qualifyTable(table: string): string! {
        return try std.fmt.allocPrint(_.allocator, "{s}.{s}", .{ _.schema_name, table });
    }

    fn selectFrom(table: string): SelectQueryBuilder! {
        const qualified = try _.qualifyTable(table);
        return try SelectQueryBuilder.createFrom(_.allocator, _.dialect, qualified);
    }

    fn insertInto(table: string): InsertQueryBuilder! {
        const qualified = try _.qualifyTable(table);
        return InsertQueryBuilder.create(_.allocator, _.dialect, qualified);
    }

    fn replaceInto(table: string): InsertQueryBuilder! {
        const qualified = try _.qualifyTable(table);
        return InsertQueryBuilder.createReplace(_.allocator, _.dialect, qualified);
    }

    fn updateTable(table: string): UpdateQueryBuilder! {
        const qualified = try _.qualifyTable(table);
        return try UpdateQueryBuilder.create(_.allocator, _.dialect, qualified);
    }

    fn deleteFrom(table: string): DeleteQueryBuilder! {
        const qualified = try _.qualifyTable(table);
        return try DeleteQueryBuilder.create(_.allocator, _.dialect, qualified);
    }

    fn mergeInto(table: string): MergeQueryBuilder! {
        const qualified = try _.qualifyTable(table);
        return try MergeQueryBuilder.create(_.allocator, _.dialect, qualified);
    }
}
