// Expression builders, raw SQL template builder, CASE/Aggregate/Function/Dynamic modules for kysely.
// Provides ExpressionWrapper, RawBuilder, SqlHelper (sql.raw / sql.id / sql.ref / sql.table /
// sql.lit / sql.val / sql.join), CaseBuilder, AggregateFunctionBuilder, FunctionModule,
// DynamicModule, and ExpressionBuilder.

import { strEq } from "cap:ascii";
import {
    SqlValue,
    OperationNodeKind,
    IdentifierNode,
    TableNode,
    ColumnNode,
    ReferenceNode,
    SelectionNode,
    ValueNode,
    RawNode,
    OperatorNode,
    UnaryOperationNode,
    BinaryOperationNode,
    ParensNode,
    AndNode,
    OrNode,
    WhereNode,
    OrderByNode,
    OrderByItemNode,
    OrderByDirection,
    CoreNode,
    CoreNodePtr,
    appendCoreNode,
    appendOrderByItem,
    parseReferenceExpression,
    parseTableExpression,
} from "./operation_nodes_core.cp";
import {
    WhenNode,
    CaseNode,
    OverNode,
    AggregateFunctionNode,
    CastNode,
    JsonPathLegNode,
    JsonOperatorKind,
    JsonPathNode,
    JsonReferenceNode,
    DmlNode,
} from "./operation_nodes_dml.cp";
import { OperationNode } from "./node_visitor.cp";
import { CompiledQuery, DefaultQueryCompiler } from "./query_compiler.cp";
import { Dialect } from "./dialects.cp";
const std = @import("std");

// ============================================================================
// ExpressionWrapper
// ============================================================================

pub struct ExpressionWrapper {
    allocator: std.mem.Allocator,
    node: CoreNodePtr,

    static fn create(allocator: std.mem.Allocator, node: CoreNodePtr): ExpressionWrapper {
        return ExpressionWrapper{
            allocator: allocator,
            node: node,
        };
    }

    fn asAlias(alias_name: string): ExpressionWrapper! {
        const aliased = try CoreNode.allocAlias(_.allocator, _.node, alias_name);
        return ExpressionWrapper.create(_.allocator, aliased);
    }

    fn toOperationNode(): CoreNodePtr {
        return _.node;
    }

    fn toSelection(): SelectionNode {
        return SelectionNode.create(_.node);
    }

    fn compile(dialect: Dialect): CompiledQuery! {
        let compiler = dialect.createCompiler(_.allocator);
        defer compiler.deinit();
        return try compiler.compileCore(_.node);
    }
}

// ============================================================================
// RawBuilder & sql Template Helpers
// ============================================================================

pub struct RawBuilder {
    allocator: std.mem.Allocator,
    raw_node: RawNode,
    alias_name: string? = null,

    static fn create(allocator: std.mem.Allocator, raw_node: RawNode): RawBuilder {
        return RawBuilder{
            allocator: allocator,
            raw_node: raw_node,
            alias_name: null,
        };
    }

    static fn fromSql(allocator: std.mem.Allocator, sql_text: string): RawBuilder! {
        return RawBuilder{
            allocator: allocator,
            raw_node: try RawNode.createWithSqlAlloc(allocator, sql_text),
            alias_name: null,
        };
    }

    fn asAlias(alias_name: string): RawBuilder {
        let next = @as(@This(), _);
        next.alias_name = alias_name;
        return next;
    }

    fn toOperationNode(): CoreNodePtr! {
        const raw_ptr = try CoreNode.allocRaw(_.allocator, _.raw_node.sql_fragments, _.raw_node.parameters);
        if (al := _.alias_name) {
            return try CoreNode.allocAlias(_.allocator, raw_ptr, al);
        }
        return raw_ptr;
    }

    fn compile(dialect: Dialect): CompiledQuery! {
        const node = try _.toOperationNode();
        let compiler = dialect.createCompiler(_.allocator);
        defer compiler.deinit();
        return try compiler.compileCore(node);
    }
}

/// Creates a RawBuilder from a plain SQL string with no parameters.
pub fn sqlRaw(allocator: std.mem.Allocator, sql_text: string): RawBuilder! {
    return try RawBuilder.fromSql(allocator, sql_text);
}

