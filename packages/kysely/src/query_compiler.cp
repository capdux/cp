// SQL Query Compiler for kysely.
// Implements QueryId, CompiledQuery, QueryCompilerConfig, and DefaultQueryCompiler,
// compiling all Kysely AST operation nodes (SELECT, INSERT, UPDATE, DELETE, MERGE,
// CTE, UNION/INTERSECT/EXCEPT, CASE, WINDOW/OVER, JSON, EXPLAIN, and full DDL)
// into parameterized SQL strings with dialect-aware identifier quoting and placeholders.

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
    JoinType,
    joinTypeSql,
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
    ReturningNode,
    OutputNode,
    SelectModifierNode,
    SelectModifierKind,
    SubqueryNode,
    CoreNode,
    CoreNodePtr,
} from "./operation_nodes_core.cp";
import {
    CommonTableExpressionNameNode,
    CommonTableExpressionNode,
    WithNode,
    SetOperationNode,
    setOperatorSql,
    WhenNode,
    CaseNode,
    OverNode,
    AggregateFunctionNode,
    CastNode,
    CollateNode,
    JsonPathLegType,
    JsonPathLegNode,
    JsonOperatorKind,
    JsonPathNode,
    JsonReferenceNode,
    ExplainFormat,
    explainFormatSql,
    ExplainNode,
    UsingNode,
    ValuesNode,
    ColumnUpdateNode,
    OnConflictNode,
    OnDuplicateKeyNode,
    SelectQueryNode,
    InsertQueryNode,
    UpdateQueryNode,
    DeleteQueryNode,
    MergeActionKind,
    MergeWhenClause,
    MergeQueryNode,
    DmlNode,
} from "./operation_nodes_dml.cp";
import {
    OnModifyForeignAction,
    foreignActionSql,
    DataTypeNode,
    DefaultValueNode,
    GeneratedNode,
    ReferencesNode,
    PrimaryKeyConstraintNode,
    UniqueConstraintNode,
    ForeignKeyConstraintNode,
    CheckConstraintNode,
    ConstraintKind,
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
    AlterTableColumnAlterationKind,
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
import { OperationNode } from "./node_visitor.cp";
const std = @import("std");

// ============================================================================
// QueryId & CompiledQuery
// ============================================================================

let g_query_id_counter: u64 = 1;

pub struct QueryId {
    query_id: string,

    static fn create(allocator: std.mem.Allocator): QueryId! {
        const id = g_query_id_counter;
        g_query_id_counter += 1;
        return QueryId{
            query_id: try std.fmt.allocPrint(allocator, "qid_{d}", .{id}),
        };
    }

    static fn fromString(id: string): QueryId {
        return QueryId{ query_id: id };
    }
}

pub struct CompiledQuery {
    sql: string,
    parameters: []const SqlValue = [],
    query_id: QueryId = QueryId.fromString(""),

    static fn raw(sql_text: string, parameters: []const SqlValue): CompiledQuery {
        return CompiledQuery{
            sql: sql_text,
            parameters: parameters,
            query_id: QueryId.fromString("raw"),
        };
    }

    static fn create(sql_text: string, parameters: []const SqlValue, qid: QueryId): CompiledQuery {
        return CompiledQuery{
            sql: sql_text,
            parameters: parameters,
            query_id: qid,
        };
    }

    fn paramCount(): usize {
        return _.parameters.len;
    }

    fn equalsSql(expected: string): bool {
        return strEq(_.sql, expected);
    }
}

// ============================================================================
// Dialect-Configurable Compiler Options
// ============================================================================

pub enum IdentifierWrapperKind {
    DoubleQuote,
    Backtick,
    Brackets,
}

pub enum ParamPlaceholderKind {
    DollarNumbered,
    QuestionMark,
    AtNumbered,
}

pub enum AutoIncrementSyntax {
    Serial,
    AutoIncrement,
    Autoincrement,
    Identity,
}

pub struct QueryCompilerConfig {
    identifier_wrapper: IdentifierWrapperKind = .DoubleQuote,
    param_placeholder: ParamPlaceholderKind = .DollarNumbered,
    auto_increment_syntax: AutoIncrementSyntax = .AutoIncrement,
    supports_returning: bool = true,
    supports_output: bool = false,
    supports_limit_offset: bool = true,
    uses_fetch_for_limit: bool = false,
    uses_double_quote_escape: bool = true,
    nulls_ordering_supported: bool = true,
    explain_prefix: string = "explain",

    static fn postgres(): QueryCompilerConfig {
        return QueryCompilerConfig{
            identifier_wrapper: .DoubleQuote,
            param_placeholder: .DollarNumbered,
            auto_increment_syntax: .Serial,
            supports_returning: true,
            supports_output: false,
            supports_limit_offset: true,
            uses_fetch_for_limit: false,
            uses_double_quote_escape: true,
            nulls_ordering_supported: true,
            explain_prefix: "explain",
        };
    }

    static fn mysql(): QueryCompilerConfig {
        return QueryCompilerConfig{
            identifier_wrapper: .Backtick,
            param_placeholder: .QuestionMark,
            auto_increment_syntax: .AutoIncrement,
            supports_returning: false,
            supports_output: false,
            supports_limit_offset: true,
            uses_fetch_for_limit: false,
            uses_double_quote_escape: false,
            nulls_ordering_supported: false,
            explain_prefix: "explain",
        };
    }

    static fn sqlite(): QueryCompilerConfig {
        return QueryCompilerConfig{
            identifier_wrapper: .DoubleQuote,
            param_placeholder: .QuestionMark,
            auto_increment_syntax: .Autoincrement,
            supports_returning: true,
            supports_output: false,
            supports_limit_offset: true,
            uses_fetch_for_limit: false,
            uses_double_quote_escape: true,
            nulls_ordering_supported: true,
            explain_prefix: "explain query plan",
        };
    }

    static fn mssql(): QueryCompilerConfig {
        return QueryCompilerConfig{
            identifier_wrapper: .Brackets,
            param_placeholder: .AtNumbered,
            auto_increment_syntax: .Identity,
            supports_returning: false,
            supports_output: true,
            supports_limit_offset: false,
            uses_fetch_for_limit: true,
            uses_double_quote_escape: false,
            nulls_ordering_supported: false,
            explain_prefix: "set showplan_all on;",
        };
    }
}

// ============================================================================
// DefaultQueryCompiler — Recursive SQL Code Generator
// ============================================================================

pub struct DefaultQueryCompiler {
    allocator: std.mem.Allocator,
    config: QueryCompilerConfig = QueryCompilerConfig.postgres(),
    sql_buf: std.ArrayListUnmanaged(u8) = .empty,
    params: std.ArrayListUnmanaged(SqlValue) = .empty,

    static fn init(allocator: std.mem.Allocator): DefaultQueryCompiler {
        return DefaultQueryCompiler{
            allocator: allocator,
            config: QueryCompilerConfig.postgres(),
        };
    }

    static fn initWithConfig(allocator: std.mem.Allocator, config: QueryCompilerConfig): DefaultQueryCompiler {
        return DefaultQueryCompiler{
            allocator: allocator,
            config: config,
        };
    }

    fn deinit(*_) {
        _.sql_buf.deinit(_.allocator);
        _.params.deinit(_.allocator);
    }

    fn reset(*_) {
        _.sql_buf.clearRetainingCapacity();
        _.params.clearRetainingCapacity();
    }

    fn append(*_, text: string)! {
        try _.sql_buf.appendSlice(_.allocator, text);
    }

    fn appendChar(*_, ch: u8)! {
        try _.sql_buf.append(_.allocator, ch);
    }

    fn appendParam(*_, value: SqlValue)! {
        try _.params.append(_.allocator, value);
        const idx: usize = _.params.items.len;
        switch (_.config.param_placeholder) {
            .DollarNumbered => {
                const ph = try std.fmt.allocPrint(_.allocator, "${d}", .{idx});
                try _.append(ph);
            },
            .QuestionMark => {
                try _.appendChar('?');
            },
            .AtNumbered => {
                const ph = try std.fmt.allocPrint(_.allocator, "@{d}", .{idx});
                try _.append(ph);
            },
        }
    }

    fn appendIdentifier(*_, raw_id: string)! {
        switch (_.config.identifier_wrapper) {
            .DoubleQuote => {
                try _.appendChar('"');
                let i: usize = 0;
                while (i < raw_id.len) : (i += 1) {
                    const ch = raw_id[i];
                    if (ch == '"') {
                        try _.append("\"\"");
                    } else {
                        try _.appendChar(ch);
                    }
                }
                try _.appendChar('"');
            },
            .Backtick => {
                try _.appendChar('`');
                let i: usize = 0;
                while (i < raw_id.len) : (i += 1) {
                    const ch = raw_id[i];
                    if (ch == '`') {
                        try _.append("``");
                    } else {
                        try _.appendChar(ch);
                    }
                }
                try _.appendChar('`');
            },
            .Brackets => {
                try _.appendChar('[');
                let i: usize = 0;
                while (i < raw_id.len) : (i += 1) {
                    const ch = raw_id[i];
                    if (ch == ']') {
                        try _.append("]]");
                    } else {
                        try _.appendChar(ch);
                    }
                }
                try _.appendChar(']');
            },
        }
    }

    fn appendStringLiteral(*_, raw: string)! {
        try _.appendChar('\'');
        let i: usize = 0;
        while (i < raw.len) : (i += 1) {
            const ch = raw[i];
            if (ch == '\'') {
                try _.append("''");
            } else {
                try _.appendChar(ch);
            }
        }
        try _.appendChar('\'');
    }

    fn finalize(*_): CompiledQuery! {
        const sql_out = try _.sql_buf.toOwnedSlice(_.allocator);
        const params_out = try _.params.toOwnedSlice(_.allocator);
        const qid = try QueryId.create(_.allocator);
        return CompiledQuery.create(sql_out, params_out, qid);
    }

    // ------------------------------------------------------------------------
    // Public Entry Points
    // ------------------------------------------------------------------------

    fn compileQuery(*_, node: OperationNode): CompiledQuery! {
        _.reset();
        try _.visitOperationNode(node);
        return try _.finalize();
    }

    fn compileSelect(*_, q: SelectQueryNode): CompiledQuery! {
        _.reset();
        try _.visitSelectQuery(q);
        return try _.finalize();
    }

    fn compileInsert(*_, q: InsertQueryNode): CompiledQuery! {
        _.reset();
        try _.visitInsertQuery(q);
        return try _.finalize();
    }

    fn compileUpdate(*_, q: UpdateQueryNode): CompiledQuery! {
        _.reset();
        try _.visitUpdateQuery(q);
        return try _.finalize();
    }

    fn compileDelete(*_, q: DeleteQueryNode): CompiledQuery! {
        _.reset();
        try _.visitDeleteQuery(q);
        return try _.finalize();
    }

    fn compileMerge(*_, q: MergeQueryNode): CompiledQuery! {
        _.reset();
        try _.visitMergeQuery(q);
        return try _.finalize();
    }

    fn compileDdl(*_, d: DdlNode): CompiledQuery! {
        _.reset();
        try _.visitDdlNode(d);
        return try _.finalize();
    }

    fn compileCore(*_, node: CoreNodePtr): CompiledQuery! {
        _.reset();
        try _.visitCoreNode(node);
        return try _.finalize();
    }

    // ------------------------------------------------------------------------
    // Unified OperationNode Dispatch
    // ------------------------------------------------------------------------

    fn visitOperationNode(*_, node: OperationNode)! {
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

    // ------------------------------------------------------------------------
    // Core AST Compilers
    // ------------------------------------------------------------------------

    fn visitIdentifier(*_, node: IdentifierNode)! {
        try _.appendIdentifier(node.name);
    }

    fn visitSchemableIdentifier(*_, node: SchemableIdentifierNode)! {
        if (s := node.schema) {
            try _.visitIdentifier(s);
            try _.appendChar('.');
        }
        try _.visitIdentifier(node.name);
    }

    fn visitTable(*_, node: TableNode)! {
        try _.visitSchemableIdentifier(node.table);
    }

    fn visitColumn(*_, node: ColumnNode)! {
        try _.visitIdentifier(node.column);
    }

    fn visitReference(*_, node: ReferenceNode)! {
        if (t := node.table) {
            try _.visitTable(t);
            try _.appendChar('.');
        }
        if (node.is_select_all) {
            try _.appendChar('*');
        } else if (c := node.column) {
            try _.visitColumn(c);
        }
    }

    fn visitSelection(*_, node: SelectionNode)! {
        try _.visitCoreNode(node.selection);
    }

    fn visitValue(*_, node: ValueNode)! {
        if (node.immediate) {
            const lit = try node.value.formatLiteral(_.allocator);
            try _.append(lit);
        } else {
            try _.appendParam(node.value);
        }
    }

    fn visitPrimitiveValueList(*_, node: PrimitiveValueListNode)! {
        try _.appendChar('(');
        let i: usize = 0;
        while (i < node.values.len) : (i += 1) {
            if (i > 0) try _.append(", ");
            try _.appendParam(node.values[i]);
        }
        try _.appendChar(')');
    }

    fn visitValueList(*_, node: ValueListNode)! {
        try _.appendChar('(');
        let i: usize = 0;
        while (i < node.values.len) : (i += 1) {
            if (i > 0) try _.append(", ");
            try _.visitCoreNode(node.values[i]);
        }
        try _.appendChar(')');
    }

    fn visitRaw(*_, node: RawNode)! {
        let i: usize = 0;
        while (i < node.sql_fragments.len) : (i += 1) {
            try _.append(node.sql_fragments[i]);
            if (i < node.parameters.len) {
                try _.visitCoreNode(node.parameters[i]);
            }
        }
    }

    fn visitJoin(*_, node: JoinNode)! {
        try _.append(joinTypeSql(node.join_type));
        try _.appendChar(' ');
        try _.visitCoreNode(node.table);
        if (on_n := node.on) {
            try _.append(" on ");
            try _.visitCoreNode(on_n.on);
        }
    }

    fn visitOrderBy(*_, node: OrderByNode)! {
        if (node.items.len == 0) return;
        try _.append("order by ");
        let i: usize = 0;
        while (i < node.items.len) : (i += 1) {
            if (i > 0) try _.append(", ");
            try _.visitCoreNode(node.items[i].expr);
            if (col := node.items[i].collation) {
                try _.append(" collate ");
                try _.visitIdentifier(col);
            }
            if (dir := node.items[i].direction) {
                switch (dir) {
                    .Asc => try _.append(" asc"),
                    .Desc => try _.append(" desc"),
                }
            }
            if (_.config.nulls_ordering_supported) {
                switch (node.items[i].nulls) {
                    .Default => {},
                    .First => try _.append(" nulls first"),
                    .Last => try _.append(" nulls last"),
                }
            }
        }
    }

    fn visitGroupBy(*_, node: GroupByNode)! {
        if (node.items.len == 0) return;
        try _.append("group by ");
        let i: usize = 0;
        while (i < node.items.len) : (i += 1) {
            if (i > 0) try _.append(", ");
            try _.visitCoreNode(node.items[i].group_by_expr);
        }
    }

    fn visitReturning(*_, node: ReturningNode)! {
        if (node.selections.len == 0) return;
        try _.append("returning ");
        let i: usize = 0;
        while (i < node.selections.len) : (i += 1) {
            if (i > 0) try _.append(", ");
            try _.visitSelection(node.selections[i]);
        }
    }

    fn visitOutput(*_, node: OutputNode)! {
        if (node.selections.len == 0) return;
        try _.append("output ");
        let i: usize = 0;
        while (i < node.selections.len) : (i += 1) {
            if (i > 0) try _.append(", ");
            try _.visitSelection(node.selections[i]);
        }
    }

    fn visitSelectModifier(*_, node: SelectModifierNode)! {
        switch (node.modifier) {
            .Distinct => try _.append("distinct"),
            .ForUpdate => try _.append("for update"),
            .ForShare => try _.append("for share"),
            .ForKeyShare => try _.append("for key share"),
            .ForNoKeyUpdate => try _.append("for no key update"),
            .SkipLocked => try _.append("skip locked"),
            .NoWait => try _.append("nowait"),
            .Raw => {
                if (r := node.raw_modifier) try _.visitRaw(r);
            },
        }
        if (node.of_tables.len > 0) {
            try _.append(" of ");
            let i: usize = 0;
            while (i < node.of_tables.len) : (i += 1) {
                if (i > 0) try _.append(", ");
                try _.visitCoreNode(node.of_tables[i]);
            }
        }
    }

    fn visitTop(*_, node: TopNode)! {
        const s = try std.fmt.allocPrint(_.allocator, "top({d})", .{node.expression});
        try _.append(s);
        if (node.percent) try _.append(" percent");
        if (node.with_ties) try _.append(" with ties");
    }

    fn visitFetch(*_, node: FetchNode)! {
        try _.append("fetch next ");
        try _.visitCoreNode(node.row_count);
        switch (node.modifier) {
            .Only => try _.append(" rows only"),
            .WithTies => try _.append(" rows with ties"),
        }
    }

    fn visitSubquery(*_, node: SubqueryNode)! {
        if (node.parenthesized) try _.appendChar('(');
        // Rebind subquery parameters cleanly when using numbered placeholders
        if (node.parameters.len == 0) {
            try _.append(node.sql_text);
        } else {
            try _.appendReboundSql(node.sql_text, node.parameters);
        }
        if (node.parenthesized) try _.appendChar(')');
    }

    fn appendReboundSql(*_, sql_text: string, sub_params: []const SqlValue)! {
        let param_idx: usize = 0;
        let i: usize = 0;
        while (i < sql_text.len) : (i += 1) {
            const ch = sql_text[i];
            if (ch == '?' && param_idx < sub_params.len) {
                try _.appendParam(sub_params[param_idx]);
                param_idx += 1;
            } else if ((ch == '$' || ch == '@') && i + 1 < sql_text.len && sql_text[i + 1] >= '0' && sql_text[i + 1] <= '9' && param_idx < sub_params.len) {
                let end_d = i + 1;
                while (end_d < sql_text.len && sql_text[end_d] >= '0' && sql_text[end_d] <= '9') : (end_d += 1) {}
                try _.appendParam(sub_params[param_idx]);
                param_idx += 1;
                i = end_d - 1;
            } else {
                try _.appendChar(ch);
            }
        }
    }

    fn visitCoreNode(*_, node: CoreNodePtr)! {
        switch (node.kind) {
            .IdentifierNode => try _.visitIdentifier(node.identifier),
            .SchemableIdentifierNode => try _.visitSchemableIdentifier(node.schemable_identifier),
            .TableNode => try _.visitTable(node.table),
            .ColumnNode => try _.visitColumn(node.column),
            .ReferenceNode => try _.visitReference(node.reference),
            .AliasNode => {
                if (a := node.alias_node) {
                    try _.visitCoreNode(a.node);
                    try _.append(" as ");
                    try _.visitCoreNode(a.alias);
                }
            },
            .SelectionNode => {
                if (s := node.selection) try _.visitCoreNode(s.selection);
            },
            .SelectAllNode => try _.appendChar('*'),
            .ValueNode => try _.visitValue(node.value_node),
            .ValueListNode => try _.visitValueList(node.value_list),
            .PrimitiveValueListNode => try _.visitPrimitiveValueList(node.primitive_value_list),
            .RawNode => try _.visitRaw(node.raw_node),
            .OperatorNode => try _.append(node.operator_node.operator),
            .UnaryOperationNode => {
                if (u := node.unary_op) {
                    try _.visitCoreNode(u.operator);
                    if (u.operator.kind == .OperatorNode && !strEq(u.operator.operator_node.operator, "-")) {
                        try _.appendChar(' ');
                    }
                    try _.visitCoreNode(u.operand);
                }
            },
            .BinaryOperationNode => {
                if (b := node.binary_op) {
                    try _.visitCoreNode(b.left_operand);
                    try _.appendChar(' ');
                    try _.visitCoreNode(b.operator);
                    try _.appendChar(' ');
                    try _.visitCoreNode(b.right_operand);
                }
            },
            .ParensNode => {
                if (p := node.parens) {
                    try _.appendChar('(');
                    try _.visitCoreNode(p.node);
                    try _.appendChar(')');
                }
            },
            .AndNode => {
                if (a := node.and_node) {
                    try _.visitCoreNode(a.left);
                    try _.append(" and ");
                    try _.visitCoreNode(a.right);
                }
            },
            .OrNode => {
                if (o := node.or_node) {
                    try _.visitCoreNode(o.left);
                    try _.append(" or ");
                    try _.visitCoreNode(o.right);
                }
            },
            .WhereNode => {
                if (w := node.where_node) {
                    try _.append("where ");
                    try _.visitCoreNode(w.where);
                }
            },
            .HavingNode => {
                if (h := node.having_node) {
                    try _.append("having ");
                    try _.visitCoreNode(h.having);
                }
            },
            .FromNode => {
                try _.append("from ");
                let i: usize = 0;
                while (i < node.from_node.froms.len) : (i += 1) {
                    if (i > 0) try _.append(", ");
                    try _.visitCoreNode(node.from_node.froms[i]);
                }
            },
            .JoinNode => {
                if (j := node.join_node) try _.visitJoin(j);
            },
            .OnNode => {
                if (o := node.on_node) {
                    try _.append("on ");
                    try _.visitCoreNode(o.on);
                }
            },
            .OrderByNode => try _.visitOrderBy(node.order_by),
            .GroupByNode => try _.visitGroupBy(node.group_by),
            .LimitNode => {
                if (l := node.limit_node) {
                    try _.append("limit ");
                    try _.visitCoreNode(l.limit);
                }
            },
            .OffsetNode => {
                if (o := node.offset_node) {
                    try _.append("offset ");
                    try _.visitCoreNode(o.offset);
                }
            },
            .FetchNode => {
                if (f := node.fetch_node) try _.visitFetch(f);
            },
            .TopNode => try _.visitTop(node.top_node),
            .DistinctOnNode => {
                try _.append("distinct on (");
                let i: usize = 0;
                while (i < node.distinct_on.selections.len) : (i += 1) {
                    if (i > 0) try _.append(", ");
                    try _.visitCoreNode(node.distinct_on.selections[i]);
                }
                try _.appendChar(')');
            },
            .ReturningNode => try _.visitReturning(node.returning_node),
            .OutputNode => try _.visitOutput(node.output_node),
            .SelectModifierNode => try _.visitSelectModifier(node.select_modifier),
            .SubqueryNode => try _.visitSubquery(node.subquery),
            else => {},
        }
    }

    // ------------------------------------------------------------------------
    // DML Compilers (WITH, SELECT, INSERT, UPDATE, DELETE, MERGE)
    // ------------------------------------------------------------------------

    fn visitExplain(*_, node: ExplainNode)! {
        try _.append(_.config.explain_prefix);
        if (node.format != .Default) {
            try _.append(" (format ");
            try _.append(explainFormatSql(node.format));
            try _.appendChar(')');
        } else if (opts := node.options) {
            try _.append(" (");
            try _.visitRaw(opts);
            try _.appendChar(')');
        }
        try _.appendChar(' ');
    }

    fn visitWith(*_, node: WithNode)! {
        if (node.expressions.len == 0) return;
        try _.append("with ");
        if (node.recursive) try _.append("recursive ");
        let i: usize = 0;
        while (i < node.expressions.len) : (i += 1) {
            if (i > 0) try _.append(", ");
            const cte = node.expressions[i];
            try _.visitTable(cte.name.table);
            if (cols := cte.name.columns) {
                try _.appendChar('(');
                let c: usize = 0;
                while (c < cols.len) : (c += 1) {
                    if (c > 0) try _.append(", ");
                    try _.visitColumn(cols[c]);
                }
                try _.appendChar(')');
            }
            try _.append(" as ");
            if (mat := cte.materialized) {
                if (mat) {
                    try _.append("materialized ");
                } else {
                    try _.append("not materialized ");
                }
            }
            try _.visitCoreNode(cte.expression);
        }
    }

    fn visitSelectQuery(*_, q: SelectQueryNode)! {
        if (ex := q.explain) try _.visitExplain(ex);
        if (w := q.with_node) {
            try _.visitWith(w);
            try _.appendChar(' ');
        }

        try _.append("select");

        if (q.front_modifiers.len > 0) {
            let i: usize = 0;
            while (i < q.front_modifiers.len) : (i += 1) {
                try _.appendChar(' ');
                try _.visitSelectModifier(q.front_modifiers[i]);
            }
        }

        if (top := q.top) {
            try _.appendChar(' ');
            try _.visitTop(top);
        }

        if (don := q.distinct_on) {
            if (don.selections.len > 0) {
                try _.append(" distinct on (");
                let i: usize = 0;
                while (i < don.selections.len) : (i += 1) {
                    if (i > 0) try _.append(", ");
                    try _.visitCoreNode(don.selections[i]);
                }
                try _.appendChar(')');
            }
        }

        if (q.selections.len > 0) {
            try _.appendChar(' ');
            let i: usize = 0;
            while (i < q.selections.len) : (i += 1) {
                if (i > 0) try _.append(", ");
                try _.visitSelection(q.selections[i]);
            }
        }

        if (f := q.from) {
            if (f.froms.len > 0) {
                try _.append(" from ");
                let i: usize = 0;
                while (i < f.froms.len) : (i += 1) {
                    if (i > 0) try _.append(", ");
                    try _.visitCoreNode(f.froms[i]);
                }
            }
        }

        let j_idx: usize = 0;
        while (j_idx < q.joins.len) : (j_idx += 1) {
            try _.appendChar(' ');
            try _.visitJoin(q.joins[j_idx]);
        }

        if (wh := q.where) {
            try _.append(" where ");
            try _.visitCoreNode(wh.where);
        }

        if (gb := q.group_by) {
            if (gb.items.len > 0) {
                try _.appendChar(' ');
                try _.visitGroupBy(gb);
            }
        }

        if (hv := q.having) {
            try _.append(" having ");
            try _.visitCoreNode(hv.having);
        }

        if (ob := q.order_by) {
            if (ob.items.len > 0) {
                try _.appendChar(' ');
                try _.visitOrderBy(ob);
            }
        }

        if (_.config.uses_fetch_for_limit) {
            // MSSQL: offset N rows fetch next M rows only
            if (off := q.offset) {
                try _.append(" offset ");
                try _.visitCoreNode(off.offset);
                try _.append(" rows");
            } else if (q.limit != null) {
                try _.append(" offset 0 rows");
            }
            if (lim := q.limit) {
                try _.append(" fetch next ");
                try _.visitCoreNode(lim.limit);
                try _.append(" rows only");
            } else if (ft := q.fetch) {
                try _.appendChar(' ');
                try _.visitFetch(ft);
            }
        } else {
            if (lim := q.limit) {
                try _.append(" limit ");
                try _.visitCoreNode(lim.limit);
            }
            if (off := q.offset) {
                try _.append(" offset ");
                try _.visitCoreNode(off.offset);
            }
            if (ft := q.fetch) {
                try _.appendChar(' ');
                try _.visitFetch(ft);
            }
        }

        if (q.end_modifiers.len > 0) {
            let i: usize = 0;
            while (i < q.end_modifiers.len) : (i += 1) {
                try _.appendChar(' ');
                try _.visitSelectModifier(q.end_modifiers[i]);
            }
        }

        let so_idx: usize = 0;
        while (so_idx < q.set_operations.len) : (so_idx += 1) {
            const so = q.set_operations[so_idx];
            try _.appendChar(' ');
            try _.append(setOperatorSql(so.operator));
            if (so.all) try _.append(" all");
            try _.appendChar(' ');
            try _.visitCoreNode(so.expression);
        }
    }

    fn visitColumnUpdates(*_, updates: []const ColumnUpdateNode)! {
        let i: usize = 0;
        while (i < updates.len) : (i += 1) {
            if (i > 0) try _.append(", ");
            try _.visitCoreNode(updates[i].column);
            try _.append(" = ");
            try _.visitCoreNode(updates[i].value);
        }
    }

    fn visitOnConflict(*_, node: OnConflictNode)! {
        try _.append("on conflict");
        if (cols := node.columns) {
            if (cols.len > 0) {
                try _.append(" (");
                let i: usize = 0;
                while (i < cols.len) : (i += 1) {
                    if (i > 0) try _.append(", ");
                    try _.visitColumn(cols[i]);
                }
                try _.appendChar(')');
            }
        } else if (cn := node.constraint) {
            try _.append(" on constraint ");
            try _.visitIdentifier(cn);
        } else if (ie := node.index_expression) {
            try _.append(" (");
            try _.visitCoreNode(ie);
            try _.appendChar(')');
        }

        if (iw := node.index_where) {
            try _.append(" where ");
            try _.visitCoreNode(iw.where);
        }

        if (node.do_nothing) {
            try _.append(" do nothing");
        } else if (upds := node.updates) {
            try _.append(" do update set ");
            try _.visitColumnUpdates(upds);
            if (uw := node.update_where) {
                try _.append(" where ");
                try _.visitCoreNode(uw.where);
            }
        }
    }

    fn visitOnDuplicateKey(*_, node: OnDuplicateKeyNode)! {
        try _.append("on duplicate key update ");
        try _.visitColumnUpdates(node.updates);
    }

    fn visitInsertQuery(*_, q: InsertQueryNode)! {
        if (ex := q.explain) try _.visitExplain(ex);
        if (w := q.with_node) {
            try _.visitWith(w);
            try _.appendChar(' ');
        }

        if (q.replace) {
            try _.append("replace");
        } else {
            try _.append("insert");
            if (q.ignore) try _.append(" ignore");
            if (q.or_ignore) try _.append(" or ignore");
            if (q.or_replace) try _.append(" or replace");
        }

        if (top := q.top) {
            try _.appendChar(' ');
            try _.visitTop(top);
        }

        if (into := q.into) {
            try _.append(" into ");
            try _.visitTable(into);
        }

        if (q.columns.len > 0) {
            try _.append(" (");
            let i: usize = 0;
            while (i < q.columns.len) : (i += 1) {
                if (i > 0) try _.append(", ");
                try _.visitColumn(q.columns[i]);
            }
            try _.appendChar(')');
        }

        if (out := q.output) {
            if (out.selections.len > 0) {
                try _.appendChar(' ');
                try _.visitOutput(out);
            }
        }

        if (q.default_values) {
            try _.append(" default values");
        } else if (vn := q.values_node) {
            try _.append(" values ");
            let r: usize = 0;
            while (r < vn.rows.len) : (r += 1) {
                if (r > 0) try _.append(", ");
                try _.visitCoreNode(vn.rows[r]);
            }
        } else if (v := q.values) {
            try _.appendChar(' ');
            try _.visitCoreNode(v);
        }

        if (oc := q.on_conflict) {
            try _.appendChar(' ');
            try _.visitOnConflict(oc);
        }

        if (od := q.on_duplicate_key) {
            try _.appendChar(' ');
            try _.visitOnDuplicateKey(od);
        }

        if (ret := q.returning) {
            if (ret.selections.len > 0) {
                try _.appendChar(' ');
                try _.visitReturning(ret);
            }
        }

        let m_idx: usize = 0;
        while (m_idx < q.end_modifiers.len) : (m_idx += 1) {
            try _.appendChar(' ');
            try _.visitRaw(q.end_modifiers[m_idx]);
        }
    }

    fn visitUpdateQuery(*_, q: UpdateQueryNode)! {
        if (ex := q.explain) try _.visitExplain(ex);
        if (w := q.with_node) {
            try _.visitWith(w);
            try _.appendChar(' ');
        }

        try _.append("update");
        if (top := q.top) {
            try _.appendChar(' ');
            try _.visitTop(top);
        }
        if (t := q.table) {
            try _.appendChar(' ');
            try _.visitCoreNode(t);
        }

        if (q.updates.len > 0) {
            try _.append(" set ");
            try _.visitColumnUpdates(q.updates);
        }

        if (out := q.output) {
            if (out.selections.len > 0) {
                try _.appendChar(' ');
                try _.visitOutput(out);
            }
        }

        if (f := q.from) {
            if (f.froms.len > 0) {
                try _.append(" from ");
                let i: usize = 0;
                while (i < f.froms.len) : (i += 1) {
                    if (i > 0) try _.append(", ");
                    try _.visitCoreNode(f.froms[i]);
                }
            }
        }

        let j_idx: usize = 0;
        while (j_idx < q.joins.len) : (j_idx += 1) {
            try _.appendChar(' ');
            try _.visitJoin(q.joins[j_idx]);
        }

        if (wh := q.where) {
            try _.append(" where ");
            try _.visitCoreNode(wh.where);
        }

        if (ob := q.order_by) {
            if (ob.items.len > 0) {
                try _.appendChar(' ');
                try _.visitOrderBy(ob);
            }
        }

        if (lim := q.limit) {
            try _.append(" limit ");
            try _.visitCoreNode(lim.limit);
        }

        if (ret := q.returning) {
            if (ret.selections.len > 0) {
                try _.appendChar(' ');
                try _.visitReturning(ret);
            }
        }
    }

    fn visitDeleteQuery(*_, q: DeleteQueryNode)! {
        if (ex := q.explain) try _.visitExplain(ex);
        if (w := q.with_node) {
            try _.visitWith(w);
            try _.appendChar(' ');
        }

        try _.append("delete");
        if (top := q.top) {
            try _.appendChar(' ');
            try _.visitTop(top);
        }

        if (q.from.froms.len > 0) {
            try _.append(" from ");
            let i: usize = 0;
            while (i < q.from.froms.len) : (i += 1) {
                if (i > 0) try _.append(", ");
                try _.visitCoreNode(q.from.froms[i]);
            }
        }

        if (out := q.output) {
            if (out.selections.len > 0) {
                try _.appendChar(' ');
                try _.visitOutput(out);
            }
        }

        if (u := q.using) {
            if (u.tables.len > 0) {
                try _.append(" using ");
                let i: usize = 0;
                while (i < u.tables.len) : (i += 1) {
                    if (i > 0) try _.append(", ");
                    try _.visitCoreNode(u.tables[i]);
                }
            }
        }

        let j_idx: usize = 0;
        while (j_idx < q.joins.len) : (j_idx += 1) {
            try _.appendChar(' ');
            try _.visitJoin(q.joins[j_idx]);
        }

        if (wh := q.where) {
            try _.append(" where ");
            try _.visitCoreNode(wh.where);
        }

        if (ob := q.order_by) {
            if (ob.items.len > 0) {
                try _.appendChar(' ');
                try _.visitOrderBy(ob);
            }
        }

        if (lim := q.limit) {
            try _.append(" limit ");
            try _.visitCoreNode(lim.limit);
        }

        if (ret := q.returning) {
            if (ret.selections.len > 0) {
                try _.appendChar(' ');
                try _.visitReturning(ret);
            }
        }
    }

    fn visitMergeQuery(*_, q: MergeQueryNode)! {
        if (ex := q.explain) try _.visitExplain(ex);
        if (w := q.with_node) {
            try _.visitWith(w);
            try _.appendChar(' ');
        }

        try _.append("merge into ");
        try _.visitCoreNode(q.into);

        if (u := q.using) {
            try _.append(" using ");
            try _.visitCoreNode(u.table);
            if (on_n := u.on) {
                try _.append(" on ");
                try _.visitCoreNode(on_n.on);
            }
        }

        let i: usize = 0;
        while (i < q.whens.len) : (i += 1) {
            const wclause = q.whens[i];
            try _.append(" when ");
            if (wclause.matched.not_matched) try _.append("not ");
            try _.append("matched");
            if (wclause.matched.by_source) try _.append(" by source");
            if (cond := wclause.condition) {
                try _.append(" and ");
                try _.visitCoreNode(cond);
            }
            try _.append(" then ");
            switch (wclause.action) {
                .Delete => try _.append("delete"),
                .DoNothing => try _.append("do nothing"),
                .UpdateSet => {
                    try _.append("update set ");
                    try _.visitColumnUpdates(wclause.updates);
                },
                .InsertValues => {
                    try _.append("insert");
                    if (wclause.insert_columns.len > 0) {
                        try _.append(" (");
                        let c: usize = 0;
                        while (c < wclause.insert_columns.len) : (c += 1) {
                            if (c > 0) try _.append(", ");
                            try _.visitColumn(wclause.insert_columns[c]);
                        }
                        try _.appendChar(')');
                    }
                    try _.append(" values (");
                    let v: usize = 0;
                    while (v < wclause.insert_values.len) : (v += 1) {
                        if (v > 0) try _.append(", ");
                        try _.visitCoreNode(wclause.insert_values[v]);
                    }
                    try _.appendChar(')');
                },
                .InsertDefaultValues => try _.append("insert default values"),
            }
        }

        if (ret := q.returning) {
            if (ret.selections.len > 0) {
                try _.appendChar(' ');
                try _.visitReturning(ret);
            }
        }
    }

    // ------------------------------------------------------------------------
    // Advanced Expression Compilers (CASE, AGGREGATE, OVER, CAST, JSON)
    // ------------------------------------------------------------------------

    fn visitCase(*_, c: CaseNode)! {
        try _.append("case");
        if (v := c.value) {
            try _.appendChar(' ');
            try _.visitCoreNode(v);
        }
        let i: usize = 0;
        while (i < c.when_clauses.len) : (i += 1) {
            try _.append(" when ");
            try _.visitCoreNode(c.when_clauses[i].condition);
            if (r := c.when_clauses[i].result) {
                try _.append(" then ");
                try _.visitCoreNode(r);
            }
        }
        if (e := c.else_expr) {
            try _.append(" else ");
            try _.visitCoreNode(e);
        }
        try _.append(" end");
    }

    fn visitOver(*_, ov: OverNode)! {
        try _.append("over(");
        let need_space = false;
        if (pb := ov.partition_by) {
            if (pb.len > 0) {
                try _.append("partition by ");
                let i: usize = 0;
                while (i < pb.len) : (i += 1) {
                    if (i > 0) try _.append(", ");
                    try _.visitCoreNode(pb[i]);
                }
                need_space = true;
            }
        }
        if (ob := ov.order_by) {
            if (ob.items.len > 0) {
                if (need_space) try _.appendChar(' ');
                try _.visitOrderBy(ob);
            }
        }
        try _.appendChar(')');
    }

    fn visitAggregateFunction(*_, agg: AggregateFunctionNode)! {
        try _.append(agg.func);
        try _.appendChar('(');
        if (agg.distinct) try _.append("distinct ");
        let i: usize = 0;
        while (i < agg.aggregated.len) : (i += 1) {
            if (i > 0) try _.append(", ");
            try _.visitCoreNode(agg.aggregated[i]);
        }
        if (ob := agg.order_by) {
            if (ob.items.len > 0) {
                try _.appendChar(' ');
                try _.visitOrderBy(ob);
            }
        }
        try _.appendChar(')');
        if (wg := agg.within_group) {
            if (wg.items.len > 0) {
                try _.append(" within group (");
                try _.visitOrderBy(wg);
                try _.appendChar(')');
            }
        }
        if (flt := agg.filter) {
            try _.append(" filter (where ");
            try _.visitCoreNode(flt.where);
            try _.appendChar(')');
        }
        if (ov := agg.over) {
            try _.appendChar(' ');
            try _.visitOver(ov);
        }
    }

    fn visitCast(*_, c: CastNode)! {
        try _.append("cast(");
        try _.visitCoreNode(c.expression);
        try _.append(" as ");
        try _.append(c.data_type);
        try _.appendChar(')');
    }

    fn visitJsonReference(*_, jr: JsonReferenceNode)! {
        try _.visitReference(jr.reference);
        if (op := jr.traversal.in_operator) {
            switch (op) {
                .Arrow => try _.append("->"),
                .ArrowText => try _.append("->>"),
                .HashArrow => try _.append("#>"),
                .HashArrowText => try _.append("#>>"),
            }
        } else {
            try _.append("->");
        }
        try _.append("'$");
        let i: usize = 0;
        while (i < jr.traversal.path_legs.len) : (i += 1) {
            const leg = jr.traversal.path_legs[i];
            switch (leg.leg_type) {
                .Member => {
                    try _.appendChar('.');
                    try _.append(leg.value);
                },
                .ArrayLocation => {
                    const idx_s = try std.fmt.allocPrint(_.allocator, "[{d}]", .{leg.array_index});
                    try _.append(idx_s);
                },
            }
        }
        try _.appendChar('\'');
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
            .CaseNode => {
                if (c := d.case_node) try _.visitCase(c);
            },
            .AggregateFunctionNode => {
                if (a := d.aggregate_fn) try _.visitAggregateFunction(a);
            },
            .CastNode => {
                if (c := d.cast_node) try _.visitCast(c);
            },
            .JsonReferenceNode => {
                if (j := d.json_ref) try _.visitJsonReference(j);
            },
            .CollateNode => {
                if (c := d.collate_node) {
                    try _.append("collate ");
                    try _.visitIdentifier(c.collation);
                }
            },
            else => {},
        }
    }

    // ------------------------------------------------------------------------
    // DDL Compilers (CREATE/ALTER/DROP TABLE, INDEX, SCHEMA, VIEW, TYPE)
    // ------------------------------------------------------------------------

    fn visitDataType(*_, dt: DataTypeNode)! {
        try _.append(dt.data_type);
        if (ps := dt.params) {
            if (ps.len > 0) {
                try _.appendChar('(');
                let i: usize = 0;
                while (i < ps.len) : (i += 1) {
                    if (i > 0) try _.append(", ");
                    try _.append(ps[i]);
                }
                try _.appendChar(')');
            }
        }
    }

    fn visitReferences(*_, ref_n: ReferencesNode)! {
        try _.append("references ");
        try _.visitTable(ref_n.table);
        if (ref_n.columns.len > 0) {
            try _.append(" (");
            let i: usize = 0;
            while (i < ref_n.columns.len) : (i += 1) {
                if (i > 0) try _.append(", ");
                try _.visitColumn(ref_n.columns[i]);
            }
            try _.appendChar(')');
        }
        if (od := ref_n.on_delete) {
            try _.append(" on delete ");
            try _.append(foreignActionSql(od));
        }
        if (ou := ref_n.on_update) {
            try _.append(" on update ");
            try _.append(foreignActionSql(ou));
        }
    }

    fn visitGenerated(*_, g: GeneratedNode)! {
        try _.append("generated ");
        if (g.always) {
            try _.append("always as ");
        } else if (g.by_default) {
            try _.append("by default as ");
        }
        if (g.identity) {
            try _.append("identity");
        } else if (expr := g.expression) {
            try _.appendChar('(');
            try _.visitCoreNode(expr);
            try _.appendChar(')');
            if (g.stored) try _.append(" stored");
        }
    }

    fn visitColumnDefinition(*_, col: ColumnDefinitionNode)! {
        let i: usize = 0;
        while (i < col.front_modifiers.len) : (i += 1) {
            try _.visitRaw(col.front_modifiers[i]);
            try _.appendChar(' ');
        }
        try _.visitColumn(col.column);
        try _.appendChar(' ');
        try _.visitDataType(col.data_type);
        if (col.unsigned) try _.append(" unsigned");
        if (g := col.generated) {
            try _.appendChar(' ');
            try _.visitGenerated(g);
        }
        if (def := col.default_to) {
            try _.append(" default ");
            try _.visitCoreNode(def.default_value);
        }
        if (col.not_null) try _.append(" not null");
        if (col.unique) {
            if (col.nulls_not_distinct) {
                try _.append(" unique nulls not distinct");
            } else {
                try _.append(" unique");
            }
        }
        if (col.primary_key) try _.append(" primary key");
        if (col.auto_increment) {
            switch (_.config.auto_increment_syntax) {
                .Serial => {},
                .AutoIncrement => try _.append(" auto_increment"),
                .Autoincrement => try _.append(" autoincrement"),
                .Identity => try _.append(" identity"),
            }
        }
        if (ref_n := col.references) {
            try _.appendChar(' ');
            try _.visitReferences(ref_n);
        }
        if (ck := col.check) {
            try _.append(" check (");
            try _.visitCoreNode(ck.expression);
            try _.appendChar(')');
        }
        let j: usize = 0;
        while (j < col.end_modifiers.len) : (j += 1) {
            try _.appendChar(' ');
            try _.visitRaw(col.end_modifiers[j]);
        }
    }

    fn visitConstraint(*_, c: ConstraintNode)! {
        switch (c.constraint_kind) {
            .PrimaryKey => {
                if (pk := c.primary_key) {
                    if (n := pk.name) {
                        try _.append("constraint ");
                        try _.visitIdentifier(n);
                        try _.appendChar(' ');
                    }
                    try _.append("primary key (");
                    let i: usize = 0;
                    while (i < pk.columns.len) : (i += 1) {
                        if (i > 0) try _.append(", ");
                        try _.visitColumn(pk.columns[i]);
                    }
                    try _.appendChar(')');
                }
            },
            .Unique => {
                if (uq := c.unique) {
                    if (n := uq.name) {
                        try _.append("constraint ");
                        try _.visitIdentifier(n);
                        try _.appendChar(' ');
                    }
                    try _.append("unique ");
                    if (uq.nulls_not_distinct) try _.append("nulls not distinct ");
                    try _.appendChar('(');
                    let i: usize = 0;
                    while (i < uq.columns.len) : (i += 1) {
                        if (i > 0) try _.append(", ");
                        try _.visitColumn(uq.columns[i]);
                    }
                    try _.appendChar(')');
                }
            },
            .ForeignKey => {
                if (fk := c.foreign_key) {
                    if (n := fk.name) {
                        try _.append("constraint ");
                        try _.visitIdentifier(n);
                        try _.appendChar(' ');
                    }
                    try _.append("foreign key (");
                    let i: usize = 0;
                    while (i < fk.columns.len) : (i += 1) {
                        if (i > 0) try _.append(", ");
                        try _.visitColumn(fk.columns[i]);
                    }
                    try _.append(") ");
                    try _.visitReferences(fk.references);
                    if (od := fk.on_delete) {
                        try _.append(" on delete ");
                        try _.append(foreignActionSql(od));
                    }
                    if (ou := fk.on_update) {
                        try _.append(" on update ");
                        try _.append(foreignActionSql(ou));
                    }
                }
            },
            .Check => {
                if (ck := c.check) {
                    if (n := ck.name) {
                        try _.append("constraint ");
                        try _.visitIdentifier(n);
                        try _.appendChar(' ');
                    }
                    try _.append("check (");
                    try _.visitCoreNode(ck.expression);
                    try _.appendChar(')');
                }
            },
        }
    }

    fn visitCreateTable(*_, ct: CreateTableNode)! {
        try _.append("create ");
        if (ct.temporary) try _.append("temporary ");
        let fm_i: usize = 0;
        while (fm_i < ct.front_modifiers.len) : (fm_i += 1) {
            try _.visitRaw(ct.front_modifiers[fm_i]);
            try _.appendChar(' ');
        }
        try _.append("table ");
        if (ct.if_not_exists) try _.append("if not exists ");
        try _.visitTable(ct.table);

        if (sq := ct.select_query_sql) {
            try _.append(" as ");
            try _.append(sq);
            return;
        }

        try _.append(" (");
        let first = true;
        let i: usize = 0;
        while (i < ct.columns.len) : (i += 1) {
            if (!first) try _.append(", ");
            first = false;
            try _.visitColumnDefinition(ct.columns[i]);
        }
        let j: usize = 0;
        while (j < ct.constraints.len) : (j += 1) {
            if (!first) try _.append(", ");
            first = false;
            try _.visitConstraint(ct.constraints[j]);
        }
        try _.appendChar(')');

        if (oc := ct.on_commit) {
            try _.append(" on commit ");
            try _.append(oc);
        }
        let em_i: usize = 0;
        while (em_i < ct.end_modifiers.len) : (em_i += 1) {
            try _.appendChar(' ');
            try _.visitRaw(ct.end_modifiers[em_i]);
        }
    }

    fn visitDropTable(*_, dt: DropTableNode)! {
        try _.append("drop table ");
        if (dt.if_exists) try _.append("if exists ");
        try _.visitTable(dt.table);
        if (dt.cascade) try _.append(" cascade");
    }

    fn visitAlterTable(*_, at: AlterTableNode)! {
        try _.append("alter table ");
        try _.visitTable(at.table);
        if (rt := at.rename_to) {
            try _.append(" rename to ");
            try _.visitTable(rt);
        }
        if (ss := at.set_schema) {
            try _.append(" set schema ");
            try _.visitIdentifier(ss);
        }
        let i: usize = 0;
        while (i < at.column_alterations.len) : (i += 1) {
            if (i > 0) try _.appendChar(',');
            try _.appendChar(' ');
            const alt = at.column_alterations[i];
            switch (alt.kind) {
                .AddColumn => {
                    if (ac := alt.add_column) {
                        try _.append("add column ");
                        try _.visitColumnDefinition(ac.column);
                    }
                },
                .DropColumn => {
                    if (dc := alt.drop_column) {
                        try _.append("drop column ");
                        if (dc.if_exists) try _.append("if exists ");
                        try _.visitColumn(dc.column);
                        if (dc.cascade) try _.append(" cascade");
                    }
                },
                .RenameColumn => {
                    if (rc := alt.rename_column) {
                        try _.append("rename column ");
                        try _.visitColumn(rc.column);
                        try _.append(" to ");
                        try _.visitColumn(rc.rename_to);
                    }
                },
                .AlterColumn => {
                    if (ac := alt.alter_column) {
                        try _.append("alter column ");
                        try _.visitColumn(ac.column);
                        if (dt := ac.data_type) {
                            try _.append(" type ");
                            try _.visitDataType(dt);
                        } else if (dte := ac.data_type_expression) {
                            try _.append(" type ");
                            try _.visitCoreNode(dte);
                        } else if (sd := ac.set_default) {
                            try _.append(" set default ");
                            try _.visitCoreNode(sd);
                        } else if (ac.drop_default) {
                            try _.append(" drop default");
                        } else if (ac.set_not_null) {
                            try _.append(" set not null");
                        } else if (ac.drop_not_null) {
                            try _.append(" drop not null");
                        }
                    }
                },
                .ModifyColumn => {
                    if (mc := alt.modify_column) {
                        try _.append("modify column ");
                        try _.visitColumnDefinition(mc.column);
                    }
                },
                .AddConstraint => {
                    if (ac := alt.add_constraint) {
                        try _.append("add ");
                        try _.visitConstraint(ac.constraint);
                    }
                },
                .DropConstraint => {
                    if (dc := alt.drop_constraint) {
                        try _.append("drop constraint ");
                        if (dc.if_exists) try _.append("if exists ");
                        try _.visitIdentifier(dc.constraint_name);
                        if (dc.cascade) try _.append(" cascade");
                    }
                },
                .AddIndex => {
                    if (ai := alt.add_index) {
                        try _.append("add ");
                        if (ai.unique) try _.append("unique ");
                        try _.append("index ");
                        if (ai.if_not_exists) try _.append("if not exists ");
                        try _.visitIdentifier(ai.name);
                        if (u := ai.using) {
                            try _.append(" using ");
                            try _.visitRaw(u);
                        }
                        if (ai.columns.len > 0) {
                            try _.append(" (");
                            let c: usize = 0;
                            while (c < ai.columns.len) : (c += 1) {
                                if (c > 0) try _.append(", ");
                                try _.visitCoreNode(ai.columns[c]);
                            }
                            try _.appendChar(')');
                        }
                    }
                },
                .DropIndex => {
                    if (di := alt.drop_index) {
                        try _.append("drop index ");
                        if (di.if_exists) try _.append("if exists ");
                        try _.visitIdentifier(di.name);
                    }
                },
            }
        }
    }

    fn visitCreateIndex(*_, ci: CreateIndexNode)! {
        try _.append("create ");
        if (ci.unique) try _.append("unique ");
        try _.append("index ");
        if (ci.if_not_exists) try _.append("if not exists ");
        try _.visitIdentifier(ci.name);
        if (t := ci.table) {
            try _.append(" on ");
            try _.visitTable(t);
        }
        if (u := ci.using) {
            try _.append(" using ");
            try _.visitRaw(u);
        }
        if (ci.columns.len > 0) {
            try _.append(" (");
            let i: usize = 0;
            while (i < ci.columns.len) : (i += 1) {
                if (i > 0) try _.append(", ");
                try _.visitCoreNode(ci.columns[i]);
            }
            try _.appendChar(')');
        } else if (expr := ci.expression) {
            try _.append(" (");
            try _.visitCoreNode(expr);
            try _.appendChar(')');
        }
        if (ci.nulls_not_distinct) try _.append(" nulls not distinct");
        if (w := ci.where) {
            try _.append(" where ");
            try _.visitCoreNode(w.where);
        }
    }

    fn visitDropIndex(*_, di: DropIndexNode)! {
        try _.append("drop index ");
        if (di.if_exists) try _.append("if exists ");
        try _.visitSchemableIdentifier(di.name);
        if (t := di.table) {
            try _.append(" on ");
            try _.visitTable(t);
        }
        if (di.cascade) try _.append(" cascade");
    }

    fn visitCreateSchema(*_, cs: CreateSchemaNode)! {
        try _.append("create schema ");
        if (cs.if_not_exists) try _.append("if not exists ");
        try _.visitIdentifier(cs.schema);
    }

    fn visitDropSchema(*_, ds: DropSchemaNode)! {
        try _.append("drop schema ");
        if (ds.if_exists) try _.append("if exists ");
        try _.visitIdentifier(ds.schema);
        if (ds.cascade) try _.append(" cascade");
    }

    fn visitCreateView(*_, cv: CreateViewNode)! {
        try _.append("create ");
        if (cv.or_replace) try _.append("or replace ");
        if (cv.temporary) try _.append("temporary ");
        if (cv.materialized) try _.append("materialized ");
        try _.append("view ");
        if (cv.if_not_exists) try _.append("if not exists ");
        try _.visitSchemableIdentifier(cv.name);
        if (cols := cv.columns) {
            if (cols.len > 0) {
                try _.append(" (");
                let i: usize = 0;
                while (i < cols.len) : (i += 1) {
                    if (i > 0) try _.append(", ");
                    try _.visitColumn(cols[i]);
                }
                try _.appendChar(')');
            }
        }
        if (sq := cv.as_query_sql) {
            try _.append(" as ");
            try _.append(sq);
        }
    }

    fn visitDropView(*_, dv: DropViewNode)! {
        try _.append("drop ");
        if (dv.materialized) try _.append("materialized ");
        try _.append("view ");
        if (dv.if_exists) try _.append("if exists ");
        try _.visitSchemableIdentifier(dv.name);
        if (dv.cascade) try _.append(" cascade");
    }

    fn visitRefreshMaterializedView(*_, rv: RefreshMaterializedViewNode)! {
        try _.append("refresh materialized view ");
        if (rv.concurrently) try _.append("concurrently ");
        try _.visitSchemableIdentifier(rv.name);
        if (rv.with_no_data) try _.append(" with no data");
    }

    fn visitCreateType(*_, ct: CreateTypeNode)! {
        try _.append("create type ");
        try _.visitSchemableIdentifier(ct.name);
        if (ev := ct.enum_values) {
            try _.append(" as enum (");
            let i: usize = 0;
            while (i < ev.len) : (i += 1) {
                if (i > 0) try _.append(", ");
                try _.appendStringLiteral(ev[i]);
            }
            try _.appendChar(')');
        }
    }

    fn visitDropType(*_, dt: DropTypeNode)! {
        try _.append("drop type ");
        if (dt.if_exists) try _.append("if exists ");
        try _.visitSchemableIdentifier(dt.name);
    }

    fn visitDdlNode(*_, d: DdlNode)! {
        switch (d.kind) {
            .CreateTableNode => {
                if (ct := d.create_table) try _.visitCreateTable(ct);
            },
            .AlterTableNode => {
                if (at := d.alter_table) try _.visitAlterTable(at);
            },
            .DropTableNode => {
                if (dt := d.drop_table) try _.visitDropTable(dt);
            },
            .CreateIndexNode => {
                if (ci := d.create_index) try _.visitCreateIndex(ci);
            },
            .DropIndexNode => {
                if (di := d.drop_index) try _.visitDropIndex(di);
            },
            .CreateSchemaNode => {
                if (cs := d.create_schema) try _.visitCreateSchema(cs);
            },
            .DropSchemaNode => {
                if (ds := d.drop_schema) try _.visitDropSchema(ds);
            },
            .CreateViewNode => {
                if (cv := d.create_view) try _.visitCreateView(cv);
            },
            .DropViewNode => {
                if (dv := d.drop_view) try _.visitDropView(dv);
            },
            .RefreshMaterializedViewNode => {
                if (rv := d.refresh_materialized_view) try _.visitRefreshMaterializedView(rv);
            },
            .CreateTypeNode => {
                if (ct := d.create_type) try _.visitCreateType(ct);
            },
            .DropTypeNode => {
                if (dt := d.drop_type) try _.visitDropType(dt);
            },
            else => {},
        }
    }
}
