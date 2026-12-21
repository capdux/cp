// Core SQL value types, query result containers, and core AST operation nodes for kysely.
// Covers identifiers, tables, columns, references, aliases, selections, values, raw SQL,
// operators, unary/binary operations, parens, logical combinators, WHERE/HAVING, FROM/JOIN/ON,
// ORDER BY, GROUP BY, LIMIT/OFFSET/FETCH/TOP, DISTINCT ON, RETURNING, and OUTPUT nodes.

import { strEq, eqIgnoreCase, trim, isSpace, findByte } from "cap:ascii";
const std = @import("std");

// ============================================================================
// SQL Parameter Value & Query Result Types
// ============================================================================

pub enum SqlValueKind {
    Null,
    Bool,
    Int,
    Float,
    String,
    Bytes,
    Json,
    Date,
    Array,
    Object,
}

pub struct SqlField {
    key: string,
    value: SqlValue,
}

pub struct SqlValue {
    kind: SqlValueKind = .Null,
    bool_val: bool = false,
    int_val: i64 = 0,
    float_val: f64 = 0.0,
    str_val: string = "",
    bytes_val: []const u8 = [],
    arr_val: []const SqlValue = [],
    obj_val: []const SqlField = [],

    static fn nil(): SqlValue {
        return SqlValue{ kind: .Null };
    }

    static fn fromBool(v: bool): SqlValue {
        return SqlValue{ kind: .Bool, bool_val: v };
    }

    static fn fromInt(v: i64): SqlValue {
        return SqlValue{ kind: .Int, int_val: v };
    }

    static fn fromUsize(v: usize): SqlValue {
        return SqlValue{ kind: .Int, int_val: v as i64 };
    }

    static fn fromFloat(v: f64): SqlValue {
        return SqlValue{ kind: .Float, float_val: v };
    }

    static fn fromString(s: string): SqlValue {
        return SqlValue{ kind: .String, str_val: s };
    }

    static fn fromBytes(b: []const u8): SqlValue {
        return SqlValue{ kind: .Bytes, bytes_val: b };
    }

    static fn fromJson(raw_json: string): SqlValue {
        return SqlValue{ kind: .Json, str_val: raw_json };
    }

    static fn fromDate(iso_str: string): SqlValue {
        return SqlValue{ kind: .Date, str_val: iso_str };
    }

    static fn fromArray(items: []const SqlValue): SqlValue {
        return SqlValue{ kind: .Array, arr_val: items };
    }

    static fn fromObject(fields: []const SqlField): SqlValue {
        return SqlValue{ kind: .Object, obj_val: fields };
    }

    fn isNull(): bool {
        return _.kind == .Null;
    }

    fn isBool(): bool {
        return _.kind == .Bool;
    }

    fn isInt(): bool {
        return _.kind == .Int;
    }

    fn isFloat(): bool {
        return _.kind == .Float;
    }

    fn isNumber(): bool {
        return _.kind == .Int || _.kind == .Float;
    }

    fn isString(): bool {
        return _.kind == .String;
    }

    fn isBytes(): bool {
        return _.kind == .Bytes;
    }

    fn isJson(): bool {
        return _.kind == .Json;
    }

    fn isDate(): bool {
        return _.kind == .Date;
    }

    fn isArray(): bool {
        return _.kind == .Array;
    }

    fn isObject(): bool {
        return _.kind == .Object;
    }

    fn asInt(): i64? {
        if (_.kind == .Int) return _.int_val;
        if (_.kind == .Float) return _.float_val as i64;
        return null;
    }

    fn asFloat(): f64? {
        if (_.kind == .Float) return _.float_val;
        if (_.kind == .Int) return @floatFromInt(_.int_val);
        return null;
    }

    fn asString(): string? {
        if (_.kind == .String || _.kind == .Json || _.kind == .Date) return _.str_val;
        return null;
    }

    fn asBool(): bool? {
        if (_.kind == .Bool) return _.bool_val;
        return null;
    }

    fn getField(key: string): SqlValue? {
        if (_.kind != .Object) return null;
        let i: usize = 0;
        while (i < _.obj_val.len) : (i += 1) {
            if (strEq(_.obj_val[i].key, key)) {
                return _.obj_val[i].value;
            }
        }
        return null;
    }

    fn equals(other: SqlValue): bool {
        if (_.kind != other.kind) return false;
        switch (_.kind) {
            .Null => return true,
            .Bool => return _.bool_val == other.bool_val,
            .Int => return _.int_val == other.int_val,
            .Float => return _.float_val == other.float_val,
            .String, .Json, .Date => return strEq(_.str_val, other.str_val),
            .Bytes => return strEq(_.bytes_val, other.bytes_val),
            .Array => {
                if (_.arr_val.len != other.arr_val.len) return false;
                let i: usize = 0;
                while (i < _.arr_val.len) : (i += 1) {
                    if (!_.arr_val[i].equals(other.arr_val[i])) return false;
                }
                return true;
            },
            .Object => {
                if (_.obj_val.len != other.obj_val.len) return false;
                let i: usize = 0;
                while (i < _.obj_val.len) : (i += 1) {
                    if (!strEq(_.obj_val[i].key, other.obj_val[i].key)) return false;
                    if (!_.obj_val[i].value.equals(other.obj_val[i].value)) return false;
                }
                return true;
            },
        }
    }

    fn clone(allocator: std.mem.Allocator): SqlValue! {
        switch (_.kind) {
            .Null => return SqlValue.nil(),
            .Bool => return SqlValue.fromBool(_.bool_val),
            .Int => return SqlValue.fromInt(_.int_val),
            .Float => return SqlValue.fromFloat(_.float_val),
            .String => return SqlValue.fromString(try unsafe { allocator.dupe(u8, _.str_val) }),
            .Json => return SqlValue.fromJson(try unsafe { allocator.dupe(u8, _.str_val) }),
            .Date => return SqlValue.fromDate(try unsafe { allocator.dupe(u8, _.str_val) }),
            .Bytes => return SqlValue.fromBytes(try unsafe { allocator.dupe(u8, _.bytes_val) }),
            .Array => {
                let items = try unsafe { allocator.alloc(SqlValue, _.arr_val.len) };
                let i: usize = 0;
                while (i < _.arr_val.len) : (i += 1) {
                    items[i] = try _.arr_val[i].clone(allocator);
                }
                return SqlValue.fromArray(items);
            },
            .Object => {
                let fields = try unsafe { allocator.alloc(SqlField, _.obj_val.len) };
                let i: usize = 0;
                while (i < _.obj_val.len) : (i += 1) {
                    fields[i] = SqlField{
                        key: try unsafe { allocator.dupe(u8, _.obj_val[i].key) },
                        value: try _.obj_val[i].value.clone(allocator),
                    };
                }
                return SqlValue.fromObject(fields);
            },
        }
    }

    fn formatLiteral(allocator: std.mem.Allocator): string! {
        switch (_.kind) {
            .Null => return try unsafe { allocator.dupe(u8, "null") },
            .Bool => return try unsafe { allocator.dupe(u8, if (_.bool_val) "true" else "false") },
            .Int => return try std.fmt.allocPrint(allocator, "{d}", .{_.int_val}),
            .Float => return try std.fmt.allocPrint(allocator, "{d}", .{_.float_val}),
            .String, .Json, .Date => {
                let out: std.ArrayListUnmanaged(u8) = .empty;
                try out.append(allocator, '\'');
                let i: usize = 0;
                while (i < _.str_val.len) : (i += 1) {
                    const ch = _.str_val[i];
                    if (ch == '\'') {
                        try out.append(allocator, '\'');
                        try out.append(allocator, '\'');
                    } else {
                        try out.append(allocator, ch);
                    }
                }
                try out.append(allocator, '\'');
                return try out.toOwnedSlice(allocator);
            },
            .Bytes => {
                let out: std.ArrayListUnmanaged(u8) = .empty;
                try out.appendSlice(allocator, "X'");
                const hex = "0123456789abcdef";
                let i: usize = 0;
                while (i < _.bytes_val.len) : (i += 1) {
                    const b = _.bytes_val[i];
                    try out.append(allocator, hex[usize(b >> 4)]);
                    try out.append(allocator, hex[usize(b & 0x0F)]);
                }
                try out.append(allocator, '\'');
                return try out.toOwnedSlice(allocator);
            },
            .Array => {
                let out: std.ArrayListUnmanaged(u8) = .empty;
                try out.append(allocator, '(');
                let i: usize = 0;
                while (i < _.arr_val.len) : (i += 1) {
                    if (i > 0) try out.appendSlice(allocator, ", ");
                    const elem_s = try _.arr_val[i].formatLiteral(allocator);
                    try out.appendSlice(allocator, elem_s);
                }
                try out.append(allocator, ')');
                return try out.toOwnedSlice(allocator);
            },
            .Object => {
                let out: std.ArrayListUnmanaged(u8) = .empty;
                try out.append(allocator, '{');
                let i: usize = 0;
                while (i < _.obj_val.len) : (i += 1) {
                    if (i > 0) try out.appendSlice(allocator, ", ");
                    try out.append(allocator, '"');
                    try out.appendSlice(allocator, _.obj_val[i].key);
                    try out.appendSlice(allocator, "\": ");
                    const val_s = try _.obj_val[i].value.formatLiteral(allocator);
                    try out.appendSlice(allocator, val_s);
                }
                try out.append(allocator, '}');
                return try out.toOwnedSlice(allocator);
            },
        }
    }
}

