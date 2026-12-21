// SelectQueryBuilder, JoinBuilder, OrderByItemBuilder, and NoResultError for kysely.
// Implements the complete immutable fluent SELECT query builder API including projections,
// DISTINCT / DISTINCT ON, FROM, all JOIN types, WHERE / OR WHERE / IN / NULL / BETWEEN /
// EXISTS, GROUP BY, HAVING, ORDER BY, LIMIT / OFFSET / FETCH / TOP, set operations
// (UNION / INTERSECT / EXCEPT), row-level locking (FOR UPDATE / FOR SHARE / SKIP LOCKED /
// NOWAIT), CTEs (WITH / WITH RECURSIVE), EXPLAIN, and execution helpers.

import { strEq } from "cap:ascii";
import {
    SqlValue,
    SqlRow,
    QueryResult,
    IdentifierNode,
    TableNode,
    ColumnNode,
    ReferenceNode,
    SelectionNode,
    RawNode,
    WhereNode,
    HavingNode,
    FromNode,
    JoinNode,
    JoinType,
    OnNode,
    OrderByNode,
    OrderByItemNode,
    OrderByDirection,
    OrderByNulls,
    GroupByNode,
    GroupByItemNode,
    LimitNode,
    OffsetNode,
    FetchNode,
    FetchModifier,
    TopNode,
    DistinctOnNode,
    SelectModifierNode,
    SelectModifierKind,
    CoreNode,
    CoreNodePtr,
    parseTableExpression,
    parseSelectExpression,
    parseReferenceExpression,
    combineWithAnd,
    combineWithOr,
    appendCoreNode,
} from "./operation_nodes_core.cp";
import {
    CommonTableExpressionNameNode,
    CommonTableExpressionNode,
    SetOperatorKind,
    SetOperationNode,
    ExplainFormat,
    ExplainNode,
    SelectQueryNode,
} from "./operation_nodes_dml.cp";
import { OperationNode, OperationNodeTransformer } from "./node_visitor.cp";
import { CompiledQuery } from "./query_compiler.cp";
import { Dialect } from "./dialects.cp";
import { ExpressionBuilder } from "./expression.cp";
const std = @import("std");

// ============================================================================
// Errors
// ============================================================================

pub err SelectError {
    NoResult,
    EmptyQuery,
}

// ============================================================================
// OrderByItemBuilder
// ============================================================================

pub struct OrderByItemBuilder {
    item: OrderByItemNode,

    static fn create(expr: CoreNodePtr): OrderByItemBuilder {
        return OrderByItemBuilder{
            item: OrderByItemNode.create(expr, null),
        };
    }

    static fn createCol(allocator: std.mem.Allocator, col: string): OrderByItemBuilder! {
        const ref_n = try parseReferenceExpression(allocator, col);
        return OrderByItemBuilder.create(ref_n);
    }

    fn asc(): OrderByItemBuilder {
        let next = @as(@This(), _);
        next.item.direction = .Asc;
        return next;
    }

    fn desc(): OrderByItemBuilder {
        let next = @as(@This(), _);
        next.item.direction = .Desc;
        return next;
    }

    fn nullsFirst(): OrderByItemBuilder {
        let next = @as(@This(), _);
        next.item.nulls = .First;
        return next;
    }

    fn nullsLast(): OrderByItemBuilder {
        let next = @as(@This(), _);
        next.item.nulls = .Last;
        return next;
    }

    fn collate(collation: string): OrderByItemBuilder {
        let next = @as(@This(), _);
        next.item.collation = IdentifierNode.create(collation);
        return next;
    }

    fn toOperationNode(): OrderByItemNode {
        return _.item;
    }
}

// ============================================================================
// JoinBuilder — Composable Multi-Condition JOIN ON Builder
// ============================================================================

pub struct JoinBuilder {
    allocator: std.mem.Allocator,
    join_type: JoinType,
    table: CoreNodePtr,
    on_expr: CoreNodePtr? = null,

    static fn create(allocator: std.mem.Allocator, join_type: JoinType, table_str: string): JoinBuilder! {
        const tbl = try parseTableExpression(allocator, table_str);
        return JoinBuilder{
            allocator: allocator,
            join_type: join_type,
            table: tbl,
            on_expr: null,
        };
    }

