// Dialect JSON helpers (postgres, mysql, sqlite, mssql), AST string parsers,
// and Readonly Kysely wrappers (ReadonlyCompiledQuery, ReadonlyQueryCreator, ReadonlyKysely).
// Mirrors upstream kysely/dist/helpers/*, kysely/dist/parser/*, and kysely/dist/readonly/*.

import { strEq, eqIgnoreCase, trim, isSpace, findByte } from "cap:ascii";
import {
    SqlValue,
    SqlField,
    SqlRow,
    QueryResult,
    IdentifierNode,
    SchemableIdentifierNode,
    TableNode,
    ColumnNode,
    ReferenceNode,
    SelectionNode,
    RawNode,
    OrderByItemNode,
    OrderByDirection,
    OrderByNulls,
    GroupByItemNode,
    CoreNode,
    CoreNodePtr,
    splitAliasString,
    parseTableExpression,
    parseSelectExpression,
    parseReferenceExpression,
} from "./operation_nodes_core.cp";
import {
    SelectQueryNode,
    ColumnUpdateNode,
} from "./operation_nodes_dml.cp";
import {
    OperationNode,
    OperationNodeTransformer,
} from "./node_visitor.cp";
import {
    CompiledQuery,
    QueryId,
} from "./query_compiler.cp";
import {
    Dialect,
    DialectKind,
} from "./dialects.cp";
import {
    RawBuilder,
    sqlRaw,
    sqlTemplate,
    sqlId,
    sqlRef,
} from "./expression.cp";
import { SelectQueryBuilder } from "./select_builder.cp";
import { PluginPipeline } from "./plugins.cp";
const std = @import("std");

import { ManagedVec } from "cap:col";

// ============================================================================
// Dialect-Specific JSON Aggregation & Object Helpers
// (Mirrors kysely/helpers/postgres, mysql, sqlite, mssql)
// ============================================================================

pub struct JsonObjectField {
    key: string,
    expr: CoreNodePtr,

    static fn fromRef(allocator: std.mem.Allocator, key: string, col_ref: string): JsonObjectField! {
        return JsonObjectField{
            key: key,
            expr: try parseReferenceExpression(allocator, col_ref),
        };
    }

    static fn fromVal(allocator: std.mem.Allocator, key: string, val: SqlValue): JsonObjectField! {
        return JsonObjectField{
            key: key,
            expr: try CoreNode.allocValue(allocator, val),
        };
    }

    static fn fromExpr(key: string, expr: CoreNodePtr): JsonObjectField {
        return JsonObjectField{ key: key, expr: expr };
    }
}

/// PostgreSQL: `coalesce((select json_agg(agg) from (<subquery>) as agg), '[]')`
pub fn postgresJsonArrayFrom(
    allocator: std.mem.Allocator,
    subquery: SelectQueryBuilder,
): RawBuilder! {
    const compiled = try subquery.compile();
    const sub_node = try CoreNode.allocSubquery(allocator, compiled.sql, compiled.parameters);
    let frags = try unsafe { allocator.alloc(string, 2) };
    frags[0] = "coalesce((select json_agg(agg) from ";
    frags[1] = " as agg), '[]')";
    let params = try unsafe { allocator.alloc(CoreNodePtr, 1) };
    params[0] = sub_node;
    return try sqlTemplate(allocator, frags, params);
}

/// PostgreSQL: `(select to_json(obj) from (<subquery>) as obj)`
pub fn postgresJsonObjectFrom(
    allocator: std.mem.Allocator,
    subquery: SelectQueryBuilder,
): RawBuilder! {
    const compiled = try subquery.compile();
    const sub_node = try CoreNode.allocSubquery(allocator, compiled.sql, compiled.parameters);
    let frags = try unsafe { allocator.alloc(string, 2) };
    frags[0] = "(select to_json(obj) from ";
    frags[1] = " as obj)";
    let params = try unsafe { allocator.alloc(CoreNodePtr, 1) };
    params[0] = sub_node;
    return try sqlTemplate(allocator, frags, params);
}