pub struct SqlRow {
    fields: []const SqlField = [],

    static fn empty(): SqlRow {
        return SqlRow{ fields: [] };
    }

    static fn fromFields(fields: []const SqlField): SqlRow {
        return SqlRow{ fields: fields };
    }

    fn len(): usize {
        return _.fields.len;
    }

    fn get(key: string): SqlValue? {
        let i: usize = 0;
        while (i < _.fields.len) : (i += 1) {
            if (strEq(_.fields[i].key, key)) return _.fields[i].value;
        }
        return null;
    }

    fn has(key: string): bool {
        return _.get(key) != null;
    }

    fn getString(key: string): string? {
        if (v := _.get(key)) {
            return v.asString();
        }
        return null;
    }

    fn getInt(key: string): i64? {
        if (v := _.get(key)) {
            return v.asInt();
        }
        return null;
    }

    fn getBool(key: string): bool? {
        if (v := _.get(key)) {
            return v.asBool();
        }
        return null;
    }

    fn clone(allocator: std.mem.Allocator): SqlRow! {
        let out = try unsafe { allocator.alloc(SqlField, _.fields.len) };
        let i: usize = 0;
        while (i < _.fields.len) : (i += 1) {
            out[i] = SqlField{
                key: try unsafe { allocator.dupe(u8, _.fields[i].key) },
                value: try _.fields[i].value.clone(allocator),
            };
        }
        return SqlRow{ fields: out };
    }
}

pub struct QueryResult {
    rows: []const SqlRow = [],
    insert_id: i64? = null,
    num_affected_rows: u64? = null,
    num_changed_rows: u64? = null,

    static fn empty(): QueryResult {
        return QueryResult{};
    }

    static fn withRows(rows: []const SqlRow): QueryResult {
        return QueryResult{ rows: rows };
    }

    static fn withAffected(num_affected: u64, insert_id: i64?): QueryResult {
        return QueryResult{
            rows: [],
            insert_id: insert_id,
            num_affected_rows: num_affected,
        };
    }

    fn rowCount(): usize {
        return _.rows.len;
    }

    fn first(): SqlRow? {
        if (_.rows.len == 0) return null;
        return _.rows[0];
    }

    fn clone(allocator: std.mem.Allocator): QueryResult! {
        let out_rows = try unsafe { allocator.alloc(SqlRow, _.rows.len) };
        let i: usize = 0;
        while (i < _.rows.len) : (i += 1) {
            out_rows[i] = try _.rows[i].clone(allocator);
        }
        return QueryResult{
            rows: out_rows,
            insert_id: _.insert_id,
            num_affected_rows: _.num_affected_rows,
            num_changed_rows: _.num_changed_rows,
        };
    }
}

// ============================================================================
// OperationNodeKind — Complete Kysely AST Discriminant
// ============================================================================

pub enum OperationNodeKind {
    // Core AST nodes
    IdentifierNode,
    SchemableIdentifierNode,
    TableNode,
    ColumnNode,
    ReferenceNode,
    AliasNode,
    SelectionNode,
    SelectAllNode,
    ValueNode,
    ValueListNode,
    PrimitiveValueListNode,
    RawNode,
    OperatorNode,
    UnaryOperationNode,
    BinaryOperationNode,
    ParensNode,
    AndNode,
    OrNode,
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
    SubqueryNode,

    // DML & expression AST nodes
    SelectQueryNode,
    InsertQueryNode,
    UpdateQueryNode,
    DeleteQueryNode,
    MergeQueryNode,
    ValuesNode,
    ColumnUpdateNode,
    OnConflictNode,
    OnDuplicateKeyNode,
    WithNode,
    CommonTableExpressionNode,
    CommonTableExpressionNameNode,
    SetOperationNode,
    CaseNode,
    WhenNode,
    AggregateFunctionNode,
    OverNode,
    CastNode,
    JsonReferenceNode,
    JsonPathNode,
    JsonPathLegNode,
    ExplainNode,
    CollateNode,
    DefaultInsertValueNode,
    MatchedNode,
    UsingNode,

    // DDL & schema AST nodes
    CreateTableNode,
    AlterTableNode,
    DropTableNode,
    CreateIndexNode,
    DropIndexNode,
    CreateSchemaNode,
    DropSchemaNode,
    CreateViewNode,
    DropViewNode,
    RefreshMaterializedViewNode,
    CreateTypeNode,
    DropTypeNode,
    ColumnDefinitionNode,
    ConstraintNode,
    PrimaryKeyConstraintNode,
    UniqueConstraintNode,
    ForeignKeyConstraintNode,
    CheckConstraintNode,
    ReferencesNode,
    DataTypeNode,
    GeneratedNode,
    DefaultValueNode,
    AddColumnNode,
    DropColumnNode,
    RenameColumnNode,
    AlterColumnNode,
    ModifyColumnNode,
    AddConstraintNode,
    DropConstraintNode,
    AddIndexNode,
    DropIndexAlterNode,
    ListNode,
}

pub fn operationNodeKindName(kind: OperationNodeKind): string {
    switch (kind) {
        .IdentifierNode => return "IdentifierNode",
        .SchemableIdentifierNode => return "SchemableIdentifierNode",
        .TableNode => return "TableNode",
        .ColumnNode => return "ColumnNode",
        .ReferenceNode => return "ReferenceNode",
        .AliasNode => return "AliasNode",
        .SelectionNode => return "SelectionNode",
        .SelectAllNode => return "SelectAllNode",
        .ValueNode => return "ValueNode",
        .ValueListNode => return "ValueListNode",
        .PrimitiveValueListNode => return "PrimitiveValueListNode",
        .RawNode => return "RawNode",
        .OperatorNode => return "OperatorNode",
        .UnaryOperationNode => return "UnaryOperationNode",
        .BinaryOperationNode => return "BinaryOperationNode",
        .ParensNode => return "ParensNode",
        .AndNode => return "AndNode",
        .OrNode => return "OrNode",
        .WhereNode => return "WhereNode",
        .HavingNode => return "HavingNode",
        .FromNode => return "FromNode",
        .JoinNode => return "JoinNode",
        .OnNode => return "OnNode",
        .OrderByNode => return "OrderByNode",
        .OrderByItemNode => return "OrderByItemNode",
        .GroupByNode => return "GroupByNode",
        .GroupByItemNode => return "GroupByItemNode",
        .LimitNode => return "LimitNode",
        .OffsetNode => return "OffsetNode",
        .FetchNode => return "FetchNode",
        .TopNode => return "TopNode",
        .DistinctOnNode => return "DistinctOnNode",
        .ReturningNode => return "ReturningNode",
        .OutputNode => return "OutputNode",
        .SelectModifierNode => return "SelectModifierNode",
        .SubqueryNode => return "SubqueryNode",
        .SelectQueryNode => return "SelectQueryNode",
        .InsertQueryNode => return "InsertQueryNode",
        .UpdateQueryNode => return "UpdateQueryNode",
        .DeleteQueryNode => return "DeleteQueryNode",
        .MergeQueryNode => return "MergeQueryNode",
        .ValuesNode => return "ValuesNode",
        .ColumnUpdateNode => return "ColumnUpdateNode",
        .OnConflictNode => return "OnConflictNode",
        .OnDuplicateKeyNode => return "OnDuplicateKeyNode",
        .WithNode => return "WithNode",
        .CommonTableExpressionNode => return "CommonTableExpressionNode",
        .CommonTableExpressionNameNode => return "CommonTableExpressionNameNode",
        .SetOperationNode => return "SetOperationNode",
        .CaseNode => return "CaseNode",
        .WhenNode => return "WhenNode",
        .AggregateFunctionNode => return "AggregateFunctionNode",
        .OverNode => return "OverNode",
        .CastNode => return "CastNode",
        .JsonReferenceNode => return "JsonReferenceNode",
        .JsonPathNode => return "JsonPathNode",
        .JsonPathLegNode => return "JsonPathLegNode",
        .ExplainNode => return "ExplainNode",
        .CollateNode => return "CollateNode",
        .DefaultInsertValueNode => return "DefaultInsertValueNode",
        .MatchedNode => return "MatchedNode",
        .UsingNode => return "UsingNode",
        .CreateTableNode => return "CreateTableNode",
        .AlterTableNode => return "AlterTableNode",
        .DropTableNode => return "DropTableNode",
        .CreateIndexNode => return "CreateIndexNode",
        .DropIndexNode => return "DropIndexNode",
        .CreateSchemaNode => return "CreateSchemaNode",
        .DropSchemaNode => return "DropSchemaNode",
        .CreateViewNode => return "CreateViewNode",
        .DropViewNode => return "DropViewNode",
        .RefreshMaterializedViewNode => return "RefreshMaterializedViewNode",
        .CreateTypeNode => return "CreateTypeNode",
        .DropTypeNode => return "DropTypeNode",
        .ColumnDefinitionNode => return "ColumnDefinitionNode",
        .ConstraintNode => return "ConstraintNode",
        .PrimaryKeyConstraintNode => return "PrimaryKeyConstraintNode",
        .UniqueConstraintNode => return "UniqueConstraintNode",
        .ForeignKeyConstraintNode => return "ForeignKeyConstraintNode",
        .CheckConstraintNode => return "CheckConstraintNode",
        .ReferencesNode => return "ReferencesNode",
        .DataTypeNode => return "DataTypeNode",
        .GeneratedNode => return "GeneratedNode",
        .DefaultValueNode => return "DefaultValueNode",
        .AddColumnNode => return "AddColumnNode",
        .DropColumnNode => return "DropColumnNode",
        .RenameColumnNode => return "RenameColumnNode",
        .AlterColumnNode => return "AlterColumnNode",
        .ModifyColumnNode => return "ModifyColumnNode",
        .AddConstraintNode => return "AddConstraintNode",
        .DropConstraintNode => return "DropConstraintNode",
        .AddIndexNode => return "AddIndexNode",
        .DropIndexAlterNode => return "DropIndexNode",
        .ListNode => return "ListNode",
    }
}

