// Unified OperationNode, OperationNodeVisitor, and OperationNodeTransformer for kysely.
// Enables full AST inspection, identifier/table/column extraction, structural validation,
// and immutable AST transformation (used by plugins such as CamelCasePlugin, WithSchemaPlugin,
// DeduplicateJoinsPlugin, HandleEmptyInListsPlugin, and SafeNullComparisonPlugin).

import { strEq, eqIgnoreCase } from "cap:ascii";
import {
    SqlValue,
    OperationNodeKind,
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
    CoreNode,
    CoreNodePtr,
    joinNodesEqual,
} from "./operation_nodes_core.cp";
import {
    CommonTableExpressionNameNode,
    CommonTableExpressionNode,
    WithNode,
    SetOperationNode,
    WhenNode,
    CaseNode,
    OverNode,
    AggregateFunctionNode,
    CastNode,
    CollateNode,
    JsonPathLegNode,
    JsonPathNode,
    JsonReferenceNode,
    UsingNode,
    ValuesNode,
    ColumnUpdateNode,
    OnConflictNode,
    OnDuplicateKeyNode,
    SelectQueryNode,
    InsertQueryNode,
    UpdateQueryNode,
    DeleteQueryNode,
    MergeWhenClause,
    MergeQueryNode,
    DmlNode,
} from "./operation_nodes_dml.cp";
import {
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
    DdlNode,
} from "./operation_nodes_ddl.cp";
const std = @import("std");

// ============================================================================
// Unified OperationNode
// ============================================================================

pub enum OperationNodeCategory {
    Core,
    Dml,
    Ddl,
}

pub struct OperationNode {
    category: OperationNodeCategory = .Core,
    kind: OperationNodeKind = .IdentifierNode,
    core: CoreNodePtr? = null,
    dml: DmlNode? = null,
    ddl: DdlNode? = null,

    static fn fromCore(node: CoreNodePtr): OperationNode {
        return OperationNode{
            category: .Core,
            kind: node.kind,
            core: node,
        };
    }

    static fn fromSelect(q: SelectQueryNode): OperationNode {
        return OperationNode{
            category: .Dml,
            kind: .SelectQueryNode,
            dml: DmlNode.fromSelect(q),
        };
    }

    static fn fromInsert(q: InsertQueryNode): OperationNode {
        return OperationNode{
            category: .Dml,
            kind: .InsertQueryNode,
            dml: DmlNode.fromInsert(q),
        };
    }

    static fn fromUpdate(q: UpdateQueryNode): OperationNode {
        return OperationNode{
            category: .Dml,
            kind: .UpdateQueryNode,
            dml: DmlNode.fromUpdate(q),
        };
    }

    static fn fromDelete(q: DeleteQueryNode): OperationNode {
        return OperationNode{
            category: .Dml,
            kind: .DeleteQueryNode,
            dml: DmlNode.fromDelete(q),
        };
    }

    static fn fromMerge(q: MergeQueryNode): OperationNode {
        return OperationNode{
            category: .Dml,
            kind: .MergeQueryNode,
            dml: DmlNode.fromMerge(q),
        };
    }

    static fn fromDml(d: DmlNode): OperationNode {
        return OperationNode{
            category: .Dml,
            kind: d.kind,
            dml: d,
        };
    }

    static fn fromDdl(d: DdlNode): OperationNode {
        return OperationNode{
            category: .Ddl,
            kind: d.kind,
            ddl: d,
        };
    }

    static fn fromCreateTable(n: CreateTableNode): OperationNode {
        return OperationNode.fromDdl(DdlNode.fromCreateTable(n));
    }

    static fn fromAlterTable(n: AlterTableNode): OperationNode {
        return OperationNode.fromDdl(DdlNode.fromAlterTable(n));
    }

    static fn fromDropTable(n: DropTableNode): OperationNode {
        return OperationNode.fromDdl(DdlNode.fromDropTable(n));
    }

    static fn fromCreateIndex(n: CreateIndexNode): OperationNode {
        return OperationNode.fromDdl(DdlNode.fromCreateIndex(n));
    }

    static fn fromDropIndex(n: DropIndexNode): OperationNode {
        return OperationNode.fromDdl(DdlNode.fromDropIndex(n));
    }

    static fn fromCreateSchema(n: CreateSchemaNode): OperationNode {
        return OperationNode.fromDdl(DdlNode.fromCreateSchema(n));
    }

    static fn fromDropSchema(n: DropSchemaNode): OperationNode {
        return OperationNode.fromDdl(DdlNode.fromDropSchema(n));
    }

    static fn fromCreateView(n: CreateViewNode): OperationNode {
        return OperationNode.fromDdl(DdlNode.fromCreateView(n));
    }

    static fn fromDropView(n: DropViewNode): OperationNode {
        return OperationNode.fromDdl(DdlNode.fromDropView(n));
    }

    static fn fromRefreshMaterializedView(n: RefreshMaterializedViewNode): OperationNode {
        return OperationNode.fromDdl(DdlNode.fromRefreshMaterializedView(n));
    }

    static fn fromCreateType(n: CreateTypeNode): OperationNode {
        return OperationNode.fromDdl(DdlNode.fromCreateType(n));
    }

    static fn fromDropType(n: DropTypeNode): OperationNode {
        return OperationNode.fromDdl(DdlNode.fromDropType(n));
    }

    fn isQuery(): bool {
        switch (_.kind) {
            .SelectQueryNode, .InsertQueryNode, .UpdateQueryNode, .DeleteQueryNode, .MergeQueryNode => return true,
            else => return false,
        }
    }

    fn isDdl(): bool {
        return _.category == .Ddl;
    }
}

// ============================================================================
// OperationNodeVisitor — Full AST Traversal & Inspection
// ============================================================================

pub struct VisitorStats {
    nodes_visited: usize = 0,
    identifier_count: usize = 0,
    table_count: usize = 0,
    column_count: usize = 0,
    value_count: usize = 0,
    join_count: usize = 0,
    raw_count: usize = 0,
    subquery_count: usize = 0,
}

