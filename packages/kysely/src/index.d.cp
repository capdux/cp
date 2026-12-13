// Type definitions for CP

export enum SqlValueKind {
    Null,
    Bool,
    Int,
    Float,
    String,
    Bytes,
    Json,
    Date,
    Array,
    Object
}

export class SqlField {
    key: string,
    value: SqlValue,
}

export class SqlValue {
    kind: SqlValueKind,
    bool_val: bool,
    int_val: i64,
    float_val: f64,
    str_val: string,
    bytes_val: &[]u8,
    arr_val: &[]SqlValue,
    obj_val: &[]SqlField,
    fn nil(): SqlValue;
    fn fromBool(v: bool): SqlValue;
    fn fromInt(v: i64): SqlValue;
    fn fromUsize(v: usize): SqlValue;
    fn fromFloat(v: f64): SqlValue;
    fn fromString(s: string): SqlValue;
    fn fromBytes(b: &[]u8): SqlValue;
    fn fromJson(raw_json: string): SqlValue;
    fn fromDate(iso_str: string): SqlValue;
    fn fromArray(items: &[]SqlValue): SqlValue;
    fn fromObject(fields: &[]SqlField): SqlValue;
    fn isNull(): bool;
    fn isBool(): bool;
    fn isInt(): bool;
    fn isFloat(): bool;
    fn isNumber(): bool;
    fn isString(): bool;
    fn isBytes(): bool;
    fn isJson(): bool;
    fn isDate(): bool;
    fn isArray(): bool;
    fn isObject(): bool;
    fn asInt(): i64?;
    fn asFloat(): f64?;
    fn asString(): string?;
    fn asBool(): bool?;
    fn getField(key: string): SqlValue?;
    fn equals(other: SqlValue): bool;
    fn clone(allocator: std.mem.Allocator): !SqlValue;
    fn formatLiteral(allocator: std.mem.Allocator): !string;
}

export class SqlRow {
    fields: &[]SqlField,
    fn empty(): SqlRow;
    fn fromFields(fields: &[]SqlField): SqlRow;
    fn len(): usize;
    fn get(key: string): SqlValue?;
    fn has(key: string): bool;
    fn getString(key: string): string?;
    fn getInt(key: string): i64?;
    fn getBool(key: string): bool?;
    fn clone(allocator: std.mem.Allocator): !SqlRow;
}

export class QueryResult {
    rows: &[]SqlRow,
    insert_id: i64?,
    num_affected_rows: u64?,
    num_changed_rows: u64?,
    fn empty(): QueryResult;
    fn withRows(rows: &[]SqlRow): QueryResult;
    fn withAffected(num_affected: u64, insert_id: i64?): QueryResult;
    fn rowCount(): usize;
    fn first(): SqlRow?;
    fn clone(allocator: std.mem.Allocator): !QueryResult;
}

export enum OperationNodeKind {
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
    ListNode
}

export fn operationNodeKindName(kind: OperationNodeKind): string;
export class IdentifierNode {
    name: string,
    fn create(name: string): IdentifierNode;
    fn kind(): OperationNodeKind;
    fn clone(allocator: std.mem.Allocator): !IdentifierNode;
}

export class SchemableIdentifierNode {
    schema: IdentifierNode?,
    name: IdentifierNode,
    fn create(name: string): SchemableIdentifierNode;
    fn createWithSchema(schema: string, name: string): SchemableIdentifierNode;
    fn parse(raw: string): SchemableIdentifierNode;
    fn kind(): OperationNodeKind;
    fn withSchema(schema_name: string): SchemableIdentifierNode;
    fn clone(allocator: std.mem.Allocator): !SchemableIdentifierNode;
}

export class TableNode {
    table: SchemableIdentifierNode,
    fn create(name: string): TableNode;
    fn createWithSchema(schema: string, name: string): TableNode;
    fn kind(): OperationNodeKind;
    fn tableName(): string;
    fn schemaName(): string?;
    fn withSchema(schema_name: string): TableNode;
    fn clone(allocator: std.mem.Allocator): !TableNode;
}

export class ColumnNode {
    column: IdentifierNode,
    fn create(name: string): ColumnNode;
    fn kind(): OperationNodeKind;
    fn columnName(): string;
    fn clone(allocator: std.mem.Allocator): !ColumnNode;
}

export class SelectAllNode {
    placeholder: u8,
    fn create(): SelectAllNode;
    fn kind(): OperationNodeKind;
}

export class ReferenceNode {
    table: TableNode?,
    column: ColumnNode?,
    is_select_all: bool,
    fn create(column: ColumnNode, table: TableNode?): ReferenceNode;
    fn createSelectAll(table: TableNode?): ReferenceNode;
    fn parse(ref_str: string): ReferenceNode;
    fn kind(): OperationNodeKind;
    fn clone(allocator: std.mem.Allocator): !ReferenceNode;
}

export class ValueNode {
    value: SqlValue,
    immediate: bool,
    fn create(value: SqlValue): ValueNode;
    fn createImmediate(value: SqlValue): ValueNode;
    fn kind(): OperationNodeKind;
    fn clone(allocator: std.mem.Allocator): !ValueNode;
}

export class PrimitiveValueListNode {
    values: &[]SqlValue,
    fn create(values: &[]SqlValue): PrimitiveValueListNode;
    fn kind(): OperationNodeKind;
    fn clone(allocator: std.mem.Allocator): !PrimitiveValueListNode;
}

export enum OperatorKind {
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
    Plus,
    Minus,
    Mul,
    Div,
    Mod,
    Exp,
    Concat,
    BitAnd,
    BitOr,
    BitXor,
    ShiftLeft,
    ShiftRight,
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
    Not,
    Exists,
    NotExists,
    Negate,
    BitNot,
    Custom
}

export class OperatorNode {
    operator: string,
    op_kind: OperatorKind,
    fn create(op: string): OperatorNode;
    fn kind(): OperationNodeKind;
    fn clone(allocator: std.mem.Allocator): !OperatorNode;
}

export fn classifyOperator(op: string): OperatorKind;
export fn isComparisonOperator(op: string): bool;
export fn isArithmeticOperator(op: string): bool;
export class RawNode {
    sql_fragments: &[]string,
    parameters: &[]CoreNodePtr,
    fn createWithSql(sql_text: string): RawNode;
    fn createWithSqlAlloc(allocator: std.mem.Allocator, sql_text: string): !RawNode;
    fn create(sql_fragments: &[]string, parameters: &[]CoreNodePtr): RawNode;
    fn kind(): OperationNodeKind;
}

export class AliasNode {
    node: CoreNodePtr,
    alias: CoreNodePtr,
    fn create(node: CoreNodePtr, alias: CoreNodePtr): AliasNode;
    fn kind(): OperationNodeKind;
}

export class SelectionNode {
    selection: CoreNodePtr,
    fn create(selection: CoreNodePtr): SelectionNode;
    fn kind(): OperationNodeKind;
}

export class ValueListNode {
    values: &[]CoreNodePtr,
    fn create(values: &[]CoreNodePtr): ValueListNode;
    fn kind(): OperationNodeKind;
}

export class UnaryOperationNode {
    operator: CoreNodePtr,
    operand: CoreNodePtr,
    fn create(operator: CoreNodePtr, operand: CoreNodePtr): UnaryOperationNode;
    fn kind(): OperationNodeKind;
}

export class BinaryOperationNode {
    left_operand: CoreNodePtr,
    operator: CoreNodePtr,
    right_operand: CoreNodePtr,
    fn create(left: CoreNodePtr, operator: CoreNodePtr, right: CoreNodePtr): BinaryOperationNode;
    fn kind(): OperationNodeKind;
}

export class ParensNode {
    node: CoreNodePtr,
    fn create(node: CoreNodePtr): ParensNode;
    fn kind(): OperationNodeKind;
}

export class AndNode {
    left: CoreNodePtr,
    right: CoreNodePtr,
    fn create(left: CoreNodePtr, right: CoreNodePtr): AndNode;
    fn kind(): OperationNodeKind;
}

export class OrNode {
    left: CoreNodePtr,
    right: CoreNodePtr,
    fn create(left: CoreNodePtr, right: CoreNodePtr): OrNode;
    fn kind(): OperationNodeKind;
}

export class WhereNode {
    where: CoreNodePtr,
    fn create(filter: CoreNodePtr): WhereNode;
    fn kind(): OperationNodeKind;
}

export class HavingNode {
    having: CoreNodePtr,
    fn create(filter: CoreNodePtr): HavingNode;
    fn kind(): OperationNodeKind;
}

export class FromNode {
    froms: &[]CoreNodePtr,
    fn create(froms: &[]CoreNodePtr): FromNode;
    fn kind(): OperationNodeKind;
}

export enum JoinType {
    InnerJoin,
    LeftJoin,
    RightJoin,
    FullJoin,
    CrossJoin,
    LateralInnerJoin,
    LateralLeftJoin,
    LateralCrossJoin,
    Using
}

export fn joinTypeSql(jt: JoinType): string;
export class OnNode {
    on: CoreNodePtr,
    fn create(on_expr: CoreNodePtr): OnNode;
    fn kind(): OperationNodeKind;
}

export class JoinNode {
    join_type: JoinType,
    table: CoreNodePtr,
    on: OnNode?,
    fn create(join_type: JoinType, table: CoreNodePtr): JoinNode;
    fn createWithOn(join_type: JoinType, table: CoreNodePtr, on_expr: CoreNodePtr): JoinNode;
    fn kind(): OperationNodeKind;
}

export enum OrderByDirection {
    Asc,
    Desc
}

export enum OrderByNulls {
    Default,
    First,
    Last
}

export class OrderByItemNode {
    expr: CoreNodePtr,
    direction: OrderByDirection?,
    nulls: OrderByNulls,
    collation: IdentifierNode?,
    fn create(expr: CoreNodePtr, direction: OrderByDirection?): OrderByItemNode;
    fn kind(): OperationNodeKind;
}

export class OrderByNode {
    items: &[]OrderByItemNode,
    fn create(items: &[]OrderByItemNode): OrderByNode;
    fn kind(): OperationNodeKind;
}

export class GroupByItemNode {
    group_by_expr: CoreNodePtr,
    fn create(expr: CoreNodePtr): GroupByItemNode;
    fn kind(): OperationNodeKind;
}

export class GroupByNode {
    items: &[]GroupByItemNode,
    fn create(items: &[]GroupByItemNode): GroupByNode;
    fn kind(): OperationNodeKind;
}

export class LimitNode {
    limit: CoreNodePtr,
    fn create(limit: CoreNodePtr): LimitNode;
    fn kind(): OperationNodeKind;
}

export class OffsetNode {
    offset: CoreNodePtr,
    fn create(offset: CoreNodePtr): OffsetNode;
    fn kind(): OperationNodeKind;
}

export enum FetchModifier {
    Only,
    WithTies
}

export class FetchNode {
    row_count: CoreNodePtr,
    modifier: FetchModifier,
    fn create(row_count: CoreNodePtr, modifier: FetchModifier): FetchNode;
    fn kind(): OperationNodeKind;
}

export class TopNode {
    expression: i64,
    percent: bool,
    with_ties: bool,
    fn create(expression: i64): TopNode;
    fn createWithModifiers(expression: i64, percent: bool, with_ties: bool): TopNode;
    fn kind(): OperationNodeKind;
}

export class DistinctOnNode {
    selections: &[]CoreNodePtr,
    fn create(selections: &[]CoreNodePtr): DistinctOnNode;
    fn kind(): OperationNodeKind;
}

export class ReturningNode {
    selections: &[]SelectionNode,
    fn create(selections: &[]SelectionNode): ReturningNode;
    fn kind(): OperationNodeKind;
}

export class OutputNode {
    selections: &[]SelectionNode,
    fn create(selections: &[]SelectionNode): OutputNode;
    fn kind(): OperationNodeKind;
}

export enum SelectModifierKind {
    ForUpdate,
    ForShare,
    ForKeyShare,
    ForNoKeyUpdate,
    SkipLocked,
    NoWait,
    Distinct,
    Raw
}

export class SelectModifierNode {
    modifier: SelectModifierKind,
    of_tables: &[]CoreNodePtr,
    raw_modifier: RawNode?,
    fn create(modifier: SelectModifierKind): SelectModifierNode;
    fn createWithOf(modifier: SelectModifierKind, of_tables: &[]CoreNodePtr): SelectModifierNode;
    fn createRaw(raw: RawNode): SelectModifierNode;
    fn kind(): OperationNodeKind;
}

export class SubqueryNode {
    sql_text: string,
    parameters: &[]SqlValue,
    parenthesized: bool,
    fn create(sql_text: string, parameters: &[]SqlValue): SubqueryNode;
    fn kind(): OperationNodeKind;
}

export class CoreNode {
    kind: OperationNodeKind,
    identifier: IdentifierNode,
    schemable_identifier: SchemableIdentifierNode,
    table: TableNode,
    column: ColumnNode,
    reference: ReferenceNode,
    alias_node: AliasNode?,
    selection: SelectionNode?,
    select_all: SelectAllNode,
    value_node: ValueNode,
    value_list: ValueListNode,
    primitive_value_list: PrimitiveValueListNode,
    raw_node: RawNode,
    operator_node: OperatorNode,
    unary_op: UnaryOperationNode?,
    binary_op: BinaryOperationNode?,
    parens: ParensNode?,
    and_node: AndNode?,
    or_node: OrNode?,
    where_node: WhereNode?,
    having_node: HavingNode?,
    from_node: FromNode,
    join_node: JoinNode?,
    on_node: OnNode?,
    order_by: OrderByNode,
    order_by_item: OrderByItemNode?,
    group_by: GroupByNode,
    group_by_item: GroupByItemNode?,
    limit_node: LimitNode?,
    offset_node: OffsetNode?,
    fetch_node: FetchNode?,
    top_node: TopNode,
    distinct_on: DistinctOnNode,
    returning_node: ReturningNode,
    output_node: OutputNode,
    select_modifier: SelectModifierNode,
    subquery: SubqueryNode,
    fn allocIdentifier(allocator: std.mem.Allocator, name: string): !CoreNodePtr;
    fn allocSchemableIdentifier(allocator: std.mem.Allocator, node: SchemableIdentifierNode): !CoreNodePtr;
    fn allocTable(allocator: std.mem.Allocator, table: TableNode): !CoreNodePtr;
    fn allocColumn(allocator: std.mem.Allocator, col: ColumnNode): !CoreNodePtr;
    fn allocReference(allocator: std.mem.Allocator, ref_node: ReferenceNode): !CoreNodePtr;
    fn allocReferenceStr(allocator: std.mem.Allocator, ref_str: string): !CoreNodePtr;
    fn allocAlias(allocator: std.mem.Allocator, node: CoreNodePtr, alias_name: string): !CoreNodePtr;
    fn allocAliasNode(allocator: std.mem.Allocator, node: CoreNodePtr, alias_ptr: CoreNodePtr): !CoreNodePtr;
    fn allocSelection(allocator: std.mem.Allocator, expr: CoreNodePtr): !CoreNodePtr;
    fn allocSelectAll(allocator: std.mem.Allocator): !CoreNodePtr;
    fn allocValue(allocator: std.mem.Allocator, val: SqlValue): !CoreNodePtr;
    fn allocImmediateValue(allocator: std.mem.Allocator, val: SqlValue): !CoreNodePtr;
    fn allocValueList(allocator: std.mem.Allocator, values: &[]CoreNodePtr): !CoreNodePtr;
    fn allocPrimitiveValueList(allocator: std.mem.Allocator, values: &[]SqlValue): !CoreNodePtr;
    fn allocRawSql(allocator: std.mem.Allocator, sql_text: string): !CoreNodePtr;
    fn allocRaw(allocator: std.mem.Allocator, fragments: &[]string, params: &[]CoreNodePtr): !CoreNodePtr;
    fn allocOperator(allocator: std.mem.Allocator, op: string): !CoreNodePtr;
    fn allocUnaryOp(allocator: std.mem.Allocator, op: string, operand: CoreNodePtr): !CoreNodePtr;
    fn allocBinaryOp(allocator: std.mem.Allocator, left: CoreNodePtr, op: string, right: CoreNodePtr): !CoreNodePtr;
    fn allocBinaryOpNode(allocator: std.mem.Allocator, left: CoreNodePtr, op_node: CoreNodePtr, right: CoreNodePtr): !CoreNodePtr;
    fn allocParens(allocator: std.mem.Allocator, inner: CoreNodePtr): !CoreNodePtr;
    fn allocAnd(allocator: std.mem.Allocator, left: CoreNodePtr, right: CoreNodePtr): !CoreNodePtr;
    fn allocOr(allocator: std.mem.Allocator, left: CoreNodePtr, right: CoreNodePtr): !CoreNodePtr;
    fn allocWhere(allocator: std.mem.Allocator, filter: CoreNodePtr): !CoreNodePtr;
    fn allocHaving(allocator: std.mem.Allocator, filter: CoreNodePtr): !CoreNodePtr;
    fn allocSubquery(allocator: std.mem.Allocator, sql_text: string, params: &[]SqlValue): !CoreNodePtr;
    fn clone(allocator: std.mem.Allocator): !CoreNodePtr;
}

export class AliasedString {
    base: string,
    alias: string?,
}