// ============================================================================
// Core AST Operation Nodes
// ============================================================================

pub struct IdentifierNode {
    name: string,

    static fn create(name: string): IdentifierNode {
        return IdentifierNode{ name: name };
    }

    fn kind(): OperationNodeKind {
        return .IdentifierNode;
    }

    fn clone(allocator: std.mem.Allocator): IdentifierNode! {
        return IdentifierNode{ name: try unsafe { allocator.dupe(u8, _.name) } };
    }
}

pub struct SchemableIdentifierNode {
    schema: IdentifierNode? = null,
    name: IdentifierNode,

    static fn create(name: string): SchemableIdentifierNode {
        return SchemableIdentifierNode{
            schema: null,
            name: IdentifierNode.create(name),
        };
    }

    static fn createWithSchema(schema: string, name: string): SchemableIdentifierNode {
        return SchemableIdentifierNode{
            schema: IdentifierNode.create(schema),
            name: IdentifierNode.create(name),
        };
    }

    static fn parse(raw: string): SchemableIdentifierNode {
        if (dot_idx := findByte(raw, '.', 0)) {
            return SchemableIdentifierNode.createWithSchema(
                trim(raw[0..dot_idx]),
                trim(raw[dot_idx + 1 .. raw.len]),
            );
        }
        return SchemableIdentifierNode.create(trim(raw));
    }

    fn kind(): OperationNodeKind {
        return .SchemableIdentifierNode;
    }

    fn withSchema(schema_name: string): SchemableIdentifierNode {
        return SchemableIdentifierNode{
            schema: IdentifierNode.create(schema_name),
            name: _.name,
        };
    }

    fn clone(allocator: std.mem.Allocator): SchemableIdentifierNode! {
        return SchemableIdentifierNode{
            schema: if (s := _.schema) try s.clone(allocator) else null,
            name: try _.name.clone(allocator),
        };
    }
}

pub struct TableNode {
    table: SchemableIdentifierNode,

    static fn create(name: string): TableNode {
        return TableNode{ table: SchemableIdentifierNode.parse(name) };
    }

    static fn createWithSchema(schema: string, name: string): TableNode {
        return TableNode{ table: SchemableIdentifierNode.createWithSchema(schema, name) };
    }

    fn kind(): OperationNodeKind {
        return .TableNode;
    }

    fn tableName(): string {
        return _.table.name.name;
    }

    fn schemaName(): string? {
        if (s := _.table.schema) return s.name;
        return null;
    }

    fn withSchema(schema_name: string): TableNode {
        return TableNode{ table: _.table.withSchema(schema_name) };
    }

    fn clone(allocator: std.mem.Allocator): TableNode! {
        return TableNode{ table: try _.table.clone(allocator) };
    }
}

pub struct ColumnNode {
    column: IdentifierNode,

    static fn create(name: string): ColumnNode {
        return ColumnNode{ column: IdentifierNode.create(name) };
    }

    fn kind(): OperationNodeKind {
        return .ColumnNode;
    }

    fn columnName(): string {
        return _.column.name;
    }

    fn clone(allocator: std.mem.Allocator): ColumnNode! {
        return ColumnNode{ column: try _.column.clone(allocator) };
    }
}

pub struct SelectAllNode {
    placeholder: u8 = 0,

    static fn create(): SelectAllNode {
        return SelectAllNode{};
    }

    fn kind(): OperationNodeKind {
        return .SelectAllNode;
    }
}

pub struct ReferenceNode {
    table: TableNode? = null,
    column: ColumnNode? = null,
    is_select_all: bool = false,

    static fn create(column: ColumnNode, table: TableNode?): ReferenceNode {
        return ReferenceNode{
            table: table,
            column: column,
            is_select_all: false,
        };
    }

    static fn createSelectAll(table: TableNode?): ReferenceNode {
        return ReferenceNode{
            table: table,
            column: null,
            is_select_all: true,
        };
    }

    static fn parse(ref_str: string): ReferenceNode {
        const s = trim(ref_str);
        if (strEq(s, "*")) {
            return ReferenceNode.createSelectAll(null);
        }
        if (first_dot := findByte(s, '.', 0)) {
            if (second_dot := findByte(s, '.', first_dot + 1)) {
                const schema_part = trim(s[0..first_dot]);
                const table_part = trim(s[first_dot + 1 .. second_dot]);
                const col_part = trim(s[second_dot + 1 .. s.len]);
                const tbl = TableNode.createWithSchema(schema_part, table_part);
                if (strEq(col_part, "*")) {
                    return ReferenceNode.createSelectAll(tbl);
                }
                return ReferenceNode.create(ColumnNode.create(col_part), tbl);
            }
            const table_part = trim(s[0..first_dot]);
            const col_part = trim(s[first_dot + 1 .. s.len]);
            const tbl = TableNode.create(table_part);
            if (strEq(col_part, "*")) {
                return ReferenceNode.createSelectAll(tbl);
            }
            return ReferenceNode.create(ColumnNode.create(col_part), tbl);
        }
        return ReferenceNode.create(ColumnNode.create(s), null);
    }

    fn kind(): OperationNodeKind {
        return .ReferenceNode;
    }

    fn clone(allocator: std.mem.Allocator): ReferenceNode! {
        return ReferenceNode{
            table: if (t := _.table) try t.clone(allocator) else null,
            column: if (c := _.column) try c.clone(allocator) else null,
            is_select_all: _.is_select_all,
        };
    }
}

pub struct ValueNode {
    value: SqlValue,
    immediate: bool = false,

    static fn create(value: SqlValue): ValueNode {
        return ValueNode{ value: value, immediate: false };
    }

    static fn createImmediate(value: SqlValue): ValueNode {
        return ValueNode{ value: value, immediate: true };
    }

    fn kind(): OperationNodeKind {
        return .ValueNode;
    }

    fn clone(allocator: std.mem.Allocator): ValueNode! {
        return ValueNode{
            value: try _.value.clone(allocator),
            immediate: _.immediate,
        };
    }
}

pub struct PrimitiveValueListNode {
    values: []const SqlValue = [],

    static fn create(values: []const SqlValue): PrimitiveValueListNode {
        return PrimitiveValueListNode{ values: values };
    }

    fn kind(): OperationNodeKind {
        return .PrimitiveValueListNode;
    }

    fn clone(allocator: std.mem.Allocator): PrimitiveValueListNode! {
        let out = try unsafe { allocator.alloc(SqlValue, _.values.len) };
        let i: usize = 0;
        while (i < _.values.len) : (i += 1) {
            out[i] = try _.values[i].clone(allocator);
        }
        return PrimitiveValueListNode{ values: out };
    }
}