/// Creates a RawBuilder from SQL fragments interleaved with CoreNodePtr parameters.
pub fn sqlTemplate(
    allocator: std.mem.Allocator,
    fragments: []const string,
    params: []const CoreNodePtr,
): RawBuilder! {
    let fcopy = try unsafe { allocator.alloc(string, fragments.len) };
    let i: usize = 0;
    while (i < fragments.len) : (i += 1) {
        fcopy[i] = try unsafe { allocator.dupe(u8, fragments[i]) };
    }
    let pcopy = try unsafe { allocator.dupe(CoreNodePtr, params) };
    return RawBuilder.create(allocator, RawNode.create(fcopy, pcopy));
}

/// Creates a RawBuilder wrapping a single quoted identifier (e.g. `sql.id("col")`).
pub fn sqlId(allocator: std.mem.Allocator, name: string): RawBuilder! {
    let frags = try unsafe { allocator.alloc(string, 2) };
    frags[0] = "";
    frags[1] = "";
    let params = try unsafe { allocator.alloc(CoreNodePtr, 1) };
    params[0] = try CoreNode.allocIdentifier(allocator, name);
    return RawBuilder.create(allocator, RawNode.create(frags, params));
}

/// Creates a RawBuilder wrapping a multi-part identifier (e.g. `sql.id("schema", "table")`).
pub fn sqlIds(allocator: std.mem.Allocator, parts: []const string): RawBuilder! {
    if (parts.len == 0) return try RawBuilder.fromSql(allocator, "");
    let frags = try unsafe { allocator.alloc(string, parts.len + 1) };
    let params = try unsafe { allocator.alloc(CoreNodePtr, parts.len) };
    frags[0] = "";
    let i: usize = 0;
    while (i < parts.len) : (i += 1) {
        params[i] = try CoreNode.allocIdentifier(allocator, parts[i]);
        frags[i + 1] = if (i + 1 < parts.len) "." else "";
    }
    return RawBuilder.create(allocator, RawNode.create(frags, params));
}

/// Creates a RawBuilder wrapping a column reference (`"person.id"`).
pub fn sqlRef(allocator: std.mem.Allocator, ref_str: string): RawBuilder! {
    let frags = try unsafe { allocator.alloc(string, 2) };
    frags[0] = "";
    frags[1] = "";
    let params = try unsafe { allocator.alloc(CoreNodePtr, 1) };
    params[0] = try CoreNode.allocReferenceStr(allocator, ref_str);
    return RawBuilder.create(allocator, RawNode.create(frags, params));
}

/// Creates a RawBuilder wrapping a table reference (`"public.person"`).
pub fn sqlTable(allocator: std.mem.Allocator, table_str: string): RawBuilder! {
    let frags = try unsafe { allocator.alloc(string, 2) };
    frags[0] = "";
    frags[1] = "";
    let params = try unsafe { allocator.alloc(CoreNodePtr, 1) };
    params[0] = try CoreNode.allocTable(allocator, TableNode.create(table_str));
    return RawBuilder.create(allocator, RawNode.create(frags, params));
}

/// Creates a RawBuilder wrapping an immediate SQL literal (inlined, not parameterized).
pub fn sqlLit(allocator: std.mem.Allocator, val: SqlValue): RawBuilder! {
    let frags = try unsafe { allocator.alloc(string, 2) };
    frags[0] = "";
    frags[1] = "";
    let params = try unsafe { allocator.alloc(CoreNodePtr, 1) };
    params[0] = try CoreNode.allocImmediateValue(allocator, val);
    return RawBuilder.create(allocator, RawNode.create(frags, params));
}

/// Creates a RawBuilder wrapping a bound SQL parameter (`$1` / `?` / `@1`).
pub fn sqlVal(allocator: std.mem.Allocator, val: SqlValue): RawBuilder! {
    let frags = try unsafe { allocator.alloc(string, 2) };
    frags[0] = "";
    frags[1] = "";
    let params = try unsafe { allocator.alloc(CoreNodePtr, 1) };
    params[0] = try CoreNode.allocValue(allocator, val);
    return RawBuilder.create(allocator, RawNode.create(frags, params));
}

/// Joins multiple CoreNodePtr expressions with a separator (default `", "`).
pub fn sqlJoin(allocator: std.mem.Allocator, items: []const CoreNodePtr, separator: string): RawBuilder! {
    if (items.len == 0) return try RawBuilder.fromSql(allocator, "");
    let frags = try unsafe { allocator.alloc(string, items.len + 1) };
    let params = try unsafe { allocator.alloc(CoreNodePtr, items.len) };
    frags[0] = "";
    let i: usize = 0;
    while (i < items.len) : (i += 1) {
        params[i] = items[i];
        frags[i + 1] = if (i + 1 < items.len) separator else "";
    }
    return RawBuilder.create(allocator, RawNode.create(frags, params));
}