export fn splitAliasString(raw: string): AliasedString;
export fn parseTableExpression(allocator: std.mem.Allocator, expr: string): !CoreNodePtr;
export fn parseSelectExpression(allocator: std.mem.Allocator, expr: string): !SelectionNode;
export fn parseReferenceExpression(allocator: std.mem.Allocator, expr: string): !CoreNodePtr;
export fn combineWithAnd(allocator: std.mem.Allocator, existing: CoreNodePtr?, next: CoreNodePtr): !CoreNodePtr;
export fn combineWithOr(allocator: std.mem.Allocator, existing: CoreNodePtr?, next: CoreNodePtr): !CoreNodePtr;
export fn cloneCoreNodeSlice(allocator: std.mem.Allocator, nodes: &[]CoreNodePtr): !&[]CoreNodePtr;
export fn cloneSelectionSlice(allocator: std.mem.Allocator, sels: &[]SelectionNode): !&[]SelectionNode;
export fn cloneJoinSlice(allocator: std.mem.Allocator, joins: &[]JoinNode): !&[]JoinNode;
export fn cloneOrderByItemSlice(allocator: std.mem.Allocator, items: &[]OrderByItemNode): !&[]OrderByItemNode;
export fn cloneGroupByItemSlice(allocator: std.mem.Allocator, items: &[]GroupByItemNode): !&[]GroupByItemNode;
export fn appendCoreNode(allocator: std.mem.Allocator, items: &[]CoreNodePtr, item: CoreNodePtr): !&[]CoreNodePtr;
export fn appendSelection(allocator: std.mem.Allocator, items: &[]SelectionNode, item: SelectionNode): !&[]SelectionNode;
export fn appendJoin(allocator: std.mem.Allocator, items: &[]JoinNode, item: JoinNode): !&[]JoinNode;
export fn appendOrderByItem(allocator: std.mem.Allocator, items: &[]OrderByItemNode, item: OrderByItemNode): !&[]OrderByItemNode;
export fn appendGroupByItem(allocator: std.mem.Allocator, items: &[]GroupByItemNode, item: GroupByItemNode): !&[]GroupByItemNode;
export fn appendSelectModifier(allocator: std.mem.Allocator, items: &[]SelectModifierNode, item: SelectModifierNode): !&[]SelectModifierNode;
export fn joinNodesEqual(a: JoinNode, b: JoinNode): bool;
export fn coreNodesEqual(a: CoreNodePtr, b: CoreNodePtr): bool;
export class CommonTableExpressionNameNode {
    table: TableNode,
    columns: (&[]ColumnNode)?,
    fn create(table_name: string): CommonTableExpressionNameNode;
    fn createWithColumns(table_name: string, columns: &[]ColumnNode): CommonTableExpressionNameNode;
    fn kind(): OperationNodeKind;
    fn clone(allocator: std.mem.Allocator): !CommonTableExpressionNameNode;
}

export class CommonTableExpressionNode {
    name: CommonTableExpressionNameNode,
    expression: CoreNodePtr,
    materialized: bool?,
    fn create(name: CommonTableExpressionNameNode, expression: CoreNodePtr): CommonTableExpressionNode;
    fn createMaterialized(name: CommonTableExpressionNameNode, expression: CoreNodePtr, materialized: bool): CommonTableExpressionNode;
    fn kind(): OperationNodeKind;
    fn clone(allocator: std.mem.Allocator): !CommonTableExpressionNode;
}

export class WithNode {
    expressions: &[]CommonTableExpressionNode,
    recursive: bool,
    fn create(expressions: &[]CommonTableExpressionNode, recursive: bool): WithNode;
    fn kind(): OperationNodeKind;
    fn clone(allocator: std.mem.Allocator): !WithNode;
    fn withExpression(allocator: std.mem.Allocator, expr: CommonTableExpressionNode, recursive: bool): !WithNode;
}

export enum SetOperatorKind {
    Union,
    Intersect,
    Except
}

export fn setOperatorSql(op: SetOperatorKind): string;
export class SetOperationNode {
    operator: SetOperatorKind,
    expression: CoreNodePtr,
    all: bool,
    fn create(operator: SetOperatorKind, expression: CoreNodePtr, all: bool): SetOperationNode;
    fn kind(): OperationNodeKind;
    fn clone(allocator: std.mem.Allocator): !SetOperationNode;
}

export class WhenNode {
    condition: CoreNodePtr,
    result: CoreNodePtr?,
    fn create(condition: CoreNodePtr): WhenNode;
    fn createWithResult(condition: CoreNodePtr, result: CoreNodePtr): WhenNode;
    fn kind(): OperationNodeKind;
    fn clone(allocator: std.mem.Allocator): !WhenNode;
}

export class CaseNode {
    value: CoreNodePtr?,
    when_clauses: &[]WhenNode,
    else_expr: CoreNodePtr?,
    is_statement: bool,
    fn create(value: CoreNodePtr?): CaseNode;
    fn kind(): OperationNodeKind;
    fn clone(allocator: std.mem.Allocator): !CaseNode;
    fn cloneWithWhen(allocator: std.mem.Allocator, when_node: WhenNode): !CaseNode;
    fn cloneWithElse(else_expr: CoreNodePtr): CaseNode;
}

export class OverNode {
    order_by: OrderByNode?,
    partition_by: (&[]CoreNodePtr)?,
    fn create(): OverNode;
    fn kind(): OperationNodeKind;
    fn clone(allocator: std.mem.Allocator): !OverNode;
}

export class AggregateFunctionNode {
    func: string,
    aggregated: &[]CoreNodePtr,
    distinct: bool,
    order_by: OrderByNode?,
    within_group: OrderByNode?,
    filter: WhereNode?,
    over: OverNode?,
    fn create(func: string, aggregated: &[]CoreNodePtr): AggregateFunctionNode;
    fn kind(): OperationNodeKind;
    fn clone(allocator: std.mem.Allocator): !AggregateFunctionNode;
}

export class CastNode {
    expression: CoreNodePtr,
    data_type: string,
    fn create(expression: CoreNodePtr, data_type: string): CastNode;
    fn kind(): OperationNodeKind;
    fn clone(allocator: std.mem.Allocator): !CastNode;
}

export class CollateNode {
    collation: IdentifierNode,
    fn create(collation: string): CollateNode;
    fn kind(): OperationNodeKind;
    fn clone(allocator: std.mem.Allocator): !CollateNode;
}

export enum JsonPathLegType {
    Member,
    ArrayLocation
}

export class JsonPathLegNode {
    leg_type: JsonPathLegType,
    value: string,
    array_index: i64,
    fn createMember(key: string): JsonPathLegNode;
    fn createArrayLocation(idx: i64): JsonPathLegNode;
    fn kind(): OperationNodeKind;
    fn clone(allocator: std.mem.Allocator): !JsonPathLegNode;
}

export enum JsonOperatorKind {
    Arrow,
    ArrowText,
    HashArrow,
    HashArrowText
}

export class JsonPathNode {
    in_operator: JsonOperatorKind?,
    path_legs: &[]JsonPathLegNode,
    fn create(in_operator: JsonOperatorKind?): JsonPathNode;
    fn kind(): OperationNodeKind;
    fn cloneWithLeg(allocator: std.mem.Allocator, leg: JsonPathLegNode): !JsonPathNode;
    fn clone(allocator: std.mem.Allocator): !JsonPathNode;
}

export class JsonReferenceNode {
    reference: ReferenceNode,
    traversal: JsonPathNode,
    fn create(reference: ReferenceNode, traversal: JsonPathNode): JsonReferenceNode;
    fn kind(): OperationNodeKind;
    fn clone(allocator: std.mem.Allocator): !JsonReferenceNode;
}

export enum ExplainFormat {
    Default,
    Text,
    Xml,
    Json,
    Yaml
}

export fn explainFormatSql(fmt: ExplainFormat): string;
export class ExplainNode {
    format: ExplainFormat,
    options: RawNode?,
    fn create(format: ExplainFormat, options: RawNode?): ExplainNode;
    fn kind(): OperationNodeKind;
}

export class DefaultInsertValueNode {
    placeholder: u8,
    fn create(): DefaultInsertValueNode;
    fn kind(): OperationNodeKind;
}

export class MatchedNode {
    not_matched: bool,
    by_source: bool,
    fn create(not_matched: bool, by_source: bool): MatchedNode;
    fn kind(): OperationNodeKind;
}

export class UsingNode {
    tables: &[]CoreNodePtr,
    fn create(tables: &[]CoreNodePtr): UsingNode;
    fn kind(): OperationNodeKind;
    fn clone(allocator: std.mem.Allocator): !UsingNode;
}

export class ValuesNode {
    rows: &[]CoreNodePtr,
    fn create(rows: &[]CoreNodePtr): ValuesNode;
    fn kind(): OperationNodeKind;
    fn clone(allocator: std.mem.Allocator): !ValuesNode;
}

export class ColumnUpdateNode {
    column: CoreNodePtr,
    value: CoreNodePtr,
    fn create(column: CoreNodePtr, value: CoreNodePtr): ColumnUpdateNode;
    fn kind(): OperationNodeKind;
    fn clone(allocator: std.mem.Allocator): !ColumnUpdateNode;
}

export class OnConflictNode {
    columns: (&[]ColumnNode)?,
    constraint: IdentifierNode?,
    index_expression: CoreNodePtr?,
    index_where: WhereNode?,
    updates: (&[]ColumnUpdateNode)?,
    update_where: WhereNode?,
    do_nothing: bool,
    fn create(): OnConflictNode;
    fn kind(): OperationNodeKind;
    fn clone(allocator: std.mem.Allocator): !OnConflictNode;
}

export class OnDuplicateKeyNode {
    updates: &[]ColumnUpdateNode,
    fn create(updates: &[]ColumnUpdateNode): OnDuplicateKeyNode;
    fn kind(): OperationNodeKind;
    fn clone(allocator: std.mem.Allocator): !OnDuplicateKeyNode;
}

export class SelectQueryNode {
    from: FromNode?,
    selections: &[]SelectionNode,
    distinct_on: DistinctOnNode?,
    joins: &[]JoinNode,
    group_by: GroupByNode?,
    order_by: OrderByNode?,
    where: WhereNode?,
    front_modifiers: &[]SelectModifierNode,
    end_modifiers: &[]SelectModifierNode,
    limit: LimitNode?,
    offset: OffsetNode?,
    with_node: WithNode?,
    having: HavingNode?,
    explain: ExplainNode?,
    set_operations: &[]SetOperationNode,
    top: TopNode?,
    fetch: FetchNode?,
    fn create(): SelectQueryNode;
    fn createFrom(from_items: &[]CoreNodePtr): SelectQueryNode;
    fn kind(): OperationNodeKind;
    fn cloneWithSelection(allocator: std.mem.Allocator, sel: SelectionNode): !SelectQueryNode;
    fn cloneWithSelections(allocator: std.mem.Allocator, sels: &[]SelectionNode): !SelectQueryNode;
    fn cloneWithJoin(allocator: std.mem.Allocator, join_node: JoinNode): !SelectQueryNode;
    fn cloneWithWhere(allocator: std.mem.Allocator, filter: CoreNodePtr): !SelectQueryNode;
    fn cloneWithHaving(allocator: std.mem.Allocator, filter: CoreNodePtr): !SelectQueryNode;
    fn cloneWithOrderByItem(allocator: std.mem.Allocator, item: OrderByItemNode): !SelectQueryNode;
    fn cloneWithGroupByItem(allocator: std.mem.Allocator, item: GroupByItemNode): !SelectQueryNode;
    fn cloneWithFrontModifier(allocator: std.mem.Allocator, modifier: SelectModifierNode): !SelectQueryNode;
    fn cloneWithEndModifier(allocator: std.mem.Allocator, modifier: SelectModifierNode): !SelectQueryNode;
    fn cloneWithSetOperation(allocator: std.mem.Allocator, set_op: SetOperationNode): !SelectQueryNode;
    fn cloneWithLimit(limit_node: LimitNode): SelectQueryNode;
    fn cloneWithOffset(offset_node: OffsetNode): SelectQueryNode;
    fn cloneWithTop(top_node: TopNode): SelectQueryNode;
    fn cloneWithFetch(fetch_node: FetchNode): SelectQueryNode;
    fn cloneWithDistinctOn(distinct_on: DistinctOnNode): SelectQueryNode;
    fn cloneWithCte(allocator: std.mem.Allocator, cte: CommonTableExpressionNode, recursive: bool): !SelectQueryNode;
    fn clone(allocator: std.mem.Allocator): !SelectQueryNode;
}

export class InsertQueryNode {
    into: TableNode?,
    columns: &[]ColumnNode,
    values: CoreNodePtr?,
    values_node: ValuesNode?,
    default_values: bool,
    returning: ReturningNode?,
    output: OutputNode?,
    on_conflict: OnConflictNode?,
    on_duplicate_key: OnDuplicateKeyNode?,
    with_node: WithNode?,
    ignore: bool,
    replace: bool,
    or_ignore: bool,
    or_replace: bool,
    explain: ExplainNode?,
    top: TopNode?,
    end_modifiers: &[]RawNode,
    fn create(into: TableNode): InsertQueryNode;
    fn createReplace(into: TableNode): InsertQueryNode;
    fn kind(): OperationNodeKind;
    fn clone(allocator: std.mem.Allocator): !InsertQueryNode;
}

export class UpdateQueryNode {
    table: CoreNodePtr?,
    from: FromNode?,
    joins: &[]JoinNode,
    where: WhereNode?,
    updates: &[]ColumnUpdateNode,
    returning: ReturningNode?,
    output: OutputNode?,
    with_node: WithNode?,
    explain: ExplainNode?,
    order_by: OrderByNode?,
    limit: LimitNode?,
    top: TopNode?,
    end_modifiers: &[]RawNode,
    fn create(table: CoreNodePtr): UpdateQueryNode;
    fn kind(): OperationNodeKind;
    fn clone(allocator: std.mem.Allocator): !UpdateQueryNode;
}

export class DeleteQueryNode {
    from: FromNode,
    using: UsingNode?,
    joins: &[]JoinNode,
    where: WhereNode?,
    returning: ReturningNode?,
    output: OutputNode?,
    with_node: WithNode?,
    explain: ExplainNode?,
    order_by: OrderByNode?,
    limit: LimitNode?,
    top: TopNode?,
    end_modifiers: &[]RawNode,
    fn create(from_tables: &[]CoreNodePtr): DeleteQueryNode;
    fn kind(): OperationNodeKind;
    fn clone(allocator: std.mem.Allocator): !DeleteQueryNode;
}

export enum MergeActionKind {
    Delete,
    DoNothing,
    UpdateSet,
    InsertValues,
    InsertDefaultValues
}

export class MergeWhenClause {
    matched: MatchedNode,
    condition: CoreNodePtr?,
    action: MergeActionKind,
    updates: &[]ColumnUpdateNode,
    insert_columns: &[]ColumnNode,
    insert_values: &[]CoreNodePtr,
    fn create(matched: MatchedNode, condition: CoreNodePtr?, action: MergeActionKind): MergeWhenClause;
    fn clone(allocator: std.mem.Allocator): !MergeWhenClause;
}

export class MergeQueryNode {
    into: CoreNodePtr,
    using: JoinNode?,
    whens: &[]MergeWhenClause,
    returning: ReturningNode?,
    output: OutputNode?,
    with_node: WithNode?,
    top: TopNode?,
    explain: ExplainNode?,
    fn create(into: CoreNodePtr): MergeQueryNode;
    fn kind(): OperationNodeKind;
    fn clone(allocator: std.mem.Allocator): !MergeQueryNode;
}

export class DmlNode {
    kind: OperationNodeKind,
    select_query: SelectQueryNode?,
    insert_query: InsertQueryNode?,
    update_query: UpdateQueryNode?,
    delete_query: DeleteQueryNode?,
    merge_query: MergeQueryNode?,
    case_node: CaseNode?,
    aggregate_fn: AggregateFunctionNode?,
    cast_node: CastNode?,
    json_ref: JsonReferenceNode?,
    collate_node: CollateNode?,
    fn fromSelect(q: SelectQueryNode): DmlNode;
    fn fromInsert(q: InsertQueryNode): DmlNode;
    fn fromUpdate(q: UpdateQueryNode): DmlNode;
    fn fromDelete(q: DeleteQueryNode): DmlNode;
    fn fromMerge(q: MergeQueryNode): DmlNode;
    fn fromCase(c: CaseNode): DmlNode;
    fn fromAggregate(a: AggregateFunctionNode): DmlNode;
    fn fromCast(c: CastNode): DmlNode;
    fn fromJsonReference(j: JsonReferenceNode): DmlNode;
    fn fromCollate(c: CollateNode): DmlNode;
}

export enum OnModifyForeignAction {
    NoAction,
    Restrict,
    Cascade,
    SetNull,
    SetDefault
}

export fn foreignActionSql(action: OnModifyForeignAction): string;
export class DataTypeNode {
    data_type: string,
    params: (&[]string)?,
    fn create(data_type: string): DataTypeNode;
    fn createWithParams(data_type: string, params: &[]string): DataTypeNode;
    fn kind(): OperationNodeKind;
    fn clone(allocator: std.mem.Allocator): !DataTypeNode;
}

export class DefaultValueNode {
    default_value: CoreNodePtr,
    fn create(default_value: CoreNodePtr): DefaultValueNode;
    fn kind(): OperationNodeKind;
    fn clone(allocator: std.mem.Allocator): !DefaultValueNode;
}

export class GeneratedNode {
    by_default: bool,
    always: bool,
    identity: bool,
    stored: bool,
    expression: CoreNodePtr?,
    fn createAlwaysAs(expr: CoreNodePtr, stored: bool): GeneratedNode;
    fn createAlwaysAsIdentity(): GeneratedNode;
    fn createByDefaultAsIdentity(): GeneratedNode;
    fn kind(): OperationNodeKind;
    fn clone(allocator: std.mem.Allocator): !GeneratedNode;
}

export class ReferencesNode {
    table: TableNode,
    columns: &[]ColumnNode,
    on_delete: OnModifyForeignAction?,
    on_update: OnModifyForeignAction?,
    fn create(table: TableNode, columns: &[]ColumnNode): ReferencesNode;
    fn kind(): OperationNodeKind;
    fn clone(allocator: std.mem.Allocator): !ReferencesNode;
}

export class PrimaryKeyConstraintNode {
    columns: &[]ColumnNode,
    name: IdentifierNode?,
    deferrable: bool?,
    initially_deferred: bool?,
    fn create(columns: &[]ColumnNode, name: IdentifierNode?): PrimaryKeyConstraintNode;
    fn kind(): OperationNodeKind;
    fn clone(allocator: std.mem.Allocator): !PrimaryKeyConstraintNode;
}

export class UniqueConstraintNode {
    columns: &[]ColumnNode,
    name: IdentifierNode?,
    nulls_not_distinct: bool,
    deferrable: bool?,
    initially_deferred: bool?,
    fn create(columns: &[]ColumnNode, name: IdentifierNode?): UniqueConstraintNode;
    fn kind(): OperationNodeKind;
    fn clone(allocator: std.mem.Allocator): !UniqueConstraintNode;
}

