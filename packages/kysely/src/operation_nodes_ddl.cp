// DDL and schema AST operation nodes for kysely.
// Covers DataTypeNode, DefaultValueNode, GeneratedNode, ReferencesNode,
// PrimaryKeyConstraintNode, UniqueConstraintNode, ForeignKeyConstraintNode,
// CheckConstraintNode, ConstraintNode, ColumnDefinitionNode, CreateTableNode,
// AlterTableNode, DropTableNode, AddColumnNode, DropColumnNode, RenameColumnNode,
// AlterColumnNode, ModifyColumnNode, AddConstraintNode, DropConstraintNode,
// AddIndexNode, DropIndexAlterNode, CreateIndexNode, DropIndexNode, CreateSchemaNode,
// DropSchemaNode, CreateViewNode, DropViewNode, RefreshMaterializedViewNode,
// CreateTypeNode, DropTypeNode, ListNode, and DdlNode.

import { strEq } from "cap:ascii";
import {
    OperationNodeKind,
    IdentifierNode,
    SchemableIdentifierNode,
    TableNode,
    ColumnNode,
    RawNode,
    WhereNode,
    CoreNode,
    CoreNodePtr,
    cloneCoreNodeSlice,
} from "./operation_nodes_core.cp";
const std = @import("std");

// ============================================================================
// Data Types & Column Modifiers
// ============================================================================

pub enum OnModifyForeignAction {
    NoAction,
    Restrict,
    Cascade,
    SetNull,
    SetDefault,
}

pub fn foreignActionSql(action: OnModifyForeignAction): string {
    switch (action) {
        .NoAction => return "no action",
        .Restrict => return "restrict",
        .Cascade => return "cascade",
        .SetNull => return "set null",
        .SetDefault => return "set default",
    }
}

pub struct DataTypeNode {
    data_type: string,
    params: ([]const string)? = null,

    static fn create(data_type: string): DataTypeNode {
        return DataTypeNode{
            data_type: data_type,
            params: null,
        };
    }

    static fn createWithParams(data_type: string, params: []const string): DataTypeNode {
        return DataTypeNode{
            data_type: data_type,
            params: params,
        };
    }

    fn kind(): OperationNodeKind {
        return .DataTypeNode;
    }

    fn clone(allocator: std.mem.Allocator): DataTypeNode! {
        let pcopy: ([]const string)? = null;
        if (ps := _.params) {
            let out = try unsafe { allocator.alloc(string, ps.len) };
            let i: usize = 0;
            while (i < ps.len) : (i += 1) {
                out[i] = try unsafe { allocator.dupe(u8, ps[i]) };
            }
            pcopy = out;
        }
        return DataTypeNode{
            data_type: try unsafe { allocator.dupe(u8, _.data_type) },
            params: pcopy,
        };
    }
}

pub struct DefaultValueNode {
    default_value: CoreNodePtr,

    static fn create(default_value: CoreNodePtr): DefaultValueNode {
        return DefaultValueNode{ default_value: default_value };
    }

    fn kind(): OperationNodeKind {
        return .DefaultValueNode;
    }

    fn clone(allocator: std.mem.Allocator): DefaultValueNode! {
        return DefaultValueNode{ default_value: try _.default_value.clone(allocator) };
    }
}

pub struct GeneratedNode {
    by_default: bool = false,
    always: bool = false,
    identity: bool = false,
    stored: bool = false,
    expression: CoreNodePtr? = null,

    static fn createAlwaysAs(expr: CoreNodePtr, stored: bool): GeneratedNode {
        return GeneratedNode{
            by_default: false,
            always: true,
            identity: false,
            stored: stored,
            expression: expr,
        };
    }

    static fn createAlwaysAsIdentity(): GeneratedNode {
        return GeneratedNode{
            by_default: false,
            always: true,
            identity: true,
            stored: false,
            expression: null,
        };
    }

    static fn createByDefaultAsIdentity(): GeneratedNode {
        return GeneratedNode{
            by_default: true,
            always: false,
            identity: true,
            stored: false,
            expression: null,
        };
    }

    fn kind(): OperationNodeKind {
        return .GeneratedNode;
    }

    fn clone(allocator: std.mem.Allocator): GeneratedNode! {
        return GeneratedNode{
            by_default: _.by_default,
            always: _.always,
            identity: _.identity,
            stored: _.stored,
            expression: if (e := _.expression) try e.clone(allocator) else null,
        };
    }
}

