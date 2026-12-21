// DML and advanced expression AST operation nodes for kysely.
// Covers SelectQueryNode, InsertQueryNode, UpdateQueryNode, DeleteQueryNode, MergeQueryNode,
// ValuesNode, ColumnUpdateNode, OnConflictNode, OnDuplicateKeyNode, WithNode, CTE nodes,
// SetOperationNode, CaseNode, WhenNode, AggregateFunctionNode, OverNode, CastNode,
// JsonReferenceNode, JsonPathNode, JsonPathLegNode, ExplainNode, CollateNode,
// DefaultInsertValueNode, MatchedNode, UsingNode, and DmlNode.

import { strEq } from "cap:ascii";
import {
    SqlValue,
    OperationNodeKind,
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
    OnNode,
    OrderByNode,
    OrderByItemNode,
    GroupByNode,
    GroupByItemNode,
    LimitNode,
    OffsetNode,
    FetchNode,
    TopNode,
    DistinctOnNode,
    ReturningNode,
    OutputNode,
    SelectModifierNode,
    CoreNode,
    CoreNodePtr,
    cloneCoreNodeSlice,
    cloneSelectionSlice,
    cloneJoinSlice,
    cloneOrderByItemSlice,
    cloneGroupByItemSlice,
    appendSelection,
    appendJoin,
    appendOrderByItem,
    appendGroupByItem,
    appendSelectModifier,
    combineWithAnd,
} from "./operation_nodes_core.cp";
const std = @import("std");

// ============================================================================
// Common Table Expressions (WITH / CTE)
// ============================================================================

pub struct CommonTableExpressionNameNode {
    table: TableNode,
    columns: ([]const ColumnNode)? = null,

    static fn create(table_name: string): CommonTableExpressionNameNode {
        return CommonTableExpressionNameNode{
            table: TableNode.create(table_name),
            columns: null,
        };
    }

    static fn createWithColumns(table_name: string, columns: []const ColumnNode): CommonTableExpressionNameNode {
        return CommonTableExpressionNameNode{
            table: TableNode.create(table_name),
            columns: columns,
        };
    }

    fn kind(): OperationNodeKind {
        return .CommonTableExpressionNameNode;
    }

    fn clone(allocator: std.mem.Allocator): CommonTableExpressionNameNode! {
        let cols: ([]const ColumnNode)? = null;
        if (cs := _.columns) {
            let out = try unsafe { allocator.alloc(ColumnNode, cs.len) };
            let i: usize = 0;
            while (i < cs.len) : (i += 1) {
                out[i] = try cs[i].clone(allocator);
            }
            cols = out;
        }
        return CommonTableExpressionNameNode{
            table: try _.table.clone(allocator),
            columns: cols,
        };
    }
}

pub struct CommonTableExpressionNode {
    name: CommonTableExpressionNameNode,
    expression: CoreNodePtr,
    materialized: bool? = null,

    static fn create(name: CommonTableExpressionNameNode, expression: CoreNodePtr): CommonTableExpressionNode {
        return CommonTableExpressionNode{
            name: name,
            expression: expression,
            materialized: null,
        };
    }

    static fn createMaterialized(
        name: CommonTableExpressionNameNode,
        expression: CoreNodePtr,
        materialized: bool,
    ): CommonTableExpressionNode {
        return CommonTableExpressionNode{
            name: name,
            expression: expression,
            materialized: materialized,
        };
    }

    fn kind(): OperationNodeKind {
        return .CommonTableExpressionNode;
    }

    fn clone(allocator: std.mem.Allocator): CommonTableExpressionNode! {
        return CommonTableExpressionNode{
            name: try _.name.clone(allocator),
            expression: try _.expression.clone(allocator),
            materialized: _.materialized,
        };
    }
}

pub struct WithNode {
    expressions: []const CommonTableExpressionNode = [],
    recursive: bool = false,

    static fn create(expressions: []const CommonTableExpressionNode, recursive: bool): WithNode {
        return WithNode{
            expressions: expressions,
            recursive: recursive,
        };
    }

    fn kind(): OperationNodeKind {
        return .WithNode;
    }

    fn clone(allocator: std.mem.Allocator): WithNode! {
        let out = try unsafe { allocator.alloc(CommonTableExpressionNode, _.expressions.len) };
        let i: usize = 0;
        while (i < _.expressions.len) : (i += 1) {
            out[i] = try _.expressions[i].clone(allocator);
        }
        return WithNode{
            expressions: out,
            recursive: _.recursive,
        };
    }

    fn withExpression(allocator: std.mem.Allocator, expr: CommonTableExpressionNode, recursive: bool): WithNode! {
        let out = try unsafe { allocator.alloc(CommonTableExpressionNode, _.expressions.len + 1) };
        let i: usize = 0;
        while (i < _.expressions.len) : (i += 1) {
            out[i] = _.expressions[i];
        }
        out[_.expressions.len] = expr;
        return WithNode{
            expressions: out,
            recursive: _.recursive || recursive,
        };
    }
}