pub struct OperationNodeVisitor {
    allocator: std.mem.Allocator,
    stats: VisitorStats = VisitorStats{},
    tables: std.ArrayListUnmanaged(string) = .empty,
    columns: std.ArrayListUnmanaged(string) = .empty,
    identifiers: std.ArrayListUnmanaged(string) = .empty,

    static fn init(allocator: std.mem.Allocator): OperationNodeVisitor {
        return OperationNodeVisitor{
            allocator: allocator,
        };
    }

    fn deinit(*_) {
        _.tables.deinit(_.allocator);
        _.columns.deinit(_.allocator);
        _.identifiers.deinit(_.allocator);
    }

    fn visitNode(*_, node: OperationNode)! {
        switch (node.category) {
            .Core => {
                if (c := node.core) try _.visitCoreNode(c);
            },
            .Dml => {
                if (d := node.dml) try _.visitDmlNode(d);
            },
            .Ddl => {
                if (d := node.ddl) try _.visitDdlNode(d);
            },
        }
    }

    fn visitIdentifier(*_, node: IdentifierNode)! {
        _.stats.nodes_visited += 1;
        _.stats.identifier_count += 1;
        try _.identifiers.append(_.allocator, node.name);
    }

    fn visitSchemableIdentifier(*_, node: SchemableIdentifierNode)! {
        _.stats.nodes_visited += 1;
        if (s := node.schema) try _.visitIdentifier(s);
        try _.visitIdentifier(node.name);
    }

    fn visitTable(*_, node: TableNode)! {
        _.stats.nodes_visited += 1;
        _.stats.table_count += 1;
        try _.tables.append(_.allocator, node.table.name.name);
        try _.visitSchemableIdentifier(node.table);
    }

    fn visitColumn(*_, node: ColumnNode)! {
        _.stats.nodes_visited += 1;
        _.stats.column_count += 1;
        try _.columns.append(_.allocator, node.column.name);
        try _.visitIdentifier(node.column);
    }

    fn visitReference(*_, node: ReferenceNode)! {
        _.stats.nodes_visited += 1;
        if (t := node.table) try _.visitTable(t);
        if (c := node.column) try _.visitColumn(c);
    }

    fn visitSelection(*_, node: SelectionNode)! {
        _.stats.nodes_visited += 1;
        try _.visitCoreNode(node.selection);
    }

    fn visitJoin(*_, node: JoinNode)! {
        _.stats.nodes_visited += 1;
        _.stats.join_count += 1;
        try _.visitCoreNode(node.table);
        if (o := node.on) {
            _.stats.nodes_visited += 1;
            try _.visitCoreNode(o.on);
        }
    }

    fn visitOrderBy(*_, node: OrderByNode)! {
        _.stats.nodes_visited += 1;
        let i: usize = 0;
        while (i < node.items.len) : (i += 1) {
            _.stats.nodes_visited += 1;
            try _.visitCoreNode(node.items[i].expr);
            if (col := node.items[i].collation) try _.visitIdentifier(col);
        }
    }

    fn visitGroupBy(*_, node: GroupByNode)! {
        _.stats.nodes_visited += 1;
        let i: usize = 0;
        while (i < node.items.len) : (i += 1) {
            _.stats.nodes_visited += 1;
            try _.visitCoreNode(node.items[i].group_by_expr);
        }
    }

    fn visitReturning(*_, node: ReturningNode)! {
        _.stats.nodes_visited += 1;
        let i: usize = 0;
        while (i < node.selections.len) : (i += 1) {
            try _.visitSelection(node.selections[i]);
        }
    }

    fn visitOutput(*_, node: OutputNode)! {
        _.stats.nodes_visited += 1;
        let i: usize = 0;
        while (i < node.selections.len) : (i += 1) {
            try _.visitSelection(node.selections[i]);
        }
    }

    fn visitCoreNode(*_, node: CoreNodePtr)! {
        _.stats.nodes_visited += 1;
        switch (node.kind) {
            .IdentifierNode => try _.visitIdentifier(node.identifier),
            .SchemableIdentifierNode => try _.visitSchemableIdentifier(node.schemable_identifier),
            .TableNode => try _.visitTable(node.table),
            .ColumnNode => try _.visitColumn(node.column),
            .ReferenceNode => try _.visitReference(node.reference),
            .AliasNode => {
                if (a := node.alias_node) {
                    try _.visitCoreNode(a.node);
                    try _.visitCoreNode(a.alias);
                }
            },
            .SelectionNode => {
                if (s := node.selection) try _.visitCoreNode(s.selection);
            },
            .SelectAllNode => {},
            .ValueNode => {
                _.stats.value_count += 1;
            },
            .ValueListNode => {
                let i: usize = 0;
                while (i < node.value_list.values.len) : (i += 1) {
                    try _.visitCoreNode(node.value_list.values[i]);
                }
            },
            .PrimitiveValueListNode => {
                _.stats.value_count += node.primitive_value_list.values.len;
            },
            .RawNode => {
                _.stats.raw_count += 1;
                let i: usize = 0;
                while (i < node.raw_node.parameters.len) : (i += 1) {
                    try _.visitCoreNode(node.raw_node.parameters[i]);
                }
            },
            .OperatorNode => {},
            .UnaryOperationNode => {
                if (u := node.unary_op) {
                    try _.visitCoreNode(u.operator);
                    try _.visitCoreNode(u.operand);
                }
            },
            .BinaryOperationNode => {
                if (b := node.binary_op) {
                    try _.visitCoreNode(b.left_operand);
                    try _.visitCoreNode(b.operator);
                    try _.visitCoreNode(b.right_operand);
                }
            },
            .ParensNode => {
                if (p := node.parens) try _.visitCoreNode(p.node);
            },
            .AndNode => {
                if (a := node.and_node) {
                    try _.visitCoreNode(a.left);
                    try _.visitCoreNode(a.right);
                }
            },
            .OrNode => {
                if (o := node.or_node) {
                    try _.visitCoreNode(o.left);
                    try _.visitCoreNode(o.right);
                }
            },
            .WhereNode => {
                if (w := node.where_node) try _.visitCoreNode(w.where);
            },
            .HavingNode => {
                if (h := node.having_node) try _.visitCoreNode(h.having);
            },
            .FromNode => {
                let i: usize = 0;
                while (i < node.from_node.froms.len) : (i += 1) {
                    try _.visitCoreNode(node.from_node.froms[i]);
                }
            },
            .JoinNode => {
                if (j := node.join_node) try _.visitJoin(j);
            },
            .OnNode => {
                if (o := node.on_node) try _.visitCoreNode(o.on);
            },
            .OrderByNode => try _.visitOrderBy(node.order_by),
            .GroupByNode => try _.visitGroupBy(node.group_by),
            .LimitNode => {
                if (l := node.limit_node) try _.visitCoreNode(l.limit);
            },
            .OffsetNode => {
                if (o := node.offset_node) try _.visitCoreNode(o.offset);
            },
            .FetchNode => {
                if (f := node.fetch_node) try _.visitCoreNode(f.row_count);
            },
            .DistinctOnNode => {
                let i: usize = 0;
                while (i < node.distinct_on.selections.len) : (i += 1) {
                    try _.visitCoreNode(node.distinct_on.selections[i]);
                }
            },
            .ReturningNode => try _.visitReturning(node.returning_node),
            .OutputNode => try _.visitOutput(node.output_node),
            .SubqueryNode => {
                _.stats.subquery_count += 1;
            },
            else => {},
        }
    }