pub struct ReferencesNode {
    table: TableNode,
    columns: []const ColumnNode = [],
    on_delete: OnModifyForeignAction? = null,
    on_update: OnModifyForeignAction? = null,

    static fn create(table: TableNode, columns: []const ColumnNode): ReferencesNode {
        return ReferencesNode{
            table: table,
            columns: columns,
            on_delete: null,
            on_update: null,
        };
    }

    fn kind(): OperationNodeKind {
        return .ReferencesNode;
    }

    fn clone(allocator: std.mem.Allocator): ReferencesNode! {
        let cols = try unsafe { allocator.alloc(ColumnNode, _.columns.len) };
        let i: usize = 0;
        while (i < _.columns.len) : (i += 1) {
            cols[i] = try _.columns[i].clone(allocator);
        }
        return ReferencesNode{
            table: try _.table.clone(allocator),
            columns: cols,
            on_delete: _.on_delete,
            on_update: _.on_update,
        };
    }
}

// ============================================================================
// Constraints (PRIMARY KEY, UNIQUE, FOREIGN KEY, CHECK)
// ============================================================================

pub struct PrimaryKeyConstraintNode {
    columns: []const ColumnNode = [],
    name: IdentifierNode? = null,
    deferrable: bool? = null,
    initially_deferred: bool? = null,

    static fn create(columns: []const ColumnNode, name: IdentifierNode?): PrimaryKeyConstraintNode {
        return PrimaryKeyConstraintNode{
            columns: columns,
            name: name,
        };
    }

    fn kind(): OperationNodeKind {
        return .PrimaryKeyConstraintNode;
    }

    fn clone(allocator: std.mem.Allocator): PrimaryKeyConstraintNode! {
        let cols = try unsafe { allocator.alloc(ColumnNode, _.columns.len) };
        let i: usize = 0;
        while (i < _.columns.len) : (i += 1) {
            cols[i] = try _.columns[i].clone(allocator);
        }
        return PrimaryKeyConstraintNode{
            columns: cols,
            name: if (n := _.name) try n.clone(allocator) else null,
            deferrable: _.deferrable,
            initially_deferred: _.initially_deferred,
        };
    }
}

pub struct UniqueConstraintNode {
    columns: []const ColumnNode = [],
    name: IdentifierNode? = null,
    nulls_not_distinct: bool = false,
    deferrable: bool? = null,
    initially_deferred: bool? = null,

    static fn create(columns: []const ColumnNode, name: IdentifierNode?): UniqueConstraintNode {
        return UniqueConstraintNode{
            columns: columns,
            name: name,
        };
    }

    fn kind(): OperationNodeKind {
        return .UniqueConstraintNode;
    }

    fn clone(allocator: std.mem.Allocator): UniqueConstraintNode! {
        let cols = try unsafe { allocator.alloc(ColumnNode, _.columns.len) };
        let i: usize = 0;
        while (i < _.columns.len) : (i += 1) {
            cols[i] = try _.columns[i].clone(allocator);
        }
        return UniqueConstraintNode{
            columns: cols,
            name: if (n := _.name) try n.clone(allocator) else null,
            nulls_not_distinct: _.nulls_not_distinct,
            deferrable: _.deferrable,
            initially_deferred: _.initially_deferred,
        };
    }
}

pub struct ForeignKeyConstraintNode {
    columns: []const ColumnNode = [],
    references: ReferencesNode,
    name: IdentifierNode? = null,
    on_delete: OnModifyForeignAction? = null,
    on_update: OnModifyForeignAction? = null,
    deferrable: bool? = null,
    initially_deferred: bool? = null,

    static fn create(
        columns: []const ColumnNode,
        references: ReferencesNode,
        name: IdentifierNode?,
    ): ForeignKeyConstraintNode {
        return ForeignKeyConstraintNode{
            columns: columns,
            references: references,
            name: name,
        };
    }

    fn kind(): OperationNodeKind {
        return .ForeignKeyConstraintNode;
    }

    fn clone(allocator: std.mem.Allocator): ForeignKeyConstraintNode! {
        let cols = try unsafe { allocator.alloc(ColumnNode, _.columns.len) };
        let i: usize = 0;
        while (i < _.columns.len) : (i += 1) {
            cols[i] = try _.columns[i].clone(allocator);
        }
        return ForeignKeyConstraintNode{
            columns: cols,
            references: try _.references.clone(allocator),
            name: if (n := _.name) try n.clone(allocator) else null,
            on_delete: _.on_delete,
            on_update: _.on_update,
            deferrable: _.deferrable,
            initially_deferred: _.initially_deferred,
        };
    }
}