/// PostgreSQL: `json_build_object('k1', expr1, 'k2', expr2)`
pub fn postgresJsonBuildObject(
    allocator: std.mem.Allocator,
    fields: []const JsonObjectField,
): RawBuilder! {
    return try buildJsonObjectCall(allocator, "json_build_object", fields);
}

/// MySQL: `coalesce((select json_arrayagg(json_object(...)) from (<subquery>) as agg), json_array())`
pub fn mysqlJsonArrayFrom(
    allocator: std.mem.Allocator,
    subquery: SelectQueryBuilder,
): RawBuilder! {
    const compiled = try subquery.compile();
    const sub_node = try CoreNode.allocSubquery(allocator, compiled.sql, compiled.parameters);
    let frags = try unsafe { allocator.alloc(string, 2) };
    frags[0] = "coalesce((select json_arrayagg(agg) from ";
    frags[1] = " as agg), json_array())";
    let params = try unsafe { allocator.alloc(CoreNodePtr, 1) };
    params[0] = sub_node;
    return try sqlTemplate(allocator, frags, params);
}

/// MySQL: `(select json_object(...) from (<subquery>) as obj)`
pub fn mysqlJsonObjectFrom(
    allocator: std.mem.Allocator,
    subquery: SelectQueryBuilder,
): RawBuilder! {
    const compiled = try subquery.compile();
    const sub_node = try CoreNode.allocSubquery(allocator, compiled.sql, compiled.parameters);
    let frags = try unsafe { allocator.alloc(string, 2) };
    frags[0] = "(select json_object(obj) from ";
    frags[1] = " as obj)";
    let params = try unsafe { allocator.alloc(CoreNodePtr, 1) };
    params[0] = sub_node;
    return try sqlTemplate(allocator, frags, params);
}

/// MySQL: `json_object('k1', expr1, 'k2', expr2)`
pub fn mysqlJsonBuildObject(
    allocator: std.mem.Allocator,
    fields: []const JsonObjectField,
): RawBuilder! {
    return try buildJsonObjectCall(allocator, "json_object", fields);
}

/// SQLite: `coalesce((select json_group_array(json_object(...)) from (<subquery>) as agg), '[]')`
pub fn sqliteJsonArrayFrom(
    allocator: std.mem.Allocator,
    subquery: SelectQueryBuilder,
): RawBuilder! {
    const compiled = try subquery.compile();
    const sub_node = try CoreNode.allocSubquery(allocator, compiled.sql, compiled.parameters);
    let frags = try unsafe { allocator.alloc(string, 2) };
    frags[0] = "coalesce((select json_group_array(agg) from ";
    frags[1] = " as agg), '[]')";
    let params = try unsafe { allocator.alloc(CoreNodePtr, 1) };
    params[0] = sub_node;
    return try sqlTemplate(allocator, frags, params);
}

/// SQLite: `(select json_object(...) from (<subquery>) as obj)`
pub fn sqliteJsonObjectFrom(
    allocator: std.mem.Allocator,
    subquery: SelectQueryBuilder,
): RawBuilder! {
    const compiled = try subquery.compile();
    const sub_node = try CoreNode.allocSubquery(allocator, compiled.sql, compiled.parameters);
    let frags = try unsafe { allocator.alloc(string, 2) };
    frags[0] = "(select json_object(obj) from ";
    frags[1] = " as obj)";
    let params = try unsafe { allocator.alloc(CoreNodePtr, 1) };
    params[0] = sub_node;
    return try sqlTemplate(allocator, frags, params);
}

/// SQLite: `json_object('k1', expr1, 'k2', expr2)`
pub fn sqliteJsonBuildObject(
    allocator: std.mem.Allocator,
    fields: []const JsonObjectField,
): RawBuilder! {
    return try buildJsonObjectCall(allocator, "json_object", fields);
}

/// MSSQL: `coalesce((select * from (<subquery>) as [agg] for json path), '[]')`
pub fn mssqlJsonArrayFrom(
    allocator: std.mem.Allocator,
    subquery: SelectQueryBuilder,
): RawBuilder! {
    const compiled = try subquery.compile();
    const sub_node = try CoreNode.allocSubquery(allocator, compiled.sql, compiled.parameters);
    let frags = try unsafe { allocator.alloc(string, 2) };
    frags[0] = "coalesce((select * from ";
    frags[1] = " as [agg] for json path), '[]')";
    let params = try unsafe { allocator.alloc(CoreNodePtr, 1) };
    params[0] = sub_node;
    return try sqlTemplate(allocator, frags, params);
}