export class ForeignKeyConstraintNode {
    columns: &[]ColumnNode,
    references: ReferencesNode,
    name: IdentifierNode?,
    on_delete: OnModifyForeignAction?,
    on_update: OnModifyForeignAction?,
    deferrable: bool?,
    initially_deferred: bool?,
    fn create(columns: &[]ColumnNode, references: ReferencesNode, name: IdentifierNode?): ForeignKeyConstraintNode;
    fn kind(): OperationNodeKind;
    fn clone(allocator: std.mem.Allocator): !ForeignKeyConstraintNode;
}

export class CheckConstraintNode {
    expression: CoreNodePtr,
    name: IdentifierNode?,
    fn create(expression: CoreNodePtr, name: IdentifierNode?): CheckConstraintNode;
    fn kind(): OperationNodeKind;
    fn clone(allocator: std.mem.Allocator): !CheckConstraintNode;
}

export enum ConstraintKind {
    PrimaryKey,
    Unique,
    ForeignKey,
    Check
}

export class ConstraintNode {
    constraint_kind: ConstraintKind,
    primary_key: PrimaryKeyConstraintNode?,
    unique: UniqueConstraintNode?,
    foreign_key: ForeignKeyConstraintNode?,
    check: CheckConstraintNode?,
    fn fromPrimaryKey(pk: PrimaryKeyConstraintNode): ConstraintNode;
    fn fromUnique(uq: UniqueConstraintNode): ConstraintNode;
    fn fromForeignKey(fk: ForeignKeyConstraintNode): ConstraintNode;
    fn fromCheck(ck: CheckConstraintNode): ConstraintNode;
    fn kind(): OperationNodeKind;
    fn clone(allocator: std.mem.Allocator): !ConstraintNode;
}

export class ColumnDefinitionNode {
    column: ColumnNode,
    data_type: DataTypeNode,
    references: ReferencesNode?,
    primary_key: bool,
    auto_increment: bool,
    unique: bool,
    not_null: bool,
    unsigned: bool,
    default_to: DefaultValueNode?,
    check: CheckConstraintNode?,
    generated: GeneratedNode?,
    nulls_not_distinct: bool,
    front_modifiers: &[]RawNode,
    end_modifiers: &[]RawNode,
    fn create(column_name: string, data_type: string): ColumnDefinitionNode;
    fn kind(): OperationNodeKind;
    fn clone(allocator: std.mem.Allocator): !ColumnDefinitionNode;
}

export class CreateTableNode {
    table: TableNode,
    columns: &[]ColumnDefinitionNode,
    constraints: &[]ConstraintNode,
    temporary: bool,
    if_not_exists: bool,
    on_commit: string?,
    front_modifiers: &[]RawNode,
    end_modifiers: &[]RawNode,
    select_query_sql: string?,
    fn create(table: TableNode): CreateTableNode;
    fn kind(): OperationNodeKind;
    fn cloneWithColumn(allocator: std.mem.Allocator, col: ColumnDefinitionNode): !CreateTableNode;
    fn cloneWithConstraint(allocator: std.mem.Allocator, c: ConstraintNode): !CreateTableNode;
    fn clone(allocator: std.mem.Allocator): !CreateTableNode;
}

export class DropTableNode {
    table: TableNode,
    if_exists: bool,
    cascade: bool,
    fn create(table: TableNode): DropTableNode;
    fn kind(): OperationNodeKind;
    fn clone(allocator: std.mem.Allocator): !DropTableNode;
}

export class AddColumnNode {
    column: ColumnDefinitionNode,
    fn create(column: ColumnDefinitionNode): AddColumnNode;
    fn kind(): OperationNodeKind;
    fn clone(allocator: std.mem.Allocator): !AddColumnNode;
}

export class DropColumnNode {
    column: ColumnNode,
    if_exists: bool,
    cascade: bool,
    fn create(column: ColumnNode): DropColumnNode;
    fn kind(): OperationNodeKind;
    fn clone(allocator: std.mem.Allocator): !DropColumnNode;
}

export class RenameColumnNode {
    column: ColumnNode,
    rename_to: ColumnNode,
    fn create(column: ColumnNode, rename_to: ColumnNode): RenameColumnNode;
    fn kind(): OperationNodeKind;
    fn clone(allocator: std.mem.Allocator): !RenameColumnNode;
}

export class AlterColumnNode {
    column: ColumnNode,
    data_type: DataTypeNode?,
    data_type_expression: CoreNodePtr?,
    set_default: CoreNodePtr?,
    drop_default: bool,
    set_not_null: bool,
    drop_not_null: bool,
    fn create(column: ColumnNode): AlterColumnNode;
    fn kind(): OperationNodeKind;
    fn clone(allocator: std.mem.Allocator): !AlterColumnNode;
}

export class ModifyColumnNode {
    column: ColumnDefinitionNode,
    fn create(column: ColumnDefinitionNode): ModifyColumnNode;
    fn kind(): OperationNodeKind;
    fn clone(allocator: std.mem.Allocator): !ModifyColumnNode;
}

export class AddConstraintNode {
    constraint: ConstraintNode,
    fn create(constraint: ConstraintNode): AddConstraintNode;
    fn kind(): OperationNodeKind;
    fn clone(allocator: std.mem.Allocator): !AddConstraintNode;
}

export class DropConstraintNode {
    constraint_name: IdentifierNode,
    if_exists: bool,
    cascade: bool,
    fn create(name: string): DropConstraintNode;
    fn kind(): OperationNodeKind;
    fn clone(allocator: std.mem.Allocator): !DropConstraintNode;
}

export class AddIndexNode {
    name: IdentifierNode,
    columns: &[]CoreNodePtr,
    unique: bool,
    using: RawNode?,
    if_not_exists: bool,
    fn create(name: string): AddIndexNode;
    fn kind(): OperationNodeKind;
    fn clone(allocator: std.mem.Allocator): !AddIndexNode;
}

export class DropIndexAlterNode {
    name: IdentifierNode,
    if_exists: bool,
    fn create(name: string): DropIndexAlterNode;
    fn kind(): OperationNodeKind;
    fn clone(allocator: std.mem.Allocator): !DropIndexAlterNode;
}

export enum AlterTableColumnAlterationKind {
    AddColumn,
    DropColumn,
    RenameColumn,
    AlterColumn,
    ModifyColumn,
    AddConstraint,
    DropConstraint,
    AddIndex,
    DropIndex
}

export class AlterTableAlteration {
    kind: AlterTableColumnAlterationKind,
    add_column: AddColumnNode?,
    drop_column: DropColumnNode?,
    rename_column: RenameColumnNode?,
    alter_column: AlterColumnNode?,
    modify_column: ModifyColumnNode?,
    add_constraint: AddConstraintNode?,
    drop_constraint: DropConstraintNode?,
    add_index: AddIndexNode?,
    drop_index: DropIndexAlterNode?,
    fn clone(allocator: std.mem.Allocator): !AlterTableAlteration;
}

export class AlterTableNode {
    table: TableNode,
    rename_to: TableNode?,
    set_schema: IdentifierNode?,
    column_alterations: &[]AlterTableAlteration,
    fn create(table: TableNode): AlterTableNode;
    fn kind(): OperationNodeKind;
    fn cloneWithAlteration(allocator: std.mem.Allocator, alt: AlterTableAlteration): !AlterTableNode;
    fn clone(allocator: std.mem.Allocator): !AlterTableNode;
}

export class CreateIndexNode {
    name: IdentifierNode,
    table: TableNode?,
    expression: CoreNodePtr?,
    columns: &[]CoreNodePtr,
    unique: bool,
    using: RawNode?,
    if_not_exists: bool,
    where: WhereNode?,
    nulls_not_distinct: bool,
    fn create(name: string): CreateIndexNode;
    fn kind(): OperationNodeKind;
    fn clone(allocator: std.mem.Allocator): !CreateIndexNode;
}

export class DropIndexNode {
    name: SchemableIdentifierNode,
    table: TableNode?,
    if_exists: bool,
    cascade: bool,
    fn create(name: string): DropIndexNode;
    fn kind(): OperationNodeKind;
    fn clone(allocator: std.mem.Allocator): !DropIndexNode;
}

export class CreateSchemaNode {
    schema: IdentifierNode,
    if_not_exists: bool,
    fn create(schema: string): CreateSchemaNode;
    fn kind(): OperationNodeKind;
    fn clone(allocator: std.mem.Allocator): !CreateSchemaNode;
}

export class DropSchemaNode {
    schema: IdentifierNode,
    if_exists: bool,
    cascade: bool,
    fn create(schema: string): DropSchemaNode;
    fn kind(): OperationNodeKind;
    fn clone(allocator: std.mem.Allocator): !DropSchemaNode;
}

export class CreateViewNode {
    name: SchemableIdentifierNode,
    temporary: bool,
    or_replace: bool,
    if_not_exists: bool,
    materialized: bool,
    columns: (&[]ColumnNode)?,
    as_query_sql: string?,
    fn create(name: string): CreateViewNode;
    fn kind(): OperationNodeKind;
    fn clone(allocator: std.mem.Allocator): !CreateViewNode;
}

export class DropViewNode {
    name: SchemableIdentifierNode,
    if_exists: bool,
    materialized: bool,
    cascade: bool,
    fn create(name: string): DropViewNode;
    fn kind(): OperationNodeKind;
    fn clone(allocator: std.mem.Allocator): !DropViewNode;
}

export class RefreshMaterializedViewNode {
    name: SchemableIdentifierNode,
    concurrently: bool,
    with_no_data: bool,
    fn create(name: string): RefreshMaterializedViewNode;
    fn kind(): OperationNodeKind;
    fn clone(allocator: std.mem.Allocator): !RefreshMaterializedViewNode;
}

export class CreateTypeNode {
    name: SchemableIdentifierNode,
    enum_values: (&[]string)?,
    fn create(name: string): CreateTypeNode;
    fn kind(): OperationNodeKind;
    fn clone(allocator: std.mem.Allocator): !CreateTypeNode;
}

export class DropTypeNode {
    name: SchemableIdentifierNode,
    if_exists: bool,
    fn create(name: string): DropTypeNode;
    fn kind(): OperationNodeKind;
    fn clone(allocator: std.mem.Allocator): !DropTypeNode;
}

export class ListNode {
    items: &[]CoreNodePtr,
    fn create(items: &[]CoreNodePtr): ListNode;
    fn kind(): OperationNodeKind;
    fn clone(allocator: std.mem.Allocator): !ListNode;
}

export class DdlNode {
    kind: OperationNodeKind,
    create_table: CreateTableNode?,
    alter_table: AlterTableNode?,
    drop_table: DropTableNode?,
    create_index: CreateIndexNode?,
    drop_index: DropIndexNode?,
    create_schema: CreateSchemaNode?,
    drop_schema: DropSchemaNode?,
    create_view: CreateViewNode?,
    drop_view: DropViewNode?,
    refresh_materialized_view: RefreshMaterializedViewNode?,
    create_type: CreateTypeNode?,
    drop_type: DropTypeNode?,
    fn fromCreateTable(n: CreateTableNode): DdlNode;
    fn fromAlterTable(n: AlterTableNode): DdlNode;
    fn fromDropTable(n: DropTableNode): DdlNode;
    fn fromCreateIndex(n: CreateIndexNode): DdlNode;
    fn fromDropIndex(n: DropIndexNode): DdlNode;
    fn fromCreateSchema(n: CreateSchemaNode): DdlNode;
    fn fromDropSchema(n: DropSchemaNode): DdlNode;
    fn fromCreateView(n: CreateViewNode): DdlNode;
    fn fromDropView(n: DropViewNode): DdlNode;
    fn fromRefreshMaterializedView(n: RefreshMaterializedViewNode): DdlNode;
    fn fromCreateType(n: CreateTypeNode): DdlNode;
    fn fromDropType(n: DropTypeNode): DdlNode;
}

export enum OperationNodeCategory {
    Core,
    Dml,
    Ddl
}

export class OperationNode {
    category: OperationNodeCategory,
    kind: OperationNodeKind,
    core: CoreNodePtr?,
    dml: DmlNode?,
    ddl: DdlNode?,
    fn fromCore(node: CoreNodePtr): OperationNode;
    fn fromSelect(q: SelectQueryNode): OperationNode;
    fn fromInsert(q: InsertQueryNode): OperationNode;
    fn fromUpdate(q: UpdateQueryNode): OperationNode;
    fn fromDelete(q: DeleteQueryNode): OperationNode;
    fn fromMerge(q: MergeQueryNode): OperationNode;
    fn fromDml(d: DmlNode): OperationNode;
    fn fromDdl(d: DdlNode): OperationNode;
    fn fromCreateTable(n: CreateTableNode): OperationNode;
    fn fromAlterTable(n: AlterTableNode): OperationNode;
    fn fromDropTable(n: DropTableNode): OperationNode;
    fn fromCreateIndex(n: CreateIndexNode): OperationNode;
    fn fromDropIndex(n: DropIndexNode): OperationNode;
    fn fromCreateSchema(n: CreateSchemaNode): OperationNode;
    fn fromDropSchema(n: DropSchemaNode): OperationNode;
    fn fromCreateView(n: CreateViewNode): OperationNode;
    fn fromDropView(n: DropViewNode): OperationNode;
    fn fromRefreshMaterializedView(n: RefreshMaterializedViewNode): OperationNode;
    fn fromCreateType(n: CreateTypeNode): OperationNode;
    fn fromDropType(n: DropTypeNode): OperationNode;
    fn isQuery(): bool;
    fn isDdl(): bool;
}

export class VisitorStats {
    nodes_visited: usize,
    identifier_count: usize,
    table_count: usize,
    column_count: usize,
    value_count: usize,
    join_count: usize,
    raw_count: usize,
    subquery_count: usize,
}

export class OperationNodeVisitor {
    allocator: std.mem.Allocator,
    stats: VisitorStats,
    tables: std.ArrayListUnmanaged(string),
    columns: std.ArrayListUnmanaged(string),
    identifiers: std.ArrayListUnmanaged(string),
    fn init(allocator: std.mem.Allocator): OperationNodeVisitor;
    fn deinit(_: auto);
    fn visitNode(_: auto, node: OperationNode): !void;
    fn visitIdentifier(_: auto, node: IdentifierNode): !void;
    fn visitSchemableIdentifier(_: auto, node: SchemableIdentifierNode): !void;
    fn visitTable(_: auto, node: TableNode): !void;
    fn visitColumn(_: auto, node: ColumnNode): !void;
    fn visitReference(_: auto, node: ReferenceNode): !void;
    fn visitSelection(_: auto, node: SelectionNode): !void;
    fn visitJoin(_: auto, node: JoinNode): !void;
    fn visitOrderBy(_: auto, node: OrderByNode): !void;
    fn visitGroupBy(_: auto, node: GroupByNode): !void;
    fn visitReturning(_: auto, node: ReturningNode): !void;
    fn visitOutput(_: auto, node: OutputNode): !void;
    fn visitCoreNode(_: auto, node: CoreNodePtr): !void;
    fn visitWith(_: auto, node: WithNode): !void;
    fn visitSelectQuery(_: auto, q: SelectQueryNode): !void;
    fn visitInsertQuery(_: auto, q: InsertQueryNode): !void;
    fn visitUpdateQuery(_: auto, q: UpdateQueryNode): !void;
    fn visitDeleteQuery(_: auto, q: DeleteQueryNode): !void;
    fn visitMergeQuery(_: auto, q: MergeQueryNode): !void;
    fn visitDmlNode(_: auto, d: DmlNode): !void;
    fn visitDdlNode(_: auto, d: DdlNode): !void;
}

export enum EmptyInListStrategy {
    None,
    ReplaceWithAlwaysFalse,
    PushNull
}

export class OperationNodeTransformer {
    allocator: std.mem.Allocator,
    transform_identifier_fn: IdentifierTransformFn?,
    default_schema: string?,
    deduplicate_joins: bool,
    empty_in_list_strategy: EmptyInListStrategy,
    safe_null_comparison: bool,
    fn init(allocator: std.mem.Allocator): OperationNodeTransformer;
    fn transformIdentifier(node: IdentifierNode): !IdentifierNode;
    fn transformSchemableIdentifier(node: SchemableIdentifierNode): !SchemableIdentifierNode;
    fn transformTable(node: TableNode): !TableNode;
    fn transformColumn(node: ColumnNode): !ColumnNode;
    fn transformReference(node: ReferenceNode): !ReferenceNode;
    fn transformSelection(node: SelectionNode): !SelectionNode;
    fn transformJoin(node: JoinNode): !JoinNode;
    fn transformJoinSlice(joins: &[]JoinNode): !&[]JoinNode;
    fn transformOrderBy(node: OrderByNode): !OrderByNode;
    fn transformGroupBy(node: GroupByNode): !GroupByNode;
    fn transformReturning(node: ReturningNode): !ReturningNode;
    fn transformOutput(node: OutputNode): !OutputNode;
    fn transformBinaryOp(b: BinaryOperationNode): !CoreNodePtr;
    fn transformCoreNode(node: CoreNodePtr): !CoreNodePtr;
    fn transformWith(w: WithNode): !WithNode;
    fn transformSelectQuery(q: SelectQueryNode): !SelectQueryNode;
    fn transformColumnUpdateSlice(upds: &[]ColumnUpdateNode): !&[]ColumnUpdateNode;
    fn transformInsertQuery(q: InsertQueryNode): !InsertQueryNode;
    fn transformUpdateQuery(q: UpdateQueryNode): !UpdateQueryNode;
    fn transformDeleteQuery(q: DeleteQueryNode): !DeleteQueryNode;
    fn transformCreateTable(ct: CreateTableNode): !CreateTableNode;
    fn transformDdlNode(d: DdlNode): !DdlNode;
    fn transformOperationNode(node: OperationNode): !OperationNode;
}

export class QueryId {
    query_id: string,
    fn create(allocator: std.mem.Allocator): !QueryId;
    fn fromString(id: string): QueryId;
}

export class CompiledQuery {
    sql: string,
    parameters: &[]SqlValue,
    query_id: QueryId,
    fn raw(sql_text: string, parameters: &[]SqlValue): CompiledQuery;
    fn create(sql_text: string, parameters: &[]SqlValue, qid: QueryId): CompiledQuery;
    fn paramCount(): usize;
    fn equalsSql(expected: string): bool;
}

export enum IdentifierWrapperKind {
    DoubleQuote,
    Backtick,
    Brackets
}

export enum ParamPlaceholderKind {
    DollarNumbered,
    QuestionMark,
    AtNumbered
}