    static fn createWithTableNode(allocator: std.mem.Allocator, join_type: JoinType, table: CoreNodePtr): JoinBuilder {
        return JoinBuilder{
            allocator: allocator,
            join_type: join_type,
            table: table,
            on_expr: null,
        };
    }

    fn onRef(lhs_col: string, op: string, rhs_col: string): JoinBuilder! {
        const lhs = try parseReferenceExpression(_.allocator, lhs_col);
        const rhs = try parseReferenceExpression(_.allocator, rhs_col);
        const cmp = try CoreNode.allocBinaryOp(_.allocator, lhs, op, rhs);
        let next = @as(@This(), _);
        next.on_expr = try combineWithAnd(_.allocator, _.on_expr, cmp);
        return next;
    }

    fn onVal(lhs_col: string, op: string, rhs_val: SqlValue): JoinBuilder! {
        const lhs = try parseReferenceExpression(_.allocator, lhs_col);
        const rhs = try CoreNode.allocValue(_.allocator, rhs_val);
        const cmp = try CoreNode.allocBinaryOp(_.allocator, lhs, op, rhs);
        let next = @as(@This(), _);
        next.on_expr = try combineWithAnd(_.allocator, _.on_expr, cmp);
        return next;
    }

    fn onExpr(expr: CoreNodePtr): JoinBuilder! {
        let next = @as(@This(), _);
        next.on_expr = try combineWithAnd(_.allocator, _.on_expr, expr);
        return next;
    }

    fn orOnRef(lhs_col: string, op: string, rhs_col: string): JoinBuilder! {
        const lhs = try parseReferenceExpression(_.allocator, lhs_col);
        const rhs = try parseReferenceExpression(_.allocator, rhs_col);
        const cmp = try CoreNode.allocBinaryOp(_.allocator, lhs, op, rhs);
        let next = @as(@This(), _);
        next.on_expr = try combineWithOr(_.allocator, _.on_expr, cmp);
        return next;
    }

    fn orOnVal(lhs_col: string, op: string, rhs_val: SqlValue): JoinBuilder! {
        const lhs = try parseReferenceExpression(_.allocator, lhs_col);
        const rhs = try CoreNode.allocValue(_.allocator, rhs_val);
        const cmp = try CoreNode.allocBinaryOp(_.allocator, lhs, op, rhs);
        let next = @as(@This(), _);
        next.on_expr = try combineWithOr(_.allocator, _.on_expr, cmp);
        return next;
    }

    fn onTrue(): JoinBuilder! {
        const true_node = try CoreNode.allocRawSql(_.allocator, "true");
        let next = @as(@This(), _);
        next.on_expr = try combineWithAnd(_.allocator, _.on_expr, true_node);
        return next;
    }

    fn toJoinNode(): JoinNode {
        if (expr := _.on_expr) {
            return JoinNode.createWithOn(_.join_type, _.table, expr);
        }
        return JoinNode.create(_.join_type, _.table);
    }
}

// ============================================================================
// SelectQueryBuilder
// ============================================================================

pub struct SelectQueryBuilder {
    allocator: std.mem.Allocator,
    dialect: Dialect,
    node: SelectQueryNode,

    static fn create(allocator: std.mem.Allocator, dialect: Dialect): SelectQueryBuilder {
        return SelectQueryBuilder{
            allocator: allocator,
            dialect: dialect,
            node: SelectQueryNode.create(),
        };
    }

    static fn createFrom(allocator: std.mem.Allocator, dialect: Dialect, table: string): SelectQueryBuilder! {
        let froms = try unsafe { allocator.alloc(CoreNodePtr, 1) };
        froms[0] = try parseTableExpression(allocator, table);
        return SelectQueryBuilder{
            allocator: allocator,
            dialect: dialect,
            node: SelectQueryNode.createFrom(froms),
        };
    }

    static fn createFromTables(allocator: std.mem.Allocator, dialect: Dialect, tables: []const string): SelectQueryBuilder! {
        let froms = try unsafe { allocator.alloc(CoreNodePtr, tables.len) };
        let i: usize = 0;
        while (i < tables.len) : (i += 1) {
            froms[i] = try parseTableExpression(allocator, tables[i]);
        }
        return SelectQueryBuilder{
            allocator: allocator,
            dialect: dialect,
            node: SelectQueryNode.createFrom(froms),
        };
    }