pub enum OperatorKind {
    // Comparison operators
    Eq,
    NotEq,
    BangEq,
    Lt,
    Lte,
    Gt,
    Gte,
    In,
    NotIn,
    Is,
    IsNot,
    IsDistinctFrom,
    IsNotDistinctFrom,
    Like,
    NotLike,
    ILike,
    NotILike,
    Match,
    Glob,
    Regexp,
    SimilarTo,
    // Arithmetic operators
    Plus,
    Minus,
    Mul,
    Div,
    Mod,
    Exp,
    Concat,
    // Bitwise operators
    BitAnd,
    BitOr,
    BitXor,
    ShiftLeft,
    ShiftRight,
    // JSON & Postgres operators
    JsonArrow,
    JsonArrowText,
    JsonHashArrow,
    JsonHashArrowText,
    JsonContains,
    JsonContainedBy,
    JsonHasKey,
    JsonHasAnyKey,
    JsonHasAllKeys,
    ArrayOverlap,
    // Unary operators
    Not,
    Exists,
    NotExists,
    Negate,
    BitNot,
    // Custom raw operator
    Custom,
}

pub struct OperatorNode {
    operator: string,
    op_kind: OperatorKind = .Custom,

    static fn create(op: string): OperatorNode {
        return OperatorNode{
            operator: op,
            op_kind: classifyOperator(op),
        };
    }

    fn kind(): OperationNodeKind {
        return .OperatorNode;
    }

    fn clone(allocator: std.mem.Allocator): OperatorNode! {
        return OperatorNode{
            operator: try unsafe { allocator.dupe(u8, _.operator) },
            op_kind: _.op_kind,
        };
    }
}

pub fn classifyOperator(op: string): OperatorKind {
    const s = trim(op);
    if (strEq(s, "=")) return .Eq;
    if (strEq(s, "!=")) return .BangEq;
    if (strEq(s, "<>")) return .NotEq;
    if (strEq(s, "<")) return .Lt;
    if (strEq(s, "<=")) return .Lte;
    if (strEq(s, ">")) return .Gt;
    if (strEq(s, ">=")) return .Gte;
    if (eqIgnoreCase(s, "in")) return .In;
    if (eqIgnoreCase(s, "not in")) return .NotIn;
    if (eqIgnoreCase(s, "is")) return .Is;
    if (eqIgnoreCase(s, "is not")) return .IsNot;
    if (eqIgnoreCase(s, "is distinct from")) return .IsDistinctFrom;
    if (eqIgnoreCase(s, "is not distinct from")) return .IsNotDistinctFrom;
    if (eqIgnoreCase(s, "like")) return .Like;
    if (eqIgnoreCase(s, "not like")) return .NotLike;
    if (eqIgnoreCase(s, "ilike")) return .ILike;
    if (eqIgnoreCase(s, "not ilike")) return .NotILike;
    if (eqIgnoreCase(s, "match")) return .Match;
    if (eqIgnoreCase(s, "glob")) return .Glob;
    if (eqIgnoreCase(s, "regexp")) return .Regexp;
    if (eqIgnoreCase(s, "similar to")) return .SimilarTo;
    if (strEq(s, "+")) return .Plus;
    if (strEq(s, "-")) return .Minus;
    if (strEq(s, "*")) return .Mul;
    if (strEq(s, "/")) return .Div;
    if (strEq(s, "%")) return .Mod;
    if (strEq(s, "^")) return .Exp;
    if (strEq(s, "||")) return .Concat;
    if (strEq(s, "&")) return .BitAnd;
    if (strEq(s, "|")) return .BitOr;
    if (strEq(s, "#")) return .BitXor;
    if (strEq(s, "<<")) return .ShiftLeft;
    if (strEq(s, ">>")) return .ShiftRight;
    if (strEq(s, "->")) return .JsonArrow;
    if (strEq(s, "->>")) return .JsonArrowText;
    if (strEq(s, "#>")) return .JsonHashArrow;
    if (strEq(s, "#>>")) return .JsonHashArrowText;
    if (strEq(s, "@>")) return .JsonContains;
    if (strEq(s, "<@")) return .JsonContainedBy;
    if (strEq(s, "?")) return .JsonHasKey;
    if (strEq(s, "?|")) return .JsonHasAnyKey;
    if (strEq(s, "?&")) return .JsonHasAllKeys;
    if (strEq(s, "&&")) return .ArrayOverlap;
    if (eqIgnoreCase(s, "not")) return .Not;
    if (eqIgnoreCase(s, "exists")) return .Exists;
    if (eqIgnoreCase(s, "not exists")) return .NotExists;
    if (strEq(s, "~")) return .BitNot;
    return .Custom;
}

pub fn isComparisonOperator(op: string): bool {
    const k = classifyOperator(op);
    switch (k) {
        .Eq, .NotEq, .BangEq, .Lt, .Lte, .Gt, .Gte, .In, .NotIn,
        .Is, .IsNot, .IsDistinctFrom, .IsNotDistinctFrom,
        .Like, .NotLike, .ILike, .NotILike, .Match, .Glob, .Regexp, .SimilarTo,
        .JsonContains, .JsonContainedBy, .JsonHasKey, .JsonHasAnyKey, .JsonHasAllKeys, .ArrayOverlap => return true,
        else => return false,
    }
}

pub fn isArithmeticOperator(op: string): bool {
    const k = classifyOperator(op);
    switch (k) {
        .Plus, .Minus, .Mul, .Div, .Mod, .Exp, .Concat, .BitAnd, .BitOr, .BitXor, .ShiftLeft, .ShiftRight => return true,
        else => return false,
    }
}

// ============================================================================
// Recursive CoreNode — Self-Contained Expression & Clause Tree Node
// ============================================================================

pub type CoreNodePtr = *CoreNode;

pub struct RawNode {
    sql_fragments: []const string = [],
    parameters: []const CoreNodePtr = [],

    static fn createWithSql(sql_text: string): RawNode {
        // Note: callers wanting slice storage should allocate via createWithSqlAlloc
        * = sql_text;
        return RawNode{};
    }

    static fn createWithSqlAlloc(allocator: std.mem.Allocator, sql_text: string): RawNode! {
        let frags = try unsafe { allocator.alloc(string, 1) };
        frags[0] = try unsafe { allocator.dupe(u8, sql_text) };
        return RawNode{
            sql_fragments: frags,
            parameters: [],
        };
    }

    static fn create(sql_fragments: []const string, parameters: []const CoreNodePtr): RawNode {
        return RawNode{
            sql_fragments: sql_fragments,
            parameters: parameters,
        };
    }

    fn kind(): OperationNodeKind {
        return .RawNode;
    }
}

pub struct AliasNode {
    node: CoreNodePtr,
    alias: CoreNodePtr,

    static fn create(node: CoreNodePtr, alias: CoreNodePtr): AliasNode {
        return AliasNode{ node: node, alias: alias };
    }

    fn kind(): OperationNodeKind {
        return .AliasNode;
    }
}

pub struct SelectionNode {
    selection: CoreNodePtr,

    static fn create(selection: CoreNodePtr): SelectionNode {
        return SelectionNode{ selection: selection };
    }

    fn kind(): OperationNodeKind {
        return .SelectionNode;
    }
}

pub struct ValueListNode {
    values: []const CoreNodePtr = [],

    static fn create(values: []const CoreNodePtr): ValueListNode {
        return ValueListNode{ values: values };
    }

    fn kind(): OperationNodeKind {
        return .ValueListNode;
    }
}

pub struct UnaryOperationNode {
    operator: CoreNodePtr,
    operand: CoreNodePtr,

    static fn create(operator: CoreNodePtr, operand: CoreNodePtr): UnaryOperationNode {
        return UnaryOperationNode{ operator: operator, operand: operand };
    }

    fn kind(): OperationNodeKind {
        return .UnaryOperationNode;
    }
}

pub struct BinaryOperationNode {
    left_operand: CoreNodePtr,
    operator: CoreNodePtr,
    right_operand: CoreNodePtr,

    static fn create(left: CoreNodePtr, operator: CoreNodePtr, right: CoreNodePtr): BinaryOperationNode {
        return BinaryOperationNode{
            left_operand: left,
            operator: operator,
            right_operand: right,
        };
    }

    fn kind(): OperationNodeKind {
        return .BinaryOperationNode;
    }
}

pub struct ParensNode {
    node: CoreNodePtr,

    static fn create(node: CoreNodePtr): ParensNode {
        return ParensNode{ node: node };
    }

    fn kind(): OperationNodeKind {
        return .ParensNode;
    }
}

pub struct AndNode {
    left: CoreNodePtr,
    right: CoreNodePtr,

    static fn create(left: CoreNodePtr, right: CoreNodePtr): AndNode {
        return AndNode{ left: left, right: right };
    }

    fn kind(): OperationNodeKind {
        return .AndNode;
    }
}

pub struct OrNode {
    left: CoreNodePtr,
    right: CoreNodePtr,

    static fn create(left: CoreNodePtr, right: CoreNodePtr): OrNode {
        return OrNode{ left: left, right: right };
    }

    fn kind(): OperationNodeKind {
        return .OrNode;
    }
}

