// Schema DDL Builders for kysely: SchemaModule, ColumnDefinitionBuilder, CreateTableBuilder,
// AlterTableBuilder, AlterColumnBuilder, DropTableBuilder, CreateIndexBuilder, DropIndexBuilder,
// CreateViewBuilder, DropViewBuilder, RefreshMaterializedViewBuilder, CreateSchemaBuilder,
// DropSchemaBuilder, CreateTypeBuilder, DropTypeBuilder, and ForeignKeyConstraintBuilder.

import { strEq, findByte } from "cap:ascii";
import {
    SqlValue,
    IdentifierNode,
    TableNode,
    ColumnNode,
    RawNode,
    WhereNode,
    CoreNode,
    CoreNodePtr,
    parseReferenceExpression,
} from "./operation_nodes_core.cp";
import {
    OnModifyForeignAction,
    DataTypeNode,
    DefaultValueNode,
    GeneratedNode,
    ReferencesNode,
    PrimaryKeyConstraintNode,
    UniqueConstraintNode,
    ForeignKeyConstraintNode,
    CheckConstraintNode,
    ConstraintNode,
    ColumnDefinitionNode,
    CreateTableNode,
    DropTableNode,
    AddColumnNode,
    DropColumnNode,
    RenameColumnNode,
    AlterColumnNode,
    ModifyColumnNode,
    AddConstraintNode,
    DropConstraintNode,
    AddIndexNode,
    DropIndexAlterNode,
    AlterTableAlteration,
    AlterTableNode,
    CreateIndexNode,
    DropIndexNode,
    CreateSchemaNode,
    DropSchemaNode,
    CreateViewNode,
    DropViewNode,
    RefreshMaterializedViewNode,
    CreateTypeNode,
    DropTypeNode,
} from "./operation_nodes_ddl.cp";
import { OperationNode, OperationNodeTransformer } from "./node_visitor.cp";
import { CompiledQuery } from "./query_compiler.cp";
import { Dialect } from "./dialects.cp";
import { SelectQueryBuilder } from "./select_builder.cp";
const std = @import("std");

// ============================================================================
// ColumnDefinitionBuilder
// ============================================================================

pub struct ColumnDefinitionBuilder {
    allocator: std.mem.Allocator,
    node: ColumnDefinitionNode,

    static fn create(allocator: std.mem.Allocator, col_name: string, data_type: string): ColumnDefinitionBuilder {
        return ColumnDefinitionBuilder{
            allocator: allocator,
            node: ColumnDefinitionNode.create(col_name, data_type),
        };
    }

    fn primaryKey(): ColumnDefinitionBuilder {
        let next = @as(@This(), _);
        next.node.primary_key = true;
        return next;
    }

    fn autoIncrement(): ColumnDefinitionBuilder {
        let next = @as(@This(), _);
        next.node.auto_increment = true;
        return next;
    }

    fn notNull(): ColumnDefinitionBuilder {
        let next = @as(@This(), _);
        next.node.not_null = true;
        return next;
    }

    fn unique(): ColumnDefinitionBuilder {
        let next = @as(@This(), _);
        next.node.unique = true;
        return next;
    }

    fn unsigned(): ColumnDefinitionBuilder {
        let next = @as(@This(), _);
        next.node.unsigned = true;
        return next;
    }

    fn nullsNotDistinct(): ColumnDefinitionBuilder {
        let next = @as(@This(), _);
        next.node.nulls_not_distinct = true;
        return next;
    }

    fn defaultTo(val: SqlValue): ColumnDefinitionBuilder! {
        const val_node = try CoreNode.allocImmediateValue(_.allocator, val);
        let next = @as(@This(), _);
        next.node.default_to = DefaultValueNode.create(val_node);
        return next;
    }

    fn defaultToSql(raw_sql: string): ColumnDefinitionBuilder! {
        const raw_node = try CoreNode.allocRawSql(_.allocator, raw_sql);
        let next = @as(@This(), _);
        next.node.default_to = DefaultValueNode.create(raw_node);
        return next;
    }

    /// Parses `"table.column"` or `"schema.table.column"` into a `ReferencesNode`.
    fn references(ref_str: string): ColumnDefinitionBuilder! {
        let next = @as(@This(), _);
        if (last_dot := findLastDot(ref_str)) {
            const tbl_part = ref_str[0..last_dot];
            const col_part = ref_str[last_dot + 1 .. ref_str.len];
            let cols = try unsafe { _.allocator.alloc(ColumnNode, 1) };
            cols[0] = ColumnNode.create(col_part);
            next.node.references = ReferencesNode.create(TableNode.create(tbl_part), cols);
        } else {
            next.node.references = ReferencesNode.create(TableNode.create(ref_str), []);
        }
        return next;
    }