export enum AutoIncrementSyntax {
    Serial,
    AutoIncrement,
    Autoincrement,
    Identity
}

export class QueryCompilerConfig {
    identifier_wrapper: IdentifierWrapperKind,
    param_placeholder: ParamPlaceholderKind,
    auto_increment_syntax: AutoIncrementSyntax,
    supports_returning: bool,
    supports_output: bool,
    supports_limit_offset: bool,
    uses_fetch_for_limit: bool,
    uses_double_quote_escape: bool,
    nulls_ordering_supported: bool,
    explain_prefix: string,
    fn postgres(): QueryCompilerConfig;
    fn mysql(): QueryCompilerConfig;
    fn sqlite(): QueryCompilerConfig;
    fn mssql(): QueryCompilerConfig;
}

export class DefaultQueryCompiler {
    allocator: std.mem.Allocator,
    config: QueryCompilerConfig,
    sql_buf: std.ArrayListUnmanaged(u8),
    params: std.ArrayListUnmanaged(SqlValue),
    fn init(allocator: std.mem.Allocator): DefaultQueryCompiler;
    fn initWithConfig(allocator: std.mem.Allocator, config: QueryCompilerConfig): DefaultQueryCompiler;
    fn deinit(_: auto);
    fn reset(_: auto);
    fn append(_: auto, text: string): !void;
    fn appendChar(_: auto, ch: u8): !void;
    fn appendParam(_: auto, value: SqlValue): !void;
    fn appendIdentifier(_: auto, raw_id: string): !void;
    fn appendStringLiteral(_: auto, raw: string): !void;
    fn finalize(_: auto): !CompiledQuery;
    fn compileQuery(_: auto, node: OperationNode): !CompiledQuery;
    fn compileSelect(_: auto, q: SelectQueryNode): !CompiledQuery;
    fn compileInsert(_: auto, q: InsertQueryNode): !CompiledQuery;
    fn compileUpdate(_: auto, q: UpdateQueryNode): !CompiledQuery;
    fn compileDelete(_: auto, q: DeleteQueryNode): !CompiledQuery;
    fn compileMerge(_: auto, q: MergeQueryNode): !CompiledQuery;
    fn compileDdl(_: auto, d: DdlNode): !CompiledQuery;
    fn compileCore(_: auto, node: CoreNodePtr): !CompiledQuery;
    fn visitOperationNode(_: auto, node: OperationNode): !void;
    fn visitIdentifier(_: auto, node: IdentifierNode): !void;
    fn visitSchemableIdentifier(_: auto, node: SchemableIdentifierNode): !void;
    fn visitTable(_: auto, node: TableNode): !void;
    fn visitColumn(_: auto, node: ColumnNode): !void;
    fn visitReference(_: auto, node: ReferenceNode): !void;
    fn visitSelection(_: auto, node: SelectionNode): !void;
    fn visitValue(_: auto, node: ValueNode): !void;
    fn visitPrimitiveValueList(_: auto, node: PrimitiveValueListNode): !void;
    fn visitValueList(_: auto, node: ValueListNode): !void;
    fn visitRaw(_: auto, node: RawNode): !void;
    fn visitJoin(_: auto, node: JoinNode): !void;
    fn visitOrderBy(_: auto, node: OrderByNode): !void;
    fn visitGroupBy(_: auto, node: GroupByNode): !void;
    fn visitReturning(_: auto, node: ReturningNode): !void;
    fn visitOutput(_: auto, node: OutputNode): !void;
    fn visitSelectModifier(_: auto, node: SelectModifierNode): !void;
    fn visitTop(_: auto, node: TopNode): !void;
    fn visitFetch(_: auto, node: FetchNode): !void;
    fn visitSubquery(_: auto, node: SubqueryNode): !void;
    fn appendReboundSql(_: auto, sql_text: string, sub_params: &[]SqlValue): !void;
    fn visitCoreNode(_: auto, node: CoreNodePtr): !void;
    fn visitExplain(_: auto, node: ExplainNode): !void;
    fn visitWith(_: auto, node: WithNode): !void;
    fn visitSelectQuery(_: auto, q: SelectQueryNode): !void;
    fn visitColumnUpdates(_: auto, updates: &[]ColumnUpdateNode): !void;
    fn visitOnConflict(_: auto, node: OnConflictNode): !void;
    fn visitOnDuplicateKey(_: auto, node: OnDuplicateKeyNode): !void;
    fn visitInsertQuery(_: auto, q: InsertQueryNode): !void;
    fn visitUpdateQuery(_: auto, q: UpdateQueryNode): !void;
    fn visitDeleteQuery(_: auto, q: DeleteQueryNode): !void;
    fn visitMergeQuery(_: auto, q: MergeQueryNode): !void;
    fn visitCase(_: auto, c: CaseNode): !void;
    fn visitOver(_: auto, ov: OverNode): !void;
    fn visitAggregateFunction(_: auto, agg: AggregateFunctionNode): !void;
    fn visitCast(_: auto, c: CastNode): !void;
    fn visitJsonReference(_: auto, jr: JsonReferenceNode): !void;
    fn visitDmlNode(_: auto, d: DmlNode): !void;
    fn visitDataType(_: auto, dt: DataTypeNode): !void;
    fn visitReferences(_: auto, ref_n: ReferencesNode): !void;
    fn visitGenerated(_: auto, g: GeneratedNode): !void;
    fn visitColumnDefinition(_: auto, col: ColumnDefinitionNode): !void;
    fn visitConstraint(_: auto, c: ConstraintNode): !void;
    fn visitCreateTable(_: auto, ct: CreateTableNode): !void;
    fn visitDropTable(_: auto, dt: DropTableNode): !void;
    fn visitAlterTable(_: auto, at: AlterTableNode): !void;
    fn visitCreateIndex(_: auto, ci: CreateIndexNode): !void;
    fn visitDropIndex(_: auto, di: DropIndexNode): !void;
    fn visitCreateSchema(_: auto, cs: CreateSchemaNode): !void;
    fn visitDropSchema(_: auto, ds: DropSchemaNode): !void;
    fn visitCreateView(_: auto, cv: CreateViewNode): !void;
    fn visitDropView(_: auto, dv: DropViewNode): !void;
    fn visitRefreshMaterializedView(_: auto, rv: RefreshMaterializedViewNode): !void;
    fn visitCreateType(_: auto, ct: CreateTypeNode): !void;
    fn visitDropType(_: auto, dt: DropTypeNode): !void;
    fn visitDdlNode(_: auto, d: DdlNode): !void;
}

export class SchemaMetadata {
    name: string,
    fn create(name: string): SchemaMetadata;
}

export class ColumnMetadata {
    name: string,
    data_type: string,
    is_nullable: bool,
    is_auto_incrementing: bool,
    has_default_value: bool,
    comment: string?,
    fn create(name: string, data_type: string): ColumnMetadata;
}

export class TableMetadata {
    name: string,
    schema: string?,
    is_view: bool,
    columns: &[]ColumnMetadata,
    fn create(name: string, schema: string?, columns: &[]ColumnMetadata): TableMetadata;
    fn findColumn(col_name: string): ColumnMetadata?;
}

export class DatabaseMetadata {
    tables: &[]TableMetadata,
}

export class DatabaseMetadataOptions {
    with_internal_kysely_tables: bool,
}

export enum DialectKind {
    Postgres,
    Mysql,
    Sqlite,
    Mssql,
    Pglite
}

export fn dialectKindName(kind: DialectKind): string;
export class DialectAdapterBase {
    supports_transactional_ddl: bool,
    supports_returning: bool,
    migration_lock_id: i64,
    migration_lock_name: string,
    fn supportsTransactionalDdl(): bool;
    fn supportsReturning(): bool;
    fn acquireMigrationLockSql(allocator: std.mem.Allocator): !string;
    fn releaseMigrationLockSql(allocator: std.mem.Allocator): !string;
}

export class PostgresQueryCompiler {
    inner: DefaultQueryCompiler,
    fn init(allocator: std.mem.Allocator): PostgresQueryCompiler;
    fn deinit(_: auto);
    fn compileQuery(_: auto, node: OperationNode): !CompiledQuery;
    fn getCurrentParameterPlaceholder(index: usize, allocator: std.mem.Allocator): !string;
    fn getLeftIdentifierWrapper(): string;
    fn getRightIdentifierWrapper(): string;
    fn sanitizeIdentifier(allocator: std.mem.Allocator, id: string): !string;
}

export class PostgresAdapter {
    base: DialectAdapterBase,
    fn create(): PostgresAdapter;
    fn supportsTransactionalDdl(): bool;
    fn supportsReturning(): bool;
    fn acquireMigrationLockSql(allocator: std.mem.Allocator): !string;
    fn releaseMigrationLockSql(allocator: std.mem.Allocator): !string;
}

export class PostgresIntrospector {
    default_schema: string,
    fn create(): PostgresIntrospector;
    fn getSchemasSql(): string;
    fn getTablesSql(): string;
    fn getColumnsSql(): string;
}

export class PostgresDialect {
    adapter: PostgresAdapter,
    introspector: PostgresIntrospector,
    fn create(): PostgresDialect;
    fn createQueryCompiler(allocator: std.mem.Allocator): PostgresQueryCompiler;
    fn createAdapter(): PostgresAdapter;
    fn createIntrospector(): PostgresIntrospector;
    fn compilerConfig(): QueryCompilerConfig;
}

export class MysqlQueryCompiler {
    inner: DefaultQueryCompiler,
    fn init(allocator: std.mem.Allocator): MysqlQueryCompiler;
    fn deinit(_: auto);
    fn compileQuery(_: auto, node: OperationNode): !CompiledQuery;
    fn getCurrentParameterPlaceholder(): string;
    fn getLeftIdentifierWrapper(): string;
    fn getRightIdentifierWrapper(): string;
    fn sanitizeIdentifier(allocator: std.mem.Allocator, id: string): !string;
}

export class MysqlAdapter {
    base: DialectAdapterBase,
    fn create(): MysqlAdapter;
    fn supportsTransactionalDdl(): bool;
    fn supportsReturning(): bool;
    fn acquireMigrationLockSql(allocator: std.mem.Allocator): !string;
    fn releaseMigrationLockSql(allocator: std.mem.Allocator): !string;
}

export class MysqlIntrospector {
    fn create(): MysqlIntrospector;
    fn getSchemasSql(): string;
    fn getTablesSql(): string;
    fn getColumnsSql(): string;
}

export class MysqlDialect {
    adapter: MysqlAdapter,
    introspector: MysqlIntrospector,
    fn create(): MysqlDialect;
    fn createQueryCompiler(allocator: std.mem.Allocator): MysqlQueryCompiler;
    fn createAdapter(): MysqlAdapter;
    fn createIntrospector(): MysqlIntrospector;
    fn compilerConfig(): QueryCompilerConfig;
}

export class SqliteQueryCompiler {
    inner: DefaultQueryCompiler,
    fn init(allocator: std.mem.Allocator): SqliteQueryCompiler;
    fn deinit(_: auto);
    fn compileQuery(_: auto, node: OperationNode): !CompiledQuery;
    fn getCurrentParameterPlaceholder(): string;
    fn getLeftIdentifierWrapper(): string;
    fn getRightIdentifierWrapper(): string;
    fn sanitizeIdentifier(allocator: std.mem.Allocator, id: string): !string;
}

export class SqliteAdapter {
    base: DialectAdapterBase,
    fn create(): SqliteAdapter;
    fn supportsTransactionalDdl(): bool;
    fn supportsReturning(): bool;
    fn acquireMigrationLockSql(allocator: std.mem.Allocator): !string;
    fn releaseMigrationLockSql(allocator: std.mem.Allocator): !string;
}

export class SqliteIntrospector {
    fn create(): SqliteIntrospector;
    fn getSchemasSql(): string;
    fn getTablesSql(): string;
    fn getColumnsSql(allocator: std.mem.Allocator, table_name: string): !string;
}

export class SqliteDialect {
    adapter: SqliteAdapter,
    introspector: SqliteIntrospector,
    fn create(): SqliteDialect;
    fn createQueryCompiler(allocator: std.mem.Allocator): SqliteQueryCompiler;
    fn createAdapter(): SqliteAdapter;
    fn createIntrospector(): SqliteIntrospector;
    fn compilerConfig(): QueryCompilerConfig;
}

export class MssqlQueryCompiler {
    inner: DefaultQueryCompiler,
    fn init(allocator: std.mem.Allocator): MssqlQueryCompiler;
    fn deinit(_: auto);
    fn compileQuery(_: auto, node: OperationNode): !CompiledQuery;
    fn getCurrentParameterPlaceholder(index: usize, allocator: std.mem.Allocator): !string;
    fn getLeftIdentifierWrapper(): string;
    fn getRightIdentifierWrapper(): string;
    fn sanitizeIdentifier(allocator: std.mem.Allocator, id: string): !string;
}

export class MssqlAdapter {
    base: DialectAdapterBase,
    fn create(): MssqlAdapter;
    fn supportsTransactionalDdl(): bool;
    fn supportsReturning(): bool;
    fn acquireMigrationLockSql(allocator: std.mem.Allocator): !string;
    fn releaseMigrationLockSql(allocator: std.mem.Allocator): !string;
}

export class MssqlIntrospector {
    default_schema: string,
    fn create(): MssqlIntrospector;
    fn getSchemasSql(): string;
    fn getTablesSql(): string;
    fn getColumnsSql(): string;
}

export class MssqlDialect {
    adapter: MssqlAdapter,
    introspector: MssqlIntrospector,
    fn create(): MssqlDialect;
    fn createQueryCompiler(allocator: std.mem.Allocator): MssqlQueryCompiler;
    fn createAdapter(): MssqlAdapter;
    fn createIntrospector(): MssqlIntrospector;
    fn compilerConfig(): QueryCompilerConfig;
}

export class PgliteDialect {
    inner: PostgresDialect,
    fn create(): PgliteDialect;
    fn compilerConfig(): QueryCompilerConfig;
}

export class Dialect {
    kind: DialectKind,
    config: QueryCompilerConfig,
    supports_transactional_ddl: bool,
    supports_returning: bool,
    fn postgres(): Dialect;
    fn mysql(): Dialect;
    fn sqlite(): Dialect;
    fn mssql(): Dialect;
    fn pglite(): Dialect;
    fn createCompiler(allocator: std.mem.Allocator): DefaultQueryCompiler;
    fn compile(allocator: std.mem.Allocator, node: OperationNode): !CompiledQuery;
    fn acquireMigrationLockSql(allocator: std.mem.Allocator): !string;
    fn releaseMigrationLockSql(allocator: std.mem.Allocator): !string;
}

export class DummyConnection {
    executed_count: usize,
    fn create(): DummyConnection;
    fn executeQuery(_: auto, compiled: CompiledQuery): !QueryResult;
}

export class DummyDriver {
    initialized: bool,
    destroyed: bool,
    in_transaction: bool,
    last_sql: string,
    fn create(): DummyDriver;
    fn init(_: auto): !void;
    fn acquireConnection(_: auto): !DummyConnection;
    fn beginTransaction(_: auto): !void;
    fn commitTransaction(_: auto): !void;
    fn rollbackTransaction(_: auto): !void;
    fn releaseConnection(_: auto, conn: DummyConnection): !void;
    fn destroy(_: auto): !void;
}

export class ExpressionWrapper {
    allocator: std.mem.Allocator,
    node: CoreNodePtr,
    fn create(allocator: std.mem.Allocator, node: CoreNodePtr): ExpressionWrapper;
    fn asAlias(alias_name: string): !ExpressionWrapper;
    fn toOperationNode(): CoreNodePtr;
    fn toSelection(): SelectionNode;
    fn compile(dialect: Dialect): !CompiledQuery;
}

export class RawBuilder {
    allocator: std.mem.Allocator,
    raw_node: RawNode,
    alias_name: string?,
    fn create(allocator: std.mem.Allocator, raw_node: RawNode): RawBuilder;
    fn fromSql(allocator: std.mem.Allocator, sql_text: string): !RawBuilder;
    fn asAlias(alias_name: string): RawBuilder;
    fn toOperationNode(): !CoreNodePtr;
    fn compile(dialect: Dialect): !CompiledQuery;
}

export fn sqlRaw(allocator: std.mem.Allocator, sql_text: string): !RawBuilder;
export fn sqlTemplate(allocator: std.mem.Allocator, fragments: &[]string, params: &[]CoreNodePtr): !RawBuilder;
export fn sqlId(allocator: std.mem.Allocator, name: string): !RawBuilder;
export fn sqlIds(allocator: std.mem.Allocator, parts: &[]string): !RawBuilder;
export fn sqlRef(allocator: std.mem.Allocator, ref_str: string): !RawBuilder;
export fn sqlTable(allocator: std.mem.Allocator, table_str: string): !RawBuilder;
export fn sqlLit(allocator: std.mem.Allocator, val: SqlValue): !RawBuilder;
export fn sqlVal(allocator: std.mem.Allocator, val: SqlValue): !RawBuilder;
export fn sqlJoin(allocator: std.mem.Allocator, items: &[]CoreNodePtr, separator: string): !RawBuilder;
export class CaseBuilder {
    allocator: std.mem.Allocator,
    node: CaseNode,
    alias_name: string?,
    fn create(allocator: std.mem.Allocator): CaseBuilder;
    fn createWithValue(allocator: std.mem.Allocator, value_expr: CoreNodePtr): CaseBuilder;
    fn whenThen(condition: CoreNodePtr, result: CoreNodePtr): !CaseBuilder;
    fn whenCmpThenVal(col: string, op: string, rhs: SqlValue, then_val: SqlValue): !CaseBuilder;
    fn whenValThenVal(match_val: SqlValue, then_val: SqlValue): !CaseBuilder;
    fn elseExpr(expr: CoreNodePtr): CaseBuilder;
    fn elseVal(val: SqlValue): !CaseBuilder;
    fn elseRef(col: string): !CaseBuilder;
    fn asAlias(alias_name: string): CaseBuilder;
    fn compile(dialect: Dialect): !CompiledQuery;
    fn toCoreNode(dialect: Dialect): !CoreNodePtr;
}