    fn visitWith(*_, node: WithNode)! {
        _.stats.nodes_visited += 1;
        let i: usize = 0;
        while (i < node.expressions.len) : (i += 1) {
            _.stats.nodes_visited += 1;
            try _.visitTable(node.expressions[i].name.table);
            if (cols := node.expressions[i].name.columns) {
                let j: usize = 0;
                while (j < cols.len) : (j += 1) {
                    try _.visitColumn(cols[j]);
                }
            }
            try _.visitCoreNode(node.expressions[i].expression);
        }
    }

    fn visitSelectQuery(*_, q: SelectQueryNode)! {
        _.stats.nodes_visited += 1;
        if (w := q.with_node) try _.visitWith(w);
        if (d := q.distinct_on) {
            let i: usize = 0;
            while (i < d.selections.len) : (i += 1) {
                try _.visitCoreNode(d.selections[i]);
            }
        }
        let s_idx: usize = 0;
        while (s_idx < q.selections.len) : (s_idx += 1) {
            try _.visitSelection(q.selections[s_idx]);
        }
        if (f := q.from) {
            let i: usize = 0;
            while (i < f.froms.len) : (i += 1) {
                try _.visitCoreNode(f.froms[i]);
            }
        }
        let j_idx: usize = 0;
        while (j_idx < q.joins.len) : (j_idx += 1) {
            try _.visitJoin(q.joins[j_idx]);
        }
        if (wh := q.where) try _.visitCoreNode(wh.where);
        if (gb := q.group_by) try _.visitGroupBy(gb);
        if (hv := q.having) try _.visitCoreNode(hv.having);
        if (ob := q.order_by) try _.visitOrderBy(ob);
        if (lim := q.limit) try _.visitCoreNode(lim.limit);
        if (off := q.offset) try _.visitCoreNode(off.offset);
        if (ft := q.fetch) try _.visitCoreNode(ft.row_count);
        let so_idx: usize = 0;
        while (so_idx < q.set_operations.len) : (so_idx += 1) {
            try _.visitCoreNode(q.set_operations[so_idx].expression);
        }
    }

    fn visitInsertQuery(*_, q: InsertQueryNode)! {
        _.stats.nodes_visited += 1;
        if (w := q.with_node) try _.visitWith(w);
        if (t := q.into) try _.visitTable(t);
        let i: usize = 0;
        while (i < q.columns.len) : (i += 1) {
            try _.visitColumn(q.columns[i]);
        }
        if (v := q.values) try _.visitCoreNode(v);
        if (vn := q.values_node) {
            let r: usize = 0;
            while (r < vn.rows.len) : (r += 1) {
                try _.visitCoreNode(vn.rows[r]);
            }
        }
        if (oc := q.on_conflict) {
            if (cols := oc.columns) {
                let c: usize = 0;
                while (c < cols.len) : (c += 1) {
                    try _.visitColumn(cols[c]);
                }
            }
            if (upds := oc.updates) {
                let u: usize = 0;
                while (u < upds.len) : (u += 1) {
                    try _.visitCoreNode(upds[u].column);
                    try _.visitCoreNode(upds[u].value);
                }
            }
        }
        if (od := q.on_duplicate_key) {
            let u: usize = 0;
            while (u < od.updates.len) : (u += 1) {
                try _.visitCoreNode(od.updates[u].column);
                try _.visitCoreNode(od.updates[u].value);
            }
        }
        if (ret := q.returning) try _.visitReturning(ret);
        if (out := q.output) try _.visitOutput(out);
    }

    fn visitUpdateQuery(*_, q: UpdateQueryNode)! {
        _.stats.nodes_visited += 1;
        if (w := q.with_node) try _.visitWith(w);
        if (t := q.table) try _.visitCoreNode(t);
        let u: usize = 0;
        while (u < q.updates.len) : (u += 1) {
            try _.visitCoreNode(q.updates[u].column);
            try _.visitCoreNode(q.updates[u].value);
        }
        if (f := q.from) {
            let i: usize = 0;
            while (i < f.froms.len) : (i += 1) {
                try _.visitCoreNode(f.froms[i]);
            }
        }
        let j: usize = 0;
        while (j < q.joins.len) : (j += 1) {
            try _.visitJoin(q.joins[j]);
        }
        if (wh := q.where) try _.visitCoreNode(wh.where);
        if (ob := q.order_by) try _.visitOrderBy(ob);
        if (lim := q.limit) try _.visitCoreNode(lim.limit);
        if (ret := q.returning) try _.visitReturning(ret);
        if (out := q.output) try _.visitOutput(out);
    }