// ============================================================================
// Set Operations (UNION / INTERSECT / EXCEPT)
// ============================================================================

pub enum SetOperatorKind {
    Union,
    Intersect,
    Except,
}

pub fn setOperatorSql(op: SetOperatorKind): string {
    switch (op) {
        .Union => return "union",
        .Intersect => return "intersect",
        .Except => return "except",
    }
}

pub struct SetOperationNode {
    operator: SetOperatorKind = .Union,
    expression: CoreNodePtr,
    all: bool = false,

    static fn create(operator: SetOperatorKind, expression: CoreNodePtr, all: bool): SetOperationNode {
        return SetOperationNode{
            operator: operator,
            expression: expression,
            all: all,
        };
    }

    fn kind(): OperationNodeKind {
        return .SetOperationNode;
    }

    fn clone(allocator: std.mem.Allocator): SetOperationNode! {
        return SetOperationNode{
            operator: _.operator,
            expression: try _.expression.clone(allocator),
            all: _.all,
        };
    }
}

// ============================================================================
// CASE / WHEN Expressions
// ============================================================================

pub struct WhenNode {
    condition: CoreNodePtr,
    result: CoreNodePtr? = null,

    static fn create(condition: CoreNodePtr): WhenNode {
        return WhenNode{
            condition: condition,
            result: null,
        };
    }

    static fn createWithResult(condition: CoreNodePtr, result: CoreNodePtr): WhenNode {
        return WhenNode{
            condition: condition,
            result: result,
        };
    }

    fn kind(): OperationNodeKind {
        return .WhenNode;
    }

    fn clone(allocator: std.mem.Allocator): WhenNode! {
        return WhenNode{
            condition: try _.condition.clone(allocator),
            result: if (r := _.result) try r.clone(allocator) else null,
        };
    }
}

pub struct CaseNode {
    value: CoreNodePtr? = null,
    when_clauses: []const WhenNode = [],
    else_expr: CoreNodePtr? = null,
    is_statement: bool = false,

    static fn create(value: CoreNodePtr?): CaseNode {
        return CaseNode{
            value: value,
            when_clauses: [],
            else_expr: null,
            is_statement: false,
        };
    }

    fn kind(): OperationNodeKind {
        return .CaseNode;
    }

    fn clone(allocator: std.mem.Allocator): CaseNode! {
        let whens = try unsafe { allocator.alloc(WhenNode, _.when_clauses.len) };
        let i: usize = 0;
        while (i < _.when_clauses.len) : (i += 1) {
            whens[i] = try _.when_clauses[i].clone(allocator);
        }
        return CaseNode{
            value: if (v := _.value) try v.clone(allocator) else null,
            when_clauses: whens,
            else_expr: if (e := _.else_expr) try e.clone(allocator) else null,
            is_statement: _.is_statement,
        };
    }

    fn cloneWithWhen(allocator: std.mem.Allocator, when_node: WhenNode): CaseNode! {
        let out = try unsafe { allocator.alloc(WhenNode, _.when_clauses.len + 1) };
        let i: usize = 0;
        while (i < _.when_clauses.len) : (i += 1) {
            out[i] = _.when_clauses[i];
        }
        out[_.when_clauses.len] = when_node;
        return CaseNode{
            value: _.value,
            when_clauses: out,
            else_expr: _.else_expr,
            is_statement: _.is_statement,
        };
    }

    fn cloneWithElse(else_expr: CoreNodePtr): CaseNode {
        return CaseNode{
            value: _.value,
            when_clauses: _.when_clauses,
            else_expr: else_expr,
            is_statement: _.is_statement,
        };
    }
}

// ============================================================================
// Aggregate Functions, Window Functions (OVER), CAST, COLLATE
// ============================================================================

pub struct OverNode {
    order_by: OrderByNode? = null,
    partition_by: ([]const CoreNodePtr)? = null,

    static fn create(): OverNode {
        return OverNode{
            order_by: null,
            partition_by: null,
        };
    }

    fn kind(): OperationNodeKind {
        return .OverNode;
    }

    fn clone(allocator: std.mem.Allocator): OverNode! {
        return OverNode{
            order_by: if (ob := _.order_by) OrderByNode.create(try cloneOrderByItemSlice(allocator, ob.items)) else null,
            partition_by: if (pb := _.partition_by) try cloneCoreNodeSlice(allocator, pb) else null,
        };
    }
}

pub struct AggregateFunctionNode {
    func: string,
    aggregated: []const CoreNodePtr = [],
    distinct: bool = false,
    order_by: OrderByNode? = null,
    within_group: OrderByNode? = null,
    filter: WhereNode? = null,
    over: OverNode? = null,

    static fn create(func: string, aggregated: []const CoreNodePtr): AggregateFunctionNode {
        return AggregateFunctionNode{
            func: func,
            aggregated: aggregated,
        };
    }

    fn kind(): OperationNodeKind {
        return .AggregateFunctionNode;
    }