export class AggregateFunctionBuilder {
    allocator: std.mem.Allocator,
    node: AggregateFunctionNode,
    alias_name: string?,
    fn create(allocator: std.mem.Allocator, func: string, args: &[]CoreNodePtr): AggregateFunctionBuilder;
    fn distinct(): AggregateFunctionBuilder;
    fn orderBy(col: string, dir: OrderByDirection?): !AggregateFunctionBuilder;
    fn filterWhere(col: string, op: string, val: SqlValue): !AggregateFunctionBuilder;
    fn overPartitionBy(cols: &[]string): !AggregateFunctionBuilder;
    fn overOrderBy(col: string, dir: OrderByDirection?): !AggregateFunctionBuilder;
    fn asAlias(alias_name: string): AggregateFunctionBuilder;
    fn compile(dialect: Dialect): !CompiledQuery;
    fn toCoreNode(dialect: Dialect): !CoreNodePtr;
}

export class FunctionModule {
    allocator: std.mem.Allocator,
    fn create(allocator: std.mem.Allocator): FunctionModule;
    fn agg(func_name: string, col: string): !AggregateFunctionBuilder;
    fn count(col: string): !AggregateFunctionBuilder;
    fn countAll(): !AggregateFunctionBuilder;
    fn sum(col: string): !AggregateFunctionBuilder;
    fn avg(col: string): !AggregateFunctionBuilder;
    fn min(col: string): !AggregateFunctionBuilder;
    fn max(col: string): !AggregateFunctionBuilder;
    fn call(func_name: string, args: &[]CoreNodePtr): !ExpressionWrapper;
    fn coalesce(args: &[]CoreNodePtr): !ExpressionWrapper;
    fn concat(args: &[]CoreNodePtr): !ExpressionWrapper;
    fn lower(col: string): !ExpressionWrapper;
    fn upper(col: string): !ExpressionWrapper;
    fn length(col: string): !ExpressionWrapper;
    fn now(): !ExpressionWrapper;
    fn nullIf(a: CoreNodePtr, b: CoreNodePtr): !ExpressionWrapper;
    fn jsonAgg(arg: CoreNodePtr): !ExpressionWrapper;
    fn toJson(arg: CoreNodePtr): !ExpressionWrapper;
}

export class DynamicReferenceBuilder {
    allocator: std.mem.Allocator,
    ref_str: string,
    alias_name: string?,
    fn create(allocator: std.mem.Allocator, ref_str: string): DynamicReferenceBuilder;
    fn asAlias(alias_name: string): DynamicReferenceBuilder;
    fn toOperationNode(): !CoreNodePtr;
}

export class DynamicTableBuilder {
    allocator: std.mem.Allocator,
    table_str: string,
    alias_name: string?,
    fn create(allocator: std.mem.Allocator, table_str: string): DynamicTableBuilder;
    fn asAlias(alias_name: string): DynamicTableBuilder;
    fn toOperationNode(): !CoreNodePtr;
}

export class DynamicModule {
    allocator: std.mem.Allocator,
    fn create(allocator: std.mem.Allocator): DynamicModule;
    fn ref(ref_str: string): DynamicReferenceBuilder;
    fn table(table_str: string): DynamicTableBuilder;
}

export class ExpressionBuilder {
    allocator: std.mem.Allocator,
    fn create(allocator: std.mem.Allocator): ExpressionBuilder;
    fn ref(ref_str: string): !CoreNodePtr;
    fn val(v: SqlValue): !CoreNodePtr;
    fn lit(v: SqlValue): !CoreNodePtr;
    fn cmp(lhs_col: string, op: string, rhs_val: SqlValue): !CoreNodePtr;
    fn cmpExpr(lhs: CoreNodePtr, op: string, rhs: CoreNodePtr): !CoreNodePtr;
    fn cmpRef(lhs_col: string, op: string, rhs_col: string): !CoreNodePtr;
    fn eq(col: string, v: SqlValue): !CoreNodePtr;
    fn neq(col: string, v: SqlValue): !CoreNodePtr;
    fn lt(col: string, v: SqlValue): !CoreNodePtr;
    fn lte(col: string, v: SqlValue): !CoreNodePtr;
    fn gt(col: string, v: SqlValue): !CoreNodePtr;
    fn gte(col: string, v: SqlValue): !CoreNodePtr;
    fn like(col: string, pattern: string): !CoreNodePtr;
    fn ilike(col: string, pattern: string): !CoreNodePtr;
    fn isNull(col: string): !CoreNodePtr;
    fn isNotNull(col: string): !CoreNodePtr;
    fn inList(col: string, values: &[]SqlValue): !CoreNodePtr;
    fn notInList(col: string, values: &[]SqlValue): !CoreNodePtr;
    fn between(col: string, low: SqlValue, high: SqlValue): !CoreNodePtr;
    fn andAll(exprs: &[]CoreNodePtr): !CoreNodePtr;
    fn orAll(exprs: &[]CoreNodePtr): !CoreNodePtr;
    fn not(expr: CoreNodePtr): !CoreNodePtr;
    fn neg(expr: CoreNodePtr): !CoreNodePtr;
    fn exists(subquery: CompiledQuery): !CoreNodePtr;
    fn notExists(subquery: CompiledQuery): !CoreNodePtr;
    fn parens(expr: CoreNodePtr): !CoreNodePtr;
    fn cast(dialect: Dialect, expr: CoreNodePtr, data_type: string): !CoreNodePtr;
    fn caseBuilder(): CaseBuilder;
    fn caseValue(value_expr: CoreNodePtr): CaseBuilder;
    fn fnMod(): FunctionModule;
    fn jsonPath(dialect: Dialect, col_ref: string, op: JsonOperatorKind, legs: &[]JsonPathLegNode): !CoreNodePtr;
}

export fn expressionBuilder(allocator: std.mem.Allocator): ExpressionBuilder;
export error SelectError { NoResult, EmptyQuery }

export class OrderByItemBuilder {
    item: OrderByItemNode,
    fn create(expr: CoreNodePtr): OrderByItemBuilder;
    fn createCol(allocator: std.mem.Allocator, col: string): !OrderByItemBuilder;
    fn asc(): OrderByItemBuilder;
    fn desc(): OrderByItemBuilder;
    fn nullsFirst(): OrderByItemBuilder;
    fn nullsLast(): OrderByItemBuilder;
    fn collate(collation: string): OrderByItemBuilder;
    fn toOperationNode(): OrderByItemNode;
}

export class JoinBuilder {
    allocator: std.mem.Allocator,
    join_type: JoinType,
    table: CoreNodePtr,
    on_expr: CoreNodePtr?,
    fn create(allocator: std.mem.Allocator, join_type: JoinType, table_str: string): !JoinBuilder;
    fn createWithTableNode(allocator: std.mem.Allocator, join_type: JoinType, table: CoreNodePtr): JoinBuilder;
    fn onRef(lhs_col: string, op: string, rhs_col: string): !JoinBuilder;
    fn onVal(lhs_col: string, op: string, rhs_val: SqlValue): !JoinBuilder;
    fn onExpr(expr: CoreNodePtr): !JoinBuilder;
    fn orOnRef(lhs_col: string, op: string, rhs_col: string): !JoinBuilder;
    fn orOnVal(lhs_col: string, op: string, rhs_val: SqlValue): !JoinBuilder;
    fn onTrue(): !JoinBuilder;
    fn toJoinNode(): JoinNode;
}

export class SelectQueryBuilder {
    allocator: std.mem.Allocator,
    dialect: Dialect,
    node: SelectQueryNode,
    fn create(allocator: std.mem.Allocator, dialect: Dialect): SelectQueryBuilder;
    fn createFrom(allocator: std.mem.Allocator, dialect: Dialect, table: string): !SelectQueryBuilder;
    fn createFromTables(allocator: std.mem.Allocator, dialect: Dialect, tables: &[]string): !SelectQueryBuilder;
    fn createFromNode(allocator: std.mem.Allocator, dialect: Dialect, from_node: CoreNodePtr): !SelectQueryBuilder;
    fn select(col: string): !SelectQueryBuilder;
    fn selectMany(cols: &[]string): !SelectQueryBuilder;
    fn selectExpr(expr: CoreNodePtr): !SelectQueryBuilder;
    fn selectExprAs(expr: CoreNodePtr, alias_name: string): !SelectQueryBuilder;
    fn selectRaw(sql_text: string): !SelectQueryBuilder;
    fn selectAll(): !SelectQueryBuilder;
    fn selectAllFrom(table_name: string): !SelectQueryBuilder;
    fn clearSelect(): SelectQueryBuilder;
    fn distinct(): !SelectQueryBuilder;
    fn distinctOn(cols: &[]string): !SelectQueryBuilder;
    fn from(table: string): !SelectQueryBuilder;
    fn fromSubquery(sub: SelectQueryBuilder, alias_name: string): !SelectQueryBuilder;
    fn addJoin(join_type: JoinType, table: string, col1: string, col2: string): !SelectQueryBuilder;
    fn addJoinNode(jn: JoinNode): !SelectQueryBuilder;
    fn innerJoin(table: string, col1: string, col2: string): !SelectQueryBuilder;
    fn leftJoin(table: string, col1: string, col2: string): !SelectQueryBuilder;
    fn rightJoin(table: string, col1: string, col2: string): !SelectQueryBuilder;
    fn fullJoin(table: string, col1: string, col2: string): !SelectQueryBuilder;
    fn crossJoin(table: string): !SelectQueryBuilder;
    fn innerJoinLateral(sub: SelectQueryBuilder, alias_name: string): !SelectQueryBuilder;
    fn leftJoinLateral(sub: SelectQueryBuilder, alias_name: string): !SelectQueryBuilder;
    fn crossJoinLateral(sub: SelectQueryBuilder, alias_name: string): !SelectQueryBuilder;
    fn where(col: string, op: string, val: SqlValue): !SelectQueryBuilder;
    fn whereRef(lhs_col: string, op: string, rhs_col: string): !SelectQueryBuilder;
    fn whereExpr(expr: CoreNodePtr): !SelectQueryBuilder;
    fn orWhere(col: string, op: string, val: SqlValue): !SelectQueryBuilder;
    fn orWhereRef(lhs_col: string, op: string, rhs_col: string): !SelectQueryBuilder;
    fn orWhereExpr(expr: CoreNodePtr): !SelectQueryBuilder;
    fn whereIn(col: string, values: &[]SqlValue): !SelectQueryBuilder;
    fn whereNotIn(col: string, values: &[]SqlValue): !SelectQueryBuilder;
    fn whereInSubquery(col: string, sub: SelectQueryBuilder): !SelectQueryBuilder;
    fn whereNull(col: string): !SelectQueryBuilder;
    fn whereNotNull(col: string): !SelectQueryBuilder;
    fn whereBetween(col: string, low: SqlValue, high: SqlValue): !SelectQueryBuilder;
    fn whereLike(col: string, pattern: string): !SelectQueryBuilder;
    fn whereILike(col: string, pattern: string): !SelectQueryBuilder;
    fn whereExists(sub: SelectQueryBuilder): !SelectQueryBuilder;
    fn whereNotExists(sub: SelectQueryBuilder): !SelectQueryBuilder;
    fn clearWhere(): SelectQueryBuilder;
    fn groupBy(col: string): !SelectQueryBuilder;
    fn groupByMany(cols: &[]string): !SelectQueryBuilder;
    fn groupByExpr(expr: CoreNodePtr): !SelectQueryBuilder;
    fn clearGroupBy(): SelectQueryBuilder;
    fn having(col: string, op: string, val: SqlValue): !SelectQueryBuilder;
    fn havingRef(lhs_col: string, op: string, rhs_col: string): !SelectQueryBuilder;
    fn havingExpr(expr: CoreNodePtr): !SelectQueryBuilder;
    fn orHavingExpr(expr: CoreNodePtr): !SelectQueryBuilder;
    fn orderBy(col: string, dir: OrderByDirection?): !SelectQueryBuilder;
    fn orderByAsc(col: string): !SelectQueryBuilder;
    fn orderByDesc(col: string): !SelectQueryBuilder;
    fn orderByItem(item: OrderByItemNode): !SelectQueryBuilder;
    fn orderByExpr(expr: CoreNodePtr, dir: OrderByDirection?): !SelectQueryBuilder;
    fn clearOrderBy(): SelectQueryBuilder;
    fn limit(n: i64): !SelectQueryBuilder;
    fn limitImmediate(n: i64): !SelectQueryBuilder;
    fn clearLimit(): SelectQueryBuilder;
    fn offset(n: i64): !SelectQueryBuilder;
    fn offsetImmediate(n: i64): !SelectQueryBuilder;
    fn clearOffset(): SelectQueryBuilder;
    fn fetch(row_count: i64, modifier: FetchModifier): !SelectQueryBuilder;
    fn top(n: i64): SelectQueryBuilder;
    fn topPercent(n: i64, with_ties: bool): SelectQueryBuilder;
    fn addSetOp(op: SetOperatorKind, other: SelectQueryBuilder, all: bool): !SelectQueryBuilder;
    fn unionQuery(other: SelectQueryBuilder): !SelectQueryBuilder;
    fn unionAll(other: SelectQueryBuilder): !SelectQueryBuilder;
    fn intersect(other: SelectQueryBuilder): !SelectQueryBuilder;
    fn intersectAll(other: SelectQueryBuilder): !SelectQueryBuilder;
    fn except(other: SelectQueryBuilder): !SelectQueryBuilder;
    fn exceptAll(other: SelectQueryBuilder): !SelectQueryBuilder;
    fn forUpdate(): !SelectQueryBuilder;
    fn forShare(): !SelectQueryBuilder;
    fn forKeyShare(): !SelectQueryBuilder;
    fn forNoKeyUpdate(): !SelectQueryBuilder;
    fn skipLocked(): !SelectQueryBuilder;
    fn noWait(): !SelectQueryBuilder;
    fn modifyFront(raw_sql: string): !SelectQueryBuilder;
    fn modifyEnd(raw_sql: string): !SelectQueryBuilder;
    fn withCte(name: string, cte_query: SelectQueryBuilder): !SelectQueryBuilder;
    fn withRecursive(name: string, cte_query: SelectQueryBuilder): !SelectQueryBuilder;
    fn withMaterialized(name: string, cte_query: SelectQueryBuilder, materialized: bool): !SelectQueryBuilder;
    fn explain(format: ExplainFormat): SelectQueryBuilder;
    fn toOperationNode(): OperationNode;
    fn compile(): !CompiledQuery;
    fn compileWithTransformer(transformer: OperationNodeTransformer): !CompiledQuery;
    fn asSubquery(alias_name: string): !CoreNodePtr;
}

export class InsertResult {
    insert_id: i64?,
    num_inserted_or_updated_rows: u64?,
    fn fromQueryResult(res: QueryResult): InsertResult;
}

export class UpdateResult {
    num_updated_rows: u64,
    num_changed_rows: u64?,
    fn fromQueryResult(res: QueryResult): UpdateResult;
}

export class DeleteResult {
    num_deleted_rows: u64,
    fn fromQueryResult(res: QueryResult): DeleteResult;
}

export class MergeResult {
    num_changed_rows: u64?,
    fn fromQueryResult(res: QueryResult): MergeResult;
}

export class ColumnExprPair {
    column: string,
    expr: CoreNodePtr,
    fn create(column: string, expr: CoreNodePtr): ColumnExprPair;
}

export class ReturningBuilder {
    allocator: std.mem.Allocator,
    selections: &[]SelectionNode,
    fn create(allocator: std.mem.Allocator): ReturningBuilder;
    fn returning(col: string): !ReturningBuilder;
    fn returningMany(cols: &[]string): !ReturningBuilder;
    fn returningAll(): !ReturningBuilder;
    fn toReturningNode(): ReturningNode;
    fn toOutputNode(): OutputNode;
}

export class OnConflictBuilder {
    allocator: std.mem.Allocator,
    node: OnConflictNode,
    fn create(allocator: std.mem.Allocator): OnConflictBuilder;
    fn column(col_name: string): !OnConflictBuilder;
    fn columns(col_names: &[]string): !OnConflictBuilder;
    fn constraint(constraint_name: string): OnConflictBuilder;
    fn expression(expr: CoreNodePtr): OnConflictBuilder;
    fn indexWhere(col: string, op: string, val: SqlValue): !OnConflictBuilder;
    fn doNothing(): OnConflictBuilder;
    fn doUpdateSet(fields: &[]SqlField): !OnConflictBuilder;
    fn doUpdateSetExprs(pairs: &[]ColumnExprPair): !OnConflictBuilder;
    fn doUpdateSetExcluded(col_names: &[]string): !OnConflictBuilder;
    fn updateWhere(col: string, op: string, val: SqlValue): !OnConflictBuilder;
    fn toOperationNode(): OnConflictNode;
}

export class InsertQueryBuilder {
    allocator: std.mem.Allocator,
    dialect: Dialect,
    node: InsertQueryNode,
    fn create(allocator: std.mem.Allocator, dialect: Dialect, table: string): InsertQueryBuilder;
    fn createReplace(allocator: std.mem.Allocator, dialect: Dialect, table: string): InsertQueryBuilder;
    fn columns(col_names: &[]string): !InsertQueryBuilder;
    fn values(fields: &[]SqlField): !InsertQueryBuilder;
    fn valuesRows(row_fields: &[]&[]SqlField): !InsertQueryBuilder;
    fn valuesExprs(pairs: &[]ColumnExprPair): !InsertQueryBuilder;
    fn defaultValues(): InsertQueryBuilder;
    fn expression(subquery: SelectQueryBuilder): !InsertQueryBuilder;
    fn ignore(): InsertQueryBuilder;
    fn orIgnore(): InsertQueryBuilder;
    fn orReplace(): InsertQueryBuilder;
    fn onConflict(oc: OnConflictBuilder): InsertQueryBuilder;
    fn onConflictNode(oc: OnConflictNode): InsertQueryBuilder;
    fn onDuplicateKeyUpdate(fields: &[]SqlField): !InsertQueryBuilder;
    fn returning(col: string): !InsertQueryBuilder;
    fn returningMany(cols: &[]string): !InsertQueryBuilder;
    fn returningAll(): !InsertQueryBuilder;
    fn output(col: string): !InsertQueryBuilder;
    fn outputAll(): !InsertQueryBuilder;
    fn top(n: i64): InsertQueryBuilder;
    fn withCte(name: string, cte_query: SelectQueryBuilder): !InsertQueryBuilder;
    fn explain(format: ExplainFormat): InsertQueryBuilder;
    fn toOperationNode(): OperationNode;
    fn compile(): !CompiledQuery;
    fn compileWithTransformer(transformer: OperationNodeTransformer): !CompiledQuery;
}