    static fn createFromNode(allocator: std.mem.Allocator, dialect: Dialect, from_node: CoreNodePtr): SelectQueryBuilder! {
        let froms = try unsafe { allocator.alloc(CoreNodePtr, 1) };
        froms[0] = from_node;
        return SelectQueryBuilder{
            allocator: allocator,
            dialect: dialect,
            node: SelectQueryNode.createFrom(froms),
        };
    }

    // ------------------------------------------------------------------------
    // Projections (SELECT / DISTINCT / DISTINCT ON)
    // ------------------------------------------------------------------------

    fn select(col: string): SelectQueryBuilder! {
        const sel = try parseSelectExpression(_.allocator, col);
        let next = @as(@This(), _);
        next.node = try _.node.cloneWithSelection(_.allocator, sel);
        return next;
    }

    fn selectMany(cols: []const string): SelectQueryBuilder! {
        let sels = try unsafe { _.allocator.alloc(SelectionNode, cols.len) };
        let i: usize = 0;
        while (i < cols.len) : (i += 1) {
            sels[i] = try parseSelectExpression(_.allocator, cols[i]);
        }
        let next = @as(@This(), _);
        next.node = try _.node.cloneWithSelections(_.allocator, sels);
        return next;
    }

    fn selectExpr(expr: CoreNodePtr): SelectQueryBuilder! {
        let next = @as(@This(), _);
        next.node = try _.node.cloneWithSelection(_.allocator, SelectionNode.create(expr));
        return next;
    }

    fn selectExprAs(expr: CoreNodePtr, alias_name: string): SelectQueryBuilder! {
        const aliased = try CoreNode.allocAlias(_.allocator, expr, alias_name);
        return try _.selectExpr(aliased);
    }

    fn selectRaw(sql_text: string): SelectQueryBuilder! {
        const raw_n = try CoreNode.allocRawSql(_.allocator, sql_text);
        return try _.selectExpr(raw_n);
    }

    fn selectAll(): SelectQueryBuilder! {
        const star = try CoreNode.allocSelectAll(_.allocator);
        return try _.selectExpr(star);
    }

    fn selectAllFrom(table_name: string): SelectQueryBuilder! {
        const tbl = TableNode.create(table_name);
        const ref_n = try CoreNode.allocReference(_.allocator, ReferenceNode.createSelectAll(tbl));
        return try _.selectExpr(ref_n);
    }

    fn clearSelect(): SelectQueryBuilder {
        let next = @as(@This(), _);
        next.node.selections = [];
        return next;
    }

    fn distinct(): SelectQueryBuilder! {
        let next = @as(@This(), _);
        next.node = try _.node.cloneWithFrontModifier(_.allocator, SelectModifierNode.create(.Distinct));
        return next;
    }

    fn distinctOn(cols: []const string): SelectQueryBuilder! {
        let items = try unsafe { _.allocator.alloc(CoreNodePtr, cols.len) };
        let i: usize = 0;
        while (i < cols.len) : (i += 1) {
            items[i] = try parseReferenceExpression(_.allocator, cols[i]);
        }
        let next = @as(@This(), _);
        next.node = _.node.cloneWithDistinctOn(DistinctOnNode.create(items));
        return next;
    }

    // ------------------------------------------------------------------------
    // FROM & Subquery FROM
    // ------------------------------------------------------------------------

    fn from(table: string): SelectQueryBuilder! {
        const tbl = try parseTableExpression(_.allocator, table);
        let next = @as(@This(), _);
        const existing: []const CoreNodePtr = if (f := _.node.from) f.froms else [];
        next.node.from = FromNode.create(try appendCoreNode(_.allocator, existing, tbl));
        return next;
    }

    fn fromSubquery(sub: SelectQueryBuilder, alias_name: string): SelectQueryBuilder! {
        const compiled = try sub.compile();
        const sub_node = try CoreNode.allocSubquery(_.allocator, compiled.sql, compiled.parameters);
        const aliased = try CoreNode.allocAlias(_.allocator, sub_node, alias_name);
        let next = @as(@This(), _);
        const existing: []const CoreNodePtr = if (f := _.node.from) f.froms else [];
        next.node.from = FromNode.create(try appendCoreNode(_.allocator, existing, aliased));
        return next;
    }