    fn clone(allocator: std.mem.Allocator): AggregateFunctionNode! {
        return AggregateFunctionNode{
            func: try unsafe { allocator.dupe(u8, _.func) },
            aggregated: try cloneCoreNodeSlice(allocator, _.aggregated),
            distinct: _.distinct,
            order_by: if (ob := _.order_by) OrderByNode.create(try cloneOrderByItemSlice(allocator, ob.items)) else null,
            within_group: if (wg := _.within_group) OrderByNode.create(try cloneOrderByItemSlice(allocator, wg.items)) else null,
            filter: if (f := _.filter) WhereNode.create(try f.where.clone(allocator)) else null,
            over: if (ov := _.over) try ov.clone(allocator) else null,
        };
    }
}

pub struct CastNode {
    expression: CoreNodePtr,
    data_type: string,

    static fn create(expression: CoreNodePtr, data_type: string): CastNode {
        return CastNode{
            expression: expression,
            data_type: data_type,
        };
    }

    fn kind(): OperationNodeKind {
        return .CastNode;
    }

    fn clone(allocator: std.mem.Allocator): CastNode! {
        return CastNode{
            expression: try _.expression.clone(allocator),
            data_type: try unsafe { allocator.dupe(u8, _.data_type) },
        };
    }
}

pub struct CollateNode {
    collation: IdentifierNode,

    static fn create(collation: string): CollateNode {
        return CollateNode{ collation: IdentifierNode.create(collation) };
    }

    fn kind(): OperationNodeKind {
        return .CollateNode;
    }

    fn clone(allocator: std.mem.Allocator): CollateNode! {
        return CollateNode{ collation: try _.collation.clone(allocator) };
    }
}

// ============================================================================
// JSON Path & Reference Nodes
// ============================================================================

pub enum JsonPathLegType {
    Member,
    ArrayLocation,
}

pub struct JsonPathLegNode {
    leg_type: JsonPathLegType = .Member,
    value: string = "",
    array_index: i64 = 0,

    static fn createMember(key: string): JsonPathLegNode {
        return JsonPathLegNode{
            leg_type: .Member,
            value: key,
            array_index: 0,
        };
    }

    static fn createArrayLocation(idx: i64): JsonPathLegNode {
        return JsonPathLegNode{
            leg_type: .ArrayLocation,
            value: "",
            array_index: idx,
        };
    }

    fn kind(): OperationNodeKind {
        return .JsonPathLegNode;
    }

    fn clone(allocator: std.mem.Allocator): JsonPathLegNode! {
        return JsonPathLegNode{
            leg_type: _.leg_type,
            value: try unsafe { allocator.dupe(u8, _.value) },
            array_index: _.array_index,
        };
    }
}

pub enum JsonOperatorKind {
    Arrow,
    ArrowText,
    HashArrow,
    HashArrowText,
}

pub struct JsonPathNode {
    in_operator: JsonOperatorKind? = null,
    path_legs: []const JsonPathLegNode = [],

    static fn create(in_operator: JsonOperatorKind?): JsonPathNode {
        return JsonPathNode{
            in_operator: in_operator,
            path_legs: [],
        };
    }

    fn kind(): OperationNodeKind {
        return .JsonPathNode;
    }

    fn cloneWithLeg(allocator: std.mem.Allocator, leg: JsonPathLegNode): JsonPathNode! {
        let out = try unsafe { allocator.alloc(JsonPathLegNode, _.path_legs.len + 1) };
        let i: usize = 0;
        while (i < _.path_legs.len) : (i += 1) {
            out[i] = _.path_legs[i];
        }
        out[_.path_legs.len] = leg;
        return JsonPathNode{
            in_operator: _.in_operator,
            path_legs: out,
        };
    }

    fn clone(allocator: std.mem.Allocator): JsonPathNode! {
        let out = try unsafe { allocator.alloc(JsonPathLegNode, _.path_legs.len) };
        let i: usize = 0;
        while (i < _.path_legs.len) : (i += 1) {
            out[i] = try _.path_legs[i].clone(allocator);
        }
        return JsonPathNode{
            in_operator: _.in_operator,
            path_legs: out,
        };
    }
}

pub struct JsonReferenceNode {
    reference: ReferenceNode,
    traversal: JsonPathNode,

    static fn create(reference: ReferenceNode, traversal: JsonPathNode): JsonReferenceNode {
        return JsonReferenceNode{
            reference: reference,
            traversal: traversal,
        };
    }

    fn kind(): OperationNodeKind {
        return .JsonReferenceNode;
    }

    fn clone(allocator: std.mem.Allocator): JsonReferenceNode! {
        return JsonReferenceNode{
            reference: try _.reference.clone(allocator),
            traversal: try _.traversal.clone(allocator),
        };
    }
}

// ============================================================================
// EXPLAIN, DEFAULT, MATCHED, USING
// ============================================================================