export class UpdateQueryBuilder {
    allocator: std.mem.Allocator,
    dialect: Dialect,
    node: UpdateQueryNode,
    fn create(allocator: std.mem.Allocator, dialect: Dialect, table: string): !UpdateQueryBuilder;
    fn set(fields: &[]SqlField): !UpdateQueryBuilder;
    fn setColumn(col_name: string, val: SqlValue): !UpdateQueryBuilder;
    fn setColumnExpr(col_name: string, expr: CoreNodePtr): !UpdateQueryBuilder;
    fn setColumnRef(col_name: string, rhs_col: string): !UpdateQueryBuilder;
    fn from(table: string): !UpdateQueryBuilder;
    fn addJoin(join_type: JoinType, table: string, col1: string, col2: string): !UpdateQueryBuilder;
    fn innerJoin(table: string, col1: string, col2: string): !UpdateQueryBuilder;
    fn leftJoin(table: string, col1: string, col2: string): !UpdateQueryBuilder;
    fn where(col: string, op: string, val: SqlValue): !UpdateQueryBuilder;
    fn whereRef(lhs_col: string, op: string, rhs_col: string): !UpdateQueryBuilder;
    fn whereExpr(expr: CoreNodePtr): !UpdateQueryBuilder;
    fn orWhere(col: string, op: string, val: SqlValue): !UpdateQueryBuilder;
    fn whereIn(col: string, values: &[]SqlValue): !UpdateQueryBuilder;
    fn whereNull(col: string): !UpdateQueryBuilder;
    fn whereNotNull(col: string): !UpdateQueryBuilder;
    fn returning(col: string): !UpdateQueryBuilder;
    fn returningMany(cols: &[]string): !UpdateQueryBuilder;
    fn returningAll(): !UpdateQueryBuilder;
    fn output(col: string): !UpdateQueryBuilder;
    fn orderBy(col: string, dir: OrderByDirection?): !UpdateQueryBuilder;
    fn limit(n: i64): !UpdateQueryBuilder;
    fn top(n: i64): UpdateQueryBuilder;
    fn explain(format: ExplainFormat): UpdateQueryBuilder;
    fn toOperationNode(): OperationNode;
    fn compile(): !CompiledQuery;
    fn compileWithTransformer(transformer: OperationNodeTransformer): !CompiledQuery;
}

export class DeleteQueryBuilder {
    allocator: std.mem.Allocator,
    dialect: Dialect,
    node: DeleteQueryNode,
    fn create(allocator: std.mem.Allocator, dialect: Dialect, table: string): !DeleteQueryBuilder;
    fn using(table: string): !DeleteQueryBuilder;
    fn addJoin(join_type: JoinType, table: string, col1: string, col2: string): !DeleteQueryBuilder;
    fn innerJoin(table: string, col1: string, col2: string): !DeleteQueryBuilder;
    fn leftJoin(table: string, col1: string, col2: string): !DeleteQueryBuilder;
    fn where(col: string, op: string, val: SqlValue): !DeleteQueryBuilder;
    fn whereRef(lhs_col: string, op: string, rhs_col: string): !DeleteQueryBuilder;
    fn whereExpr(expr: CoreNodePtr): !DeleteQueryBuilder;
    fn orWhere(col: string, op: string, val: SqlValue): !DeleteQueryBuilder;
    fn whereIn(col: string, values: &[]SqlValue): !DeleteQueryBuilder;
    fn whereNotIn(col: string, values: &[]SqlValue): !DeleteQueryBuilder;
    fn whereNull(col: string): !DeleteQueryBuilder;
    fn whereNotNull(col: string): !DeleteQueryBuilder;
    fn returning(col: string): !DeleteQueryBuilder;
    fn returningMany(cols: &[]string): !DeleteQueryBuilder;
    fn returningAll(): !DeleteQueryBuilder;
    fn output(col: string): !DeleteQueryBuilder;
    fn orderBy(col: string, dir: OrderByDirection?): !DeleteQueryBuilder;
    fn limit(n: i64): !DeleteQueryBuilder;
    fn top(n: i64): DeleteQueryBuilder;
    fn explain(format: ExplainFormat): DeleteQueryBuilder;
    fn toOperationNode(): OperationNode;
    fn compile(): !CompiledQuery;
    fn compileWithTransformer(transformer: OperationNodeTransformer): !CompiledQuery;
}

export class MergeQueryBuilder {
    allocator: std.mem.Allocator,
    dialect: Dialect,
    node: MergeQueryNode,
    fn create(allocator: std.mem.Allocator, dialect: Dialect, target_table: string): !MergeQueryBuilder;
    fn using(source_table: string, col1: string, col2: string): !MergeQueryBuilder;
    fn appendWhen(clause: MergeWhenClause): !MergeQueryBuilder;
    fn whenMatchedThenDelete(): !MergeQueryBuilder;
    fn whenMatchedThenDoNothing(): !MergeQueryBuilder;
    fn whenMatchedThenUpdateSet(fields: &[]SqlField): !MergeQueryBuilder;
    fn whenNotMatchedThenInsertValues(fields: &[]SqlField): !MergeQueryBuilder;
    fn whenNotMatchedThenDoNothing(): !MergeQueryBuilder;
    fn whenNotMatchedBySourceThenDelete(): !MergeQueryBuilder;
    fn returningAll(): !MergeQueryBuilder;
    fn toOperationNode(): OperationNode;
    fn compile(): !CompiledQuery;
}

export class WithSchema {
    allocator: std.mem.Allocator,
    dialect: Dialect,
    schema_name: string,
    fn create(allocator: std.mem.Allocator, dialect: Dialect, schema_name: string): WithSchema;
    fn qualifyTable(table: string): !string;
    fn selectFrom(table: string): !SelectQueryBuilder;
    fn insertInto(table: string): !InsertQueryBuilder;
    fn replaceInto(table: string): !InsertQueryBuilder;
    fn updateTable(table: string): !UpdateQueryBuilder;
    fn deleteFrom(table: string): !DeleteQueryBuilder;
    fn mergeInto(table: string): !MergeQueryBuilder;
}

export class ColumnDefinitionBuilder {
    allocator: std.mem.Allocator,
    node: ColumnDefinitionNode,
    fn create(allocator: std.mem.Allocator, col_name: string, data_type: string): ColumnDefinitionBuilder;
    fn primaryKey(): ColumnDefinitionBuilder;
    fn autoIncrement(): ColumnDefinitionBuilder;
    fn notNull(): ColumnDefinitionBuilder;
    fn unique(): ColumnDefinitionBuilder;
    fn unsigned(): ColumnDefinitionBuilder;
    fn nullsNotDistinct(): ColumnDefinitionBuilder;
    fn defaultTo(val: SqlValue): !ColumnDefinitionBuilder;
    fn defaultToSql(raw_sql: string): !ColumnDefinitionBuilder;
    fn references(ref_str: string): !ColumnDefinitionBuilder;
    fn onDelete(action: OnModifyForeignAction): ColumnDefinitionBuilder;
    fn onUpdate(action: OnModifyForeignAction): ColumnDefinitionBuilder;
    fn check(raw_sql: string): !ColumnDefinitionBuilder;
    fn generatedAlwaysAs(raw_sql: string, stored: bool): !ColumnDefinitionBuilder;
    fn generatedAlwaysAsIdentity(): ColumnDefinitionBuilder;
    fn generatedByDefaultAsIdentity(): ColumnDefinitionBuilder;
    fn modifyFront(raw_sql: string): !ColumnDefinitionBuilder;
    fn modifyEnd(raw_sql: string): !ColumnDefinitionBuilder;
    fn build(): ColumnDefinitionNode;
}

export class ForeignKeyConstraintBuilder {
    node: ForeignKeyConstraintNode,
    fn create(allocator: std.mem.Allocator, name: string?, cols: &[]string, target_table: string, target_cols: &[]string): !ForeignKeyConstraintBuilder;
    fn onDelete(action: OnModifyForeignAction): ForeignKeyConstraintBuilder;
    fn onUpdate(action: OnModifyForeignAction): ForeignKeyConstraintBuilder;
    fn deferrable(): ForeignKeyConstraintBuilder;
    fn initiallyDeferred(): ForeignKeyConstraintBuilder;
    fn build(): ConstraintNode;
}

export class CreateTableBuilder {
    allocator: std.mem.Allocator,
    dialect: Dialect,
    node: CreateTableNode,
    fn create(allocator: std.mem.Allocator, dialect: Dialect, table: string): CreateTableBuilder;
    fn ifNotExists(): CreateTableBuilder;
    fn temporary(): CreateTableBuilder;
    fn onCommit(action: string): CreateTableBuilder;
    fn addColumn(col_name: string, data_type: string): !CreateTableBuilder;
    fn addColumnDef(col_builder: ColumnDefinitionBuilder): !CreateTableBuilder;
    fn addColumnNode(col_node: ColumnDefinitionNode): !CreateTableBuilder;
    fn addPrimaryKeyConstraint(name: string, cols: &[]string): !CreateTableBuilder;
    fn addUniqueConstraint(name: string, cols: &[]string): !CreateTableBuilder;
    fn addForeignKeyConstraint(name: string, cols: &[]string, target_table: string, target_cols: &[]string, on_delete: OnModifyForeignAction?): !CreateTableBuilder;
    fn addCheckConstraint(name: string, expr_sql: string): !CreateTableBuilder;
    fn modifyFront(raw_sql: string): !CreateTableBuilder;
    fn modifyEnd(raw_sql: string): !CreateTableBuilder;
    fn asSelect(query: SelectQueryBuilder): !CreateTableBuilder;
    fn toOperationNode(): OperationNode;
    fn compile(): !CompiledQuery;
    fn compileWithTransformer(transformer: OperationNodeTransformer): !CompiledQuery;
}

export class AlterColumnBuilder {
    allocator: std.mem.Allocator,
    node: AlterColumnNode,
    fn create(allocator: std.mem.Allocator, col_name: string): AlterColumnBuilder;
    fn setDataType(data_type: string): AlterColumnBuilder;
    fn setDefault(val: SqlValue): !AlterColumnBuilder;
    fn dropDefault(): AlterColumnBuilder;
    fn setNotNull(): AlterColumnBuilder;
    fn dropNotNull(): AlterColumnBuilder;
    fn build(): AlterColumnNode;
}

export class AlterTableBuilder {
    allocator: std.mem.Allocator,
    dialect: Dialect,
    node: AlterTableNode,
    fn create(allocator: std.mem.Allocator, dialect: Dialect, table: string): AlterTableBuilder;
    fn renameTo(new_table: string): AlterTableBuilder;
    fn setSchema(new_schema: string): AlterTableBuilder;
    fn addColumn(col_name: string, data_type: string): !AlterTableBuilder;
    fn addColumnDef(col_builder: ColumnDefinitionBuilder): !AlterTableBuilder;
    fn dropColumn(col_name: string): !AlterTableBuilder;
    fn dropColumnIfExists(col_name: string, cascade: bool): !AlterTableBuilder;
    fn renameColumn(from_col: string, to_col: string): !AlterTableBuilder;
    fn alterColumn(col_builder: AlterColumnBuilder): !AlterTableBuilder;
    fn modifyColumn(col_builder: ColumnDefinitionBuilder): !AlterTableBuilder;
    fn addUniqueConstraint(name: string, cols: &[]string): !AlterTableBuilder;
    fn addForeignKeyConstraint(name: string, cols: &[]string, target_table: string, target_cols: &[]string, on_delete: OnModifyForeignAction?): !AlterTableBuilder;
    fn dropConstraint(name: string, if_exists: bool, cascade: bool): !AlterTableBuilder;
    fn addIndex(name: string, cols: &[]string, unique: bool): !AlterTableBuilder;
    fn dropIndex(name: string, if_exists: bool): !AlterTableBuilder;
    fn toOperationNode(): OperationNode;
    fn compile(): !CompiledQuery;
}

export class DropTableBuilder {
    allocator: std.mem.Allocator,
    dialect: Dialect,
    node: DropTableNode,
    fn create(allocator: std.mem.Allocator, dialect: Dialect, table: string): DropTableBuilder;
    fn ifExists(): DropTableBuilder;
    fn cascade(): DropTableBuilder;
    fn toOperationNode(): OperationNode;
    fn compile(): !CompiledQuery;
}

export class CreateIndexBuilder {
    allocator: std.mem.Allocator,
    dialect: Dialect,
    node: CreateIndexNode,
    fn create(allocator: std.mem.Allocator, dialect: Dialect, index_name: string): CreateIndexBuilder;
    fn unique(): CreateIndexBuilder;
    fn ifNotExists(): CreateIndexBuilder;
    fn on(table_name: string): CreateIndexBuilder;
    fn column(col_name: string): !CreateIndexBuilder;
    fn columns(col_names: &[]string): !CreateIndexBuilder;
    fn expression(raw_sql: string): !CreateIndexBuilder;
    fn using(method: string): !CreateIndexBuilder;
    fn where(col: string, op: string, val: SqlValue): !CreateIndexBuilder;
    fn nullsNotDistinct(): CreateIndexBuilder;
    fn toOperationNode(): OperationNode;
    fn compile(): !CompiledQuery;
}

export class DropIndexBuilder {
    allocator: std.mem.Allocator,
    dialect: Dialect,
    node: DropIndexNode,
    fn create(allocator: std.mem.Allocator, dialect: Dialect, index_name: string): DropIndexBuilder;
    fn ifExists(): DropIndexBuilder;
    fn on(table_name: string): DropIndexBuilder;
    fn cascade(): DropIndexBuilder;
    fn toOperationNode(): OperationNode;
    fn compile(): !CompiledQuery;
}

export class CreateViewBuilder {
    allocator: std.mem.Allocator,
    dialect: Dialect,
    node: CreateViewNode,
    fn create(allocator: std.mem.Allocator, dialect: Dialect, view_name: string): CreateViewBuilder;
    fn temporary(): CreateViewBuilder;
    fn orReplace(): CreateViewBuilder;
    fn ifNotExists(): CreateViewBuilder;
    fn materialized(): CreateViewBuilder;
    fn columns(col_names: &[]string): !CreateViewBuilder;
    fn asSelect(query: SelectQueryBuilder): !CreateViewBuilder;
    fn asSql(sql_text: string): CreateViewBuilder;
    fn toOperationNode(): OperationNode;
    fn compile(): !CompiledQuery;
}

export class DropViewBuilder {
    allocator: std.mem.Allocator,
    dialect: Dialect,
    node: DropViewNode,
    fn create(allocator: std.mem.Allocator, dialect: Dialect, view_name: string): DropViewBuilder;
    fn ifExists(): DropViewBuilder;
    fn materialized(): DropViewBuilder;
    fn cascade(): DropViewBuilder;
    fn toOperationNode(): OperationNode;
    fn compile(): !CompiledQuery;
}

export class RefreshMaterializedViewBuilder {
    allocator: std.mem.Allocator,
    dialect: Dialect,
    node: RefreshMaterializedViewNode,
    fn create(allocator: std.mem.Allocator, dialect: Dialect, view_name: string): RefreshMaterializedViewBuilder;
    fn concurrently(): RefreshMaterializedViewBuilder;
    fn withNoData(): RefreshMaterializedViewBuilder;
    fn toOperationNode(): OperationNode;
    fn compile(): !CompiledQuery;
}

export class CreateSchemaBuilder {
    allocator: std.mem.Allocator,
    dialect: Dialect,
    node: CreateSchemaNode,
    fn create(allocator: std.mem.Allocator, dialect: Dialect, schema_name: string): CreateSchemaBuilder;
    fn ifNotExists(): CreateSchemaBuilder;
    fn toOperationNode(): OperationNode;
    fn compile(): !CompiledQuery;
}

export class DropSchemaBuilder {
    allocator: std.mem.Allocator,
    dialect: Dialect,
    node: DropSchemaNode,
    fn create(allocator: std.mem.Allocator, dialect: Dialect, schema_name: string): DropSchemaBuilder;
    fn ifExists(): DropSchemaBuilder;
    fn cascade(): DropSchemaBuilder;
    fn toOperationNode(): OperationNode;
    fn compile(): !CompiledQuery;
}

export class CreateTypeBuilder {
    allocator: std.mem.Allocator,
    dialect: Dialect,
    node: CreateTypeNode,
    fn create(allocator: std.mem.Allocator, dialect: Dialect, type_name: string): CreateTypeBuilder;
    fn asEnum(values: &[]string): CreateTypeBuilder;
    fn toOperationNode(): OperationNode;
    fn compile(): !CompiledQuery;
}

export class DropTypeBuilder {
    allocator: std.mem.Allocator,
    dialect: Dialect,
    node: DropTypeNode,
    fn create(allocator: std.mem.Allocator, dialect: Dialect, type_name: string): DropTypeBuilder;
    fn ifExists(): DropTypeBuilder;
    fn toOperationNode(): OperationNode;
    fn compile(): !CompiledQuery;
}

export class SchemaModule {
    allocator: std.mem.Allocator,
    dialect: Dialect,
    schema_prefix: string?,
    fn create(allocator: std.mem.Allocator, dialect: Dialect): SchemaModule;
    fn withSchema(schema_name: string): SchemaModule;
    fn qualify(name: string): !string;
    fn createTable(table_name: string): !CreateTableBuilder;
    fn alterTable(table_name: string): !AlterTableBuilder;
    fn dropTable(table_name: string): !DropTableBuilder;
    fn createIndex(index_name: string): CreateIndexBuilder;
    fn dropIndex(index_name: string): !DropIndexBuilder;
    fn createSchema(schema_name: string): CreateSchemaBuilder;
    fn dropSchema(schema_name: string): DropSchemaBuilder;
    fn createView(view_name: string): !CreateViewBuilder;
    fn dropView(view_name: string): !DropViewBuilder;
    fn refreshMaterializedView(view_name: string): !RefreshMaterializedViewBuilder;
    fn createType(type_name: string): !CreateTypeBuilder;
    fn dropType(type_name: string): !DropTypeBuilder;
}

export class SnakeCaseOptions {
    underscore_before_digits: bool,
    underscore_between_uppercase_letters: bool,
    maintain_nested_object_keys: bool,
}