/// MSSQL: `(select * from (<subquery>) as [obj] for json path, without_array_wrapper)`
pub fn mssqlJsonObjectFrom(
    allocator: std.mem.Allocator,
    subquery: SelectQueryBuilder,
): RawBuilder! {
    const compiled = try subquery.compile();
    const sub_node = try CoreNode.allocSubquery(allocator, compiled.sql, compiled.parameters);
    let frags = try unsafe { allocator.alloc(string, 2) };
    frags[0] = "(select * from ";
    frags[1] = " as [obj] for json path, without_array_wrapper)";
    let params = try unsafe { allocator.alloc(CoreNodePtr, 1) };
    params[0] = sub_node;
    return try sqlTemplate(allocator, frags, params);
}

/// Unified dialect-dispatched `jsonArrayFrom`.
pub fn jsonArrayFrom(
    allocator: std.mem.Allocator,
    dialect: Dialect,
    subquery: SelectQueryBuilder,
): RawBuilder! {
    switch (dialect.kind) {
        .Postgres, .Pglite => return try postgresJsonArrayFrom(allocator, subquery),
        .Mysql => return try mysqlJsonArrayFrom(allocator, subquery),
        .Sqlite => return try sqliteJsonArrayFrom(allocator, subquery),
        .Mssql => return try mssqlJsonArrayFrom(allocator, subquery),
    }
}

/// Unified dialect-dispatched `jsonObjectFrom`.
pub fn jsonObjectFrom(
    allocator: std.mem.Allocator,
    dialect: Dialect,
    subquery: SelectQueryBuilder,
): RawBuilder! {
    switch (dialect.kind) {
        .Postgres, .Pglite => return try postgresJsonObjectFrom(allocator, subquery),
        .Mysql => return try mysqlJsonObjectFrom(allocator, subquery),
        .Sqlite => return try sqliteJsonObjectFrom(allocator, subquery),
        .Mssql => return try mssqlJsonObjectFrom(allocator, subquery),
    }
}

/// Unified dialect-dispatched `jsonBuildObject`.
pub fn jsonBuildObject(
    allocator: std.mem.Allocator,
    dialect: Dialect,
    fields: []const JsonObjectField,
): RawBuilder! {
    switch (dialect.kind) {
        .Postgres, .Pglite => return try postgresJsonBuildObject(allocator, fields),
        .Mysql => return try mysqlJsonBuildObject(allocator, fields),
        .Sqlite => return try sqliteJsonBuildObject(allocator, fields),
        .Mssql => return try buildJsonObjectCall(allocator, "json_object", fields),
    }
}

fn buildJsonObjectCall(
    allocator: std.mem.Allocator,
    func_name: string,
    fields: []const JsonObjectField,
): RawBuilder! {
    if (fields.len == 0) {
        const empty_sql = try std.fmt.allocPrint(allocator, "{s}()", .{func_name});
        return try sqlRaw(allocator, empty_sql);
    }
    let frags = try unsafe { allocator.alloc(string, fields.len * 2 + 1) };
    let params = try unsafe { allocator.alloc(CoreNodePtr, fields.len * 2) };
    frags[0] = try std.fmt.allocPrint(allocator, "{s}(", .{func_name});
    let i: usize = 0;
    while (i < fields.len) : (i += 1) {
        params[i * 2] = try CoreNode.allocImmediateValue(allocator, SqlValue.fromString(fields[i].key));
        frags[i * 2 + 1] = ", ";
        params[i * 2 + 1] = fields[i].expr;
        frags[i * 2 + 2] = if (i + 1 < fields.len) ", " else ")";
    }
    return try sqlTemplate(allocator, frags, params);
}

// ============================================================================
// Kysely Expression & Clause String Parsers (Mirrors dist/parser/*)
// ============================================================================