pub struct WhereNode {
    where: CoreNodePtr,

    static fn create(filter: CoreNodePtr): WhereNode {
        return WhereNode{ where: filter };
    }

    fn kind(): OperationNodeKind {
        return .WhereNode;
    }
}

pub struct HavingNode {
    having: CoreNodePtr,

    static fn create(filter: CoreNodePtr): HavingNode {
        return HavingNode{ having: filter };
    }

    fn kind(): OperationNodeKind {
        return .HavingNode;
    }
}

pub struct FromNode {
    froms: []const CoreNodePtr = [],

    static fn create(froms: []const CoreNodePtr): FromNode {
        return FromNode{ froms: froms };
    }

    fn kind(): OperationNodeKind {
        return .FromNode;
    }
}

pub enum JoinType {
    InnerJoin,
    LeftJoin,
    RightJoin,
    FullJoin,
    CrossJoin,
    LateralInnerJoin,
    LateralLeftJoin,
    LateralCrossJoin,
    Using,
}

pub fn joinTypeSql(jt: JoinType): string {
    switch (jt) {
        .InnerJoin => return "inner join",
        .LeftJoin => return "left join",
        .RightJoin => return "right join",
        .FullJoin => return "full join",
        .CrossJoin => return "cross join",
        .LateralInnerJoin => return "inner join lateral",
        .LateralLeftJoin => return "left join lateral",
        .LateralCrossJoin => return "cross join lateral",
        .Using => return "using",
    }
}

pub struct OnNode {
    on: CoreNodePtr,

    static fn create(on_expr: CoreNodePtr): OnNode {
        return OnNode{ on: on_expr };
    }

    fn kind(): OperationNodeKind {
        return .OnNode;
    }
}

pub struct JoinNode {
    join_type: JoinType = .InnerJoin,
    table: CoreNodePtr,
    on: OnNode? = null,

    static fn create(join_type: JoinType, table: CoreNodePtr): JoinNode {
        return JoinNode{
            join_type: join_type,
            table: table,
            on: null,
        };
    }

    static fn createWithOn(join_type: JoinType, table: CoreNodePtr, on_expr: CoreNodePtr): JoinNode {
        return JoinNode{
            join_type: join_type,
            table: table,
            on: OnNode.create(on_expr),
        };
    }

    fn kind(): OperationNodeKind {
        return .JoinNode;
    }
}

pub enum OrderByDirection {
    Asc,
    Desc,
}

pub enum OrderByNulls {
    Default,
    First,
    Last,
}

pub struct OrderByItemNode {
    expr: CoreNodePtr,
    direction: OrderByDirection? = null,
    nulls: OrderByNulls = .Default,
    collation: IdentifierNode? = null,

    static fn create(expr: CoreNodePtr, direction: OrderByDirection?): OrderByItemNode {
        return OrderByItemNode{
            expr: expr,
            direction: direction,
            nulls: .Default,
            collation: null,
        };
    }

    fn kind(): OperationNodeKind {
        return .OrderByItemNode;
    }
}

pub struct OrderByNode {
    items: []const OrderByItemNode = [],

    static fn create(items: []const OrderByItemNode): OrderByNode {
        return OrderByNode{ items: items };
    }

    fn kind(): OperationNodeKind {
        return .OrderByNode;
    }
}

pub struct GroupByItemNode {
    group_by_expr: CoreNodePtr,

    static fn create(expr: CoreNodePtr): GroupByItemNode {
        return GroupByItemNode{ group_by_expr: expr };
    }

    fn kind(): OperationNodeKind {
        return .GroupByItemNode;
    }
}

pub struct GroupByNode {
    items: []const GroupByItemNode = [],

    static fn create(items: []const GroupByItemNode): GroupByNode {
        return GroupByNode{ items: items };
    }

    fn kind(): OperationNodeKind {
        return .GroupByNode;
    }
}

pub struct LimitNode {
    limit: CoreNodePtr,

    static fn create(limit: CoreNodePtr): LimitNode {
        return LimitNode{ limit: limit };
    }

    fn kind(): OperationNodeKind {
        return .LimitNode;
    }
}

pub struct OffsetNode {
    offset: CoreNodePtr,

    static fn create(offset: CoreNodePtr): OffsetNode {
        return OffsetNode{ offset: offset };
    }

    fn kind(): OperationNodeKind {
        return .OffsetNode;
    }
}

pub enum FetchModifier {
    Only,
    WithTies,
}

pub struct FetchNode {
    row_count: CoreNodePtr,
    modifier: FetchModifier = .Only,

    static fn create(row_count: CoreNodePtr, modifier: FetchModifier): FetchNode {
        return FetchNode{
            row_count: row_count,
            modifier: modifier,
        };
    }

    fn kind(): OperationNodeKind {
        return .FetchNode;
    }
}

pub struct TopNode {
    expression: i64 = 0,
    percent: bool = false,
    with_ties: bool = false,

    static fn create(expression: i64): TopNode {
        return TopNode{ expression: expression };
    }

    static fn createWithModifiers(expression: i64, percent: bool, with_ties: bool): TopNode {
        return TopNode{
            expression: expression,
            percent: percent,
            with_ties: with_ties,
        };
    }

    fn kind(): OperationNodeKind {
        return .TopNode;
    }
}

pub struct DistinctOnNode {
    selections: []const CoreNodePtr = [],

    static fn create(selections: []const CoreNodePtr): DistinctOnNode {
        return DistinctOnNode{ selections: selections };
    }

    fn kind(): OperationNodeKind {
        return .DistinctOnNode;
    }
}

pub struct ReturningNode {
    selections: []const SelectionNode = [],

    static fn create(selections: []const SelectionNode): ReturningNode {
        return ReturningNode{ selections: selections };
    }

    fn kind(): OperationNodeKind {
        return .ReturningNode;
    }
}

pub struct OutputNode {
    selections: []const SelectionNode = [],

    static fn create(selections: []const SelectionNode): OutputNode {
        return OutputNode{ selections: selections };
    }

    fn kind(): OperationNodeKind {
        return .OutputNode;
    }
}

pub enum SelectModifierKind {
    ForUpdate,
    ForShare,
    ForKeyShare,
    ForNoKeyUpdate,
    SkipLocked,
    NoWait,
    Distinct,
    Raw,
}

pub struct SelectModifierNode {
    modifier: SelectModifierKind = .ForUpdate,
    of_tables: []const CoreNodePtr = [],
    raw_modifier: RawNode? = null,

    static fn create(modifier: SelectModifierKind): SelectModifierNode {
        return SelectModifierNode{ modifier: modifier };
    }

    static fn createWithOf(modifier: SelectModifierKind, of_tables: []const CoreNodePtr): SelectModifierNode {
        return SelectModifierNode{
            modifier: modifier,
            of_tables: of_tables,
        };
    }

    static fn createRaw(raw: RawNode): SelectModifierNode {
        return SelectModifierNode{
            modifier: .Raw,
            raw_modifier: raw,
        };
    }

    fn kind(): OperationNodeKind {
        return .SelectModifierNode;
    }
}

pub struct SubqueryNode {
    sql_text: string = "",
    parameters: []const SqlValue = [],
    parenthesized: bool = true,

    static fn create(sql_text: string, parameters: []const SqlValue): SubqueryNode {
        return SubqueryNode{
            sql_text: sql_text,
            parameters: parameters,
            parenthesized: true,
        };
    }

    fn kind(): OperationNodeKind {
        return .SubqueryNode;
    }
}

// ============================================================================
// CoreNode — Tagged Container for All Core Expression/Clause Nodes
// ============================================================================

pub struct CoreNode {
    kind: OperationNodeKind = .IdentifierNode,
    identifier: IdentifierNode = IdentifierNode.create(""),
    schemable_identifier: SchemableIdentifierNode = SchemableIdentifierNode.create(""),
    table: TableNode = TableNode.create(""),
    column: ColumnNode = ColumnNode.create(""),
    reference: ReferenceNode = ReferenceNode.createSelectAll(null),
    alias_node: AliasNode? = null,
    selection: SelectionNode? = null,
    select_all: SelectAllNode = SelectAllNode.create(),
    value_node: ValueNode = ValueNode.create(SqlValue.nil()),
    value_list: ValueListNode = ValueListNode.create([]),
    primitive_value_list: PrimitiveValueListNode = PrimitiveValueListNode.create([]),
    raw_node: RawNode = RawNode{},
    operator_node: OperatorNode = OperatorNode.create("="),
    unary_op: UnaryOperationNode? = null,
    binary_op: BinaryOperationNode? = null,
    parens: ParensNode? = null,
    and_node: AndNode? = null,
    or_node: OrNode? = null,
    where_node: WhereNode? = null,
    having_node: HavingNode? = null,
    from_node: FromNode = FromNode.create([]),
    join_node: JoinNode? = null,
    on_node: OnNode? = null,
    order_by: OrderByNode = OrderByNode.create([]),
    order_by_item: OrderByItemNode? = null,
    group_by: GroupByNode = GroupByNode.create([]),
    group_by_item: GroupByItemNode? = null,
    limit_node: LimitNode? = null,
    offset_node: OffsetNode? = null,
    fetch_node: FetchNode? = null,
    top_node: TopNode = TopNode.create(0),
    distinct_on: DistinctOnNode = DistinctOnNode.create([]),
    returning_node: ReturningNode = ReturningNode.create([]),
    output_node: OutputNode = OutputNode.create([]),
    select_modifier: SelectModifierNode = SelectModifierNode.create(.ForUpdate),
    subquery: SubqueryNode = SubqueryNode.create("", []),