    fn visitDeleteQuery(*_, q: DeleteQueryNode)! {
        _.stats.nodes_visited += 1;
        if (w := q.with_node) try _.visitWith(w);
        let i: usize = 0;
        while (i < q.from.froms.len) : (i += 1) {
            try _.visitCoreNode(q.from.froms[i]);
        }
        if (u := q.using) {
            let k: usize = 0;
            while (k < u.tables.len) : (k += 1) {
                try _.visitCoreNode(u.tables[k]);
            }
        }
        let j: usize = 0;
        while (j < q.joins.len) : (j += 1) {
            try _.visitJoin(q.joins[j]);
        }
        if (wh := q.where) try _.visitCoreNode(wh.where);
        if (ob := q.order_by) try _.visitOrderBy(ob);
        if (lim := q.limit) try _.visitCoreNode(lim.limit);
        if (ret := q.returning) try _.visitReturning(ret);
        if (out := q.output) try _.visitOutput(out);
    }

    fn visitMergeQuery(*_, q: MergeQueryNode)! {
        _.stats.nodes_visited += 1;
        if (w := q.with_node) try _.visitWith(w);
        try _.visitCoreNode(q.into);
        if (u := q.using) try _.visitJoin(u);
        let i: usize = 0;
        while (i < q.whens.len) : (i += 1) {
            if (cond := q.whens[i].condition) try _.visitCoreNode(cond);
            let u_idx: usize = 0;
            while (u_idx < q.whens[i].updates.len) : (u_idx += 1) {
                try _.visitCoreNode(q.whens[i].updates[u_idx].column);
                try _.visitCoreNode(q.whens[i].updates[u_idx].value);
            }
        }
        if (ret := q.returning) try _.visitReturning(ret);
    }

    fn visitDmlNode(*_, d: DmlNode)! {
        switch (d.kind) {
            .SelectQueryNode => {
                if (q := d.select_query) try _.visitSelectQuery(q);
            },
            .InsertQueryNode => {
                if (q := d.insert_query) try _.visitInsertQuery(q);
            },
            .UpdateQueryNode => {
                if (q := d.update_query) try _.visitUpdateQuery(q);
            },
            .DeleteQueryNode => {
                if (q := d.delete_query) try _.visitDeleteQuery(q);
            },
            .MergeQueryNode => {
                if (q := d.merge_query) try _.visitMergeQuery(q);
            },
            else => {
                _.stats.nodes_visited += 1;
            },
        }
    }

    fn visitDdlNode(*_, d: DdlNode)! {
        _.stats.nodes_visited += 1;
        switch (d.kind) {
            .CreateTableNode => {
                if (ct := d.create_table) {
                    try _.visitTable(ct.table);
                    let i: usize = 0;
                    while (i < ct.columns.len) : (i += 1) {
                        try _.visitColumn(ct.columns[i].column);
                    }
                }
            },
            .AlterTableNode => {
                if (at := d.alter_table) {
                    try _.visitTable(at.table);
                    if (rt := at.rename_to) try _.visitTable(rt);
                }
            },
            .DropTableNode => {
                if (dt := d.drop_table) try _.visitTable(dt.table);
            },
            .CreateIndexNode => {
                if (ci := d.create_index) {
                    try _.visitIdentifier(ci.name);
                    if (t := ci.table) try _.visitTable(t);
                }
            },
            .DropIndexNode => {
                if (di := d.drop_index) {
                    try _.visitSchemableIdentifier(di.name);
                    if (t := di.table) try _.visitTable(t);
                }
            },
            .CreateSchemaNode => {
                if (cs := d.create_schema) try _.visitIdentifier(cs.schema);
            },
            .DropSchemaNode => {
                if (ds := d.drop_schema) try _.visitIdentifier(ds.schema);
            },
            .CreateViewNode => {
                if (cv := d.create_view) try _.visitSchemableIdentifier(cv.name);
            },
            .DropViewNode => {
                if (dv := d.drop_view) try _.visitSchemableIdentifier(dv.name);
            },
            .RefreshMaterializedViewNode => {
                if (rv := d.refresh_materialized_view) try _.visitSchemableIdentifier(rv.name);
            },
            .CreateTypeNode => {
                if (ct := d.create_type) try _.visitSchemableIdentifier(ct.name);
            },
            .DropTypeNode => {
                if (dt := d.drop_type) try _.visitSchemableIdentifier(dt.name);
            },
            else => {},
        }
    }
}

// ============================================================================
// OperationNodeTransformer — Immutable Recursive AST Transformer
// ============================================================================

pub type IdentifierTransformFn = *const fn(std.mem.Allocator, string) anyerror!string;

pub enum EmptyInListStrategy {
    None,
    ReplaceWithAlwaysFalse,
    PushNull,
}

pub struct OperationNodeTransformer {
    allocator: std.mem.Allocator,
    transform_identifier_fn: IdentifierTransformFn? = null,
    default_schema: string? = null,
    deduplicate_joins: bool = false,
    empty_in_list_strategy: EmptyInListStrategy = .None,
    safe_null_comparison: bool = false,

    static fn init(allocator: std.mem.Allocator): OperationNodeTransformer {
        return OperationNodeTransformer{ allocator: allocator };
    }

    fn transformIdentifier(node: IdentifierNode): IdentifierNode! {
        if (f := _.transform_identifier_fn) {
            const next_name = try f(_.allocator, node.name);
            return IdentifierNode.create(next_name);
        }
        return try node.clone(_.allocator);
    }

    fn transformSchemableIdentifier(node: SchemableIdentifierNode): SchemableIdentifierNode! {
        let schema_opt: IdentifierNode? = null;
        if (s := node.schema) {
            schema_opt = try _.transformIdentifier(s);
        } else if (def_s := _.default_schema) {
            schema_opt = IdentifierNode.create(try unsafe { _.allocator.dupe(u8, def_s) });
        }
        return SchemableIdentifierNode{
            schema: schema_opt,
            name: try _.transformIdentifier(node.name),
        };
    }