    fn onDelete(action: OnModifyForeignAction): ColumnDefinitionBuilder {
        let next = @as(@This(), _);
        if (r := _.node.references) {
            let ref_copy = r;
            ref_copy.on_delete = action;
            next.node.references = ref_copy;
        }
        return next;
    }

    fn onUpdate(action: OnModifyForeignAction): ColumnDefinitionBuilder {
        let next = @as(@This(), _);
        if (r := _.node.references) {
            let ref_copy = r;
            ref_copy.on_update = action;
            next.node.references = ref_copy;
        }
        return next;
    }

    fn check(raw_sql: string): ColumnDefinitionBuilder! {
        const expr = try CoreNode.allocRawSql(_.allocator, raw_sql);
        let next = @as(@This(), _);
        next.node.check = CheckConstraintNode.create(expr, null);
        return next;
    }

    fn generatedAlwaysAs(raw_sql: string, stored: bool): ColumnDefinitionBuilder! {
        const expr = try CoreNode.allocRawSql(_.allocator, raw_sql);
        let next = @as(@This(), _);
        next.node.generated = GeneratedNode.createAlwaysAs(expr, stored);
        return next;
    }

    fn generatedAlwaysAsIdentity(): ColumnDefinitionBuilder {
        let next = @as(@This(), _);
        next.node.generated = GeneratedNode.createAlwaysAsIdentity();
        return next;
    }

    fn generatedByDefaultAsIdentity(): ColumnDefinitionBuilder {
        let next = @as(@This(), _);
        next.node.generated = GeneratedNode.createByDefaultAsIdentity();
        return next;
    }

    fn modifyFront(raw_sql: string): ColumnDefinitionBuilder! {
        let out = try unsafe { _.allocator.alloc(RawNode, _.node.front_modifiers.len + 1) };
        let i: usize = 0;
        while (i < _.node.front_modifiers.len) : (i += 1) {
            out[i] = _.node.front_modifiers[i];
        }
        out[_.node.front_modifiers.len] = try RawNode.createWithSqlAlloc(_.allocator, raw_sql);
        let next = @as(@This(), _);
        next.node.front_modifiers = out;
        return next;
    }

    fn modifyEnd(raw_sql: string): ColumnDefinitionBuilder! {
        let out = try unsafe { _.allocator.alloc(RawNode, _.node.end_modifiers.len + 1) };
        let i: usize = 0;
        while (i < _.node.end_modifiers.len) : (i += 1) {
            out[i] = _.node.end_modifiers[i];
        }
        out[_.node.end_modifiers.len] = try RawNode.createWithSqlAlloc(_.allocator, raw_sql);
        let next = @as(@This(), _);
        next.node.end_modifiers = out;
        return next;
    }

    fn build(): ColumnDefinitionNode {
        return _.node;
    }
}

fn findLastDot(s: string): usize? {
    let i: usize = s.len;
    while (i > 0) {
        i -= 1;
        if (s[i] == '.') return i;
    }
    return null;
}

// ============================================================================
// ForeignKeyConstraintBuilder
// ============================================================================

pub struct ForeignKeyConstraintBuilder {
    node: ForeignKeyConstraintNode,

    static fn create(
        allocator: std.mem.Allocator,
        name: string?,
        cols: []const string,
        target_table: string,
        target_cols: []const string,
    ): ForeignKeyConstraintBuilder! {
        let c_nodes = try unsafe { allocator.alloc(ColumnNode, cols.len) };
        let i: usize = 0;
        while (i < cols.len) : (i += 1) {
            c_nodes[i] = ColumnNode.create(cols[i]);
        }
        let tc_nodes = try unsafe { allocator.alloc(ColumnNode, target_cols.len) };
        let j: usize = 0;
        while (j < target_cols.len) : (j += 1) {
            tc_nodes[j] = ColumnNode.create(target_cols[j]);
        }
        const ref_n = ReferencesNode.create(TableNode.create(target_table), tc_nodes);
        const id_opt: IdentifierNode? = if (n := name) IdentifierNode.create(n) else null;
        return ForeignKeyConstraintBuilder{
            node: ForeignKeyConstraintNode.create(c_nodes, ref_n, id_opt),
        };
    }

    fn onDelete(action: OnModifyForeignAction): ForeignKeyConstraintBuilder {
        let next = @as(@This(), _);
        next.node.on_delete = action;
        return next;
    }

    fn onUpdate(action: OnModifyForeignAction): ForeignKeyConstraintBuilder {
        let next = @as(@This(), _);
        next.node.on_update = action;
        return next;
    }

    fn deferrable(): ForeignKeyConstraintBuilder {
        let next = @as(@This(), _);
        next.node.deferrable = true;
        return next;
    }

    fn initiallyDeferred(): ForeignKeyConstraintBuilder {
        let next = @as(@This(), _);
        next.node.initially_deferred = true;
        return next;
    }