export fn snakeCase(allocator: std.mem.Allocator, input: string): !string;
export fn snakeCaseWithOptions(allocator: std.mem.Allocator, input: string, opts: SnakeCaseOptions): !string;
export fn camelCase(allocator: std.mem.Allocator, input: string): !string;
export fn pascalCase(allocator: std.mem.Allocator, input: string): !string;
export fn kebabCase(allocator: std.mem.Allocator, input: string): !string;
export fn screamingSnakeCase(allocator: std.mem.Allocator, input: string): !string;
export class PluginTransformQueryArgs {
    node: OperationNode,
    query_id: QueryId,
    fn create(node: OperationNode, query_id: QueryId): PluginTransformQueryArgs;
}

export class PluginTransformResultArgs {
    result: QueryResult,
    query_id: QueryId,
    fn create(result: QueryResult, query_id: QueryId): PluginTransformResultArgs;
}

export class CamelCasePluginOptions {
    underscore_before_digits: bool,
    underscore_between_uppercase_letters: bool,
    maintain_nested_object_keys: bool,
    upper_case: bool,
}

export class CamelCasePlugin {
    options: CamelCasePluginOptions,
    fn create(): CamelCasePlugin;
    fn createWithOptions(opts: CamelCasePluginOptions): CamelCasePlugin;
    fn transformQuery(allocator: std.mem.Allocator, args: PluginTransformQueryArgs): !OperationNode;
    fn transformResult(allocator: std.mem.Allocator, args: PluginTransformResultArgs): !QueryResult;
}

export class WithSchemaPlugin {
    schema: string,
    fn create(schema: string): WithSchemaPlugin;
    fn transformQuery(allocator: std.mem.Allocator, args: PluginTransformQueryArgs): !OperationNode;
    fn transformResult(allocator: std.mem.Allocator, args: PluginTransformResultArgs): !QueryResult;
}

export class DeduplicateJoinsPlugin {
    enabled: bool,
    fn create(): DeduplicateJoinsPlugin;
    fn transformQuery(allocator: std.mem.Allocator, args: PluginTransformQueryArgs): !OperationNode;
    fn transformResult(allocator: std.mem.Allocator, args: PluginTransformResultArgs): !QueryResult;
}

export class HandleEmptyInListsPlugin {
    strategy: EmptyInListStrategy,
    fn create(strategy: EmptyInListStrategy): HandleEmptyInListsPlugin;
    fn replaceWithNonMatching(): HandleEmptyInListsPlugin;
    fn pushNull(): HandleEmptyInListsPlugin;
    fn transformQuery(allocator: std.mem.Allocator, args: PluginTransformQueryArgs): !OperationNode;
    fn transformResult(allocator: std.mem.Allocator, args: PluginTransformResultArgs): !QueryResult;
}

export class SafeNullComparisonPlugin {
    enabled: bool,
    fn create(): SafeNullComparisonPlugin;
    fn transformQuery(allocator: std.mem.Allocator, args: PluginTransformQueryArgs): !OperationNode;
    fn transformResult(allocator: std.mem.Allocator, args: PluginTransformResultArgs): !QueryResult;
}

export class ParseJSONResultsPlugin {
    parse_string_columns: bool,
    fn create(): ParseJSONResultsPlugin;
    fn transformQuery(allocator: std.mem.Allocator, args: PluginTransformQueryArgs): !OperationNode;
    fn parseValue(allocator: std.mem.Allocator, val: SqlValue): !SqlValue;
    fn transformResult(allocator: std.mem.Allocator, args: PluginTransformResultArgs): !QueryResult;
}

export class NoopPlugin {
    placeholder: u8,
    fn create(): NoopPlugin;
    fn transformQuery(allocator: std.mem.Allocator, args: PluginTransformQueryArgs): !OperationNode;
    fn transformResult(allocator: std.mem.Allocator, args: PluginTransformResultArgs): !QueryResult;
}

export enum PluginKind {
    Noop,
    CamelCase,
    WithSchema,
    DeduplicateJoins,
    HandleEmptyInLists,
    SafeNullComparison,
    ParseJSONResults
}

export class KyselyPlugin {
    kind: PluginKind,
    camel_case: CamelCasePlugin,
    with_schema: WithSchemaPlugin,
    deduplicate_joins: DeduplicateJoinsPlugin,
    handle_empty_in_lists: HandleEmptyInListsPlugin,
    safe_null_comparison: SafeNullComparisonPlugin,
    parse_json_results: ParseJSONResultsPlugin,
    fn noop(): KyselyPlugin;
    fn camelCase(): KyselyPlugin;
    fn camelCaseWithOptions(opts: CamelCasePluginOptions): KyselyPlugin;
    fn withSchema(schema: string): KyselyPlugin;
    fn deduplicateJoins(): KyselyPlugin;
    fn handleEmptyInLists(strategy: EmptyInListStrategy): KyselyPlugin;
    fn safeNullComparison(): KyselyPlugin;
    fn parseJsonResults(): KyselyPlugin;
    fn transformQuery(allocator: std.mem.Allocator, args: PluginTransformQueryArgs): !OperationNode;
    fn transformResult(allocator: std.mem.Allocator, args: PluginTransformResultArgs): !QueryResult;
}

export class PluginPipeline {
    plugins: &[]KyselyPlugin,
    fn empty(): PluginPipeline;
    fn create(plugins: &[]KyselyPlugin): PluginPipeline;
    fn withPlugin(allocator: std.mem.Allocator, plugin: KyselyPlugin): !PluginPipeline;
    fn transformQuery(allocator: std.mem.Allocator, node: OperationNode, query_id: QueryId): !OperationNode;
    fn transformResult(allocator: std.mem.Allocator, result: QueryResult, query_id: QueryId): !QueryResult;
}

export enum MigrationDirection {
    Up,
    Down
}

export enum MigrationStatus {
    Success,
    Error,
    NotExecuted
}

export error MigrationError { AlreadyLocked, TargetMigrationNotFound, UnorderedMigrationDetected, DownNotSupported, MigrationFailed }

export class MigrationContext {
    allocator: std.mem.Allocator,
    dialect: Dialect,
    executed_queries: std.ArrayListUnmanaged(CompiledQuery),
    fn init(allocator: std.mem.Allocator, dialect: Dialect): MigrationContext;
    fn deinit(_: auto);
    fn schema(): SchemaModule;
    fn selectFrom(table: string): !SelectQueryBuilder;
    fn insertInto(table: string): InsertQueryBuilder;
    fn updateTable(table: string): !UpdateQueryBuilder;
    fn deleteFrom(table: string): !DeleteQueryBuilder;
    fn executeCompiled(_: auto, compiled: CompiledQuery): !void;
    fn executeSql(_: auto, sql_text: string): !void;
}

export class Migration {
    name: string,
    up_fn: MigrationFn?,
    down_fn: MigrationFn?,
    up_sql: &[]string,
    down_sql: &[]string,
    fn fromFunctions(name: string, up_fn: MigrationFn, down_fn: MigrationFn?): Migration;
    fn fromSql(name: string, up_sql: &[]string, down_sql: &[]string): Migration;
    fn hasDown(): bool;
    fn runUp(ctx: &mut MigrationContext): !void;
    fn runDown(ctx: &mut MigrationContext): !void;
}

export class MigrationInfo {
    name: string,
    executed_at: string?,
    fn isExecuted(): bool;
}

export class MigrationResult {
    migration_name: string,
    direction: MigrationDirection,
    status: MigrationStatus,
    error_message: string?,
}

export class MigrationResultSet {
    results: &[]MigrationResult,
    error_message: string?,
    fn hasError(): bool;
    fn successCount(): usize;
}

export class MigrationLock {
    is_locked: bool,
    lock_id: string,
    fn create(): MigrationLock;
    fn acquire(_: auto): !void;
    fn release(_: auto);
}

export class MemoryMigrationProvider {
    allocator: std.mem.Allocator,
    migrations: std.ArrayListUnmanaged(Migration),
    fn init(allocator: std.mem.Allocator): MemoryMigrationProvider;
    fn deinit(_: auto);
    fn add(_: auto, m: Migration): !void;
    fn getSortedMigrations(allocator: std.mem.Allocator): !&[]Migration;
}

export class MigratorProps {
    dialect: Dialect,
    migration_table_name: string,
    migration_lock_table_name: string,
    migration_table_schema: string?,
    allow_unordered_migrations: bool,
}

export class Migrator {
    allocator: std.mem.Allocator,
    props: MigratorProps,
    provider: MemoryMigrationProvider,
    lock: MigrationLock,
    executed: std.ArrayListUnmanaged(ExecutedMigrationRecord),
    ctx: MigrationContext,
    tables_ensured: bool,
    clock_tick: u64,
    fn init(allocator: std.mem.Allocator, props: MigratorProps): Migrator;
    fn deinit(_: auto);
    fn registerMigration(_: auto, m: Migration): !void;
    fn isExecuted(name: string): string?;
    fn nextTimestamp(_: auto): !string;
    fn ensureMigrationTables(_: auto): !void;
    fn recordMigrationUp(_: auto, name: string): !void;
    fn recordMigrationDown(_: auto, name: string): !void;
    fn getMigrations(_: auto): !&[]MigrationInfo;
    fn migrateToLatest(_: auto): !MigrationResultSet;
    fn migrateUp(_: auto): !MigrationResultSet;
    fn migrateDown(_: auto): !MigrationResultSet;
    fn migrateTo(_: auto, target_name: string): !MigrationResultSet;
    fn executedQueries(): &[]CompiledQuery;
}

export class JsonObjectField {
    key: string,
    expr: CoreNodePtr,
    fn fromRef(allocator: std.mem.Allocator, key: string, col_ref: string): !JsonObjectField;
    fn fromVal(allocator: std.mem.Allocator, key: string, val: SqlValue): !JsonObjectField;
    fn fromExpr(key: string, expr: CoreNodePtr): JsonObjectField;
}

export fn postgresJsonArrayFrom(allocator: std.mem.Allocator, subquery: SelectQueryBuilder): !RawBuilder;
export fn postgresJsonObjectFrom(allocator: std.mem.Allocator, subquery: SelectQueryBuilder): !RawBuilder;
export fn postgresJsonBuildObject(allocator: std.mem.Allocator, fields: &[]JsonObjectField): !RawBuilder;
export fn mysqlJsonArrayFrom(allocator: std.mem.Allocator, subquery: SelectQueryBuilder): !RawBuilder;
export fn mysqlJsonObjectFrom(allocator: std.mem.Allocator, subquery: SelectQueryBuilder): !RawBuilder;
export fn mysqlJsonBuildObject(allocator: std.mem.Allocator, fields: &[]JsonObjectField): !RawBuilder;
export fn sqliteJsonArrayFrom(allocator: std.mem.Allocator, subquery: SelectQueryBuilder): !RawBuilder;
export fn sqliteJsonObjectFrom(allocator: std.mem.Allocator, subquery: SelectQueryBuilder): !RawBuilder;
export fn sqliteJsonBuildObject(allocator: std.mem.Allocator, fields: &[]JsonObjectField): !RawBuilder;
export fn mssqlJsonArrayFrom(allocator: std.mem.Allocator, subquery: SelectQueryBuilder): !RawBuilder;
export fn mssqlJsonObjectFrom(allocator: std.mem.Allocator, subquery: SelectQueryBuilder): !RawBuilder;
export fn jsonArrayFrom(allocator: std.mem.Allocator, dialect: Dialect, subquery: SelectQueryBuilder): !RawBuilder;
export fn jsonObjectFrom(allocator: std.mem.Allocator, dialect: Dialect, subquery: SelectQueryBuilder): !RawBuilder;
export fn jsonBuildObject(allocator: std.mem.Allocator, dialect: Dialect, fields: &[]JsonObjectField): !RawBuilder;
export fn parseOrderByString(allocator: std.mem.Allocator, spec: string): !OrderByItemNode;
export fn parseSelectList(allocator: std.mem.Allocator, csv_cols: string): !&[]SelectionNode;
export fn parseGroupByList(allocator: std.mem.Allocator, csv_cols: string): !&[]GroupByItemNode;
export fn parseUpdateObject(allocator: std.mem.Allocator, fields: &[]SqlField): !&[]ColumnUpdateNode;
export class ParsedReference {
    schema: string?,
    table: string?,
    column: string,
}

export fn parseQualifiedReference(raw: string): ParsedReference;
export fn isSafeSimpleIdentifier(name: string): bool;
export error ReadonlyError { MutationNotAllowed }

export class ReadonlyCompiledQuery {
    sql: string,
    parameters: &[]SqlValue,
    query_id: QueryId,
    fn fromCompiled(q: CompiledQuery): ReadonlyCompiledQuery;
    fn isReadOnlySql(): bool;
}

export class ReadonlyQueryCreator {
    allocator: std.mem.Allocator,
    dialect: Dialect,
    plugins: PluginPipeline,
    fn create(allocator: std.mem.Allocator, dialect: Dialect): ReadonlyQueryCreator;
    fn selectFrom(table: string): !SelectQueryBuilder;
    fn selectNoFrom(): SelectQueryBuilder;
    fn compileSelect(qb: SelectQueryBuilder): !ReadonlyCompiledQuery;
}

export class ReadonlyKysely {
    allocator: std.mem.Allocator,
    dialect: Dialect,
    plugins: PluginPipeline,
    fn create(allocator: std.mem.Allocator, dialect: Dialect): ReadonlyKysely;
    fn selectFrom(table: string): !SelectQueryBuilder;
    fn selectNoFrom(): SelectQueryBuilder;
    fn assertReadOnly(compiled: CompiledQuery): !void;
}

export error KyselyError { AbortedTransaction, ConnectionDestroyed, NotInTransaction, NoResult, QueryExecutionFailed }

export enum IsolationLevel {
    ReadUncommitted,
    ReadCommitted,
    RepeatableRead,
    Serializable,
    Snapshot
}

export fn isolationLevelSql(level: IsolationLevel): string;
export enum AccessMode {
    ReadOnly,
    ReadWrite
}

export fn accessModeSql(mode: AccessMode): string;
export class TransactionSettings {
    isolation_level: IsolationLevel?,
    access_mode: AccessMode?,
    fn defaultSettings(): TransactionSettings;
    fn beginSql(allocator: std.mem.Allocator, dialect: Dialect): !string;
}

export enum LogLevel {
    Query,
    Error
}

export class LogEvent {
    level: LogLevel,
    query: CompiledQuery,
    query_duration_ms: f64,
    error_message: string?,
}

export class RecordedQuery {
    sql: string,
    parameters: &[]SqlValue,
    query_id: string,
}

export class MemoryConnection {
    allocator: std.mem.Allocator,
    history: std.ArrayListUnmanaged(RecordedQuery),
    canned_results: std.ArrayListUnmanaged(QueryResult),
    canned_cursor: usize,
    in_transaction: bool,
    destroyed: bool,
    fn init(allocator: std.mem.Allocator): MemoryConnection;
    fn deinit(_: auto);
    fn pushCannedResult(_: auto, res: QueryResult): !void;
    fn executeQuery(_: auto, compiled: CompiledQuery): !QueryResult;
    fn queryCount(): usize;
    fn lastQuery(): RecordedQuery?;
    fn clearHistory(_: auto);
}

export class MemoryDriver {
    allocator: std.mem.Allocator,
    conn: MemoryConnection,
    dialect: Dialect,
    initialized: bool,
    destroyed: bool,
    fn init(allocator: std.mem.Allocator, dialect: Dialect): MemoryDriver;
    fn deinit(_: auto);
    fn initDriver(_: auto): !void;
    fn beginTransaction(_: auto, settings: TransactionSettings): !void;
    fn commitTransaction(_: auto): !void;
    fn rollbackTransaction(_: auto): !void;
    fn destroy(_: auto): !void;
}

export class DefaultQueryExecutor {
    allocator: std.mem.Allocator,
    dialect: Dialect,
    plugins: PluginPipeline,
    log_fn: LogFn?,
    fn create(allocator: std.mem.Allocator, dialect: Dialect): DefaultQueryExecutor;
    fn withPlugin(plugin: KyselyPlugin): !DefaultQueryExecutor;
    fn withoutPlugins(): DefaultQueryExecutor;
    fn transformQuery(node: OperationNode, query_id: QueryId): !OperationNode;
    fn compileQuery(node: OperationNode, query_id: QueryId): !CompiledQuery;
    fn transformResult(result: QueryResult, query_id: QueryId): !QueryResult;
    fn executeQuery(conn: &mut MemoryConnection, node: OperationNode): !QueryResult;
}

export class NoopQueryExecutor {
    allocator: std.mem.Allocator,
    dialect: Dialect,
    fn create(allocator: std.mem.Allocator, dialect: Dialect): NoopQueryExecutor;
    fn compileQuery(node: OperationNode): !CompiledQuery;
    fn executeQuery(node: OperationNode): !QueryResult;
}

export class QueryCreator {
    allocator: std.mem.Allocator,
    dialect: Dialect,
    executor: DefaultQueryExecutor,
    fn create(allocator: std.mem.Allocator, dialect: Dialect, executor: DefaultQueryExecutor): QueryCreator;
    fn selectFrom(table: string): !SelectQueryBuilder;
    fn selectFromTables(tables: &[]string): !SelectQueryBuilder;
    fn selectNoFrom(): SelectQueryBuilder;
    fn insertInto(table: string): InsertQueryBuilder;
    fn replaceInto(table: string): InsertQueryBuilder;
    fn updateTable(table: string): !UpdateQueryBuilder;
    fn deleteFrom(table: string): !DeleteQueryBuilder;
    fn mergeInto(table: string): !MergeQueryBuilder;
    fn withSchema(schema_name: string): WithSchema;
    fn compileNode(node: OperationNode): !CompiledQuery;
}

export class Transaction {
    allocator: std.mem.Allocator,
    dialect: Dialect,
    executor: DefaultQueryExecutor,
    driver: &mut MemoryDriver,
    active: bool,
    fn selectFrom(table: string): !SelectQueryBuilder;
    fn insertInto(table: string): InsertQueryBuilder;
    fn updateTable(table: string): !UpdateQueryBuilder;
    fn deleteFrom(table: string): !DeleteQueryBuilder;
    fn schema(): SchemaModule;
    fn executeNode(_: auto, node: OperationNode): !QueryResult;
    fn commit(_: auto): !void;
    fn rollback(_: auto): !void;
    fn isTransaction(): bool;
}