    fn transformTable(node: TableNode): TableNode! {
        return TableNode{ table: try _.transformSchemableIdentifier(node.table) };
    }

    fn transformColumn(node: ColumnNode): ColumnNode! {
        return ColumnNode{ column: try _.transformIdentifier(node.column) };
    }

    fn transformReference(node: ReferenceNode): ReferenceNode! {
        return ReferenceNode{
            table: if (t := node.table) try _.transformTable(t) else null,
            column: if (c := node.column) try _.transformColumn(c) else null,
            is_select_all: node.is_select_all,
        };
    }

    fn transformSelection(node: SelectionNode): SelectionNode! {
        return SelectionNode.create(try _.transformCoreNode(node.selection));
    }

    fn transformJoin(node: JoinNode): JoinNode! {
        return JoinNode{
            join_type: node.join_type,
            table: try _.transformCoreNode(node.table),
            on: if (o := node.on) OnNode.create(try _.transformCoreNode(o.on)) else null,
        };
    }

    fn transformJoinSlice(joins: []const JoinNode): ([]const JoinNode)! {
        let out: std.ArrayListUnmanaged(JoinNode) = .empty;
        let i: usize = 0;
        while (i < joins.len) : (i += 1) {
            const transformed = try _.transformJoin(joins[i]);
            if (_.deduplicate_joins) {
                let dup = false;
                let j: usize = 0;
                while (j < out.items.len) : (j += 1) {
                    if (joinNodesEqual(out.items[j], transformed)) {
                        dup = true;
                        break;
                    }
                }
                if (dup) continue;
            }
            try out.append(_.allocator, transformed);
        }
        return try out.toOwnedSlice(_.allocator);
    }

    fn transformOrderBy(node: OrderByNode): OrderByNode! {
        let out = try unsafe { _.allocator.alloc(OrderByItemNode, node.items.len) };
        let i: usize = 0;
        while (i < node.items.len) : (i += 1) {
            out[i] = OrderByItemNode{
                expr: try _.transformCoreNode(node.items[i].expr),
                direction: node.items[i].direction,
                nulls: node.items[i].nulls,
                collation: if (c := node.items[i].collation) try _.transformIdentifier(c) else null,
            };
        }
        return OrderByNode.create(out);
    }

    fn transformGroupBy(node: GroupByNode): GroupByNode! {
        let out = try unsafe { _.allocator.alloc(GroupByItemNode, node.items.len) };
        let i: usize = 0;
        while (i < node.items.len) : (i += 1) {
            out[i] = GroupByItemNode.create(try _.transformCoreNode(node.items[i].group_by_expr));
        }
        return GroupByNode.create(out);
    }

    fn transformReturning(node: ReturningNode): ReturningNode! {
        let out = try unsafe { _.allocator.alloc(SelectionNode, node.selections.len) };
        let i: usize = 0;
        while (i < node.selections.len) : (i += 1) {
            out[i] = try _.transformSelection(node.selections[i]);
        }
        return ReturningNode.create(out);
    }

    fn transformOutput(node: OutputNode): OutputNode! {
        let out = try unsafe { _.allocator.alloc(SelectionNode, node.selections.len) };
        let i: usize = 0;
        while (i < node.selections.len) : (i += 1) {
            out[i] = try _.transformSelection(node.selections[i]);
        }
        return OutputNode.create(out);
    }

    fn transformBinaryOp(b: BinaryOperationNode): CoreNodePtr! {
        const left = try _.transformCoreNode(b.left_operand);
        const op_node = try _.transformCoreNode(b.operator);
        const right = try _.transformCoreNode(b.right_operand);

        // SafeNullComparisonPlugin: transform `x = null` -> `x is null`, `x != null` -> `x is not null`
        if (_.safe_null_comparison && op_node.kind == .OperatorNode && right.kind == .ValueNode && right.value_node.value.isNull()) {
            const op_s = op_node.operator_node.operator;
            if (strEq(op_s, "=")) {
                return try CoreNode.allocBinaryOp(_.allocator, left, "is", right);
            }
            if (strEq(op_s, "!=") || strEq(op_s, "<>")) {
                return try CoreNode.allocBinaryOp(_.allocator, left, "is not", right);
            }
        }

        // HandleEmptyInListsPlugin: transform `col in ()` / `col not in ()`
        if (_.empty_in_list_strategy != .None && op_node.kind == .OperatorNode) {
            const op_s = op_node.operator_node.operator;
            const is_in = eqIgnoreCase(op_s, "in");
            const is_not_in = eqIgnoreCase(op_s, "not in");
            if (is_in || is_not_in) {
                const is_empty_list = (right.kind == .PrimitiveValueListNode && right.primitive_value_list.values.len == 0) ||
                    (right.kind == .ValueListNode && right.value_list.values.len == 0);
                if (is_empty_list) {
                    if (_.empty_in_list_strategy == .ReplaceWithAlwaysFalse) {
                        const lhs_lit = try CoreNode.allocImmediateValue(_.allocator, SqlValue.fromInt(1));
                        const rhs_lit = try CoreNode.allocImmediateValue(_.allocator, SqlValue.fromInt(if (is_not_in) 1 else 0));
                        return try CoreNode.allocBinaryOp(_.allocator, lhs_lit, "=", rhs_lit);
                    } else if (_.empty_in_list_strategy == .PushNull) {
                        let null_arr = try unsafe { _.allocator.alloc(SqlValue, 1) };
                        null_arr[0] = SqlValue.nil();
                        const new_right = try CoreNode.allocPrimitiveValueList(_.allocator, null_arr);
                        return try CoreNode.allocBinaryOpNode(_.allocator, left, op_node, new_right);
                    }
                }
            }
        }

        return try CoreNode.allocBinaryOpNode(_.allocator, left, op_node, right);
    }