    // ------------------------------------------------------------------------
    // JOIN Clauses
    // ------------------------------------------------------------------------

    fn addJoin(join_type: JoinType, table: string, col1: string, col2: string): SelectQueryBuilder! {
        const tbl = try parseTableExpression(_.allocator, table);
        const lhs = try parseReferenceExpression(_.allocator, col1);
        const rhs = try parseReferenceExpression(_.allocator, col2);
        const cmp = try CoreNode.allocBinaryOp(_.allocator, lhs, "=", rhs);
        const jn = JoinNode.createWithOn(join_type, tbl, cmp);
        let next = @as(@This(), _);
        next.node = try _.node.cloneWithJoin(_.allocator, jn);
        return next;
    }

    fn addJoinNode(jn: JoinNode): SelectQueryBuilder! {
        let next = @as(@This(), _);
        next.node = try _.node.cloneWithJoin(_.allocator, jn);
        return next;
    }

    fn innerJoin(table: string, col1: string, col2: string): SelectQueryBuilder! {
        return try _.addJoin(.InnerJoin, table, col1, col2);
    }

    fn leftJoin(table: string, col1: string, col2: string): SelectQueryBuilder! {
        return try _.addJoin(.LeftJoin, table, col1, col2);
    }

    fn rightJoin(table: string, col1: string, col2: string): SelectQueryBuilder! {
        return try _.addJoin(.RightJoin, table, col1, col2);
    }

    fn fullJoin(table: string, col1: string, col2: string): SelectQueryBuilder! {
        return try _.addJoin(.FullJoin, table, col1, col2);
    }

    fn crossJoin(table: string): SelectQueryBuilder! {
        const tbl = try parseTableExpression(_.allocator, table);
        return try _.addJoinNode(JoinNode.create(.CrossJoin, tbl));
    }

    fn innerJoinLateral(sub: SelectQueryBuilder, alias_name: string): SelectQueryBuilder! {
        const compiled = try sub.compile();
        const sub_node = try CoreNode.allocSubquery(_.allocator, compiled.sql, compiled.parameters);
        const aliased = try CoreNode.allocAlias(_.allocator, sub_node, alias_name);
        const true_on = try CoreNode.allocRawSql(_.allocator, "true");
        return try _.addJoinNode(JoinNode.createWithOn(.LateralInnerJoin, aliased, true_on));
    }

    fn leftJoinLateral(sub: SelectQueryBuilder, alias_name: string): SelectQueryBuilder! {
        const compiled = try sub.compile();
        const sub_node = try CoreNode.allocSubquery(_.allocator, compiled.sql, compiled.parameters);
        const aliased = try CoreNode.allocAlias(_.allocator, sub_node, alias_name);
        const true_on = try CoreNode.allocRawSql(_.allocator, "true");
        return try _.addJoinNode(JoinNode.createWithOn(.LateralLeftJoin, aliased, true_on));
    }

    fn crossJoinLateral(sub: SelectQueryBuilder, alias_name: string): SelectQueryBuilder! {
        const compiled = try sub.compile();
        const sub_node = try CoreNode.allocSubquery(_.allocator, compiled.sql, compiled.parameters);
        const aliased = try CoreNode.allocAlias(_.allocator, sub_node, alias_name);
        return try _.addJoinNode(JoinNode.create(.LateralCrossJoin, aliased));
    }

    // ------------------------------------------------------------------------
    // WHERE Clauses
    // ------------------------------------------------------------------------

    fn where(col: string, op: string, val: SqlValue): SelectQueryBuilder! {
        const lhs = try parseReferenceExpression(_.allocator, col);
        const rhs = try CoreNode.allocValue(_.allocator, val);
        const cmp = try CoreNode.allocBinaryOp(_.allocator, lhs, op, rhs);
        let next = @as(@This(), _);
        next.node = try _.node.cloneWithWhere(_.allocator, cmp);
        return next;
    }