pub struct CheckConstraintNode {
    expression: CoreNodePtr,
    name: IdentifierNode? = null,

    static fn create(expression: CoreNodePtr, name: IdentifierNode?): CheckConstraintNode {
        return CheckConstraintNode{
            expression: expression,
            name: name,
        };
    }

    fn kind(): OperationNodeKind {
        return .CheckConstraintNode;
    }

    fn clone(allocator: std.mem.Allocator): CheckConstraintNode! {
        return CheckConstraintNode{
            expression: try _.expression.clone(allocator),
            name: if (n := _.name) try n.clone(allocator) else null,
        };
    }
}

pub enum ConstraintKind {
    PrimaryKey,
    Unique,
    ForeignKey,
    Check,
}

pub struct ConstraintNode {
    constraint_kind: ConstraintKind = .PrimaryKey,
    primary_key: PrimaryKeyConstraintNode? = null,
    unique: UniqueConstraintNode? = null,
    foreign_key: ForeignKeyConstraintNode? = null,
    check: CheckConstraintNode? = null,

    static fn fromPrimaryKey(pk: PrimaryKeyConstraintNode): ConstraintNode {
        return ConstraintNode{ constraint_kind: .PrimaryKey, primary_key: pk };
    }

    static fn fromUnique(uq: UniqueConstraintNode): ConstraintNode {
        return ConstraintNode{ constraint_kind: .Unique, unique: uq };
    }

    static fn fromForeignKey(fk: ForeignKeyConstraintNode): ConstraintNode {
        return ConstraintNode{ constraint_kind: .ForeignKey, foreign_key: fk };
    }

    static fn fromCheck(ck: CheckConstraintNode): ConstraintNode {
        return ConstraintNode{ constraint_kind: .Check, check: ck };
    }

    fn kind(): OperationNodeKind {
        return .ConstraintNode;
    }

    fn clone(allocator: std.mem.Allocator): ConstraintNode! {
        return ConstraintNode{
            constraint_kind: _.constraint_kind,
            primary_key: if (pk := _.primary_key) try pk.clone(allocator) else null,
            unique: if (uq := _.unique) try uq.clone(allocator) else null,
            foreign_key: if (fk := _.foreign_key) try fk.clone(allocator) else null,
            check: if (ck := _.check) try ck.clone(allocator) else null,
        };
    }
}

// ============================================================================
// ColumnDefinitionNode
// ============================================================================

pub struct ColumnDefinitionNode {
    column: ColumnNode,
    data_type: DataTypeNode,
    references: ReferencesNode? = null,
    primary_key: bool = false,
    auto_increment: bool = false,
    unique: bool = false,
    not_null: bool = false,
    unsigned: bool = false,
    default_to: DefaultValueNode? = null,
    check: CheckConstraintNode? = null,
    generated: GeneratedNode? = null,
    nulls_not_distinct: bool = false,
    front_modifiers: []const RawNode = [],
    end_modifiers: []const RawNode = [],

    static fn create(column_name: string, data_type: string): ColumnDefinitionNode {
        return ColumnDefinitionNode{
            column: ColumnNode.create(column_name),
            data_type: DataTypeNode.create(data_type),
        };
    }

    fn kind(): OperationNodeKind {
        return .ColumnDefinitionNode;
    }

    fn clone(allocator: std.mem.Allocator): ColumnDefinitionNode! {
        return ColumnDefinitionNode{
            column: try _.column.clone(allocator),
            data_type: try _.data_type.clone(allocator),
            references: if (r := _.references) try r.clone(allocator) else null,
            primary_key: _.primary_key,
            auto_increment: _.auto_increment,
            unique: _.unique,
            not_null: _.not_null,
            unsigned: _.unsigned,
            default_to: if (d := _.default_to) try d.clone(allocator) else null,
            check: if (c := _.check) try c.clone(allocator) else null,
            generated: if (g := _.generated) try g.clone(allocator) else null,
            nulls_not_distinct: _.nulls_not_distinct,
            front_modifiers: try unsafe { allocator.dupe(RawNode, _.front_modifiers) },
            end_modifiers: try unsafe { allocator.dupe(RawNode, _.end_modifiers) },
        };
    }
}