// ============================================================================
// CaseBuilder (CASE [value] WHEN ... THEN ... ELSE ... END)
// ============================================================================

pub struct CaseBuilder {
    allocator: std.mem.Allocator,
    node: CaseNode,
    alias_name: string? = null,

    static fn create(allocator: std.mem.Allocator): CaseBuilder {
        return CaseBuilder{
            allocator: allocator,
            node: CaseNode.create(null),
            alias_name: null,
        };
    }

    static fn createWithValue(allocator: std.mem.Allocator, value_expr: CoreNodePtr): CaseBuilder {
        return CaseBuilder{
            allocator: allocator,
            node: CaseNode.create(value_expr),
            alias_name: null,
        };
    }

    fn whenThen(condition: CoreNodePtr, result: CoreNodePtr): CaseBuilder! {
        let next = @as(@This(), _);
        next.node = try _.node.cloneWithWhen(_.allocator, WhenNode.createWithResult(condition, result));
        return next;
    }

    fn whenCmpThenVal(col: string, op: string, rhs: SqlValue, then_val: SqlValue): CaseBuilder! {
        const lhs = try parseReferenceExpression(_.allocator, col);
        const r = try CoreNode.allocValue(_.allocator, rhs);
        const cond = try CoreNode.allocBinaryOp(_.allocator, lhs, op, r);
        const res = try CoreNode.allocValue(_.allocator, then_val);
        return try _.whenThen(cond, res);
    }

    fn whenValThenVal(match_val: SqlValue, then_val: SqlValue): CaseBuilder! {
        const cond = try CoreNode.allocValue(_.allocator, match_val);
        const res = try CoreNode.allocValue(_.allocator, then_val);
        return try _.whenThen(cond, res);
    }

    fn elseExpr(expr: CoreNodePtr): CaseBuilder {
        let next = @as(@This(), _);
        next.node = _.node.cloneWithElse(expr);
        return next;
    }

    fn elseVal(val: SqlValue): CaseBuilder! {
        const v = try CoreNode.allocValue(_.allocator, val);
        return _.elseExpr(v);
    }

    fn elseRef(col: string): CaseBuilder! {
        const r = try parseReferenceExpression(_.allocator, col);
        return _.elseExpr(r);
    }

    fn asAlias(alias_name: string): CaseBuilder {
        let next = @as(@This(), _);
        next.alias_name = alias_name;
        return next;
    }

    fn compile(dialect: Dialect): CompiledQuery! {
        let compiler = dialect.createCompiler(_.allocator);
        defer compiler.deinit();
        return try compiler.compileQuery(OperationNode.fromDml(DmlNode.fromCase(_.node)));
    }

    /// Converts the CaseBuilder into a CoreNodePtr (as an embedded RawNode/Subquery expression)
    /// so it can be placed directly in SELECT, WHERE, ORDER BY, or SET clauses.
    fn toCoreNode(dialect: Dialect): CoreNodePtr! {
        const compiled = try _.compile(dialect);
        let sub = try CoreNode.allocSubquery(_.allocator, compiled.sql, compiled.parameters);
        sub.subquery.parenthesized = false;
        if (al := _.alias_name) {
            return try CoreNode.allocAlias(_.allocator, sub, al);
        }
        return sub;
    }
}

// ============================================================================
// AggregateFunctionBuilder (COUNT/SUM/AVG/MIN/MAX + DISTINCT/FILTER/OVER)
// ============================================================================

pub struct AggregateFunctionBuilder {
    allocator: std.mem.Allocator,
    node: AggregateFunctionNode,
    alias_name: string? = null,

    static fn create(allocator: std.mem.Allocator, func: string, args: []const CoreNodePtr): AggregateFunctionBuilder {
        return AggregateFunctionBuilder{
            allocator: allocator,
            node: AggregateFunctionNode.create(func, args),
            alias_name: null,
        };
    }

    fn distinct(): AggregateFunctionBuilder {
        let next = @as(@This(), _);
        next.node.distinct = true;
        return next;
    }