    fn transformCoreNode(node: CoreNodePtr): CoreNodePtr! {
        switch (node.kind) {
            .IdentifierNode => {
                const id = try _.transformIdentifier(node.identifier);
                return try CoreNode.allocIdentifier(_.allocator, id.name);
            },
            .SchemableIdentifierNode => {
                const sid = try _.transformSchemableIdentifier(node.schemable_identifier);
                return try CoreNode.allocSchemableIdentifier(_.allocator, sid);
            },
            .TableNode => {
                const tbl = try _.transformTable(node.table);
                return try CoreNode.allocTable(_.allocator, tbl);
            },
            .ColumnNode => {
                const col = try _.transformColumn(node.column);
                return try CoreNode.allocColumn(_.allocator, col);
            },
            .ReferenceNode => {
                const ref_n = try _.transformReference(node.reference);
                return try CoreNode.allocReference(_.allocator, ref_n);
            },
            .AliasNode => {
                if (a := node.alias_node) {
                    const inner = try _.transformCoreNode(a.node);
                    const al = try _.transformCoreNode(a.alias);
                    return try CoreNode.allocAliasNode(_.allocator, inner, al);
                }
                return try node.clone(_.allocator);
            },
            .SelectionNode => {
                if (s := node.selection) {
                    return try CoreNode.allocSelection(_.allocator, try _.transformCoreNode(s.selection));
                }
                return try node.clone(_.allocator);
            },
            .ValueListNode => {
                let vals = try unsafe { _.allocator.alloc(CoreNodePtr, node.value_list.values.len) };
                let i: usize = 0;
                while (i < node.value_list.values.len) : (i += 1) {
                    vals[i] = try _.transformCoreNode(node.value_list.values[i]);
                }
                return try CoreNode.allocValueList(_.allocator, vals);
            },
            .RawNode => {
                let params = try unsafe { _.allocator.alloc(CoreNodePtr, node.raw_node.parameters.len) };
                let i: usize = 0;
                while (i < node.raw_node.parameters.len) : (i += 1) {
                    params[i] = try _.transformCoreNode(node.raw_node.parameters[i]);
                }
                return try CoreNode.allocRaw(_.allocator, node.raw_node.sql_fragments, params);
            },
            .UnaryOperationNode => {
                if (u := node.unary_op) {
                    let p = try unsafe { _.allocator.create(CoreNode) };
                    p.* = CoreNode{
                        kind: .UnaryOperationNode,
                        unary_op: UnaryOperationNode.create(
                            try _.transformCoreNode(u.operator),
                            try _.transformCoreNode(u.operand),
                        ),
                    };
                    return p;
                }
                return try node.clone(_.allocator);
            },
            .BinaryOperationNode => {
                if (b := node.binary_op) {
                    return try _.transformBinaryOp(b);
                }
                return try node.clone(_.allocator);
            },
            .ParensNode => {
                if (p := node.parens) {
                    return try CoreNode.allocParens(_.allocator, try _.transformCoreNode(p.node));
                }
                return try node.clone(_.allocator);
            },
            .AndNode => {
                if (a := node.and_node) {
                    return try CoreNode.allocAnd(
                        _.allocator,
                        try _.transformCoreNode(a.left),
                        try _.transformCoreNode(a.right),
                    );
                }
                return try node.clone(_.allocator);
            },
            .OrNode => {
                if (o := node.or_node) {
                    return try CoreNode.allocOr(
                        _.allocator,
                        try _.transformCoreNode(o.left),
                        try _.transformCoreNode(o.right),
                    );
                }
                return try node.clone(_.allocator);
            },
            .WhereNode => {
                if (w := node.where_node) {
                    return try CoreNode.allocWhere(_.allocator, try _.transformCoreNode(w.where));
                }
                return try node.clone(_.allocator);
            },
            .HavingNode => {
                if (h := node.having_node) {
                    return try CoreNode.allocHaving(_.allocator, try _.transformCoreNode(h.having));
                }
                return try node.clone(_.allocator);
            },
            else => return try node.clone(_.allocator),
        }
    }

    fn transformWith(w: WithNode): WithNode! {
        let out = try unsafe { _.allocator.alloc(CommonTableExpressionNode, w.expressions.len) };
        let i: usize = 0;
        while (i < w.expressions.len) : (i += 1) {
            let cols: ([]const ColumnNode)? = null;
            if (cs := w.expressions[i].name.columns) {
                let c_out = try unsafe { _.allocator.alloc(ColumnNode, cs.len) };
                let j: usize = 0;
                while (j < cs.len) : (j += 1) {
                    c_out[j] = try _.transformColumn(cs[j]);
                }
                cols = c_out;
            }
            out[i] = CommonTableExpressionNode{
                name: CommonTableExpressionNameNode{
                    table: TableNode{ table: SchemableIdentifierNode{ schema: null, name: try _.transformIdentifier(w.expressions[i].name.table.table.name) } },
                    columns: cols,
                },
                expression: try _.transformCoreNode(w.expressions[i].expression),
                materialized: w.expressions[i].materialized,
            };
        }
        return WithNode.create(out, w.recursive);
    }