    fn build(): ConstraintNode {
        return ConstraintNode.fromForeignKey(_.node);
    }
}

// ============================================================================
// CreateTableBuilder
// ============================================================================

pub struct CreateTableBuilder {
    allocator: std.mem.Allocator,
    dialect: Dialect,
    node: CreateTableNode,

    static fn create(allocator: std.mem.Allocator, dialect: Dialect, table: string): CreateTableBuilder {
        return CreateTableBuilder{
            allocator: allocator,
            dialect: dialect,
            node: CreateTableNode.create(TableNode.create(table)),
        };
    }

    fn ifNotExists(): CreateTableBuilder {
        let next = @as(@This(), _);
        next.node.if_not_exists = true;
        return next;
    }

    fn temporary(): CreateTableBuilder {
        let next = @as(@This(), _);
        next.node.temporary = true;
        return next;
    }

    fn onCommit(action: string): CreateTableBuilder {
        let next = @as(@This(), _);
        next.node.on_commit = action;
        return next;
    }

    fn addColumn(col_name: string, data_type: string): CreateTableBuilder! {
        let next = @as(@This(), _);
        next.node = try _.node.cloneWithColumn(_.allocator, ColumnDefinitionNode.create(col_name, data_type));
        return next;
    }

    fn addColumnDef(col_builder: ColumnDefinitionBuilder): CreateTableBuilder! {
        let next = @as(@This(), _);
        next.node = try _.node.cloneWithColumn(_.allocator, col_builder.build());
        return next;
    }

    fn addColumnNode(col_node: ColumnDefinitionNode): CreateTableBuilder! {
        let next = @as(@This(), _);
        next.node = try _.node.cloneWithColumn(_.allocator, col_node);
        return next;
    }

    fn addPrimaryKeyConstraint(name: string, cols: []const string): CreateTableBuilder! {
        let c_nodes = try unsafe { _.allocator.alloc(ColumnNode, cols.len) };
        let i: usize = 0;
        while (i < cols.len) : (i += 1) {
            c_nodes[i] = ColumnNode.create(cols[i]);
        }
        const pk = PrimaryKeyConstraintNode.create(c_nodes, if (name.len > 0) IdentifierNode.create(name) else null);
        let next = @as(@This(), _);
        next.node = try _.node.cloneWithConstraint(_.allocator, ConstraintNode.fromPrimaryKey(pk));
        return next;
    }

    fn addUniqueConstraint(name: string, cols: []const string): CreateTableBuilder! {
        let c_nodes = try unsafe { _.allocator.alloc(ColumnNode, cols.len) };
        let i: usize = 0;
        while (i < cols.len) : (i += 1) {
            c_nodes[i] = ColumnNode.create(cols[i]);
        }
        const uq = UniqueConstraintNode.create(c_nodes, if (name.len > 0) IdentifierNode.create(name) else null);
        let next = @as(@This(), _);
        next.node = try _.node.cloneWithConstraint(_.allocator, ConstraintNode.fromUnique(uq));
        return next;
    }

    fn addForeignKeyConstraint(
        name: string,
        cols: []const string,
        target_table: string,
        target_cols: []const string,
        on_delete: OnModifyForeignAction?,
    ): CreateTableBuilder! {
        let fk = try ForeignKeyConstraintBuilder.create(
            _.allocator,
            if (name.len > 0) name else null,
            cols,
            target_table,
            target_cols,
        );
        if (od := on_delete) {
            fk = fk.onDelete(od);
        }
        let next = @as(@This(), _);
        next.node = try _.node.cloneWithConstraint(_.allocator, fk.build());
        return next;
    }

    fn addCheckConstraint(name: string, expr_sql: string): CreateTableBuilder! {
        const expr = try CoreNode.allocRawSql(_.allocator, expr_sql);
        const ck = CheckConstraintNode.create(expr, if (name.len > 0) IdentifierNode.create(name) else null);
        let next = @as(@This(), _);
        next.node = try _.node.cloneWithConstraint(_.allocator, ConstraintNode.fromCheck(ck));
        return next;
    }

    fn modifyFront(raw_sql: string): CreateTableBuilder! {
        let out = try unsafe { _.allocator.alloc(RawNode, _.node.front_modifiers.len + 1) };
        let i: usize = 0;
        while (i < _.node.front_modifiers.len) : (i += 1) {
            out[i] = _.node.front_modifiers[i];
        }
        out[_.node.front_modifiers.len] = try RawNode.createWithSqlAlloc(_.allocator, raw_sql);
        let next = @as(@This(), _);
        next.node.front_modifiers = out;
        return next;
    }