    fn orderBy(col: string, dir: OrderByDirection?): AggregateFunctionBuilder! {
        let next = @as(@This(), _);
        const ref_n = try parseReferenceExpression(_.allocator, col);
        const item = OrderByItemNode.create(ref_n, dir);
        const existing: []const OrderByItemNode = if (ob := _.node.order_by) ob.items else [];
        next.node.order_by = OrderByNode.create(try appendOrderByItem(_.allocator, existing, item));
        return next;
    }

    fn filterWhere(col: string, op: string, val: SqlValue): AggregateFunctionBuilder! {
        let next = @as(@This(), _);
        const lhs = try parseReferenceExpression(_.allocator, col);
        const rhs = try CoreNode.allocValue(_.allocator, val);
        const bin = try CoreNode.allocBinaryOp(_.allocator, lhs, op, rhs);
        next.node.filter = WhereNode.create(bin);
        return next;
    }

    fn overPartitionBy(cols: []const string): AggregateFunctionBuilder! {
        let next = @as(@This(), _);
        let ov = OverNode.create();
        if (existing := _.node.over) {
            ov = existing;
        }
        let parts = try unsafe { _.allocator.alloc(CoreNodePtr, cols.len) };
        let i: usize = 0;
        while (i < cols.len) : (i += 1) {
            parts[i] = try parseReferenceExpression(_.allocator, cols[i]);
        }
        ov.partition_by = parts;
        next.node.over = ov;
        return next;
    }

    fn overOrderBy(col: string, dir: OrderByDirection?): AggregateFunctionBuilder! {
        let next = @as(@This(), _);
        let ov = OverNode.create();
        if (existing := _.node.over) {
            ov = existing;
        }
        const ref_n = try parseReferenceExpression(_.allocator, col);
        const item = OrderByItemNode.create(ref_n, dir);
        const existing_items: []const OrderByItemNode = if (ob := ov.order_by) ob.items else [];
        ov.order_by = OrderByNode.create(try appendOrderByItem(_.allocator, existing_items, item));
        next.node.over = ov;
        return next;
    }

    fn asAlias(alias_name: string): AggregateFunctionBuilder {
        let next = @as(@This(), _);
        next.alias_name = alias_name;
        return next;
    }

    fn compile(dialect: Dialect): CompiledQuery! {
        let compiler = dialect.createCompiler(_.allocator);
        defer compiler.deinit();
        return try compiler.compileQuery(OperationNode.fromDml(DmlNode.fromAggregate(_.node)));
    }

    fn toCoreNode(dialect: Dialect): CoreNodePtr! {
        const compiled = try _.compile(dialect);
        let sub = try CoreNode.allocSubquery(_.allocator, compiled.sql, compiled.parameters);
        sub.subquery.parenthesized = false;
        if (al := _.alias_name) {
            return try CoreNode.allocAlias(_.allocator, sub, al);
        }
        return sub;
    }
}

// ============================================================================
// FunctionModule (db.fn.count, sum, avg, min, max, coalesce, etc.)
// ============================================================================

pub struct FunctionModule {
    allocator: std.mem.Allocator,

    static fn create(allocator: std.mem.Allocator): FunctionModule {
        return FunctionModule{ allocator: allocator };
    }

    fn agg(func_name: string, col: string): AggregateFunctionBuilder! {
        let args = try unsafe { _.allocator.alloc(CoreNodePtr, 1) };
        args[0] = try parseReferenceExpression(_.allocator, col);
        return AggregateFunctionBuilder.create(_.allocator, func_name, args);
    }

    fn count(col: string): AggregateFunctionBuilder! {
        return try _.agg("count", col);
    }

    fn countAll(): AggregateFunctionBuilder! {
        let args = try unsafe { _.allocator.alloc(CoreNodePtr, 1) };
        args[0] = try CoreNode.allocSelectAll(_.allocator);
        return AggregateFunctionBuilder.create(_.allocator, "count", args);
    }

    fn sum(col: string): AggregateFunctionBuilder! {
        return try _.agg("sum", col);
    }

    fn avg(col: string): AggregateFunctionBuilder! {
        return try _.agg("avg", col);
    }

    fn min(col: string): AggregateFunctionBuilder! {
        return try _.agg("min", col);
    }

    fn max(col: string): AggregateFunctionBuilder! {
        return try _.agg("max", col);
    }