// ============================================================================
// CREATE TABLE / DROP TABLE / ALTER TABLE
// ============================================================================

pub struct CreateTableNode {
    table: TableNode,
    columns: []const ColumnDefinitionNode = [],
    constraints: []const ConstraintNode = [],
    temporary: bool = false,
    if_not_exists: bool = false,
    on_commit: string? = null,
    front_modifiers: []const RawNode = [],
    end_modifiers: []const RawNode = [],
    select_query_sql: string? = null,

    static fn create(table: TableNode): CreateTableNode {
        return CreateTableNode{ table: table };
    }

    fn kind(): OperationNodeKind {
        return .CreateTableNode;
    }

    fn cloneWithColumn(allocator: std.mem.Allocator, col: ColumnDefinitionNode): CreateTableNode! {
        let next = _.*;
        let out = try unsafe { allocator.alloc(ColumnDefinitionNode, _.columns.len + 1) };
        let i: usize = 0;
        while (i < _.columns.len) : (i += 1) {
            out[i] = _.columns[i];
        }
        out[_.columns.len] = col;
        next.columns = out;
        return next;
    }

    fn cloneWithConstraint(allocator: std.mem.Allocator, c: ConstraintNode): CreateTableNode! {
        let next = _.*;
        let out = try unsafe { allocator.alloc(ConstraintNode, _.constraints.len + 1) };
        let i: usize = 0;
        while (i < _.constraints.len) : (i += 1) {
            out[i] = _.constraints[i];
        }
        out[_.constraints.len] = c;
        next.constraints = out;
        return next;
    }

    fn clone(allocator: std.mem.Allocator): CreateTableNode! {
        let cols = try unsafe { allocator.alloc(ColumnDefinitionNode, _.columns.len) };
        let i: usize = 0;
        while (i < _.columns.len) : (i += 1) {
            cols[i] = try _.columns[i].clone(allocator);
        }
        let cons = try unsafe { allocator.alloc(ConstraintNode, _.constraints.len) };
        let j: usize = 0;
        while (j < _.constraints.len) : (j += 1) {
            cons[j] = try _.constraints[j].clone(allocator);
        }
        return CreateTableNode{
            table: try _.table.clone(allocator),
            columns: cols,
            constraints: cons,
            temporary: _.temporary,
            if_not_exists: _.if_not_exists,
            on_commit: if (oc := _.on_commit) try unsafe { allocator.dupe(u8, oc) } else null,
            front_modifiers: try unsafe { allocator.dupe(RawNode, _.front_modifiers) },
            end_modifiers: try unsafe { allocator.dupe(RawNode, _.end_modifiers) },
            select_query_sql: if (sq := _.select_query_sql) try unsafe { allocator.dupe(u8, sq) } else null,
        };
    }
}

pub struct DropTableNode {
    table: TableNode,
    if_exists: bool = false,
    cascade: bool = false,

    static fn create(table: TableNode): DropTableNode {
        return DropTableNode{ table: table };
    }

    fn kind(): OperationNodeKind {
        return .DropTableNode;
    }

    fn clone(allocator: std.mem.Allocator): DropTableNode! {
        return DropTableNode{
            table: try _.table.clone(allocator),
            if_exists: _.if_exists,
            cascade: _.cascade,
        };
    }
}

pub struct AddColumnNode {
    column: ColumnDefinitionNode,

    static fn create(column: ColumnDefinitionNode): AddColumnNode {
        return AddColumnNode{ column: column };
    }

    fn kind(): OperationNodeKind {
        return .AddColumnNode;
    }

    fn clone(allocator: std.mem.Allocator): AddColumnNode! {
        return AddColumnNode{ column: try _.column.clone(allocator) };
    }
}

pub struct DropColumnNode {
    column: ColumnNode,
    if_exists: bool = false,
    cascade: bool = false,

    static fn create(column: ColumnNode): DropColumnNode {
        return DropColumnNode{ column: column };
    }

    fn kind(): OperationNodeKind {
        return .DropColumnNode;
    }

    fn clone(allocator: std.mem.Allocator): DropColumnNode! {
        return DropColumnNode{
            column: try _.column.clone(allocator),
            if_exists: _.if_exists,
            cascade: _.cascade,
        };
    }
}

pub struct RenameColumnNode {
    column: ColumnNode,
    rename_to: ColumnNode,