    fn transformSelectQuery(q: SelectQueryNode): SelectQueryNode! {
        let from_opt: FromNode? = null;
        if (f := q.from) {
            let froms = try unsafe { _.allocator.alloc(CoreNodePtr, f.froms.len) };
            let i: usize = 0;
            while (i < f.froms.len) : (i += 1) {
                froms[i] = try _.transformCoreNode(f.froms[i]);
            }
            from_opt = FromNode.create(froms);
        }
        let sels = try unsafe { _.allocator.alloc(SelectionNode, q.selections.len) };
        let s_idx: usize = 0;
        while (s_idx < q.selections.len) : (s_idx += 1) {
            sels[s_idx] = try _.transformSelection(q.selections[s_idx]);
        }
        let distinct_opt: DistinctOnNode? = null;
        if (d := q.distinct_on) {
            let ds = try unsafe { _.allocator.alloc(CoreNodePtr, d.selections.len) };
            let i: usize = 0;
            while (i < d.selections.len) : (i += 1) {
                ds[i] = try _.transformCoreNode(d.selections[i]);
            }
            distinct_opt = DistinctOnNode.create(ds);
        }
        let set_ops = try unsafe { _.allocator.alloc(SetOperationNode, q.set_operations.len) };
        let so_idx: usize = 0;
        while (so_idx < q.set_operations.len) : (so_idx += 1) {
            set_ops[so_idx] = SetOperationNode.create(
                q.set_operations[so_idx].operator,
                try _.transformCoreNode(q.set_operations[so_idx].expression),
                q.set_operations[so_idx].all,
            );
        }
        return SelectQueryNode{
            from: from_opt,
            selections: sels,
            distinct_on: distinct_opt,
            joins: try _.transformJoinSlice(q.joins),
            group_by: if (gb := q.group_by) try _.transformGroupBy(gb) else null,
            order_by: if (ob := q.order_by) try _.transformOrderBy(ob) else null,
            where: if (wh := q.where) WhereNode.create(try _.transformCoreNode(wh.where)) else null,
            front_modifiers: try unsafe { _.allocator.dupe(SelectModifierNode, q.front_modifiers) },
            end_modifiers: try unsafe { _.allocator.dupe(SelectModifierNode, q.end_modifiers) },
            limit: if (lim := q.limit) LimitNode.create(try _.transformCoreNode(lim.limit)) else null,
            offset: if (off := q.offset) OffsetNode.create(try _.transformCoreNode(off.offset)) else null,
            with_node: if (w := q.with_node) try _.transformWith(w) else null,
            having: if (hv := q.having) HavingNode.create(try _.transformCoreNode(hv.having)) else null,
            explain: q.explain,
            set_operations: set_ops,
            top: q.top,
            fetch: if (ft := q.fetch) FetchNode.create(try _.transformCoreNode(ft.row_count), ft.modifier) else null,
        };
    }

    fn transformColumnUpdateSlice(upds: []const ColumnUpdateNode): ([]const ColumnUpdateNode)! {
        let out = try unsafe { _.allocator.alloc(ColumnUpdateNode, upds.len) };
        let i: usize = 0;
        while (i < upds.len) : (i += 1) {
            out[i] = ColumnUpdateNode.create(
                try _.transformCoreNode(upds[i].column),
                try _.transformCoreNode(upds[i].value),
            );
        }
        return out;
    }

    fn transformInsertQuery(q: InsertQueryNode): InsertQueryNode! {
        let cols = try unsafe { _.allocator.alloc(ColumnNode, q.columns.len) };
        let i: usize = 0;
        while (i < q.columns.len) : (i += 1) {
            cols[i] = try _.transformColumn(q.columns[i]);
        }
        let vn_opt: ValuesNode? = null;
        if (vn := q.values_node) {
            let rows = try unsafe { _.allocator.alloc(CoreNodePtr, vn.rows.len) };
            let r: usize = 0;
            while (r < vn.rows.len) : (r += 1) {
                rows[r] = try _.transformCoreNode(vn.rows[r]);
            }
            vn_opt = ValuesNode.create(rows);
        }
        let oc_opt: OnConflictNode? = null;
        if (oc := q.on_conflict) {
            let oc_cols: ([]const ColumnNode)? = null;
            if (cs := oc.columns) {
                let c_out = try unsafe { _.allocator.alloc(ColumnNode, cs.len) };
                let c: usize = 0;
                while (c < cs.len) : (c += 1) {
                    c_out[c] = try _.transformColumn(cs[c]);
                }
                oc_cols = c_out;
            }
            oc_opt = OnConflictNode{
                columns: oc_cols,
                constraint: if (cn := oc.constraint) try _.transformIdentifier(cn) else null,
                index_expression: if (ie := oc.index_expression) try _.transformCoreNode(ie) else null,
                index_where: if (iw := oc.index_where) WhereNode.create(try _.transformCoreNode(iw.where)) else null,
                updates: if (us := oc.updates) try _.transformColumnUpdateSlice(us) else null,
                update_where: if (uw := oc.update_where) WhereNode.create(try _.transformCoreNode(uw.where)) else null,
                do_nothing: oc.do_nothing,
            };
        }
        return InsertQueryNode{
            into: if (t := q.into) try _.transformTable(t) else null,
            columns: cols,
            values: if (v := q.values) try _.transformCoreNode(v) else null,
            values_node: vn_opt,
            default_values: q.default_values,
            returning: if (r := q.returning) try _.transformReturning(r) else null,
            output: if (o := q.output) try _.transformOutput(o) else null,
            on_conflict: oc_opt,
            on_duplicate_key: if (od := q.on_duplicate_key) OnDuplicateKeyNode.create(try _.transformColumnUpdateSlice(od.updates)) else null,
            with_node: if (w := q.with_node) try _.transformWith(w) else null,
            ignore: q.ignore,
            replace: q.replace,
            or_ignore: q.or_ignore,
            or_replace: q.or_replace,
            explain: q.explain,
            top: q.top,
            end_modifiers: try unsafe { _.allocator.dupe(RawNode, q.end_modifiers) },
        };
    }

    fn transformUpdateQuery(q: UpdateQueryNode): UpdateQueryNode! {
        let from_opt: FromNode? = null;
        if (f := q.from) {
            let froms = try unsafe { _.allocator.alloc(CoreNodePtr, f.froms.len) };
            let i: usize = 0;
            while (i < f.froms.len) : (i += 1) {
                froms[i] = try _.transformCoreNode(f.froms[i]);
            }
            from_opt = FromNode.create(froms);
        }
        return UpdateQueryNode{
            table: if (t := q.table) try _.transformCoreNode(t) else null,
            from: from_opt,
            joins: try _.transformJoinSlice(q.joins),
            where: if (w := q.where) WhereNode.create(try _.transformCoreNode(w.where)) else null,
            updates: try _.transformColumnUpdateSlice(q.updates),
            returning: if (r := q.returning) try _.transformReturning(r) else null,
            output: if (o := q.output) try _.transformOutput(o) else null,
            with_node: if (wn := q.with_node) try _.transformWith(wn) else null,
            explain: q.explain,
            order_by: if (ob := q.order_by) try _.transformOrderBy(ob) else null,
            limit: if (l := q.limit) LimitNode.create(try _.transformCoreNode(l.limit)) else null,
            top: q.top,
            end_modifiers: try unsafe { _.allocator.dupe(RawNode, q.end_modifiers) },
        };
    }