    fn call(func_name: string, args: []const CoreNodePtr): ExpressionWrapper! {
        let frags = try unsafe { _.allocator.alloc(string, args.len + 1) };
        if (args.len == 0) {
            frags[0] = try std.fmt.allocPrint(_.allocator, "{s}()", .{func_name});
            const raw_ptr = try CoreNode.allocRaw(_.allocator, frags, []);
            return ExpressionWrapper.create(_.allocator, raw_ptr);
        }
        frags[0] = try std.fmt.allocPrint(_.allocator, "{s}(", .{func_name});
        let i: usize = 0;
        while (i < args.len) : (i += 1) {
            frags[i + 1] = if (i + 1 < args.len) ", " else ")";
        }
        const raw_ptr = try CoreNode.allocRaw(_.allocator, frags, args);
        return ExpressionWrapper.create(_.allocator, raw_ptr);
    }

    fn coalesce(args: []const CoreNodePtr): ExpressionWrapper! {
        return try _.call("coalesce", args);
    }

    fn concat(args: []const CoreNodePtr): ExpressionWrapper! {
        return try _.call("concat", args);
    }

    fn lower(col: string): ExpressionWrapper! {
        let args = try unsafe { _.allocator.alloc(CoreNodePtr, 1) };
        args[0] = try parseReferenceExpression(_.allocator, col);
        return try _.call("lower", args);
    }

    fn upper(col: string): ExpressionWrapper! {
        let args = try unsafe { _.allocator.alloc(CoreNodePtr, 1) };
        args[0] = try parseReferenceExpression(_.allocator, col);
        return try _.call("upper", args);
    }

    fn length(col: string): ExpressionWrapper! {
        let args = try unsafe { _.allocator.alloc(CoreNodePtr, 1) };
        args[0] = try parseReferenceExpression(_.allocator, col);
        return try _.call("length", args);
    }

    fn now(): ExpressionWrapper! {
        return try _.call("now", []);
    }

    fn nullIf(a: CoreNodePtr, b: CoreNodePtr): ExpressionWrapper! {
        let args = try unsafe { _.allocator.alloc(CoreNodePtr, 2) };
        args[0] = a;
        args[1] = b;
        return try _.call("nullif", args);
    }

    fn jsonAgg(arg: CoreNodePtr): ExpressionWrapper! {
        let args = try unsafe { _.allocator.alloc(CoreNodePtr, 1) };
        args[0] = arg;
        return try _.call("json_agg", args);
    }

    fn toJson(arg: CoreNodePtr): ExpressionWrapper! {
        let args = try unsafe { _.allocator.alloc(CoreNodePtr, 1) };
        args[0] = arg;
        return try _.call("to_json", args);
    }
}

// ============================================================================
// DynamicModule (db.dynamic.ref / db.dynamic.table)
// ============================================================================

pub struct DynamicReferenceBuilder {
    allocator: std.mem.Allocator,
    ref_str: string,
    alias_name: string? = null,

    static fn create(allocator: std.mem.Allocator, ref_str: string): DynamicReferenceBuilder {
        return DynamicReferenceBuilder{
            allocator: allocator,
            ref_str: ref_str,
            alias_name: null,
        };
    }

    fn asAlias(alias_name: string): DynamicReferenceBuilder {
        let next = @as(@This(), _);
        next.alias_name = alias_name;
        return next;
    }

    fn toOperationNode(): CoreNodePtr! {
        const ref_ptr = try parseReferenceExpression(_.allocator, _.ref_str);
        if (al := _.alias_name) {
            return try CoreNode.allocAlias(_.allocator, ref_ptr, al);
        }
        return ref_ptr;
    }
}

pub struct DynamicTableBuilder {
    allocator: std.mem.Allocator,
    table_str: string,
    alias_name: string? = null,

    static fn create(allocator: std.mem.Allocator, table_str: string): DynamicTableBuilder {
        return DynamicTableBuilder{
            allocator: allocator,
            table_str: table_str,
            alias_name: null,
        };
    }

    fn asAlias(alias_name: string): DynamicTableBuilder {
        let next = @as(@This(), _);
        next.alias_name = alias_name;
        return next;
    }

    fn toOperationNode(): CoreNodePtr! {
        const tbl_ptr = try parseTableExpression(_.allocator, _.table_str);
        if (al := _.alias_name) {
            return try CoreNode.allocAlias(_.allocator, tbl_ptr, al);
        }
        return tbl_ptr;
    }
}

pub struct DynamicModule {
    allocator: std.mem.Allocator,