    static fn create(column: ColumnNode, rename_to: ColumnNode): RenameColumnNode {
        return RenameColumnNode{
            column: column,
            rename_to: rename_to,
        };
    }

    fn kind(): OperationNodeKind {
        return .RenameColumnNode;
    }

    fn clone(allocator: std.mem.Allocator): RenameColumnNode! {
        return RenameColumnNode{
            column: try _.column.clone(allocator),
            rename_to: try _.rename_to.clone(allocator),
        };
    }
}

pub struct AlterColumnNode {
    column: ColumnNode,
    data_type: DataTypeNode? = null,
    data_type_expression: CoreNodePtr? = null,
    set_default: CoreNodePtr? = null,
    drop_default: bool = false,
    set_not_null: bool = false,
    drop_not_null: bool = false,

    static fn create(column: ColumnNode): AlterColumnNode {
        return AlterColumnNode{ column: column };
    }

    fn kind(): OperationNodeKind {
        return .AlterColumnNode;
    }

    fn clone(allocator: std.mem.Allocator): AlterColumnNode! {
        return AlterColumnNode{
            column: try _.column.clone(allocator),
            data_type: if (dt := _.data_type) try dt.clone(allocator) else null,
            data_type_expression: if (dte := _.data_type_expression) try dte.clone(allocator) else null,
            set_default: if (sd := _.set_default) try sd.clone(allocator) else null,
            drop_default: _.drop_default,
            set_not_null: _.set_not_null,
            drop_not_null: _.drop_not_null,
        };
    }
}

pub struct ModifyColumnNode {
    column: ColumnDefinitionNode,

    static fn create(column: ColumnDefinitionNode): ModifyColumnNode {
        return ModifyColumnNode{ column: column };
    }

    fn kind(): OperationNodeKind {
        return .ModifyColumnNode;
    }

    fn clone(allocator: std.mem.Allocator): ModifyColumnNode! {
        return ModifyColumnNode{ column: try _.column.clone(allocator) };
    }
}

pub struct AddConstraintNode {
    constraint: ConstraintNode,

    static fn create(constraint: ConstraintNode): AddConstraintNode {
        return AddConstraintNode{ constraint: constraint };
    }

    fn kind(): OperationNodeKind {
        return .AddConstraintNode;
    }

    fn clone(allocator: std.mem.Allocator): AddConstraintNode! {
        return AddConstraintNode{ constraint: try _.constraint.clone(allocator) };
    }
}

pub struct DropConstraintNode {
    constraint_name: IdentifierNode,
    if_exists: bool = false,
    cascade: bool = false,

    static fn create(name: string): DropConstraintNode {
        return DropConstraintNode{ constraint_name: IdentifierNode.create(name) };
    }

    fn kind(): OperationNodeKind {
        return .DropConstraintNode;
    }

    fn clone(allocator: std.mem.Allocator): DropConstraintNode! {
        return DropConstraintNode{
            constraint_name: try _.constraint_name.clone(allocator),
            if_exists: _.if_exists,
            cascade: _.cascade,
        };
    }
}

pub struct AddIndexNode {
    name: IdentifierNode,
    columns: []const CoreNodePtr = [],
    unique: bool = false,
    using: RawNode? = null,
    if_not_exists: bool = false,

    static fn create(name: string): AddIndexNode {
        return AddIndexNode{ name: IdentifierNode.create(name) };
    }

    fn kind(): OperationNodeKind {
        return .AddIndexNode;
    }

    fn clone(allocator: std.mem.Allocator): AddIndexNode! {
        return AddIndexNode{
            name: try _.name.clone(allocator),
            columns: try cloneCoreNodeSlice(allocator, _.columns),
            unique: _.unique,
            using: _.using,
            if_not_exists: _.if_not_exists,
        };
    }
}

pub struct DropIndexAlterNode {
    name: IdentifierNode,
    if_exists: bool = false,

    static fn create(name: string): DropIndexAlterNode {
        return DropIndexAlterNode{ name: IdentifierNode.create(name) };
    }

    fn kind(): OperationNodeKind {
        return .DropIndexAlterNode;
    }

    fn clone(allocator: std.mem.Allocator): DropIndexAlterNode! {
        return DropIndexAlterNode{
            name: try _.name.clone(allocator),
            if_exists: _.if_exists,
        };
    }
}