/// Parses an ORDER BY specification string such as `"created_at desc nulls last"`,
/// `"name asc"`, or `"person.id"`.
pub fn parseOrderByString(allocator: std.mem.Allocator, spec: string): OrderByItemNode! {
    const s = trim(spec);
    let tokens = ManagedVec<string>.init(allocator);

    let i: usize = 0;
    while (i < s.len) {
        while (i < s.len && isSpace(s[i])) : (i += 1) {}
        if (i >= s.len) break;
        const start = i;
        while (i < s.len && !isSpace(s[i])) : (i += 1) {}
        try tokens.push(s[start..i]);
    }

    if (tokens.items.len == 0) {
        return OrderByItemNode.create(try parseReferenceExpression(allocator, ""), null);
    }

    const col_expr = try parseReferenceExpression(allocator, tokens.items[0]);
    let item = OrderByItemNode.create(col_expr, null);

    let t: usize = 1;
    while (t < tokens.items.len) : (t += 1) {
        const tok = tokens.items[t];
        if (eqIgnoreCase(tok, "asc")) {
            item.direction = .Asc;
        } else if (eqIgnoreCase(tok, "desc")) {
            item.direction = .Desc;
        } else if (eqIgnoreCase(tok, "nulls") && t + 1 < tokens.items.len) {
            t += 1;
            if (eqIgnoreCase(tokens.items[t], "first")) {
                item.nulls = .First;
            } else if (eqIgnoreCase(tokens.items[t], "last")) {
                item.nulls = .Last;
            }
        } else if (eqIgnoreCase(tok, "collate") && t + 1 < tokens.items.len) {
            t += 1;
            item.collation = IdentifierNode.create(tokens.items[t]);
        }
    }
    return item;
}

/// Parses a comma-separated list of column references into `[]const SelectionNode`.
pub fn parseSelectList(allocator: std.mem.Allocator, csv_cols: string): ([]const SelectionNode)! {
    let out: std.ArrayListUnmanaged(SelectionNode) = .empty;
    let start: usize = 0;
    let i: usize = 0;
    while (i <= csv_cols.len) : (i += 1) {
        if (i == csv_cols.len || csv_cols[i] == ',') {
            const part = trim(csv_cols[start..i]);
            if (part.len > 0) {
                try out.append(allocator, try parseSelectExpression(allocator, part));
            }
            start = i + 1;
        }
    }
    return try out.toOwnedSlice(allocator);
}

/// Parses a comma-separated list of GROUP BY column references.
pub fn parseGroupByList(allocator: std.mem.Allocator, csv_cols: string): ([]const GroupByItemNode)! {
    let out: std.ArrayListUnmanaged(GroupByItemNode) = .empty;
    let start: usize = 0;
    let i: usize = 0;
    while (i <= csv_cols.len) : (i += 1) {
        if (i == csv_cols.len || csv_cols[i] == ',') {
            const part = trim(csv_cols[start..i]);
            if (part.len > 0) {
                try out.append(allocator, GroupByItemNode.create(try parseReferenceExpression(allocator, part)));
            }
            start = i + 1;
        }
    }
    return try out.toOwnedSlice(allocator);
}

/// Parses a slice of `SqlField` into `[]const ColumnUpdateNode`.
pub fn parseUpdateObject(allocator: std.mem.Allocator, fields: []const SqlField): ([]const ColumnUpdateNode)! {
    let out = try unsafe { allocator.alloc(ColumnUpdateNode, fields.len) };
    let i: usize = 0;
    while (i < fields.len) : (i += 1) {
        const col_n = try CoreNode.allocColumn(allocator, ColumnNode.create(fields[i].key));
        const val_n = try CoreNode.allocValue(allocator, fields[i].value);
        out[i] = ColumnUpdateNode.create(col_n, val_n);
    }
    return out;
}

/// Splits a qualified reference `"schema.table.col"` into its components.
pub struct ParsedReference {
    schema: string? = null,
    table: string? = null,
    column: string,
}