    static fn create(allocator: std.mem.Allocator): DynamicModule {
        return DynamicModule{ allocator: allocator };
    }

    fn ref(ref_str: string): DynamicReferenceBuilder {
        return DynamicReferenceBuilder.create(_.allocator, ref_str);
    }

    fn table(table_str: string): DynamicTableBuilder {
        return DynamicTableBuilder.create(_.allocator, table_str);
    }
}

// ============================================================================
// ExpressionBuilder (eb) — Composable Predicate & Value Expression Factory
// ============================================================================

pub struct ExpressionBuilder {
    allocator: std.mem.Allocator,

    static fn create(allocator: std.mem.Allocator): ExpressionBuilder {
        return ExpressionBuilder{ allocator: allocator };
    }

    fn ref(ref_str: string): CoreNodePtr! {
        return try parseReferenceExpression(_.allocator, ref_str);
    }

    fn val(v: SqlValue): CoreNodePtr! {
        return try CoreNode.allocValue(_.allocator, v);
    }

    fn lit(v: SqlValue): CoreNodePtr! {
        return try CoreNode.allocImmediateValue(_.allocator, v);
    }

    fn cmp(lhs_col: string, op: string, rhs_val: SqlValue): CoreNodePtr! {
        const lhs = try parseReferenceExpression(_.allocator, lhs_col);
        const rhs = try CoreNode.allocValue(_.allocator, rhs_val);
        return try CoreNode.allocBinaryOp(_.allocator, lhs, op, rhs);
    }

    fn cmpExpr(lhs: CoreNodePtr, op: string, rhs: CoreNodePtr): CoreNodePtr! {
        return try CoreNode.allocBinaryOp(_.allocator, lhs, op, rhs);
    }

    fn cmpRef(lhs_col: string, op: string, rhs_col: string): CoreNodePtr! {
        const lhs = try parseReferenceExpression(_.allocator, lhs_col);
        const rhs = try parseReferenceExpression(_.allocator, rhs_col);
        return try CoreNode.allocBinaryOp(_.allocator, lhs, op, rhs);
    }

    fn eq(col: string, v: SqlValue): CoreNodePtr! {
        return try _.cmp(col, "=", v);
    }

    fn neq(col: string, v: SqlValue): CoreNodePtr! {
        return try _.cmp(col, "!=", v);
    }

    fn lt(col: string, v: SqlValue): CoreNodePtr! {
        return try _.cmp(col, "<", v);
    }

    fn lte(col: string, v: SqlValue): CoreNodePtr! {
        return try _.cmp(col, "<=", v);
    }

    fn gt(col: string, v: SqlValue): CoreNodePtr! {
        return try _.cmp(col, ">", v);
    }

    fn gte(col: string, v: SqlValue): CoreNodePtr! {
        return try _.cmp(col, ">=", v);
    }

    fn like(col: string, pattern: string): CoreNodePtr! {
        return try _.cmp(col, "like", SqlValue.fromString(pattern));
    }

    fn ilike(col: string, pattern: string): CoreNodePtr! {
        return try _.cmp(col, "ilike", SqlValue.fromString(pattern));
    }

    fn isNull(col: string): CoreNodePtr! {
        const lhs = try parseReferenceExpression(_.allocator, col);
        const rhs = try CoreNode.allocImmediateValue(_.allocator, SqlValue.nil());
        return try CoreNode.allocBinaryOp(_.allocator, lhs, "is", rhs);
    }

    fn isNotNull(col: string): CoreNodePtr! {
        const lhs = try parseReferenceExpression(_.allocator, col);
        const rhs = try CoreNode.allocImmediateValue(_.allocator, SqlValue.nil());
        return try CoreNode.allocBinaryOp(_.allocator, lhs, "is not", rhs);
    }

    fn inList(col: string, values: []const SqlValue): CoreNodePtr! {
        const lhs = try parseReferenceExpression(_.allocator, col);
        const rhs = try CoreNode.allocPrimitiveValueList(_.allocator, values);
        return try CoreNode.allocBinaryOp(_.allocator, lhs, "in", rhs);
    }

    fn notInList(col: string, values: []const SqlValue): CoreNodePtr! {
        const lhs = try parseReferenceExpression(_.allocator, col);
        const rhs = try CoreNode.allocPrimitiveValueList(_.allocator, values);
        return try CoreNode.allocBinaryOp(_.allocator, lhs, "not in", rhs);
    }