pub enum AlterTableColumnAlterationKind {
    AddColumn,
    DropColumn,
    RenameColumn,
    AlterColumn,
    ModifyColumn,
    AddConstraint,
    DropConstraint,
    AddIndex,
    DropIndex,
}

pub struct AlterTableAlteration {
    kind: AlterTableColumnAlterationKind = .AddColumn,
    add_column: AddColumnNode? = null,
    drop_column: DropColumnNode? = null,
    rename_column: RenameColumnNode? = null,
    alter_column: AlterColumnNode? = null,
    modify_column: ModifyColumnNode? = null,
    add_constraint: AddConstraintNode? = null,
    drop_constraint: DropConstraintNode? = null,
    add_index: AddIndexNode? = null,
    drop_index: DropIndexAlterNode? = null,

    fn clone(allocator: std.mem.Allocator): AlterTableAlteration! {
        return AlterTableAlteration{
            kind: _.kind,
            add_column: if (n := _.add_column) try n.clone(allocator) else null,
            drop_column: if (n := _.drop_column) try n.clone(allocator) else null,
            rename_column: if (n := _.rename_column) try n.clone(allocator) else null,
            alter_column: if (n := _.alter_column) try n.clone(allocator) else null,
            modify_column: if (n := _.modify_column) try n.clone(allocator) else null,
            add_constraint: if (n := _.add_constraint) try n.clone(allocator) else null,
            drop_constraint: if (n := _.drop_constraint) try n.clone(allocator) else null,
            add_index: if (n := _.add_index) try n.clone(allocator) else null,
            drop_index: if (n := _.drop_index) try n.clone(allocator) else null,
        };
    }
}

pub struct AlterTableNode {
    table: TableNode,
    rename_to: TableNode? = null,
    set_schema: IdentifierNode? = null,
    column_alterations: []const AlterTableAlteration = [],

    static fn create(table: TableNode): AlterTableNode {
        return AlterTableNode{ table: table };
    }

    fn kind(): OperationNodeKind {
        return .AlterTableNode;
    }

    fn cloneWithAlteration(allocator: std.mem.Allocator, alt: AlterTableAlteration): AlterTableNode! {
        let next = _.*;
        let out = try unsafe { allocator.alloc(AlterTableAlteration, _.column_alterations.len + 1) };
        let i: usize = 0;
        while (i < _.column_alterations.len) : (i += 1) {
            out[i] = _.column_alterations[i];
        }
        out[_.column_alterations.len] = alt;
        next.column_alterations = out;
        return next;
    }

    fn clone(allocator: std.mem.Allocator): AlterTableNode! {
        let alts = try unsafe { allocator.alloc(AlterTableAlteration, _.column_alterations.len) };
        let i: usize = 0;
        while (i < _.column_alterations.len) : (i += 1) {
            alts[i] = try _.column_alterations[i].clone(allocator);
        }
        return AlterTableNode{
            table: try _.table.clone(allocator),
            rename_to: if (r := _.rename_to) try r.clone(allocator) else null,
            set_schema: if (s := _.set_schema) try s.clone(allocator) else null,
            column_alterations: alts,
        };
    }
}

// ============================================================================
// CREATE/DROP INDEX, SCHEMA, VIEW, MATERIALIZED VIEW, TYPE, LIST
// ============================================================================

pub struct CreateIndexNode {
    name: IdentifierNode,
    table: TableNode? = null,
    expression: CoreNodePtr? = null,
    columns: []const CoreNodePtr = [],
    unique: bool = false,
    using: RawNode? = null,
    if_not_exists: bool = false,
    where: WhereNode? = null,
    nulls_not_distinct: bool = false,

    static fn create(name: string): CreateIndexNode {
        return CreateIndexNode{ name: IdentifierNode.create(name) };
    }

    fn kind(): OperationNodeKind {
        return .CreateIndexNode;
    }

    fn clone(allocator: std.mem.Allocator): CreateIndexNode! {
        return CreateIndexNode{
            name: try _.name.clone(allocator),
            table: if (t := _.table) try t.clone(allocator) else null,
            expression: if (e := _.expression) try e.clone(allocator) else null,
            columns: try cloneCoreNodeSlice(allocator, _.columns),
            unique: _.unique,
            using: _.using,
            if_not_exists: _.if_not_exists,
            where: if (w := _.where) WhereNode.create(try w.where.clone(allocator)) else null,
            nulls_not_distinct: _.nulls_not_distinct,
        };
    }
}