    fn whereRef(lhs_col: string, op: string, rhs_col: string): SelectQueryBuilder! {
        const lhs = try parseReferenceExpression(_.allocator, lhs_col);
        const rhs = try parseReferenceExpression(_.allocator, rhs_col);
        const cmp = try CoreNode.allocBinaryOp(_.allocator, lhs, op, rhs);
        let next = @as(@This(), _);
        next.node = try _.node.cloneWithWhere(_.allocator, cmp);
        return next;
    }

    fn whereExpr(expr: CoreNodePtr): SelectQueryBuilder! {
        let next = @as(@This(), _);
        next.node = try _.node.cloneWithWhere(_.allocator, expr);
        return next;
    }

    fn orWhere(col: string, op: string, val: SqlValue): SelectQueryBuilder! {
        const lhs = try parseReferenceExpression(_.allocator, col);
        const rhs = try CoreNode.allocValue(_.allocator, val);
        const cmp = try CoreNode.allocBinaryOp(_.allocator, lhs, op, rhs);
        return try _.orWhereExpr(cmp);
    }

    fn orWhereRef(lhs_col: string, op: string, rhs_col: string): SelectQueryBuilder! {
        const lhs = try parseReferenceExpression(_.allocator, lhs_col);
        const rhs = try parseReferenceExpression(_.allocator, rhs_col);
        const cmp = try CoreNode.allocBinaryOp(_.allocator, lhs, op, rhs);
        return try _.orWhereExpr(cmp);
    }

    fn orWhereExpr(expr: CoreNodePtr): SelectQueryBuilder! {
        let next = @as(@This(), _);
        const existing: CoreNodePtr? = if (w := _.node.where) w.where else null;
        const combined = try combineWithOr(_.allocator, existing, expr);
        next.node.where = WhereNode.create(combined);
        return next;
    }

    fn whereIn(col: string, values: []const SqlValue): SelectQueryBuilder! {
        const eb = ExpressionBuilder.create(_.allocator);
        return try _.whereExpr(try eb.inList(col, values));
    }

    fn whereNotIn(col: string, values: []const SqlValue): SelectQueryBuilder! {
        const eb = ExpressionBuilder.create(_.allocator);
        return try _.whereExpr(try eb.notInList(col, values));
    }

    fn whereInSubquery(col: string, sub: SelectQueryBuilder): SelectQueryBuilder! {
        const lhs = try parseReferenceExpression(_.allocator, col);
        const compiled = try sub.compile();
        const rhs = try CoreNode.allocSubquery(_.allocator, compiled.sql, compiled.parameters);
        const cmp = try CoreNode.allocBinaryOp(_.allocator, lhs, "in", rhs);
        return try _.whereExpr(cmp);
    }

    fn whereNull(col: string): SelectQueryBuilder! {
        const eb = ExpressionBuilder.create(_.allocator);
        return try _.whereExpr(try eb.isNull(col));
    }

    fn whereNotNull(col: string): SelectQueryBuilder! {
        const eb = ExpressionBuilder.create(_.allocator);
        return try _.whereExpr(try eb.isNotNull(col));
    }

    fn whereBetween(col: string, low: SqlValue, high: SqlValue): SelectQueryBuilder! {
        const eb = ExpressionBuilder.create(_.allocator);
        return try _.whereExpr(try eb.between(col, low, high));
    }

    fn whereLike(col: string, pattern: string): SelectQueryBuilder! {
        const eb = ExpressionBuilder.create(_.allocator);
        return try _.whereExpr(try eb.like(col, pattern));
    }

    fn whereILike(col: string, pattern: string): SelectQueryBuilder! {
        const eb = ExpressionBuilder.create(_.allocator);
        return try _.whereExpr(try eb.ilike(col, pattern));
    }

    fn whereExists(sub: SelectQueryBuilder): SelectQueryBuilder! {
        const compiled = try sub.compile();
        const eb = ExpressionBuilder.create(_.allocator);
        return try _.whereExpr(try eb.exists(compiled));
    }

    fn whereNotExists(sub: SelectQueryBuilder): SelectQueryBuilder! {
        const compiled = try sub.compile();
        const eb = ExpressionBuilder.create(_.allocator);
        return try _.whereExpr(try eb.notExists(compiled));
    }

    fn clearWhere(): SelectQueryBuilder {
        let next = @as(@This(), _);
        next.node.where = null;
        return next;
    }