pub enum ExplainFormat {
    Default,
    Text,
    Xml,
    Json,
    Yaml,
}

pub fn explainFormatSql(fmt: ExplainFormat): string {
    switch (fmt) {
        .Default => return "",
        .Text => return "text",
        .Xml => return "xml",
        .Json => return "json",
        .Yaml => return "yaml",
    }
}

pub struct ExplainNode {
    format: ExplainFormat = .Default,
    options: RawNode? = null,

    static fn create(format: ExplainFormat, options: RawNode?): ExplainNode {
        return ExplainNode{
            format: format,
            options: options,
        };
    }

    fn kind(): OperationNodeKind {
        return .ExplainNode;
    }
}

pub struct DefaultInsertValueNode {
    placeholder: u8 = 0,

    static fn create(): DefaultInsertValueNode {
        return DefaultInsertValueNode{};
    }

    fn kind(): OperationNodeKind {
        return .DefaultInsertValueNode;
    }
}

pub struct MatchedNode {
    not_matched: bool = false,
    by_source: bool = false,

    static fn create(not_matched: bool, by_source: bool): MatchedNode {
        return MatchedNode{
            not_matched: not_matched,
            by_source: by_source,
        };
    }

    fn kind(): OperationNodeKind {
        return .MatchedNode;
    }
}

pub struct UsingNode {
    tables: []const CoreNodePtr = [],

    static fn create(tables: []const CoreNodePtr): UsingNode {
        return UsingNode{ tables: tables };
    }

    fn kind(): OperationNodeKind {
        return .UsingNode;
    }

    fn clone(allocator: std.mem.Allocator): UsingNode! {
        return UsingNode{ tables: try cloneCoreNodeSlice(allocator, _.tables) };
    }
}

// ============================================================================
// VALUES, ColumnUpdate, ON CONFLICT, ON DUPLICATE KEY
// ============================================================================

pub struct ValuesNode {
    rows: []const CoreNodePtr = [],

    static fn create(rows: []const CoreNodePtr): ValuesNode {
        return ValuesNode{ rows: rows };
    }

    fn kind(): OperationNodeKind {
        return .ValuesNode;
    }

    fn clone(allocator: std.mem.Allocator): ValuesNode! {
        return ValuesNode{ rows: try cloneCoreNodeSlice(allocator, _.rows) };
    }
}

pub struct ColumnUpdateNode {
    column: CoreNodePtr,
    value: CoreNodePtr,

    static fn create(column: CoreNodePtr, value: CoreNodePtr): ColumnUpdateNode {
        return ColumnUpdateNode{
            column: column,
            value: value,
        };
    }

    fn kind(): OperationNodeKind {
        return .ColumnUpdateNode;
    }

    fn clone(allocator: std.mem.Allocator): ColumnUpdateNode! {
        return ColumnUpdateNode{
            column: try _.column.clone(allocator),
            value: try _.value.clone(allocator),
        };
    }
}

pub struct OnConflictNode {
    columns: ([]const ColumnNode)? = null,
    constraint: IdentifierNode? = null,
    index_expression: CoreNodePtr? = null,
    index_where: WhereNode? = null,
    updates: ([]const ColumnUpdateNode)? = null,
    update_where: WhereNode? = null,
    do_nothing: bool = false,

    static fn create(): OnConflictNode {
        return OnConflictNode{};
    }

    fn kind(): OperationNodeKind {
        return .OnConflictNode;
    }

    fn clone(allocator: std.mem.Allocator): OnConflictNode! {
        let cols: ([]const ColumnNode)? = null;
        if (cs := _.columns) {
            let out = try unsafe { allocator.alloc(ColumnNode, cs.len) };
            let i: usize = 0;
            while (i < cs.len) : (i += 1) {
                out[i] = try cs[i].clone(allocator);
            }
            cols = out;
        }
        let upds: ([]const ColumnUpdateNode)? = null;
        if (us := _.updates) {
            let out = try unsafe { allocator.alloc(ColumnUpdateNode, us.len) };
            let i: usize = 0;
            while (i < us.len) : (i += 1) {
                out[i] = try us[i].clone(allocator);
            }
            upds = out;
        }
        return OnConflictNode{
            columns: cols,
            constraint: if (c := _.constraint) try c.clone(allocator) else null,
            index_expression: if (ie := _.index_expression) try ie.clone(allocator) else null,
            index_where: if (iw := _.index_where) WhereNode.create(try iw.where.clone(allocator)) else null,
            updates: upds,
            update_where: if (uw := _.update_where) WhereNode.create(try uw.where.clone(allocator)) else null,
            do_nothing: _.do_nothing,
        };
    }
}

pub struct OnDuplicateKeyNode {
    updates: []const ColumnUpdateNode = [],

    static fn create(updates: []const ColumnUpdateNode): OnDuplicateKeyNode {
        return OnDuplicateKeyNode{ updates: updates };
    }

    fn kind(): OperationNodeKind {
        return .OnDuplicateKeyNode;
    }