    static fn allocIdentifier(allocator: std.mem.Allocator, name: string): CoreNodePtr! {
        let p = try unsafe { allocator.create(CoreNode) };
        p.* = CoreNode{
            kind: .IdentifierNode,
            identifier: IdentifierNode.create(try unsafe { allocator.dupe(u8, name) }),
        };
        return p;
    }

    static fn allocSchemableIdentifier(allocator: std.mem.Allocator, node: SchemableIdentifierNode): CoreNodePtr! {
        let p = try unsafe { allocator.create(CoreNode) };
        p.* = CoreNode{
            kind: .SchemableIdentifierNode,
            schemable_identifier: try node.clone(allocator),
        };
        return p;
    }

    static fn allocTable(allocator: std.mem.Allocator, table: TableNode): CoreNodePtr! {
        let p = try unsafe { allocator.create(CoreNode) };
        p.* = CoreNode{
            kind: .TableNode,
            table: try table.clone(allocator),
        };
        return p;
    }

    static fn allocColumn(allocator: std.mem.Allocator, col: ColumnNode): CoreNodePtr! {
        let p = try unsafe { allocator.create(CoreNode) };
        p.* = CoreNode{
            kind: .ColumnNode,
            column: try col.clone(allocator),
        };
        return p;
    }

    static fn allocReference(allocator: std.mem.Allocator, ref_node: ReferenceNode): CoreNodePtr! {
        let p = try unsafe { allocator.create(CoreNode) };
        p.* = CoreNode{
            kind: .ReferenceNode,
            reference: try ref_node.clone(allocator),
        };
        return p;
    }

    static fn allocReferenceStr(allocator: std.mem.Allocator, ref_str: string): CoreNodePtr! {
        return try CoreNode.allocReference(allocator, ReferenceNode.parse(ref_str));
    }

    static fn allocAlias(allocator: std.mem.Allocator, node: CoreNodePtr, alias_name: string): CoreNodePtr! {
        const alias_id = try CoreNode.allocIdentifier(allocator, alias_name);
        let p = try unsafe { allocator.create(CoreNode) };
        p.* = CoreNode{
            kind: .AliasNode,
            alias_node: AliasNode.create(node, alias_id),
        };
        return p;
    }

    static fn allocAliasNode(allocator: std.mem.Allocator, node: CoreNodePtr, alias_ptr: CoreNodePtr): CoreNodePtr! {
        let p = try unsafe { allocator.create(CoreNode) };
        p.* = CoreNode{
            kind: .AliasNode,
            alias_node: AliasNode.create(node, alias_ptr),
        };
        return p;
    }

    static fn allocSelection(allocator: std.mem.Allocator, expr: CoreNodePtr): CoreNodePtr! {
        let p = try unsafe { allocator.create(CoreNode) };
        p.* = CoreNode{
            kind: .SelectionNode,
            selection: SelectionNode.create(expr),
        };
        return p;
    }

    static fn allocSelectAll(allocator: std.mem.Allocator): CoreNodePtr! {
        let p = try unsafe { allocator.create(CoreNode) };
        p.* = CoreNode{
            kind: .SelectAllNode,
            select_all: SelectAllNode.create(),
        };
        return p;
    }

    static fn allocValue(allocator: std.mem.Allocator, val: SqlValue): CoreNodePtr! {
        let p = try unsafe { allocator.create(CoreNode) };
        p.* = CoreNode{
            kind: .ValueNode,
            value_node: ValueNode.create(try val.clone(allocator)),
        };
        return p;
    }

    static fn allocImmediateValue(allocator: std.mem.Allocator, val: SqlValue): CoreNodePtr! {
        let p = try unsafe { allocator.create(CoreNode) };
        p.* = CoreNode{
            kind: .ValueNode,
            value_node: ValueNode.createImmediate(try val.clone(allocator)),
        };
        return p;
    }

    static fn allocValueList(allocator: std.mem.Allocator, values: []const CoreNodePtr): CoreNodePtr! {
        let copied = try unsafe { allocator.dupe(CoreNodePtr, values) };
        let p = try unsafe { allocator.create(CoreNode) };
        p.* = CoreNode{
            kind: .ValueListNode,
            value_list: ValueListNode.create(copied),
        };
        return p;
    }

    static fn allocPrimitiveValueList(allocator: std.mem.Allocator, values: []const SqlValue): CoreNodePtr! {
        let p = try unsafe { allocator.create(CoreNode) };
        let list_node = PrimitiveValueListNode.create(values);
        p.* = CoreNode{
            kind: .PrimitiveValueListNode,
            primitive_value_list: try list_node.clone(allocator),
        };
        return p;
    }

    static fn allocRawSql(allocator: std.mem.Allocator, sql_text: string): CoreNodePtr! {
        let p = try unsafe { allocator.create(CoreNode) };
        p.* = CoreNode{
            kind: .RawNode,
            raw_node: try RawNode.createWithSqlAlloc(allocator, sql_text),
        };
        return p;
    }

    static fn allocRaw(allocator: std.mem.Allocator, fragments: []const string, params: []const CoreNodePtr): CoreNodePtr! {
        let fcopy = try unsafe { allocator.alloc(string, fragments.len) };
        let i: usize = 0;
        while (i < fragments.len) : (i += 1) {
            fcopy[i] = try unsafe { allocator.dupe(u8, fragments[i]) };
        }
        let pcopy = try unsafe { allocator.dupe(CoreNodePtr, params) };
        let p = try unsafe { allocator.create(CoreNode) };
        p.* = CoreNode{
            kind: .RawNode,
            raw_node: RawNode.create(fcopy, pcopy),
        };
        return p;
    }

    static fn allocOperator(allocator: std.mem.Allocator, op: string): CoreNodePtr! {
        let p = try unsafe { allocator.create(CoreNode) };
        p.* = CoreNode{
            kind: .OperatorNode,
            operator_node: OperatorNode.create(try unsafe { allocator.dupe(u8, op) }),
        };
        return p;
    }

    static fn allocUnaryOp(allocator: std.mem.Allocator, op: string, operand: CoreNodePtr): CoreNodePtr! {
        const op_node = try CoreNode.allocOperator(allocator, op);
        let p = try unsafe { allocator.create(CoreNode) };
        p.* = CoreNode{
            kind: .UnaryOperationNode,
            unary_op: UnaryOperationNode.create(op_node, operand),
        };
        return p;
    }

    static fn allocBinaryOp(allocator: std.mem.Allocator, left: CoreNodePtr, op: string, right: CoreNodePtr): CoreNodePtr! {
        const op_node = try CoreNode.allocOperator(allocator, op);
        let p = try unsafe { allocator.create(CoreNode) };
        p.* = CoreNode{
            kind: .BinaryOperationNode,
            binary_op: BinaryOperationNode.create(left, op_node, right),
        };
        return p;
    }

    static fn allocBinaryOpNode(allocator: std.mem.Allocator, left: CoreNodePtr, op_node: CoreNodePtr, right: CoreNodePtr): CoreNodePtr! {
        let p = try unsafe { allocator.create(CoreNode) };
        p.* = CoreNode{
            kind: .BinaryOperationNode,
            binary_op: BinaryOperationNode.create(left, op_node, right),
        };
        return p;
    }

    static fn allocParens(allocator: std.mem.Allocator, inner: CoreNodePtr): CoreNodePtr! {
        let p = try unsafe { allocator.create(CoreNode) };
        p.* = CoreNode{
            kind: .ParensNode,
            parens: ParensNode.create(inner),
        };
        return p;
    }

    static fn allocAnd(allocator: std.mem.Allocator, left: CoreNodePtr, right: CoreNodePtr): CoreNodePtr! {
        let p = try unsafe { allocator.create(CoreNode) };
        p.* = CoreNode{
            kind: .AndNode,
            and_node: AndNode.create(left, right),
        };
        return p;
    }

    static fn allocOr(allocator: std.mem.Allocator, left: CoreNodePtr, right: CoreNodePtr): CoreNodePtr! {
        let p = try unsafe { allocator.create(CoreNode) };
        p.* = CoreNode{
            kind: .OrNode,
            or_node: OrNode.create(left, right),
        };
        return p;
    }