pub fn parseQualifiedReference(raw: string): ParsedReference {
    const s = trim(raw);
    if (d1 := findByte(s, '.', 0)) {
        if (d2 := findByte(s, '.', d1 + 1)) {
            return ParsedReference{
                schema: trim(s[0..d1]),
                table: trim(s[d1 + 1 .. d2]),
                column: trim(s[d2 + 1 .. s.len]),
            };
        }
        return ParsedReference{
            schema: null,
            table: trim(s[0..d1]),
            column: trim(s[d1 + 1 .. s.len]),
        };
    }
    return ParsedReference{
        schema: null,
        table: null,
        column: s,
    };
}

/// Validates whether a table/column identifier contains only safe SQL identifier characters.
pub fn isSafeSimpleIdentifier(name: string): bool {
    if (name.len == 0) return false;
    let i: usize = 0;
    while (i < name.len) : (i += 1) {
        const ch = name[i];
        const is_alpha = (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z');
        const is_digit = ch >= '0' && ch <= '9';
        const is_ok = is_alpha || (i > 0 && is_digit) || ch == '_' || ch == '$';
        if (!is_ok) return false;
    }
    return true;
}

// ============================================================================
// Readonly Kysely Facade (Mirrors kysely/dist/readonly/*)
// ============================================================================

pub err ReadonlyError {
    MutationNotAllowed,
}

pub struct ReadonlyCompiledQuery {
    sql: string,
    parameters: []const SqlValue = [],
    query_id: QueryId = QueryId.fromString(""),

    static fn fromCompiled(q: CompiledQuery): ReadonlyCompiledQuery {
        return ReadonlyCompiledQuery{
            sql: q.sql,
            parameters: q.parameters,
            query_id: q.query_id,
        };
    }

    fn isReadOnlySql(): bool {
        const s = trim(_.sql);
        if (s.len < 4) return false;
        if (s.len >= 6 && eqIgnoreCase(s[0..6], "select")) return true;
        if (s.len >= 4 && eqIgnoreCase(s[0..4], "with")) return true;
        if (s.len >= 7 && eqIgnoreCase(s[0..7], "explain")) return true;
        if (s.len >= 4 && eqIgnoreCase(s[0..4], "show")) return true;
        if (s.len >= 6 && eqIgnoreCase(s[0..6], "pragma")) return true;
        return false;
    }
}

pub struct ReadonlyQueryCreator {
    allocator: std.mem.Allocator,
    dialect: Dialect,
    plugins: PluginPipeline = PluginPipeline.empty(),

    static fn create(allocator: std.mem.Allocator, dialect: Dialect): ReadonlyQueryCreator {
        return ReadonlyQueryCreator{
            allocator: allocator,
            dialect: dialect,
            plugins: PluginPipeline.empty(),
        };
    }

    fn selectFrom(table: string): SelectQueryBuilder! {
        return try SelectQueryBuilder.createFrom(_.allocator, _.dialect, table);
    }

    fn selectNoFrom(): SelectQueryBuilder {
        return SelectQueryBuilder.create(_.allocator, _.dialect);
    }

    fn compileSelect(qb: SelectQueryBuilder): ReadonlyCompiledQuery! {
        const qid = try QueryId.create(_.allocator);
        const transformed = try _.plugins.transformQuery(_.allocator, qb.toOperationNode(), qid);
        const compiled = try _.dialect.compile(_.allocator, transformed);
        return ReadonlyCompiledQuery.fromCompiled(compiled);
    }
}

pub struct ReadonlyKysely {
    allocator: std.mem.Allocator,
    dialect: Dialect,
    plugins: PluginPipeline = PluginPipeline.empty(),

    static fn create(allocator: std.mem.Allocator, dialect: Dialect): ReadonlyKysely {
        return ReadonlyKysely{
            allocator: allocator,
            dialect: dialect,
            plugins: PluginPipeline.empty(),
        };
    }

    fn selectFrom(table: string): SelectQueryBuilder! {
        return try SelectQueryBuilder.createFrom(_.allocator, _.dialect, table);
    }

    fn selectNoFrom(): SelectQueryBuilder {
        return SelectQueryBuilder.create(_.allocator, _.dialect);
    }

    fn assertReadOnly(compiled: CompiledQuery)! {
        const ro = ReadonlyCompiledQuery.fromCompiled(compiled);
        if (!ro.isReadOnlySql()) return err.MutationNotAllowed;
    }
}