    fn clone(allocator: std.mem.Allocator): OnDuplicateKeyNode! {
        let out = try unsafe { allocator.alloc(ColumnUpdateNode, _.updates.len) };
        let i: usize = 0;
        while (i < _.updates.len) : (i += 1) {
            out[i] = try _.updates[i].clone(allocator);
        }
        return OnDuplicateKeyNode{ updates: out };
    }
}

// ============================================================================
// Root Query AST Nodes: SELECT, INSERT, UPDATE, DELETE, MERGE
// ============================================================================

pub struct SelectQueryNode {
    from: FromNode? = null,
    selections: []const SelectionNode = [],
    distinct_on: DistinctOnNode? = null,
    joins: []const JoinNode = [],
    group_by: GroupByNode? = null,
    order_by: OrderByNode? = null,
    where: WhereNode? = null,
    front_modifiers: []const SelectModifierNode = [],
    end_modifiers: []const SelectModifierNode = [],
    limit: LimitNode? = null,
    offset: OffsetNode? = null,
    with_node: WithNode? = null,
    having: HavingNode? = null,
    explain: ExplainNode? = null,
    set_operations: []const SetOperationNode = [],
    top: TopNode? = null,
    fetch: FetchNode? = null,

    static fn create(): SelectQueryNode {
        return SelectQueryNode{};
    }

    static fn createFrom(from_items: []const CoreNodePtr): SelectQueryNode {
        return SelectQueryNode{
            from: FromNode.create(from_items),
        };
    }

    fn kind(): OperationNodeKind {
        return .SelectQueryNode;
    }

    fn cloneWithSelection(allocator: std.mem.Allocator, sel: SelectionNode): SelectQueryNode! {
        let next = _.*;
        next.selections = try appendSelection(allocator, _.selections, sel);
        return next;
    }

    fn cloneWithSelections(allocator: std.mem.Allocator, sels: []const SelectionNode): SelectQueryNode! {
        let next = _.*;
        let out = try unsafe { allocator.alloc(SelectionNode, _.selections.len + sels.len) };
        let i: usize = 0;
        while (i < _.selections.len) : (i += 1) {
            out[i] = _.selections[i];
        }
        let j: usize = 0;
        while (j < sels.len) : (j += 1) {
            out[_.selections.len + j] = sels[j];
        }
        next.selections = out;
        return next;
    }

    fn cloneWithJoin(allocator: std.mem.Allocator, join_node: JoinNode): SelectQueryNode! {
        let next = _.*;
        next.joins = try appendJoin(allocator, _.joins, join_node);
        return next;
    }

    fn cloneWithWhere(allocator: std.mem.Allocator, filter: CoreNodePtr): SelectQueryNode! {
        let next = _.*;
        const existing: CoreNodePtr? = if (w := _.where) w.where else null;
        const combined = try combineWithAnd(allocator, existing, filter);
        next.where = WhereNode.create(combined);
        return next;
    }

    fn cloneWithHaving(allocator: std.mem.Allocator, filter: CoreNodePtr): SelectQueryNode! {
        let next = _.*;
        const existing: CoreNodePtr? = if (h := _.having) h.having else null;
        const combined = try combineWithAnd(allocator, existing, filter);
        next.having = HavingNode.create(combined);
        return next;
    }

    fn cloneWithOrderByItem(allocator: std.mem.Allocator, item: OrderByItemNode): SelectQueryNode! {
        let next = _.*;
        const existing: []const OrderByItemNode = if (ob := _.order_by) ob.items else [];
        next.order_by = OrderByNode.create(try appendOrderByItem(allocator, existing, item));
        return next;
    }

    fn cloneWithGroupByItem(allocator: std.mem.Allocator, item: GroupByItemNode): SelectQueryNode! {
        let next = _.*;
        const existing: []const GroupByItemNode = if (gb := _.group_by) gb.items else [];
        next.group_by = GroupByNode.create(try appendGroupByItem(allocator, existing, item));
        return next;
    }

    fn cloneWithFrontModifier(allocator: std.mem.Allocator, modifier: SelectModifierNode): SelectQueryNode! {
        let next = _.*;
        next.front_modifiers = try appendSelectModifier(allocator, _.front_modifiers, modifier);
        return next;
    }

    fn cloneWithEndModifier(allocator: std.mem.Allocator, modifier: SelectModifierNode): SelectQueryNode! {
        let next = _.*;
        next.end_modifiers = try appendSelectModifier(allocator, _.end_modifiers, modifier);
        return next;
    }

    fn cloneWithSetOperation(allocator: std.mem.Allocator, set_op: SetOperationNode): SelectQueryNode! {
        let next = _.*;
        let out = try unsafe { allocator.alloc(SetOperationNode, _.set_operations.len + 1) };
        let i: usize = 0;
        while (i < _.set_operations.len) : (i += 1) {
            out[i] = _.set_operations[i];
        }
        out[_.set_operations.len] = set_op;
        next.set_operations = out;
        return next;
    }