pub struct DropIndexNode {
    name: SchemableIdentifierNode,
    table: TableNode? = null,
    if_exists: bool = false,
    cascade: bool = false,

    static fn create(name: string): DropIndexNode {
        return DropIndexNode{ name: SchemableIdentifierNode.parse(name) };
    }

    fn kind(): OperationNodeKind {
        return .DropIndexNode;
    }

    fn clone(allocator: std.mem.Allocator): DropIndexNode! {
        return DropIndexNode{
            name: try _.name.clone(allocator),
            table: if (t := _.table) try t.clone(allocator) else null,
            if_exists: _.if_exists,
            cascade: _.cascade,
        };
    }
}

pub struct CreateSchemaNode {
    schema: IdentifierNode,
    if_not_exists: bool = false,

    static fn create(schema: string): CreateSchemaNode {
        return CreateSchemaNode{ schema: IdentifierNode.create(schema) };
    }

    fn kind(): OperationNodeKind {
        return .CreateSchemaNode;
    }

    fn clone(allocator: std.mem.Allocator): CreateSchemaNode! {
        return CreateSchemaNode{
            schema: try _.schema.clone(allocator),
            if_not_exists: _.if_not_exists,
        };
    }
}

pub struct DropSchemaNode {
    schema: IdentifierNode,
    if_exists: bool = false,
    cascade: bool = false,

    static fn create(schema: string): DropSchemaNode {
        return DropSchemaNode{ schema: IdentifierNode.create(schema) };
    }

    fn kind(): OperationNodeKind {
        return .DropSchemaNode;
    }

    fn clone(allocator: std.mem.Allocator): DropSchemaNode! {
        return DropSchemaNode{
            schema: try _.schema.clone(allocator),
            if_exists: _.if_exists,
            cascade: _.cascade,
        };
    }
}

pub struct CreateViewNode {
    name: SchemableIdentifierNode,
    temporary: bool = false,
    or_replace: bool = false,
    if_not_exists: bool = false,
    materialized: bool = false,
    columns: ([]const ColumnNode)? = null,
    as_query_sql: string? = null,

    static fn create(name: string): CreateViewNode {
        return CreateViewNode{ name: SchemableIdentifierNode.parse(name) };
    }

    fn kind(): OperationNodeKind {
        return .CreateViewNode;
    }

    fn clone(allocator: std.mem.Allocator): CreateViewNode! {
        let cols: ([]const ColumnNode)? = null;
        if (cs := _.columns) {
            let out = try unsafe { allocator.alloc(ColumnNode, cs.len) };
            let i: usize = 0;
            while (i < cs.len) : (i += 1) {
                out[i] = try cs[i].clone(allocator);
            }
            cols = out;
        }
        return CreateViewNode{
            name: try _.name.clone(allocator),
            temporary: _.temporary,
            or_replace: _.or_replace,
            if_not_exists: _.if_not_exists,
            materialized: _.materialized,
            columns: cols,
            as_query_sql: if (sq := _.as_query_sql) try unsafe { allocator.dupe(u8, sq) } else null,
        };
    }
}

pub struct DropViewNode {
    name: SchemableIdentifierNode,
    if_exists: bool = false,
    materialized: bool = false,
    cascade: bool = false,

    static fn create(name: string): DropViewNode {
        return DropViewNode{ name: SchemableIdentifierNode.parse(name) };
    }

    fn kind(): OperationNodeKind {
        return .DropViewNode;
    }

    fn clone(allocator: std.mem.Allocator): DropViewNode! {
        return DropViewNode{
            name: try _.name.clone(allocator),
            if_exists: _.if_exists,
            materialized: _.materialized,
            cascade: _.cascade,
        };
    }
}

pub struct RefreshMaterializedViewNode {
    name: SchemableIdentifierNode,
    concurrently: bool = false,
    with_no_data: bool = false,

    static fn create(name: string): RefreshMaterializedViewNode {
        return RefreshMaterializedViewNode{ name: SchemableIdentifierNode.parse(name) };
    }

    fn kind(): OperationNodeKind {
        return .RefreshMaterializedViewNode;
    }

    fn clone(allocator: std.mem.Allocator): RefreshMaterializedViewNode! {
        return RefreshMaterializedViewNode{
            name: try _.name.clone(allocator),
            concurrently: _.concurrently,
            with_no_data: _.with_no_data,
        };
    }
}