    fn between(col: string, low: SqlValue, high: SqlValue): CoreNodePtr! {
        const lhs = try parseReferenceExpression(_.allocator, col);
        const low_n = try CoreNode.allocValue(_.allocator, low);
        const high_n = try CoreNode.allocValue(_.allocator, high);
        const and_n = try CoreNode.allocAnd(_.allocator, low_n, high_n);
        return try CoreNode.allocBinaryOp(_.allocator, lhs, "between", and_n);
    }

    fn andAll(exprs: []const CoreNodePtr): CoreNodePtr! {
        if (exprs.len == 0) {
            return try CoreNode.allocRawSql(_.allocator, "1 = 1");
        }
        let acc = exprs[0];
        let i: usize = 1;
        while (i < exprs.len) : (i += 1) {
            acc = try CoreNode.allocAnd(_.allocator, acc, exprs[i]);
        }
        if (exprs.len > 1) {
            return try CoreNode.allocParens(_.allocator, acc);
        }
        return acc;
    }

    fn orAll(exprs: []const CoreNodePtr): CoreNodePtr! {
        if (exprs.len == 0) {
            return try CoreNode.allocRawSql(_.allocator, "1 = 0");
        }
        let acc = exprs[0];
        let i: usize = 1;
        while (i < exprs.len) : (i += 1) {
            acc = try CoreNode.allocOr(_.allocator, acc, exprs[i]);
        }
        if (exprs.len > 1) {
            return try CoreNode.allocParens(_.allocator, acc);
        }
        return acc;
    }

    fn not(expr: CoreNodePtr): CoreNodePtr! {
        return try CoreNode.allocUnaryOp(_.allocator, "not", expr);
    }

    fn neg(expr: CoreNodePtr): CoreNodePtr! {
        return try CoreNode.allocUnaryOp(_.allocator, "-", expr);
    }

    fn exists(subquery: CompiledQuery): CoreNodePtr! {
        const sub = try CoreNode.allocSubquery(_.allocator, subquery.sql, subquery.parameters);
        return try CoreNode.allocUnaryOp(_.allocator, "exists", sub);
    }

    fn notExists(subquery: CompiledQuery): CoreNodePtr! {
        const sub = try CoreNode.allocSubquery(_.allocator, subquery.sql, subquery.parameters);
        return try CoreNode.allocUnaryOp(_.allocator, "not exists", sub);
    }

    fn parens(expr: CoreNodePtr): CoreNodePtr! {
        return try CoreNode.allocParens(_.allocator, expr);
    }

    fn cast(dialect: Dialect, expr: CoreNodePtr, data_type: string): CoreNodePtr! {
        let compiler = dialect.createCompiler(_.allocator);
        defer compiler.deinit();
        const compiled = try compiler.compileQuery(OperationNode.fromDml(DmlNode.fromCast(CastNode.create(expr, data_type))));
        let sub = try CoreNode.allocSubquery(_.allocator, compiled.sql, compiled.parameters);
        sub.subquery.parenthesized = false;
        return sub;
    }

    fn caseBuilder(): CaseBuilder {
        return CaseBuilder.create(_.allocator);
    }

    fn caseValue(value_expr: CoreNodePtr): CaseBuilder {
        return CaseBuilder.createWithValue(_.allocator, value_expr);
    }

    fn fnMod(): FunctionModule {
        return FunctionModule.create(_.allocator);
    }

    fn jsonPath(
        dialect: Dialect,
        col_ref: string,
        op: JsonOperatorKind,
        legs: []const JsonPathLegNode,
    ): CoreNodePtr! {
        let path = JsonPathNode.create(op);
        let i: usize = 0;
        while (i < legs.len) : (i += 1) {
            path = try path.cloneWithLeg(_.allocator, legs[i]);
        }
        const jr = JsonReferenceNode.create(ReferenceNode.parse(col_ref), path);
        let compiler = dialect.createCompiler(_.allocator);
        defer compiler.deinit();
        const compiled = try compiler.compileQuery(OperationNode.fromDml(DmlNode.fromJsonReference(jr)));
        let sub = try CoreNode.allocSubquery(_.allocator, compiled.sql, compiled.parameters);
        sub.subquery.parenthesized = false;
        return sub;
    }
}

/// Top-level factory matching Kysely's `expressionBuilder()`.
pub fn expressionBuilder(allocator: std.mem.Allocator): ExpressionBuilder {
    return ExpressionBuilder.create(allocator);
}