    static fn allocWhere(allocator: std.mem.Allocator, filter: CoreNodePtr): CoreNodePtr! {
        let p = try unsafe { allocator.create(CoreNode) };
        p.* = CoreNode{
            kind: .WhereNode,
            where_node: WhereNode.create(filter),
        };
        return p;
    }

    static fn allocHaving(allocator: std.mem.Allocator, filter: CoreNodePtr): CoreNodePtr! {
        let p = try unsafe { allocator.create(CoreNode) };
        p.* = CoreNode{
            kind: .HavingNode,
            having_node: HavingNode.create(filter),
        };
        return p;
    }

    static fn allocSubquery(allocator: std.mem.Allocator, sql_text: string, params: []const SqlValue): CoreNodePtr! {
        let pcopy = try unsafe { allocator.alloc(SqlValue, params.len) };
        let i: usize = 0;
        while (i < params.len) : (i += 1) {
            pcopy[i] = try params[i].clone(allocator);
        }
        let p = try unsafe { allocator.create(CoreNode) };
        p.* = CoreNode{
            kind: .SubqueryNode,
            subquery: SubqueryNode.create(try unsafe { allocator.dupe(u8, sql_text) }, pcopy),
        };
        return p;
    }

    fn clone(allocator: std.mem.Allocator): CoreNodePtr! {
        let p = try unsafe { allocator.create(CoreNode) };
        p.* = CoreNode{ kind: _.kind };
        switch (_.kind) {
            .IdentifierNode => {
                p.identifier = try _.identifier.clone(allocator);
            },
            .SchemableIdentifierNode => {
                p.schemable_identifier = try _.schemable_identifier.clone(allocator);
            },
            .TableNode => {
                p.table = try _.table.clone(allocator);
            },
            .ColumnNode => {
                p.column = try _.column.clone(allocator);
            },
            .ReferenceNode => {
                p.reference = try _.reference.clone(allocator);
            },
            .AliasNode => {
                if (a := _.alias_node) {
                    p.alias_node = AliasNode.create(
                        try a.node.clone(allocator),
                        try a.alias.clone(allocator),
                    );
                }
            },
            .SelectionNode => {
                if (s := _.selection) {
                    p.selection = SelectionNode.create(try s.selection.clone(allocator));
                }
            },
            .SelectAllNode => {
                p.select_all = SelectAllNode.create();
            },
            .ValueNode => {
                p.value_node = try _.value_node.clone(allocator);
            },
            .ValueListNode => {
                let vals = try unsafe { allocator.alloc(CoreNodePtr, _.value_list.values.len) };
                let i: usize = 0;
                while (i < _.value_list.values.len) : (i += 1) {
                    vals[i] = try _.value_list.values[i].clone(allocator);
                }
                p.value_list = ValueListNode.create(vals);
            },
            .PrimitiveValueListNode => {
                p.primitive_value_list = try _.primitive_value_list.clone(allocator);
            },
            .RawNode => {
                let frags = try unsafe { allocator.alloc(string, _.raw_node.sql_fragments.len) };
                let i: usize = 0;
                while (i < _.raw_node.sql_fragments.len) : (i += 1) {
                    frags[i] = try unsafe { allocator.dupe(u8, _.raw_node.sql_fragments[i]) };
                }
                let params = try unsafe { allocator.alloc(CoreNodePtr, _.raw_node.parameters.len) };
                let j: usize = 0;
                while (j < _.raw_node.parameters.len) : (j += 1) {
                    params[j] = try _.raw_node.parameters[j].clone(allocator);
                }
                p.raw_node = RawNode.create(frags, params);
            },
            .OperatorNode => {
                p.operator_node = try _.operator_node.clone(allocator);
            },
            .UnaryOperationNode => {
                if (u := _.unary_op) {
                    p.unary_op = UnaryOperationNode.create(
                        try u.operator.clone(allocator),
                        try u.operand.clone(allocator),
                    );
                }
            },
            .BinaryOperationNode => {
                if (b := _.binary_op) {
                    p.binary_op = BinaryOperationNode.create(
                        try b.left_operand.clone(allocator),
                        try b.operator.clone(allocator),
                        try b.right_operand.clone(allocator),
                    );
                }
            },
            .ParensNode => {
                if (pn := _.parens) {
                    p.parens = ParensNode.create(try pn.node.clone(allocator));
                }
            },
            .AndNode => {
                if (an := _.and_node) {
                    p.and_node = AndNode.create(
                        try an.left.clone(allocator),
                        try an.right.clone(allocator),
                    );
                }
            },
            .OrNode => {
                if (on := _.or_node) {
                    p.or_node = OrNode.create(
                        try on.left.clone(allocator),
                        try on.right.clone(allocator),
                    );
                }
            },
            .WhereNode => {
                if (wn := _.where_node) {
                    p.where_node = WhereNode.create(try wn.where.clone(allocator));
                }
            },
            .HavingNode => {
                if (hn := _.having_node) {
                    p.having_node = HavingNode.create(try hn.having.clone(allocator));
                }
            },
            .SubqueryNode => {
                let params = try unsafe { allocator.alloc(SqlValue, _.subquery.parameters.len) };
                let i: usize = 0;
                while (i < _.subquery.parameters.len) : (i += 1) {
                    params[i] = try _.subquery.parameters[i].clone(allocator);
                }
                p.subquery = SubqueryNode{
                    sql_text: try unsafe { allocator.dupe(u8, _.subquery.sql_text) },
                    parameters: params,
                    parenthesized: _.subquery.parenthesized,
                };
            },
            else => {
                p.* = _;
            },
        }
        return p;
    }
}

// ============================================================================
// Core AST Parsing Helpers (Kysely Table/Column/Alias String Parsers)
// ============================================================================

/// Splits `"expr as alias"` (case-insensitive ` as `) into `[base, alias]`.
pub struct AliasedString {
    base: string,
    alias: string? = null,
}

pub fn splitAliasString(raw: string): AliasedString {
    const s = trim(raw);
    if (s.len < 5) return AliasedString{ base: s, alias: null };
    let i: usize = 0;
    while (i + 4 <= s.len) : (i += 1) {
        if (s[i] == ' ' && (s[i + 1] == 'a' || s[i + 1] == 'A') && (s[i + 2] == 's' || s[i + 2] == 'S') && s[i + 3] == ' ') {
            const left = trim(s[0..i]);
            const right = trim(s[i + 4 .. s.len]);
            if (left.len > 0 && right.len > 0) {
                return AliasedString{ base: left, alias: right };
            }
        }
    }
    return AliasedString{ base: s, alias: null };
}

/// Parses a table expression string such as `"person"`, `"public.person"`, or `"person as p"`.
pub fn parseTableExpression(allocator: std.mem.Allocator, expr: string): CoreNodePtr! {
    const split = splitAliasString(expr);
    const tbl_node = try CoreNode.allocTable(allocator, TableNode.create(split.base));
    if (al := split.alias) {
        return try CoreNode.allocAlias(allocator, tbl_node, al);
    }
    return tbl_node;
}

/// Parses a selection expression string such as `"id"`, `"person.name as person_name"`, or `"person.*"`.
pub fn parseSelectExpression(allocator: std.mem.Allocator, expr: string): SelectionNode! {
    const split = splitAliasString(expr);
    if (strEq(split.base, "*")) {
        return SelectionNode.create(try CoreNode.allocSelectAll(allocator));
    }
    const ref_node = try CoreNode.allocReferenceStr(allocator, split.base);
    if (al := split.alias) {
        return SelectionNode.create(try CoreNode.allocAlias(allocator, ref_node, al));
    }
    return SelectionNode.create(ref_node);
}

/// Parses a column reference string such as `"id"`, `"p.id"`, or `"public.person.id"`.
pub fn parseReferenceExpression(allocator: std.mem.Allocator, expr: string): CoreNodePtr! {
    return try CoreNode.allocReferenceStr(allocator, expr);
}

/// Combines an optional existing filter with a new filter using `AND`.
pub fn combineWithAnd(allocator: std.mem.Allocator, existing: CoreNodePtr?, next: CoreNodePtr): CoreNodePtr! {
    if (prev := existing) {
        return try CoreNode.allocAnd(allocator, prev, next);
    }
    return next;
}

/// Combines an optional existing filter with a new filter using `OR`.
pub fn combineWithOr(allocator: std.mem.Allocator, existing: CoreNodePtr?, next: CoreNodePtr): CoreNodePtr! {
    if (prev := existing) {
        return try CoreNode.allocOr(allocator, prev, next);
    }
    return next;
}