    // ------------------------------------------------------------------------
    // GROUP BY & HAVING
    // ------------------------------------------------------------------------

    fn groupBy(col: string): SelectQueryBuilder! {
        const ref_n = try parseReferenceExpression(_.allocator, col);
        let next = @as(@This(), _);
        next.node = try _.node.cloneWithGroupByItem(_.allocator, GroupByItemNode.create(ref_n));
        return next;
    }

    fn groupByMany(cols: []const string): SelectQueryBuilder! {
        let cur = _.*;
        let i: usize = 0;
        while (i < cols.len) : (i += 1) {
            cur = try cur.groupBy(cols[i]);
        }
        return cur;
    }

    fn groupByExpr(expr: CoreNodePtr): SelectQueryBuilder! {
        let next = @as(@This(), _);
        next.node = try _.node.cloneWithGroupByItem(_.allocator, GroupByItemNode.create(expr));
        return next;
    }

    fn clearGroupBy(): SelectQueryBuilder {
        let next = @as(@This(), _);
        next.node.group_by = null;
        return next;
    }

    fn having(col: string, op: string, val: SqlValue): SelectQueryBuilder! {
        const lhs = try parseReferenceExpression(_.allocator, col);
        const rhs = try CoreNode.allocValue(_.allocator, val);
        const cmp = try CoreNode.allocBinaryOp(_.allocator, lhs, op, rhs);
        let next = @as(@This(), _);
        next.node = try _.node.cloneWithHaving(_.allocator, cmp);
        return next;
    }

    fn havingRef(lhs_col: string, op: string, rhs_col: string): SelectQueryBuilder! {
        const lhs = try parseReferenceExpression(_.allocator, lhs_col);
        const rhs = try parseReferenceExpression(_.allocator, rhs_col);
        const cmp = try CoreNode.allocBinaryOp(_.allocator, lhs, op, rhs);
        let next = @as(@This(), _);
        next.node = try _.node.cloneWithHaving(_.allocator, cmp);
        return next;
    }

    fn havingExpr(expr: CoreNodePtr): SelectQueryBuilder! {
        let next = @as(@This(), _);
        next.node = try _.node.cloneWithHaving(_.allocator, expr);
        return next;
    }

    fn orHavingExpr(expr: CoreNodePtr): SelectQueryBuilder! {
        let next = @as(@This(), _);
        const existing: CoreNodePtr? = if (h := _.node.having) h.having else null;
        const combined = try combineWithOr(_.allocator, existing, expr);
        next.node.having = HavingNode.create(combined);
        return next;
    }

    // ------------------------------------------------------------------------
    // ORDER BY
    // ------------------------------------------------------------------------

    fn orderBy(col: string, dir: OrderByDirection?): SelectQueryBuilder! {
        const ref_n = try parseReferenceExpression(_.allocator, col);
        let next = @as(@This(), _);
        next.node = try _.node.cloneWithOrderByItem(_.allocator, OrderByItemNode.create(ref_n, dir));
        return next;
    }

    fn orderByAsc(col: string): SelectQueryBuilder! {
        return try _.orderBy(col, .Asc);
    }

    fn orderByDesc(col: string): SelectQueryBuilder! {
        return try _.orderBy(col, .Desc);
    }

    fn orderByItem(item: OrderByItemNode): SelectQueryBuilder! {
        let next = @as(@This(), _);
        next.node = try _.node.cloneWithOrderByItem(_.allocator, item);
        return next;
    }

    fn orderByExpr(expr: CoreNodePtr, dir: OrderByDirection?): SelectQueryBuilder! {
        let next = @as(@This(), _);
        next.node = try _.node.cloneWithOrderByItem(_.allocator, OrderByItemNode.create(expr, dir));
        return next;
    }

    fn clearOrderBy(): SelectQueryBuilder {
        let next = @as(@This(), _);
        next.node.order_by = null;
        return next;
    }

    // ------------------------------------------------------------------------
    // LIMIT / OFFSET / FETCH / TOP
    // ------------------------------------------------------------------------

    fn limit(n: i64): SelectQueryBuilder! {
        const val_node = try CoreNode.allocValue(_.allocator, SqlValue.fromInt(n));
        let next = @as(@This(), _);
        next.node = _.node.cloneWithLimit(LimitNode.create(val_node));
        return next;
    }