    fn transformDeleteQuery(q: DeleteQueryNode): DeleteQueryNode! {
        let froms = try unsafe { _.allocator.alloc(CoreNodePtr, q.from.froms.len) };
        let i: usize = 0;
        while (i < q.from.froms.len) : (i += 1) {
            froms[i] = try _.transformCoreNode(q.from.froms[i]);
        }
        let using_opt: UsingNode? = null;
        if (u := q.using) {
            let tbls = try unsafe { _.allocator.alloc(CoreNodePtr, u.tables.len) };
            let k: usize = 0;
            while (k < u.tables.len) : (k += 1) {
                tbls[k] = try _.transformCoreNode(u.tables[k]);
            }
            using_opt = UsingNode.create(tbls);
        }
        return DeleteQueryNode{
            from: FromNode.create(froms),
            using: using_opt,
            joins: try _.transformJoinSlice(q.joins),
            where: if (w := q.where) WhereNode.create(try _.transformCoreNode(w.where)) else null,
            returning: if (r := q.returning) try _.transformReturning(r) else null,
            output: if (o := q.output) try _.transformOutput(o) else null,
            with_node: if (wn := q.with_node) try _.transformWith(wn) else null,
            explain: q.explain,
            order_by: if (ob := q.order_by) try _.transformOrderBy(ob) else null,
            limit: if (l := q.limit) LimitNode.create(try _.transformCoreNode(l.limit)) else null,
            top: q.top,
            end_modifiers: try unsafe { _.allocator.dupe(RawNode, q.end_modifiers) },
        };
    }

    fn transformCreateTable(ct: CreateTableNode): CreateTableNode! {
        let cols = try unsafe { _.allocator.alloc(ColumnDefinitionNode, ct.columns.len) };
        let i: usize = 0;
        while (i < ct.columns.len) : (i += 1) {
            let col = try ct.columns[i].clone(_.allocator);
            col.column = try _.transformColumn(col.column);
            if (ref_n := col.references) {
                let r_cols = try unsafe { _.allocator.alloc(ColumnNode, ref_n.columns.len) };
                let j: usize = 0;
                while (j < ref_n.columns.len) : (j += 1) {
                    r_cols[j] = try _.transformColumn(ref_n.columns[j]);
                }
                col.references = ReferencesNode{
                    table: try _.transformTable(ref_n.table),
                    columns: r_cols,
                    on_delete: ref_n.on_delete,
                    on_update: ref_n.on_update,
                };
            }
            cols[i] = col;
        }
        return CreateTableNode{
            table: try _.transformTable(ct.table),
            columns: cols,
            constraints: ct.constraints,
            temporary: ct.temporary,
            if_not_exists: ct.if_not_exists,
            on_commit: ct.on_commit,
            front_modifiers: ct.front_modifiers,
            end_modifiers: ct.end_modifiers,
            select_query_sql: ct.select_query_sql,
        };
    }

    fn transformDdlNode(d: DdlNode): DdlNode! {
        switch (d.kind) {
            .CreateTableNode => {
                if (ct := d.create_table) return DdlNode.fromCreateTable(try _.transformCreateTable(ct));
            },
            .AlterTableNode => {
                if (at := d.alter_table) {
                    let next = try at.clone(_.allocator);
                    next.table = try _.transformTable(at.table);
                    if (rt := at.rename_to) next.rename_to = try _.transformTable(rt);
                    return DdlNode.fromAlterTable(next);
                }
            },
            .DropTableNode => {
                if (dt := d.drop_table) {
                    let next = try dt.clone(_.allocator);
                    next.table = try _.transformTable(dt.table);
                    return DdlNode.fromDropTable(next);
                }
            },
            .CreateIndexNode => {
                if (ci := d.create_index) {
                    let next = try ci.clone(_.allocator);
                    if (t := ci.table) next.table = try _.transformTable(t);
                    return DdlNode.fromCreateIndex(next);
                }
            },
            .DropIndexNode => {
                if (di := d.drop_index) {
                    let next = try di.clone(_.allocator);
                    next.name = try _.transformSchemableIdentifier(di.name);
                    if (t := di.table) next.table = try _.transformTable(t);
                    return DdlNode.fromDropIndex(next);
                }
            },
            else => {},
        }
        return d;
    }

    fn transformOperationNode(node: OperationNode): OperationNode! {
        switch (node.category) {
            .Core => {
                if (c := node.core) return OperationNode.fromCore(try _.transformCoreNode(c));
                return node;
            },
            .Dml => {
                if (d := node.dml) {
                    switch (d.kind) {
                        .SelectQueryNode => {
                            if (q := d.select_query) return OperationNode.fromSelect(try _.transformSelectQuery(q));
                        },
                        .InsertQueryNode => {
                            if (q := d.insert_query) return OperationNode.fromInsert(try _.transformInsertQuery(q));
                        },
                        .UpdateQueryNode => {
                            if (q := d.update_query) return OperationNode.fromUpdate(try _.transformUpdateQuery(q));
                        },
                        .DeleteQueryNode => {
                            if (q := d.delete_query) return OperationNode.fromDelete(try _.transformDeleteQuery(q));
                        },
                        else => return node,
                    }
                }
                return node;
            },
            .Ddl => {
                if (d := node.ddl) return OperationNode.fromDdl(try _.transformDdlNode(d));
                return node;
            },
        }
    }
}