pub struct CreateTypeNode {
    name: SchemableIdentifierNode,
    enum_values: ([]const string)? = null,

    static fn create(name: string): CreateTypeNode {
        return CreateTypeNode{ name: SchemableIdentifierNode.parse(name) };
    }

    fn kind(): OperationNodeKind {
        return .CreateTypeNode;
    }

    fn clone(allocator: std.mem.Allocator): CreateTypeNode! {
        let vals: ([]const string)? = null;
        if (vs := _.enum_values) {
            let out = try unsafe { allocator.alloc(string, vs.len) };
            let i: usize = 0;
            while (i < vs.len) : (i += 1) {
                out[i] = try unsafe { allocator.dupe(u8, vs[i]) };
            }
            vals = out;
        }
        return CreateTypeNode{
            name: try _.name.clone(allocator),
            enum_values: vals,
        };
    }
}

pub struct DropTypeNode {
    name: SchemableIdentifierNode,
    if_exists: bool = false,

    static fn create(name: string): DropTypeNode {
        return DropTypeNode{ name: SchemableIdentifierNode.parse(name) };
    }

    fn kind(): OperationNodeKind {
        return .DropTypeNode;
    }

    fn clone(allocator: std.mem.Allocator): DropTypeNode! {
        return DropTypeNode{
            name: try _.name.clone(allocator),
            if_exists: _.if_exists,
        };
    }
}

pub struct ListNode {
    items: []const CoreNodePtr = [],

    static fn create(items: []const CoreNodePtr): ListNode {
        return ListNode{ items: items };
    }

    fn kind(): OperationNodeKind {
        return .ListNode;
    }

    fn clone(allocator: std.mem.Allocator): ListNode! {
        return ListNode{ items: try cloneCoreNodeSlice(allocator, _.items) };
    }
}

// ============================================================================
// Unified DdlNode Container
// ============================================================================

pub struct DdlNode {
    kind: OperationNodeKind = .CreateTableNode,
    create_table: CreateTableNode? = null,
    alter_table: AlterTableNode? = null,
    drop_table: DropTableNode? = null,
    create_index: CreateIndexNode? = null,
    drop_index: DropIndexNode? = null,
    create_schema: CreateSchemaNode? = null,
    drop_schema: DropSchemaNode? = null,
    create_view: CreateViewNode? = null,
    drop_view: DropViewNode? = null,
    refresh_materialized_view: RefreshMaterializedViewNode? = null,
    create_type: CreateTypeNode? = null,
    drop_type: DropTypeNode? = null,

    static fn fromCreateTable(n: CreateTableNode): DdlNode {
        return DdlNode{ kind: .CreateTableNode, create_table: n };
    }

    static fn fromAlterTable(n: AlterTableNode): DdlNode {
        return DdlNode{ kind: .AlterTableNode, alter_table: n };
    }

    static fn fromDropTable(n: DropTableNode): DdlNode {
        return DdlNode{ kind: .DropTableNode, drop_table: n };
    }

    static fn fromCreateIndex(n: CreateIndexNode): DdlNode {
        return DdlNode{ kind: .CreateIndexNode, create_index: n };
    }

    static fn fromDropIndex(n: DropIndexNode): DdlNode {
        return DdlNode{ kind: .DropIndexNode, drop_index: n };
    }

    static fn fromCreateSchema(n: CreateSchemaNode): DdlNode {
        return DdlNode{ kind: .CreateSchemaNode, create_schema: n };
    }

    static fn fromDropSchema(n: DropSchemaNode): DdlNode {
        return DdlNode{ kind: .DropSchemaNode, drop_schema: n };
    }

    static fn fromCreateView(n: CreateViewNode): DdlNode {
        return DdlNode{ kind: .CreateViewNode, create_view: n };
    }

    static fn fromDropView(n: DropViewNode): DdlNode {
        return DdlNode{ kind: .DropViewNode, drop_view: n };
    }

    static fn fromRefreshMaterializedView(n: RefreshMaterializedViewNode): DdlNode {
        return DdlNode{ kind: .RefreshMaterializedViewNode, refresh_materialized_view: n };
    }

    static fn fromCreateType(n: CreateTypeNode): DdlNode {
        return DdlNode{ kind: .CreateTypeNode, create_type: n };
    }

    static fn fromDropType(n: DropTypeNode): DdlNode {
        return DdlNode{ kind: .DropTypeNode, drop_type: n };
    }
}