    fn limitImmediate(n: i64): SelectQueryBuilder! {
        const val_node = try CoreNode.allocImmediateValue(_.allocator, SqlValue.fromInt(n));
        let next = @as(@This(), _);
        next.node = _.node.cloneWithLimit(LimitNode.create(val_node));
        return next;
    }

    fn clearLimit(): SelectQueryBuilder {
        let next = @as(@This(), _);
        next.node.limit = null;
        return next;
    }

    fn offset(n: i64): SelectQueryBuilder! {
        const val_node = try CoreNode.allocValue(_.allocator, SqlValue.fromInt(n));
        let next = @as(@This(), _);
        next.node = _.node.cloneWithOffset(OffsetNode.create(val_node));
        return next;
    }

    fn offsetImmediate(n: i64): SelectQueryBuilder! {
        const val_node = try CoreNode.allocImmediateValue(_.allocator, SqlValue.fromInt(n));
        let next = @as(@This(), _);
        next.node = _.node.cloneWithOffset(OffsetNode.create(val_node));
        return next;
    }

    fn clearOffset(): SelectQueryBuilder {
        let next = @as(@This(), _);
        next.node.offset = null;
        return next;
    }

    fn fetch(row_count: i64, modifier: FetchModifier): SelectQueryBuilder! {
        const val_node = try CoreNode.allocValue(_.allocator, SqlValue.fromInt(row_count));
        let next = @as(@This(), _);
        next.node = _.node.cloneWithFetch(FetchNode.create(val_node, modifier));
        return next;
    }

    fn top(n: i64): SelectQueryBuilder {
        let next = @as(@This(), _);
        next.node = _.node.cloneWithTop(TopNode.create(n));
        return next;
    }

    fn topPercent(n: i64, with_ties: bool): SelectQueryBuilder {
        let next = @as(@This(), _);
        next.node = _.node.cloneWithTop(TopNode.createWithModifiers(n, true, with_ties));
        return next;
    }

    // ------------------------------------------------------------------------
    // Set Operations (UNION / INTERSECT / EXCEPT)
    // ------------------------------------------------------------------------

    fn addSetOp(op: SetOperatorKind, other: SelectQueryBuilder, all: bool): SelectQueryBuilder! {
        const compiled = try other.compile();
        let sub = try CoreNode.allocSubquery(_.allocator, compiled.sql, compiled.parameters);
        sub.subquery.parenthesized = false;
        let next = @as(@This(), _);
        next.node = try _.node.cloneWithSetOperation(_.allocator, SetOperationNode.create(op, sub, all));
        return next;
    }

    fn unionQuery(other: SelectQueryBuilder): SelectQueryBuilder! {
        return try _.addSetOp(.Union, other, false);
    }

    fn unionAll(other: SelectQueryBuilder): SelectQueryBuilder! {
        return try _.addSetOp(.Union, other, true);
    }

    fn intersect(other: SelectQueryBuilder): SelectQueryBuilder! {
        return try _.addSetOp(.Intersect, other, false);
    }

    fn intersectAll(other: SelectQueryBuilder): SelectQueryBuilder! {
        return try _.addSetOp(.Intersect, other, true);
    }

    fn except(other: SelectQueryBuilder): SelectQueryBuilder! {
        return try _.addSetOp(.Except, other, false);
    }

    fn exceptAll(other: SelectQueryBuilder): SelectQueryBuilder! {
        return try _.addSetOp(.Except, other, true);
    }

    // ------------------------------------------------------------------------
    // Row-Level Locking & Modifiers
    // ------------------------------------------------------------------------

    fn forUpdate(): SelectQueryBuilder! {
        let next = @as(@This(), _);
        next.node = try _.node.cloneWithEndModifier(_.allocator, SelectModifierNode.create(.ForUpdate));
        return next;
    }

    fn forShare(): SelectQueryBuilder! {
        let next = @as(@This(), _);
        next.node = try _.node.cloneWithEndModifier(_.allocator, SelectModifierNode.create(.ForShare));
        return next;
    }