    fn modifyEnd(raw_sql: string): CreateTableBuilder! {
        let out = try unsafe { _.allocator.alloc(RawNode, _.node.end_modifiers.len + 1) };
        let i: usize = 0;
        while (i < _.node.end_modifiers.len) : (i += 1) {
            out[i] = _.node.end_modifiers[i];
        }
        out[_.node.end_modifiers.len] = try RawNode.createWithSqlAlloc(_.allocator, raw_sql);
        let next = @as(@This(), _);
        next.node.end_modifiers = out;
        return next;
    }

    fn asSelect(query: SelectQueryBuilder): CreateTableBuilder! {
        const compiled = try query.compile();
        let next = @as(@This(), _);
        next.node.select_query_sql = compiled.sql;
        return next;
    }

    fn toOperationNode(): OperationNode {
        return OperationNode.fromCreateTable(_.node);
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
// AlterColumnBuilder & AlterTableBuilder
// ============================================================================

pub struct AlterColumnBuilder {
    allocator: std.mem.Allocator,
    node: AlterColumnNode,

    static fn create(allocator: std.mem.Allocator, col_name: string): AlterColumnBuilder {
        return AlterColumnBuilder{
            allocator: allocator,
            node: AlterColumnNode.create(ColumnNode.create(col_name)),
        };
    }

    fn setDataType(data_type: string): AlterColumnBuilder {
        let next = @as(@This(), _);
        next.node.data_type = DataTypeNode.create(data_type);
        return next;
    }

    fn setDefault(val: SqlValue): AlterColumnBuilder! {
        let next = @as(@This(), _);
        next.node.set_default = try CoreNode.allocImmediateValue(_.allocator, val);
        return next;
    }

    fn dropDefault(): AlterColumnBuilder {
        let next = @as(@This(), _);
        next.node.drop_default = true;
        return next;
    }

    fn setNotNull(): AlterColumnBuilder {
        let next = @as(@This(), _);
        next.node.set_not_null = true;
        return next;
    }

    fn dropNotNull(): AlterColumnBuilder {
        let next = @as(@This(), _);
        next.node.drop_not_null = true;
        return next;
    }

    fn build(): AlterColumnNode {
        return _.node;
    }
}

pub struct AlterTableBuilder {
    allocator: std.mem.Allocator,
    dialect: Dialect,
    node: AlterTableNode,

    static fn create(allocator: std.mem.Allocator, dialect: Dialect, table: string): AlterTableBuilder {
        return AlterTableBuilder{
            allocator: allocator,
            dialect: dialect,
            node: AlterTableNode.create(TableNode.create(table)),
        };
    }

    fn renameTo(new_table: string): AlterTableBuilder {
        let next = @as(@This(), _);
        next.node.rename_to = TableNode.create(new_table);
        return next;
    }

    fn setSchema(new_schema: string): AlterTableBuilder {
        let next = @as(@This(), _);
        next.node.set_schema = IdentifierNode.create(new_schema);
        return next;
    }

    fn addColumn(col_name: string, data_type: string): AlterTableBuilder! {
        const alt = AlterTableAlteration{
            kind: .AddColumn,
            add_column: AddColumnNode.create(ColumnDefinitionNode.create(col_name, data_type)),
        };
        let next = @as(@This(), _);
        next.node = try _.node.cloneWithAlteration(_.allocator, alt);
        return next;
    }

    fn addColumnDef(col_builder: ColumnDefinitionBuilder): AlterTableBuilder! {
        const alt = AlterTableAlteration{
            kind: .AddColumn,
            add_column: AddColumnNode.create(col_builder.build()),
        };
        let next = @as(@This(), _);
        next.node = try _.node.cloneWithAlteration(_.allocator, alt);
        return next;
    }

    fn dropColumn(col_name: string): AlterTableBuilder! {
        const alt = AlterTableAlteration{
            kind: .DropColumn,
            drop_column: DropColumnNode.create(ColumnNode.create(col_name)),
        };
        let next = @as(@This(), _);
        next.node = try _.node.cloneWithAlteration(_.allocator, alt);
        return next;
    }

    fn dropColumnIfExists(col_name: string, cascade: bool): AlterTableBuilder! {
        let dc = DropColumnNode.create(ColumnNode.create(col_name));
        dc.if_exists = true;
        dc.cascade = cascade;
        const alt = AlterTableAlteration{
            kind: .DropColumn,
            drop_column: dc,
        };
        let next = @as(@This(), _);
        next.node = try _.node.cloneWithAlteration(_.allocator, alt);
        return next;
    }

    fn renameColumn(from_col: string, to_col: string): AlterTableBuilder! {
        const alt = AlterTableAlteration{
            kind: .RenameColumn,
            rename_column: RenameColumnNode.create(ColumnNode.create(from_col), ColumnNode.create(to_col)),
        };
        let next = @as(@This(), _);
        next.node = try _.node.cloneWithAlteration(_.allocator, alt);
        return next;
    }

    fn alterColumn(col_builder: AlterColumnBuilder): AlterTableBuilder! {
        const alt = AlterTableAlteration{
            kind: .AlterColumn,
            alter_column: col_builder.build(),
        };
        let next = @as(@This(), _);
        next.node = try _.node.cloneWithAlteration(_.allocator, alt);
        return next;
    }

    fn modifyColumn(col_builder: ColumnDefinitionBuilder): AlterTableBuilder! {
        const alt = AlterTableAlteration{
            kind: .ModifyColumn,
            modify_column: ModifyColumnNode.create(col_builder.build()),
        };
        let next = @as(@This(), _);
        next.node = try _.node.cloneWithAlteration(_.allocator, alt);
        return next;
    }

    fn addUniqueConstraint(name: string, cols: []const string): AlterTableBuilder! {
        let c_nodes = try unsafe { _.allocator.alloc(ColumnNode, cols.len) };
        let i: usize = 0;
        while (i < cols.len) : (i += 1) {
            c_nodes[i] = ColumnNode.create(cols[i]);
        }
        const uq = UniqueConstraintNode.create(c_nodes, if (name.len > 0) IdentifierNode.create(name) else null);
        const alt = AlterTableAlteration{
            kind: .AddConstraint,
            add_constraint: AddConstraintNode.create(ConstraintNode.fromUnique(uq)),
        };
        let next = @as(@This(), _);
        next.node = try _.node.cloneWithAlteration(_.allocator, alt);
        return next;
    }

    fn addForeignKeyConstraint(
        name: string,
        cols: []const string,
        target_table: string,
        target_cols: []const string,
        on_delete: OnModifyForeignAction?,
    ): AlterTableBuilder! {
        let fk = try ForeignKeyConstraintBuilder.create(
            _.allocator,
            if (name.len > 0) name else null,
            cols,
            target_table,
            target_cols,
        );
        if (od := on_delete) {
            fk = fk.onDelete(od);
        }
        const alt = AlterTableAlteration{
            kind: .AddConstraint,
            add_constraint: AddConstraintNode.create(fk.build()),
        };
        let next = @as(@This(), _);
        next.node = try _.node.cloneWithAlteration(_.allocator, alt);
        return next;
    }

    fn dropConstraint(name: string, if_exists: bool, cascade: bool): AlterTableBuilder! {
        let dc = DropConstraintNode.create(name);
        dc.if_exists = if_exists;
        dc.cascade = cascade;
        const alt = AlterTableAlteration{
            kind: .DropConstraint,
            drop_constraint: dc,
        };
        let next = @as(@This(), _);
        next.node = try _.node.cloneWithAlteration(_.allocator, alt);
        return next;
    }

    fn addIndex(name: string, cols: []const string, unique: bool): AlterTableBuilder! {
        let ai = AddIndexNode.create(name);
        ai.unique = unique;
        let col_nodes = try unsafe { _.allocator.alloc(CoreNodePtr, cols.len) };
        let i: usize = 0;
        while (i < cols.len) : (i += 1) {
            col_nodes[i] = try CoreNode.allocColumn(_.allocator, ColumnNode.create(cols[i]));
        }
        ai.columns = col_nodes;
        const alt = AlterTableAlteration{
            kind: .AddIndex,
            add_index: ai,
        };
        let next = @as(@This(), _);
        next.node = try _.node.cloneWithAlteration(_.allocator, alt);
        return next;
    }

    fn dropIndex(name: string, if_exists: bool): AlterTableBuilder! {
        let di = DropIndexAlterNode.create(name);
        di.if_exists = if_exists;
        const alt = AlterTableAlteration{
            kind: .DropIndex,
            drop_index: di,
        };
        let next = @as(@This(), _);
        next.node = try _.node.cloneWithAlteration(_.allocator, alt);
        return next;
    }

    fn toOperationNode(): OperationNode {
        return OperationNode.fromAlterTable(_.node);
    }

    fn compile(): CompiledQuery! {
        return try _.dialect.compile(_.allocator, _.toOperationNode());
    }
}

// ============================================================================
// DropTable, CreateIndex, DropIndex, CreateView, DropView, Schema, Type Builders
// ============================================================================

pub struct DropTableBuilder {
    allocator: std.mem.Allocator,
    dialect: Dialect,
    node: DropTableNode,

    static fn create(allocator: std.mem.Allocator, dialect: Dialect, table: string): DropTableBuilder {
        return DropTableBuilder{
            allocator: allocator,
            dialect: dialect,
            node: DropTableNode.create(TableNode.create(table)),
        };
    }

    fn ifExists(): DropTableBuilder {
        let next = @as(@This(), _);
        next.node.if_exists = true;
        return next;
    }

    fn cascade(): DropTableBuilder {
        let next = @as(@This(), _);
        next.node.cascade = true;
        return next;
    }

    fn toOperationNode(): OperationNode {
        return OperationNode.fromDropTable(_.node);
    }

    fn compile(): CompiledQuery! {
        return try _.dialect.compile(_.allocator, _.toOperationNode());
    }
}

pub struct CreateIndexBuilder {
    allocator: std.mem.Allocator,
    dialect: Dialect,
    node: CreateIndexNode,

    static fn create(allocator: std.mem.Allocator, dialect: Dialect, index_name: string): CreateIndexBuilder {
        return CreateIndexBuilder{
            allocator: allocator,
            dialect: dialect,
            node: CreateIndexNode.create(index_name),
        };
    }

    fn unique(): CreateIndexBuilder {
        let next = @as(@This(), _);
        next.node.unique = true;
        return next;
    }

    fn ifNotExists(): CreateIndexBuilder {
        let next = @as(@This(), _);
        next.node.if_not_exists = true;
        return next;
    }

    fn on(table_name: string): CreateIndexBuilder {
        let next = @as(@This(), _);
        next.node.table = TableNode.create(table_name);
        return next;
    }

    fn column(col_name: string): CreateIndexBuilder! {
        let out = try unsafe { _.allocator.alloc(CoreNodePtr, _.node.columns.len + 1) };
        let i: usize = 0;
        while (i < _.node.columns.len) : (i += 1) {
            out[i] = _.node.columns[i];
        }
        out[_.node.columns.len] = try CoreNode.allocColumn(_.allocator, ColumnNode.create(col_name));
        let next = @as(@This(), _);
        next.node.columns = out;
        return next;
    }

    fn columns(col_names: []const string): CreateIndexBuilder! {
        let cur = @as(@This(), _);
        let i: usize = 0;
        while (i < col_names.len) : (i += 1) {
            cur = try cur.column(col_names[i]);
        }
        return cur;
    }

    fn expression(raw_sql: string): CreateIndexBuilder! {
        let next = @as(@This(), _);
        next.node.expression = try CoreNode.allocRawSql(_.allocator, raw_sql);
        return next;
    }

    fn using(method: string): CreateIndexBuilder! {
        let next = @as(@This(), _);
        next.node.using = try RawNode.createWithSqlAlloc(_.allocator, method);
        return next;
    }

    fn where(col: string, op: string, val: SqlValue): CreateIndexBuilder! {
        const lhs = try parseReferenceExpression(_.allocator, col);
        const rhs = try CoreNode.allocValue(_.allocator, val);
        const cmp = try CoreNode.allocBinaryOp(_.allocator, lhs, op, rhs);
        let next = @as(@This(), _);
        next.node.where = WhereNode.create(cmp);
        return next;
    }

    fn nullsNotDistinct(): CreateIndexBuilder {
        let next = @as(@This(), _);
        next.node.nulls_not_distinct = true;
        return next;
    }

    fn toOperationNode(): OperationNode {
        return OperationNode.fromCreateIndex(_.node);
    }

    fn compile(): CompiledQuery! {
        return try _.dialect.compile(_.allocator, _.toOperationNode());
    }
}

pub struct DropIndexBuilder {
    allocator: std.mem.Allocator,
    dialect: Dialect,
    node: DropIndexNode,

    static fn create(allocator: std.mem.Allocator, dialect: Dialect, index_name: string): DropIndexBuilder {
        return DropIndexBuilder{
            allocator: allocator,
            dialect: dialect,
            node: DropIndexNode.create(index_name),
        };
    }

    fn ifExists(): DropIndexBuilder {
        let next = @as(@This(), _);
        next.node.if_exists = true;
        return next;
    }

    fn on(table_name: string): DropIndexBuilder {
        let next = @as(@This(), _);
        next.node.table = TableNode.create(table_name);
        return next;
    }

    fn cascade(): DropIndexBuilder {
        let next = @as(@This(), _);
        next.node.cascade = true;
        return next;
    }

    fn toOperationNode(): OperationNode {
        return OperationNode.fromDropIndex(_.node);
    }

    fn compile(): CompiledQuery! {
        return try _.dialect.compile(_.allocator, _.toOperationNode());
    }
}

pub struct CreateViewBuilder {
    allocator: std.mem.Allocator,
    dialect: Dialect,
    node: CreateViewNode,

    static fn create(allocator: std.mem.Allocator, dialect: Dialect, view_name: string): CreateViewBuilder {
        return CreateViewBuilder{
            allocator: allocator,
            dialect: dialect,
            node: CreateViewNode.create(view_name),
        };
    }

    fn temporary(): CreateViewBuilder {
        let next = @as(@This(), _);
        next.node.temporary = true;
        return next;
    }

    fn orReplace(): CreateViewBuilder {
        let next = @as(@This(), _);
        next.node.or_replace = true;
        return next;
    }

    fn ifNotExists(): CreateViewBuilder {
        let next = @as(@This(), _);
        next.node.if_not_exists = true;
        return next;
    }

    fn materialized(): CreateViewBuilder {
        let next = @as(@This(), _);
        next.node.materialized = true;
        return next;
    }

    fn columns(col_names: []const string): CreateViewBuilder! {
        let cols = try unsafe { _.allocator.alloc(ColumnNode, col_names.len) };
        let i: usize = 0;
        while (i < col_names.len) : (i += 1) {
            cols[i] = ColumnNode.create(col_names[i]);
        }
        let next = @as(@This(), _);
        next.node.columns = cols;
        return next;
    }

    fn asSelect(query: SelectQueryBuilder): CreateViewBuilder! {
        const compiled = try query.compile();
        let next = @as(@This(), _);
        next.node.as_query_sql = compiled.sql;
        return next;
    }

    fn asSql(sql_text: string): CreateViewBuilder {
        let next = @as(@This(), _);
        next.node.as_query_sql = sql_text;
        return next;
    }

    fn toOperationNode(): OperationNode {
        return OperationNode.fromCreateView(_.node);
    }

    fn compile(): CompiledQuery! {
        return try _.dialect.compile(_.allocator, _.toOperationNode());
    }
}

pub struct DropViewBuilder {
    allocator: std.mem.Allocator,
    dialect: Dialect,
    node: DropViewNode,

    static fn create(allocator: std.mem.Allocator, dialect: Dialect, view_name: string): DropViewBuilder {
        return DropViewBuilder{
            allocator: allocator,
            dialect: dialect,
            node: DropViewNode.create(view_name),
        };
    }

    fn ifExists(): DropViewBuilder {
        let next = @as(@This(), _);
        next.node.if_exists = true;
        return next;
    }

    fn materialized(): DropViewBuilder {
        let next = @as(@This(), _);
        next.node.materialized = true;
        return next;
    }

    fn cascade(): DropViewBuilder {
        let next = @as(@This(), _);
        next.node.cascade = true;
        return next;
    }

    fn toOperationNode(): OperationNode {
        return OperationNode.fromDropView(_.node);
    }

    fn compile(): CompiledQuery! {
        return try _.dialect.compile(_.allocator, _.toOperationNode());
    }
}

pub struct RefreshMaterializedViewBuilder {
    allocator: std.mem.Allocator,
    dialect: Dialect,
    node: RefreshMaterializedViewNode,

    static fn create(allocator: std.mem.Allocator, dialect: Dialect, view_name: string): RefreshMaterializedViewBuilder {
        return RefreshMaterializedViewBuilder{
            allocator: allocator,
            dialect: dialect,
            node: RefreshMaterializedViewNode.create(view_name),
        };
    }

    fn concurrently(): RefreshMaterializedViewBuilder {
        let next = @as(@This(), _);
        next.node.concurrently = true;
        return next;
    }

    fn withNoData(): RefreshMaterializedViewBuilder {
        let next = @as(@This(), _);
        next.node.with_no_data = true;
        return next;
    }

    fn toOperationNode(): OperationNode {
        return OperationNode.fromRefreshMaterializedView(_.node);
    }

    fn compile(): CompiledQuery! {
        return try _.dialect.compile(_.allocator, _.toOperationNode());
    }
}

pub struct CreateSchemaBuilder {
    allocator: std.mem.Allocator,
    dialect: Dialect,
    node: CreateSchemaNode,

    static fn create(allocator: std.mem.Allocator, dialect: Dialect, schema_name: string): CreateSchemaBuilder {
        return CreateSchemaBuilder{
            allocator: allocator,
            dialect: dialect,
            node: CreateSchemaNode.create(schema_name),
        };
    }

    fn ifNotExists(): CreateSchemaBuilder {
        let next = @as(@This(), _);
        next.node.if_not_exists = true;
        return next;
    }

    fn toOperationNode(): OperationNode {
        return OperationNode.fromCreateSchema(_.node);
    }

    fn compile(): CompiledQuery! {
        return try _.dialect.compile(_.allocator, _.toOperationNode());
    }
}

pub struct DropSchemaBuilder {
    allocator: std.mem.Allocator,
    dialect: Dialect,
    node: DropSchemaNode,

    static fn create(allocator: std.mem.Allocator, dialect: Dialect, schema_name: string): DropSchemaBuilder {
        return DropSchemaBuilder{
            allocator: allocator,
            dialect: dialect,
            node: DropSchemaNode.create(schema_name),
        };
    }

    fn ifExists(): DropSchemaBuilder {
        let next = @as(@This(), _);
        next.node.if_exists = true;
        return next;
    }

    fn cascade(): DropSchemaBuilder {
        let next = @as(@This(), _);
        next.node.cascade = true;
        return next;
    }

    fn toOperationNode(): OperationNode {
        return OperationNode.fromDropSchema(_.node);
    }

    fn compile(): CompiledQuery! {
        return try _.dialect.compile(_.allocator, _.toOperationNode());
    }
}

pub struct CreateTypeBuilder {
    allocator: std.mem.Allocator,
    dialect: Dialect,
    node: CreateTypeNode,

    static fn create(allocator: std.mem.Allocator, dialect: Dialect, type_name: string): CreateTypeBuilder {
        return CreateTypeBuilder{
            allocator: allocator,
            dialect: dialect,
            node: CreateTypeNode.create(type_name),
        };
    }

    fn asEnum(values: []const string): CreateTypeBuilder {
        let next = @as(@This(), _);
        next.node.enum_values = values;
        return next;
    }

    fn toOperationNode(): OperationNode {
        return OperationNode.fromCreateType(_.node);
    }

    fn compile(): CompiledQuery! {
        return try _.dialect.compile(_.allocator, _.toOperationNode());
    }
}

pub struct DropTypeBuilder {
    allocator: std.mem.Allocator,
    dialect: Dialect,
    node: DropTypeNode,

    static fn create(allocator: std.mem.Allocator, dialect: Dialect, type_name: string): DropTypeBuilder {
        return DropTypeBuilder{
            allocator: allocator,
            dialect: dialect,
            node: DropTypeNode.create(type_name),
        };
    }

    fn ifExists(): DropTypeBuilder {
        let next = @as(@This(), _);
        next.node.if_exists = true;
        return next;
    }

    fn toOperationNode(): OperationNode {
        return OperationNode.fromDropType(_.node);
    }

    fn compile(): CompiledQuery! {
        return try _.dialect.compile(_.allocator, _.toOperationNode());
    }
}

// ============================================================================
// SchemaModule (db.schema)
// ============================================================================

pub struct SchemaModule {
    allocator: std.mem.Allocator,
    dialect: Dialect,
    schema_prefix: string? = null,

    static fn create(allocator: std.mem.Allocator, dialect: Dialect): SchemaModule {
        return SchemaModule{
            allocator: allocator,
            dialect: dialect,
            schema_prefix: null,
        };
    }

    fn withSchema(schema_name: string): SchemaModule {
        let next = _.*;
        next.schema_prefix = schema_name;
        return next;
    }

    fn qualify(name: string): string! {
        if (sc := _.schema_prefix) {
            if (findByte(name, '.', 0) == null) {
                return try std.fmt.allocPrint(_.allocator, "{s}.{s}", .{ sc, name });
            }
        }
        return name;
    }

    fn createTable(table_name: string): CreateTableBuilder! {
        return CreateTableBuilder.create(_.allocator, _.dialect, try _.qualify(table_name));
    }

    fn alterTable(table_name: string): AlterTableBuilder! {
        return AlterTableBuilder.create(_.allocator, _.dialect, try _.qualify(table_name));
    }

    fn dropTable(table_name: string): DropTableBuilder! {
        return DropTableBuilder.create(_.allocator, _.dialect, try _.qualify(table_name));
    }

    fn createIndex(index_name: string): CreateIndexBuilder {
        return CreateIndexBuilder.create(_.allocator, _.dialect, index_name);
    }

    fn dropIndex(index_name: string): DropIndexBuilder! {
        return DropIndexBuilder.create(_.allocator, _.dialect, try _.qualify(index_name));
    }

    fn createSchema(schema_name: string): CreateSchemaBuilder {
        return CreateSchemaBuilder.create(_.allocator, _.dialect, schema_name);
    }

    fn dropSchema(schema_name: string): DropSchemaBuilder {
        return DropSchemaBuilder.create(_.allocator, _.dialect, schema_name);
    }

    fn createView(view_name: string): CreateViewBuilder! {
        return CreateViewBuilder.create(_.allocator, _.dialect, try _.qualify(view_name));
    }

    fn dropView(view_name: string): DropViewBuilder! {
        return DropViewBuilder.create(_.allocator, _.dialect, try _.qualify(view_name));
    }

    fn refreshMaterializedView(view_name: string): RefreshMaterializedViewBuilder! {
        return RefreshMaterializedViewBuilder.create(_.allocator, _.dialect, try _.qualify(view_name));
    }

    fn createType(type_name: string): CreateTypeBuilder! {
        return CreateTypeBuilder.create(_.allocator, _.dialect, try _.qualify(type_name));
    }

    fn dropType(type_name: string): DropTypeBuilder! {
        return DropTypeBuilder.create(_.allocator, _.dialect, try _.qualify(type_name));
    }
}