    fn cloneWithLimit(limit_node: LimitNode): SelectQueryNode {
        let next = _.*;
        next.limit = limit_node;
        return next;
    }

    fn cloneWithOffset(offset_node: OffsetNode): SelectQueryNode {
        let next = _.*;
        next.offset = offset_node;
        return next;
    }

    fn cloneWithTop(top_node: TopNode): SelectQueryNode {
        let next = _.*;
        next.top = top_node;
        return next;
    }

    fn cloneWithFetch(fetch_node: FetchNode): SelectQueryNode {
        let next = _.*;
        next.fetch = fetch_node;
        return next;
    }

    fn cloneWithDistinctOn(distinct_on: DistinctOnNode): SelectQueryNode {
        let next = _.*;
        next.distinct_on = distinct_on;
        return next;
    }

    fn cloneWithCte(allocator: std.mem.Allocator, cte: CommonTableExpressionNode, recursive: bool): SelectQueryNode! {
        let next = _.*;
        if (w := _.with_node) {
            next.with_node = try w.withExpression(allocator, cte, recursive);
        } else {
            let exprs = try unsafe { allocator.alloc(CommonTableExpressionNode, 1) };
            exprs[0] = cte;
            next.with_node = WithNode.create(exprs, recursive);
        }
        return next;
    }

    fn clone(allocator: std.mem.Allocator): SelectQueryNode! {
        let set_ops = try unsafe { allocator.alloc(SetOperationNode, _.set_operations.len) };
        let i: usize = 0;
        while (i < _.set_operations.len) : (i += 1) {
            set_ops[i] = try _.set_operations[i].clone(allocator);
        }
        return SelectQueryNode{
            from: if (f := _.from) FromNode.create(try cloneCoreNodeSlice(allocator, f.froms)) else null,
            selections: try cloneSelectionSlice(allocator, _.selections),
            distinct_on: if (d := _.distinct_on) DistinctOnNode.create(try cloneCoreNodeSlice(allocator, d.selections)) else null,
            joins: try cloneJoinSlice(allocator, _.joins),
            group_by: if (gb := _.group_by) GroupByNode.create(try cloneGroupByItemSlice(allocator, gb.items)) else null,
            order_by: if (ob := _.order_by) OrderByNode.create(try cloneOrderByItemSlice(allocator, ob.items)) else null,
            where: if (w := _.where) WhereNode.create(try w.where.clone(allocator)) else null,
            front_modifiers: try unsafe { allocator.dupe(SelectModifierNode, _.front_modifiers) },
            end_modifiers: try unsafe { allocator.dupe(SelectModifierNode, _.end_modifiers) },
            limit: if (l := _.limit) LimitNode.create(try l.limit.clone(allocator)) else null,
            offset: if (o := _.offset) OffsetNode.create(try o.offset.clone(allocator)) else null,
            with_node: if (wn := _.with_node) try wn.clone(allocator) else null,
            having: if (h := _.having) HavingNode.create(try h.having.clone(allocator)) else null,
            explain: _.explain,
            set_operations: set_ops,
            top: _.top,
            fetch: if (ft := _.fetch) FetchNode.create(try ft.row_count.clone(allocator), ft.modifier) else null,
        };
    }
}

pub struct InsertQueryNode {
    into: TableNode? = null,
    columns: []const ColumnNode = [],
    values: CoreNodePtr? = null,
    values_node: ValuesNode? = null,
    default_values: bool = false,
    returning: ReturningNode? = null,
    output: OutputNode? = null,
    on_conflict: OnConflictNode? = null,
    on_duplicate_key: OnDuplicateKeyNode? = null,
    with_node: WithNode? = null,
    ignore: bool = false,
    replace: bool = false,
    or_ignore: bool = false,
    or_replace: bool = false,
    explain: ExplainNode? = null,
    top: TopNode? = null,
    end_modifiers: []const RawNode = [],

    static fn create(into: TableNode): InsertQueryNode {
        return InsertQueryNode{ into: into };
    }

    static fn createReplace(into: TableNode): InsertQueryNode {
        return InsertQueryNode{ into: into, replace: true };
    }

    fn kind(): OperationNodeKind {
        return .InsertQueryNode;
    }

    fn clone(allocator: std.mem.Allocator): InsertQueryNode! {
        let cols = try unsafe { allocator.alloc(ColumnNode, _.columns.len) };
        let i: usize = 0;
        while (i < _.columns.len) : (i += 1) {
            cols[i] = try _.columns[i].clone(allocator);
        }
        return InsertQueryNode{
            into: if (t := _.into) try t.clone(allocator) else null,
            columns: cols,
            values: if (v := _.values) try v.clone(allocator) else null,
            values_node: if (vn := _.values_node) try vn.clone(allocator) else null,
            default_values: _.default_values,
            returning: if (r := _.returning) ReturningNode.create(try cloneSelectionSlice(allocator, r.selections)) else null,
            output: if (o := _.output) OutputNode.create(try cloneSelectionSlice(allocator, o.selections)) else null,
            on_conflict: if (oc := _.on_conflict) try oc.clone(allocator) else null,
            on_duplicate_key: if (od := _.on_duplicate_key) try od.clone(allocator) else null,
            with_node: if (wn := _.with_node) try wn.clone(allocator) else null,
            ignore: _.ignore,
            replace: _.replace,
            or_ignore: _.or_ignore,
            or_replace: _.or_replace,
            explain: _.explain,
            top: _.top,
            end_modifiers: try unsafe { allocator.dupe(RawNode, _.end_modifiers) },
        };
    }
}