    fn forKeyShare(): SelectQueryBuilder! {
        let next = @as(@This(), _);
        next.node = try _.node.cloneWithEndModifier(_.allocator, SelectModifierNode.create(.ForKeyShare));
        return next;
    }

    fn forNoKeyUpdate(): SelectQueryBuilder! {
        let next = @as(@This(), _);
        next.node = try _.node.cloneWithEndModifier(_.allocator, SelectModifierNode.create(.ForNoKeyUpdate));
        return next;
    }

    fn skipLocked(): SelectQueryBuilder! {
        let next = @as(@This(), _);
        next.node = try _.node.cloneWithEndModifier(_.allocator, SelectModifierNode.create(.SkipLocked));
        return next;
    }

    fn noWait(): SelectQueryBuilder! {
        let next = @as(@This(), _);
        next.node = try _.node.cloneWithEndModifier(_.allocator, SelectModifierNode.create(.NoWait));
        return next;
    }

    fn modifyFront(raw_sql: string): SelectQueryBuilder! {
        const raw_n = try RawNode.createWithSqlAlloc(_.allocator, raw_sql);
        let next = @as(@This(), _);
        next.node = try _.node.cloneWithFrontModifier(_.allocator, SelectModifierNode.createRaw(raw_n));
        return next;
    }

    fn modifyEnd(raw_sql: string): SelectQueryBuilder! {
        const raw_n = try RawNode.createWithSqlAlloc(_.allocator, raw_sql);
        let next = @as(@This(), _);
        next.node = try _.node.cloneWithEndModifier(_.allocator, SelectModifierNode.createRaw(raw_n));
        return next;
    }

    // ------------------------------------------------------------------------
    // CTEs (WITH / WITH RECURSIVE) & EXPLAIN
    // ------------------------------------------------------------------------

    fn withCte(name: string, cte_query: SelectQueryBuilder): SelectQueryBuilder! {
        const compiled = try cte_query.compile();
        const sub = try CoreNode.allocSubquery(_.allocator, compiled.sql, compiled.parameters);
        const cte = CommonTableExpressionNode.create(CommonTableExpressionNameNode.create(name), sub);
        let next = @as(@This(), _);
        next.node = try _.node.cloneWithCte(_.allocator, cte, false);
        return next;
    }

    fn withRecursive(name: string, cte_query: SelectQueryBuilder): SelectQueryBuilder! {
        const compiled = try cte_query.compile();
        const sub = try CoreNode.allocSubquery(_.allocator, compiled.sql, compiled.parameters);
        const cte = CommonTableExpressionNode.create(CommonTableExpressionNameNode.create(name), sub);
        let next = @as(@This(), _);
        next.node = try _.node.cloneWithCte(_.allocator, cte, true);
        return next;
    }

    fn withMaterialized(name: string, cte_query: SelectQueryBuilder, materialized: bool): SelectQueryBuilder! {
        const compiled = try cte_query.compile();
        const sub = try CoreNode.allocSubquery(_.allocator, compiled.sql, compiled.parameters);
        const cte = CommonTableExpressionNode.createMaterialized(CommonTableExpressionNameNode.create(name), sub, materialized);
        let next = @as(@This(), _);
        next.node = try _.node.cloneWithCte(_.allocator, cte, false);
        return next;
    }

    fn explain(format: ExplainFormat): SelectQueryBuilder {
        let next = @as(@This(), _);
        next.node.explain = ExplainNode.create(format, null);
        return next;
    }

    // ------------------------------------------------------------------------
    // Compilation & Subquery Export
    // ------------------------------------------------------------------------

    fn toOperationNode(): OperationNode {
        return OperationNode.fromSelect(_.node);
    }

    fn compile(): CompiledQuery! {
        return try _.dialect.compile(_.allocator, _.toOperationNode());
    }

    fn compileWithTransformer(transformer: OperationNodeTransformer): CompiledQuery! {
        const transformed = try transformer.transformOperationNode(_.toOperationNode());
        return try _.dialect.compile(_.allocator, transformed);
    }

    fn asSubquery(alias_name: string): CoreNodePtr! {
        const compiled = try _.compile();
        const sub = try CoreNode.allocSubquery(_.allocator, compiled.sql, compiled.parameters);
        return try CoreNode.allocAlias(_.allocator, sub, alias_name);
    }
}