export class TransactionBuilder {
    allocator: std.mem.Allocator,
    dialect: Dialect,
    executor: DefaultQueryExecutor,
    driver: &mut MemoryDriver,
    settings: TransactionSettings,
    fn setIsolationLevel(level: IsolationLevel): TransactionBuilder;
    fn setAccessMode(mode: AccessMode): TransactionBuilder;
    fn begin(): !Transaction;
}

export class KyselyConfig {
    dialect: Dialect,
    plugins: &[]KyselyPlugin,
    log_fn: LogFn?,
}

export class Kysely {
    allocator: std.mem.Allocator,
    dialect: Dialect,
    executor: DefaultQueryExecutor,
    driver: MemoryDriver,
    is_transaction: bool,
    fn init(allocator: std.mem.Allocator, config: KyselyConfig): !Kysely;
    fn postgres(allocator: std.mem.Allocator): !Kysely;
    fn mysql(allocator: std.mem.Allocator): !Kysely;
    fn sqlite(allocator: std.mem.Allocator): !Kysely;
    fn mssql(allocator: std.mem.Allocator): !Kysely;
    fn deinit(_: auto);
    fn selectFrom(table: string): !SelectQueryBuilder;
    fn selectFromTables(tables: &[]string): !SelectQueryBuilder;
    fn selectNoFrom(): SelectQueryBuilder;
    fn insertInto(table: string): InsertQueryBuilder;
    fn replaceInto(table: string): InsertQueryBuilder;
    fn updateTable(table: string): !UpdateQueryBuilder;
    fn deleteFrom(table: string): !DeleteQueryBuilder;
    fn mergeInto(table: string): !MergeQueryBuilder;
    fn withSchema(schema_name: string): WithSchema;
    fn schema(): SchemaModule;
    fn dynamic(): DynamicModule;
    fn fnMod(): FunctionModule;
    fn eb(): ExpressionBuilder;
    fn createMigrator(): Migrator;
    fn withPlugin(plugin: KyselyPlugin): !Kysely;
    fn withoutPlugins(): Kysely;
    fn compileNode(node: OperationNode): !CompiledQuery;
    fn compileSelect(qb: SelectQueryBuilder): !CompiledQuery;
    fn compileInsert(qb: InsertQueryBuilder): !CompiledQuery;
    fn compileUpdate(qb: UpdateQueryBuilder): !CompiledQuery;
    fn compileDelete(qb: DeleteQueryBuilder): !CompiledQuery;
    fn executeNode(_: auto, node: OperationNode): !QueryResult;
    fn executeSelect(_: auto, qb: SelectQueryBuilder): !QueryResult;
    fn executeSelectTakeFirst(_: auto, qb: SelectQueryBuilder): !SqlRow?;
    fn executeSelectTakeFirstOrThrow(_: auto, qb: SelectQueryBuilder): !SqlRow;
    fn executeInsert(_: auto, qb: InsertQueryBuilder): !QueryResult;
    fn executeUpdate(_: auto, qb: UpdateQueryBuilder): !QueryResult;
    fn executeDelete(_: auto, qb: DeleteQueryBuilder): !QueryResult;
    fn transformResult(result: QueryResult): !QueryResult;
    fn transaction(_: auto): TransactionBuilder;
    fn isTransaction(): bool;
    fn destroy(_: auto): !void;
}

export fn randomString(allocator: std.mem.Allocator, length: usize): !string;
export fn seedRandomString(seed: u64);
export error MutexError { AlreadyLocked, NotLocked }

export class ConnectionMutex {
    locked: bool,
    acquire_count: u64,
    release_count: u64,
    fn create(): ConnectionMutex;
    fn isLocked(): bool;
    fn lock(_: auto): !void;
    fn unlock(_: auto): !void;
}

export class LogOnceTracker {
    allocator: std.mem.Allocator,
    seen: std.ArrayListUnmanaged(string),
    fn init(allocator: std.mem.Allocator): LogOnceTracker;
    fn deinit(_: auto);
    fn shouldLog(_: auto, message: string): !bool;
    fn count(): usize;
    fn clear(_: auto);
}

export fn pickRowFields(allocator: std.mem.Allocator, row: SqlRow, keys: &[]string): !SqlRow;
export fn omitRowFields(allocator: std.mem.Allocator, row: SqlRow, keys: &[]string): !SqlRow;
export fn mergeRows(allocator: std.mem.Allocator, base: SqlRow, overlay: SqlRow): !SqlRow;
export fn rowsEqual(a: SqlRow, b: SqlRow): bool;
export fn rowKeys(allocator: std.mem.Allocator, row: SqlRow): !&[]string;
export fn rowValues(allocator: std.mem.Allocator, row: SqlRow): !&[]SqlValue;
export fn filterRowsByField(allocator: std.mem.Allocator, rows: &[]SqlRow, field_name: string, target_val: SqlValue): !&[]SqlRow;
export fn interpolateCompiledQuery(allocator: std.mem.Allocator, compiled: CompiledQuery): !string;
export class SqlFormatOptions {
    uppercase_keywords: bool,
    newline_before_clauses: bool,
    indent: string,
}

export fn formatSqlPretty(allocator: std.mem.Allocator, sql_text: string, opts: SqlFormatOptions): !string;
export fn normalizeQueryFingerprint(allocator: std.mem.Allocator, sql_text: string): !string;
export class QueryFinalizer {
    allocator: std.mem.Allocator,
    dialect: Dialect,
    node: OperationNode,
    fn create(allocator: std.mem.Allocator, dialect: Dialect, node: OperationNode): QueryFinalizer;
    fn compile(): !CompiledQuery;
    fn toOperationNode(): OperationNode;
    fn prettySql(opts: SqlFormatOptions): !string;
    fn interpolatedSql(): !string;
}

export class ResultStreamCursor {
    rows: &[]SqlRow,
    chunk_size: usize,
    offset: usize,
    fn create(result: QueryResult, chunk_size: usize): ResultStreamCursor;
    fn hasNext(): bool;
    fn nextChunk(_: auto): (&[]SqlRow)?;
    fn reset(_: auto);
    fn remaining(): usize;
}

export class QueryMetadataSummary {
    tables: &[]string,
    columns: &[]string,
    node_count: usize,
    join_count: usize,
    value_count: usize,
}

export fn summarizeOperationNode(allocator: std.mem.Allocator, node: OperationNode): !QueryMetadataSummary;
export fn isInternalKyselyTable(table_name: string): bool;
export fn parseSchemaRows(allocator: std.mem.Allocator, rows: &[]SqlRow): !&[]SchemaMetadata;
export fn parseColumnRow(allocator: std.mem.Allocator, row: SqlRow, dialect_kind: DialectKind): !ColumnMetadata;
export fn parseTableRows(allocator: std.mem.Allocator, table_rows: &[]SqlRow, column_rows: &[]SqlRow, dialect_kind: DialectKind, opts: DatabaseMetadataOptions): !&[]TableMetadata;
export class DatabaseIntrospector {
    allocator: std.mem.Allocator,
    dialect: Dialect,
    fn create(allocator: std.mem.Allocator, dialect: Dialect): DatabaseIntrospector;
    fn getSchemasQuery(): CompiledQuery;
    fn getTablesQuery(): CompiledQuery;
    fn parseMetadata(table_rows: &[]SqlRow, column_rows: &[]SqlRow, opts: DatabaseMetadataOptions): !DatabaseMetadata;
}

export enum ColumnDiffKind {
    Added,
    Removed,
    TypeChanged,
    NullabilityChanged
}

export class ColumnDiff {
    column_name: string,
    kind: ColumnDiffKind,
    old_type: string?,
    new_type: string?,
    old_nullable: bool?,
    new_nullable: bool?,
}

export class TableDiff {
    table_name: string,
    added_columns: &[]ColumnMetadata,
    removed_columns: &[]string,
    column_diffs: &[]ColumnDiff,
    fn hasChanges(): bool;
}

export class SchemaDiff {
    added_tables: &[]TableMetadata,
    removed_tables: &[]string,
    modified_tables: &[]TableDiff,
    fn isEmpty(): bool;
    fn totalChangeCount(): usize;
}

export fn diffDatabaseMetadata(allocator: std.mem.Allocator, before: DatabaseMetadata, after: DatabaseMetadata): !SchemaDiff;
export fn generateCreateTableFromMetadata(allocator: std.mem.Allocator, dialect: Dialect, meta: TableMetadata): !CompiledQuery;
export fn generateMigrationDdlFromDiff(allocator: std.mem.Allocator, dialect: Dialect, diff: SchemaDiff): !&[]CompiledQuery;
export enum ValidationSeverity {
    Error,
    Warning
}

export enum ValidationCode {
    EmptyIdentifier,
    MissingSelections,
    MissingFromTable,
    MissingInsertTarget,
    MissingInsertValues,
    InsertColumnValueMismatch,
    MissingUpdateTarget,
    MissingUpdateAssignments,
    UnguardedUpdate,
    MissingDeleteTarget,
    UnguardedDelete,
    MissingMergeUsing,
    MissingMergeWhenClauses,
    DuplicateCteName,
    NegativeLimit,
    NegativeOffset,
    EmptyCreateTableColumns,
    DuplicateColumnDefinition,
    MissingIndexTable,
    MissingIndexColumns,
    UnsupportedReturningInDialect,
    UnsupportedOutputInDialect,
    UnsupportedDistinctOnInDialect,
    UnsupportedOnConflictInDialect,
    UnsupportedOnDuplicateKeyInDialect,
    UnsupportedNullsOrderingInDialect
}

export class AstValidationIssue {
    severity: ValidationSeverity,
    code: ValidationCode,
    message: string,
}

export class AstValidationResult {
    issues: &[]AstValidationIssue,
    fn isValid(): bool;
    fn errorCount(): usize;
    fn warningCount(): usize;
    fn hasCode(code: ValidationCode): bool;
}

export class AstValidator {
    allocator: std.mem.Allocator,
    dialect: Dialect,
    strict_dml_guards: bool,
    fn create(allocator: std.mem.Allocator, dialect: Dialect): AstValidator;
    fn createStrict(allocator: std.mem.Allocator, dialect: Dialect): AstValidator;
    fn checkWithNode(issues: &mut std.ArrayListUnmanaged(AstValidationIssue), w: WithNode): !void;
    fn validateSelect(q: SelectQueryNode): !AstValidationResult;
    fn validateInsert(q: InsertQueryNode): !AstValidationResult;
    fn validateUpdate(q: UpdateQueryNode): !AstValidationResult;
    fn validateDelete(q: DeleteQueryNode): !AstValidationResult;
    fn validateMerge(q: MergeQueryNode): !AstValidationResult;
    fn validateCreateTable(ct: CreateTableNode): !AstValidationResult;
    fn validateCreateIndex(ci: CreateIndexNode): !AstValidationResult;
    fn validate(node: OperationNode): !AstValidationResult;
}

export class PreparedQueryCache {
    allocator: std.mem.Allocator,
    max_entries: usize,
    entries: std.ArrayListUnmanaged(CachedQueryEntry),
    fn init(allocator: std.mem.Allocator, max_entries: usize): PreparedQueryCache;
    fn deinit(_: auto);
    fn get(_: auto, key: string): CompiledQuery?;
    fn put(_: auto, key: string, compiled: CompiledQuery): !void;
    fn size(): usize;
    fn clear(_: auto);
}

export class QueryBatcher {
    allocator: std.mem.Allocator,
    queries: std.ArrayListUnmanaged(CompiledQuery),
    fn init(allocator: std.mem.Allocator): QueryBatcher;
    fn deinit(_: auto);
    fn add(_: auto, compiled: CompiledQuery): !void;
    fn len(): usize;
    fn clear(_: auto);
    fn toSqlScript(wrap_in_transaction: bool): !string;
}

export error InMemoryDbError { TableAlreadyExists, TableNotFound, UnsupportedQuery, InvalidPredicate }

export fn sqlLikeMatch(text: string, pattern: string, case_insensitive: bool): bool;
export fn evalExprValue(node: CoreNodePtr, row: SqlRow): SqlValue;
export fn evalPredicate(node: CoreNodePtr, row: SqlRow): bool;
export class InMemoryTable {
    allocator: std.mem.Allocator,
    name: string,
    columns: &[]string,
    rows: std.ArrayListUnmanaged(SqlRow),
    next_auto_id: i64,
    fn init(allocator: std.mem.Allocator, name: string, columns: &[]string): !InMemoryTable;
    fn deinit(_: auto);
    fn insertRow(_: auto, row: SqlRow): !void;
    fn rowCount(): usize;
}

export class InMemoryDatabase {
    allocator: std.mem.Allocator,
    tables: std.ArrayListUnmanaged(InMemoryTable),
    fn init(allocator: std.mem.Allocator): InMemoryDatabase;
    fn deinit(_: auto);
    fn findTableIndex(name: string): usize?;
    fn tableCount(): usize;
    fn hasTable(name: string): bool;
    fn extractTableName(node: CoreNodePtr): string;
    fn extractTableAlias(node: CoreNodePtr): string;
    fn executeCreateTable(_: auto, ct: CreateTableNode): !QueryResult;
    fn executeDropTable(_: auto, dt: DropTableNode): !QueryResult;
    fn projectRow(row: SqlRow, selections: &[]SelectionNode): !SqlRow;
    fn executeInsert(_: auto, q: InsertQueryNode): !QueryResult;
    fn executeSelect(_: auto, q: SelectQueryNode): !QueryResult;
    fn executeUpdate(_: auto, q: UpdateQueryNode): !QueryResult;
    fn executeDelete(_: auto, q: DeleteQueryNode): !QueryResult;
    fn executeNode(_: auto, node: OperationNode): !QueryResult;
    fn runCreateTable(_: auto, b: CreateTableBuilder): !QueryResult;
    fn runDropTable(_: auto, b: DropTableBuilder): !QueryResult;
    fn runInsert(_: auto, b: InsertQueryBuilder): !QueryResult;
    fn runSelect(_: auto, b: SelectQueryBuilder): !QueryResult;
    fn runUpdate(_: auto, b: UpdateQueryBuilder): !QueryResult;
    fn runDelete(_: auto, b: DeleteQueryBuilder): !QueryResult;
}

export error AbortError { Aborted, Timeout }

export class AbortSignal {
    aborted: bool,
    reason: string,
    fn create(): AbortSignal;
    fn isAborted(): bool;
    fn throwIfAborted(): !void;
}

export class AbortController {
    signal: AbortSignal,
    fn create(): AbortController;
    fn abort(_: auto, reason: string);
    fn isAborted(): bool;
    fn getSignal(): AbortSignal;
}

export enum DeferredState {
    Pending,
    Resolved,
    Rejected
}

export class DeferredResult {
    state: DeferredState,
    value: QueryResult?,
    error_message: string?,
    fn create(): DeferredResult;
    fn resolve(_: auto, res: QueryResult);
    fn reject(_: auto, msg: string);
    fn isPending(): bool;
    fn isResolved(): bool;
    fn isRejected(): bool;
}

export error PoolError { PoolExhausted, PoolDestroyed, InvalidConnectionId, ConnectionNotCheckedOut }

export class PoolConfig {
    min_connections: usize,
    max_connections: usize,
    idle_timeout_ms: u64,
    acquire_timeout_ms: u64,
    validate_on_acquire: bool,
}

export class PoolSlot {
    id: usize,
    in_use: bool,
    in_transaction: bool,
    query_count: u64,
    conn: MemoryConnection,
}

export class PoolStats {
    total_connections: usize,
    active_connections: usize,
    idle_connections: usize,
    total_acquires: u64,
    total_releases: u64,
    total_queries: u64,
}

export class ConnectionPool {
    allocator: std.mem.Allocator,
    config: PoolConfig,
    slots: std.ArrayListUnmanaged(PoolSlot),
    total_acquires: u64,
    total_releases: u64,
    destroyed: bool,
    fn init(allocator: std.mem.Allocator, config: PoolConfig): !ConnectionPool;
    fn deinit(_: auto);
    fn acquire(_: auto): !usize;
    fn release(_: auto, conn_id: usize): !void;
    fn executeOn(_: auto, conn_id: usize, compiled: CompiledQuery): !QueryResult;
    fn stats(): PoolStats;
    fn destroy(_: auto);
}

export class DefaultConnectionProvider {
    pool: &mut ConnectionPool,
    fn create(pool: &mut ConnectionPool): DefaultConnectionProvider;
    fn provideConnection(_: auto, compiled: CompiledQuery): !QueryResult;
}

export class SingleConnectionProvider {
    conn: &mut MemoryConnection,
    fn create(conn: &mut MemoryConnection): SingleConnectionProvider;
    fn provideConnection(_: auto, compiled: CompiledQuery): !QueryResult;
}

export class ControlledConnection {
    pool: &mut ConnectionPool,
    conn_id: usize,
    released: bool,
    fn acquire(pool: &mut ConnectionPool): !ControlledConnection;
    fn executeQuery(_: auto, compiled: CompiledQuery): !QueryResult;
    fn release(_: auto): !void;
}

export class RuntimeDriver {
    allocator: std.mem.Allocator,
    dialect: Dialect,
    pool: ConnectionPool,
    initialized: bool,
    fn init(allocator: std.mem.Allocator, dialect: Dialect, pool_cfg: PoolConfig): !RuntimeDriver;
    fn deinit(_: auto);
    fn ensureInitialized(_: auto): !void;
    fn acquireControlled(_: auto): !ControlledConnection;
    fn execute(_: auto, compiled: CompiledQuery): !QueryResult;
    fn destroy(_: auto);
}

export class SlowQueryRecord {
    sql: string,
    duration_ms: f64,
    param_count: usize,
}

export class QueryMetrics {
    allocator: std.mem.Allocator,
    total_queries: u64,
    failed_queries: u64,
    total_duration_ms: f64,
    max_duration_ms: f64,
    slow_threshold_ms: f64,
    slow_queries: std.ArrayListUnmanaged(SlowQueryRecord),
    fn init(allocator: std.mem.Allocator, slow_threshold_ms: f64): QueryMetrics;
    fn deinit(_: auto);
    fn recordSuccess(_: auto, compiled: CompiledQuery, duration_ms: f64): !void;
    fn recordFailure(_: auto, duration_ms: f64);
    fn averageDurationMs(): f64;
    fn errorRate(): f64;
    fn slowQueryCount(): usize;
    fn reset(_: auto);
}