pub struct UpdateQueryNode {
    table: CoreNodePtr? = null,
    from: FromNode? = null,
    joins: []const JoinNode = [],
    where: WhereNode? = null,
    updates: []const ColumnUpdateNode = [],
    returning: ReturningNode? = null,
    output: OutputNode? = null,
    with_node: WithNode? = null,
    explain: ExplainNode? = null,
    order_by: OrderByNode? = null,
    limit: LimitNode? = null,
    top: TopNode? = null,
    end_modifiers: []const RawNode = [],

    static fn create(table: CoreNodePtr): UpdateQueryNode {
        return UpdateQueryNode{ table: table };
    }

    fn kind(): OperationNodeKind {
        return .UpdateQueryNode;
    }

    fn clone(allocator: std.mem.Allocator): UpdateQueryNode! {
        let upds = try unsafe { allocator.alloc(ColumnUpdateNode, _.updates.len) };
        let i: usize = 0;
        while (i < _.updates.len) : (i += 1) {
            upds[i] = try _.updates[i].clone(allocator);
        }
        return UpdateQueryNode{
            table: if (t := _.table) try t.clone(allocator) else null,
            from: if (f := _.from) FromNode.create(try cloneCoreNodeSlice(allocator, f.froms)) else null,
            joins: try cloneJoinSlice(allocator, _.joins),
            where: if (w := _.where) WhereNode.create(try w.where.clone(allocator)) else null,
            updates: upds,
            returning: if (r := _.returning) ReturningNode.create(try cloneSelectionSlice(allocator, r.selections)) else null,
            output: if (o := _.output) OutputNode.create(try cloneSelectionSlice(allocator, o.selections)) else null,
            with_node: if (wn := _.with_node) try wn.clone(allocator) else null,
            explain: _.explain,
            order_by: if (ob := _.order_by) OrderByNode.create(try cloneOrderByItemSlice(allocator, ob.items)) else null,
            limit: if (l := _.limit) LimitNode.create(try l.limit.clone(allocator)) else null,
            top: _.top,
            end_modifiers: try unsafe { allocator.dupe(RawNode, _.end_modifiers) },
        };
    }
}

pub struct DeleteQueryNode {
    from: FromNode,
    using: UsingNode? = null,
    joins: []const JoinNode = [],
    where: WhereNode? = null,
    returning: ReturningNode? = null,
    output: OutputNode? = null,
    with_node: WithNode? = null,
    explain: ExplainNode? = null,
    order_by: OrderByNode? = null,
    limit: LimitNode? = null,
    top: TopNode? = null,
    end_modifiers: []const RawNode = [],

    static fn create(from_tables: []const CoreNodePtr): DeleteQueryNode {
        return DeleteQueryNode{
            from: FromNode.create(from_tables),
        };
    }

    fn kind(): OperationNodeKind {
        return .DeleteQueryNode;
    }

    fn clone(allocator: std.mem.Allocator): DeleteQueryNode! {
        return DeleteQueryNode{
            from: FromNode.create(try cloneCoreNodeSlice(allocator, _.from.froms)),
            using: if (u := _.using) try u.clone(allocator) else null,
            joins: try cloneJoinSlice(allocator, _.joins),
            where: if (w := _.where) WhereNode.create(try w.where.clone(allocator)) else null,
            returning: if (r := _.returning) ReturningNode.create(try cloneSelectionSlice(allocator, r.selections)) else null,
            output: if (o := _.output) OutputNode.create(try cloneSelectionSlice(allocator, o.selections)) else null,
            with_node: if (wn := _.with_node) try wn.clone(allocator) else null,
            explain: _.explain,
            order_by: if (ob := _.order_by) OrderByNode.create(try cloneOrderByItemSlice(allocator, ob.items)) else null,
            limit: if (l := _.limit) LimitNode.create(try l.limit.clone(allocator)) else null,
            top: _.top,
            end_modifiers: try unsafe { allocator.dupe(RawNode, _.end_modifiers) },
        };
    }
}

// ============================================================================
// MERGE Query AST Node
// ============================================================================

pub enum MergeActionKind {
    Delete,
    DoNothing,
    UpdateSet,
    InsertValues,
    InsertDefaultValues,
}