/// Deep-clones a slice of `CoreNodePtr`.
pub fn cloneCoreNodeSlice(allocator: std.mem.Allocator, nodes: []const CoreNodePtr): ([]const CoreNodePtr)! {
    let out = try unsafe { allocator.alloc(CoreNodePtr, nodes.len) };
    let i: usize = 0;
    while (i < nodes.len) : (i += 1) {
        out[i] = try nodes[i].clone(allocator);
    }
    return out;
}

/// Deep-clones a slice of `SelectionNode`.
pub fn cloneSelectionSlice(allocator: std.mem.Allocator, sels: []const SelectionNode): ([]const SelectionNode)! {
    let out = try unsafe { allocator.alloc(SelectionNode, sels.len) };
    let i: usize = 0;
    while (i < sels.len) : (i += 1) {
        out[i] = SelectionNode.create(try sels[i].selection.clone(allocator));
    }
    return out;
}

/// Deep-clones a slice of `JoinNode`.
pub fn cloneJoinSlice(allocator: std.mem.Allocator, joins: []const JoinNode): ([]const JoinNode)! {
    let out = try unsafe { allocator.alloc(JoinNode, joins.len) };
    let i: usize = 0;
    while (i < joins.len) : (i += 1) {
        out[i] = JoinNode{
            join_type: joins[i].join_type,
            table: try joins[i].table.clone(allocator),
            on: if (on_n := joins[i].on) OnNode.create(try on_n.on.clone(allocator)) else null,
        };
    }
    return out;
}

/// Deep-clones a slice of `OrderByItemNode`.
pub fn cloneOrderByItemSlice(allocator: std.mem.Allocator, items: []const OrderByItemNode): ([]const OrderByItemNode)! {
    let out = try unsafe { allocator.alloc(OrderByItemNode, items.len) };
    let i: usize = 0;
    while (i < items.len) : (i += 1) {
        out[i] = OrderByItemNode{
            expr: try items[i].expr.clone(allocator),
            direction: items[i].direction,
            nulls: items[i].nulls,
            collation: if (c := items[i].collation) try c.clone(allocator) else null,
        };
    }
    return out;
}

/// Deep-clones a slice of `GroupByItemNode`.
pub fn cloneGroupByItemSlice(allocator: std.mem.Allocator, items: []const GroupByItemNode): ([]const GroupByItemNode)! {
    let out = try unsafe { allocator.alloc(GroupByItemNode, items.len) };
    let i: usize = 0;
    while (i < items.len) : (i += 1) {
        out[i] = GroupByItemNode.create(try items[i].group_by_expr.clone(allocator));
    }
    return out;
}

/// Appends one item to an immutable slice, returning a newly allocated slice.
pub fn appendCoreNode(allocator: std.mem.Allocator, items: []const CoreNodePtr, item: CoreNodePtr): ([]const CoreNodePtr)! {
    let out = try unsafe { allocator.alloc(CoreNodePtr, items.len + 1) };
    let i: usize = 0;
    while (i < items.len) : (i += 1) {
        out[i] = items[i];
    }
    out[items.len] = item;
    return out;
}

/// Appends one `SelectionNode` to an immutable slice.
pub fn appendSelection(allocator: std.mem.Allocator, items: []const SelectionNode, item: SelectionNode): ([]const SelectionNode)! {
    let out = try unsafe { allocator.alloc(SelectionNode, items.len + 1) };
    let i: usize = 0;
    while (i < items.len) : (i += 1) {
        out[i] = items[i];
    }
    out[items.len] = item;
    return out;
}

/// Appends one `JoinNode` to an immutable slice.
pub fn appendJoin(allocator: std.mem.Allocator, items: []const JoinNode, item: JoinNode): ([]const JoinNode)! {
    let out = try unsafe { allocator.alloc(JoinNode, items.len + 1) };
    let i: usize = 0;
    while (i < items.len) : (i += 1) {
        out[i] = items[i];
    }
    out[items.len] = item;
    return out;
}

/// Appends one `OrderByItemNode` to an immutable slice.
pub fn appendOrderByItem(allocator: std.mem.Allocator, items: []const OrderByItemNode, item: OrderByItemNode): ([]const OrderByItemNode)! {
    let out = try unsafe { allocator.alloc(OrderByItemNode, items.len + 1) };
    let i: usize = 0;
    while (i < items.len) : (i += 1) {
        out[i] = items[i];
    }
    out[items.len] = item;
    return out;
}

/// Appends one `GroupByItemNode` to an immutable slice.
pub fn appendGroupByItem(allocator: std.mem.Allocator, items: []const GroupByItemNode, item: GroupByItemNode): ([]const GroupByItemNode)! {
    let out = try unsafe { allocator.alloc(GroupByItemNode, items.len + 1) };
    let i: usize = 0;
    while (i < items.len) : (i += 1) {
        out[i] = items[i];
    }
    out[items.len] = item;
    return out;
}

/// Appends one `SelectModifierNode` to an immutable slice.
pub fn appendSelectModifier(allocator: std.mem.Allocator, items: []const SelectModifierNode, item: SelectModifierNode): ([]const SelectModifierNode)! {
    let out = try unsafe { allocator.alloc(SelectModifierNode, items.len + 1) };
    let i: usize = 0;
    while (i < items.len) : (i += 1) {
        out[i] = items[i];
    }
    out[items.len] = item;
    return out;
}

/// Checks if two `JoinNode` entries are structurally identical (used by DeduplicateJoinsPlugin).
pub fn joinNodesEqual(a: JoinNode, b: JoinNode): bool {
    if (a.join_type != b.join_type) return false;
    if (!coreNodesEqual(a.table, b.table)) return false;
    if (a_on := a.on) {
        if (b_on := b.on) {
            return coreNodesEqual(a_on.on, b_on.on);
        }
        return false;
    }
    return b.on == null;
}

/// Structural equality comparison for `CoreNodePtr`.
pub fn coreNodesEqual(a: CoreNodePtr, b: CoreNodePtr): bool {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
        .IdentifierNode => return strEq(a.identifier.name, b.identifier.name),
        .SchemableIdentifierNode => {
            if (!strEq(a.schemable_identifier.name.name, b.schemable_identifier.name.name)) return false;
            if (as_s := a.schemable_identifier.schema) {
                if (bs_s := b.schemable_identifier.schema) {
                    return strEq(as_s.name, bs_s.name);
                }
                return false;
            }
            return b.schemable_identifier.schema == null;
        },
        .TableNode => {
            if (!strEq(a.table.table.name.name, b.table.table.name.name)) return false;
            if (as_s := a.table.table.schema) {
                if (bs_s := b.table.table.schema) {
                    return strEq(as_s.name, bs_s.name);
                }
                return false;
            }
            return b.table.table.schema == null;
        },
        .ColumnNode => return strEq(a.column.column.name, b.column.column.name),
        .ReferenceNode => {
            if (a.reference.is_select_all != b.reference.is_select_all) return false;
            if (ac := a.reference.column) {
                if (bc := b.reference.column) {
                    if (!strEq(ac.column.name, bc.column.name)) return false;
                } else return false;
            } else if (b.reference.column != null) return false;
            if (at := a.reference.table) {
                if (bt := b.reference.table) {
                    if (!strEq(at.table.name.name, bt.table.name.name)) return false;
                } else return false;
            } else if (b.reference.table != null) return false;
            return true;
        },
        .AliasNode => {
            if (aa := a.alias_node) {
                if (ba := b.alias_node) {
                    return coreNodesEqual(aa.node, ba.node) && coreNodesEqual(aa.alias, ba.alias);
                }
            }
            return false;
        },
        .ValueNode => return a.value_node.immediate == b.value_node.immediate && a.value_node.value.equals(b.value_node.value),
        .OperatorNode => return strEq(a.operator_node.operator, b.operator_node.operator),
        .BinaryOperationNode => {
            if (ab := a.binary_op) {
                if (bb := b.binary_op) {
                    return coreNodesEqual(ab.left_operand, bb.left_operand) &&
                        coreNodesEqual(ab.operator, bb.operator) &&
                        coreNodesEqual(ab.right_operand, bb.right_operand);
                }
            }
            return false;
        },
        .AndNode => {
            if (aa := a.and_node) {
                if (ba := b.and_node) {
                    return coreNodesEqual(aa.left, ba.left) && coreNodesEqual(aa.right, ba.right);
                }
            }
            return false;
        },
        .OrNode => {
            if (ao := a.or_node) {
                if (bo := b.or_node) {
                    return coreNodesEqual(ao.left, bo.left) && coreNodesEqual(ao.right, bo.right);
                }
            }
            return false;
        },
        .ParensNode => {
            if (ap := a.parens) {
                if (bp := b.parens) {
                    return coreNodesEqual(ap.node, bp.node);
                }
            }
            return false;
        },
        .SubqueryNode => return strEq(a.subquery.sql_text, b.subquery.sql_text),
        else => return false,
    }
}