pub struct MergeWhenClause {
    matched: MatchedNode,
    condition: CoreNodePtr? = null,
    action: MergeActionKind = .DoNothing,
    updates: []const ColumnUpdateNode = [],
    insert_columns: []const ColumnNode = [],
    insert_values: []const CoreNodePtr = [],

    static fn create(matched: MatchedNode, condition: CoreNodePtr?, action: MergeActionKind): MergeWhenClause {
        return MergeWhenClause{
            matched: matched,
            condition: condition,
            action: action,
        };
    }

    fn clone(allocator: std.mem.Allocator): MergeWhenClause! {
        let upds = try unsafe { allocator.alloc(ColumnUpdateNode, _.updates.len) };
        let i: usize = 0;
        while (i < _.updates.len) : (i += 1) {
            upds[i] = try _.updates[i].clone(allocator);
        }
        let cols = try unsafe { allocator.alloc(ColumnNode, _.insert_columns.len) };
        let j: usize = 0;
        while (j < _.insert_columns.len) : (j += 1) {
            cols[j] = try _.insert_columns[j].clone(allocator);
        }
        return MergeWhenClause{
            matched: _.matched,
            condition: if (c := _.condition) try c.clone(allocator) else null,
            action: _.action,
            updates: upds,
            insert_columns: cols,
            insert_values: try cloneCoreNodeSlice(allocator, _.insert_values),
        };
    }
}

pub struct MergeQueryNode {
    into: CoreNodePtr,
    using: JoinNode? = null,
    whens: []const MergeWhenClause = [],
    returning: ReturningNode? = null,
    output: OutputNode? = null,
    with_node: WithNode? = null,
    top: TopNode? = null,
    explain: ExplainNode? = null,

    static fn create(into: CoreNodePtr): MergeQueryNode {
        return MergeQueryNode{ into: into };
    }

    fn kind(): OperationNodeKind {
        return .MergeQueryNode;
    }

    fn clone(allocator: std.mem.Allocator): MergeQueryNode! {
        let ws = try unsafe { allocator.alloc(MergeWhenClause, _.whens.len) };
        let i: usize = 0;
        while (i < _.whens.len) : (i += 1) {
            ws[i] = try _.whens[i].clone(allocator);
        }
        return MergeQueryNode{
            into: try _.into.clone(allocator),
            using: if (u := _.using) JoinNode{
                join_type: u.join_type,
                table: try u.table.clone(allocator),
                on: if (on_n := u.on) OnNode.create(try on_n.on.clone(allocator)) else null,
            } else null,
            whens: ws,
            returning: if (r := _.returning) ReturningNode.create(try cloneSelectionSlice(allocator, r.selections)) else null,
            output: if (o := _.output) OutputNode.create(try cloneSelectionSlice(allocator, o.selections)) else null,
            with_node: if (wn := _.with_node) try wn.clone(allocator) else null,
            top: _.top,
            explain: _.explain,
        };
    }
}

// ============================================================================
// Unified DmlNode Container
// ============================================================================

pub struct DmlNode {
    kind: OperationNodeKind = .SelectQueryNode,
    select_query: SelectQueryNode? = null,
    insert_query: InsertQueryNode? = null,
    update_query: UpdateQueryNode? = null,
    delete_query: DeleteQueryNode? = null,
    merge_query: MergeQueryNode? = null,
    case_node: CaseNode? = null,
    aggregate_fn: AggregateFunctionNode? = null,
    cast_node: CastNode? = null,
    json_ref: JsonReferenceNode? = null,
    collate_node: CollateNode? = null,

    static fn fromSelect(q: SelectQueryNode): DmlNode {
        return DmlNode{ kind: .SelectQueryNode, select_query: q };
    }

    static fn fromInsert(q: InsertQueryNode): DmlNode {
        return DmlNode{ kind: .InsertQueryNode, insert_query: q };
    }

    static fn fromUpdate(q: UpdateQueryNode): DmlNode {
        return DmlNode{ kind: .UpdateQueryNode, update_query: q };
    }

    static fn fromDelete(q: DeleteQueryNode): DmlNode {
        return DmlNode{ kind: .DeleteQueryNode, delete_query: q };
    }

    static fn fromMerge(q: MergeQueryNode): DmlNode {
        return DmlNode{ kind: .MergeQueryNode, merge_query: q };
    }

    static fn fromCase(c: CaseNode): DmlNode {
        return DmlNode{ kind: .CaseNode, case_node: c };
    }

    static fn fromAggregate(a: AggregateFunctionNode): DmlNode {
        return DmlNode{ kind: .AggregateFunctionNode, aggregate_fn: a };
    }

    static fn fromCast(c: CastNode): DmlNode {
        return DmlNode{ kind: .CastNode, cast_node: c };
    }

    static fn fromJsonReference(j: JsonReferenceNode): DmlNode {
        return DmlNode{ kind: .JsonReferenceNode, json_ref: j };
    }

    static fn fromCollate(c: CollateNode): DmlNode {
        return DmlNode{ kind: .CollateNode, collate_node: c };
    }
}
